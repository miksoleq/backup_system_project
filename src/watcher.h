#ifndef WATCHER_H
#define WATCHER_H

#include <dirent.h>
#include <fcntl.h>
#include <ftw.h>
#include <limits.h>
#include <linux/limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <unistd.h>
#include "backup.h"

#define MAX_WATCHES 8192
#define EVENT_BUF_LEN (64 * (sizeof(struct inotify_event) + NAME_MAX + 1))
#define MAXFD 20

struct Watch
{
    int wd;      // key
    char *path;  // value
};
struct WatchMap
{
    struct Watch watch_map[MAX_WATCHES];
    int watch_count;
};

void add_to_map(struct WatchMap *map, int wd, const char *path);
struct Watch *find_watch(struct WatchMap *map, int wd);
void remove_from_map(struct WatchMap *map, int wd);
void add_watch_recursive(int notify_fd, struct WatchMap *map, const char *base_path);

void update_watch_paths(struct WatchMap *map, const char *old_path, const char *new_path);
char *joinpath(char *dest, size_t dest_size, const char *base, const char *name);
int remove_recursive(const char *path, const struct stat *sb, int typeflag, struct FTW *ftwbuf);
void replace_prefix(const char *path, const char *oldprefix, const char *newprefix, char *out, size_t outlen);

void start_monitoring(const char *source, const char *target);

#endif
