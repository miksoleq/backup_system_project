#ifndef PARSING_H
#define PARSING_H

#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ERR(source) \
    (fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), perror(source), kill(0, SIGKILL), exit(EXIT_FAILURE))

void trim_quotes(char* str);

void free_args(char** argv, int argc);

char** command_line_parsing(const char* line, int* argc);

#endif
