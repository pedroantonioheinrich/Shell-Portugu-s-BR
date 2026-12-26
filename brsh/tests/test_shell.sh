#!/bin/sh
# Interrompe em erro, variável indefinida ou falha em qualquer etapa do pipeline.
set -eu

# Permite informar outro binário; por padrão testa ./brsh.
shell=${1:-./brsh}

# Executa diversos built-ins em uma única sessão e captura stdout/stderr.
# A sequência também confirma que IR-PARA altera o diretório do shell pai.
output=$(printf '%s\n' \
    'IMPRIMIR "texto com espaços"' \
    'IMPRIMIR um dois tres quatro cinco seis sete oito nove' \
    'MANUAL' \
    'LER-ARQUIVO README.MD' \
    'IR-PARA /tmp' \
    'MOSTRAR-DIR' \
    'PRINTAR-DIR' \
    'IR-PARA -' \
    'MOSTRAR-DIR' \
    'SAIR' | "$shell" 2>&1)

# Verifica que aspas agrupam palavras em um argumento e que argv cresce para
# comandos com mais argumentos que a capacidade inicial do lexer.
printf '%s\n' "$output" | grep -F 'texto com espaços' >/dev/null
printf '%s\n' "$output" | grep -F 'um dois tres quatro cinco seis sete oito nove' >/dev/null
printf '%s\n' "$output" | grep -F 'IR-PARA [DIRETÓRIO|-]' >/dev/null

# Os dois aliases devem imprimir /tmp depois de IR-PARA; o arquivo deve ser lido.
printf '%s\n' "$output" | grep -F 'DIRETÓRIO ATUAL: /tmp' >/dev/null
test "$(printf '%s\n' "$output" | grep -cF 'DIRETÓRIO ATUAL: /tmp')" -eq 2
printf '%s\n' "$output" | grep -F "DIRETÓRIO ATUAL: $(pwd)" >/dev/null
printf '%s\n' "$output" | grep -F '# brsh' >/dev/null

# Variáveis definidas no shell devem estar disponíveis ao próximo processo filho.
environment_output=$(printf '%s\n' 'VARIAVEIS BRSH_TESTE=ok' 'printenv BRSH_TESTE' 'SAIR' | "$shell" 2>&1)
printf '%s\n' "$environment_output" | grep -Fx 'ok' >/dev/null

# P1: sequências, condicionais, pipelines, redirecionamentos e expansões.
p1_output=$(printf '%s\n' \
    'IMPRIMIR inicio; IMPRIMIR fim' \
    'COMANDO-INEXISTENTE-P1 && IMPRIMIR nao-executar' \
    'COMANDO-INEXISTENTE-P1 || IMPRIMIR executar-fallback' \
    'IMPRIMIR entrada | IMPRIMIR saida-pipeline' \
    'VARIAVEIS P1_X=valor' \
    'IMPRIMIR "$P1_X" "${P1_X}"' \
    'IMPRIMIR ~' \
    'IMPRIMIR *.md' \
    'IMPRIMIR arquivo-p1 > /tmp/brsh-p1-output' \
    'LER-ARQUIVO /tmp/brsh-p1-output' \
    'SAIR 0' | "$shell" 2>&1)
printf '%s\n' "$p1_output" | grep -F 'inicio' >/dev/null
printf '%s\n' "$p1_output" | grep -F 'fim' >/dev/null
printf '%s\n' "$p1_output" | grep -F 'executar-fallback' >/dev/null
printf '%s\n' "$p1_output" | grep -F 'saida-pipeline' >/dev/null
printf '%s\n' "$p1_output" | grep -F 'valor valor' >/dev/null
printf '%s\n' "$p1_output" | grep -F '/home/' >/dev/null
printf '%s\n' "$p1_output" | grep -F 'MANUAL.md' >/dev/null
printf '%s\n' "$p1_output" | grep -F 'arquivo-p1' >/dev/null
rm -f /tmp/brsh-p1-output

# Confirma que SAIR imprime a mensagem de encerramento.
printf '%s\n' "$output" | grep -F 'SAINDO... ATÉ LOGO!' >/dev/null

