# Manual do brsh

## Escopo

O `brsh` é um shell próprio para Linux e ainda está em desenvolvimento. Ele não
é compatível com Bash nem declara conformidade POSIX. Cada linha contém um
comando simples; o nome e os argumentos são separados por espaços em branco.
Comandos externos são procurados no `PATH` e executados sem um shell
intermediário.

## Gramática disponível

- Aspas simples e duplas agrupam espaços em um argumento.
- Aspas vazias criam um argumento vazio.
- A barra invertida escapa o próximo caractere fora de aspas e dentro de aspas
  duplas. Dentro de aspas duplas, ela escapa qualquer próximo caractere.
- `$?` expande o status do comando anterior fora de aspas simples, inclusive
  dentro de aspas duplas. `'$?'` e `\$?` permanecem literais.
- Espaços, aspas, hífens iniciais, Unicode e outros caracteres dentro de um
  argumento são passados como parte literal do argumento.
- Linhas vazias não executam comandos e não alteram o status anterior.

Ainda não há suporte a `;`, `&&`, `||`, pipelines (`|`), redirecionamentos
(`<`, `>`, `>>`), execução em segundo plano (`&`), comentários, expansão geral
de variáveis, curingas ou expansão de `~`. Esses caracteres não são operadores
do parser atual; use um programa externo quando precisar desses recursos.

## Códigos de saída

- `0`: comando concluído com sucesso.
- `1`: falha de operação de um built-in, falha interna do shell ou falha ao
  criar/esperar por um processo.
- `2`: erro de sintaxe, argumentos inválidos ou código inválido para `SAIR`.
- `126`: o comando foi localizado, mas não pôde ser executado.
- `127`: comando externo não encontrado.
- `128 + sinal`: processo filho encerrado por um sinal.
- Outros status de programas externos são preservados na faixa de `0` a `255`.

O status do último comando fica disponível em `$?`. Ao chegar ao fim da entrada,
o shell termina com o status do último comando. `SAIR` sem argumento também usa
esse status; `SAIR <código>` encerra com um valor decimal entre `0` e `255`.

O prompt só é exibido quando a entrada e a saída são terminais. Ao receber
comandos por pipe ou arquivo, o shell não escreve prompts na saída.
As mensagens de erro e orientação do próprio BRSH são apresentadas em
português e em letras maiúsculas. A saída solicitada pelo usuário e a saída de
programas externos permanecem inalteradas.

## Edição interativa

No terminal, a linha atual pode ser editada sem afetar a leitura de scripts:

- `←` e `→` movem o cursor; `Home`/`Ctrl+A` e `End`/`Ctrl+E` vão ao início e ao
  fim.
- `Backspace` remove o caractere anterior e `Delete` remove o caractere sob o
  cursor.
- `PgUp` recupera a entrada mais recente do histórico; pressioná-la novamente
  percorre entradas mais antigas. A navegação para na entrada mais antiga.
- `PgDn` move o cursor para o fim da linha atual; não avança para outra entrada
  do histórico.
- `Ctrl+U` apaga a linha atual e `Ctrl+C` cancela a linha.

## Built-ins

| Comando | Sintaxe | Descrição |
| --- | --- | --- |
| `AJUDA` | `AJUDA` | Exibe a lista dos built-ins. |
| `MANUAL` | `MANUAL` | Exibe sintaxe resumida; este arquivo contém a referência completa. |
| `SOBRE` | `SOBRE` | Exibe informações e versão do projeto. |
| `IR-PARA` | `IR-PARA <diretório>` | Muda o diretório de trabalho do shell. |
| `VOLTAR-DIR` | `VOLTAR-DIR` | Muda para o diretório pai. |
| `SALTAR-PARA` | `SALTAR-PARA <diretório>` | Muda para o caminho informado. |
| `CRIAR-PASTA` | `CRIAR-PASTA <caminho>` | Cria um diretório. |
| `REMOVER-PASTA` | `REMOVER-PASTA <caminho>` | Remove um diretório vazio. |
| `RENOMEAR-PASTA` | `RENOMEAR-PASTA <origem> <destino>` | Renomeia um diretório. |
| `LISTAR-PASTA` | `LISTAR-PASTA [diretório]` | Lista os itens do primeiro nível. |
| `MOVER-PASTA` | `MOVER-PASTA <origem> <destino>` | Move ou renomeia um diretório. |
| `COPIAR-PASTA` | `COPIAR-PASTA <origem> <destino>` | Copia um diretório recursivamente. |
| `CRIAR-ARQUIVO` | `CRIAR-ARQUIVO <caminho>` | Cria um arquivo vazio sem substituir um existente. |
| `REMOVER-ARQUIVO` | `REMOVER-ARQUIVO <caminho>` | Remove um arquivo. |
| `MOVER-ARQUIVO` | `MOVER-ARQUIVO <origem> <destino>` | Move ou renomeia um arquivo. |
| `RENOMEAR-ARQUIVO` | `RENOMEAR-ARQUIVO <origem> <destino>` | Renomeia um arquivo. |
| `COPIAR-ARQUIVO` | `COPIAR-ARQUIVO <origem> <destino>` | Copia um arquivo. |
| `LER-ARQUIVO` | `LER-ARQUIVO <caminho>` | Escreve o conteúdo de um arquivo na saída padrão. |
| `SOBRESCREVER-ARQUIVO` | `SOBRESCREVER-ARQUIVO <origem> <destino>` | Copia a origem e substitui o destino. |
| `ADICIONAR-NO-ARQUIVO` | `ADICIONAR-NO-ARQUIVO <origem> <destino>` | Anexa o conteúdo da origem ao destino. |
| `MOSTRAR-DIR` | `MOSTRAR-DIR` | Exibe o diretório de trabalho atual. |
| `PRINTAR-DIR` | `PRINTAR-DIR` | Alias de `MOSTRAR-DIR`. |
| `IMPRIMIR` | `IMPRIMIR [opções] [texto ...]` | Imprime texto, interpreta sequências de escape e formata valores. |
| `LIMPAR` | `LIMPAR` | Limpa a tela usando sequências ANSI. |
| `VARIAVEIS` | `VARIAVEIS` | Lista o ambiente herdado pelo shell. |
| `HISTORICO` | `HISTORICO` | Lista até 500 comandos da sessão atual, com índices. |
| `MODIFICAR-PERMISSOES` | `MODIFICAR-PERMISSOES <modo-octal> <caminho>` | Altera permissões usando modo octal entre `0000` e `07777`, por exemplo `0644`. |
| `ALTERAR-PROPRIEDADE` | `ALTERAR-PROPRIEDADE <usuário[:grupo]> <caminho>` | Altera proprietário/grupo por nome ou ID decimal; `:grupo` altera apenas o grupo. |
| `SAIR` | `SAIR [código]` | Encerra o shell, usando `$?` ou o código informado. |

Os built-ins que recebem caminhos aceitam caminhos iniciados por `-` como
argumentos literais. Por exemplo:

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
