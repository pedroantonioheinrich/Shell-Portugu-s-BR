#ifndef BRSH_HISTORY_H
#define BRSH_HISTORY_H

#include <stddef.h>

// Armazena uma linha não vazia da sessão; retorna -1 se a memória falhar.
int brsh_history_add(const char *line);

// Exibe as linhas armazenadas com índices; retorna 1 se a saída falhar.
int brsh_history_display(void);

// Retorna o número de linhas e permite obter uma entrada pelo índice iniciado em zero.
size_t brsh_history_size(void);
const char *brsh_history_get(size_t index);

#endif
