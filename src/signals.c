#define _GNU_SOURCE
#include "signals.h"

#define ERR(source) \
    (fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), perror(source), kill(0, SIGKILL), exit(EXIT_FAILURE))

volatile sig_atomic_t last_signal = 0;

void sethandler(void (*f)(int), int sigNo)
{
    struct sigaction act;
    memset(&act, 0, sizeof(struct sigaction));
    act.sa_handler = f;

    if (-1 == sigaction(sigNo, &act, NULL))
        ERR("sigaction");
}

void sig_handler(int sig) { last_signal = sig; }

void set_signal_mask()
{
    sigset_t new_mask;
    if (sigfillset(&new_mask) == -1)
        ERR("sigfillset");
    if (sigdelset(&new_mask, SIGTERM) == -1)
        ERR("sigdelset");
    if (sigdelset(&new_mask, SIGINT) == -1)
        ERR("sigdelset");
    if (sigprocmask(SIG_SETMASK, &new_mask, NULL) == -1)
        ERR("sigprocmask");
}
