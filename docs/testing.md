# Experiments

[Overview](../README.md) · [Build guide](build.md) · [Integration suite](../tests/verify.c)

Run each command separately from the repository root. All processes share the same three queues. Concurrent runs can change the counters and wake each other's threads.

## Thread IDs

`make ids` works on a stock Linux kernel. The [example](../examples/thread_ids.c) prints the process ID and thread ID for the main thread and one worker. Both rows should have the same TGID and different TIDs.

All remaining commands require the [patched ARM64 kernel](build.md) in an isolated VM. They use GCC, GNU Make, Bash, awk and a mounted `/proc`. Run them as a regular user.

## Broadcasts

`make demo` runs the [four-thread example](../tests/broadcast.c). Follow the [timeline](broadcast.svg) from left to right. The horizontal positions indicate event order, not elapsed time.

| Event | Threads still waiting |
| --- | --- |
| A and B join Q1, C joins Q2 | A, B, C |
| First Q1 broadcast | C |
| D joins Q1 | C, D |
| Q2 broadcast | D |
| Second Q1 broadcast | None |

The demo checks for four waits, four returns and three broadcasts. Q1 advances twice, Q2 once and Q3 never advances. The scheduler determines which of A and B runs first.

## Integration tests

```sh
make test
```

The [verifier](../tests/verify.c) checks the ABI version and record size, then probes Q3 before running five phases.

| Phase | What the verifier checks |
| ---: | --- |
| 0 | Invalid queue IDs fail without changing queue state. Both record calls reject null pointers. |
| 1 | Waking one queue leaves the other two alone. Threads share a TGID and page directory but have distinct TIDs, task descriptors and kernel stacks. |
| 2 | A single broadcast releases all four waiters on Q1. |
| 3 | A waiter that arrives after a broadcast waits for the next one. |
| 4 | Three child processes have separate page directories and can wait on queues that the parent wakes. |

Look for five `RESULT: PASS` lines and a final `FINAL: PASS`. A sampled state of `S` or `R` alone does not determine the result.

The Make targets [label addresses](../tests/label-addresses.awk) after the verifier compares them. Equal labels within one run mean equal addresses. Only compare tasks that were alive at the same time, since the kernel can reuse memory. Running the binary directly prints raw kernel addresses.

## Repeated runs

```sh
make stress
```

This runs all five phases ten times. If the VM is slow, `WQ_TIMEOUT_SCALE=2 make stress` doubles the verifier's scaled timeouts. A failure returns a nonzero status through Make.

## CPU use

```sh
make cpu
```

After the suite finishes, one thread spins while another waits on Q1. The verifier samples each thread's CPU ticks from `/proc` over the same interval. The last line from one run was

```text
~2.0s CPU: busy≈100.0%  wait-queue≈0.0%
```

The percentages describe one CPU and are rounded to one decimal place. A sleeping thread still uses CPU time to enter and leave the wait. The CPU sample is separate from the pass/fail result.

## Test environment

Ubuntu 22.04 LTS on Apple Silicon under UTM/QEMU, 4 vCPUs, 6 GiB RAM, GCC 11.4.0 and Linux `5.15.135-pondog`. The integration suite passed all ten iterations.
