#include "builtins.h" // brsh_execute_builtin, brsh_builtin_count, brsh_builtin_name
#include "errors.h" // brsh_report_error
#include "executor.h" // aliases de comandos externos
#include "history.h" // brsh_history_display
#include "print.h" // brsh_print_command
#include "shell.h" // BRSH_VERSION
#include "signals.h" // brsh_reset_child_signals
#include <ctype.h> // isdigit
#include <dirent.h> // leitura dos diretórios do PATH
#include <errno.h> // errno, EINTR, EIO
#include <fcntl.h> // open e flags de arquivos
#include <grp.h> // getgrnam
#include <pwd.h> // getpwnam
#include <stdint.h> // SIZE_MAX
#include <stdio.h> // printf, fprintf, puts e funções de entrada e saída
#include <stdlib.h> // EXIT_FAILURE, EXIT_SUCCESS
#include <string.h> // strcmp
#include <sys/stat.h> // mkdir, mode_t
#include <sys/types.h> // pid_t
#include <sys/wait.h> // waitpid e macros de status
#include <unistd.h> // chdir, getcwd

// POSIX disponibiliza o vetor de variáveis herdado pelo processo do shell.
extern char **environ;

static const char *brsh_builtin_syntax(size_t index);

static const char *const brsh_builtin_descriptions[] = {
    "Exibe os comandos incorporados, seus usos e exemplos.",
    "Exibe um resumo da gramática e dos built-ins.",
    "Exibe nome, autor, versão e propósito do brsh.",
    "Muda o diretório atual; sem destino usa HOME e - usa OLDPWD.",
    "Muda para o diretório pai.",
    "Muda para o diretório informado.",
    "Cria um diretório.",
    "Remove um diretório vazio.",
    "Renomeia um diretório.",
    "Lista os itens do primeiro nível de um diretório.",
    "Move ou renomeia um diretório.",
    "Copia um diretório recursivamente.",
    "Cria um arquivo vazio sem substituir um existente.",
    "Remove um arquivo.",
    "Move ou renomeia um arquivo.",
    "Renomeia um arquivo.",
    "Copia um arquivo.",
    "Escreve o conteúdo de um arquivo na saída padrão.",
    "Copia um arquivo, substituindo o destino.",
    "Anexa o conteúdo da origem ao destino.",
    "Exibe o diretório de trabalho atual.",
    "Alias de MOSTRAR-DIR.",
    "Imprime texto com opções de formatação, escapes e separadores.",
    "Limpa a tela usando sequências ANSI.",
    "Altera permissões octais de um arquivo ou diretório.",
    "Altera proprietário e/ou grupo de um caminho.",
    "Lista o ambiente ou define variáveis no shell.",
    "Exporta nomes ou atribuições para processos filhos.",
    "Remove variáveis do ambiente.",
    "Lê uma linha da entrada padrão.",
    "Lista os comandos mais recentes guardados nesta sessão.",
    "Encerra o shell com status opcional."
};

static const char *const brsh_builtin_examples[] = {
    "AJUDA; AJUDA IR-PARA",
    "MANUAL",
    "SOBRE",
    "IR-PARA; IR-PARA /tmp; IR-PARA -",
    "VOLTAR-DIR",
    "SALTAR-PARA /var/tmp",
    "CRIAR-PASTA notas",
    "REMOVER-PASTA notas",
    "RENOMEAR-PASTA antigo novo",
    "LISTAR-PASTA; LISTAR-PASTA /tmp",
    "MOVER-PASTA origem destino",
    "COPIAR-PASTA origem destino",
    "CRIAR-ARQUIVO rascunho.txt",
    "REMOVER-ARQUIVO rascunho.txt",
    "MOVER-ARQUIVO arquivo.txt pasta/",
    "RENOMEAR-ARQUIVO velho.txt novo.txt",
    "COPIAR-ARQUIVO origem.txt destino.txt",
    "LER-ARQUIVO README.MD",
    "SOBRESCREVER-ARQUIVO origem.txt destino.txt",
    "ADICIONAR-NO-ARQUIVO trecho.txt destino.txt",
    "MOSTRAR-DIR",
    "PRINTAR-DIR",
    "IMPRIMIR \"Olá\"; IMPRIMIR --SEPARADOR \"|\" A B",
    "LIMPAR",
    "MODIFICAR-PERMISSOES 0644 arquivo.txt",
    "ALTERAR-PROPRIEDADE usuario:grupo arquivo.txt",
    "VARIAVEIS; VARIAVEIS NOME=valor",
    "EXPORTAR NOME=valor; EXPORTAR NOME",
    "REMOVER-VARIAVEL NOME",
    "LER; LER RESPOSTA",
    "HISTORICO",
    "SAIR; SAIR 0"
};

// Todas as funções internas recebem o mesmo formato argv usado por execvp.
typedef int (*brsh_builtin_function)(char **args);

// Relaciona o nome digitado à função que o implementa.
typedef struct {
    const char *name;
    brsh_builtin_function function;
    size_t min_args;
    size_t max_args;
    const char *usage;
} brsh_builtin;

static const char *brsh_builtin_syntax(size_t index);

// Executa utilitários sem passar argumentos por um shell intermediário.
// Cada argumento permanece separado, então caminhos com espaços ou metacaracteres
// são tratados como nomes de caminho literais, não como sintaxe de shell.
static int brsh_run_utility(char *const command[]) {
    pid_t pid = fork();
    if (pid == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL CRIAR O PROCESSO PARA EXECUTAR O COMANDO",
                          command[0]);
        return -1;
    }

    if (pid == 0) {
        if (brsh_reset_child_signals() == -1) {
            brsh_report_error("NÃO FOI POSSÍVEL PREPARAR OS SINAIS DO PROCESSO",
                              command[0]);
            _exit(EXIT_FAILURE);
        }
        execvp(command[0], command);
        int exec_error = errno;
        brsh_report_error("NÃO FOI POSSÍVEL INICIAR O COMANDO", command[0]);
        _exit(exec_error == ENOENT ? 127 : 126);
    }

    int status;
    pid_t waited;
    do {
        waited = waitpid(pid, &status, 0);
    } while (waited == -1 && errno == EINTR);

    if (waited == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL AGUARDAR O FIM DO COMANDO",
                          command[0]);
        return -1;
    }
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        return 0;
    }
    if (WIFEXITED(status)) {
        int exit_status = WEXITSTATUS(status);
        if (exit_status != 0) {
            fprintf(stderr, "AVISO: O COMANDO '%s' TERMINOU COM CÓDIGO %d.\n",
                    command[0], exit_status);
        }
        return exit_status;
    } else if (WIFSIGNALED(status)) {
        fprintf(stderr, "AVISO: O COMANDO '%s' FOI INTERROMPIDO PELO SINAL %d.\n",
                command[0], WTERMSIG(status));
        return 128 + WTERMSIG(status);
    }
    return -1;
}

