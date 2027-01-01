#include "parser.h"

#include "errors.h"

#include <ctype.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    BRSH_TOKEN_WORD,
    BRSH_TOKEN_PIPE,
    BRSH_TOKEN_SEQUENCE,
    BRSH_TOKEN_AND,
    BRSH_TOKEN_OR,
    BRSH_TOKEN_REDIR_IN,
    BRSH_TOKEN_REDIR_OUT,
    BRSH_TOKEN_REDIR_APPEND,
    BRSH_TOKEN_REDIR_ERROR,
    BRSH_TOKEN_REDIR_ERROR_APPEND,
    BRSH_TOKEN_ERROR_TO_OUTPUT
} brsh_token_type;

typedef struct {
    brsh_token_type type;
    char *text;
    size_t position;
} brsh_token;

static char *brsh_duplicate(const char *text) {
    char *copy = strdup(text);
    if (copy == NULL) {
        brsh_report_error("NÃO FOI POSSÍVEL RESERVAR MEMÓRIA PARA O COMANDO",
                          NULL);
    }
    return copy;
}

static void brsh_add_token(brsh_token **tokens, size_t *count, size_t *capacity,
                           brsh_token token) {
    if (*count == *capacity) {
        size_t new_capacity = *capacity == 0 ? 16 : *capacity * 2;
        brsh_token *grown = realloc(*tokens, new_capacity * sizeof(*grown));
        if (grown == NULL) {
            brsh_report_error("NÃO FOI POSSÍVEL RESERVAR MEMÓRIA PARA TOKENS",
                              NULL);
            exit(EXIT_FAILURE);
        }
        *tokens = grown;
        *capacity = new_capacity;
    }
    (*tokens)[(*count)++] = token;
}

static void brsh_free_tokens(brsh_token *tokens, size_t count) {
    for (size_t i = 0; i < count; i++) {
        free(tokens[i].text);
    }
    free(tokens);
}

// Converte a linha em palavras e operadores próprios, removendo aspas válidas.
static int brsh_tokenize(char *line, brsh_token **tokens_out,
                         size_t *count_out) {
    brsh_token *tokens = NULL;
    size_t count = 0;
    size_t capacity = 0;
    size_t position = 0;

    while (line[position] != '\0') {
        while (isspace((unsigned char)line[position])) {
            position++;
        }
        if (line[position] == '\0') {
            break;
        }

        size_t operator_position = position;
        brsh_token_type operator_type = BRSH_TOKEN_WORD;
        if (strncmp(line + position, "&&", 2) == 0) {
            operator_type = BRSH_TOKEN_AND;
            position += 2;
        } else if (strncmp(line + position, "||", 2) == 0) {
            operator_type = BRSH_TOKEN_OR;
            position += 2;
        } else if (line[position] == '|') {
            operator_type = BRSH_TOKEN_PIPE;
            position++;
        } else if (line[position] == ';') {
            operator_type = BRSH_TOKEN_SEQUENCE;
            position++;
        } else if (strncmp(line + position, "2>&1", 4) == 0) {
            operator_type = BRSH_TOKEN_ERROR_TO_OUTPUT;
            position += 4;
        } else if (strncmp(line + position, "2>>", 3) == 0) {
            operator_type = BRSH_TOKEN_REDIR_ERROR_APPEND;
            position += 3;
        } else if (strncmp(line + position, "2>", 2) == 0) {
            operator_type = BRSH_TOKEN_REDIR_ERROR;
            position += 2;
        } else if (line[position] == '>') {
            if (line[position + 1] == '>') {
                operator_type = BRSH_TOKEN_REDIR_APPEND;
                position += 2;
            } else {
                operator_type = BRSH_TOKEN_REDIR_OUT;
                position++;
            }
        } else if (line[position] == '<') {
            operator_type = BRSH_TOKEN_REDIR_IN;
            position++;
        }

        if (operator_type != BRSH_TOKEN_WORD) {
            brsh_add_token(&tokens, &count, &capacity,
                           (brsh_token){operator_type, NULL, operator_position});
            continue;
        }

        size_t start = position;
        char *word = malloc(strlen(line + position) + 1);
        if (word == NULL) {
            brsh_free_tokens(tokens, count);
            brsh_report_error("NÃO FOI POSSÍVEL RESERVAR MEMÓRIA PARA UMA PALAVRA",
                              NULL);
            return -1;
        }
        size_t output = 0;
        char quote = '\0';
        bool had_word = false;
        while (line[position] != '\0') {
            char character = line[position];
            if (quote == '\'') {
                if (character == '\'') {
                    quote = '\0';
                    had_word = true;
                    position++;
                } else {
                    word[output++] = character;
                    position++;
                }
                continue;
            }
            if (quote == '"') {
                if (character == '"') {
                    quote = '\0';
                    had_word = true;
                    position++;
                } else if (character == '\\' && line[position + 1] != '\0') {
                    position++;
                    word[output++] = line[position++];
                } else {
                    word[output++] = character;
                    position++;
                }
                continue;
            }
            if (character == '\'' || character == '"') {
                quote = character;
                had_word = true;
                position++;
            } else if (isspace((unsigned char)character) ||
                       character == ';' || character == '|' ||
                       character == '<' || character == '>') {
                break;
            } else if (character == '&' && line[position + 1] == '&') {
                break;
            } else if (character == '&' && line[position + 1] == '|') {
                break;
            } else if (character == '\\') {
                if (line[position + 1] == '\0') {
                    free(word);
                    brsh_free_tokens(tokens, count);
                    fprintf(stderr, "ERRO DE SINTAXE NA POSIÇÃO %zu: BARRA "
                                    "INVERTIDA SEM CARACTERE SEGUINTE.\n", start);
                    return -1;
                }
                position++;
                word[output++] = line[position++];
                had_word = true;
            } else {
                word[output++] = character;
                position++;
                had_word = true;
            }
        }
        if (quote != '\0') {
            free(word);
            brsh_free_tokens(tokens, count);
            fprintf(stderr, "ERRO DE SINTAXE NA POSIÇÃO %zu: ASPAS SEM "
                            "FECHO. ERRO DE SINTAXE: HÁ ASPAS SEM PAR "
                            "FECHADOR.\n", start);
            return -1;
        }
        word[output] = '\0';
        if (had_word || output > 0) {
            brsh_add_token(&tokens, &count, &capacity,
                           (brsh_token){BRSH_TOKEN_WORD, brsh_duplicate(word),
                                        start});
        }
        free(word);
    }

    *tokens_out = tokens;
    *count_out = count;
    return 0;
}

