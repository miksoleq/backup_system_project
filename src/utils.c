#define _GNU_SOURCE
#include "utils.h"

void print_pairs(struct Pair* pairs, int pair_count)
{
    printf("Current copies:\n");
    for (int i = 0; i < pair_count; i++)
    {
        printf("%s ------> %s\n", pairs[i].source, pairs[i].target);
    }
    printf("\n");
}

void check_dead_processes(struct Pair* pairs, int* pair_count)
{
    pid_t pid;

    while ((pid = waitpid(-1, NULL, WNOHANG)) > 0)
    {
        // szukamy pary
        int found_index = -1;
        for (int i = 0; i < *pair_count; i++)
        {
            if (pairs[i].pid == pid)
            {
                found_index = i;
                break;
            }
        }

        if (found_index != -1)
        {
            if (pairs[found_index].source)
                free(pairs[found_index].source);
            if (pairs[found_index].target)
                free(pairs[found_index].target);

            if (found_index != *pair_count - 1)
            {
                pairs[found_index] = pairs[*pair_count - 1];
            }
            (*pair_count)--;
        }
    }
}

void remove_pairs(char** argv, int argc, char* source_to_remove, int* pair_count, struct Pair* pairs)
{
    for (int i = 2; i < argc; i++)
    {
        char* target_to_remove = argv[i];
        int found_index = -1;
        for (int j = 0; j < *pair_count; j++)
        {
            if (strcmp(pairs[j].source, source_to_remove) == 0 && strcmp(pairs[j].target, target_to_remove) == 0)
            {
                found_index = j;
                break;
            }
        }

        if (found_index != -1)
        {
            printf("Stopping synchronization for pair: %s -> %s\n\n", pairs[found_index].source,
                   pairs[found_index].target);
            if (kill(pairs[found_index].pid, SIGTERM))
                ERR("kill");

            waitpid(pairs[found_index].pid, NULL, 0);

            if (pairs[found_index].source)
                free(pairs[found_index].source);
            if (pairs[found_index].target)
                free(pairs[found_index].target);

            if (found_index != *pair_count - 1)
            {
                pairs[found_index] = pairs[*pair_count - 1];
            }
            *pair_count = *pair_count - 1;
        }
        else
        {
            printf("Pair not found: %s -> %s\n\n", source_to_remove, target_to_remove);
        }
    }
}

void free_pairs(struct Pair* pairs, int pair_count)
{
    if (pairs)
    {
        for (int i = 0; i < pair_count; i++)
        {
            if (pairs[i].source)
                free(pairs[i].source);
            if (pairs[i].target)
                free(pairs[i].target);
        }
        free(pairs);
    }
}
