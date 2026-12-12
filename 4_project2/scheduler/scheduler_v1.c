/* George Kandilas, <AM> */
/* Apostolos Karpetas, 1115507 */

#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define MAX_LINE_LENGTH 256
#define NUM_QUEUES 3

#define PROC_NEW 0
#define PROC_STOPPED 1
#define PROC_RUNNING 2
#define PROC_EXITED 3

typedef struct proc_desc {
    struct proc_desc *next;
    char name[MAX_LINE_LENGTH];
    pid_t pid;
    int status;
    int queue_level;
    int quanta_used;
    double t_submission;
    double t_start;
    double t_end;
    double t_run;
} proc_t;

struct single_queue {
    proc_t *first;
    proc_t *last;
    long members;
};

static struct single_queue mlfq_queues[NUM_QUEUES];
static struct single_queue done_queue;

static int base_quantum_ms = 1000;
static double global_t = 0.0;

static void proc_queue_init(struct single_queue *q)
{
    q->first = NULL;
    q->last = NULL;
    q->members = 0;
}

static int proc_queue_empty(const struct single_queue *q)
{
    return q->first == NULL;
}

static void proc_queue_enqueue(struct single_queue *q, proc_t *proc)
{
    proc->next = NULL;
    if (proc_queue_empty(q)) {
        q->first = q->last = proc;
    } else {
        q->last->next = proc;
        q->last = proc;
    }
    q->members++;
}

static proc_t *proc_queue_dequeue(struct single_queue *q)
{
    proc_t *proc = q->first;
    if (proc == NULL) {
        return NULL;
    }
    q->first = proc->next;
    if (q->first == NULL) {
        q->last = NULL;
    }
    proc->next = NULL;
    q->members--;
    return proc;
}

static double proc_gettime(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (double)tv.tv_sec + (double)tv.tv_usec / 1000000.0;
}

static void err_exit(const char *msg)
{
    fprintf(stderr, "Error: %s\n", msg);
    exit(1);
}

static int parse_positive_int(const char *s, int *out)
{
    char *endptr = NULL;
    long val;

    if (s == NULL || *s == '\0') {
        return 0;
    }
    errno = 0;
    val = strtol(s, &endptr, 10);
    if (errno != 0 || *endptr != '\0' || val <= 0 || val > INT_MAX) {
        return 0;
    }
    *out = (int)val;
    return 1;
}

/* Dummy handler so SIGCHLD is not ignored when using sigtimedwait(). */
static void sigchld_noop(int signo)
{
    (void)signo;
}

/*
 * Wait up to quantum_ms for SIGCHLD (which must be blocked in chld_mask).
 * Returns 1 if SIGCHLD arrived before timeout, 0 if the quantum expired.
 */
static int wait_quantum_or_exit(const sigset_t *chld_mask, int quantum_ms)
{
    struct timespec start_mono, now_mono, rem;
    long long target_ns = (long long)quantum_ms * 1000000LL;

    clock_gettime(CLOCK_MONOTONIC, &start_mono);

    for (;;) {
        clock_gettime(CLOCK_MONOTONIC, &now_mono);
        long long elapsed_ns =
            (long long)(now_mono.tv_sec - start_mono.tv_sec) * 1000000000LL +
            (long long)(now_mono.tv_nsec - start_mono.tv_nsec);
        long long left_ns = target_ns - elapsed_ns;
        if (left_ns <= 0) {
            return 0;
        }
        rem.tv_sec = (time_t)(left_ns / 1000000000LL);
        rem.tv_nsec = (long)(left_ns % 1000000000LL);

        int sig = sigtimedwait(chld_mask, NULL, &rem);
        if (sig == SIGCHLD) {
            return 1;
        }
        if (sig == -1 && errno == EAGAIN) {
            return 0;
        }
        if (sig == -1 && errno == EINTR) {
            continue;
        }
        perror("sigtimedwait");
        exit(1);
    }
}

static void record_process_exit(proc_t *proc, double slice_start, int lvl)
{
    proc->t_end = proc_gettime();
    proc->t_run += (proc->t_end - slice_start);
    proc->status = PROC_EXITED;

    double start_rel = proc->t_start - global_t;
    double end_rel = proc->t_end - global_t;
    double turnaround = proc->t_end - proc->t_submission;
    double wait_time = turnaround - proc->t_run;
    if (wait_time < 0.0) {
        wait_time = 0.0;
    }

    printf("[t=%.2lfs] EXIT   PID %d - CMD: %s (finished in Q%d, quanta=%d)\n",
           end_rel, (int)proc->pid, proc->name, lvl, proc->quanta_used);
    printf("\tStart time     = %.2lf secs\n", start_rel);
    printf("\tEnd time       = %.2lf secs\n", end_rel);
    printf("\tTurnaround     = %.2lf secs\n", turnaround);
    printf("\tExecution time = %.2lf secs\n", proc->t_run);
    printf("\tWaiting time   = %.2lf secs\n", wait_time);

    proc_queue_enqueue(&done_queue, proc);
}

