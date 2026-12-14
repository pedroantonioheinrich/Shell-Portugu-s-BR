#ifndef BRSH_BUILTINS_H
#define BRSH_BUILTINS_H

#include <stdbool.h>
#include <stddef.h>

// Procura args[0] e executa o built-in; handled indica se foi reconhecido.
// Retorna o status do comando e sinaliza separadamente se "SAIR" encerra o shell.
int brsh_execute_builtin(char **args, bool *handled, bool *should_exit,
                         int last_status);

// Retorna quantos nomes de built-ins estão registrados.
size_t brsh_builtin_count(void);

// Retorna o nome no índice solicitado ou NULL se estiver fora da tabela.
// Exemplo: o índice 0 corresponde a "IR-PARA".
const char *brsh_builtin_name(size_t index);

#endif