static void brsh_free_command_line_contents(brsh_command_line *command_line) {
    if (command_line == NULL) {
        return;
    }
    for (size_t i = 0; i < command_line->pipeline_count; i++) {
        brsh_pipeline *pipeline = &command_line->pipelines[i];
        for (size_t j = 0; j < pipeline->command_count; j++) {
            brsh_simple_command *command = &pipeline->commands[j];
            for (size_t k = 0; command->argv != NULL && command->argv[k] != NULL; k++) {
                free(command->argv[k]);
            }
            free(command->argv);
            for (size_t k = 0; k < command->redirection_count; k++) {
                free(command->redirections[k].target);
            }
            free(command->redirections);
        }
        free(pipeline->commands);
    }
    free(command_line->pipelines);
    free(command_line->operators);
    command_line->pipelines = NULL;
    command_line->operators = NULL;
    command_line->pipeline_count = 0;
}

void brsh_free_command_line(brsh_command_line *command_line) {
    brsh_free_command_line_contents(command_line);
}

static char **brsh_duplicate_words(brsh_token *tokens, size_t begin,
                                   size_t end) {
    size_t count = 0;
    for (size_t i = begin; i < end; i++) {
        if (tokens[i].type == BRSH_TOKEN_WORD) {
            count++;
        }
    }
    char **argv = calloc(count + 1, sizeof(*argv));
    if (argv == NULL) {
        return NULL;
    }
    size_t output = 0;
    for (size_t i = begin; i < end; i++) {
        if (tokens[i].type == BRSH_TOKEN_WORD) {
            argv[output++] = brsh_duplicate(tokens[i].text);
        }
    }
    return argv;
}

