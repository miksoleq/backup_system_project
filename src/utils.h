#ifndef UTILS_H
#define UTILS_H

#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include "backup.h"

struct Pair
{
    char* source;
    char* target;
    pid_t pid;
};

void check_dead_processes(struct Pair* pairs, int* pair_count);
void print_pairs(struct Pair* pairs, int pair_count);
void remove_pairs(char** argv, int argc, char* source_to_remove, int* pair_count, struct Pair* pairs);
void free_pairs(struct Pair* pairs, int pair_count);

#endif