# Uma linha final sem '\n' ainda precisa ser executada antes de EOF encerrar o shell.
eof_output=$(printf 'IMPRIMIR final-sem-quebra' | "$shell" 2>&1)
printf '%s\n' "$eof_output" | grep -F 'final-sem-quebra' >/dev/null

# AJUDA detalhada cobre built-ins e a listagem geral inclui executáveis do PATH.
help_output=$(printf '%s\n' 'AJUDA IR-PARA' 'AJUDA' 'SAIR' | "$shell" 2>&1)
printf '%s\n' "$help_output" | grep -F 'USO: IR-PARA [DIRETÓRIO|-]' >/dev/null
printf '%s\n' "$help_output" | grep -F 'COMANDOS EMBUTIDOS:' >/dev/null
printf '%s\n' "$help_output" | grep -F 'COMANDOS EXTERNOS ENCONTRADOS NO PATH:' >/dev/null
printf '%s\n' "$help_output" | grep -F 'APELIDOS EM PORTUGUÊS PARA PROGRAMAS EXTERNOS:' >/dev/null

# Apelidos externos em português aceitam opções escritas em caixa alta.
aliases_output=$(printf '%s\n' \
    'LISTAR-DIRETORIO -A /tmp' \
    'FILTRAR --IGNORE-CASE root /etc/passwd' \
    'IMPRIMIR-TEXTO ola-em-portugues' \
    'SAIR' | "$shell" 2>&1)
printf '%s\n' "$aliases_output" | grep -F 'ola-em-portugues' >/dev/null
printf '%s\n' "$aliases_output" | grep -F 'root:x:0:0:' >/dev/null

# Em entrada não interativa, stdout contém apenas a saída solicitada pelo comando.
no_prompt_output=$(printf '%s\n' 'IMPRIMIR sem-prompt' | "$shell")
test "$no_prompt_output" = 'sem-prompt'

# IMPRIMIR controla a quebra de linha, separadores, escapes e formatos tipados.
print_output=$(printf '%s\n' \
    'IMPRIMIR -N SEM-NOVA-LINHA' \
    'IMPRIMIR --SEPARADOR "|" A B C' \
    'IMPRIMIR -E "LINHA 1\\NLINHA 2\\T!"' \
    'IMPRIMIR --FORMATO "NOME: %S; IDADE: %D; NOTA: %.2F; %%." ANA 27 9.5' \
    'SAIR 0' | "$shell" 2>&1)
printf '%s\n' "$print_output" | grep -F 'SEM-NOVA-LINHAA|B|C' >/dev/null
printf '%s\n' "$print_output" | grep -F 'LINHA 1' >/dev/null
printf '%s\n' "$print_output" | grep -F 'LINHA 2' >/dev/null
printf '%s\n' "$print_output" | grep -F 'NOME: ANA; IDADE: 27; NOTA: 9.50; %.' >/dev/null

print_error_output=$(printf '%s\n' \
    'IMPRIMIR --ERRO SOMENTE-ERRO' \
    'IMPRIMIR SOMENTE-SAIDA' | "$shell" 2>/dev/null)
test "$print_error_output" = 'SOMENTE-SAIDA'

print_help_output=$(printf '%s\n' 'IMPRIMIR --AJUDA' 'SAIR 0' | "$shell" 2>&1)
printf '%s\n' "$print_help_output" | grep -F 'MARCADORES DE --FORMATO' >/dev/null

print_extended_output=$(printf '%s\n' \
    'IMPRIMIR --SEPARADOR "" A B' \
    'IMPRIMIR -- --ERRO' \
    'IMPRIMIR -E "\\X41\\012B"' \
    'IMPRIMIR --FORMATO "%-8S|%+08D|%.2F|%%" ANA 42 3.14159' \
    'IMPRIMIR --FORMATO "%U|%O|%#X|%.2E|%G" 42 8 255 3.14 1234.5' \
    'SAIR 0' | "$shell" 2>&1)
printf '%s\n' "$print_extended_output" | grep -F 'AB' >/dev/null
printf '%s\n' "$print_extended_output" | grep -F -- '--ERRO' >/dev/null
printf '%s\n' "$print_extended_output" | grep -F 'A' >/dev/null
printf '%s\n' "$print_extended_output" | grep -F 'B' >/dev/null
printf '%s\n' "$print_extended_output" | grep -F 'ANA     |+0000042|3.14|%' >/dev/null
printf '%s\n' "$print_extended_output" | grep -F '42|10|0XFF|3.14E+00|1234.5' >/dev/null

