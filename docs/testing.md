# Testing

[Overview](../README.md) · [Build guide](build.md)

Run the commands from the repository root. The [thread ID example](../examples/thread_ids.c) works on stock Linux. The queue tests require the patched ARM64 VM.

## Thread IDs

```sh
make ids
```

Compare the main thread with the worker. Both report the same process ID and each has its own thread ID. This example uses `getpid()` and `gettid()`, so it needs no access to kernel pointers.

## Broadcasts

The queues are shared across processes. Stop other queue tests first. The [test](../tests/broadcast.c) checks the active counts at each step and compares the final counters with their starting values. A 15-second alarm bounds each run.

```sh
make -s demo
```

| Check | Expected result |
| --- | --- |
| Broadcast to Q1 | The same event wakes A and B. C stays on Q2. |
| Start D on Q1, then broadcast to Q2 | C returns. D stays on Q1. |
| Broadcast to Q1 again | D returns. All three queues are empty. |
| Counter changes | Four wait attempts, four returns and three broadcasts. Q1 advances twice, Q2 once and Q3 never advances. |

A broadcast makes waiting threads runnable. The scheduler determines which runs first. The [diagram](broadcast.svg) shows event order only.

To repeat the test ten times and stop at the first failure, run this in Bash.

```bash
for run in {1..10}; do
    make -s demo || break
done
```

## Recorded results

Ubuntu 22.04 LTS on Apple Silicon under UTM/QEMU, 4 vCPUs, 6 GiB RAM, GCC 11.4.0 and Linux `5.15.135-pondog`.

| Test | Result |
| --- | --- |
| Standalone broadcast test | 10/10 passed |
| Course verifier | 10/10 passed, including invalid arguments, queue isolation, thread identity, broadcasts, late arrivals and cross-process waits |

In a separate sample lasting about two seconds, the verifier reported **99.9% CPU** for a spinning thread and **0.0%** for a sleeping waiter. The readings are rounded. Entering and leaving the wait still takes CPU time.

## Optional course verifier


The repository excludes the verifier and its logs. If you have the [course verifier](https://hackmd.io/@AvrilChen/rJ7ev36Rzl), put it in the ignored `course/` directory. Run these commands only on this lab ABI. Keep the verifier output private because it contains kernel addresses.

```sh
gcc -std=gnu11 -Wall -Wextra -O2 -Ikernel course/wq_verify_student.c -o course/verify -pthread
./course/verify 10
WQ_CPU_APPENDIX=1 ./course/verify
```
