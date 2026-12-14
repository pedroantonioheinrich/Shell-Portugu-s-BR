#include "shell.h"

#include "executor.h"
#include "errors.h"
#include "history.h"
#include "lexer.h"
#include "parser.h"
#include "signals.h"

#include <errno.h>
#include <ctype.h>
#include <pwd.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static size_t brsh_text_columns(const char *text) {
    size_t columns = 0;
    for (const unsigned char *cursor = (const unsigned char *)text;
         *cursor != '\0'; cursor++) {
        if (*cursor < 0x80 || (*cursor & 0xC0) != 0x80) {
            columns++;
        }
    }
    return columns;
}

// Exibe o prompt e retorna sua largura visual aproximada em colunas.
static size_t brsh_print_prompt(void) {
    struct passwd *user = getpwuid(getuid());

    if (user == NULL) {
        fprintf(stderr, "AVISO: NÃO FOI POSSÍVEL IDENTIFICAR O USUÁRIO ATUAL. "
                        "SERÁ EXIBIDO UM NOME GENÉRICO NA LINHA DE COMANDO.\n");
        const char *fallback = "(BR)SH > ";
        fputs(fallback, stdout);
        fflush(stdout);
        return brsh_text_columns(fallback);
    } else {
        const char *suffix = "@(BR)SH > ";
        for (const unsigned char *character =
                 (const unsigned char *)user->pw_name;
             *character != '\0'; character++) {
            putchar(toupper(*character));
        }
        fputs(suffix, stdout);
        fflush(stdout);
        return brsh_text_columns(user->pw_name) + brsh_text_columns(suffix);
    }
}

// Expande somente "$?" fora de aspas simples, preservando a linha para o lexer.
static int brsh_expand_last_status(char **line, int last_status) {
    size_t length = strlen(*line);
    size_t substitutions = 0;
    char quote = '\0';

    for (size_t i = 0; i < length; i++) {
        char character = (*line)[i];

        if (quote == '\'') {
            if (character == '\'') {
                quote = '\0';
            }
        } else if (character == '\\' && i + 1 < length) {
            i++;
        } else if (quote == '"' && character == '$' &&
                   i + 1 < length && (*line)[i + 1] == '?') {
            substitutions++;
            i++;
        } else if (quote != '\0') {
            if (character == quote) {
                quote = '\0';
            }
        } else if (character == '\'' || character == '"') {
            quote = character;
        } else if (character == '$' && i + 1 < length && (*line)[i + 1] == '?') {
            substitutions++;
            i++;
        }
    }

    if (substitutions == 0) {
        return 0;
    }

    if (length == SIZE_MAX || substitutions > SIZE_MAX - length - 1) {
        errno = ENOMEM;
        return -1;
    }

    char *expanded = malloc(length + substitutions + 1);
    if (expanded == NULL) {
        return -1;
    }

    char status_text[4];
    int status_length = snprintf(status_text, sizeof(status_text), "%d", last_status);
    if (status_length < 0 || (size_t)status_length >= sizeof(status_text)) {
        free(expanded);
        errno = EOVERFLOW;
        return -1;
    }

    size_t output = 0;
    quote = '\0';
    for (size_t i = 0; i < length; i++) {
        char character = (*line)[i];

        if (quote == '\'') {
            if (character == '\'') {
                quote = '\0';
            }
            expanded[output++] = character;
        } else if (character == '\\' && i + 1 < length) {
            expanded[output++] = character;
            expanded[output++] = (*line)[++i];
        } else if (quote == '"' && character == '$' &&
                   i + 1 < length && (*line)[i + 1] == '?') {
            memcpy(expanded + output, status_text, (size_t)status_length);
            output += (size_t)status_length;
            i++;
        } else if (quote != '\0') {
            if (character == quote) {
                quote = '\0';
            }
            expanded[output++] = character;
        } else if (character == '\'' || character == '"') {
            quote = character;
            expanded[output++] = character;
        } else if (character == '$' && i + 1 < length && (*line)[i + 1] == '?') {
            memcpy(expanded + output, status_text, (size_t)status_length);
            output += (size_t)status_length;
            i++;
        } else {
            expanded[output++] = character;
        }
    }

    expanded[output] = '\0';
    free(*line);
    *line = expanded;
    return 0;
}

// Executa linhas interativas ou scripts sem prompt, preservando o status final.
int brsh_run(void) {
    bool interactive = isatty(STDIN_FILENO) && isatty(STDOUT_FILENO);
    if (interactive && brsh_setup_signals() == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL CONFIGURAR OS SINAIS DO SHELL", NULL);
        return EXIT_FAILURE;
    }

    int last_status = 0;
    for (;;) {
        size_t prompt_columns = 0;
        if (interactive) {
            prompt_columns = brsh_print_prompt();
        }
        char *line = brsh_read_line(interactive, prompt_columns);
        if (line == NULL) {
            // NULL pode ser EOF ou erro de leitura; ferror(stdin) diferencia os casos.
            if (ferror(stdin)) {
                brsh_report_error("NÃO FOI POSSÍVEL LER A ENTRADA PADRÃO", NULL);
                return EXIT_FAILURE;
            }
            break;
        }

        if (brsh_history_add(line) == -1) {
            brsh_report_error("NÃO FOI POSSÍVEL GUARDAR O COMANDO NO HISTÓRICO",
                              NULL);
            free(line);
            return EXIT_FAILURE;
        }

        if (brsh_expand_last_status(&line, last_status) == -1) {
            brsh_report_error("NÃO FOI POSSÍVEL EXPANDIR O CÓDIGO DO ÚLTIMO COMANDO",
                              NULL);
            free(line);
            return EXIT_FAILURE;
        }

        brsh_command command;
        int parse_result = brsh_parse_line(line, &command);

        if (parse_result == BRSH_PARSE_COMMAND) {
            bool should_exit = false;
            last_status = brsh_execute(command.argv, last_status, &should_exit);
            brsh_free_command(&command);
            free(line);
            if (should_exit) {
                return last_status;
            }
            continue;
        }
        if (parse_result == BRSH_PARSE_ERROR) {
            last_status = 2;
        }
        free(line);
    }

    return last_status;
}