invalid_format_output=$(printf '%s\n' \
    'IMPRIMIR --FORMATO "%D" texto' \
    'IMPRIMIR "$?"' \
    'SAIR 0' | "$shell" 2>&1)
printf '%s\n' "$invalid_format_output" | grep -F 'NÃO É UM NÚMERO INTEIRO VÁLIDO' >/dev/null
printf '%s\n' "$invalid_format_output" | grep -xF '2' >/dev/null

invalid_escape_output=$(printf '%s\n' \
    'IMPRIMIR -E "TEXTO\\Q"' \
    'IMPRIMIR "$?"' \
    'SAIR 0' | "$shell" 2>&1)
printf '%s\n' "$invalid_escape_output" | grep -F 'SEQUÊNCIA DE ESCAPE INVÁLIDA' >/dev/null
printf '%s\n' "$invalid_escape_output" | grep -xF '2' >/dev/null

# O nome antigo produz uma explicação e a forma correta, em vez de tentar executar.
old_print_output=$(printf '%s\n' \
    'IMPRIMA texto' \
    'IMPRIMIR "$?"' \
    'SAIR 0' | "$shell" 2>&1)
printf '%s\n' "$old_print_output" | grep -F 'O COMANDO IMPRIMA FOI SUBSTITUÍDO' >/dev/null
printf '%s\n' "$old_print_output" | grep -F 'IMPRIMIR [OPÇÕES] [TEXTO ...]' >/dev/null
printf '%s\n' "$old_print_output" | grep -xF '2' >/dev/null

# Status externo é preservado em $?; aspas duplas expandem e simples preservam.
status_output=$(printf '%s\n' \
    "sh -c 'exit 7'" \
    'IMPRIMIR "$?"' \
    "IMPRIMIR '\$?'" \
    'IMPRIMIR \$?' \
    'SAIR 0' | "$shell" 2>&1)
printf '%s\n' "$status_output" | grep -xF '7' >/dev/null
test "$(printf '%s\n' "$status_output" | grep -xcF '$?')" -eq 2

# Histórico mantém as linhas da sessão, pula linhas vazias e lista com índices.
history_output=$(printf '%s\n' \
    'IMPRIMIR historico-teste' \
    '' \
    'MOSTRAR-DIR' \
    'HISTORICO' \
    'SAIR' | "$shell" 2>&1)
printf '%s\n' "$history_output" | grep -F '   1  IMPRIMIR historico-teste' >/dev/null
printf '%s\n' "$history_output" | grep -F '   2  MOSTRAR-DIR' >/dev/null
printf '%s\n' "$history_output" | grep -F '   3  HISTORICO' >/dev/null

# A saída por EOF e SAIR sem código propagam o status do último comando.
if printf "%s\n" "sh -c 'exit 7'" | "$shell" >/dev/null 2>&1; then
    eof_status=0
else
    eof_status=$?
fi
test "$eof_status" -eq 7

if printf "%s\n" "sh -c 'exit 7'" 'SAIR' | "$shell" >/dev/null 2>&1; then
    exit_last_status=0
else
    exit_last_status=$?
fi
test "$exit_last_status" -eq 7

# Comando ausente recebe 127; erro de parser e uso de built-in recebem 2.
if printf '%s\n' 'brsh-comando-inexistente-para-teste' | "$shell" >/dev/null 2>&1; then
    missing_status=0
else
    missing_status=$?
fi
test "$missing_status" -eq 127

if printf '%s\n' 'IMPRIMIR "aspas sem fechar' | "$shell" >/dev/null 2>&1; then
    syntax_status=0
else
    syntax_status=$?
fi
test "$syntax_status" -eq 2

builtin_error_output=$(printf '%s\n' \
    'MOSTRAR-DIR argumento-extra' \
    'IMPRIMIR "$?"' \
    'SAIR 0' | "$shell" 2>&1)
printf '%s\n' "$builtin_error_output" | grep -F 'SINTAXE CORRETA: MOSTRAR-DIR.' >/dev/null
printf '%s\n' "$builtin_error_output" | grep -xF '2' >/dev/null

