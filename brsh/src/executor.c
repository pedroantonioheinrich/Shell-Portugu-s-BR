#include "executor.h"

#include "builtins.h"
#include "errors.h"
#include "signals.h"

#include <errno.h>
#include <ctype.h>
#include <fcntl.h>
#include <glob.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pwd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct {
    const char *portuguese;
    const char *program;
} brsh_external_alias;

static const brsh_external_alias brsh_external_aliases[] = {
    {"LISTAR-DIRETORIO", "ls"},
    {"CRIAR-DIRETORIO", "mkdir"},
    {"REMOVER-DIRETORIO", "rmdir"},
    {"COPIAR-PARA", "cp"},
    {"MOVER-PARA", "mv"},
    {"REMOVER-DE", "rm"},
    {"CRIAR-LIGACAO-PARA", "ln"},
    {"ATUALIZAR-ARQUIVO", "touch"},
    {"ENCONTRAR-EM", "find"},
    {"LOCALIZAR-ARQUIVO", "locate"},
    {"MOSTRAR-ARVORE", "tree"},
    {"LER", "cat"},
    {"LER-INVERTIDO", "tac"},
    {"PAGINAR", "less"},
    {"MOSTRAR-PAGINADO", "more"},
    {"LER-CABECALHO", "head"},
    {"LER-FINAL", "tail"},
    {"FILTRAR", "grep"},
    {"PROCESSAR-TEXTO", "awk"},
    {"EDITAR-FLUXO", "sed"},
    {"ORDENAR", "sort"},
    {"REMOVER-DUPLICADOS", "uniq"},
    {"CONTAR", "wc"},
    {"COMPARAR", "diff"},
    {"COMPARAR-ARQUIVO", "cmp"},
    {"COMPARAR-COLUNAS", "comm"},
    {"DIVIDIR-SAIDA", "tee"},
    {"EXECUTAR-COMO", "sudo"},
    {"ALTERNAR-USUARIO", "su"},
    {"ALTERAR-MASCARA", "umask"},
    {"ADICIONAR-USUARIO", "useradd"},
    {"MODIFICAR-USUARIO", "usermod"},
    {"REMOVER-USUARIO", "userdel"},
    {"ADICIONAR-GRUPO", "groupadd"},
    {"ALTERAR-SENHA", "passwd"},
    {"QUEM-SOU-EU", "whoami"},
    {"QUEM-USUARIO", "who"},
    {"IDENTIFICADOR", "id"},
    {"LISTAR-PROCESSOS", "ps"},
    {"MONITORAR-PROCESSOS", "top"},
    {"MONITORAR-PROCESSOS-AVANCADO", "htop"},
    {"MOSTRAR-ARVORE-PROCESSOS", "pstree"},
    {"ENCERRAR-PROCESSO", "kill"},
    {"ENCERRAR-POR-NOME", "killall"},
    {"TRABALHOS", "jobs"},
    {"SEGUNDO-PLANO", "bg"},
    {"PRIMEIRO-PLANO", "fg"},
    {"EXECUTAR-SEMPRE", "nohup"},
    {"OBSERVAR", "watch"},
    {"TEMPO-LIGADO", "uptime"},
    {"ESPACO-DISCO", "df"},
    {"USO-DISCO", "du"},
    {"MEMORIA-LIVRE", "free"},
    {"MONTAR", "mount"},
    {"DESMONTAR", "umount"},
    {"LISTAR-DISCOS", "lsblk"},
    {"COPIAR-BLOCOS", "dd"},
    {"SINCRONIZAR", "rsync"},
    {"ARQUIVAR", "tar"},
    {"COMPRIMIR-GZIP", "gzip"},
    {"DESCOMPRIMIR-GZIP", "gunzip"},
    {"COMPRIMIR-BZIP2", "bzip2"},
    {"COMPACTAR-ZIP", "zip"},
    {"DESCOMPACTAR-ZIP", "unzip"},
    {"CONFIGURAR-IP", "ip"},
    {"CONFIGURAR-INTERFACE", "ifconfig"},
    {"TESTAR-CONEXAO", "ping"},
    {"RASTREAR-ROTAS", "traceroute"},
    {"LISTAR-SOCKETS", "ss"},
    {"LISTAR-REDES", "netstat"},
    {"CONSULTAR-DNS", "dig"},
    {"CONSULTAR-NOME", "nslookup"},
    {"CONSULTAR-HOST", "host"},
    {"CONSULTAR-DOMINIO", "whois"},
    {"ACESSAR-REMOTO", "ssh"},
    {"COPIAR-REMOTO", "scp"},
    {"BAIXAR-URL", "curl"},
    {"BAIXAR", "wget"},
    {"CAPTURAR-PACOTES", "tcpdump"},
    {"PROCURAR-REDE", "nmap"},
    {"CONTROLAR-SERVICO", "systemctl"},
    {"CONTROLAR-SERVICO-LEGADO", "service"},
    {"LER-LOGS", "journalctl"},
    {"IDENTIFICAR-SISTEMA", "uname"},
    {"IDENTIFICAR-DISTRIBUICAO", "lsb_release"},
    {"LER-MENSAGENS-KERNEL", "dmesg"},
    {"AGENDAR", "crontab"},
    {"DESLIGAR", "shutdown"},
    {"REINICIAR", "reboot"},
    {"GERENCIADOR-PACOTES", "apt"},
    {"GERENCIADOR-DEBIAN", "dpkg"},
    {"GERENCIADOR-DNF", "dnf"},
    {"GERENCIADOR-YUM", "yum"},
    {"GERENCIADOR-RPM", "rpm"},
    {"GERENCIADOR-PACMAN", "pacman"},
    {"IMPRIMIR-TEXTO", "echo"},
    {"FORMATAR", "printf"},
    {"LER-ENTRADA", "read"},
    {"IMPRIMIR-VARIAVEL", "printenv"},
    {"CRIAR-ATALHO", "alias"},
    {"REMOVER-ATALHO", "unalias"},
    {"AJUDA-SISTEMA", "man"},
    {"INFORMACAO", "info"},
    {"PESQUISAR-AJUDA", "apropos"},
    {"DESCREVER-COMANDO", "whatis"},
    {"LOCALIZAR-COMANDO", "which"},
    {"LOCALIZAR-ARQUIVO-SISTEMA", "whereis"},
    {"IDENTIFICAR-COMANDO", "type"},
    {"EXECUTAR-ARGUMENTOS", "xargs"}
};

