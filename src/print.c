#include "print.h"

#include "errors.h"

#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BRSH_PRINT_FORMAT_LIMIT 1024

typedef struct {
    bool newline;
    bool escapes;
    bool error_output;
    bool custom_separator;
    const char *separator;
    const char *format;
    size_t value_start;
} brsh_print_options;

static int brsh_print_usage_error(const char *message) {
    fprintf(stderr, "ERRO: %s DIGITE IMPRIMIR --AJUDA PARA CONSULTAR A SINTAXE.\n",
            message);
    return 2;
}

static int brsh_print_help(void) {
    static const char help[] =
        "USO: IMPRIMIR [OPÇÕES] [TEXTO ...]\n"
        "\n"
        "OPÇÕES:\n"
        "  -N, --SEM-NOVA-LINHA       NÃO ACRESCENTA UMA NOVA LINHA AO FINAL.\n"
        "  -E, --SEQUENCIAS           INTERPRETA SEQUÊNCIAS DE ESCAPE NO TEXTO.\n"
        "      --SEPARADOR TEXTO      DEFINE O TEXTO ENTRE OS ARGUMENTOS.\n"
        "      --ERRO                 ENVIA O TEXTO PARA A SAÍDA DE ERROS.\n"
        "      --FORMATO MODELO       FORMATA VALORES COM MARCADORES TIPADOS.\n"
        "      --AJUDA                EXIBE ESTA AJUDA.\n"
        "      --                     TRATA AS OPÇÕES SEGUINTES COMO TEXTO.\n"
        "\n"
        "SEQUÊNCIAS DE ESCAPE COM -E OU --SEQUENCIAS:\n"
        "  \\\\   BARRA INVERTIDA      \\N   NOVA LINHA\n"
        "  \\T   TABULAÇÃO             \\R   RETORNO AO INÍCIO DA LINHA\n"
        "  \\B   RETROCESSO            \\F   AVANÇO DE PÁGINA\n"
        "  \\V   TABULAÇÃO VERTICAL    \\A   SINAL SONORO\n"
        "  \\0NNN VALOR OCTAL (0 A 255) \\XHH VALOR HEXADECIMAL\n"
        "\n"
        "MARCADORES DE --FORMATO:\n"
        "  %S TEXTO       %D INTEIRO COM SINAL     %U INTEIRO SEM SINAL\n"
        "  %O OCTAL       %X HEXADECIMAL           %F DECIMAL FIXO\n"
        "  %E CIENTÍFICO  %G DECIMAL COMPACTO\n"
        "  %% SINAL DE PORCENTAGEM\n"
        "  LARGURA E PRECISÃO SÃO OPCIONAIS; POR EXEMPLO, %8D E %.2F.\n"
        "  - ALINHA À ESQUERDA; + EXIBE O SINAL; 0 PREENCHE COM ZEROS; "
        "# ADICIONA PREFIXO A OCTAL E HEXADECIMAL.\n"
        "  TODAS AS OPÇÕES DEVEM VIR ANTES DO PRIMEIRO TEXTO.\n"
        "  CADA MARCADOR EXIGE UM VALOR DO TIPO CORRESPONDENTE.\n"
        "\n"
        "EXEMPLOS:\n"
        "  IMPRIMIR \"OLÁ\" \"MUNDO\"\n"
        "  IMPRIMIR -N \"CARREGANDO...\"\n"
        "  IMPRIMIR -E \"LINHA 1\\\\NLINHA 2\\\\T!\"\n"
        "  IMPRIMIR --SEPARADOR \", \" MAÇÃ PERA UVA\n"
        "  IMPRIMIR --ERRO \"AVISO\"\n"
        "  IMPRIMIR --FORMATO \"NOME: %S; IDADE: %D; NOTA: %.2F\" ANA 27 9.5\n";
    if (fputs(help, stdout) == EOF || fflush(stdout) == EOF) {
        brsh_report_error("NÃO FOI POSSÍVEL EXIBIR A AJUDA DE IMPRIMIR", NULL);
        return 1;
    }
    return 0;
}

static int brsh_invalid_escape(size_t position, unsigned char character) {
    fprintf(stderr, "ERRO: SEQUÊNCIA DE ESCAPE INVÁLIDA NA POSIÇÃO %zu. "
                    "CÓDIGO DO CARACTERE "
                    "APÓS A BARRA INVERTIDA: 0X%02X. CONSULTE IMPRIMIR --AJUDA.\n",
            position, (unsigned int)character);
    return 2;
}

