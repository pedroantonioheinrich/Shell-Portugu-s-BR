#include "lexer.h"

#include "history.h"
#include "errors.h"

#include <ctype.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

// Crescimentos em blocos evitam realocar a linha a cada caractere digitado.
#define BRSH_LINE_CHUNK 128

// O vetor reserva também uma posição final para o ponteiro NULL de argv.
#define BRSH_TOKEN_INITIAL_CAPACITY 8

enum brsh_editor_key {
    BRSH_KEY_UNKNOWN = 0,
    BRSH_KEY_LEFT = 256,
    BRSH_KEY_RIGHT,
    BRSH_KEY_HOME,
    BRSH_KEY_END,
    BRSH_KEY_DELETE,
    BRSH_KEY_PAGE_UP,
    BRSH_KEY_PAGE_DOWN
};

typedef struct {
    size_t row;
    size_t column;
} brsh_screen_cursor;

static int brsh_write_bytes(const char *bytes, size_t length) {
    size_t written = 0;
    while (written < length) {
        ssize_t result = write(STDOUT_FILENO, bytes + written, length - written);
        if (result == -1 && errno == EINTR) {
            continue;
        }
        if (result <= 0) {
            if (result == 0) {
                errno = EIO;
            }
            return -1;
        }
        written += (size_t)result;
    }
    return 0;
}

static int brsh_move_cursor(size_t amount, char direction) {
    if (amount == 0) {
        return 0;
    }
    char sequence[64];
    int length = snprintf(sequence, sizeof(sequence), "\033[%zu%c", amount,
                           direction);
    if (length < 0 || (size_t)length >= sizeof(sequence)) {
        errno = EOVERFLOW;
        return -1;
    }
    return brsh_write_bytes(sequence, (size_t)length);
}

static size_t brsh_display_columns(const char *text, size_t length,
                                  size_t starting_column,
                                  size_t terminal_columns) {
    size_t column = starting_column;
    for (size_t i = 0; i < length; i++) {
        unsigned char character = (unsigned char)text[i];
        if (character == '\t') {
            size_t screen_column = column % terminal_columns;
            column += 8 - screen_column % 8;
        } else if (character < 0x80 || (character & 0xC0) != 0x80) {
            column++;
        }
    }
    return column - starting_column;
}

static brsh_screen_cursor brsh_cursor_position(size_t prompt_column,
                                                size_t line_columns,
                                                size_t terminal_columns,
                                                bool at_line_end) {
    size_t absolute_column = prompt_column + line_columns;
    brsh_screen_cursor position = {
        .row = absolute_column / terminal_columns,
        .column = absolute_column % terminal_columns
    };
    if (at_line_end && line_columns != 0 && position.column == 0) {
        position.row--;
        position.column = terminal_columns - 1;
    }
    return position;
}

static int brsh_redraw_line(const char *line, size_t length, size_t cursor,
                            size_t prompt_column, size_t terminal_columns,
                            brsh_screen_cursor *screen_cursor) {
    if (terminal_columns == 0) {
        errno = EINVAL;
        return -1;
    }
    if (brsh_move_cursor(screen_cursor->row, 'A') == -1 ||
        brsh_write_bytes("\r", 1) == -1 ||
        brsh_move_cursor(prompt_column, 'C') == -1 ||
        brsh_write_bytes("\033[J", 3) == -1 ||
        brsh_write_bytes(line, length) == -1) {
        return -1;
    }

    size_t total_columns = brsh_display_columns(line, length, prompt_column,
                                                terminal_columns);
    brsh_screen_cursor end_position = brsh_cursor_position(
        prompt_column, total_columns, terminal_columns, true);
    if (cursor == length) {
        *screen_cursor = end_position;
        return 0;
    }

    size_t cursor_columns = brsh_display_columns(line, cursor, prompt_column,
                                                 terminal_columns);
    brsh_screen_cursor cursor_position = brsh_cursor_position(
        prompt_column, cursor_columns, terminal_columns, false);
    if (end_position.row < cursor_position.row ||
        brsh_move_cursor(end_position.row - cursor_position.row, 'A') == -1 ||
        brsh_write_bytes("\r", 1) == -1 ||
        brsh_move_cursor(cursor_position.column, 'C') == -1) {
        return -1;
    }
    *screen_cursor = cursor_position;
    return 0;
}

