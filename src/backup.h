#ifndef BACKUP_H
#define BACKUP_H

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define ERR(source) \
    (fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), perror(source), kill(0, SIGKILL), exit(EXIT_FAILURE))

#define MAX_PATH 4096

#define BUF_SIZE 4096

ssize_t bulk_read(int fd, char *buf, size_t count);
ssize_t bulk_write(int fd, char *buf, size_t count);

int is_dir_empty(const char *path);
int is_subdir_of_source(const char *source, const char *target);

void copy_file(const char *source, const char *target, mode_t mode);
int copy_dir(const char *source_root, const char *target_root, const char *source, const char *target);
int dir_exists(const char *path);

#endif
