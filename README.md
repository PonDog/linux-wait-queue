# Linux Wait Queue Lab

**Linux 5.15.135 · ARM64 · C · UTM** &nbsp; | &nbsp; [繁體中文](docs/zh-TW.md) · [Build the kernel](docs/build.md) · [Kernel code](kernel/wait_queue.c)

If two threads are waiting on queue 1 and a third arrives just after a broadcast, which of them should return?

This kernel extension gives each of three independent wait queues a sequence number. A waiter snapshots the number on entry. A broadcast increments it before waking the queue. The two original waiters can now return. The late arrival sees the new number and waits for the **next** broadcast.

## Watch the queues change

The [standalone test](tests/broadcast.c) starts two threads on Q1 and one on Q2, then introduces a fourth thread after the first broadcast. Captured on `5.15.135-pondog`:

```text
Active waiters         Q1  Q2  Q3
Three waiters          2   1   0
Broadcast Q1           0   1   0
Late arrival on Q1     1   1   0
Broadcast Q2           1   0   0
Second Q1 broadcast    0   0   0
PASS: 4 returns, 3 broadcasts
```

The fourth row is the key check. The late arrival is still waiting after Q2 wakes, even though Q1 has already received a broadcast.

## Run it

On a Linux machine with GCC, Make and glibc 2.30 or newer, `make ids` compares the process and thread IDs of a main thread and a worker. It works on a stock kernel.

For the queue demo, first [build and boot the lab kernel](docs/build.md) in a dedicated VM. Run one test at a time because all processes share the three queues.

```sh
make demo
```

> **Lab VM only.** The course ABI exposes kernel virtual addresses through syscall 453. The demo avoids that call and checks the architecture and release before using 450–452. These numbers can refer to unrelated operations on other kernels. Do not deploy the patch on a shared or production host.

## Results

Ubuntu 22.04 LTS on Apple Silicon, UTM/QEMU, 4 vCPUs, 6 GiB RAM, GCC 11.4.0.

| Check | Observed result |
| --- | --- |
| Course verifier | **PASS** across invalid inputs, isolation, thread identity, broadcast, late arrivals and multiple processes |
| Repeated course suite | **10/10** passed |
| Standalone queue demo | **10/10** passed |
| CPU while waiting | Busy loop **99.9%** · sleeping waiter **0.0%** |

The CPU figures are rounded thread CPU usage from a single ~2 s observation in the course verifier. A sleeping thread can consume CPU when it enters or resumes. The repeated runs check behavior under this workload and do not establish freedom from races.

## Kernel interface

| Number | Call | Contract |
| ---: | --- | --- |
| 450 | `get_wait_queue_stats(&stats)` | Read global and per-queue counters. Values are sampled independently. |
| 451 | `enter_wait_queue(q)` | Wait interruptibly for a sequence change on queue 1, 2 or 3. |
| 452 | `clean_wait_queue(q)` | Advance the sequence even on an empty queue, then wake all waiters. |
| 453 | `my_get_thread_kernel_info(&info)` | Compare per-thread TID, task and stack with shared TGID and PGD. |

Calls 450–452 return zero on success. Call 453 returns one. A wakeup makes a thread runnable. The scheduler determines when it runs again.

[Implementation](kernel/wait_queue.c) · [ABI layout](kernel/my_queue_stats.h) · [Kbuild and syscall registration](patches/linux-5.15.135-arm64.patch) · [Thread ID example](examples/thread_ids.c)

## Credits

Based on [2026 Linux Project 2 — Wait Queues and Thread Identity](https://hackmd.io/@AvrilChen/rJ7ev36Rzl). The course supplied the ABI layout, the reference statistics helper adapted here and the official verifier. The standalone test is included so the broadcast example can run independently of the course materials. Raw verifier logs and the course verifier are excluded.
