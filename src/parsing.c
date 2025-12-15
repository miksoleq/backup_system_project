#define _GNU_SOURCE
#include "parsing.h"

void trim_quotes(char* str)
{
    if (!str)
        return;
    char* read = str;
    char* write = str;

    while (*read != '\0')
    {
        if (*read == '"')
        {
            read++;  // skip cudzyslowu
        }
        else
        {
            *write = *read;
            write++;
            read++;
        }
    }
    *write = '\0';
}

void free_args(char** argv, int argc)
{
    if (argv)
    {
        for (int i = 0; i < argc; i++)
        {
            if (argv[i])
                free(argv[i]);
        }
    }
    if (argv)
        free(argv);
}

char** command_line_parsing(const char* line, int* argc)
{
    int capacity = 10;
    char** argv = (char**)malloc(capacity * sizeof(char*));
    if (!argv)
        ERR("malloc");
    *argc = 0;
    char* copy = strdup(line);
    if (!copy)
    {
        free(argv);
        ERR("strdup");
    }
    char* p = copy;
    char *arg_start, *arg_end;
    while (*p != '\0')
    {
        while (*p == ' ')  // skipujemy spacje początkowe
        {
            p++;
        }
        arg_start = p;
        if (*arg_start == '\0')  // koniec linii
            break;

        if (*argc >= capacity)
        {
            int new_capacity = capacity * 2;
            char** new_argv = realloc(argv, new_capacity * sizeof(char*));

            if (!new_argv)
            {
                free_args(argv, *argc);
                free(copy);
                ERR("realloc");
            }

            argv = new_argv;
            capacity = new_capacity;
        }
        arg_end = p;
        int in_quotes = 0;

        while (*arg_end != '\0')
        {
            if (*arg_end == '"')
            {
                in_quotes = !in_quotes;
            }
            else if (*arg_end == ' ' && in_quotes == 0)
            {
                break;
            }
            arg_end++;
        }

        char temp = *arg_end;
        *arg_end = '\0';  // wycięcie argumentu
        argv[*argc] = strdup(arg_start);
        if (!argv[*argc])
            ERR("strdup");
        *arg_end = temp;
        trim_quotes(argv[*argc]);
        (*argc)++;
        p = arg_end;
    }  // glowny while

    if (copy)
        free(copy);

    return argv;
}
