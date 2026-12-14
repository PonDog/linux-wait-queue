/* Exercise the lab ABI without printing any kernel addresses. */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>
#include <unistd.h>
#include "my_queue_stats.h"

enum { STATS = 450, ENTER = 451, CLEAN = 452 };

static void require(int ok, const char *message)
{
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", message);
        exit(EXIT_FAILURE);
    }
}

static struct my_queue_stats stats(void)
{
    struct my_queue_stats s = {0};
    require(syscall(STATS, &s) == 0, "stats syscall");
    require(s.version == MY_QUEUE_STATS_VERSION && s.size == sizeof(s),
            "unexpected stats ABI");
    return s;
}

static void *waiter(void *arg)
{
    int q = *(int *)arg;
    require(syscall(ENTER, (long)q) == 0, "wait interrupted or failed");
    return NULL;
}

static void start(pthread_t *thread, int *q)
{
    require(!pthread_create(thread, NULL, waiter, q), "pthread_create");
}

static void join(pthread_t thread)
{
    require(!pthread_join(thread, NULL), "pthread_join");
}

static void expect(const char *step, unsigned a, unsigned b)
{
    for (int i = 0; i < 3000; ++i) {
        struct my_queue_stats s = stats();
        if (s.q_active[0] == a && s.q_active[1] == b && !s.q_active[2]) {
            printf("%-22s %u   %u   0\n", step, a, b);
            return;
        }
        usleep(1000);
    }
    require(0, "timed out waiting for expected queue counts");
}

static void broadcast(int q)
{
    require(syscall(CLEAN, (long)q) == 0, "broadcast failed");
}

int main(void)
{
    struct utsname u;
    require(uname(&u) == 0 && !strcmp(u.machine, "aarch64") &&
            !strcmp(u.release, "5.15.135-pondog"),
            "requires the dedicated ARM64 5.15.135-pondog VM");
    alarm(15);
    struct my_queue_stats before = stats();
    require(!before.active_waiters, "queues in use, run this test alone");

    int q1 = 1, q2 = 2;
    pthread_t a, b, c, late;
    puts("Active waiters         Q1  Q2  Q3");
    start(&a, &q1);
    start(&b, &q1);
    start(&c, &q2);
    expect("Three waiters", 2, 1);

    broadcast(1);
    join(a);
    join(b);
    expect("Broadcast Q1", 0, 1);

    start(&late, &q1);
    expect("Late arrival on Q1", 1, 1);
    broadcast(2);
    join(c);
    expect("Broadcast Q2", 1, 0);

    broadcast(1);
    join(late);
    expect("Second Q1 broadcast", 0, 0);

    struct my_queue_stats after = stats();
    require(after.wait_attempts - before.wait_attempts == 4 &&
            after.waiter_returns - before.waiter_returns == 4 &&
            after.wake_calls - before.wake_calls == 3 &&
            after.q_event_seq[0] - before.q_event_seq[0] == 2 &&
            after.q_event_seq[1] - before.q_event_seq[1] == 1 &&
            after.q_event_seq[2] == before.q_event_seq[2], "counter mismatch");
    puts("PASS: 4 returns, 3 broadcasts");
    return 0;
}