if printf '%s\n' 'SAIR 256' 'SAIR' | "$shell" >/dev/null 2>&1; then
    invalid_exit_status=0
else
    invalid_exit_status=$?
fi
test "$invalid_exit_status" -eq 2

# Aspas abertas devem produzir erro, mas não impedir comandos seguintes ou externos.
parse_output=$(printf '%s\n' \
    'IMPRIMIR "aspas sem fechar' \
    'IMPRIMIR "o shell continuou"' \
    'echo comando-externo' \
    'SAIR' | "$shell" 2>&1)

# Confirma o diagnóstico léxico, a continuidade do loop e o uso de execvp.
printf '%s\n' "$parse_output" | grep -F 'ERRO DE SINTAXE: HÁ ASPAS SEM PAR FECHADOR.' >/dev/null
printf '%s\n' "$parse_output" | grep -F 'o shell continuou' >/dev/null
printf '%s\n' "$parse_output" | grep -F 'comando-externo' >/dev/null

# Usa um diretório isolado; os nomes com espaços e ponto-e-vírgula testam
# que os built-ins passam caminhos como argumentos, sem interpretá-los como shell.
temp_dir=$(mktemp -d)
source_path="$temp_dir/source;touch"
copy_path="$temp_dir/copy file"
renamed_path="$temp_dir/renamed file"
new_file_path="$temp_dir/new file"
listing_root="$temp_dir/list root"
listing_child="$listing_root/nested"
listing_visible="$listing_root/visible.txt"
listing_hidden="$listing_root/.hidden"
listing_nested_file="$listing_child/inside.txt"
not_executable="$temp_dir/not-executable"
quoted_name="$temp_dir/name'with-quote"
trap 'rm -f -- "$source_path" "$copy_path" "$renamed_path" "$temp_dir/copy" "$temp_dir/file" "$temp_dir/new file" "$temp_dir/-origem-á" "$temp_dir/-destino-á" "$not_executable" "$quoted_name" "$listing_visible" "$listing_hidden" "$listing_nested_file"; rmdir "$listing_child" "$listing_root" "$temp_dir/pasta com espaço" "$temp_dir/pasta-renomeada" "$temp_dir/pasta-movida" "$temp_dir/pasta-copiada" "$temp_dir" 2>/dev/null || true' EXIT
printf 'conteudo original\n' > "$source_path"

# Programa sem permissão de execução recebe status 126.
printf '#!/bin/sh\nexit 0\n' > "$not_executable"
chmod 644 "$not_executable"
if printf '%s\n' "$not_executable" | "$shell" >/dev/null 2>&1; then
    execution_status=0
else
    execution_status=$?
fi
test "$execution_status" -eq 126

# Nomes Unicode e iniciados por hífen permanecem argumentos literais.
literal_path_output=$(printf '%s\n' \
    "IR-PARA \"$temp_dir\"" \
    'CRIAR-ARQUIVO -origem-á' \
    'COPIAR-ARQUIVO -origem-á -destino-á' \
    'REMOVER-ARQUIVO -origem-á' \
    'REMOVER-ARQUIVO -destino-á' \
    'SAIR' | "$shell" 2>&1)
printf '%s\n' "$literal_path_output" | grep -F -- '-origem-á' >/dev/null
test ! -e "$temp_dir/-origem-á"
test ! -e "$temp_dir/-destino-á"

# Aspas que fazem parte do próprio nome também são preservadas.
quoted_name_output=$(printf 'CRIAR-ARQUIVO "%s"\nREMOVER-ARQUIVO "%s"\nSAIR\n' \
    "$quoted_name" "$quoted_name" | "$shell" 2>&1)
printf '%s\n' "$quoted_name_output" | grep -F "$quoted_name" >/dev/null
test ! -e "$quoted_name"

# Operações com caminhos ausentes falham, mas o shell permanece disponível.
missing_path_output=$(printf '%s\n' \
    "REMOVER-ARQUIVO \"$temp_dir/nao-existe\"" \
    'IMPRIMIR "$?"' \
    'SAIR 0' | "$shell" 2>&1)
