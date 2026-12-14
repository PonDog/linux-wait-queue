#include <linux/kernel.h>
#include <linux/syscalls.h>
#include <linux/wait.h>
#include <linux/sched.h>
#include <linux/atomic.h>
#include <linux/init.h>
#include <linux/errno.h>
#include <linux/uaccess.h>
#include <linux/mm_types.h>
#include <linux/sched/task_stack.h>

#include "my_queue_stats.h"

/* Number of independent wait queues */
#define MY_QUEUE_COUNT 3

/* Per-queue data structure */
struct my_wait_queue {
    wait_queue_head_t wq;
    atomic64_t event_seq;
    atomic_t active_waiters;
    atomic_t woken_broadcast;
};

/* Three independent wait queues */
static struct my_wait_queue custom_queues[MY_QUEUE_COUNT];

/* Global statistics */
static atomic64_t global_wait_attempts = ATOMIC64_INIT(0);
static atomic64_t global_waiter_returns = ATOMIC64_INIT(0);
static atomic64_t global_wake_calls = ATOMIC64_INIT(0);

/* Initialize all wait queues during kernel boot */
static int __init my_wait_queue_init(void)
{
    int i;

    for (i = 0; i < MY_QUEUE_COUNT; i++) {
        init_waitqueue_head(&custom_queues[i].wq);

        atomic64_set(&custom_queues[i].event_seq, 0);
        atomic_set(&custom_queues[i].active_waiters, 0);
        atomic_set(&custom_queues[i].woken_broadcast, 0);
    }

    return 0;
}

core_initcall(my_wait_queue_init);

/* ============================================================
 * System Call 1: clean_wait_queue
 * Increment the event sequence and wake all waiting tasks
 * on the specified wait queue.
 * ============================================================ */

SYSCALL_DEFINE1(clean_wait_queue, int, queue_id)
{
    struct my_wait_queue *q;

    /* Validate queue ID */
    if (queue_id < 1 || queue_id > MY_QUEUE_COUNT)
        return -EINVAL;

    /* Select the target queue */
    q = &custom_queues[queue_id - 1];

    /* Update the wait condition before waking tasks */
    atomic64_inc_return(&q->event_seq);

    /* Update statistics */
    atomic_inc(&q->woken_broadcast);
    atomic64_inc(&global_wake_calls);

    /* Wake all waiting tasks on this queue */
    wake_up_all(&q->wq);

    return 0;
}

/* ============================================================
 * System Call 2: enter_wait_queue
 * Block the calling task until the next broadcast event.
 * ============================================================ */

SYSCALL_DEFINE1(enter_wait_queue, int, queue_id)
{
    struct my_wait_queue *q;
    s64 old_seq;
    int ret;

    /* Validate queue ID */
    if (queue_id < 1 || queue_id > MY_QUEUE_COUNT)
        return -EINVAL;

    /* Select the target queue */
    q = &custom_queues[queue_id - 1];

    /* Snapshot the current event sequence */
    old_seq = atomic64_read(&q->event_seq);

    /* Update waiting statistics */
    atomic64_inc(&global_wait_attempts);
    atomic_inc(&q->active_waiters);

    /* Sleep until a new broadcast event occurs */
    ret = wait_event_interruptible(
        q->wq,
        atomic64_read(&q->event_seq) != old_seq
    );

    /* Clean up counters on both wakeup and interruption */
    atomic_dec(&q->active_waiters);
    atomic64_inc(&global_waiter_returns);

    return ret;
}

/* ============================================================
 * System Call 3: get_wait_queue_stats
 * Return global and per-queue statistics to userspace.
 * ============================================================ */

SYSCALL_DEFINE1(get_wait_queue_stats,
                struct my_queue_stats __user *, u_stats)
{
    struct my_queue_stats k;
    __u64 total_active = 0;
    int i;

    /* Validate userspace pointer */
    if (!u_stats)
        return -EINVAL;

    /* Initialize the output structure */
    memset(&k, 0, sizeof(k));

    /* Read global statistics */
    k.waiter_returns =
        (__u64)atomic64_read(&global_waiter_returns);

    smp_rmb();

    k.wait_attempts =
        (__u64)atomic64_read(&global_wait_attempts);

    k.wake_calls =
        (__u64)atomic64_read(&global_wake_calls);

    /* Collect per-queue statistics */
    for (i = 0; i < MY_QUEUE_COUNT; i++) {
        int active;

        active = atomic_read(
            &custom_queues[i].active_waiters
        );

        if (unlikely(active < 0)) {
            pr_warn_once(
                "my_queue: negative active_waiters q%d\n",
                i + 1
            );

            active = 0;
        }

        total_active += (__u64)active;

        k.q_active[i] = (__u32)active;

        k.q_woken_broadcast[i] =
            (__u32)atomic_read(
                &custom_queues[i].woken_broadcast
            );

        k.q_event_seq[i] =
            (__u64)atomic64_read(
                &custom_queues[i].event_seq
            );
    }

    /* Fill structure metadata */
    k.version = MY_QUEUE_STATS_VERSION;
    k.size = (__u32)sizeof(k);

    /* Fill calling task identity */
    k.tid = (__u32)task_pid_vnr(current);
    k.tgid = (__u32)task_tgid_vnr(current);

    k.active_waiters = total_active;

    /* Copy statistics back to userspace */
    if (copy_to_user(u_stats, &k, sizeof(k)))
        return -EFAULT;

    return 0;
}

/* ============================================================
 * System Call 4: my_get_thread_kernel_info
 * Return the calling thread's kernel identity.
 * Course VM only: exposes kernel virtual addresses.
 * ============================================================ */

SYSCALL_DEFINE1(my_get_thread_kernel_info,
                void __user *, user_buf)
{
    struct my_thread_info_record info;
    struct mm_struct *mm;

    /* Validate userspace pointer */
    if (!user_buf)
        return -EINVAL;

    /* Initialize the output structure */
    memset(&info, 0, sizeof(info));

    /* Get the current address space */
    mm = current->mm;

    if (!mm)
        mm = current->active_mm;

    if (!mm)
        return -EINVAL;

    /* Thread ID and thread group ID */
    info.pid = (unsigned long)task_pid_vnr(current);
    info.tgid = (unsigned long)task_tgid_vnr(current);

    /* Address of the current task descriptor */
    info.process_descriptor_address =
        (void *)current;

    /* Base address of the kernel stack */
    info.kernel_mode_stack_address =
        (void *)task_stack_page(current);

    /* Base address of the page global directory */
    info.pgd_table_address =
        (void *)mm->pgd;

    /* Copy thread information back to userspace */
    if (copy_to_user(user_buf, &info, sizeof(info)))
        return -EFAULT;

    /* The course verifier expects a positive return value */
    return 1;
}
