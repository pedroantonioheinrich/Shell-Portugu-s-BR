#include "executor.h"

#include "builtins.h"
#include "errors.h"
#include "signals.h"

#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

// Executa built-ins no processo pai; nomes desconhecidos são programas externos.
int brsh_execute(char **args, int last_status, bool *should_exit) {
    if (args == NULL || args[0] == NULL) {
        return 0;
    }

    bool handled = false;
    int status = brsh_execute_builtin(args, &handled, should_exit, last_status);

    if (handled) {
        return status;
    }

    return brsh_launch(args);
}

// fork cria o filho; execvp substitui sua imagem e o pai converte o resultado waitpid.
int brsh_launch(char **args) {
    pid_t pid = fork();

    if (pid == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL CRIAR O PROCESSO PARA EXECUTAR O COMANDO",
                          args[0]);
        return 1;
    }
    if (pid == 0) {
        // Restaura no filho o comportamento padrão de Ctrl+C e Ctrl+\.
        if (brsh_reset_child_signals() == -1) {
            brsh_report_error("NÃO FOI POSSÍVEL PREPARAR OS SINAIS DO PROCESSO",
                              args[0]);
            _exit(EXIT_FAILURE);
        }

        // execvp só retorna em falha; nesse caso informa erro e encerra o filho.
        execvp(args[0], args);
        int exec_error = errno;
        brsh_report_error("NÃO FOI POSSÍVEL INICIAR O COMANDO", args[0]);
        _exit(exec_error == ENOENT ? 127 : 126);
    }

    int status = 0;
    pid_t waited;
    do {
        waited = waitpid(pid, &status, 0);
    } while (waited == -1 && errno == EINTR);

    if (waited == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL AGUARDAR O FIM DO COMANDO",
                          args[0]);
        return 1;
    }

    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    if (WIFSIGNALED(status)) {
        return 128 + WTERMSIG(status);
    }
    return 1;
}