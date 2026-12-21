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
CODEC = src/gguf_pack.c src/gguf_unpack.c
ROM = src/weights.c $(READER) $(CODEC)
LOADER = src/gguf_layout.c src/gguf_reader.c
GGUF = $(LOADER) src/gguf_writer.c src/gguf_file.c
GGUF_TEST = test/gguf_fixture.h test/gguf_oracle.h
STARK_MATH = src/stark_field.c src/stark_hash.c
STARK_COMMON = $(STARK_MATH) src/stark_fft.c src/stark_transcript.c src/stark_claim.c
STARK_VERIFY = $(STARK_COMMON) src/stark_air.c src/stark_verify.c
STARK = $(STARK_VERIFY) src/stark_prove.c
FORWARD_VERIFY = src/forward_claim.c src/forward_air.c src/forward_transcript.c src/forward_verify.c
FORWARD = $(FORWARD_VERIFY) src/forward_witness.c src/forward_prove.c
ZK_VERIFY = src/zk_field.c src/zk_claim.c src/zk_output.c src/zk_predicate.c src/zk_air.c src/zk_transcript.c src/zk_verify.c
ZK_PROVE = $(ZK_VERIFY) src/zk_witness.c src/zk_prove.c
ZK4_VERIFY = src/zk4_claim.c src/zk4_commit.c src/zk4_verify.c
ZK4 = $(ZK4_VERIFY) src/zk4_prove.c
ZK_READER = src/kernel/url.c $(LOOKUP) $(READER) src/gguf_unpack.c $(LOADER) $(STARK_COMMON) src/forward_claim.c $(ZK_VERIFY)
ZK = $(ZK_PROVE) $(ZK4) src/zk_random.c
ZK_TEST = src/kernel/url.c $(LOOKUP) $(ROM) $(LOADER) $(STARK_COMMON) src/forward_claim.c $(ZK_PROVE)
KERNEL += src/kernel/machine.c $(LOOKUP) $(ROM)
STORE = src/store/store.c src/store/program.c src/store/codec.c src/store/db.c src/store/query.c
STORE += src/store/target.c src/store/route.c $(GGUF) $(STARK) $(FORWARD) $(ZK)
LIB = $(FRONT) $(KERNEL) $(TARGET) $(STORE)
TOOLS = src/tools/buffer.c src/tools/check.c src/tools/format.c src/tools/wire.c src/tools/mcp.c
TOOLS += src/tools/http.c src/tools/service.c
SRC = src/main.c $(TOOLS) $(LIB)
HEADERS = $(wildcard src/*.h src/front/*.h src/kernel/*.h src/store/*.h src/tools/*.h)

.PHONY: build check check-clang check-store check-finite check-links check-lookup check-weights check-gguf check-stark-math check-stark clean check-tools check-service
.PHONY: check-forward check-zk check-privacy-laws check-privacy

build: build/langc

build/embed: gen/embed.c
	mkdir -p build
	$(HOST) $(CFLAGS) -o $@ gen/embed.c

build/domain.c: domain/domain.lang build/embed
	build/embed domain/domain.lang build/domain.c

build/langc: $(SRC) $(HEADERS) build/domain.c
	$(HOST) $(CFLAGS) -DPETITION_STORE -o build/langc $(SRC) build/domain.c -lsqlite3

check-clang: build/domain.c
	$(CC) $(CLANG_FLAGS) test/keccak.c test/zk.c test/zk_math.c test/zk_entropy.c test/zk3_budget.c test/zk4.c test/zk4_reader.c test/zk4_scrub.c proof/test/vectors.c
	$(CC) $(CLANG_FLAGS) -DPETITION_ZK_READER test/forward_reader.c
	$(CC) $(CLANG_FLAGS) test/forward.c test/forward_reader.c
	$(CC) $(CLANG_FLAGS) -DPETITION_STORE $(SRC) gen/embed.c build/domain.c test/s2.c test/contract.c test/s3.c test/transactions.c test/links.c test/lookup.c test/weights.c test/gguf.c test/gguf_base.c test/stark_math.c test/stark.c test/stark_reader.c test/stark_sampler.c test/tools.c

build/tools-test: test/tools.c test/mcp_cli.h test/service_cli.h test/discovery.h build/langc
	$(HOST) $(CFLAGS) -o $@ test/tools.c -lsqlite3

check-tools: check-clang build/tools-test
	build/tools-test

check-service: check-clang build/tools-test
	build/tools-test --service

build/s2-test: test/s2.c test/lookup_cli.h test/weight_cli.h test/weight_reader.h test/gguf_cli.h $(GGUF_TEST) build/langc test/stark_cli.h build/stark-reader test/forward_cli.h build/forward-reader test/zk_cli.h test/zk4_cli.h build/zk-reader build/zk4-reader
	$(HOST) $(CFLAGS) -o $@ test/s2.c src/kernel/url.c $(LOOKUP) $(READER) src/gguf_unpack.c $(LOADER)

build/contract: test/contract.c $(FRONT) $(KERNEL) $(TARGET) $(HEADERS) build/domain.c
	$(HOST) $(CFLAGS) -o $@ test/contract.c $(FRONT) $(KERNEL) $(TARGET) build/domain.c

build/s3-test: test/s3.c build/langc
	$(HOST) $(CFLAGS) -o $@ test/s3.c

build/transactions: test/transactions.c test/lookup_store.h test/weight_store.h test/gguf_store.h test/gguf_fixture.h $(LIB) $(HEADERS) build/domain.c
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

build/gguf-test: test/gguf.c $(GGUF_TEST) src/kernel/url.c $(LOOKUP) $(ROM) $(GGUF) $(HEADERS)
	$(HOST) $(CFLAGS) -o $@ test/gguf.c src/kernel/url.c $(LOOKUP) $(ROM) $(GGUF)

check-gguf: check-clang build/s2-test build/transactions build/gguf-test build/contract
	build/gguf-test
	build/s2-test --gguf
	build/transactions --gguf
	build/contract

build/stark-math: test/stark_math.c test/stark_hash_oracle.h $(STARK_MATH) $(HEADERS)
	$(HOST) $(CFLAGS) -o $@ test/stark_math.c $(STARK_MATH)

build/stark-sampler: test/stark_sampler.c src/stark_field.c src/stark_transcript.c $(HEADERS)
	$(HOST) $(CFLAGS) -o $@ test/stark_sampler.c src/stark_field.c src/stark_transcript.c

check-stark-math: build/stark-math build/stark-sampler
	build/stark-math
	build/stark-sampler

build/stark-test: test/stark.c test/stark_oracle.h test/stark_hash_oracle.h src/kernel/url.c $(LOOKUP) $(ROM) $(STARK) $(HEADERS)
	$(HOST) $(CFLAGS) -o $@ test/stark.c src/kernel/url.c $(LOOKUP) $(ROM) $(STARK)

build/stark-reader: test/stark_reader.c test/weight_reader.h src/kernel/url.c $(LOOKUP) $(READER) $(STARK_VERIFY) $(HEADERS)
	$(HOST) $(CFLAGS) -o $@ test/stark_reader.c src/kernel/url.c $(LOOKUP) $(READER) $(STARK_VERIFY)

check-stark: check-clang check-stark-math build/stark-test build/s2-test
	build/stark-test
	build/s2-test --stark

build/forward-test: test/forward.c test/forward_integer.h test/forward_oracle.h test/stark_hash_oracle.h $(GGUF_TEST) src/kernel/url.c $(LOOKUP) $(ROM) $(GGUF) $(STARK) $(FORWARD) $(HEADERS)
	$(HOST) $(CFLAGS) -o $@ test/forward.c src/kernel/url.c $(LOOKUP) $(ROM) $(GGUF) $(STARK) $(FORWARD)

build/forward-reader: test/forward_reader.c test/weight_reader.h src/kernel/url.c $(LOOKUP) $(READER) src/gguf_unpack.c $(LOADER) $(STARK_COMMON) $(FORWARD_VERIFY) $(HEADERS)
	$(HOST) $(CFLAGS) -o $@ test/forward_reader.c src/kernel/url.c $(LOOKUP) $(READER) src/gguf_unpack.c $(LOADER) $(STARK_COMMON) $(FORWARD_VERIFY)

build/keccak: test/keccak.c src/stark_hash.c $(HEADERS) | build/domain.c
	$(HOST) $(CFLAGS) -o $@ test/keccak.c src/stark_hash.c

build/zk-math: test/zk_math.c src/zk_field.c $(HEADERS) | build/domain.c
	$(HOST) $(CFLAGS) -o $@ test/zk_math.c src/zk_field.c

build/zk3-budget: test/zk3_budget.c test/zk4_budget.h $(HEADERS) | build/domain.c
	$(HOST) $(CFLAGS) -o $@ test/zk3_budget.c

build/zk-test: test/zk.c test/zk_relations.h test/zk_disclosure.h test/zk3.h test/zk3_oracle.h test/stark_hash_oracle.h $(ZK_TEST) src/zk_random.c $(HEADERS) | build/domain.c
	$(HOST) $(CFLAGS) -o $@ test/zk.c $(ZK_TEST) src/zk_random.c

build/zk4-test: test/zk4.c test/zk4_relations.h test/stark_hash_oracle.h $(ZK_TEST) $(ZK4) src/zk_random.c $(HEADERS) | build/domain.c
	$(HOST) $(CFLAGS) -o $@ test/zk4.c $(ZK_TEST) $(ZK4) src/zk_random.c

build/zk4-scrub: test/zk4_scrub.c $(ZK_TEST) $(ZK4) src/zk_random.c $(HEADERS) | build/domain.c
	$(HOST) $(CFLAGS) -o $@ test/zk4_scrub.c $(filter-out src/zk_witness.c src/zk4_commit.c,$(ZK_TEST) $(ZK4)) src/zk_random.c

build/zk-entropy: test/zk_entropy.c test/zk4_entropy.h $(ZK_TEST) $(ZK4) $(HEADERS) | build/domain.c
	$(HOST) $(CFLAGS) -o $@ test/zk_entropy.c $(ZK_TEST) $(ZK4)

build/zk-reader: test/forward_reader.c test/weight_reader.h $(ZK_READER) $(HEADERS) | build/domain.c
	$(HOST) $(CFLAGS) -DPETITION_ZK_READER -o $@ test/forward_reader.c $(ZK_READER)

build/zk4-reader: test/zk4_reader.c $(ZK_READER) $(ZK4_VERIFY) src/zk_random.c $(HEADERS) | build/domain.c
	$(HOST) $(CFLAGS) -o $@ test/zk4_reader.c $(ZK_READER) $(ZK4_VERIFY) src/zk_random.c

check-privacy-laws: build/langc
	build/langc fmt --check proof/Privacy.lang
	out=$$(build/langc check --json proof/Privacy.lang) && printf '%s\n' "$$out" && [ "$$out" = '{"schema":"petition-check-v1","ok":true,"profile":"kernel","counts":{"parsed":5,"typed":5,"laws_discharged":3},"diagnostics":[]}' ]
	build/langc fmt --check proof/Bounds.lang
	out=$$(build/langc check --json proof/Bounds.lang) && printf '%s\n' "$$out" && [ "$$out" = '{"schema":"petition-check-v1","ok":true,"profile":"kit","counts":{"parsed":32,"typed":32,"laws_discharged":0},"diagnostics":[]}' ]

build/zk4-vectors: proof/test/vectors.c $(ZK_TEST) $(ZK4) src/zk_random.c $(HEADERS) | build/domain.c
	$(HOST) $(CFLAGS) -o $@ proof/test/vectors.c $(ZK_TEST) $(ZK4) src/zk_random.c

# The full conditional theorem uses the toolchain pinned under proof/.
check-privacy: check-privacy-laws build/zk3-budget build/zk4-vectors
	$(CC) $(CLANG_FLAGS) proof/test/vectors.c
	build/zk3-budget
	cd proof && lake build
	cd proof && lake env lean -DwarningAsError=true test/Checks.lean
	build/langc eval proof/Bounds.lang lifetime > build/zk4-bounds.lang.txt
	build/langc eval proof/Bounds.lang simulation197 >> build/zk4-bounds.lang.txt
	build/langc eval proof/Bounds.lang comparison196 >> build/zk4-bounds.lang.txt
	build/langc eval proof/Bounds.lang comparison192 >> build/zk4-bounds.lang.txt
	build/langc eval proof/Bounds.lang charge 4294967296 4294967296 4294967296 >> build/zk4-bounds.lang.txt
	build/langc eval proof/Bounds.lang comparison 0 0 0 0 4294967295 4294967294 4294967293 4611686018427387904 >> build/zk4-bounds.lang.txt
	(cd proof && lake env lean -DwarningAsError=true test/Bounds.lean) > build/zk4-bounds.lean.txt
	cmp build/zk4-bounds.lang.txt build/zk4-bounds.lean.txt
	build/zk4-vectors > build/zk4-vectors.c.txt
	(cd proof && lake env lean -DwarningAsError=true test/Vectors.lean) > build/zk4-vectors.lean.txt
	cmp build/zk4-vectors.c.txt build/zk4-vectors.lean.txt
	rm -f build/zk4-bounds.lang.txt build/zk4-bounds.lean.txt build/zk4-vectors.c.txt build/zk4-vectors.lean.txt

check check-zk: check-privacy-laws

check-zk: check-clang build/zk-math build/zk-test build/zk-entropy build/zk3-budget build/zk4-test build/zk4-scrub build/zk4-vectors build/s2-test build/keccak
	build/keccak
	build/zk3-budget
	build/zk-math
	build/zk-entropy
	build/zk-test
	build/zk4-test
	build/zk4-scrub
	build/s2-test --zk

check-forward: check-clang build/forward-test build/s2-test
	build/forward-test
	build/s2-test --forward

check: build/langc check-clang build/s2-test build/contract check-store build/links-test build/lookup-test build/weights-test build/gguf-test build/stark-math build/stark-test build/stark-sampler build/forward-test build/zk-math build/zk-entropy build/zk-test build/zk3-budget build/zk4-test build/zk4-scrub build/zk4-vectors build/keccak check-tools check-service
	build/keccak
	build/zk3-budget
	sh test/gate.sh
	TCC="$(HOST)" node test/regressions.js
	node test/printer-regressions.js
	build/links-test
	build/lookup-test
	build/weights-test
	build/gguf-test
	build/stark-math
	build/stark-sampler
	build/stark-test
	build/forward-test
	build/zk-math
	build/zk-entropy
	build/zk-test
	build/zk4-test
	build/zk4-scrub
	build/s2-test
	build/contract

clean:
	rm -rf build
