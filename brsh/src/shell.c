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

static int brsh_argument_count;
static char **brsh_arguments;

static const char *brsh_positional_argument(size_t index) {
    if (index == 0) {
        return brsh_argument_count > 0 ? brsh_arguments[0] : "brsh";
    }
    if (brsh_argument_count > (int)index) {
        return brsh_arguments[index];
    }
    return "";
}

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

// Expande parâmetros fora de aspas simples, preservando aspas para o lexer.
static int brsh_expand_parameters(char **line, int last_status) {
    size_t input_length = strlen(*line);
    size_t capacity = input_length + 64;
    char *output = malloc(capacity);
    if (output == NULL) {
        return -1;
    }
    size_t output_length = 0;
    char quote = '\0';

    for (size_t i = 0; i < input_length; i++) {
        char character = (*line)[i];
        if (quote == '\'') {
            output[output_length++] = character;
            if (character == '\'') {
                quote = '\0';
            }
            continue;
        }
        if (character == '\\' && i + 1 < input_length) {
            output[output_length++] = character;
            output[output_length++] = (*line)[++i];
            continue;
        }
        if (character == '\'' || character == '"') {
            if (quote == character) {
                quote = '\0';
            } else if (quote == '\0') {
                quote = character;
            }
            output[output_length++] = character;
            continue;
        }
        if (character != '$' || i + 1 >= input_length) {
            output[output_length++] = character;
            continue;
        }

        const char *value = NULL;
        char temporary[32];
        size_t consumed = 0;
        char name[256];
        if ((*line)[i + 1] == '{') {
            size_t end = i + 2;
            while (end < input_length && (*line)[end] != '}') {
                end++;
            }
            if (end >= input_length) {
                free(output);
                errno = EINVAL;
                return -1;
            }
            size_t name_length = end - i - 2;
            if (name_length >= sizeof(name)) {
                free(output);
                errno = ENAMETOOLONG;
                return -1;
            }
            memcpy(name, *line + i + 2, name_length);
            name[name_length] = '\0';
            value = getenv(name);
            consumed = name_length + 3;
        } else if ((*line)[i + 1] == '?') {
            snprintf(temporary, sizeof(temporary), "%d", last_status);
            value = temporary;
            consumed = 2;
        } else if ((*line)[i + 1] == '$') {
            snprintf(temporary, sizeof(temporary), "%ld", (long)getpid());
            value = temporary;
            consumed = 2;
        } else if (isdigit((unsigned char)(*line)[i + 1])) {
            value = brsh_positional_argument((size_t)((*line)[i + 1] - '0'));
            consumed = 2;
        } else {
            size_t end = i + 1;
            while (end < input_length &&
                   (isalnum((unsigned char)(*line)[end]) ||
                    (*line)[end] == '_')) {
                end++;
            }
            size_t name_length = end - i - 1;
            if (name_length >= sizeof(name)) {
                free(output);
                errno = ENAMETOOLONG;
                return -1;
            }
            memcpy(name, *line + i + 1, name_length);
            name[name_length] = '\0';
            value = getenv(name);
            consumed = name_length + 1;
        }

        if (value == NULL) {
            value = "";
        }
        size_t value_length = strlen(value);
        if (output_length + value_length + 2 > capacity) {
            while (capacity < output_length + value_length + 2) {
                capacity *= 2;
            }
            char *grown = realloc(output, capacity);
            if (grown == NULL) {
                free(output);
                return -1;
            }
            output = grown;
        }
        memcpy(output + output_length, value, value_length);
        output_length += value_length;
        i += consumed - 1;
    }
    output[output_length] = '\0';
    free(*line);
    *line = output;
    return 0;
}

// Executa linhas interativas ou scripts sem prompt, preservando o status final.
int brsh_run(int argc, char **argv) {
    brsh_argument_count = argc;
    brsh_arguments = argv;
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

        if (brsh_expand_parameters(&line, last_status) == -1) {
            brsh_report_error("NÃO FOI POSSÍVEL EXPANDIR O CÓDIGO DO ÚLTIMO COMANDO",
                              NULL);
            free(line);
            return EXIT_FAILURE;
        }

        brsh_command_line command_line;
        int parse_result = brsh_parse_line(line, &command_line);

        if (parse_result == BRSH_PARSE_COMMAND) {
            bool should_exit = false;
            last_status = brsh_execute_command_line(&command_line, last_status,
                                                    &should_exit);
            brsh_free_command_line(&command_line);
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
