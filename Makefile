CFLAGS ?= -O2 -g
CFLAGS += -std=gnu11 -Wall -Wextra -Werror
.PHONY: all demo ids
all: build/broadcast build/thread_ids build/verify

build:
	mkdir -p $@

build/broadcast: tests/broadcast.c kernel/my_queue_stats.h | build
	$(CC) $(CFLAGS) -Ikernel -pthread $< -o $@

build/thread_ids: examples/thread_ids.c | build
	$(CC) $(CFLAGS) -pthread $< -o $@

ids: build/thread_ids
	./build/thread_ids

demo: build/broadcast
	./build/broadcast

build/verify: tests/verify.c kernel/my_queue_stats.h | build
	$(CC) $(CFLAGS) -Ikernel -pthread $< -o $@

.PHONY: test stress cpu
test stress cpu: SHELL := /bin/bash
test cpu: export REPEATS := 1
stress: export REPEATS := 10
cpu: export WQ_CPU_APPENDIX := 1
test stress cpu: build/verify tests/label-addresses.awk
	@set -o pipefail; ./build/verify "$$REPEATS" 2>&1 | awk -f tests/label-addresses.awk
