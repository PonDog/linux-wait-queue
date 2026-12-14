#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void show_ids(const char *name)
{
    printf("%-8s TGID=%d  TID=%d\n", name, getpid(), gettid());
}

static void *worker(void *arg)
{
    (void)arg;
    show_ids("worker");
    return NULL;
}

int main(void)
{
    pthread_t thread;
    show_ids("main");

    int err = pthread_create(&thread, NULL, worker, NULL);
    if (err != 0) {
        fprintf(stderr, "pthread_create: %s\n", strerror(err));
        return 1;
    }

    err = pthread_join(thread, NULL);
    if (err != 0) {
        fprintf(stderr, "pthread_join: %s\n", strerror(err));
        return 1;
    }
    return 0;
}