// Confere que um built-in recebeu a quantidade de argumentos declarada na tabela.
static bool brsh_check_arg_count(char **args, size_t min_args, size_t max_args,
                                 const char *usage) {
    size_t count = 0;
    while (args[count + 1] != NULL) {
        count++;
    }
    if (count < min_args || count > max_args) {
        fprintf(stderr, "ERRO: QUANTIDADE DE ARGUMENTOS INVÁLIDA. "
                        "SINTAXE CORRETA: %s.\n", usage);
        return false;
    }
    return true;
}

// Anexa bytes do arquivo de origem ao destino sem interpretar os caminhos.
// Recusa origem e destino que apontem para o mesmo arquivo para evitar autoanexação.
static int brsh_append_file_contents(const char *source_path,
                                     const char *destination_path) {
    int source_fd = open(source_path, O_RDONLY);
    if (source_fd == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL ABRIR O ARQUIVO DE ORIGEM",
                          source_path);
        return -1;
    }

    int destination_fd = open(destination_path, O_WRONLY | O_CREAT | O_APPEND, 0666);
    if (destination_fd == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL ABRIR OU CRIAR O ARQUIVO DE DESTINO",
                          destination_path);
        close(source_fd);
        return -1;
    }

    int result = 0;
    struct stat source_stat;
    struct stat destination_stat;
    if (fstat(source_fd, &source_stat) == -1 ||
        fstat(destination_fd, &destination_stat) == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL VERIFICAR OS ARQUIVOS",
                          source_path);
        result = -1;
    } else if (source_stat.st_dev == destination_stat.st_dev &&
               source_stat.st_ino == destination_stat.st_ino) {
        fprintf(stderr, "ERRO: A ORIGEM E O DESTINO APONTAM PARA O MESMO ARQUIVO. "
                        "INFORME DOIS ARQUIVOS DIFERENTES.\n");
        result = -1;
    }

    char buffer[8192];
    while (result == 0) {
        ssize_t bytes_read;
        do {
            bytes_read = read(source_fd, buffer, sizeof(buffer));
        } while (bytes_read == -1 && errno == EINTR);

        if (bytes_read == 0) {
            break;
        }
        if (bytes_read == -1) {
            brsh_report_error("NÃO FOI POSSÍVEL LER O ARQUIVO DE ORIGEM",
                              source_path);
            result = -1;
            break;
        }

        size_t offset = 0;
        while (offset < (size_t)bytes_read) {
            ssize_t bytes_written = write(
                destination_fd, buffer + offset, (size_t)bytes_read - offset);
            if (bytes_written == -1 && errno == EINTR) {
                continue;
            }
            if (bytes_written <= 0) {
                if (bytes_written == 0) {
                    errno = EIO;
                }
                brsh_report_error("NÃO FOI POSSÍVEL ESCREVER NO ARQUIVO DE DESTINO",
                                  destination_path);
                result = -1;
                break;
            }
            offset += (size_t)bytes_written;
        }
    }

    if (close(source_fd) == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL FECHAR O ARQUIVO DE ORIGEM",
                          source_path);
        result = -1;
    }
    if (close(destination_fd) == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL FECHAR O ARQUIVO DE DESTINO",
                          destination_path);
        result = -1;
    }
    return result;
}

// BUILT IN FUNCTIONS
// ------------------------------------------
// AJUDA, MANUAL E INFORMAÇÕES  
// ------------------------------------------
// SOBRE imprime nome, autoria, versão e propósito do projeto.
// A versão vem da constante BRSH_VERSION definida em shell.h.
static int brsh_info(char **args) {
    (void)args;
    puts("BRSH: UM INTERPRETADOR SIMPLES DE COMANDOS EM PORTUGUÊS BRASILEIRO!");
    puts("AUTOR: PEDRO ANTÔNIO HEINRICH NETO");
    printf("VERSÃO: %s\n", BRSH_VERSION);
    puts("PROPÓSITO: EXECUTAR COMANDOS E GERENCIAR PROCESSOS EM PORTUGUÊS.");
    return 0;
}

// MANUAL imprime uma visão da gramática, códigos de saída e sintaxe dos built-ins.
// O arquivo MANUAL.md contém a referência completa com descrições e exemplos.
static int brsh_manual(char **args) {
    (void)args;
    puts("BRSH - MANUAL RESUMIDO");
    puts("CADA LINHA EXECUTA UM COMANDO. ASPAS AGRUPAM ARGUMENTOS; \\ ESCAPA CARACTERES.");
    puts("APENAS $? É EXPANDIDO FORA DE ASPAS SIMPLES; TUBOS E REDIRECIONAMENTOS "
         "NÃO SÃO SUPORTADOS.");
    puts("CÓDIGOS: 0 SUCESSO, 1 FALHA, 2 SINTAXE OU USO, 126 EXECUÇÃO NEGADA, "
         "127 COMANDO NÃO ENCONTRADO.");
    puts("COMANDOS EMBUTIDOS (SINTAXE):");
    for (size_t i = 0; i < brsh_builtin_count(); i++) {
        printf("  %s\n", brsh_builtin_syntax(i));
    }
    puts("PARA DETALHES E EXEMPLOS, CONSULTE O ARQUIVO DE MANUAL DO PROJETO.");
    return 0;
}   

