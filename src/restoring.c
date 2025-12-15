
#define _XOPEN_SOURCE 500
#define _POSIX_C_SOURCE 200809L
#include "restoring.h"
#include "backup.h"

#define MAX_PATH 4096

void join_path(char *dst, size_t size, const char *path1, const char *path2)
{
    if (path1 == NULL || path2 == NULL)
        return;

    size_t len = strlen(path1);

    if (len == 0)
    {
        snprintf(dst, size, "%s", path2);
        return;
    }

    if (path1[len - 1] == '/')
    {
        snprintf(dst, size, "%s%s", path1, path2);
    }
    else
    {
        snprintf(dst, size, "%s/%s", path1, path2);
    }
}

void restore_directory(const char *source_root, const char *backup_root)
{
    DIR *source, *backup;
    struct dirent *dp;
    char source_path[MAX_PATH], backup_path[MAX_PATH];
    struct stat st_s, st_b;
    source = opendir(source_root);
    if (!source)
        ERR("opendir");
    // usuwanie
    do
    {
        errno = 0;
        if ((dp = readdir(source)) != NULL)
        {
            if (strcmp(dp->d_name, ".") == 0 || strcmp(dp->d_name, "..") == 0)
                continue;

            join_path(source_path, PATH_MAX, source_root, dp->d_name);
            join_path(backup_path, PATH_MAX, backup_root, dp->d_name);
            errno = 0;
            if (lstat(backup_path, &st_b))
            {
                if (errno == ENOENT)  // usuwamy plik ktorego nie ma w backupie
                {
                    if (nftw(source_path, remove_recursive, MAXFD, FTW_DEPTH | FTW_PHYS))
                        ERR("nftw");
                }
            }
            else
            {
                if (lstat(source_path, &st_s))
                    ERR("lstat");
                if ((st_b.st_mode & S_IFMT) != (st_s.st_mode & S_IFMT))
                {
                    if (nftw(source_path, remove_recursive, MAXFD, FTW_DEPTH | FTW_PHYS))
                        ERR("nftw");
                }
            }
        }
    } while (dp != NULL);
    if (errno != 0)
        ERR("readdir");
    if (closedir(source))
        ERR("closedir");

    // kopiowanie do source
    backup = opendir(backup_root);
    if (!backup)
        ERR("opendir");

    do
    {
        errno = 0;
        if ((dp = readdir(backup)) != NULL)
        {
            if (strcmp(dp->d_name, ".") == 0 || strcmp(dp->d_name, "..") == 0)
                continue;
            join_path(source_path, PATH_MAX, source_root, dp->d_name);
            join_path(backup_path, PATH_MAX, backup_root, dp->d_name);

            if (lstat(backup_path, &st_b))
                continue;
            char link_target_source[MAX_PATH];
            int exists_in_source;
            int needs_update = 1;
            if (lstat(source_path, &st_s) == 0)
                exists_in_source = 1;
            else
                exists_in_source = 0;
            if (S_ISDIR(st_b.st_mode))
            {
                if (!exists_in_source)
                {
                    mkdir(source_path, st_b.st_mode);
                }
                restore_directory(source_path, backup_path);
            }
            else if (S_ISLNK(st_b.st_mode))
            {
                char link_target[MAX_PATH];
                ssize_t length = readlink(backup_path, link_target, MAX_PATH - 1);  // na co wskazuje link
                if (length == -1)
                    ERR("readlink");
                link_target[length] = '\0';

                char final_target[MAX_PATH];

                if (strncmp(link_target, backup_root, strlen(backup_root)) == 0 &&
                    (link_target[strlen(backup_root)] == '/' ||
                     link_target[strlen(backup_root)] == '\0'))  // czy cel linka jest w backupie
                {
                    const char *relative_path = link_target + strlen(backup_root);
                    if (relative_path[0] == '/')  // przesuwamy po slashu bo i tak bedzie
                        relative_path++;

                    snprintf(final_target, MAX_PATH, "%s/%s", source_root, relative_path);
                }
                else
                {
                    strncpy(final_target, link_target, MAX_PATH);
                    final_target[MAX_PATH - 1] = '\0';
                }
                needs_update = 1;
                if (exists_in_source)
                {
                    if (S_ISLNK(st_s.st_mode))
                    {
                        ssize_t s_len = readlink(source_path, link_target_source, MAX_PATH - 1);
                        if (s_len != -1)
                        {
                            link_target_source[s_len] = '\0';
                            if (strcmp(link_target_source, final_target) ==
                                0)  // jak jest taki sam jak zamierzony to nie ruszam
                                needs_update = 0;
                        }
                        else
                            ERR("readlink");
                    }
                }
                if (needs_update)
                {
                    errno = 0;
                    if (unlink(source_path) == -1 && errno != ENOENT)
                        ERR("unlink");

                    if (symlink(final_target, source_path))
                        ERR("symlink");
                }
            }
            else if (S_ISREG(st_b.st_mode))
            {
                int needs_copy = 1;
                if (exists_in_source)
                {
                    if (st_s.st_size == st_b.st_size && st_s.st_mtim.tv_sec == st_b.st_mtim.tv_sec &&
                        st_s.st_mtim.tv_nsec == st_b.st_mtim.tv_nsec)
                        needs_copy = 0;
                }

                if (needs_copy)
                    copy_file(backup_path, source_path, st_b.st_mode);
            }
        }
    } while (dp != NULL);
    if (errno != 0)
        ERR("readdir");
    if (closedir(backup))
        ERR("closedir");
}
void restore_full(const char *source_path, const char *backup_path)
{
    char source_abs[PATH_MAX];
    char backup_abs[PATH_MAX];
    struct stat st;

    if (realpath(backup_path, backup_abs) == NULL)
        ERR("realpath");

    errno = 0;
    if (realpath(source_path, source_abs) == NULL)
    {
        if (errno != ENOENT)
            ERR("realpath");
    }

    if (stat(source_path, &st) < 0 && errno == ENOENT)
    {
        mkdir(source_path, 0755);
    }

    if (realpath(source_path, source_abs) == NULL)
    {
        if (errno != ENOENT)
            ERR("realpath");
    }

    // czy to dobre typy
    if (stat(backup_abs, &st) < 0 || !S_ISDIR(st.st_mode))
    {
        printf("Kopia zapasowa [%s] nie jest katalogiem!\n", backup_abs);
        return;
    }
    if (stat(source_abs, &st) < 0 || !S_ISDIR(st.st_mode))
    {
        printf("Cel przywracania [%s] nie jest katalogiem!\n", source_abs);
        return;
    }

    printf("Rozpoczynanie przywracania...\n");
    restore_directory(source_abs, backup_abs);
    struct timespec ts;
    ts.tv_sec = 1;
    ts.tv_nsec = 500000000;  // 0.5 s
    nanosleep(&ts, NULL);
    printf("Przywracanie zakończone.\n");
}
