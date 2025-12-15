#define _XOPEN_SOURCE 500
#include "watcher.h"
#include "backup.h"

extern volatile sig_atomic_t last_signal;

void add_to_map(struct WatchMap *map, int wd, const char *path)
{
    if (map->watch_count >= MAX_WATCHES)
    {
        fprintf(stderr, "Exceeded max watches!\n");
        return;
    }
    map->watch_map[map->watch_count].wd = wd;
    map->watch_map[map->watch_count].path = strdup(path);  // Must copy the path!
    map->watch_count++;
    // printf("new watch: '%s' @wd=%d\n", path, wd);
}
struct Watch *find_watch(struct WatchMap *map, int wd)
{
    for (int i = 0; i < map->watch_count; i++)
    {
        if (map->watch_map[i].wd == wd)
        {
            return &map->watch_map[i];
        }
    }
    return NULL;
}
void remove_from_map(struct WatchMap *map, int wd)
{
    for (int i = 0; i < map->watch_count; i++)
    {
        if (map->watch_map[i].wd == wd)
        {
            // printf("removing watch: '%s' @wd=%d\n", map->watch_map[i].path, wd);
            free(map->watch_map[i].path);
            map->watch_map[i] = map->watch_map[map->watch_count - 1];
            map->watch_count--;
            return;
        }
    }
}
void add_watch_recursive(int notify_fd, struct WatchMap *map, const char *base_path)
{
    uint32_t mask = IN_CREATE | IN_DELETE | IN_MODIFY | IN_MOVED_FROM | IN_MOVED_TO | IN_DELETE_SELF | IN_MOVE_SELF;
    int wd = inotify_add_watch(notify_fd, base_path, mask);
    if (wd < 0)
    {
        perror("inotify_add_watch");
        return;
    }
    add_to_map(map, wd, base_path);
    DIR *dir = opendir(base_path);
    if (!dir)
    {
        perror("opendir");
        return;
    }

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL)
    {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
        {
            continue;
        }
        char full_path[PATH_MAX];
        snprintf(full_path, sizeof(full_path), "%s/%s", base_path, entry->d_name);
        struct stat st;
        if (stat(full_path, &st) == 0 && S_ISDIR(st.st_mode))
        {
            add_watch_recursive(notify_fd, map, full_path);
        }
    }
    closedir(dir);
}
void update_watch_paths(struct WatchMap *map, const char *old_path, const char *new_path)
{
    size_t old_len = strlen(old_path);
    for (int i = 0; i < map->watch_count; i++)
    {
        if (strncmp(map->watch_map[i].path, old_path, old_len) == 0 &&
            (map->watch_map[i].path[old_len] == '/' || map->watch_map[i].path[old_len] == '\0'))
        {
            char new_full_path[PATH_MAX];
            snprintf(new_full_path, sizeof(new_full_path), "%s%s", new_path, map->watch_map[i].path + old_len);
            free(map->watch_map[i].path);
            map->watch_map[i].path = strdup(new_full_path);
        }
    }
}

int remove_recursive(const char *path, const struct stat *sb, int typeflag, struct FTW *ftwbuf)
{
    // Najpierw pliki, na końcu katalogi
    if (remove(path) == -1)
        ERR("remove");
    return 0;
}

void replace_prefix(const char *path, const char *oldprefix, const char *newprefix, char *out, size_t outlen)
{
    if (strncmp(path, oldprefix, strlen(oldprefix)) == 0)
        snprintf(out, outlen, "%s%s", newprefix, path + strlen(oldprefix));
    else
        snprintf(out, outlen, "%s", path);  // path nie zaczyna się od oldprefix, kopiujemy tak jak jest
}

