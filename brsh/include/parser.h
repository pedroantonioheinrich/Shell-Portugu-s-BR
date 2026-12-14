#ifndef BRSH_PARSER_H
#define BRSH_PARSER_H

#include <stddef.h>

// Representa um comando: argv contém nome/argumentos e argc conta os elementos.
// As strings pertencem à linha original; apenas o vetor argv é alocado à parte.
typedef struct {
    char **argv;
    size_t argc;
} brsh_command;

// Resultados possíveis do parser: erro léxico, linha vazia ou comando pronto.
enum brsh_parse_result {
    BRSH_PARSE_ERROR = -1,
    BRSH_PARSE_EMPTY = 0,
    BRSH_PARSE_COMMAND = 1
};

// Separa line em argumentos e preenche command; distingue linha vazia e erro léxico.
// Exemplo: "IMPRIMIR oi" resulta em BRSH_PARSE_COMMAND.
int brsh_parse_line(char *line, brsh_command *command);

// Libera argv e zera os campos; não libera a linha que contém as strings.
void brsh_free_command(brsh_command *command);

#endif