static int brsh_write_escaped(FILE *output, const char *text, size_t length,
                              bool escapes) {
    for (size_t i = 0; i < length; i++) {
        unsigned char character = (unsigned char)text[i];
        if (!escapes || character != '\\') {
            if (fputc(character, output) == EOF) {
                return -1;
            }
            continue;
        }

        if (i + 1 >= length) {
            return brsh_invalid_escape(i + 1, '\\');
        }
        unsigned char escape = (unsigned char)text[++i];
        unsigned char value;
        switch (escape) {
            case '\\':
                value = '\\';
                break;
            case 'N':
                value = '\n';
                break;
            case 'T':
                value = '\t';
                break;
            case 'R':
                value = '\r';
                break;
            case 'B':
                value = '\b';
                break;
            case 'F':
                value = '\f';
                break;
            case 'V':
                value = '\v';
                break;
            case 'A':
                value = '\a';
                break;
            case '0': {
                unsigned int octal = 0;
                size_t digits = 0;
                while (digits < 3 && i + 1 < length &&
                       text[i + 1] >= '0' && text[i + 1] <= '7') {
                    octal = octal * 8 + (unsigned int)(text[++i] - '0');
                    digits++;
                }
                if (octal > 255) {
                    return brsh_invalid_escape(i + 1, escape);
                }
                value = (unsigned char)octal;
                break;
            }
            case 'X': {
                if (i + 2 >= length ||
                    !isxdigit((unsigned char)text[i + 1]) ||
                    !isxdigit((unsigned char)text[i + 2])) {
                    return brsh_invalid_escape(i + 1, escape);
                }
                unsigned int high =
                    (unsigned int)(isdigit((unsigned char)text[i + 1])
                        ? text[i + 1] - '0'
                        : toupper((unsigned char)text[i + 1]) - 'A' + 10);
                unsigned int low =
                    (unsigned int)(isdigit((unsigned char)text[i + 2])
                        ? text[i + 2] - '0'
                        : toupper((unsigned char)text[i + 2]) - 'A' + 10);
                value = (unsigned char)(high * 16 + low);
                i += 2;
                break;
            }
            default:
                return brsh_invalid_escape(i, escape);
        }
        if (fputc(value, output) == EOF) {
            return -1;
        }
    }
    return 0;
}

static bool brsh_parse_bounded_number(const char **cursor, size_t *value) {
    size_t parsed = 0;
    while (isdigit((unsigned char)**cursor)) {
        unsigned int digit = (unsigned int)(**cursor - '0');
        if (parsed > (BRSH_PRINT_FORMAT_LIMIT - digit) / 10) {
            return false;
        }
        parsed = parsed * 10 + digit;
        (*cursor)++;
    }
    *value = parsed;
    return true;
}

static bool brsh_add_flag(char *flags, size_t *length, char flag) {
    for (size_t i = 0; i < *length; i++) {
        if (flags[i] == flag) {
            return false;
        }
        if ((flag == '+' && flags[i] == ' ') ||
            (flag == ' ' && flags[i] == '+')) {
            return false;
        }
    }
    if (*length >= 5) {
        return false;
    }
    flags[(*length)++] = flag;
    return true;
}

static int brsh_format_error(const char *message) {
    fprintf(stderr, "ERRO: FORMATO INVÁLIDO. %s CONSULTE IMPRIMIR --AJUDA.\n",
            message);
    return 2;
}