static int brsh_read_timed_byte(unsigned char *character) {
    struct pollfd input = {STDIN_FILENO, POLLIN, 0};
    int ready;
    do {
        ready = poll(&input, 1, 50);
    } while (ready == -1 && errno == EINTR);
    if (ready == 0) {
        return 0;
    }
    if (ready == -1) {
        return -1;
    }

    ssize_t count;
    do {
        count = read(STDIN_FILENO, character, 1);
    } while (count == -1 && errno == EINTR);
    if (count == -1) {
        return -1;
    }
    return count == 1 ? 1 : 0;
}

static int brsh_read_escape_key(void) {
    unsigned char first;
    int result = brsh_read_timed_byte(&first);
    if (result <= 0) {
        return result == -1 ? -1 : BRSH_KEY_UNKNOWN;
    }
    if (first != '[') {
        return BRSH_KEY_UNKNOWN;
    }

    unsigned char sequence[32];
    size_t sequence_length = 0;
    unsigned char terminator;
    for (;;) {
        result = brsh_read_timed_byte(&terminator);
        if (result <= 0) {
            return result == -1 ? -1 : BRSH_KEY_UNKNOWN;
        }
        if (terminator >= 0x40 && terminator <= 0x7E) {
            break;
        }
        if (sequence_length < sizeof(sequence)) {
            sequence[sequence_length++] = terminator;
        }
    }

    if (terminator == 'C') {
        return BRSH_KEY_RIGHT;
    }
    if (terminator == 'D') {
        return BRSH_KEY_LEFT;
    }
    if (terminator == 'H') {
        return BRSH_KEY_HOME;
    }
    if (terminator == 'F') {
        return BRSH_KEY_END;
    }
    if (terminator != '~' || sequence_length == 0) {
        return BRSH_KEY_UNKNOWN;
    }
    if (sequence[0] == '5') {
        return BRSH_KEY_PAGE_UP;
    }
    if (sequence[0] == '6') {
        return BRSH_KEY_PAGE_DOWN;
    }
    if (sequence[0] == '1') {
        return BRSH_KEY_HOME;
    }
    if (sequence[0] == '4') {
        return BRSH_KEY_END;
    }
    if (sequence[0] == '3') {
        return BRSH_KEY_DELETE;
    }
    return BRSH_KEY_UNKNOWN;
}

static void brsh_restore_terminal_or_exit(const struct termios *original) {
    if (tcsetattr(STDIN_FILENO, TCSANOW, original) == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL RESTAURAR AS CONFIGURAÇÕES DO TERMINAL",
                          NULL);
        exit(EXIT_FAILURE);
    }
}

static void brsh_editor_error(char *line, const struct termios *original,
                              const char *context) {
    int saved_errno = errno;
    if (tcsetattr(STDIN_FILENO, TCSANOW, original) == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL RESTAURAR AS CONFIGURAÇÕES DO TERMINAL",
                          NULL);
    }
    free(line);
    errno = saved_errno;
    brsh_report_error(context, NULL);
    exit(EXIT_FAILURE);
}

static size_t brsh_previous_character(const char *line, size_t cursor) {
    size_t previous = cursor - 1;
    while (previous > 0 &&
           ((unsigned char)line[previous] & 0xC0) == 0x80) {
        previous--;
    }
    return previous;
}

static size_t brsh_next_character(const char *line, size_t length, size_t cursor) {
    size_t next = cursor + 1;
    while (next < length && ((unsigned char)line[next] & 0xC0) == 0x80) {
        next++;
    }
    return next;
}