static int brsh_compare_strings(const void *left, const void *right) {
    const char *const *left_string = left;
    const char *const *right_string = right;
    return strcmp(*left_string, *right_string);
}

// Lista nomes únicos de executáveis encontrados nos diretórios do PATH.
static void brsh_list_external_commands(void) {
    const char *path = getenv("PATH");
    if (path == NULL || path[0] == '\0') {
        puts("  Nenhum diretório disponível em PATH.");
        return;
    }

    char *path_copy = strdup(path);
    if (path_copy == NULL) {
        brsh_report_error("NÃO FOI POSSÍVEL LER O PATH", NULL);
        return;
    }

    char **names = NULL;
    size_t count = 0;
    size_t capacity = 0;
    char *save = NULL;
    for (char *directory = strtok_r(path_copy, ":", &save);
         directory != NULL;
         directory = strtok_r(NULL, ":", &save)) {
        if (directory[0] == '\0') {
            directory = ".";
        }
        DIR *stream = opendir(directory);
        if (stream == NULL) {
            continue;
        }
        for (struct dirent *entry = readdir(stream); entry != NULL;
             entry = readdir(stream)) {
            if (entry->d_name[0] == '\0') {
                continue;
            }
            char *candidate = malloc(strlen(directory) + strlen(entry->d_name) + 2);
            if (candidate == NULL) {
                closedir(stream);
                free(path_copy);
                for (size_t i = 0; i < count; i++) {
                    free(names[i]);
                }
                free(names);
                brsh_report_error("NÃO FOI POSSÍVEL LISTAR COMANDOS EXTERNOS",
                                  NULL);
                return;
            }
            sprintf(candidate, "%s/%s", directory, entry->d_name);
            struct stat candidate_status;
            if (stat(candidate, &candidate_status) == 0 &&
                S_ISREG(candidate_status.st_mode) &&
                access(candidate, X_OK) == 0) {
                char *name = strdup(entry->d_name);
                if (name != NULL) {
                    if (count == capacity) {
                        size_t new_capacity = capacity == 0 ? 128 : capacity * 2;
                        char **grown = realloc(names, new_capacity * sizeof(*grown));
                        if (grown == NULL) {
                            free(name);
                            free(candidate);
                            closedir(stream);
                            free(path_copy);
                            for (size_t i = 0; i < count; i++) {
                                free(names[i]);
                            }
                            free(names);
                            brsh_report_error("NÃO FOI POSSÍVEL LISTAR COMANDOS EXTERNOS",
                                              NULL);
                            return;
                        }
                        names = grown;
                        capacity = new_capacity;
                    }
                    names[count++] = name;
                }
            }
            free(candidate);
        }
        closedir(stream);
    }
    free(path_copy);

    if (count > 1) {
        qsort(names, count, sizeof(*names), brsh_compare_strings);
    }
    const char *previous = NULL;
    for (size_t i = 0; i < count; i++) {
        if (previous == NULL || strcmp(previous, names[i]) != 0) {
            printf("  %s\n", names[i]);
            previous = names[i];
        }
    }
    for (size_t i = 0; i < count; i++) {
        free(names[i]);
    }
    free(names);
}

// AJUDA mostra todos os built-ins e os executáveis externos visíveis no PATH.
// AJUDA <COMANDO> mostra o uso detalhado de um built-in registrado.
static int brsh_help(char **args) {
    puts("BRSH: UM INTERPRETADOR SIMPLES DE COMANDOS EM PORTUGUÊS BRASILEIRO!");
    puts("DIGITE O NOME DO PROGRAMA E SEUS ARGUMENTOS; DEPOIS, PRESSIONE "
         "A TECLA DE CONFIRMAÇÃO.");

    if (args[1] != NULL) {
        for (size_t i = 0; i < brsh_builtin_count(); i++) {
            if (strcmp(args[1], brsh_builtin_name(i)) == 0) {
                printf("COMANDO: %s\n", brsh_builtin_name(i));
                printf("USO: %s\n", brsh_builtin_syntax(i));
                printf("DESCRIÇÃO: %s\n", brsh_builtin_descriptions[i]);
                printf("EXEMPLOS: %s\n", brsh_builtin_examples[i]);
                return 0;
            }
        }
        printf("COMANDO EXTERNO: %s\n", args[1]);
        puts("USO: <comando> [argumentos] [opções]");
        puts("DESCRIÇÃO: Programa externo localizado pelo PATH; consulte o "
             "manual próprio do programa com sua opção de ajuda.");
        puts("EXEMPLO: <comando> --help (quando suportado pelo programa)");
        return 0;
    }

    puts("");
    puts("COMANDOS EMBUTIDOS:");
    for (size_t i = 0; i < brsh_builtin_count(); i++) {
        printf("  %s\n", brsh_builtin_syntax(i));
        printf("    %s\n", brsh_builtin_descriptions[i]);
        printf("    EXEMPLOS: %s\n", brsh_builtin_examples[i]);
    }
    puts("");
    puts("COMANDOS EXTERNOS ENCONTRADOS NO PATH:");
    brsh_list_external_commands();
    puts("");
    puts("APELIDOS EM PORTUGUÊS PARA PROGRAMAS EXTERNOS:");
    for (size_t i = 0; i < brsh_external_alias_count(); i++) {
        printf("  %s\n", brsh_external_alias_name(i));
    }
    puts("Programas externos aceitam os argumentos e opções definidos por cada "
         "programa.");
    puts("USE AJUDA <COMANDO> PARA VER A FORMA DE USO DETALHADA DE UM BUILT-IN.");
    return 0;
}
// ------------------------------------------
// MOVIMENTAÇÃO ENTRE PASTAS (DIRETÓRIOS)
// ------------------------------------------
// IR-PARA muda o diretório do shell e mantém PWD/OLDPWD coerentes.
static int brsh_cd(char **args) {
    char old_directory[4096];
    char new_directory[4096];
    if (getcwd(old_directory, sizeof(old_directory)) == NULL) {
        brsh_report_error("NÃO FOI POSSÍVEL OBTER O DIRETÓRIO ATUAL", NULL);
        return 1;
    }

    const char *destination = args[1];
    if (destination == NULL) {
        destination = getenv("HOME");
        if (destination == NULL || destination[0] == '\0') {
            brsh_report_error("A VARIÁVEL HOME NÃO ESTÁ DEFINIDA", NULL);
            return 1;
        }
    } else if (strcmp(destination, "-") == 0) {
        destination = getenv("OLDPWD");
        if (destination == NULL || destination[0] == '\0') {
            brsh_report_error("A VARIÁVEL OLDPWD NÃO ESTÁ DEFINIDA", NULL);
            return 1;
        }
    }

    if (chdir(destination) != 0) {
        brsh_report_error("NÃO FOI POSSÍVEL MUDAR PARA O DIRETÓRIO",
                          destination);
        return 1;
    }
    if (getcwd(new_directory, sizeof(new_directory)) == NULL) {
        brsh_report_error("NÃO FOI POSSÍVEL OBTER O NOVO DIRETÓRIO ATUAL", NULL);
        return 1;
    }
    if (setenv("OLDPWD", old_directory, 1) == -1 ||
        setenv("PWD", new_directory, 1) == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL ATUALIZAR PWD OU OLDPWD", NULL);
        return 1;
    }
    if (args[1] != NULL && strcmp(args[1], "-") == 0) {
        puts(new_directory);
    }
    return 0;
}

