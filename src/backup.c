#define _GNU_SOURCE
#include "backup.h"

int dir_exists(const char *path)
{
    struct stat stats;

    if (stat(path, &stats) == 0)
    {
        if (S_ISDIR(stats.st_mode))  // czy to katalog
            return 1;
        else
            return 0;  // to nie katalog
    }

    return 0;  // nie istnieje
}

ssize_t bulk_read(int fd, char *buf, size_t count)
{
    ssize_t c, len = 0;
    do
    {
        c = TEMP_FAILURE_RETRY(read(fd, buf, count));
        if (c < 0)
            return c;
        if (c == 0)
            return len;  // EOF
        buf += c;
        len += c;
        count -= c;
    } while (count > 0);
    return len;
}

ssize_t bulk_write(int fd, char *buf, size_t count)
{
    ssize_t c, len = 0;
    do
    {
        c = TEMP_FAILURE_RETRY(write(fd, buf, count));
        if (c < 0)
            return c;
        buf += c;
        len += c;
        count -= c;
    } while (count > 0);
    return len;
}

int is_dir_empty(const char *path)
{
    DIR *d;
    errno = 0;
    if ((d = opendir(path)) == NULL && errno != ENOENT)
        ERR("opendir");
    if (errno == ENOENT)  // jezeli nie istnieje to git
        return 1;

    struct dirent *dp;
    int count = 0;
    do
    {
        errno = 0;
        if ((dp = readdir(d)) != NULL)
        {
            if (strcmp(dp->d_name, ".") != 0 && strcmp(dp->d_name, "..") != 0)
            {
                count++;
            }
        }
    } while (dp != NULL);

    if (errno != 0)
        ERR("readdir");
    if (closedir(d))
        ERR("closedir");

    if (count > 0)
        return 0;  // nie jest pusty
    else
        return 1;  // jest pusty
}

int is_subdir_of_source(const char *source, const char *target)
{
    char source_path[MAX_PATH], target_path[MAX_PATH];
    errno = 0;
    if (realpath(source, source_path) == NULL)
    {
        if (errno == ENOENT)  // source nie istnieje
            return 0;
        ERR("realpath");
    }

    if (realpath(target, target_path) == NULL)
    {
        if (errno == ENOENT)  // target nie istnieje
            return 0;
        ERR("realpath");
    }
    size_t source_length = strlen(source_path);
    if (strncmp(source_path, target_path, source_length) == 0)  // czy maja wspolny poczatek
    {
        if (strlen(target_path) > source_length && target_path[source_length] == '/')  // czy to na pewno subdir
            return 1;                                                                  // to juz na pewno subdir
        if (strcmp(source_path, target_path) == 0)
            return 1;  // nie mozemy kopiowac source do samego siebie
    }
    return 0;
}

void recursive_mkdir(const char *path)
{
    char *copy = strdup(path);
    if (!copy)
        ERR("strdup");
    char *p = copy;

    while (*p)
    {
        if (*p == '/' && p != copy)
        {
            *p = '\0';
            errno = 0;
            if (mkdir(copy, 0755))
            {
                if (errno != EEXIST)
                {
                    if (copy)
                        free(copy);
                    ERR("mkdir");
                }
            }
            *p = '/';
        }
        p++;
    }
    if (mkdir(copy, 0755))
    {
        if (errno != EEXIST)
        {
            if (copy)
                free(copy);
            ERR("mkdir");
        }
    }

    if (copy)
        free(copy);
}

void copy_file(const char *source, const char *target, mode_t mode)
{
    char buf[BUF_SIZE];
    const int source_fd = open(source, O_RDONLY);
    if (source_fd == -1)
        ERR("open");

    char *target_dir = strdup(target);
    if (!target_dir)
        ERR("strdup");

    char *last_slash = strrchr(target_dir, '/');
    if (last_slash)
    {
        *last_slash = '\0';
        recursive_mkdir(target_dir);  // upewnienie ze katalog istnieje
    }
    free(target_dir);

    const int target_fd = open(target, O_WRONLY | O_CREAT | O_TRUNC, mode);
    if (target_fd == -1)
        ERR("open");

    for (;;)
    {
        const ssize_t read_size = bulk_read(source_fd, buf, BUF_SIZE);
        if (read_size == -1)
            ERR("bulk_read");

        if (read_size == 0)
            break;

        if (bulk_write(target_fd, buf, read_size) == -1)
            ERR("bulk_write");
    }

    if (close(target_fd) == -1)
        ERR("close");

    if (close(source_fd) == -1)
        ERR("close");
}

int copy_dir(const char *source_root, const char *target_root, const char *source, const char *target)
{
    DIR *d;
    struct dirent *dp;
    struct stat filestat;
    char source_path[MAX_PATH];
    char target_path[MAX_PATH];
    char source_abs[MAX_PATH];

    if (realpath(source, source_abs) == NULL)
        ERR("realpath");

    if ((d = opendir(source_abs)) == NULL)
        ERR("opendir");

    recursive_mkdir(target);

    if (is_subdir_of_source(source_abs, target))
    {
        if (closedir(d))
            ERR("close");
        if (rmdir(target))
            ERR("rmdir");

        return EXIT_FAILURE;
    }
    do
    {
        errno = 0;
        if ((dp = readdir(d)) != NULL)
        {
            if (strcmp(dp->d_name, ".") == 0 || strcmp(dp->d_name, "..") == 0)  // skipujemy
                continue;

            snprintf(source_path, MAX_PATH, "%s/%s", source, dp->d_name);
            snprintf(target_path, MAX_PATH, "%s/%s", target, dp->d_name);

            if (lstat(source_path, &filestat) == -1)
                ERR("lstat");

            if (S_ISDIR(filestat.st_mode))
                copy_dir(source_root, target_root, source_path, target_path);  // rekurencyjnie katalog
            else if (S_ISREG(filestat.st_mode))
                copy_file(source_path, target_path, filestat.st_mode);
            else if (S_ISLNK(filestat.st_mode))
            {
                char link_target[MAX_PATH];
                ssize_t length = readlink(source_path, link_target, MAX_PATH - 1);  // na co wskazuje link
                if (length == -1)
                    ERR("readlink");
                link_target[length] = '\0';
                char source_root_abs[MAX_PATH];
                char target_root_abs[MAX_PATH];
                if (!realpath(source_root, source_root_abs))
                    ERR("realpath");
                if (!realpath(target_root, target_root_abs))
                    ERR("realpath");

                if (strncmp(link_target, source_root_abs, strlen(source_root_abs)) == 0 &&
                    (link_target[strlen(source_root_abs)] == '/' ||
                     link_target[strlen(source_root_abs)] == '\0'))  // czy cel linka jest w zrodle
                {
                    const char *relative_path = link_target + strlen(source_root_abs);
                    if (relative_path[0] == '/')  // przesuwamy po slashu bo i tak bedzie
                        relative_path++;

                    size_t needed_length = strlen(target_root_abs) + strlen(relative_path) + 2;
                    if (MAX_PATH > needed_length)
                        needed_length = MAX_PATH;
                    char new_link_target[needed_length];
                    snprintf(new_link_target, needed_length, "%s/%s", target_root_abs, relative_path);
                    if (symlink(new_link_target, target_path))
                        ERR("symlink");
                }
                else
                {
                    if (symlink(link_target, target_path))
                        ERR("symlink");
                }
            }
        }
    } while (dp != NULL);

    if (errno != 0)
        ERR("readdir");
    if (closedir(d))
        ERR("closedir");

    return EXIT_SUCCESS;
}