int brsh_parse_line(char *line, brsh_command_line *command_line) {
    memset(command_line, 0, sizeof(*command_line));
    brsh_token *tokens = NULL;
    size_t token_count = 0;
    if (brsh_tokenize(line, &tokens, &token_count) == -1) {
        return BRSH_PARSE_ERROR;
    }
    if (token_count == 0) {
        brsh_free_tokens(tokens, token_count);
        return BRSH_PARSE_EMPTY;
    }

    size_t pipeline_capacity = 4;
    command_line->pipelines = calloc(pipeline_capacity,
                                     sizeof(*command_line->pipelines));
    command_line->operators = calloc(pipeline_capacity,
                                     sizeof(*command_line->operators));
    if (command_line->pipelines == NULL || command_line->operators == NULL) {
        brsh_free_tokens(tokens, token_count);
        return BRSH_PARSE_ERROR;
    }

    size_t token_index = 0;
    brsh_pipeline *pipeline = &command_line->pipelines[0];
    pipeline->commands = calloc(4, sizeof(*pipeline->commands));
    if (pipeline->commands == NULL) {
        brsh_free_tokens(tokens, token_count);
        brsh_free_command_line(command_line);
        return BRSH_PARSE_ERROR;
    }
    size_t command_count = 0;
    size_t command_capacity = 4;
    brsh_simple_command *command = &pipeline->commands[0];
    char **argv = NULL;
    size_t argv_count = 0;
    size_t argv_capacity = 8;
    argv = calloc(argv_capacity, sizeof(*argv));
    brsh_redirection *redirections = NULL;
    size_t redirection_count = 0;

    while (token_index < token_count) {
        brsh_token token = tokens[token_index];
        if (token.type == BRSH_TOKEN_WORD) {
            if (argv_count + 1 >= argv_capacity) {
                argv_capacity *= 2;
                argv = realloc(argv, argv_capacity * sizeof(*argv));
            }
            argv[argv_count++] = brsh_duplicate(token.text);
            token_index++;
            continue;
        }

        if (token.type >= BRSH_TOKEN_REDIR_IN &&
            token.type <= BRSH_TOKEN_ERROR_TO_OUTPUT) {
            if (token.type == BRSH_TOKEN_ERROR_TO_OUTPUT) {
                redirections = realloc(redirections,
                                       (redirection_count + 1) * sizeof(*redirections));
                redirections[redirection_count++] =
                    (brsh_redirection){BRSH_REDIR_ERROR_TO_OUTPUT, brsh_duplicate("1")};
            } else {
                if (token_index + 1 >= token_count ||
                    tokens[token_index + 1].type != BRSH_TOKEN_WORD) {
                    fprintf(stderr, "ERRO DE SINTAXE NA POSIÇÃO %zu: "
                                    "REDIRECIONAMENTO SEM DESTINO.\n",
                            token.position);
                    brsh_free_tokens(tokens, token_count);
                    free(argv);
                    free(redirections);
                    brsh_free_command_line(command_line);
                    return BRSH_PARSE_ERROR;
                }
                brsh_redirection_kind kind;
                if (token.type == BRSH_TOKEN_REDIR_IN) kind = BRSH_REDIR_INPUT;
                else if (token.type == BRSH_TOKEN_REDIR_OUT) kind = BRSH_REDIR_OUTPUT;
                else if (token.type == BRSH_TOKEN_REDIR_APPEND) kind = BRSH_REDIR_APPEND;
                else if (token.type == BRSH_TOKEN_REDIR_ERROR) kind = BRSH_REDIR_ERROR;
                else kind = BRSH_REDIR_ERROR_APPEND;
                redirections = realloc(redirections,
                                       (redirection_count + 1) * sizeof(*redirections));
                redirections[redirection_count++] =
                    (brsh_redirection){kind, brsh_duplicate(tokens[token_index + 1].text)};
                token_index += 2;
            }
            if (token.type == BRSH_TOKEN_ERROR_TO_OUTPUT) {
                token_index++;
            }
            continue;
        }

        if (argv_count > 0 || redirection_count > 0) {
            argv[argv_count] = NULL;
            command->argv = argv;
            command->redirections = redirections;
            command->redirection_count = redirection_count;
            command_count++;
            argv = calloc(argv_capacity, sizeof(*argv));
            argv_count = 0;
            redirections = NULL;
            redirection_count = 0;
        }

        if (token.type == BRSH_TOKEN_PIPE) {
            if (argv_count > 0 || command_count == 0) {
                fprintf(stderr, "ERRO DE SINTAXE NA POSIÇÃO %zu: PIPELINE "
                                "MAL FORMADO.\n", token.position);
                brsh_free_tokens(tokens, token_count);
                brsh_free_command_line(command_line);
                free(argv);
                return BRSH_PARSE_ERROR;
            }
            if (command_count == command_capacity) {
                command_capacity *= 2;
                pipeline->commands = realloc(pipeline->commands,
                                             command_capacity * sizeof(*pipeline->commands));
            }
            command = &pipeline->commands[command_count];
            token_index++;
            continue;
        }

        if (command_count == 0) {
            fprintf(stderr, "ERRO DE SINTAXE NA POSIÇÃO %zu: OPERADOR SEM "
                            "COMANDO.\n", token.position);
            brsh_free_tokens(tokens, token_count);
            brsh_free_command_line(command_line);
            free(argv);
            return BRSH_PARSE_ERROR;
        }

        pipeline->command_count = command_count;
        command_line->pipeline_count++;
        if (command_line->pipeline_count == pipeline_capacity) {
            pipeline_capacity *= 2;
            command_line->pipelines = realloc(command_line->pipelines,
                                              pipeline_capacity * sizeof(*command_line->pipelines));
            command_line->operators = realloc(command_line->operators,
                                               pipeline_capacity * sizeof(*command_line->operators));
        }
        pipeline = &command_line->pipelines[command_line->pipeline_count];
        pipeline->commands = calloc(4, sizeof(*pipeline->commands));
        command_capacity = 4;
        command_count = 0;
        command = &pipeline->commands[0];
        command_line->operators[command_line->pipeline_count - 1] =
            token.type == BRSH_TOKEN_AND ? BRSH_LIST_AND :
            token.type == BRSH_TOKEN_OR ? BRSH_LIST_OR : BRSH_LIST_SEQUENCE;
        token_index++;
    }

    if (argv_count > 0 || redirection_count > 0) {
        argv[argv_count] = NULL;
        command->argv = argv;
        command->redirections = redirections;
        command->redirection_count = redirection_count;
        command_count++;
    } else {
        free(argv);
        free(redirections);
    }
    if (command_count > 0) {
        pipeline->command_count = command_count;
        command_line->pipeline_count++;
    }

    brsh_free_tokens(tokens, token_count);
    if (command_line->pipeline_count == 0) {
        brsh_free_command_line(command_line);
        return BRSH_PARSE_EMPTY;
    }
    return BRSH_PARSE_COMMAND;
}