static int next_nonempty_queue(void)
{
    for (int i = 0; i < NUM_QUEUES; i++) {
        if (!proc_queue_empty(&mlfq_queues[i])) {
            return i;
        }
    }
    return -1;
}

static void mlfq(void)
{
    struct sigaction sa;
    sigset_t chld_mask, old_mask;

    memset(&sa, 0, sizeof(sa));
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_NOCLDSTOP;
    sa.sa_handler = sigchld_noop;
    if (sigaction(SIGCHLD, &sa, NULL) == -1) {
        perror("sigaction");
        exit(1);
    }

    sigemptyset(&chld_mask);
    sigaddset(&chld_mask, SIGCHLD);
    if (sigprocmask(SIG_BLOCK, &chld_mask, &old_mask) == -1) {
        perror("sigprocmask");
        exit(1);
    }

    printf("MLFQ Scheduler started: q=%d ms (Q0=%d ms, Q1=%d ms, Q2=%d ms)\n",
           base_quantum_ms, base_quantum_ms, 2 * base_quantum_ms, 4 * base_quantum_ms);

    int lvl;
    while ((lvl = next_nonempty_queue()) != -1) {
        proc_t *proc = proc_queue_dequeue(&mlfq_queues[lvl]);
        int q_ms = base_quantum_ms * (1 << lvl); /* q, 2q, 4q */
        double slice_start;
        int wstatus = 0;

        if (proc->status == PROC_NEW) {
            proc->t_start = proc_gettime();
            fflush(stdout);
            pid_t pid = fork();
            if (pid == -1) {
                perror("fork");
                exit(1);
            }
            if (pid == 0) {
                sigprocmask(SIG_SETMASK, &old_mask, NULL);
                execl(proc->name, proc->name, (char *)NULL);
                perror(proc->name);
                _exit(127);
            }
            proc->pid = pid;
            proc->status = PROC_RUNNING;
            proc->quanta_used++;
            slice_start = proc->t_start;
            printf("[t=%.2lfs] SELECT PID %d (%s) from Q%d [NEW -> RUNNING, quantum=%d ms]\n",
                   slice_start - global_t, (int)proc->pid, proc->name, lvl, q_ms);
        } else if (proc->status == PROC_STOPPED) {
            proc->status = PROC_RUNNING;
            proc->quanta_used++;
            slice_start = proc_gettime();
            printf("[t=%.2lfs] SELECT PID %d (%s) from Q%d [STOPPED -> RUNNING, quantum=%d ms]\n",
                   slice_start - global_t, (int)proc->pid, proc->name, lvl, q_ms);
            if (kill(proc->pid, SIGCONT) == -1 && errno != ESRCH) {
                perror("kill(SIGCONT)");
                exit(1);
            }
        } else {
            err_exit("unexpected process status in MLFQ queue");
        }

        int got_sigchld = wait_quantum_or_exit(&chld_mask, q_ms);
        if (got_sigchld) {
            pid_t r;
            do {
                r = waitpid(proc->pid, &wstatus, 0);
            } while (r == -1 && errno == EINTR);
            record_process_exit(proc, slice_start, lvl);
        } else {
            /* Quantum expired: check if child exited right at the boundary */
            pid_t r = waitpid(proc->pid, &wstatus, WNOHANG);
            if (r == proc->pid) {
                /* Drain any pending SIGCHLD so it doesn't leak to next slice */
                struct timespec zero = {0, 0};
                sigtimedwait(&chld_mask, NULL, &zero);
                record_process_exit(proc, slice_start, lvl);
            } else {
                if (kill(proc->pid, SIGSTOP) == -1 && errno == ESRCH) {
                    /* Child exited between waitpid and kill */
                    do {
                        r = waitpid(proc->pid, &wstatus, 0);
                    } while (r == -1 && errno == EINTR);
                    struct timespec zero = {0, 0};
                    sigtimedwait(&chld_mask, NULL, &zero);
                    record_process_exit(proc, slice_start, lvl);
                } else {
                    double now = proc_gettime();
                    proc->t_run += (now - slice_start);
                    proc->status = PROC_STOPPED;

                    int next_lvl = (lvl < NUM_QUEUES - 1) ? (lvl + 1) : (NUM_QUEUES - 1);
                    proc->queue_level = next_lvl;
                    if (next_lvl > lvl) {
                        printf("[t=%.2lfs] DEMOTE PID %d (%s): Q%d -> Q%d (quantum %d ms expired)\n",
                               now - global_t, (int)proc->pid, proc->name, lvl, next_lvl, q_ms);
                    } else {
                        printf("[t=%.2lfs] REQUEUE PID %d (%s): Q%d -> Q%d (quantum %d ms expired)\n",
                               now - global_t, (int)proc->pid, proc->name, lvl, next_lvl, q_ms);
                    }
                    proc_queue_enqueue(&mlfq_queues[next_lvl], proc);
                }
            }
        }
    }

    sigprocmask(SIG_SETMASK, &old_mask, NULL);
}

