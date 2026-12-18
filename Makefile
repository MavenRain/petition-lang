# TinyCC builds the checker, the proof kernel and the kit tests.
TCC ?= tcc
HOST ?= $(TCC)
CC ?= cc
CFLAGS = -std=c99 -Wall -Werror -Isrc
CLANG_FLAGS = -std=c99 -Wall -Wextra -Wswitch-enum -Werror -fsyntax-only -Isrc
FRONT = src/front/base.c src/front/lexer.c src/front/parser.c src/front/front.c src/front/eval.c src/front/check.c src/front/plan.c
TARGET = src/json.c
KERNEL = src/kernel/kernel.c src/kernel/cube.c src/kernel/dimension.c src/kernel/term.c src/kernel/system.c src/kernel/twist.c
SRC = src/main.c $(FRONT) $(KERNEL) $(TARGET)
HEADERS = $(wildcard src/*.h src/front/*.h src/kernel/*.h)

.PHONY: build check check-clang clean

build: build/langc

build/embed: gen/embed.c
	mkdir -p build
	$(HOST) $(CFLAGS) -o $@ gen/embed.c

build/domain.c: domain/domain.lang build/embed
	build/embed domain/domain.lang build/domain.c

build/langc: $(SRC) $(HEADERS) build/domain.c
	$(HOST) $(CFLAGS) -o build/langc $(SRC) build/domain.c

check-clang: build/domain.c
	$(CC) $(CLANG_FLAGS) $(SRC) gen/embed.c build/domain.c test/s2.c test/contract.c

build/s2-test: test/s2.c build/langc
	$(HOST) $(CFLAGS) -o $@ test/s2.c

build/contract: test/contract.c $(FRONT) $(KERNEL) $(TARGET) $(HEADERS) build/domain.c
	$(HOST) $(CFLAGS) -o $@ test/contract.c $(FRONT) $(KERNEL) $(TARGET) build/domain.c

check: build/langc check-clang build/s2-test build/contract
	sh test/gate.sh
	TCC="$(HOST)" node test/regressions.js
	node test/printer-regressions.js
	build/s2-test
	build/contract

clean:
	rm -rf build