// VOLTAR-DIR volta ao diretório pai usando chdir(".."); não mantém histórico.
// Exemplo: se o diretório atual for /home/pedro, o novo será /home.
static int brsh_cd_back(char **args) {
    (void)args;
    if (chdir("..") != 0) {
        brsh_report_error("NÃO FOI POSSÍVEL VOLTAR AO DIRETÓRIO ANTERIOR",
                          "..");
        return 1;
    }
    return 0;
}
// SALTAR-PARA muda o diretório atual para o caminho informado.
// Exemplo: SALTAR-PARA /tmp faz MOSTRAR-DIR exibir "DIRETÓRIO ATUAL: /tmp".
static int brsh_cd_jump_to_dir(char **args) {
    if (chdir(args[1]) != 0) {
        brsh_report_error("NÃO FOI POSSÍVEL MUDAR PARA O DIRETÓRIO",
                          args[1]);
        return 1;
    }
    return 0;
}
// --------------------------   

 // LISTAGEM E MANIPULAÇÃO DE ARQUIVOS E PASTAS
// PASTAS
// CRIAR-PASTA cria um diretório com permissão 0755; não cria pais inexistentes.
static int brsh_create_dir(char **args) {
    if (mkdir(args[1], 0755) != 0) {
        brsh_report_error("NÃO FOI POSSÍVEL CRIAR A PASTA", args[1]);
        return 1;
    } else {
        printf("PASTA '%s' CRIADA COM SUCESSO.\n", args[1]);
    }
    return 0;
}
// REMOVER-PASTA remove um diretório vazio; não remove diretórios com arquivos.
static int brsh_remove_dir(char **args) {
    if (rmdir(args[1]) != 0) {
        brsh_report_error("NÃO FOI POSSÍVEL REMOVER A PASTA", args[1]);
        return 1;
    } else {
        printf("PASTA '%s' REMOVIDA COM SUCESSO.\n", args[1]);
    }
    return 0;
}
// RENOMEAR-PASTA renomeia um diretório; não altera conteúdo, apenas o nome.
static int brsh_builtin_rename_dir(char **args) {
    if (rename(args[1], args[2]) != 0) {
        brsh_report_error("NÃO FOI POSSÍVEL RENOMEAR A PASTA", args[1]);
        return 1;
    } else {
        printf("PASTA '%s' RENOMEADA PARA '%s' COM SUCESSO.\n", args[1], args[2]);
    }
    return 0;
}
// Lista somente os itens do primeiro nível; diretórios aparecem com "/" no nome.
// -A inclui ocultos, -h facilita a leitura dos tamanhos e --color destaca tipos.
// Sem argumento, usa o diretório atual; com argumento, usa o caminho informado.
static int brsh_list_dir(char **args) {
    char *directory = args[1] == NULL ? "." : args[1];

    printf("\nCONTEÚDO DE: %s\n", directory);
    puts("------------------------------------------------------------");
    fflush(stdout);

    char *command[] = {"ls", "-lhAp", "--color=auto", "--", directory, NULL};
    int status = brsh_run_utility(command);
    return status < 0 ? 1 : status;
}

static int brsh_move_dir(char **args) {
    if (rename(args[1], args[2]) != 0) {
        brsh_report_error("NÃO FOI POSSÍVEL MOVER A PASTA", args[1]);
        return 1;
    } else {
        printf("PASTA '%s' MOVIDA PARA '%s' COM SUCESSO.\n", args[1], args[2]);
    }
    return 0;
}   

static int brsh_copy_dir(char **args) {
    char *command[] = {"cp", "-r", "--", args[1], args[2], NULL};
    int status = brsh_run_utility(command);
    if (status == 0) {
        printf("PASTA '%s' COPIADA PARA '%s' COM SUCESSO.\n", args[1], args[2]);
    }
    return status < 0 ? 1 : status;
}       

// ------------------------------------------

// LISTAGEM E MANIPULAÇÃO DE ARQUIVOS E PASTAS
// ARQUIVOS
// CRIAR-ARQUIVO cria um arquivo vazio; falha se o arquivo já existir ou se não houver permissão de criação.
// Exemplo: CRIAR-ARQUIVO nome_do_arquivo.txt cria o arquivo se não existir e houver permissão.
static int brsh_create_file(char **args) {
    int file_fd = open(args[1], O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (file_fd == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL CRIAR O ARQUIVO", args[1]);
        return 1;
    }
    if (close(file_fd) == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL FECHAR O ARQUIVO RECÉM-CRIADO",
                          args[1]);
        return 1;
    }
    printf("ARQUIVO '%s' CRIADO COM SUCESSO.\n", args[1]);
    return 0;
}

