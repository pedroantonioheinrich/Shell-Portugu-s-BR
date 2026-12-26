# Manual do brsh

## Escopo

O `brsh` é um shell próprio para Linux e ainda está em desenvolvimento. Ele não é compatível com Bash nem declara conformidade POSIX. Cada linha contém um comando simples; o nome e os argumentos são separados por espaços em branco.
Comandos externos são procurados no `PATH` e executados sem um shell
intermediário.

## Gramática disponível

- Aspas simples e duplas agrupam espaços em um argumento.
- Aspas vazias criam um argumento vazio.
- A barra invertida escapa o próximo caractere fora de aspas e dentro de aspas duplas. Dentro de aspas duplas, ela escapa qualquer próximo caractere.
- `$?` expande o status do comando anterior fora de aspas simples, inclusive dentro de aspas duplas. `'$?'` e `\$?` permanecem literais.
- `$NOME` e `${NOME}` expandem variáveis do ambiente; `$$` expande o PID do shell e números posicionais usam `$0`, `$1`, etc.
- `~` no início de um argumento expande o diretório inicial.
- Curingas `*`, `?` e `[...]` expandem nomes de arquivos; sem correspondência, a palavra permanece literal.
- `;` separa comandos, `&&` executa o seguinte somente após sucesso e `||` somente após falha.
- `|` cria pipelines. O status de uma pipeline é o do último processo.
- `<`, `>`, `>>`, `2>`, `2>>` e `2>&1` redirecionam entrada, saída e erros.
- Espaços, aspas, hífens iniciais, Unicode e outros caracteres dentro de um argumento são passados como parte literal do argumento.
- Linhas vazias não executam comandos e não alteram o status anterior.

Ainda não há suporte a execução em segundo plano (`&`) nem a comentários.
Aspas simples impedem expansão de parâmetros; aspas duplas preservam agrupamento
e permitem expansão. O parser representa operadores como tokens separados e
aponta a posição aproximada de erros léxicos ou sintáticos.

## Códigos de saída

- `0`: comando concluído com sucesso.
- `1`: falha de operação de um built-in, falha interna do shell ou falha ao
  criar/esperar por um processo.
- `2`: erro de sintaxe, argumentos inválidos ou código inválido para `SAIR`.
- `126`: o comando foi localizado, mas não pôde ser executado.
- `127`: comando externo não encontrado.
- `128 + sinal`: processo filho encerrado por um sinal.
- Outros status de programas externos são preservados na faixa de `0` a `255`.

O status do último comando fica disponível em `$?`. Ao chegar ao fim da entrada, o shell termina com o status do último comando. `SAIR` sem argumento também usa esse status; `SAIR <código>` encerra com um valor decimal entre `0` e `255`.

O prompt só é exibido quando a entrada e a saída são terminais. Ao receber comandos por pipe ou arquivo, o shell não escreve prompts na saída.
As mensagens de erro e orientação do próprio BRSH são apresentadas em português e em letras maiúsculas. A saída solicitada pelo usuário e a saída de programas externos permanecem inalteradas.

## Edição interativa

No terminal, a linha atual pode ser editada sem afetar a leitura de scripts:

- `←` e `→` movem o cursor; `Home`/`Ctrl+A` e `End`/`Ctrl+E` vão ao início e ao fim.
- `Backspace` remove o caractere anterior e `Delete` remove o caractere sob o cursor.
- `PgUp` recupera a entrada mais recente do histórico; pressioná-la novamente percorre entradas mais antigas. A navegação para na entrada mais antiga.
- `PgDn` move o cursor para o fim da linha atual; não avança para outra entrada do histórico.
- `Ctrl+U` apaga a linha atual e `Ctrl+C` cancela a linha.

## Comandos incorporados

`AJUDA` mostra todos os built-ins e os executáveis encontrados no `PATH`.
`AJUDA <COMANDO>` mostra uso, descrição e exemplos de um built-in. A mesma forma é registrada abaixo, com usos completos e exemplos.

