# TinyCC builds the checker, the proof kernel and the kit tests.
TCC ?= tcc
HOST ?= $(TCC)
CC ?= cc
CFLAGS = -std=c99 -Wall -Werror -Isrc
CLANG_FLAGS = -std=c99 -Wall -Wextra -Wswitch-enum -Werror -fsyntax-only -Isrc
FRONT = src/front/base.c src/front/lexer.c src/front/parser.c src/front/front.c src/front/eval.c src/front/check.c src/front/plan.c
TARGET = src/json.c
KERNEL = src/kernel/kernel.c src/kernel/cube.c src/kernel/dimension.c src/kernel/term.c src/kernel/system.c src/kernel/twist.c
STORE = src/store/store.c src/store/program.c src/store/codec.c src/store/hash.c src/store/db.c src/store/query.c
LIB = $(FRONT) $(KERNEL) $(TARGET) $(STORE)
SRC = src/main.c $(LIB)
HEADERS = $(wildcard src/*.h src/front/*.h src/kernel/*.h src/store/*.h)

.PHONY: build check check-clang check-store clean

build: build/langc

build/embed: gen/embed.c
	mkdir -p build
	$(HOST) $(CFLAGS) -o $@ gen/embed.c

build/domain.c: domain/domain.lang build/embed
	build/embed domain/domain.lang build/domain.c

build/langc: $(SRC) $(HEADERS) build/domain.c
	$(HOST) $(CFLAGS) -DPETITION_STORE -o build/langc $(SRC) build/domain.c -lsqlite3

check-clang: build/domain.c
	$(CC) $(CLANG_FLAGS) -DPETITION_STORE $(SRC) gen/embed.c build/domain.c test/s2.c test/contract.c test/s3.c test/transactions.c

build/s2-test: test/s2.c build/langc
	$(HOST) $(CFLAGS) -o $@ test/s2.c

build/contract: test/contract.c $(FRONT) $(KERNEL) $(TARGET) $(HEADERS) build/domain.c
	$(HOST) $(CFLAGS) -o $@ test/contract.c $(FRONT) $(KERNEL) $(TARGET) build/domain.c

build/s3-test: test/s3.c build/langc
	$(HOST) $(CFLAGS) -o $@ test/s3.c

build/transactions: test/transactions.c $(LIB) $(HEADERS) build/domain.c
	$(HOST) $(CFLAGS) -o $@ test/transactions.c $(LIB) build/domain.c -lsqlite3

check-store: build/s3-test build/transactions
	build/s3-test
	build/transactions

check: build/langc check-clang build/s2-test build/contract check-store
	sh test/gate.sh
	TCC="$(HOST)" node test/regressions.js
	node test/printer-regressions.js
	build/s2-test
	build/contract

clean:
	rm -rf build