// REMOVER-ARQUIVO remove um arquivo; não remove diretórios.
// Exemplo: REMOVER-ARQUIVO nome_do_arquivo.txt remove o arquivo se existir e houver permissão.
static int brsh_remove_file(char **args) {
    if (unlink(args[1]) != 0) {
        brsh_report_error("NÃO FOI POSSÍVEL REMOVER O ARQUIVO", args[1]);
        return 1;
    } else {
        printf("ARQUIVO '%s' REMOVIDO COM SUCESSO.\n", args[1]);
    }
    return 0;
}   

// MOVER-ARQUIVO move ou renomeia um arquivo; não altera conteúdo, apenas o nome.
// Exemplo: MOVER-ARQUIVO nome_antigo.txt nome_novo.txt move o arquivo se existir e houver permissão.   
static int brsh_move_file(char **args) {
    if (rename(args[1], args[2]) != 0) {
        brsh_report_error("NÃO FOI POSSÍVEL MOVER O ARQUIVO", args[1]);
        return 1;
    } else {
        printf("ARQUIVO '%s' MOVIDO PARA '%s' COM SUCESSO.\n", args[1], args[2]);
    }
    return 0;
}   

// RENOMEAR-ARQUIVO renomeia um arquivo; não altera conteúdo, apenas o nome.
// Exemplo: RENOMEAR-ARQUIVO nome_antigo.txt nome_novo.txt renomeia o arquivo se existir e houver permissão.
static int brsh_rename_file(char **args) {
    if (rename(args[1], args[2]) != 0) {
        brsh_report_error("NÃO FOI POSSÍVEL RENOMEAR O ARQUIVO", args[1]);
        return 1;
    } else {
        printf("ARQUIVO '%s' RENOMEADO PARA '%s' COM SUCESSO.\n", args[1], args[2]);
    }
    return 0;
}   

// COPIAR-ARQUIVO copia um arquivo; não altera conteúdo, apenas cria uma cópia.
// Exemplo: COPIAR-ARQUIVO nome_origem.txt nome_destino.txt cria uma cópia se o arquivo de origem existir e houver permissão de cópia.
static int brsh_copy_file(char **args) {
    char *command[] = {"cp", "--", args[1], args[2], NULL};
    int status = brsh_run_utility(command);
    if (status == 0) {
        printf("ARQUIVO '%s' COPIADO PARA '%s' COM SUCESSO.\n", args[1], args[2]);
    }
    return status < 0 ? 1 : status;
}

// SOBRESCREVER-ARQUIVO copia um arquivo de origem para um destino, sobrescrevendo o destino.
// Exemplo: SOBRESCREVER-ARQUIVO nome_origem.txt nome_destino.txt sobrescreve o arquivo de destino se o arquivo de origem existir e houver permissão de sobrescrita.
static int brsh_overwrite_file(char **args) {
    char *command[] = {"cp", "-f", "--", args[1], args[2], NULL};
    int status = brsh_run_utility(command);
    if (status == 0) {
        printf("ARQUIVO '%s' SOBRESCREVEU '%s' COM SUCESSO.\n", args[1], args[2]);
    }
    return status < 0 ? 1 : status;
}   

// ANEXAR-ARQUIVO anexa o conteúdo de um arquivo de origem a um arquivo de destino.
// Exemplo: ANEXAR-ARQUIVO nome_origem.txt nome_destino.txt anexa o conteúdo do arquivo de origem ao final do arquivo de destino se o arquivo de origem existir e houver permissão de anexação.
static int brsh_append_file(char **args) {
    if (brsh_append_file_contents(args[1], args[2]) == 0) {
        printf("ARQUIVO '%s' ANEXADO A '%s' COM SUCESSO.\n", args[1], args[2]);
        return 0;
    }
    return 1;
}

// ------------------------------------------

// COMANDOS DE EXIBIR CONTEÚDO

// MOSTRAR-DIR exibem o diretório atual.
// Em sucesso, imprimem "DIRETÓRIO ATUAL: <caminho>"; falhas vão para stderr.
static int brsh_print_dir(char **args) {
    (void)args;
    char cwd[4096];

    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        brsh_report_error("NÃO FOI POSSÍVEL OBTER O DIRETÓRIO ATUAL", NULL);
        return 1;
    }
    printf("DIRETÓRIO ATUAL: %s\n", cwd);
    return 0;
}

// LER-ARQUIVO copia o conteúdo de args[1] para stdout linha a linha.
// Exemplo: LER-ARQUIVO README.MD exibe o texto; erros são informados em stderr.
static int brsh_read_file(char **args) {
    FILE *file = fopen(args[1], "r");
    if (file == NULL) {
        brsh_report_error("NÃO FOI POSSÍVEL ABRIR O ARQUIVO PARA LEITURA",
                          args[1]);
        return 1;
    }

    char line[1024];
    while (fgets(line, sizeof(line), file) != NULL) {
        fputs(line, stdout);
    }

    int read_failed = ferror(file);
    if (read_failed) {
        brsh_report_error("OCORREU UMA FALHA AO LER O ARQUIVO", args[1]);
    }
    if (fclose(file) == EOF) {
        brsh_report_error("NÃO FOI POSSÍVEL FECHAR O ARQUIVO", args[1]);
        return 1;
    }
    return read_failed ? 1 : 0;
}

// Retorna 1 para ID decimal válido, 0 para nome e -1 para overflow numérico.
static int brsh_parse_numeric_id(const char *text, unsigned long *value) {
    if (text == NULL || *text == '\0') {
        return 0;
    }
    for (const unsigned char *cursor = (const unsigned char *)text;
         *cursor != '\0'; cursor++) {
        if (!isdigit(*cursor)) {
            return 0;
        }
    }

    errno = 0;
    char *end = NULL;
    unsigned long parsed = strtoul(text, &end, 10);
    if (errno == ERANGE || end == text || *end != '\0') {
        return -1;
    }
    *value = parsed;
    return 1;
}