printf '%s\n' "$missing_path_output" | grep -xF '1' >/dev/null
printf '%s\n' "$missing_path_output" | grep -F 'ERRO: NÃO FOI POSSÍVEL REMOVER O ARQUIVO' >/dev/null
printf '%s\n' "$missing_path_output" | grep -F 'MOTIVO: O ARQUIVO, A PASTA OU UM TRECHO DO CAMINHO NÃO EXISTE.' >/dev/null

# Comando ausente recebe diagnóstico em português, em caixa alta e com orientação.
missing_command_output=$(printf '%s\n' \
    'brsh-comando-inexistente-para-teste' | "$shell" 2>&1 || true)
printf '%s\n' "$missing_command_output" | grep -F 'ERRO: NÃO FOI POSSÍVEL INICIAR O COMANDO' >/dev/null
printf '%s\n' "$missing_command_output" | grep -F 'CONFIRA O NOME E TENTE NOVAMENTE.' >/dev/null

# Prepara um diretório com itens ocultos e aninhados para verificar a listagem.
mkdir -p "$listing_child"
: > "$listing_visible"
: > "$listing_hidden"
: > "$listing_nested_file"
listing_output=$(printf '%s\n' \
    "LISTAR-PASTA \"$listing_root\"" \
    'SAIR' | "$shell" 2>&1)
default_listing=$(printf '%s\n' \
    "IR-PARA \"$listing_root\"" \
    'LISTAR-PASTA' \
    'SAIR' | "$shell" 2>&1)

# A listagem inclui arquivos ocultos e a pasta filha, mas não desce nela.
printf '%s\n' "$listing_output" | grep -F 'CONTEÚDO DE:' >/dev/null
printf '%s\n' "$listing_output" | grep -F '.hidden' >/dev/null
printf '%s\n' "$listing_output" | grep -F 'visible.txt' >/dev/null
printf '%s\n' "$listing_output" | grep -F 'nested/' >/dev/null
if printf '%s\n' "$listing_output" | grep -F 'inside.txt' >/dev/null; then
    echo "LISTAR-PASTA exibiu indevidamente um item interno" >&2
    exit 1
fi

# Sem argumento, a listagem usa o diretório de trabalho atual com o mesmo limite.
printf '%s\n' "$default_listing" | grep -F '.hidden' >/dev/null
printf '%s\n' "$default_listing" | grep -F 'nested/' >/dev/null
if printf '%s\n' "$default_listing" | grep -F 'inside.txt' >/dev/null; then
    echo "LISTAR-PASTA sem argumento desceu em uma subpasta" >&2
    exit 1
fi

file_output=$(printf '%s\n' \
    "COPIAR-ARQUIVO \"$source_path\" \"$copy_path\"" \
    "ADICIONAR-NO-ARQUIVO \"$source_path\" \"$copy_path\"" \
    "ADICIONAR-NO-ARQUIVO \"$source_path\" \"$source_path\"" \
    "SOBRESCREVER-ARQUIVO \"$source_path\" \"$copy_path\"" \
    "RENOMEAR-ARQUIVO \"$copy_path\" \"$renamed_path\"" \
    "CRIAR-ARQUIVO \"$source_path\"" \
    "CRIAR-ARQUIVO \"$new_file_path\"" \
    "REMOVER-ARQUIVO \"$new_file_path\"" \
    "CRIAR-PASTA \"$temp_dir/pasta com espaço\"" \
    "LISTAR-PASTA \"$temp_dir/pasta com espaço\"" \
    "RENOMEAR-PASTA \"$temp_dir/pasta com espaço\" \"$temp_dir/pasta-renomeada\"" \
    "MOVER-PASTA \"$temp_dir/pasta-renomeada\" \"$temp_dir/pasta-movida\"" \
    "COPIAR-PASTA \"$temp_dir/pasta-movida\" \"$temp_dir/pasta-copiada\"" \
    "REMOVER-PASTA \"$temp_dir/pasta-copiada\"" \
    "REMOVER-PASTA \"$temp_dir/pasta-movida\"" \
    'IMPRIMIR shell-continua' \
    "SAIR" | "$shell" 2>&1)

