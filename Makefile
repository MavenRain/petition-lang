# TinyCC builds the checker, the proof kernel and the kit tests.
TCC ?= tcc
HOST ?= $(TCC)
CC ?= cc
CFLAGS = -std=c99 -Wall -Werror -Isrc
CLANG_FLAGS = -std=c99 -Wall -Wextra -Wswitch-enum -Werror -fsyntax-only -Isrc
FRONT = src/front/base.c src/front/lexer.c src/front/parser.c src/front/front.c src/front/eval.c src/front/check.c src/front/plan.c
TARGET = src/json.c
KERNEL = src/kernel/kernel.c src/kernel/cube.c src/kernel/dimension.c src/kernel/term.c src/kernel/system.c src/kernel/twist.c
KERNEL += src/kernel/finite.c src/kernel/cells.c src/kernel/action.c src/kernel/cases.c
KERNEL += src/kernel/url.c src/kernel/links.c src/kernel/linklaw.c
LOOKUP = src/lookup.c src/trace.c src/store/hash.c
READER = src/rom_reader.c src/layer.c
ROM = src/weights.c $(READER)
KERNEL += src/kernel/machine.c $(LOOKUP) $(ROM)
STORE = src/store/store.c src/store/program.c src/store/codec.c src/store/db.c src/store/query.c
STORE += src/store/target.c
LIB = $(FRONT) $(KERNEL) $(TARGET) $(STORE)
SRC = src/main.c $(LIB)
HEADERS = $(wildcard src/*.h src/front/*.h src/kernel/*.h src/store/*.h)

.PHONY: build check check-clang check-store check-finite check-links check-lookup check-weights clean

build: build/langc

build/embed: gen/embed.c
	mkdir -p build
	$(HOST) $(CFLAGS) -o $@ gen/embed.c

build/domain.c: domain/domain.lang build/embed
	build/embed domain/domain.lang build/domain.c

build/langc: $(SRC) $(HEADERS) build/domain.c
	$(HOST) $(CFLAGS) -DPETITION_STORE -o build/langc $(SRC) build/domain.c -lsqlite3

check-clang: build/domain.c
	$(CC) $(CLANG_FLAGS) -DPETITION_STORE $(SRC) gen/embed.c build/domain.c test/s2.c test/contract.c test/s3.c test/transactions.c test/links.c test/lookup.c test/weights.c

build/s2-test: test/s2.c test/lookup_cli.h test/weight_cli.h test/weight_reader.h build/langc
	$(HOST) $(CFLAGS) -o $@ test/s2.c src/kernel/url.c $(LOOKUP) $(READER)

build/contract: test/contract.c $(FRONT) $(KERNEL) $(TARGET) $(HEADERS) build/domain.c
	$(HOST) $(CFLAGS) -o $@ test/contract.c $(FRONT) $(KERNEL) $(TARGET) build/domain.c

build/s3-test: test/s3.c build/langc
	$(HOST) $(CFLAGS) -o $@ test/s3.c

build/transactions: test/transactions.c test/lookup_store.h test/weight_store.h $(LIB) $(HEADERS) build/domain.c
	$(HOST) $(CFLAGS) -o $@ test/transactions.c $(LIB) build/domain.c -lsqlite3

check-store: build/s3-test build/transactions
	build/s3-test
	build/transactions

check-finite: build/s2-test build/transactions build/contract
	build/s2-test --finite
	build/transactions --finite
	build/contract

build/links-test: test/links.c src/kernel/url.c src/kernel/url.h
	$(HOST) $(CFLAGS) -o $@ test/links.c src/kernel/url.c

check-links: build/s2-test build/transactions build/links-test build/contract
	build/links-test
	build/s2-test --links
	build/transactions --links
	build/contract

build/lookup-test: test/lookup.c src/kernel/url.c $(LOOKUP) $(HEADERS)
	$(HOST) $(CFLAGS) -o $@ test/lookup.c src/kernel/url.c $(LOOKUP)

check-lookup: build/s2-test build/transactions build/lookup-test build/contract
	build/lookup-test
	build/s2-test --lookup
	build/transactions --lookup
	build/contract

build/weights-test: test/weights.c src/kernel/url.c $(LOOKUP) $(ROM) $(HEADERS)
	$(HOST) $(CFLAGS) -o $@ test/weights.c src/kernel/url.c $(LOOKUP) $(ROM)

check-weights: build/s2-test build/transactions build/weights-test build/contract
	build/weights-test
	build/s2-test --weights
	build/transactions --weights
	build/contract

check: build/langc check-clang build/s2-test build/contract check-store build/links-test build/lookup-test build/weights-test
	sh test/gate.sh
	TCC="$(HOST)" node test/regressions.js
	node test/printer-regressions.js
	build/links-test
	build/lookup-test
	build/weights-test
	build/s2-test
	build/contract

clean:
	rm -rf build
