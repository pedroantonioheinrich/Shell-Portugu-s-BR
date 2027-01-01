#ifndef BRSH_PARSER_H
#define BRSH_PARSER_H

#include <stddef.h>

typedef enum {
    BRSH_REDIR_INPUT,
    BRSH_REDIR_OUTPUT,
    BRSH_REDIR_APPEND,
    BRSH_REDIR_ERROR,
    BRSH_REDIR_ERROR_APPEND,
    BRSH_REDIR_ERROR_TO_OUTPUT
} brsh_redirection_kind;

typedef struct {
    brsh_redirection_kind kind;
    char *target;
} brsh_redirection;

typedef struct {
    char **argv;
    brsh_redirection *redirections;
    size_t redirection_count;
} brsh_simple_command;

typedef struct {
    brsh_simple_command *commands;
    size_t command_count;
} brsh_pipeline;

typedef enum {
    BRSH_LIST_NONE,
    BRSH_LIST_SEQUENCE,
    BRSH_LIST_AND,
    BRSH_LIST_OR
} brsh_list_operator;

typedef struct {
    brsh_pipeline *pipelines;
    brsh_list_operator *operators;
    size_t pipeline_count;
} brsh_command_line;

// Resultados possíveis do parser: erro léxico, linha vazia ou comando pronto.
enum brsh_parse_result {
    BRSH_PARSE_ERROR = -1,
    BRSH_PARSE_EMPTY = 0,
    BRSH_PARSE_COMMAND = 1
};

// Separa line em argumentos e preenche command; distingue linha vazia e erro léxico.
// Exemplo: "IMPRIMIR oi" resulta em BRSH_PARSE_COMMAND.
int brsh_parse_line(char *line, brsh_command_line *command_line);

// Libera toda a árvore alocada pelo parser.
void brsh_free_command_line(brsh_command_line *command_line);

#endif