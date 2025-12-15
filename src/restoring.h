#ifndef RESTORING_H
#define RESTORING_H

#include <asm-generic/errno-base.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include "backup.h"
#include "watcher.h"

#define MAX_PATH 4096

void join_path(char *dst, size_t size, const char *path1, const char *path2);
void restore_directory(const char *source_root, const char *backup_root);
void restore_full(const char *source_path, const char *backup_path);

#endif