static int brsh_resolve_uid(const char *text, uid_t *uid) {
    unsigned long numeric;
    int numeric_result = brsh_parse_numeric_id(text, &numeric);
    if (numeric_result == -1) {
        fprintf(stderr, "ERRO: O NÚMERO DE IDENTIFICAÇÃO DO USUÁRIO ESTÁ FORA "
                        "DO INTERVALO ACEITO: %s.\n", text);
        return -1;
    }
    if (numeric_result == 1) {
        uid_t converted = (uid_t)numeric;
        if ((unsigned long)converted != numeric) {
            fprintf(stderr, "ERRO: O NÚMERO DE IDENTIFICAÇÃO DO USUÁRIO ESTÁ "
                            "FORA DO INTERVALO ACEITO: %s.\n", text);
            return -1;
        }
        *uid = converted;
        return 0;
    }

    errno = 0;
    struct passwd *entry = getpwnam(text);
    if (entry == NULL) {
        if (errno != 0) {
            brsh_report_error("NÃO FOI POSSÍVEL CONSULTAR O CADASTRO DO USUÁRIO",
                              text);
        } else {
            fprintf(stderr, "ERRO: O USUÁRIO '%s' NÃO FOI ENCONTRADO. "
                            "CONFIRA O NOME OU INFORME UM NÚMERO DE "
                            "IDENTIFICAÇÃO VÁLIDO.\n", text);
        }
        return -1;
    }
    *uid = entry->pw_uid;
    return 0;
}

static int brsh_resolve_gid(const char *text, gid_t *gid) {
    unsigned long numeric;
    int numeric_result = brsh_parse_numeric_id(text, &numeric);
    if (numeric_result == -1) {
        fprintf(stderr, "ERRO: O NÚMERO DE IDENTIFICAÇÃO DO GRUPO ESTÁ FORA "
                        "DO INTERVALO ACEITO: %s.\n", text);
        return -1;
    }
    if (numeric_result == 1) {
        gid_t converted = (gid_t)numeric;
        if ((unsigned long)converted != numeric) {
            fprintf(stderr, "ERRO: O NÚMERO DE IDENTIFICAÇÃO DO GRUPO ESTÁ "
                            "FORA DO INTERVALO ACEITO: %s.\n", text);
            return -1;
        }
        *gid = converted;
        return 0;
    }

    errno = 0;
    struct group *entry = getgrnam(text);
    if (entry == NULL) {
        if (errno != 0) {
            brsh_report_error("NÃO FOI POSSÍVEL CONSULTAR O CADASTRO DO GRUPO",
                              text);
        } else {
            fprintf(stderr, "ERRO: O GRUPO '%s' NÃO FOI ENCONTRADO. "
                            "CONFIRA O NOME OU INFORME UM NÚMERO DE "
                            "IDENTIFICAÇÃO VÁLIDO.\n", text);
        }
        return -1;
    }
    *gid = entry->gr_gid;
    return 0;
}

// Altera permissões com chmod; o modo aceito é octal de até quatro dígitos.
static int brsh_change_permissions(char **args) {
    const char *mode_text = args[1];
    size_t mode_length = strlen(mode_text);
    if (mode_length == 0 || mode_length > 5) {
        fprintf(stderr, "ERRO: MODO DE PERMISSÃO INVÁLIDO: '%s'. INFORME UM "
                        "VALOR OCTAL DE ATÉ QUATRO DÍGITOS, USANDO APENAS "
                        "OS NÚMEROS DE 0 A 7.\n", mode_text);
        return 2;
    }

    unsigned int mode = 0;
    for (const unsigned char *cursor = (const unsigned char *)mode_text;
         *cursor != '\0'; cursor++) {
        if (*cursor < '0' || *cursor > '7') {
            fprintf(stderr, "ERRO: MODO DE PERMISSÃO INVÁLIDO: '%s'. INFORME "
                            "UM VALOR OCTAL, USANDO APENAS OS NÚMEROS DE 0 A 7.\n",
                    mode_text);
            return 2;
        }
        mode = mode * 8 + (unsigned int)(*cursor - '0');
    }
    if (mode > 07777) {
        fprintf(stderr, "ERRO: MODO DE PERMISSÃO FORA DO INTERVALO: '%s'. "
                        "O VALOR ACEITO VAI DE 0000 A 07777.\n", mode_text);
        return 2;
    }

    if (chmod(args[2], (mode_t)mode) == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL ALTERAR AS PERMISSÕES",
                          args[2]);
        return 1;
    }
    printf("PERMISSÕES DE '%s' ALTERADAS PARA %04o.\n", args[2], mode);
    return 0;
}

// Resolve proprietário/grupo por nome ou ID decimal e aplica a alteração via chown.
static int brsh_change_owner(char **args) {
    char *owner_spec = strdup(args[1]);
    if (owner_spec == NULL) {
        brsh_report_error("NÃO FOI POSSÍVEL RESERVAR MEMÓRIA PARA O PROPRIETÁRIO",
                          args[1]);
        return 1;
    }

    uid_t uid = (uid_t)-1;
    gid_t gid = (gid_t)-1;
    char *group_spec = strchr(owner_spec, ':');
    if (group_spec != NULL) {
        *group_spec++ = '\0';
    }
    if ((group_spec == NULL && owner_spec[0] == '\0') ||
        (group_spec != NULL &&
         (strchr(group_spec, ':') != NULL ||
          (owner_spec[0] == '\0' && group_spec[0] == '\0')))) {
        fprintf(stderr,
                "ERRO: PROPRIETÁRIO OU GRUPO INFORMADO EM FORMATO INVÁLIDO. "
                "USE USUÁRIO[:GRUPO] OU :GRUPO; DEIXE VAZIO O CAMPO QUE NÃO "
                "DESEJA ALTERAR.\n");
        free(owner_spec);
        return 2;
    }

    if (owner_spec[0] != '\0' && brsh_resolve_uid(owner_spec, &uid) == -1) {
        free(owner_spec);
        return 1;
    }
    if (group_spec != NULL && group_spec[0] != '\0' &&
        brsh_resolve_gid(group_spec, &gid) == -1) {
        free(owner_spec);
        return 1;
    }
    free(owner_spec);

    if (chown(args[2], uid, gid) == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL ALTERAR O PROPRIETÁRIO OU GRUPO",
                          args[2]);
        return 1;
    }
    printf("PROPRIETÁRIO OU GRUPO DE '%s' ALTERADO COM SUCESSO.\n", args[2]);
    return 0;
}

