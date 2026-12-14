CFLAGS ?= -O2 -g
CFLAGS += -std=gnu11 -Wall -Wextra -Werror
.PHONY: all demo ids
all: build/broadcast build/thread_ids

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