static void print_summary_and_cleanup(double makespan)
{
    double sum_turnaround = 0.0;
    double sum_wait = 0.0;
    long count = 0;

    printf("\n==================== MLFQ SUMMARY (q=%d ms) ====================\n", base_quantum_ms);
    printf("%-18s %8s %8s %8s %10s %8s %8s %4s\n",
           "CMD", "PID", "START", "END", "TURNAROUND", "EXEC", "WAIT", "Q");
    printf("--------------------------------------------------------------------------\n");

    proc_t *p;
    while ((p = proc_queue_dequeue(&done_queue)) != NULL) {
        double turnaround = p->t_end - p->t_submission;
        double wait_time = turnaround - p->t_run;
        if (wait_time < 0.0) {
            wait_time = 0.0;
        }
        printf("%-18s %8d %8.2f %8.2f %10.2f %8.2f %8.2f   Q%d\n",
               p->name, (int)p->pid,
               p->t_start - global_t, p->t_end - global_t,
               turnaround, p->t_run, wait_time, p->queue_level);
        sum_turnaround += turnaround;
        sum_wait += wait_time;
        count++;
        free(p);
    }

    if (count > 0) {
        printf("--------------------------------------------------------------------------\n");
        printf("Processes: %ld | Avg Turnaround: %.2lf secs | Avg Wait: %.2lf secs\n",
               count, sum_turnaround / count, sum_wait / count);
    }
    printf("WORKLOAD TIME: %.2lf secs\n", makespan);
    printf("scheduler_v1 exits\n");
}

int main(int argc, char **argv)
{
    FILE *input = NULL;
    char line[MAX_LINE_LENGTH];
    char exec_path[MAX_LINE_LENGTH];

    setvbuf(stdout, NULL, _IOLBF, 0);

    if (argc != 4) {
        fprintf(stderr, "Usage: %s MLFQ <q_ms> <input_filename>\n", argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "MLFQ") != 0) {
        fprintf(stderr, "Error: Unimplemented policy '%s'. Supported policy: MLFQ\n", argv[1]);
        return 1;
    }

    if (!parse_positive_int(argv[2], &base_quantum_ms)) {
        err_exit("q_ms must be a positive integer");
    }

    input = fopen(argv[3], "r");
    if (input == NULL) {
        err_exit("invalid input file name");
    }

    for (int i = 0; i < NUM_QUEUES; i++) {
        proc_queue_init(&mlfq_queues[i]);
    }
    proc_queue_init(&done_queue);

    while (fgets(line, sizeof(line), input) != NULL) {
        if (sscanf(line, "%255s", exec_path) != 1) {
            continue; /* skip blank lines */
        }
        proc_t *proc = malloc(sizeof(proc_t));
        if (proc == NULL) {
            err_exit("malloc failed");
        }
        memset(proc, 0, sizeof(proc_t));
        strncpy(proc->name, exec_path, sizeof(proc->name) - 1);
        proc->pid = -1;
        proc->status = PROC_NEW;
        proc->queue_level = 0;
        proc_queue_enqueue(&mlfq_queues[0], proc);
    }
    fclose(input);

    if (proc_queue_empty(&mlfq_queues[0])) {
        fprintf(stderr, "Warning: input file contains no processes.\n");
        return 0;
    }

    global_t = proc_gettime();
    for (proc_t *p = mlfq_queues[0].first; p != NULL; p = p->next) {
        p->t_submission = global_t;
    }

    mlfq();

    double makespan = proc_gettime() - global_t;
    print_summary_and_cleanup(makespan);
    return 0;
}