// UTILITÁRIOS

// LIMPAR envia sequências ANSI para mover o cursor ao início e limpar a tela.
// Em terminal compatível, a tela fica limpa; nenhum texto descritivo é impresso.
static int brsh_clear(char **args) {
    (void)args;
    fputs("\033[H\033[J", stdout);
    return 0;
}

// VARIAVEIS lista o ambiente ou define entradas NOME=valor no shell.
static int brsh_env(char **args) {
    if (args[1] == NULL) {
        for (char **entry = environ; entry != NULL && *entry != NULL; entry++) {
            puts(*entry);
        }
        return 0;
    }

    for (char **argument = &args[1]; *argument != NULL; argument++) {
        char *equals = strchr(*argument, '=');
        if (equals == NULL || equals == *argument) {
            fprintf(stderr, "ERRO: ESPERADO NOME=valor, RECEBIDO '%s'.\n",
                    *argument);
            return 2;
        }
        *equals = '\0';
        if (setenv(*argument, equals + 1, 1) == -1) {
            brsh_report_error("NÃO FOI POSSÍVEL DEFINIR A VARIÁVEL",
                              *argument);
            *equals = '=';
            return 1;
        }
        *equals = '=';
    }
    return 0;
}

static int brsh_export(char **args) {
    for (char **argument = &args[1]; *argument != NULL; argument++) {
        char *equals = strchr(*argument, '=');
        if (equals != NULL) {
            *equals = '\0';
            if (setenv(*argument, equals + 1, 1) == -1) {
                brsh_report_error("NÃO FOI POSSÍVEL EXPORTAR A VARIÁVEL",
                                  *argument);
                *equals = '=';
                return 1;
            }
            *equals = '=';
        } else if (getenv(*argument) == NULL) {
            if (setenv(*argument, "", 1) == -1) {
                brsh_report_error("NÃO FOI POSSÍVEL EXPORTAR A VARIÁVEL",
                                  *argument);
                return 1;
            }
        }
    }
    return 0;
}

static int brsh_unset(char **args) {
    for (char **argument = &args[1]; *argument != NULL; argument++) {
        if (unsetenv(*argument) == -1) {
            brsh_report_error("NÃO FOI POSSÍVEL REMOVER A VARIÁVEL",
                              *argument);
            return 1;
        }
    }
    return 0;
}

static int brsh_read(char **args) {
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length = getline(&line, &capacity, stdin);
    if (length == -1) {
        free(line);
        if (ferror(stdin)) {
            brsh_report_error("NÃO FOI POSSÍVEL LER A ENTRADA", NULL);
            return 1;
        }
        return 1;
    }
    if (length > 0 && line[length - 1] == '\n') {
        line[--length] = '\0';
    }
    if (length > 0 && line[length - 1] == '\r') {
        line[--length] = '\0';
    }
    if (args[1] != NULL && setenv(args[1], line, 1) == -1) {
        brsh_report_error("NÃO FOI POSSÍVEL GUARDAR O VALOR LIDO", args[1]);
        free(line);
        return 1;
    }
    free(line);
    return 0;
}

// HISTORICO exibe as linhas armazenadas na memória da sessão atual.
static int brsh_history(char **args) {
    (void)args;
    return brsh_history_display();
}

// Tabela que associa cada nome digitado à função do built-in correspondente.
// Aliases podem apontar para a mesma função, como MOSTRAR-DIR e PRINTAR-DIR.
#define BRSH_BUILTIN(name, function, min, max, syntax) \
    {name, function, min, max, syntax}