size_t brsh_external_alias_count(void) {
    return sizeof(brsh_external_aliases) / sizeof(brsh_external_aliases[0]);
}

const char *brsh_external_alias_name(size_t index) {
    if (index >= brsh_external_alias_count()) {
        return NULL;
    }
    return brsh_external_aliases[index].portuguese;
}

static char *brsh_expand_tilde(const char *word) {
    if (word[0] != '~') {
        return strdup(word);
    }
    const char *home = getenv("HOME");
    if (home == NULL || home[0] == '\0') {
        struct passwd *entry = getpwuid(getuid());
        home = entry == NULL ? NULL : entry->pw_dir;
    }
    if (home == NULL) {
        return strdup(word);
    }
    if (word[1] == '\0') {
        return strdup(home);
    }
    if (word[1] != '/') {
        return strdup(word);
    }
    size_t length = strlen(home) + strlen(word);
    char *expanded = malloc(length + 1);
    if (expanded == NULL) {
        return NULL;
    }
    snprintf(expanded, length + 1, "%s%s", home, word + 1);
    return expanded;
}

static bool brsh_has_glob_magic(const char *word) {
    bool bracket = false;
    for (const char *cursor = word; *cursor != '\0'; cursor++) {
        if (*cursor == '*' || *cursor == '?') {
            return true;
        }
        if (*cursor == '[') {
            bracket = true;
        } else if (*cursor == ']' && bracket) {
            return true;
        }
    }
    return false;
}

