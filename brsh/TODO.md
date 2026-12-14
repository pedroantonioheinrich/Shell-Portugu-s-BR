# TODO — Roadmap do brsh

## Objetivo e escopo

Construir um shell interativo de uso geral, seguro e confiável para Linux,
mantendo os comandos internos em português e em caixa alta. O brsh é um shell
próprio: não promete compatibilidade com Bash ou POSIX. A gramática suportada
será documentada e ampliada em etapas.

O shell não precisa reimplementar todos os programas do sistema. Comandos como
`ls`, `cp`, `grep`, `find`, `tar`, `git` e compiladores são localizados pelo
`PATH` e executados como programas externos. Built-ins são necessários
principalmente quando alteram o estado do próprio shell, como `IR-PARA` e
`SAIR`.

## Estado atual

- [x] Loop de prompt, leitura de linhas e encerramento por EOF.
- [x] Execução de programas externos com `fork`/`execvp`.
- [x] Tokenização básica, aspas e escapes em comandos simples.
- [x] Built-ins em português para diretórios, arquivos e informações.
- [x] `HISTORICO` lista até 500 comandos em memória; ainda não persiste entre
      sessões nem permite navegação.
- [x] `MODIFICAR-PERMISSOES` aceita modos octais; `ALTERAR-PROPRIEDADE` resolve
      usuários e grupos por nome ou ID e deixa a autorização ao sistema.
- [ ] Ainda não há pipelines, redirecionamentos, listas de comandos, expansões
      gerais de variáveis ou controle de jobs.

## P0 — Definir o contrato e corrigir a base

- [x] Definir e documentar a gramática atual e registrar explicitamente os recursos
      ainda não suportados.
- [x] Exibir prompt somente quando entrada e saída forem terminais; em pipes e
      scripts, ler comandos sem imprimir prompt.
- [x] Propagar o status de saída dos filhos e built-ins; implementar `$?` e
      aceitar um código opcional em `SAIR`.
- [x] Distinguir erros de sintaxe/uso, comando não encontrado, falha de execução
      e falha do próprio shell com status previsíveis.
- [x] Validar a quantidade de argumentos dos built-ins e propagar suas falhas
      de sistema sem encerrar o shell.
- [x] Tratar caminhos como argumentos literais e manter operações sem shell
      intermediário; cobrir espaços, aspas, hífens e caracteres especiais nos
      testes.
- [x] Criar manual com a gramática, os comandos, sintaxe, limitações e códigos
      de saída.
 
## P1 — Linguagem essencial para comandos reais

- [ ] Tokenizar operadores como tokens próprios sem perder a informação de aspas.
- [ ] Criar uma representação de comando (AST) e um parser com erros de sintaxe
      apontando, quando possível, a posição do problema.
- [ ] Executar sequências com `;` e operadores condicionais `&&` e `||`.
- [ ] Implementar pipelines (`|`) com criação e fechamento correto de descritores,
      espera por todos os processos e status da pipeline documentado.
- [ ] Implementar redirecionamentos de entrada e saída: `<`, `>`, `>>`, `2>`,
      `2>>` e duplicação básica de descritores (`2>&1`).
- [ ] Implementar expansão de parâmetros: `$NOME`, `${NOME}`, `$$` e
      argumentos posicionais, respeitando aspas e regras de divisão de campos.
- [ ] Implementar expansão de `~` e curingas de nomes (`*`, `?`, `[...]`) com
      comportamento documentado quando não houver correspondência.
- [ ] Preservar corretamente aspas simples, aspas duplas e escapes em combinações
      com expansão, redirecionamentos e argumentos vazios.
- [ ] Tratar `PATH`: pesquisa, diretórios vazios, caminhos explícitos, arquivos
      sem permissão de execução e mensagens de “comando não encontrado”.

## P1 — Built-ins necessários

- [ ] Completar `IR-PARA`: sem argumento ir para `$HOME`; suportar `-` e manter
      `PWD`/`OLDPWD` de forma consistente.
- [ ] Implementar `VARIAVEIS NOME=valor`, `export`/equivalente em português e
      `unset`; alterações devem afetar os próximos comandos filhos.
- [ ] Completar o histórico com persistência opcional, navegação e controles
      para evitar armazenar entradas sensíveis.
