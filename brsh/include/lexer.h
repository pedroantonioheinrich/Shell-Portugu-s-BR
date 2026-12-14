#ifndef BRSH_LEXER_H
#define BRSH_LEXER_H

#include <stdbool.h>
#include <stddef.h>

// Lê uma linha de stdin em buffer dinâmico; EOF sem texto retorna NULL.
// interactive ativa a edição de linha e os atalhos PgUp/PgDn no terminal.
// Quem chama libera o resultado com free(); última linha sem '\n' é preservada.
char *brsh_read_line(bool interactive, size_t prompt_columns);

// Separa palavras, reconhecendo aspas e escapes, e altera line no próprio buffer.
// Os elementos argv apontam para line; libere o vetor com free().
// Exemplo: IMPRIMIR "ola mundo" gera {"IMPRIMIR", "ola mundo", NULL}.
// Aspas abertas ou escape incompleto geram mensagem em stderr e retorno NULL.
char **brsh_lex(char *line);

#endif