static int brsh_expand_simple_argv(brsh_simple_command *command) {
    if (command->argv == NULL) {
        return 0;
    }
    size_t argc = 0;
    while (command->argv[argc] != NULL) {
        argc++;
    }
    char **expanded = calloc(argc * 4 + 1, sizeof(*expanded));
    if (expanded == NULL) {
        return -1;
    }
    size_t expanded_count = 0;
    for (size_t i = 0; i < argc; i++) {
        char *word = brsh_expand_tilde(command->argv[i]);
        if (word == NULL) {
            for (size_t j = 0; j < expanded_count; j++) {
                free(expanded[j]);
            }
            free(expanded);
            return -1;
        }
        if (brsh_has_glob_magic(word)) {
            glob_t matches;
            memset(&matches, 0, sizeof(matches));
            int glob_status = glob(word, GLOB_NOSORT, NULL, &matches);
            if (glob_status == 0 && matches.gl_pathc > 0) {
                for (size_t match = 0; match < matches.gl_pathc; match++) {
                    expanded[expanded_count++] = strdup(matches.gl_pathv[match]);
                }
                globfree(&matches);
                free(word);
                continue;
            }
            globfree(&matches);
        }
        expanded[expanded_count++] = word;
    }
    expanded[expanded_count] = NULL;
    for (size_t i = 0; i < argc; i++) {
        free(command->argv[i]);
    }
    free(command->argv);
    command->argv = expanded;
    return 0;
}

static const char *brsh_translate_external_command(const char *command) {
    for (size_t i = 0;
         i < sizeof(brsh_external_aliases) / sizeof(brsh_external_aliases[0]);
         i++) {
        if (strcmp(command, brsh_external_aliases[i].portuguese) == 0) {
            return brsh_external_aliases[i].program;
        }
    }
    return command;
}

