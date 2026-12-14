# O alvo padrao e usado quando Make e executado sem argumentos.
.DEFAULT_GOAL := all

# Compilador C padrao; pode ser substituido com `make CC=clang`.
CC ?= cc

# C11 e avisos para detectar problemas durante a compilacao.
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic

# Includes publicos e declaracoes POSIX usadas pelos modulos do shell.
CPPFLAGS += -Iinclude -D_POSIX_C_SOURCE=200809L

# Executavel, objetos e arquivos-fonte do projeto.
BUILD_DIR := bin
OBJECT_DIR := $(BUILD_DIR)/obj
TARGET := $(BUILD_DIR)/brsh
SOURCES := $(wildcard src/*.c)
OBJECTS := $(patsubst src/%.c,$(OBJECT_DIR)/%.o,$(SOURCES))
HEADERS := $(wildcard include/*.h)
MAKEFILE_DEPS := $(MAKEFILE_LIST)

# Alvos de controle nao correspondem a arquivos gerados.
.PHONY: all clean rebuild run test

# `make` compila apenas o que mudou e deixa o executavel em bin/brsh.
all: $(TARGET)

# Cada fonte vira um objeto; alteracoes em headers invalidam os objetos.
$(OBJECT_DIR)/%.o: src/%.c $(HEADERS) $(MAKEFILE_DEPS)
	mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

# O link cria uma versao nova do executavel a partir dos objetos atualizados.
$(TARGET): $(OBJECTS) $(MAKEFILE_DEPS)
	rm -f $@
	mkdir -p $(@D)
	$(CC) $(LDFLAGS) $(OBJECTS) $(LDLIBS) -o $@

# `make rebuild` remove o executavel e objetos antes de compilar tudo novamente.
rebuild:
	$(MAKE) clean
	$(MAKE) all

# `make run` compila se necessario e inicia o shell.
run: $(TARGET)
	./$(TARGET)

# `make test` compila se necessario e roda os testes de integracao.
test: $(TARGET)
	sh tests/test_shell.sh ./$(TARGET)
	python3 tests/test_line_editor.py ./$(TARGET)

# Remove somente os artefatos gerados pelo build.
clean:
	rm -f $(TARGET) $(OBJECT_DIR)/*.o
