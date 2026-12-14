#include "signals.h"

#include <signal.h>
#include <stddef.h>

// Aplica uma disposição com sigaction e máscara vazia; o filho herda essa configuração.
static int brsh_set_signal_handler(int signal_number, void (*handler)(int)) {
    struct sigaction action = {0};
    action.sa_handler = handler;

    if (sigemptyset(&action.sa_mask) == -1) {
        return -1;
    }
    return sigaction(signal_number, &action, NULL);
}

// Ignora Ctrl+C/Ctrl+\ no shell para que os sinais não encerrem o prompt.
// executor.c restaura o comportamento padrão no filho antes de execvp.
int brsh_setup_signals(void) {
    if (brsh_set_signal_handler(SIGINT, SIG_IGN) == -1) {
        return -1;
    }
    if (brsh_set_signal_handler(SIGQUIT, SIG_IGN) == -1) {
        return -1;
    }
    return 0;
}

// Reverte no filho as duas disposições ignoradas pelo processo pai.
int brsh_reset_child_signals(void) {
    if (brsh_set_signal_handler(SIGINT, SIG_DFL) == -1) {
        return -1;
    }
    if (brsh_set_signal_handler(SIGQUIT, SIG_DFL) == -1) {
        return -1;
    }
    return 0;
}