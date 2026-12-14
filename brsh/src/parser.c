#include "parser.h"

#include "lexer.h"

#include <stdlib.h>

// Forma um comando simples a partir dos tokens; linhas vazias não são erros.
// Aspas e escapes inválidos já são diagnosticados pelo lexer.
int brsh_parse_line(char *line, brsh_command *command) {
    command->argv = brsh_lex(line);
    command->argc = 0;

    if (command->argv == NULL) {
        return BRSH_PARSE_ERROR;
    }
    if (command->argv[0] == NULL) {
        // O lexer alocou um vetor vazio; libera-o antes de retornar linha vazia.
        brsh_free_command(command);
        return BRSH_PARSE_EMPTY;
    }

    while (command->argv[command->argc] != NULL) {
        command->argc++;
    }

    return BRSH_PARSE_COMMAND;
}

// Libera argv, mas não as strings, que pertencem à linha original.
void brsh_free_command(brsh_command *command) {
    free(command->argv);
    command->argv = NULL;
    command->argc = 0;
}