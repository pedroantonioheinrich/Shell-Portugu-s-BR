#include "errors.h"

#include <errno.h>
#include <stdio.h>

static const char *brsh_error_explanation(int error_number) {
    switch (error_number) {
        case EACCES:
        case EPERM:
            return "A OPERAÇÃO FOI NEGADA. VERIFIQUE AS PERMISSÕES DO CAMINHO E, "
                   "SE NECESSÁRIO, USE UMA CONTA AUTORIZADA.";
        case EEXIST:
            return "JÁ EXISTE UM ARQUIVO OU UMA PASTA COM ESSE NOME. ESCOLHA "
                   "OUTRO CAMINHO OU REMOVA O ITEM EXISTENTE.";
        case EFBIG:
            return "O ARQUIVO ULTRAPASSA O TAMANHO PERMITIDO PELO SISTEMA.";
        case EINVAL:
            return "UM DOS VALORES INFORMADOS NÃO É ACEITO PARA ESTA OPERAÇÃO. "
                   "CONFIRA OS ARGUMENTOS E TENTE NOVAMENTE.";
        case EIO:
            return "OCORREU UMA FALHA DE ENTRADA OU SAÍDA. VERIFIQUE O DISPOSITIVO "
                   "E TENTE NOVAMENTE.";
        case EISDIR:
            return "O CAMINHO APONTA PARA UMA PASTA, MAS ESTA OPERAÇÃO EXIGE UM "
                   "ARQUIVO.";
        case ELOOP:
            return "O CAMINHO CONTÉM REFERÊNCIAS CIRCULARES. VERIFIQUE OS "
                   "ATALHOS E LINKS DO CAMINHO.";
        case EMFILE:
        case ENFILE:
            return "O LIMITE DE ARQUIVOS ABERTOS FOI ATINGIDO. FECHE OUTROS "
                   "PROGRAMAS OU ARQUIVOS E TENTE NOVAMENTE.";
        case ENAMETOOLONG:
            return "O CAMINHO É LONGO DEMAIS. INFORME UM CAMINHO MAIS CURTO.";
        case ENOENT:
            return "O ARQUIVO, A PASTA OU UM TRECHO DO CAMINHO NÃO EXISTE. "
                   "CONFIRA O NOME E TENTE NOVAMENTE.";
        case ENOMEM:
            return "NÃO HÁ MEMÓRIA DISPONÍVEL PARA CONCLUIR A OPERAÇÃO. "
                   "FECHE OUTROS PROGRAMAS E TENTE NOVAMENTE.";
        case ENOSPC:
            return "NÃO HÁ ESPAÇO DISPONÍVEL NO DISPOSITIVO. LIBERE ESPAÇO E "
                   "TENTE NOVAMENTE.";
        case ENOTDIR:
            return "UM TRECHO DO CAMINHO NÃO É UMA PASTA. CONFIRA O CAMINHO "
                   "INFORMADO.";
        case ENOTEMPTY:
            return "A PASTA NÃO ESTÁ VAZIA. REMOVA SEU CONTEÚDO ANTES DE "
                   "TENTAR REMOVÊ-LA.";
        case EROFS:
            return "O DISPOSITIVO ESTÁ DISPONÍVEL SOMENTE PARA LEITURA. "
                   "ESCOLHA UM LOCAL QUE PERMITA ALTERAÇÕES.";
        case ERANGE:
            return "O VALOR INFORMADO ESTÁ FORA DO INTERVALO ACEITO.";
        case EAGAIN:
            return "O RECURSO ESTÁ TEMPORARIAMENTE INDISPONÍVEL. AGUARDE E "
                   "TENTE NOVAMENTE.";
        case EINTR:
            return "A OPERAÇÃO FOI INTERROMPIDA. TENTE NOVAMENTE.";
        case EPIPE:
            return "O DESTINO DA SAÍDA FOI FECHADO ANTES DO FIM DA OPERAÇÃO.";
        case EOVERFLOW:
            return "UM VALOR ULTRAPASSOU O LIMITE QUE O SISTEMA CONSEGUE "
                   "REPRESENTAR.";
        case ESRCH:
            return "O PROCESSO SOLICITADO NÃO FOI ENCONTRADO.";
        case ENOTTY:
            return "A OPERAÇÃO EXIGE UM TERMINAL, MAS A ENTRADA ATUAL NÃO É "
                   "UM TERMINAL COMPATÍVEL.";
        case ECHILD:
            return "O PROCESSO FILHO NÃO ESTÁ DISPONÍVEL PARA AGUARDAR.";
        case EBUSY:
            return "O RECURSO ESTÁ EM USO. FECHE O PROGRAMA QUE O ESTÁ "
                   "UTILIZANDO E TENTE NOVAMENTE.";
        case ENOSYS:
            return "O SISTEMA NÃO OFERECE SUPORTE A ESTA OPERAÇÃO.";
        default:
            return NULL;
    }
}

void brsh_report_error(const char *operation, const char *target) {
    int saved_error = errno;
    if (saved_error == 0) {
        saved_error = EIO;
    }
    const char *explanation = brsh_error_explanation(saved_error);

    if (target != NULL) {
        fprintf(stderr, "ERRO: %s AO PROCESSAR O CAMINHO '%s'. ",
                operation, target);
    } else {
        fprintf(stderr, "ERRO: %s. ", operation);
    }

    if (explanation != NULL) {
        fprintf(stderr, "MOTIVO: %s\n", explanation);
    } else {
        fprintf(stderr, "MOTIVO: O SISTEMA RECUSOU A OPERAÇÃO. CÓDIGO DO ERRO: %d.\n",
                saved_error);
    }
}