static void brsh_editor_reserve(char **line, size_t *capacity, size_t required,
                                const struct termios *original) {
    if (required <= *capacity) {
        return;
    }
    size_t new_capacity = *capacity;
    while (new_capacity < required) {
        if (new_capacity > SIZE_MAX / 2) {
            errno = ENOMEM;
            brsh_editor_error(*line, original,
                              "NÃO FOI POSSÍVEL AUMENTAR O ESPAÇO DA LINHA");
        }
        new_capacity *= 2;
    }
    char *expanded = realloc(*line, new_capacity);
    if (expanded == NULL) {
        brsh_editor_error(*line, original,
                          "NÃO FOI POSSÍVEL AUMENTAR O ESPAÇO DA LINHA");
    }
    *line = expanded;
    *capacity = new_capacity;
}

// Lê uma linha em modo não canônico, implementando edição e navegação PgUp.
static char *brsh_read_interactive_line(size_t prompt_columns) {
    struct termios original;
    if (tcgetattr(STDIN_FILENO, &original) == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL LER AS CONFIGURAÇÕES DO TERMINAL",
                          NULL);
        exit(EXIT_FAILURE);
    }

    struct termios editor = original;
    editor.c_lflag &= (tcflag_t)~(ICANON | ECHO | ISIG);
    editor.c_iflag &= (tcflag_t)~IXON;
    editor.c_cc[VMIN] = 1;
    editor.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &editor) == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL CONFIGURAR O TERMINAL PARA EDIÇÃO",
                          NULL);
        exit(EXIT_FAILURE);
    }

    struct winsize window;
    if (ioctl(STDIN_FILENO, TIOCGWINSZ, &window) == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL OBTER AS DIMENSÕES DO TERMINAL",
                          NULL);
        if (tcsetattr(STDIN_FILENO, TCSANOW, &original) == -1) {
            brsh_report_error(
                "NÃO FOI POSSÍVEL RESTAURAR AS CONFIGURAÇÕES DO TERMINAL",
                NULL);
        }
        exit(EXIT_FAILURE);
    }
    size_t terminal_columns = window.ws_col == 0 ? 80 : window.ws_col;
    size_t prompt_column = prompt_columns % terminal_columns;

    size_t capacity = BRSH_LINE_CHUNK;
    size_t length = 0;
    char *line = malloc(capacity);
    if (line == NULL) {
        brsh_editor_error(NULL, &original,
                          "NÃO FOI POSSÍVEL RESERVAR MEMÓRIA PARA A LINHA");
    }
    line[0] = '\0';

    size_t cursor = 0;
    brsh_screen_cursor screen_cursor = {0, prompt_column};
    size_t history_cursor = SIZE_MAX;

    for (;;) {
        unsigned char character;
        ssize_t count;
        do {
            count = read(STDIN_FILENO, &character, 1);
        } while (count == -1 && errno == EINTR);
        if (count == -1) {
            brsh_editor_error(line, &original,
                              "NÃO FOI POSSÍVEL LER UMA TECLA DO TERMINAL");
        }
        if (count == 0 || character == 4) {
            if (length == 0) {
                free(line);
                brsh_restore_terminal_or_exit(&original);
                return NULL;
            }
            if (character == 4 && cursor < length) {
                size_t next = brsh_next_character(line, length, cursor);
                memmove(line + cursor, line + next, length - next + 1);
                length -= next - cursor;
                if (brsh_redraw_line(line, length, cursor, prompt_column,
                                     terminal_columns, &screen_cursor) == -1) {
                    brsh_editor_error(line, &original,
                                      "NÃO FOI POSSÍVEL ATUALIZAR A LINHA DE COMANDO");
                }
                continue;
            }
            brsh_restore_terminal_or_exit(&original);
            return line;
        }

        if (character == '\r' || character == '\n') {
            line[length] = '\0';
            if (brsh_write_bytes("\n", 1) == -1) {
                brsh_editor_error(line, &original,
                                  "NÃO FOI POSSÍVEL ESCREVER NO TERMINAL");
            }
            brsh_restore_terminal_or_exit(&original);
            return line;
        }

        int key = character == '\033' ? brsh_read_escape_key() : BRSH_KEY_UNKNOWN;
        if (key == -1) {
            brsh_editor_error(line, &original,
                              "NÃO FOI POSSÍVEL LER A SEQUÊNCIA DA TECLA");
        }

        if (key == BRSH_KEY_PAGE_UP) {
            size_t count_entries = brsh_history_size();
            if (count_entries == 0) {
                if (brsh_write_bytes("\a", 1) == -1) {
                    brsh_editor_error(line, &original,
                                      "NÃO FOI POSSÍVEL ESCREVER NO TERMINAL");
                }
                continue;
            }
            if (history_cursor == SIZE_MAX) {
                history_cursor = count_entries - 1;
            } else if (history_cursor > 0) {
                history_cursor--;
            }
            const char *entry = brsh_history_get(history_cursor);
            size_t entry_length = strlen(entry);
            brsh_editor_reserve(&line, &capacity, entry_length + 1, &original);
            memcpy(line, entry, entry_length + 1);
            length = entry_length;
            cursor = length;
        } else if (key == BRSH_KEY_PAGE_DOWN || key == BRSH_KEY_END ||
                   character == 5) {
            cursor = length;
        } else if (key == BRSH_KEY_HOME || character == 1) {
            cursor = 0;
        } else if (key == BRSH_KEY_LEFT) {
            if (cursor > 0) {
                cursor = brsh_previous_character(line, cursor);
            }
        } else if (key == BRSH_KEY_RIGHT) {
            if (cursor < length) {
                cursor = brsh_next_character(line, length, cursor);
            }
        } else if (character == 8 || character == 127) {
            if (cursor > 0) {
                size_t previous = brsh_previous_character(line, cursor);
                memmove(line + previous, line + cursor, length - cursor + 1);
                length -= cursor - previous;
                cursor = previous;
            }
        } else if (key == BRSH_KEY_DELETE) {
            if (cursor < length) {
                size_t next = brsh_next_character(line, length, cursor);
                memmove(line + cursor, line + next, length - next + 1);
                length -= next - cursor;
            }
        } else if (character == 21) {
            length = 0;
            cursor = 0;
            line[0] = '\0';
        } else if (character == 3) {
            line[0] = '\0';
            if (brsh_redraw_line(line, 0, 0, prompt_column, terminal_columns,
                                 &screen_cursor) == -1 ||
                brsh_write_bytes("^C\n", 3) == -1) {
                brsh_editor_error(line, &original,
                                  "NÃO FOI POSSÍVEL CANCELAR A LINHA DE COMANDO");
            }
            brsh_restore_terminal_or_exit(&original);
            return line;
        } else if (character >= 0x20 || character == '\t') {
            brsh_editor_reserve(&line, &capacity, length + 2, &original);
            memmove(line + cursor + 1, line + cursor, length - cursor + 1);
            line[cursor++] = (char)character;
            length++;
        } else {
            continue;
        }

        if (brsh_redraw_line(line, length, cursor, prompt_column,
                             terminal_columns, &screen_cursor) == -1) {
            brsh_editor_error(line, &original,
                              "NÃO FOI POSSÍVEL ATUALIZAR A LINHA DE COMANDO");
        }
    }
}

