#ifndef BRSH_EXECUTOR_H
#define BRSH_EXECUTOR_H

#include <stdbool.h>

// Executa args como built-in ou programa externo e retorna seu status de saída.
// should_exit informa separadamente se o comando pediu para encerrar o shell.
int brsh_execute(char **args, int last_status, bool *should_exit);

// Executa args em um filho com execvp, espera e retorna o status POSIX normalizado.
int brsh_launch(char **args);

#endif