static int brsh_write_formatted_value(FILE *output, const char *specification,
                                      char conversion, const char *value,
                                      bool escapes) {
    char *end = NULL;
    int formatted_length;

    if (conversion == 'S') {
        errno = 0;
        formatted_length = snprintf(NULL, 0, specification, value);
    } else if (conversion == 'D') {
        errno = 0;
        long long number = strtoll(value, &end, 10);
        if (errno == ERANGE || end == value || *end != '\0') {
            fprintf(stderr, "ERRO: O VALOR '%s' NÃO É UM NÚMERO INTEIRO "
                            "VÁLIDO PARA %%D.\n", value);
            return 2;
        }
        errno = 0;
        formatted_length = snprintf(NULL, 0, specification, number);
    } else if (conversion == 'U' || conversion == 'O' ||
               conversion == 'X') {
        errno = 0;
        const unsigned char *number_start = (const unsigned char *)value;
        while (isspace(*number_start)) {
            number_start++;
        }
        if (*number_start == '-') {
            fprintf(stderr, "ERRO: O VALOR '%s' NÃO PODE SER NEGATIVO PARA "
                            "%%%c.\n", value, conversion);
            return 2;
        }
        unsigned long long number = strtoull(value, &end, 10);
        if (errno == ERANGE || end == value || *end != '\0') {
            fprintf(stderr, "ERRO: O VALOR '%s' NÃO É UM NÚMERO INTEIRO "
                            "VÁLIDO PARA %%%c.\n", value, conversion);
            return 2;
        }
        errno = 0;
        formatted_length = snprintf(NULL, 0, specification, number);
        if (formatted_length < 0) {
            if (errno == 0) {
                errno = EIO;
            }
            return -1;
        }
        char *formatted = malloc((size_t)formatted_length + 1);
        if (formatted == NULL) {
            return -1;
        }
        (void)snprintf(formatted, (size_t)formatted_length + 1,
                       specification, number);
        int result = brsh_write_escaped(output, formatted,
                                        (size_t)formatted_length, escapes);
        free(formatted);
        return result;
    } else {
        errno = 0;
        double number = strtod(value, &end);
        if (errno == ERANGE || end == value || *end != '\0' ||
            !isfinite(number)) {
            fprintf(stderr, "ERRO: O VALOR '%s' NÃO É UM NÚMERO DECIMAL "
                            "FINITO VÁLIDO PARA %%%c.\n", value, conversion);
            return 2;
        }
        errno = 0;
        formatted_length = snprintf(NULL, 0, specification, number);
    }

    if (formatted_length < 0) {
        if (errno == 0) {
            errno = EIO;
        }
        return -1;
    }
    char *formatted = malloc((size_t)formatted_length + 1);
    if (formatted == NULL) {
        return -1;
    }

    if (conversion == 'S') {
        (void)snprintf(formatted, (size_t)formatted_length + 1,
                       specification, value);
    } else if (conversion == 'D') {
        long long number = strtoll(value, NULL, 10);
        (void)snprintf(formatted, (size_t)formatted_length + 1,
                       specification, number);
    } else {
        double number = strtod(value, NULL);
        (void)snprintf(formatted, (size_t)formatted_length + 1,
                       specification, number);
    }

    int result = brsh_write_escaped(output, formatted,
                                    (size_t)formatted_length, escapes);
    free(formatted);
    return result;
}

