#ifndef SIGNALS_H
#define SIGNALS_H

#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define ERR(source) \
    (fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), perror(source), kill(0, SIGKILL), exit(EXIT_FAILURE))

extern volatile sig_atomic_t last_signal;

void sethandler(void (*f)(int), int sigNo);
void sig_handler(int sig);
void set_signal_mask();

#endif