# A cópia, anexação e sobrescrita terminam com o conteúdo esperado; o argumento
# com ';touch' permanece um nome literal, sem criar arquivos auxiliares.
cmp "$source_path" "$renamed_path"
test ! -e "$temp_dir/copy"
test ! -e "$temp_dir/file"
printf '%s\n' "$file_output" | grep -F 'COPIADO PARA' >/dev/null
printf '%s\n' "$file_output" | grep -F 'ANEXADO A' >/dev/null
printf '%s\n' "$file_output" | grep -F 'MESMO ARQUIVO' >/dev/null
printf '%s\n' "$file_output" | grep -F 'SOBRESCREVEU' >/dev/null
printf '%s\n' "$file_output" | grep -F 'NÃO FOI POSSÍVEL CRIAR O ARQUIVO' >/dev/null
printf '%s\n' "$file_output" | grep -F 'REMOVIDO COM SUCESSO' >/dev/null
printf '%s\n' "$file_output" | grep -F 'shell-continua' >/dev/null

# Permissões aceitam modos octais; erros de formato e de caminho viram status útil.
permission_output=$(printf '%s\n' \
    "MODIFICAR-PERMISSOES 0640 \"$source_path\"" \
    'SAIR' | "$shell" 2>&1)
printf '%s\n' "$permission_output" | grep -F 'ALTERADAS PARA 0640' >/dev/null
test "$(stat -c '%a' "$source_path")" = 640

invalid_mode_output=$(printf '%s\n' \
    "MODIFICAR-PERMISSOES 0888 \"$source_path\"" \
    'IMPRIMIR "$?"' \
    'SAIR 0' | "$shell" 2>&1)
printf '%s\n' "$invalid_mode_output" | grep -F 'MODO DE PERMISSÃO INVÁLIDO' >/dev/null
printf '%s\n' "$invalid_mode_output" | grep -xF '2' >/dev/null

missing_mode_output=$(printf '%s\n' \
    "MODIFICAR-PERMISSOES 0644 \"$temp_dir/nao-existe\"" \
    'IMPRIMIR "$?"' \
    'SAIR 0' | "$shell" 2>&1)
printf '%s\n' "$missing_mode_output" | grep -xF '1' >/dev/null

# O proprietário pode definir o grupo do arquivo para um de seus grupos.
current_group=$(id -gn)
group_change_output=$(printf '%s\n' \
    "ALTERAR-PROPRIEDADE :$current_group \"$source_path\"" \
    'SAIR' | "$shell" 2>&1)
printf '%s\n' "$group_change_output" | grep -F 'PROPRIETÁRIO OU GRUPO DE' >/dev/null

# Dono inválido é diagnosticado sem encerrar a sessão.
invalid_owner_output=$(printf '%s\n' \
    "ALTERAR-PROPRIEDADE usuario-brsh-inexistente-para-teste \"$source_path\"" \
    'IMPRIMIR "$?"' \
    'SAIR 0' | "$shell" 2>&1)
printf '%s\n' "$invalid_owner_output" | grep -F 'O USUÁRIO' >/dev/null
printf '%s\n' "$invalid_owner_output" | grep -F 'NÃO FOI ENCONTRADO' >/dev/null
printf '%s\n' "$invalid_owner_output" | grep -xF '1' >/dev/null

empty_owner_output=$(printf '%s\n' \
    "ALTERAR-PROPRIEDADE \"\" \"$source_path\"" \
    'IMPRIMIR "$?"' \
    'SAIR 0' | "$shell" 2>&1)
printf '%s\n' "$empty_owner_output" | grep -F 'PROPRIETÁRIO OU GRUPO INFORMADO EM FORMATO INVÁLIDO' >/dev/null
printf '%s\n' "$empty_owner_output" | grep -xF '2' >/dev/null

# Como root, também valida a alteração efetiva de UID e GID numéricos.
if [ "$(id -u)" -eq 0 ]; then
    owner_output=$(printf '%s\n' \
        "ALTERAR-PROPRIEDADE 0: \"$source_path\"" \
        "ALTERAR-PROPRIEDADE :0 \"$source_path\"" \
        "ALTERAR-PROPRIEDADE 0:0 \"$source_path\"" \
        'SAIR' | "$shell" 2>&1)
    printf '%s\n' "$owner_output" | grep -F 'PROPRIETÁRIO OU GRUPO DE' >/dev/null
    test "$(stat -c '%u:%g' "$source_path")" = '0:0'
fi

# A limpeza do trap remove apenas os arquivos e diretórios nomeados por este teste.