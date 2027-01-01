#ifndef BRSH_SHELL_H
#define BRSH_SHELL_H

// Versão exibida pelo built-in SOBRE.
#define BRSH_VERSION "0.0.1"

// Executa o loop interativo ou lê comandos sem prompt quando stdin/stdout não são TTYs.
// Retorna o status do último comando ou de SAIR; falhas do shell retornam falha.
int brsh_run(int argc, char **argv);

#endif