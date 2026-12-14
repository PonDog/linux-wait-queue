# Linux wait queues

A Linux 5.15.135 kernel extension for ARM64. Three independent wait queues let threads in different processes wait for the same broadcast. Four system calls expose waiting, wakeups, queue counters and thread identity.

[Build guide](docs/build.md) · [Kernel source](kernel/wait_queue.c) · [Experiments](docs/testing.md)

![A and B wait for the first Q1 broadcast. C waits for Q2. D joins Q1 after the first broadcast and waits through the Q2 broadcast until Q1 fires again.](docs/broadcast.svg)

The first Q1 broadcast wakes A and B. D joins Q1 after that broadcast and records the new sequence number. The Q2 broadcast wakes C, but D keeps waiting until Q1’s sequence changes again.

## Run the demo

[Build and boot the patched kernel](docs/build.md) in an isolated ARM64 VM. Run the [broadcast test](tests/broadcast.c) from the project root with no other queue users.

```console
$ make -s demo
Active waiters         Q1  Q2  Q3
Three waiters          2   1   0
Broadcast Q1           0   1   0
Late arrival on Q1     1   1   0
Broadcast Q2           1   0   0
Second Q1 broadcast    0   0   0
PASS: 4 returns, 3 broadcasts
```

On a stock Linux kernel, `make ids` runs the [thread ID example](examples/thread_ids.c) using only standard Linux calls. It needs GCC, Make and glibc 2.30 or later.

## Reproduce the experiments

The [integration suite](tests/verify.c) runs against the same kernel as the demo. Run one command at a time.

```sh
make test      # Run all five checks
make stress    # Repeat the suite ten times
make cpu       # Run the suite and sample CPU use for two seconds
```

On a four-vCPU VM, the spinning thread used **100.0%** of one CPU while the sleeping thread rounded to **0.0%** in [one sample](docs/testing.md#cpu-use). The test compares two threads over the same interval.

## System calls

| No. | Call | Effect |
| ---: | --- | --- |
| 450 | `get_wait_queue_stats(&stats)` | Sample global and per-queue counters. |
| 451 | `enter_wait_queue(q)` | Wait interruptibly for the sequence on queue 1, 2 or 3 to change. |
| 452 | `clean_wait_queue(q)` | Advance the sequence, then wake every waiter on that queue. |
| 453 | `my_get_thread_kernel_info(&info)` | Read the caller's TID, TGID and kernel pointers. |

Calls 450–452 return zero on success. Call 453 returns one. The [shared header](kernel/my_queue_stats.h) defines both output records.

> [!WARNING]
> Use this kernel only in an isolated VM. Call 453 exposes kernel virtual addresses. Other kernels may assign these numbers to unrelated operations.