// Lê stdin em modo canônico para pipes e scripts, preservando linhas sem '\n'.
static char *brsh_read_stream_line(void) {
    size_t capacity = BRSH_LINE_CHUNK;
    size_t length = 0;
    char *line = malloc(capacity);
    if (line == NULL) {
        brsh_report_error("NÃO FOI POSSÍVEL RESERVAR MEMÓRIA PARA A ENTRADA",
                          NULL);
        exit(EXIT_FAILURE);
    }

    for (;;) {
        int character = getchar();
        if (character == EOF || character == '\n') {
            if (character == EOF && length == 0) {
                free(line);
                return NULL;
            }
            line[length] = '\0';
            return line;
        }
        if (length + 1 >= capacity) {
            size_t new_capacity = capacity + BRSH_LINE_CHUNK;
            char *new_line = realloc(line, new_capacity);
            if (new_line == NULL) {
                free(line);
                brsh_report_error("NÃO FOI POSSÍVEL AUMENTAR O ESPAÇO DA ENTRADA",
                                  NULL);
                exit(EXIT_FAILURE);
            }
            line = new_line;
            capacity = new_capacity;
        }
        line[length++] = (char)character;
    }
}

char *brsh_read_line(bool interactive, size_t prompt_columns) {
    return interactive ? brsh_read_interactive_line(prompt_columns)
                       : brsh_read_stream_line();
}