static char **brsh_prepare_external_arguments(char **args) {
    size_t argc = 0;
    while (args[argc] != NULL) {
        argc++;
    }

    char **prepared = calloc(argc + 1, sizeof(*prepared));
    if (prepared == NULL) {
        return NULL;
    }
    prepared[0] = strdup(brsh_translate_external_command(args[0]));
    if (prepared[0] == NULL) {
        free(prepared);
        return NULL;
    }

    for (size_t i = 1; i <= argc; i++) {
        if (args[i] == NULL) {
            break;
        }
        if (args[i][0] == '-') {
            prepared[i] = strdup(args[i]);
            if (prepared[i] == NULL) {
                for (size_t j = 0; j < i; j++) {
                    free(prepared[j]);
                }
                free(prepared);
                return NULL;
            }
            char *equals = strchr(prepared[i], '=');
            size_t option_length = equals == NULL ? strlen(prepared[i])
                                                   : (size_t)(equals - prepared[i]);
            for (size_t j = 1; j < option_length; j++) {
                prepared[i][j] = (char)tolower((unsigned char)prepared[i][j]);
            }
        } else {
            prepared[i] = strdup(args[i]);
            if (prepared[i] == NULL) {
                for (size_t j = 0; j < i; j++) {
                    free(prepared[j]);
                }
                free(prepared);
                return NULL;
            }
        }
    }
    return prepared;
}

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
    char **prepared_args = brsh_prepare_external_arguments(args);
    if (prepared_args == NULL) {
        brsh_report_error("NÃO FOI POSSÍVEL PREPARAR OS ARGUMENTOS DO COMANDO",
                          args[0]);
        return 1;
    }
    pid_t pid = fork();
    if (pid == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL CRIAR O PROCESSO PARA EXECUTAR O COMANDO",
                          args[0]);
        return 1;
    }
    if (pid == 0) {
        brsh_reset_child_signals();
        execvp(prepared_args[0], prepared_args);
        int exec_error = errno;
        brsh_report_error("NÃO FOI POSSÍVEL INICIAR O COMANDO", prepared_args[0]);
        _exit(exec_error == ENOENT ? 127 : 126);
    }
    int status = 0;
    pid_t waited;
    do {
        waited = waitpid(pid, &status, 0);
    } while (waited == -1 && errno == EINTR);
    for (size_t i = 0; prepared_args[i] != NULL; i++) {
        free(prepared_args[i]);
    }
    free(prepared_args);
    if (waited == -1) {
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

static int brsh_apply_redirections(brsh_simple_command *command) {
        for (size_t i = 0; i < command->redirection_count; i++) {
            brsh_redirection *redirection = &command->redirections[i];
            int descriptor = -1;
            int flags = 0;
            if (redirection->kind == BRSH_REDIR_INPUT) {
                descriptor = open(redirection->target, O_RDONLY);
                if (descriptor == -1) {
                    brsh_report_error("NÃO FOI POSSÍVEL ABRIR A ENTRADA", redirection->target);
                    return -1;
                }
                if (dup2(descriptor, STDIN_FILENO) == -1) {
                    close(descriptor);
                    return -1;
                }
            } else if (redirection->kind == BRSH_REDIR_OUTPUT ||
                       redirection->kind == BRSH_REDIR_APPEND ||
                       redirection->kind == BRSH_REDIR_ERROR ||
                       redirection->kind == BRSH_REDIR_ERROR_APPEND) {
                flags = O_WRONLY | O_CREAT;
                if (redirection->kind == BRSH_REDIR_APPEND ||
                    redirection->kind == BRSH_REDIR_ERROR_APPEND) {
                    flags |= O_APPEND;
                } else {
                    flags |= O_TRUNC;
                }
                descriptor = open(redirection->target, flags, 0666);
                if (descriptor == -1) {
                    brsh_report_error("NÃO FOI POSSÍVEL ABRIR A SAÍDA",
                                      redirection->target);
                    return -1;
                }
                int destination = redirection->kind == BRSH_REDIR_ERROR ||
                                          redirection->kind == BRSH_REDIR_ERROR_APPEND
                                      ? STDERR_FILENO
                                      : STDOUT_FILENO;
                if (dup2(descriptor, destination) == -1) {
                    close(descriptor);
                    return -1;
                }
            } else {
                if (dup2(STDOUT_FILENO, STDERR_FILENO) == -1) {
                    return -1;
                }
                continue;
            }
            if (descriptor > STDERR_FILENO) {
                close(descriptor);
            }
        }
        return 0;
}

static int brsh_normalize_wait_status(int status) {
        if (WIFEXITED(status)) {
            return WEXITSTATUS(status);
        }
        if (WIFSIGNALED(status)) {
            return 128 + WTERMSIG(status);
        }
        return 1;
}

static int brsh_launch_simple(brsh_simple_command *command) {
        char **prepared_args = brsh_prepare_external_arguments(command->argv);
        if (prepared_args == NULL) {
            return 1;
        }
        pid_t pid = fork();
        if (pid == -1) {
            brsh_report_error("NÃO FOI POSSÍVEL CRIAR O PROCESSO PARA EXECUTAR O COMANDO",
                              command->argv[0]);
            return 1;
        }
        if (pid == 0) {
            brsh_reset_child_signals();
            if (brsh_apply_redirections(command) == -1) {
                _exit(1);
            }
            execvp(prepared_args[0], prepared_args);
            int exec_error = errno;
            brsh_report_error("NÃO FOI POSSÍVEL INICIAR O COMANDO", prepared_args[0]);
            _exit(exec_error == ENOENT ? 127 : 126);
        }
        int status = 0;
        pid_t waited;
        do {
            waited = waitpid(pid, &status, 0);
        } while (waited == -1 && errno == EINTR);
        for (size_t i = 0; prepared_args[i] != NULL; i++) {
            free(prepared_args[i]);
        }
        free(prepared_args);
        if (waited == -1) {
            return 1;
        }
        return brsh_normalize_wait_status(status);
}

static int brsh_execute_simple(brsh_simple_command *command, int last_status,
                               bool *should_exit) {
        if (command->argv == NULL || command->argv[0] == NULL) {
            return 0;
        }
        if (brsh_expand_simple_argv(command) == -1) {
            return 1;
        }
        if (command->redirection_count > 0) {
            pid_t pid = fork();
            if (pid == -1) {
                return 1;
            }
            if (pid == 0) {
                brsh_reset_child_signals();
                if (brsh_apply_redirections(command) == -1) {
                    _exit(1);
                }
                bool handled = false;
                bool child_exit = false;
                int builtin_status = brsh_execute_builtin(command->argv, &handled,
                                                           &child_exit, last_status);
                if (handled) {
                    _exit(builtin_status);
                }
                char **prepared = brsh_prepare_external_arguments(command->argv);
                if (prepared == NULL) {
                    _exit(1);
                }
                execvp(prepared[0], prepared);
                int exec_error = errno;
                brsh_report_error("NÃO FOI POSSÍVEL INICIAR O COMANDO",
                                  prepared[0]);
                _exit(exec_error == ENOENT ? 127 : 126);
            }
            int status = 0;
            pid_t waited;
            do {
                waited = waitpid(pid, &status, 0);
            } while (waited == -1 && errno == EINTR);
            if (waited == -1) {
                return 1;
            }
            return brsh_normalize_wait_status(status);
        }
        bool handled = false;
        int status = brsh_execute_builtin(command->argv, &handled, should_exit,
                                          last_status);
        if (handled) {
            return status;
        }
        return brsh_launch(command->argv);
}

int brsh_execute_command_line(brsh_command_line *command_line,
                              int last_status, bool *should_exit) {
        int status = last_status;
        brsh_list_operator previous = BRSH_LIST_NONE;

        for (size_t pipeline_index = 0;
             pipeline_index < command_line->pipeline_count;
             pipeline_index++) {
            brsh_pipeline *pipeline = &command_line->pipelines[pipeline_index];
            for (size_t command_index = 0;
                 command_index < pipeline->command_count;
                 command_index++) {
                if (brsh_expand_simple_argv(&pipeline->commands[command_index]) == -1) {
                    return 1;
                }
            }
        }

        for (size_t pipeline_index = 0;
             pipeline_index < command_line->pipeline_count;
             pipeline_index++) {
            if (pipeline_index > 0) {
                previous = command_line->operators[pipeline_index - 1];
                if ((previous == BRSH_LIST_AND && status != 0) ||
                    (previous == BRSH_LIST_OR && status == 0)) {
                    continue;
                }
            }

            brsh_pipeline *pipeline = &command_line->pipelines[pipeline_index];
            if (pipeline->command_count == 1) {
                status = brsh_execute_simple(&pipeline->commands[0], status,
                                             should_exit);
                if (*should_exit) {
                    return status;
                }
                continue;
            }

            int (*pipes)[2] = calloc(pipeline->command_count - 1, sizeof(*pipes));
            if (pipes == NULL) {
                return 1;
            }
            for (size_t i = 0; i + 1 < pipeline->command_count; i++) {
                if (pipe(pipes[i]) == -1) {
                    for (size_t j = 0; j < i; j++) {
                        close(pipes[j][0]);
                        close(pipes[j][1]);
                    }
                    free(pipes);
                    return 1;
                }
            }

            pid_t *pids = calloc(pipeline->command_count, sizeof(*pids));
            if (pids == NULL) {
                free(pipes);
                return 1;
            }
            for (size_t i = 0; i < pipeline->command_count; i++) {
                pids[i] = fork();
                if (pids[i] == -1) {
                    brsh_report_error("NÃO FOI POSSÍVEL CRIAR UM PROCESSO DO PIPELINE",
                                      NULL);
                    free(pids);
                    free(pipes);
                    return 1;
                }
                if (pids[i] == 0) {
                    brsh_reset_child_signals();
                    if (i > 0) {
                        dup2(pipes[i - 1][0], STDIN_FILENO);
                    }
                    if (i + 1 < pipeline->command_count) {
                        dup2(pipes[i][1], STDOUT_FILENO);
                    }
                    for (size_t j = 0; j + 1 < pipeline->command_count; j++) {
                        close(pipes[j][0]);
                        close(pipes[j][1]);
                    }
                    if (brsh_apply_redirections(&pipeline->commands[i]) == -1) {
                        _exit(1);
                    }
                    bool handled = false;
                    bool child_exit = false;
                    int builtin_status = brsh_execute_builtin(
                        pipeline->commands[i].argv, &handled, &child_exit, status);
                    if (handled) {
                        _exit(builtin_status);
                    }
                    char **prepared = brsh_prepare_external_arguments(
                        pipeline->commands[i].argv);
                    if (prepared == NULL) {
                        _exit(1);
                    }
                    execvp(prepared[0], prepared);
                    int exec_error = errno;
                    brsh_report_error("NÃO FOI POSSÍVEL INICIAR O COMANDO",
                                      prepared[0]);
                    _exit(exec_error == ENOENT ? 127 : 126);
                }
            }
            for (size_t i = 0; i + 1 < pipeline->command_count; i++) {
                close(pipes[i][0]);
                close(pipes[i][1]);
            }
            int last_pipeline_status = 0;
            for (size_t i = 0; i < pipeline->command_count; i++) {
                int child_status = 0;
                pid_t waited;
                do {
                    waited = waitpid(pids[i], &child_status, 0);
                } while (waited == -1 && errno == EINTR);
                if (i + 1 == pipeline->command_count) {
                    last_pipeline_status = brsh_normalize_wait_status(child_status);
                }
            }
            free(pids);
            free(pipes);
            status = last_pipeline_status;
        }
        return status;
    }