static int brsh_render_format(FILE *output, const char *format,
                              char **args, size_t value_start, bool escapes) {
    size_t value_index = value_start;
    size_t format_length = strlen(format);

    for (size_t i = 0; i < format_length; i++) {
        if (format[i] != '%') {
            size_t start = i;
            while (i < format_length && format[i] != '%') {
                i++;
            }
            int result = brsh_write_escaped(output, format + start, i - start,
                                            escapes);
            if (result != 0) {
                return result;
            }
            i--;
            continue;
        }

        size_t marker_position = i;
        i++;
        if (i < format_length && format[i] == '%') {
            if (fputc('%', output) == EOF) {
                return -1;
            }
            continue;
        }

        char flags[5] = {0};
        size_t flags_length = 0;
        while (i < format_length &&
               (format[i] == '-' || format[i] == '+' ||
                format[i] == ' ' || format[i] == '0' ||
                format[i] == '#')) {
            if (!brsh_add_flag(flags, &flags_length, format[i])) {
                return brsh_format_error("AS OPÇÕES DE ALINHAMENTO OU SINAL "
                                         "ESTÃO REPETIDAS OU SÃO INCOMPATÍVEIS.");
            }
            i++;
        }

        size_t width = 0;
        const char *width_cursor = format + i;
        if (!brsh_parse_bounded_number(&width_cursor, &width)) {
            return brsh_format_error("A LARGURA MÁXIMA PERMITIDA É 1024.");
        }
        i = (size_t)(width_cursor - format);

        bool has_precision = false;
        size_t precision = 0;
        if (i < format_length && format[i] == '.') {
            has_precision = true;
            i++;
            const char *precision_cursor = format + i;
            if (!brsh_parse_bounded_number(&precision_cursor, &precision)) {
                return brsh_format_error(
                    "A PRECISÃO MÁXIMA PERMITIDA É 1024.");
            }
            i = (size_t)(precision_cursor - format);
        }

        if (i >= format_length ||
            (format[i] != 'S' && format[i] != 'D' &&
             format[i] != 'U' && format[i] != 'O' &&
             format[i] != 'X' && format[i] != 'F' &&
             format[i] != 'E' && format[i] != 'G')) {
            fprintf(stderr, "ERRO: MARCADOR DE FORMATO INVÁLIDO NA POSIÇÃO "
                            "%zu. USE %%S, %%D, %%U, %%O, %%X, %%F, %%E, "
                            "%%G OU %%%%.\n",
                    marker_position + 1);
            return 2;
        }
        char conversion = format[i];
        if (conversion == 'S') {
            for (size_t flag = 0; flag < flags_length; flag++) {
                if (flags[flag] != '-') {
                    return brsh_format_error(
                        "O TEXTO ACEITA APENAS A OPÇÃO DE ALINHAMENTO À ESQUERDA.");
                }
            }
        } else if (conversion == 'U' || conversion == 'O' ||
                   conversion == 'X') {
            for (size_t flag = 0; flag < flags_length; flag++) {
                if (flags[flag] == '+' || flags[flag] == ' ' ||
                    (conversion == 'U' && flags[flag] == '#')) {
                    return brsh_format_error(
                        "INTEIROS SEM SINAL NÃO ACEITAM SINAL EXPLÍCITO; O "
                        "PREFIXO ALTERNATIVO SÓ SE APLICA A OCTAL OU HEXADECIMAL.");
                }
            }
        } else if (conversion == 'D') {
            for (size_t flag = 0; flag < flags_length; flag++) {
                if (flags[flag] == '#') {
                    return brsh_format_error(
                        "O INTEIRO COM SINAL NÃO ACEITA A OPÇÃO DE PREFIXO.");
                }
            }
        }
        if (args[value_index] == NULL) {
            return brsh_format_error(
                "FALTA UM VALOR PARA UM DOS MARCADORES DO FORMATO.");
        }

        char specification[64];
        size_t specification_length = 0;
        specification[specification_length++] = '%';
        memcpy(specification + specification_length, flags, flags_length);
        specification_length += flags_length;
        int appended = 0;
        if (width != 0) {
            appended = snprintf(specification + specification_length,
                                sizeof(specification) - specification_length,
                                "%zu", width);
            if (appended < 0 ||
                (size_t)appended >=
                    sizeof(specification) - specification_length) {
                return brsh_format_error("A LARGURA DO MARCADOR NÃO É VÁLIDA.");
            }
            specification_length += (size_t)appended;
        }
        if (has_precision) {
            appended = snprintf(specification + specification_length,
                                sizeof(specification) - specification_length,
                                ".%zu", precision);
            if (appended < 0 ||
                (size_t)appended >=
                    sizeof(specification) - specification_length) {
                return brsh_format_error("A PRECISÃO DO MARCADOR NÃO É VÁLIDA.");
            }
            specification_length += (size_t)appended;
        }
        if (conversion == 'D') {
            specification[specification_length++] = 'l';
            specification[specification_length++] = 'l';
            specification[specification_length++] = 'd';
        } else if (conversion == 'U' || conversion == 'O' ||
                   conversion == 'X') {
            specification[specification_length++] = 'l';
            specification[specification_length++] = 'l';
            specification[specification_length++] =
                conversion == 'U' ? 'u' : conversion == 'O' ? 'o' : 'X';
        } else {
            specification[specification_length++] = conversion == 'S'
                ? 's' : conversion == 'E' ? 'E' :
                conversion == 'G' ? 'G' : 'f';
        }
        specification[specification_length] = '\0';

        int result = brsh_write_formatted_value(
            output, specification, conversion, args[value_index++], escapes);
        if (result != 0) {
            return result;
        }
    }

    if (args[value_index] != NULL) {
        return brsh_format_error(
            "HÁ VALORES SOBRANDO SEM MARCADORES CORRESPONDENTES.");
    }
    return 0;
}