static const brsh_builtin builtins[] = {
    // AJUDA, MANUAL E INFORMAÇÕES
    BRSH_BUILTIN("AJUDA", brsh_help, 0, 1, "AJUDA [COMANDO]"),
    BRSH_BUILTIN("MANUAL", brsh_manual, 0, 0, "MANUAL"),
    BRSH_BUILTIN("SOBRE", brsh_info, 0, 0, "SOBRE"),
    
    // MOVIMENTAÇÃO ENTRE PASTAS (DIRETÓRIOS)
    BRSH_BUILTIN("IR-PARA", brsh_cd, 0, 1, "IR-PARA [DIRETÓRIO|-]"),
    BRSH_BUILTIN("VOLTAR-DIR", brsh_cd_back, 0, 0, "VOLTAR-DIR"),
    BRSH_BUILTIN("SALTAR-PARA", brsh_cd_jump_to_dir, 1, 1,
                 "SALTAR-PARA <DIRETÓRIO>"),
    
    // LISTAGEM E MANIPULAÇÃO DE ARQUIVOS E PASTAS
    // PASTAS
    BRSH_BUILTIN("CRIAR-PASTA", brsh_create_dir, 1, 1,
                 "CRIAR-PASTA <CAMINHO>"),
    BRSH_BUILTIN("REMOVER-PASTA", brsh_remove_dir, 1, 1,
                 "REMOVER-PASTA <CAMINHO>"),
    BRSH_BUILTIN("RENOMEAR-PASTA", brsh_builtin_rename_dir, 2, 2,
                 "RENOMEAR-PASTA <ORIGEM> <DESTINO>"),
    BRSH_BUILTIN("LISTAR-PASTA", brsh_list_dir, 0, 1,
                 "LISTAR-PASTA [DIRETÓRIO]"),
    BRSH_BUILTIN("MOVER-PASTA", brsh_move_dir, 2, 2,
                 "MOVER-PASTA <ORIGEM> <DESTINO>"),
    BRSH_BUILTIN("COPIAR-PASTA", brsh_copy_dir, 2, 2,
                 "COPIAR-PASTA <ORIGEM> <DESTINO>"),
    
    // ARQUIVOS
    BRSH_BUILTIN("CRIAR-ARQUIVO", brsh_create_file, 1, 1,
                 "CRIAR-ARQUIVO <CAMINHO>"),
    BRSH_BUILTIN("REMOVER-ARQUIVO", brsh_remove_file, 1, 1,
                 "REMOVER-ARQUIVO <CAMINHO>"),
    BRSH_BUILTIN("MOVER-ARQUIVO", brsh_move_file, 2, 2,
                 "MOVER-ARQUIVO <ORIGEM> <DESTINO>"),
    BRSH_BUILTIN("RENOMEAR-ARQUIVO", brsh_rename_file, 2, 2,
                 "RENOMEAR-ARQUIVO <ORIGEM> <DESTINO>"),
    BRSH_BUILTIN("COPIAR-ARQUIVO", brsh_copy_file, 2, 2,
                 "COPIAR-ARQUIVO <ORIGEM> <DESTINO>"),
    BRSH_BUILTIN("LER-ARQUIVO", brsh_read_file, 1, 1,
                 "LER-ARQUIVO <CAMINHO>"),
    BRSH_BUILTIN("SOBRESCREVER-ARQUIVO", brsh_overwrite_file, 2, 2,
                 "SOBRESCREVER-ARQUIVO <ORIGEM> <DESTINO>"),
    BRSH_BUILTIN("ADICIONAR-NO-ARQUIVO", brsh_append_file, 2, 2,
                 "ADICIONAR-NO-ARQUIVO <ORIGEM> <DESTINO>"),

    
    // COMANDOS DE EXIBIR CONTEÚDOS
    BRSH_BUILTIN("MOSTRAR-DIR", brsh_print_dir, 0, 0, "MOSTRAR-DIR"),
    BRSH_BUILTIN("PRINTAR-DIR", brsh_print_dir, 0, 0, "PRINTAR-DIR"),
    BRSH_BUILTIN("IMPRIMIR", brsh_print_command, 0, SIZE_MAX,
                 "IMPRIMIR [OPÇÕES] [TEXTO ...]"),
    BRSH_BUILTIN("LIMPAR", brsh_clear, 0, 0, "LIMPAR"),

    // PERMISSÕES E PROPRIEDADE DE ARQUIVOS E PASTAS
    BRSH_BUILTIN("MODIFICAR-PERMISSOES", brsh_change_permissions, 2, 2,
                 "MODIFICAR-PERMISSOES <MODO-OCTAL> <CAMINHO>"),
    BRSH_BUILTIN("ALTERAR-PROPRIEDADE", brsh_change_owner, 2, 2,
                 "ALTERAR-PROPRIEDADE <USUÁRIO[:GRUPO]> <CAMINHO>"),

    //  UTILITÁRIOS
    BRSH_BUILTIN("VARIAVEIS", brsh_env, 0, SIZE_MAX,
                 "VARIAVEIS [NOME=valor ...]"),
    BRSH_BUILTIN("EXPORTAR", brsh_export, 1, SIZE_MAX,
                 "EXPORTAR NOME[=valor] ..."),
    BRSH_BUILTIN("REMOVER-VARIAVEL", brsh_unset, 1, SIZE_MAX,
                 "REMOVER-VARIAVEL NOME ..."),
    BRSH_BUILTIN("LER", brsh_read, 0, 1, "LER [NOME]"),
    BRSH_BUILTIN("HISTORICO", brsh_history, 0, 0, "HISTORICO"),
    BRSH_BUILTIN("SAIR", NULL, 0, 1, "SAIR [CÓDIGO]"),
};

// Calcula o tamanho real da tabela sem manter um contador separado.
size_t brsh_builtin_count(void) {
    return sizeof(builtins) / sizeof(builtins[0]);
}

// Permite que AJUDA liste nomes sem expor a tabela interna.
const char *brsh_builtin_name(size_t index) {
    if (index >= brsh_builtin_count()) {
        return NULL;
    }
    return builtins[index].name;
}

static const char *brsh_builtin_syntax(size_t index) {
    if (index >= brsh_builtin_count()) {
        return NULL;
    }
    return builtins[index].usage;
}

// Procura o nome exato, indica se foi reconhecido e chama a função correspondente.
// Se não for built-in, executor.c tentará executá-lo como programa externo.
int brsh_execute_builtin(char **args, bool *handled, bool *should_exit,
                         int last_status) {
    *handled = false;
    *should_exit = false;
    if (args == NULL || args[0] == NULL) {
        return 0;
    }

    if (strcmp(args[0], "IMPRIMA") == 0) {
        *handled = true;
        fprintf(stderr, "ERRO: O COMANDO IMPRIMA FOI SUBSTITUÍDO. FORMA "
                        "CORRETA: IMPRIMIR [OPÇÕES] [TEXTO ...]. DIGITE "
                        "IMPRIMIR --AJUDA PARA VER A SINTAXE E OS EXEMPLOS.\n");
        return 2;
    }

    for (size_t i = 0; i < brsh_builtin_count(); i++) {
        if (strcmp(args[0], builtins[i].name) == 0) {
            *handled = true;
            if (!brsh_check_arg_count(args, builtins[i].min_args,
                                      builtins[i].max_args, builtins[i].usage)) {
                return 2;
            }
            if (strcmp(args[0], "SAIR") == 0) {
                int exit_status = last_status;
                if (args[1] != NULL) {
                    char *end = NULL;
                    errno = 0;
                    long parsed = strtol(args[1], &end, 10);
                    if (errno == ERANGE || end == args[1] || *end != '\0' ||
                        parsed < 0 || parsed > 255) {
                        fprintf(stderr, "ERRO: CÓDIGO DE SAÍDA INVÁLIDO: '%s'. "
                                        "INFORME UM NÚMERO INTEIRO ENTRE 0 E 255.\n",
                                args[1]);
                        return 2;
                    }
                    exit_status = (int)parsed;
                }
                puts("SAINDO... ATÉ LOGO!");
                *should_exit = true;
                return exit_status;
            }
            return builtins[i].function(args);
        }
    }
    return 0;
}