| Comando | Forma de uso | Explicação e exemplo |
| --- | --- | --- |
| `AJUDA` | `AJUDA [COMANDO]` | Lista o sistema ou descreve um built-in: `AJUDA IR-PARA`. |
| `MANUAL` | `MANUAL` | Mostra o resumo interno; consulte este arquivo para a referência completa: `MANUAL`. |
| `SOBRE` | `SOBRE` | Identifica nome, autor, versão e propósito: `SOBRE`. |
| `IR-PARA` | `IR-PARA [diretório|-]` | Muda o diretório; sem destino usa `HOME`, `-` usa `OLDPWD`: `IR-PARA /tmp`; `IR-PARA -`. |
| `VOLTAR-DIR` | `VOLTAR-DIR` | Sobe um nível no diretório atual: `VOLTAR-DIR`. |
| `SALTAR-PARA` | `SALTAR-PARA <diretório>` | Muda para o caminho informado: `SALTAR-PARA /var/tmp`. |
| `CRIAR-PASTA` | `CRIAR-PASTA <caminho>` | Cria um diretório novo: `CRIAR-PASTA notas`. |
| `REMOVER-PASTA` | `REMOVER-PASTA <caminho>` | Remove uma pasta vazia: `REMOVER-PASTA notas`. |
| `RENOMEAR-PASTA` | `RENOMEAR-PASTA <origem> <destino>` | Renomeia uma pasta: `RENOMEAR-PASTA antigo novo`. |
| `LISTAR-PASTA` | `LISTAR-PASTA [diretório]` | Lista o primeiro nível, com itens ocultos; usa o diretório atual por omissão: `LISTAR-PASTA /tmp`. |
| `MOVER-PASTA` | `MOVER-PASTA <origem> <destino>` | Move ou renomeia uma pasta: `MOVER-PASTA origem destino`. |
| `COPIAR-PASTA` | `COPIAR-PASTA <origem> <destino>` | Copia uma pasta recursivamente: `COPIAR-PASTA origem destino`. |
| `CRIAR-ARQUIVO` | `CRIAR-ARQUIVO <caminho>` | Cria vazio sem substituir um arquivo existente: `CRIAR-ARQUIVO rascunho.txt`. |
| `REMOVER-ARQUIVO` | `REMOVER-ARQUIVO <caminho>` | Remove um arquivo: `REMOVER-ARQUIVO rascunho.txt`. |
| `MOVER-ARQUIVO` | `MOVER-ARQUIVO <origem> <destino>` | Move ou renomeia um arquivo: `MOVER-ARQUIVO texto.txt pasta/`. |
| `RENOMEAR-ARQUIVO` | `RENOMEAR-ARQUIVO <origem> <destino>` | Renomeia um arquivo: `RENOMEAR-ARQUIVO velho.txt novo.txt`. |
| `COPIAR-ARQUIVO` | `COPIAR-ARQUIVO <origem> <destino>` | Copia um arquivo: `COPIAR-ARQUIVO origem.txt destino.txt`. |
| `LER-ARQUIVO` | `LER-ARQUIVO <caminho>` | Escreve o conteúdo na saída padrão: `LER-ARQUIVO README.MD`. |
| `SOBRESCREVER-ARQUIVO` | `SOBRESCREVER-ARQUIVO <origem> <destino>` | Copia e substitui o destino: `SOBRESCREVER-ARQUIVO origem.txt destino.txt`. |
| `ADICIONAR-NO-ARQUIVO` | `ADICIONAR-NO-ARQUIVO <origem> <destino>` | Anexa origem ao destino: `ADICIONAR-NO-ARQUIVO trecho.txt destino.txt`. |
| `MOSTRAR-DIR` | `MOSTRAR-DIR` | Exibe o diretório atual: `MOSTRAR-DIR`. |
| `PRINTAR-DIR` | `PRINTAR-DIR` | Alias de `MOSTRAR-DIR`: `PRINTAR-DIR`. |
| `IMPRIMIR` | `IMPRIMIR [opções] [texto ...]` | Imprime texto e oferece escapes, separadores e formatação: `IMPRIMIR "Olá"`. |
| `LIMPAR` | `LIMPAR` | Limpa o terminal com sequências ANSI: `LIMPAR`. |
| `MODIFICAR-PERMISSOES` | `MODIFICAR-PERMISSOES <modo-octal> <caminho>` | Aplica modo octal, por exemplo `0644`: `MODIFICAR-PERMISSOES 0644 arquivo.txt`. |
| `ALTERAR-PROPRIEDADE` | `ALTERAR-PROPRIEDADE <usuário[:grupo]> <caminho>` | Altera proprietário/grupo por nome ou ID: `ALTERAR-PROPRIEDADE usuario:grupo arquivo.txt`. |
| `VARIAVEIS` | `VARIAVEIS [NOME=valor ...]` | Lista o ambiente ou define variáveis: `VARIAVEIS`; `VARIAVEIS NOME=valor`. |
| `EXPORTAR` | `EXPORTAR NOME[=valor] ...` | Exporta valores aos próximos processos filhos: `EXPORTAR NOME=valor`. |
| `REMOVER-VARIAVEL` | `REMOVER-VARIAVEL NOME ...` | Remove variáveis do ambiente: `REMOVER-VARIAVEL NOME`. |
| `LER` | `LER [NOME]` | Lê uma linha; opcionalmente guarda em `NOME`: `LER RESPOSTA`. |
| `HISTORICO` | `HISTORICO` | Lista até 500 entradas recentes da sessão: `HISTORICO`. |
| `SAIR` | `SAIR [código]` | Termina o shell, usando `$?` ou código `0` a `255`: `SAIR 0`. |