static int brsh_parse_options(char **args, brsh_print_options *options) {
    options->newline = true;
    options->escapes = false;
    options->error_output = false;
    options->custom_separator = false;
    options->separator = " ";
    options->format = NULL;
    options->value_start = 1;

    size_t index = 1;
    while (args[index] != NULL) {
        const char *option = args[index];
        if (strcmp(option, "--") == 0) {
            options->value_start = index + 1;
            return 0;
        }
        if (strcmp(option, "--AJUDA") == 0) {
            return brsh_print_help() == 0 ? 1 : -1;
        }
        if (strcmp(option, "--SEM-NOVA-LINHA") == 0 ||
            strcmp(option, "-N") == 0) {
            options->newline = false;
        } else if (strcmp(option, "--SEQUENCIAS") == 0 ||
                   strcmp(option, "-E") == 0) {
            options->escapes = true;
        } else if (strcmp(option, "--ERRO") == 0) {
            options->error_output = true;
        } else if (strcmp(option, "--SEPARADOR") == 0) {
            if (args[index + 1] == NULL) {
                return brsh_print_usage_error(
                    "FALTA INFORMAR O TEXTO DO SEPARADOR.");
            }
            options->separator = args[++index];
            options->custom_separator = true;
        } else if (strcmp(option, "--FORMATO") == 0) {
            if (args[index + 1] == NULL) {
                return brsh_print_usage_error(
                    "FALTA INFORMAR O MODELO DO FORMATO.");
            }
            if (options->custom_separator) {
                return brsh_print_usage_error(
                    "O SEPARADOR PERSONALIZADO NÃO SE APLICA AO MODO FORMATADO.");
            }
            options->format = args[index + 1];
            options->value_start = index + 2;
            return 0;
        } else if (option[0] == '-' && option[1] != '\0' &&
                   option[1] != '-') {
            for (size_t flag = 1; option[flag] != '\0'; flag++) {
                if (option[flag] == 'N') {
                    options->newline = false;
                } else if (option[flag] == 'E') {
                    options->escapes = true;
                } else {
                    return brsh_print_usage_error(
                        "FOI INFORMADA UMA OPÇÃO DESCONHECIDA.");
                }
            }
        } else if (option[0] == '-' && option[1] == '-') {
            return brsh_print_usage_error(
                "FOI INFORMADA UMA OPÇÃO DESCONHECIDA.");
        } else {
            options->value_start = index;
            return 0;
        }
        index++;
    }
    options->value_start = index;
    return 0;
}

int brsh_print_command(char **args) {
    brsh_print_options options;
    int result = brsh_parse_options(args, &options);
    if (result == 1) {
        return 0;
    }
    if (result != 0) {
        return result < 0 ? 1 : result;
    }

    char *rendered_text = NULL;
    size_t rendered_length = 0;
    FILE *rendered = open_memstream(&rendered_text, &rendered_length);
    if (rendered == NULL) {
        brsh_report_error("NÃO FOI POSSÍVEL PREPARAR O TEXTO PARA IMPRESSÃO",
                          NULL);
        return 1;
    }

    if (options.format != NULL) {
        result = brsh_render_format(rendered, options.format, args,
                                    options.value_start, options.escapes);
    } else {
        for (size_t index = options.value_start; args[index] != NULL; index++) {
            if (index > options.value_start) {
                int separator_result = brsh_write_escaped(
                    rendered, options.separator, strlen(options.separator),
                    options.escapes);
                if (separator_result != 0) {
                    result = separator_result;
                    break;
                }
            }
            result = brsh_write_escaped(rendered, args[index],
                                        strlen(args[index]), options.escapes);
            if (result != 0) {
                break;
            }
        }
    }

    if (fclose(rendered) == EOF && result == 0) {
        brsh_report_error("NÃO FOI POSSÍVEL PREPARAR O TEXTO PARA IMPRESSÃO",
                          NULL);
        free(rendered_text);
        return 1;
    }
    if (result != 0) {
        if (result < 0) {
            brsh_report_error("NÃO FOI POSSÍVEL PREPARAR O TEXTO PARA IMPRESSÃO",
                              NULL);
            result = 1;
        }
        free(rendered_text);
        return result;
    }

    FILE *destination = options.error_output ? stderr : stdout;
    if ((rendered_length != 0 &&
         fwrite(rendered_text, 1, rendered_length, destination) !=
             rendered_length) ||
        (options.newline && fputc('\n', destination) == EOF) ||
        fflush(destination) == EOF) {
        brsh_report_error("NÃO FOI POSSÍVEL ESCREVER O TEXTO", NULL);
        free(rendered_text);
        return 1;
    }

    free(rendered_text);
    return 0;
}
