# brsh

Um shell em português brasileiro, criado para tornar a interação com o terminal mais acessível.

## Sobre o projeto

O **brsh** busca oferecer uma experiência de linha de comando com comandos, mensagens e documentação em português brasileiro. O projeto está em desenvolvimento e implementa uma gramática própria, ainda sem compatibilidade com Bash ou POSIX.

## Compilar e executar

Na pasta `brsh`, compile com:

```sh
make
```

`make` recompila somente os fontes alterados e guarda o executável em `bin/brsh`.
Para compilar e iniciar em seguida, use `make run`. Se quiser forçar uma
compilação limpa, use `make rebuild`; `make clean` remove o executável e os objetos.

Os built-ins incluem:

- Diretórios: `IR-PARA`, `VOLTAR-DIR`, `SALTAR-PARA`, `CRIAR-PASTA`,
  `REMOVER-PASTA`, `RENOMEAR-PASTA`, `LISTAR-PASTA`, `MOVER-PASTA` e
  `COPIAR-PASTA`.
- Arquivos: `CRIAR-ARQUIVO`, `REMOVER-ARQUIVO`, `MOVER-ARQUIVO`,
  `RENOMEAR-ARQUIVO`, `COPIAR-ARQUIVO`, `LER-ARQUIVO`,
  `SOBRESCREVER-ARQUIVO` e `ADICIONAR-NO-ARQUIVO`.
- Utilitários: `AJUDA`, `MANUAL`, `SOBRE`, `MOSTRAR-DIR`, `PRINTAR-DIR`,
  `IMPRIMIR`, `LIMPAR`, `VARIAVEIS`, `EXPORTAR`, `REMOVER-VARIAVEL`, `LER`,
  `HISTORICO` e `SAIR`.

`HISTORICO` lista até 500 comandos da sessão atual. `MODIFICAR-PERMISSOES` aceita
modos octais, e `ALTERAR-PROPRIEDADE` aceita nomes ou IDs de usuário/grupo;
mudanças de proprietário seguem as permissões do sistema. Argumentos com
espaços podem ser agrupados entre aspas, por exemplo: `IMPRIMIR "texto com espaços"`.

`IR-PARA` aceita um diretório opcional, usa `HOME` sem argumento e `-` para
retornar a `OLDPWD`, mantendo `PWD` e `OLDPWD`. `VARIAVEIS NOME=valor` define
variáveis no ambiente do shell; `EXPORTAR` e `REMOVER-VARIAVEL` oferecem
operações explícitas de exportação e remoção. `LER [NOME]` lê uma linha da
entrada padrão.

`IMPRIMIR` aceita opções para suprimir a nova linha, interpretar escapes,
definir separadores, enviar o texto à saída de erros e formatar valores.
`IMPRIMA` foi substituído; seu uso exibe uma mensagem com a forma correta.
Consulte `IMPRIMIR --AJUDA` ou [MANUAL.md](./MANUAL.md) para detalhes.

`AJUDA` lista os built-ins com sintaxe, descrição e exemplos, além dos
executáveis encontrados no `PATH`. `AJUDA <COMANDO>` mostra a referência
detalhada de um built-in; o [manual completo](./MANUAL.md) também inclui um
manual de erros possíveis.

`LISTAR-PASTA [diretório]` mostra arquivos e pastas do primeiro nível, incluindo
itens ocultos; não lista o conteúdo interno das subpastas. Pastas são indicadas
com `/`. Sem argumento, começa no diretório de trabalho atual.

Quando a entrada e a saída são terminais, o shell mostra o prompt. Em pipes e
scripts, não imprime prompt. Os status de saída dos programas são preservados,
`$?` expõe o status anterior e `SAIR [código]` permite escolher o status final.

Consulte [MANUAL.md](./MANUAL.md) para a gramática suportada, todos os comandos,
seus argumentos, os códigos de saída e as limitações atuais.

O shell também aceita sequências (`;`), listas condicionais (`&&`, `||`),
pipelines (`|`) e redirecionamentos (`<`, `>`, `>>`, `2>`, `2>>`, `2>&1`).
Parâmetros (`$NOME`, `${NOME}`, `$$`, `$?`, posicionais), `~` e curingas `*`,
`?` e `[...]` são suportados conforme documentado no manual. Execução em segundo
plano e comentários ainda não fazem parte da gramática.

Para executar os testes de fumaça:

```sh
make test
```

Além dos testes de comandos, `make test` verifica a edição interativa por PTY
e requer Python 3.

Consulte [TODO.md](./TODO.md) para o roadmap de funcionalidades e critérios do
primeiro lançamento de uso geral.

## Contribuições

Sugestões e relatos de problemas são bem-vindos. Ao abrir uma solicitação, explique a mudança proposta ou inclua os passos necessários para reproduzir o problema.

## Licença

Uma licença ainda não foi especificada. Até que seja incluída neste repositório, não presuma permissões de uso, modificação ou distribuição.