## Comandos externos

Qualquer executável encontrado pelo `PATH` pode ser executado pelo nome. O brsh não reimplementa esses programas nem traduz automaticamente suas opções.
Use a sintaxe exigida pelo programa externo, por exemplo `ls -la`,
`grep --help`, `git status` e `python3 --version`. `AJUDA` lista os nomes executáveis encontrados no `PATH` da máquina atual. Para ajuda específica, consulte a opção documentada pelo programa (normalmente `--help`, `-h` ou sua página `man`, quando disponível). Códigos e opções dependem de cada programa.

O brsh também oferece apelidos em português para os principais programas
listados em `instructions.md`, por exemplo `LISTAR-DIRETORIO`,
`CRIAR-DIRETORIO`, `COPIAR-PARA`, `MOVER-PARA`, `FILTRAR`,
`LISTAR-PROCESSOS`, `ARQUIVAR`, `CONSULTAR-DNS` e `CONTROLAR-SERVICO`.
`AJUDA` lista o registro completo. Os apelidos continuam sendo processos
externos e não alteram o estado do próprio shell.

Opções iniciadas por `-` podem ser informadas em caixa alta; o brsh converte
letras da opção para caixa baixa antes de executar o programa. Exemplos:

```text
LISTAR-DIRETORIO -A /tmp
FILTRAR --IGNORE-CASE root /etc/passwd
IMPRIMIR-TEXTO ola
```

Os nomes e opções dos programas externos dependem do sistema e do programa
instalado. Alguns comandos listados em `instructions.md` são específicos do
sistema ou exigem privilégios; a disponibilidade não é garantida pelo brsh.

Os built-ins que recebem caminhos aceitam caminhos iniciados por `-` como argumentos literais. Por exemplo:

```text
CRIAR-ARQUIVO "-rascunho"
IMPRIMIR "texto com espaços"
```

### IMPRIMIR

`IMPRIMIR` separa os textos por um espaço e acrescenta uma nova linha ao final
por padrão. As opções devem vir antes do texto; `--` encerra a leitura de
opções. Use `IMPRIMIR --AJUDA` para ver a ajuda completa.

- `-N` ou `--SEM-NOVA-LINHA`: não acrescenta uma nova linha ao final.
- `-E` ou `--SEQUENCIAS`: interpreta `\\`, `\N`, `\T`, `\R`, `\B`, `\F`, `\V`,
  `\A`, `\0NNN` (valor octal de 0 a 255) e `\XHH` (valor hexadecimal).
- `--SEPARADOR TEXTO`: define o texto entre argumentos, inclusive um separador
  vazio.
- `--ERRO`: envia o texto produzido para a saída de erros.
- `--FORMATO MODELO`: formata os valores seguintes com `%S` (texto), `%D`
  (inteiro com sinal), `%U` (inteiro sem sinal), `%O` (octal), `%X`
  (hexadecimal), `%F` (decimal fixo), `%E` (notação científica), `%G` (decimal
  compacto) e `%%` (porcentagem literal). Largura, alinhamento, sinal e
  precisão são aceitos conforme o tipo, por exemplo `%8D`, `%-8S`, `%+08D` e
  `%.2F`. O sinal `#` adiciona o prefixo de octal ou hexadecimal. Largura e
  precisão são limitadas a 1024. Cada marcador exige exatamente um valor
  correspondente. Os valores inteiros são informados em decimal; `%O` e `%X`
  alteram somente a base usada na saída. Valores inválidos geram erro.
- `--AJUDA`: mostra a sintaxe e exemplos.

Exemplos:

