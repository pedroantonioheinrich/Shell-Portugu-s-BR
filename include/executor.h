#ifndef BRSH_EXECUTOR_H
#define BRSH_EXECUTOR_H

#include <stdbool.h>
#include <stddef.h>

#include "parser.h"

// Executa args como built-in ou programa externo e retorna seu status de saída.
// should_exit informa separadamente se o comando pediu para encerrar o shell.
int brsh_execute(char **args, int last_status, bool *should_exit);

// Executa args em um filho com execvp, espera e retorna o status POSIX normalizado.
int brsh_launch(char **args);

// Executa uma linha já convertida em pipelines e listas condicionais.
int brsh_execute_command_line(brsh_command_line *command_line,
                              int last_status, bool *should_exit);

// Retorna a quantidade de aliases portugueses para programas externos.
size_t brsh_external_alias_count(void);

// Retorna um nome português no índice informado ou NULL fora dos limites.
const char *brsh_external_alias_name(size_t index);

#endif