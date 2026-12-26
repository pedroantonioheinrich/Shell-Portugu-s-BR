#include "shell.h"

// O ponto de entrada delega inicialização e loop ao módulo shell.
int main(int argc, char **argv) {
    return brsh_run(argc, argv);
}
