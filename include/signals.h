#ifndef BRSH_SIGNALS_H
#define BRSH_SIGNALS_H

// Configura o shell para ignorar SIGINT/SIGQUIT; retorna 0 ou -1 em falha de sigaction.
int brsh_setup_signals(void);

// Restaura SIGINT/SIGQUIT no filho antes de execvp; retorna 0 em sucesso ou -1 em falha.
int brsh_reset_child_signals(void);

#endif