void start_monitoring(const char *source, const char *target)
{
    int notify_fd = inotify_init();
    if (notify_fd < 0)
        ERR("inotify_init");
    struct WatchMap map = {0};
    // printf("initial scan...\n");
    char source_abs[PATH_MAX];
    char target_root_abs[PATH_MAX];
    if (!realpath(target, target_root_abs))
        ERR("realpath");
    if (!realpath(source, source_abs))
        ERR("realpath");
    add_watch_recursive(notify_fd, &map, source_abs);
    // printf("done!\n");
    uint32_t pending_cookie = 0;
    char pending_move_path[PATH_MAX] = "";
    while (map.watch_count > 0)
    {
        if (last_signal)
            break;
        char buffer[EVENT_BUF_LEN];
        ssize_t len = read(notify_fd, buffer, EVENT_BUF_LEN);
        if (len < 0)
        {
            if (errno == EINTR)
            {
                if (last_signal)
                    break;
            }
            ERR("read");
        }

        if (!dir_exists(target_root_abs))
        {
            copy_dir(source_abs, target_root_abs, source_abs, target_root_abs);
        }

        ssize_t i = 0;
        while (i < len)
        {
            if (last_signal)
                break;
            struct inotify_event *event = (struct inotify_event *)&buffer[i];
            // printf("[i=%ld] [ev=0x%08x] [wd=%d] ", i, event->mask, event->wd);

            struct Watch *watch = find_watch(&map, event->wd);
            char event_path[PATH_MAX] = "";

            if (watch && strcmp(watch->path, source_abs) == 0)
            {
                if ((event->mask & IN_DELETE_SELF) || (event->mask & IN_MOVE_SELF))
                {
                    printf("Source directory [%s] removed. Stopping monitoring.\n", source_abs);
                    // koniec bo source usuniety
                    for (int k = 0; k < map.watch_count; k++)
                        free(map.watch_map[k].path);
                    close(notify_fd);
                    exit(EXIT_SUCCESS);
                }
            }

            if (watch && event->len > 0)
            {
                snprintf(event_path, sizeof(event_path), "%s/%s", watch->path, event->name);
            }
            else if (watch)
            {
                strncpy(event_path, watch->path, sizeof(event_path));
            }
            char target_path[PATH_MAX];
            replace_prefix(event_path, source_abs, target, target_path, PATH_MAX);
            if (event->mask & IN_IGNORED)
            {
                // Watch was removed by the kernel
                remove_from_map(&map, event->wd);
            }
            else if (event->mask & IN_ISDIR)
            {
                // printf("Directory '%s' was ", event_path);
                if (event->mask & IN_CREATE)
                {
                    // printf("CREATED");
                    if (mkdir(target_path, 0777))
                        ERR("mkdir");
                    add_watch_recursive(notify_fd, &map, event_path);
                }
                if (event->mask & IN_DELETE)
                {
                    // printf("DELETED");
                    if (nftw(target_path, remove_recursive, MAXFD, FTW_DEPTH | FTW_PHYS))
                        ERR("nftw");
                }
                else if (event->mask & IN_MOVED_FROM)
                {
                    // printf("MOVED_FROM (cookie=%u)", event->cookie);
                    pending_cookie = event->cookie;
                    strncpy(pending_move_path, event_path, sizeof(pending_move_path));
                }
                else if (event->mask & IN_MOVED_TO)
                {
                    // printf("MOVED_TO (cookie=%u)", event->cookie);
                    if (event->cookie == pending_cookie && pending_cookie != 0)
                    {
                        char from[PATH_MAX];
                        char to[PATH_MAX];
                        replace_prefix(pending_move_path, source_abs, target, from, PATH_MAX);
                        replace_prefix(event_path, source_abs, target, to, PATH_MAX);

                        if (rename(from, to))
                            ERR("rename");
                        update_watch_paths(&map, pending_move_path, event_path);
                        pending_cookie = 0;
                        pending_move_path[0] = '\0';
                    }
                    else
                    {
                        copy_dir(event_path, target_path, event_path, target_path);
                        add_watch_recursive(notify_fd, &map, event_path);
                    }
                }
                // printf("\n");
            }
            else
            {
                // pliki
                struct stat st;
                // printf("File '%s' was ", event_path);
                if (event->mask & IN_MODIFY)
                {
                    // printf("MODIFIED");
                    if (lstat(event_path, &st))  // git
                        ERR("lstat");
                    if (S_ISREG(st.st_mode))
                    {
                        copy_file(event_path, target_path, st.st_mode);
                    }
                }
                if (event->mask & IN_CREATE && !(event->mask & IN_ISDIR))
                {
                    if (lstat(event_path, &st))
                        ERR("lstat");
                    if (S_ISREG(st.st_mode))
                    {
                        // printf("CREATED");
                        copy_file(event_path, target_path, st.st_mode);
                    }
                    else if (S_ISLNK(st.st_mode))
                    {
                        char link_target[MAX_PATH];
                        ssize_t length = readlink(event_path, link_target, MAX_PATH - 1);  // na co wskazuje link
                        if (length == -1)
                            ERR("readlink");
                        link_target[length] = '\0';
                        if (strncmp(link_target, source_abs, strlen(source_abs)) == 0 &&
                            link_target[strlen(source_abs)] == '/')  // czy cel linka jest w zrodle
                        {
                            const char *relative_path = link_target + strlen(source_abs);
                            if (relative_path[0] == '/')  // przesuwamy po slashu bo i tak bedzie
                                relative_path++;

                            size_t needed_length = strlen(target_root_abs) + strlen(relative_path) + 2;
                            if (MAX_PATH > needed_length)
                                needed_length = MAX_PATH;
                            char new_link_target[needed_length];
                            snprintf(new_link_target, needed_length, "%s/%s", target_root_abs, relative_path);

                            errno = 0;
                            if (unlink(target_path) == -1 && errno != ENOENT)
                                ERR("unlink");

                            if (symlink(new_link_target, target_path))
                                ERR("symlink");
                        }
                        else
                        {
                            errno = 0;
                            if (unlink(target_path) == -1 && errno != ENOENT)
                                ERR("unlink");

                            if (symlink(link_target, target_path))
                                ERR("symlink");
                        }
                    }
                }
                if (event->mask & IN_DELETE && !(event->mask & IN_ISDIR))
                {
                    // printf("DELETED");
                    if (remove(target_path))  // git
                        ERR("remove");
                }
                if (event->mask & IN_MOVED_FROM)
                {
                    // printf("MOVED_FROM (cookie=%u)", event->cookie);
                    pending_cookie = event->cookie;
                    strncpy(pending_move_path, event_path, sizeof(pending_move_path));
                }
                if (event->mask & IN_MOVED_TO && !(event->mask & IN_ISDIR))
                {
                    if (lstat(event_path, &st))
                        ERR("lstat");
                    if (event->cookie == pending_cookie && pending_cookie != 0)
                    {
                        char from[PATH_MAX];
                        replace_prefix(pending_move_path, source_abs, target, from, PATH_MAX);

                        if (rename(from, target_path))
                            ERR("rename");
                        pending_cookie = 0;
                        pending_move_path[0] = '\0';
                    }
                    else
                    {
                        copy_file(event_path, target_path, st.st_mode);
                    }
                }
                // printf("\n");
            }
            i += sizeof(struct inotify_event) + event->len;
        }
        // cookie niedopasowane
        if (pending_cookie != 0)
        {
            char path_in_target[PATH_MAX];
            replace_prefix(pending_move_path, source_abs, target, path_in_target, PATH_MAX);
            nftw(path_in_target, remove_recursive, MAXFD, FTW_DEPTH | FTW_PHYS);

            pending_cookie = 0;
            pending_move_path[0] = '\0';
        }
    }
    for (int k = 0; k < map.watch_count; k++)
    {
        free(map.watch_map[k].path);
    }

    close(notify_fd);
    return;
}