```text
IMPRIMIR -N "CARREGANDO..."
IMPRIMIR -E "LINHA 1\\NLINHA 2\\T!"
IMPRIMIR --SEPARADOR ", " MAÇÃ PERA UVA
IMPRIMIR --ERRO "AVISO"
IMPRIMIR --FORMATO "NOME: %S; IDADE: %D; NOTA: %.2F" ANA 27 9.5
```

O nome antigo `IMPRIMA` foi substituído. Ao usá-lo, o shell informa o comando
correto e sugere `IMPRIMIR --AJUDA`.

`LISTAR-PASTA` chama o programa externo `ls`; as operações de cópia chamam `cp`.
Esses utilitários precisam estar disponíveis no `PATH`.

`HISTORICO` mantém apenas as 500 linhas não vazias mais recentes em memória;
elas desaparecem quando o shell termina. A navegação e o histórico persistente
ainda não estão implementados. A linha `HISTORICO` atual também aparece na lista.

`MODIFICAR-PERMISSOES` aceita somente modos octais, com até cinco dígitos e
valor máximo `07777`; modos simbólicos como `u+rwx` ainda não são aceitos.
`ALTERAR-PROPRIEDADE` aceita nomes ou IDs numéricos de usuários/grupos. Use
`usuário:grupo` para alterar ambos, `usuário` ou `usuário:` para alterar apenas
o usuário, e `:grupo` para alterar apenas o grupo. Uma parte vazia dos dois
lados é inválida. A operação segue as permissões e restrições do sistema e
normalmente exige privilégios para mudar o proprietário.

## Exemplos

```text
IMPRIMIR "Olá, mundo"
IMPRIMIR '$?'
IMPRIMIR "$?"
SAIR 0
```

Em um script, cada comando deve ocupar uma linha. Um erro não encerra
automaticamente o loop interativo; consulte `$?` para verificar seu resultado.

## Manual de erros

| Situação | Resultado ou indicação | Como proceder |
| --- | --- | --- |
| Aspas sem fechamento ou barra no fim da linha | Status `2`, mensagem de erro de sintaxe | Feche aspas corretamente ou complete a sequência escapada. |
| Quantidade ou forma inválida de argumentos | Status `2`, uso do built-in | Confira `AJUDA <COMANDO>` ou a sintaxe deste manual. |
| Comando não encontrado no `PATH` | Status `127` | Confira o nome e execute `AJUDA` para listar os executáveis disponíveis. |
| Arquivo encontrado, mas sem permissão de execução | Status `126` | Ajuste permissões ou execute outro programa disponível. |
| Falha ao criar ou esperar um processo | Status `1` | Verifique recursos e limites do sistema; tente novamente. |
| Caminho inexistente ou sem permissão | Status `1`; built-in informa o caminho | Confirme o caminho e as permissões. |
| Falha de leitura, escrita, abertura ou cópia | Status `1` | Verifique existência do arquivo, diretório de destino e permissões. |
| `NOME=valor` inválido em `VARIAVEIS` | Status `2` | Use um nome não vazio à esquerda de `=`. |
| `IR-PARA` sem `HOME` válido | Status `1` | Defina `HOME` ou informe um diretório. |
| `IR-PARA -` sem `OLDPWD` válido | Status `1` | Execute primeiro uma mudança de diretório que atualize `OLDPWD`. |
| Modo inválido em `MODIFICAR-PERMISSOES` | Status `2` | Use até cinco dígitos octais e valor máximo `07777`, por exemplo `0644`. |
| Usuário ou grupo inválido em `ALTERAR-PROPRIEDADE` | Status `1` ou `2` | Use nomes existentes ou IDs; confirme privilégios do sistema. |
| Código inválido para `SAIR` | Status `2` | Use um inteiro decimal de `0` a `255`. |
| EOF ou falha ao ler entrada | `LER` retorna `1` | Forneça uma linha ou redirecione uma entrada válida. |
| Recursos insuficientes para memória ou vetores | Status `1` e mensagem do shell | Feche processos ou reduza a entrada; arquivos muito grandes podem exigir ajustes. |

Erros do próprio brsh são escritos em português e em maiúsculas, enquanto a
saída dos programas externos segue o formato deles. Em terminal interativo,
um erro normalmente não encerra o shell; em scripts não interativos, o shell
pode continuar processando linhas e termina pelo status da última linha
executada. Use `$?` logo após um comando para consultar seu status.
