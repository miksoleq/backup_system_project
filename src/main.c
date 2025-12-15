#define _GNU_SOURCE
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "backup.h"
#include "parsing.h"
#include "restoring.h"
#include "signals.h"
#include "utils.h"
#include "watcher.h"

#define ERR(source) \
    (fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), perror(source), kill(0, SIGKILL), exit(EXIT_FAILURE))

int main()
{
    printf(
        "Available commands: \n-add <source path> <target paths>\n-end <source path> <target paths>\n-list\n"
        "-restore <source path> <target path>\n-exit\n\n");
    char* line = NULL;
    size_t len = 0;
    set_signal_mask();
    sethandler(sig_handler, SIGTERM);
    sethandler(sig_handler, SIGINT);
    struct Pair* pairs = NULL;
    int pair_count = 0;
    while (last_signal == 0)
    {
        check_dead_processes(pairs, &pair_count);

        printf(">");
        errno = 0;
        ssize_t bytes_read = getline(&line, &len, stdin);

        check_dead_processes(pairs, &pair_count);

        if (last_signal)
            break;
        if (bytes_read == -1 && errno)
            ERR("getline");
        if (bytes_read == -1)
            break;

        line[strcspn(line, "\n")] = '\0';
        int argc;
        char** argv = command_line_parsing(line, &argc);
        if (argc == 0)
        {
            free_args(argv, argc);
            continue;
        }
        if (!strcmp(argv[0], "add"))  // add
        {
            if (argc == 1)
            {
                printf("Missing source path!\n\n");
                free_args(argv, argc);
                continue;
            }
            if (argc == 2)
            {
                printf("Missing target paths!\n\n");
                free_args(argv, argc);
                continue;
            }
            int error_detected = 0;
            if (!dir_exists(argv[1]))
            {
                error_detected = 1;
                printf("An argument you passed to add is not a folder or does not exist!\n\n");
            }
            for (int i = 1; i < argc; i++)
            {
                for (int j = i + 1; j < argc; j++)
                {
                    if (strcmp(argv[i], argv[j]) == 0)
                    {
                        error_detected = 1;
                        printf("Cannot make multiple copies into one dir: [%s]!\n\n", argv[i]);
                        break;
                    }
                }
            }
            for (int i = 2; i < argc && error_detected == 0; i++)
            {
                if (!is_dir_empty(argv[i]))
                {
                    printf("Cannot copy into a non empty dir: [%s]!\n\n", argv[i]);
                    error_detected = 1;
                    break;
                }
                if (is_subdir_of_source(argv[1], argv[i]))
                {
                    printf("Cannot copy into subdir [%s] of source!\n\n", argv[i]);
                    error_detected = 1;
                    break;
                }
            }
            if (!error_detected)
            {
                for (int i = 2; i < argc; i++)
                {
                    struct Pair* temp = realloc(pairs, sizeof(struct Pair) * (pair_count + 1));
                    if (!temp)
                        ERR("realloc");
                    pairs = temp;
                    pairs[pair_count].source = strdup(argv[1]);
                    pairs[pair_count].target = strdup(argv[i]);
                    if (!pairs[pair_count].source || !pairs[pair_count].target)
                        ERR("strdup");
                    printf("Starting a backup copy of [%s] in [%s]\n\n", argv[1], argv[i]);
                    pid_t pid = fork();
                    switch (pid)
                    {
                        case -1:
                            ERR("fork");
                            break;
                        case 0:
                            // printf("Started monitoring in process: %d\n", getpid());
                            copy_dir(argv[1], argv[i], argv[1], argv[i]);
                            start_monitoring(argv[1], argv[i]);
                            free_args(argv, argc);
                            exit(EXIT_SUCCESS);
                            break;
                        default:
                            pairs[pair_count].pid = pid;
                            pair_count++;
                            break;
                    }
                }
            }

            free_args(argv, argc);
            continue;
        }
        else if (!strcmp(argv[0], "end"))
        {
            if (argc < 3)
            {
                printf("Usage: end <source path> <target paths...>\n\n");
                free_args(argv, argc);
                continue;
            }
            remove_pairs(argv, argc, argv[1], &pair_count, pairs);

            free_args(argv, argc);
            continue;
        }

        else if (!strcmp(argv[0], "list"))
        {
            if (argc != 1)
            {
                printf("'list' command does not take arguments!\n\n");
                free_args(argv, argc);
                continue;
            }
            print_pairs(pairs, pair_count);
            free_args(argv, argc);
            continue;
        }

        else if (!strcmp(argv[0], "restore"))
        {
            if (argc != 3)
            {
                printf("'restore' function takes two arguments!\n\n");
                free_args(argv, argc);
                continue;
            }
            restore_full(argv[1], argv[2]);
            free_args(argv, argc);
            continue;
        }
        else if (!strcmp(argv[0], "exit"))
        {
            if (argc != 1)
            {
                printf("'exit' command does not take arguments!\n\n");
                free_args(argv, argc);
                continue;
            }
            free_args(argv, argc);
            break;
        }
        else
        {
            printf("Unknown command!\n\n");
            free_args(argv, argc);
            continue;
        }
    }

    printf("Ending program...\n");
    for (int i = 0; i < pair_count; i++)
    {
        if (pairs[i].pid > 0)
        {
            if (kill(pairs[i].pid, SIGTERM))
                ERR("kill");
        }
    }
    if (line)
        free(line);
    free_pairs(pairs, pair_count);
    errno = 0;
    while (1)
    {
        pid_t wpid = wait(NULL);
        if (wpid == -1)
        {
            if (errno == EINTR)
                continue;
            if (errno == ECHILD)
                break;
            ERR("wait");
        }
    }
    return EXIT_SUCCESS;
}