// Amplia argv em dobro e preserva o vetor antigo caso realloc falhe.
static char **brsh_grow_tokens(char **tokens, size_t *capacity) {
    size_t new_capacity = *capacity * 2;
    char **new_tokens = realloc(tokens, new_capacity * sizeof(*tokens));

    if (new_tokens == NULL) {
        free(tokens);
        brsh_report_error("NÃO FOI POSSÍVEL AUMENTAR O ESPAÇO DOS ARGUMENTOS",
                          NULL);
        exit(EXIT_FAILURE);
    }

    *capacity = new_capacity;
    return new_tokens;
}

// Converte uma linha em argv; aspas agrupam espaços e barras escapam caracteres.
// Aspas abertas/escape final geram erro; pipes e redirecionamentos não são especiais.
// read_position lê a entrada e write_position remove aspas sem criar outra cópia.
// Exemplo: IMPRIMIR "ola mundo" gera argv[0]="IMPRIMIR", argv[1]="ola mundo".
char **brsh_lex(char *line) {
    size_t capacity = BRSH_TOKEN_INITIAL_CAPACITY;
    size_t count = 0;
    char **tokens = malloc(capacity * sizeof(*tokens));
    char *read_position = line;
    char *write_position = line;

    if (tokens == NULL) {
        brsh_report_error("NÃO FOI POSSÍVEL RESERVAR MEMÓRIA PARA OS ARGUMENTOS",
                          NULL);
        exit(EXIT_FAILURE);
    }

    while (*read_position != '\0') {
        // Espaços fora de aspas separam palavras e não viram tokens vazios.
        while (isspace((unsigned char)*read_position)) {
            read_position++;
        }
        if (*read_position == '\0') {
            break;
        }

        if (count + 1 >= capacity) {
            tokens = brsh_grow_tokens(tokens, &capacity);
        }

        // Cada token aponta para a região compactada correspondente na própria linha.
        tokens[count++] = write_position;
        char quote = '\0';

        while (*read_position != '\0') {
            char character = *read_position;

            if (quote != '\0') {
                if (character == quote) {
                    // A aspa de fechamento é sintaxe e não entra no argumento.
                    quote = '\0';
                    read_position++;
                    continue;
                }
                if (character == '\\' && quote == '"' &&
                    read_position[1] != '\0') {
                    // Em aspas duplas, a barra protege o próximo caractere.
                    read_position++;
                    character = *read_position;
                }
                *write_position++ = character;
                read_position++;
                continue;
            }

            if (character == '\'' || character == '"') {
                // Abre um trecho citado; o tipo deve ser fechado pela mesma aspa.
                quote = character;
                read_position++;
            } else if (isspace((unsigned char)character)) {
                break;
            } else if (character == '\\') {
                if (read_position[1] == '\0') {
                    fprintf(stderr, "ERRO DE SINTAXE: HÁ UMA BARRA INVERTIDA "
                                    "SEM CARACTERE DEPOIS DELA. INFORME O "
                                    "CARACTERE QUE DEVE SER PROTEGIDO.\n");
                    free(tokens);
                    return NULL;
                }
                // Fora de aspas, a barra torna literal o próximo caractere.
                read_position++;
                *write_position++ = *read_position++;
            } else {
                *write_position++ = *read_position++;
            }
        }

        if (quote != '\0') {
            fprintf(stderr, "ERRO DE SINTAXE: HÁ ASPAS SEM PAR FECHADOR. "
                            "FECHE-AS COM O MESMO TIPO DE ASPAS E TENTE "
                            "NOVAMENTE.\n");
            free(tokens);
            return NULL;
        }

        // Avança além do separador antes de gravar o NUL do token compactado.
        while (isspace((unsigned char)*read_position)) {
            read_position++;
        }
        *write_position++ = '\0';
    }

    // Convenção de argv/execvp: NULL indica o fim do vetor de argumentos.
    tokens[count] = NULL;
    return tokens;
}