- [ ] Implementar `LER` para ler entrada do usuário em scripts e interativamente.
- [x] Implementar permissões e propriedade com argumentos documentados e
      respeitando as restrições de privilégios do sistema.
- [ ] Definir quais utilitários precisam mesmo ser built-ins. Evitar duplicar
      `ls`, `cp`, `cat` e outros programas já disponíveis no `PATH`.
- [ ] Considerar built-ins de conveniência para `pwd`, `printf`, `test`/`[`,
      `type`, `umask`, `alias`/`unalias` e `source`, conforme o escopo escolhido.

## P2 — Processos, sinais e jobs

- [ ] Usar grupos de processos e controle do terminal para jobs em primeiro plano.
- [ ] Implementar interrupção e suspensão corretas com `Ctrl+C` e `Ctrl+Z`.
- [ ] Implementar `JOBS`, `FG`, `BG` e `WAIT`, incluindo recolha de processos
      terminados para evitar zombies.
- [ ] Dar suporte inicial a comandos em background com `&`.
- [ ] Definir a semântica de `SAIR` quando ainda houver jobs ativos.
- [ ] Testar pipelines e jobs em terminal real (PTY), além de execução não interativa.

## P2 — Experiência interativa

- [x] Adicionar edição básica de linha: setas, Home/End, Backspace/Delete,
      PgUp para histórico e PgDn para o fim da linha.
- [ ] Adicionar apagar palavra, busca no histórico e navegação para entradas
      mais novas pelo teclado.
- [ ] Adicionar navegação e busca no histórico.
- [ ] Adicionar autocompletar comandos, caminhos e nomes de arquivos.
- [ ] Melhorar o prompt com usuário, diretório atual e status anterior, com
      opção de desativar cores e personalizar a aparência.
- [ ] Tratar corretamente redimensionamento do terminal e entradas muito longas.
- [ ] Garantir que saída de utilitários, avisos e prompt não se misturem
      indevidamente durante a execução de processos.
- [ ] Planejar e implementar o editor independente NoVIM, com comandos em
      português, interface própria e manual interno. Definir o escopo do editor
      antes de prometer equivalência com Vim.

## P2 — Inicialização e configuração

- [ ] Definir arquivos de inicialização para modo interativo e scripts, por
      exemplo `~/.brshrc`, e documentar a ordem em que são lidos.
- [ ] Permitir configuração de prompt, aliases e opções sem executar comandos
      inesperados durante inicialização não interativa.
- [ ] Definir variáveis internas (`HOME`, `PWD`, `OLDPWD`, `PATH`, `SHELL`) e
      comportamento quando estiverem ausentes ou inválidas.

## P3 — Qualidade, segurança e manutenção

- [ ] Criar testes unitários para lexer/parser e testes de integração para
      built-ins, status de saída, pipelines, redirecionamentos e sinais.
- [ ] Cobrir nomes com espaços, aspas, hífens iniciais, links simbólicos,
      arquivos grandes, diretórios sem permissão e falhas de `fork`/`exec`.
- [ ] Adicionar testes de regressão para entradas malformadas e casos de limite;
      considerar fuzzing do lexer/parser.
- [ ] Executar compilação estrita, sanitizers e análise estática em CI.
- [ ] Testar limites de memória, overflow de tamanhos, descritores vazados e
      tratamento de interrupções em chamadas de sistema.
- [ ] Definir plataformas suportadas e isolar extensões específicas de Linux.
- [ ] Documentar instalação, built-ins, gramática, códigos de saída, variáveis,
      limitações e exemplos de scripts.
- [ ] Adicionar ajuda/man page, licença e processo de distribuição/instalação.

## Critério de conclusão do primeiro lançamento utilizável

- [ ] Os recursos suportados estão documentados e possuem testes automatizados.
- [ ] Comandos externos podem ser executados sem serem reimplementados no shell.
- [ ] Scripts funcionam sem prompt interativo e recebem códigos de saída úteis.
- [ ] Aspas, expansão, pipelines e redirecionamentos suportados têm semântica
      consistente e erros não encerram o shell inesperadamente.
- [ ] Sinais, processos filhos e descritores são limpos corretamente ao terminar.
