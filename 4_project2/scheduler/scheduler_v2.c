/* George Kandilas, <AM> */
/* Apostolos Karpetas, 1115507 */

#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAX_LINE_LENGTH 256

#define PROC_NEW 0
#define PROC_RUNNING 2
#define PROC_EXITED 3

#define POLICY_FCFS 0
#define POLICY_BF 1

typedef struct proc_desc {
    struct proc_desc *next;
    char name[MAX_LINE_LENGTH];
    pid_t pid;
    int status;
    int req_cpus;
    int arrival_idx;
    double t_submission;
    double t_start;
    double t_end;
} proc_t;

struct proc_queue {
    proc_t *first;
    proc_t *last;
    long members;
};

static struct proc_queue wait_q;
static struct proc_queue active_q;
static struct proc_queue done_q;

static int policy = POLICY_FCFS;
static int total_cpus = 1;
static int free_cpus = 1;
static int used_cpus = 0;
static double global_t = 0.0;
static double total_slot_secs = 0.0;

static void queue_init(struct proc_queue *q)
{
    q->first = NULL;
    q->last = NULL;
    q->members = 0;
}

static int queue_empty(const struct proc_queue *q)
{
    return q->first == NULL;
}

static void queue_enqueue(struct proc_queue *q, proc_t *proc)
{
    proc->next = NULL;
    if (queue_empty(q)) {
        q->first = q->last = proc;
    } else {
        q->last->next = proc;
        q->last = proc;
    }
    q->members++;
}

static proc_t *queue_dequeue(struct proc_queue *q)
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

static proc_t *queue_remove_by_pid(struct proc_queue *q, pid_t pid)
{
    proc_t *prev = NULL;
    proc_t *cur = q->first;

    while (cur != NULL) {
        if (cur->pid == pid) {
            if (prev == NULL) {
                q->first = cur->next;
            } else {
                prev->next = cur->next;
            }
            if (q->last == cur) {
                q->last = prev;
            }
            cur->next = NULL;
            q->members--;
            return cur;
        }
        prev = cur;
        cur = cur->next;
    }
    return NULL;
}

static double proc_gettime(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (double)tv.tv_sec + (double)tv.tv_usec / 1000000.0;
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

static void start_process(proc_t *proc, int backfilled)
{
    free_cpus -= proc->req_cpus;
    used_cpus += proc->req_cpus;
    proc->t_start = proc_gettime();

    fflush(stdout);
    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        exit(1);
    }
    if (pid == 0) {
        execl(proc->name, proc->name, (char *)NULL);
        perror(proc->name);
        _exit(127);
    }

    proc->pid = pid;
    proc->status = PROC_RUNNING;
    queue_enqueue(&active_q, proc);

    printf("[t=%.2lfs] START%s PID %d (%s, req=%d CPUs) | CPUs used=%d/%d, free=%d\n",
           proc->t_start - global_t,
           backfilled ? " [BF]" : "     ",
           (int)proc->pid, proc->name, proc->req_cpus,
           used_cpus, total_cpus, free_cpus);
}

static void dispatch_fcfs(void)
{
    while (!queue_empty(&wait_q) && wait_q.first->req_cpus <= free_cpus) {
        proc_t *proc = queue_dequeue(&wait_q);
        start_process(proc, 0);
    }

    if (!queue_empty(&wait_q) && free_cpus > 0) {
        printf("[t=%.2lfs] HOL BLOCK: %s needs %d CPUs, only %d/%d free (waiting=%ld)\n",
               proc_gettime() - global_t,
               wait_q.first->name, wait_q.first->req_cpus,
               free_cpus, total_cpus, wait_q.members);
    }
}

static void dispatch_bf(void)
{
    proc_t *prev = NULL;
    proc_t *cur = wait_q.first;
    int skipped_head = 0;

    while (cur != NULL && free_cpus > 0) {
        if (cur->req_cpus <= free_cpus) {
            proc_t *next = cur->next;
            if (prev == NULL) {
                wait_q.first = next;
            } else {
                prev->next = next;
            }
            if (wait_q.last == cur) {
                wait_q.last = prev;
            }
            cur->next = NULL;
            wait_q.members--;

            start_process(cur, skipped_head);
            cur = next;
        } else {
            skipped_head = 1;
            prev = cur;
            cur = cur->next;
        }
    }
}

static void dispatch(void)
{
    if (policy == POLICY_FCFS) {
        dispatch_fcfs();
    } else {
        dispatch_bf();
    }
}

static void handle_child_exit(pid_t pid)
{
    proc_t *proc = queue_remove_by_pid(&active_q, pid);
    if (proc == NULL) {
        fprintf(stderr, "Warning: unknown child PID %d exited\n", (int)pid);
        return;
    }

    proc->t_end = proc_gettime();
    proc->status = PROC_EXITED;

    free_cpus += proc->req_cpus;
    used_cpus -= proc->req_cpus;

    double exec_time = proc->t_end - proc->t_start;
    double turnaround = proc->t_end - proc->t_submission;
    double wait_time = proc->t_start - proc->t_submission;
    if (wait_time < 0.0) {
        wait_time = 0.0;
    }

    total_slot_secs += (double)proc->req_cpus * exec_time;

    printf("[t=%.2lfs] EXIT       PID %d - CMD: %s (req=%d CPUs) | CPUs used=%d/%d, free=%d\n",
           proc->t_end - global_t, (int)proc->pid, proc->name, proc->req_cpus,
           used_cpus, total_cpus, free_cpus);
    printf("\tStart time     = %.2lf secs\n", proc->t_start - global_t);
    printf("\tEnd time       = %.2lf secs\n", proc->t_end - global_t);
    printf("\tTurnaround     = %.2lf secs\n", turnaround);
    printf("\tExecution time = %.2lf secs\n", exec_time);
    printf("\tWaiting time   = %.2lf secs\n", wait_time);

    queue_enqueue(&done_q, proc);
}

static void run_scheduler(void)
{
    printf("Scheduler v2 started: policy=%s, N=%d CPU slots\n",
           policy == POLICY_FCFS ? "FCFS" : "BF", total_cpus);

    dispatch();

    while (!queue_empty(&active_q)) {
        int status = 0;
        pid_t pid;

        do {
            pid = waitpid(-1, &status, 0);
        } while (pid == -1 && errno == EINTR);

        if (pid == -1) {
            if (errno == ECHILD) {
                break;
            }
            perror("waitpid");
            exit(1);
        }

        handle_child_exit(pid);

        /* Reap any additional children that finished at the same time */
        while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
            handle_child_exit(pid);
        }

        dispatch();
    }
}

static void print_summary_and_cleanup(double makespan)
{
    double sum_turnaround = 0.0;
    double sum_wait = 0.0;
    long count = 0;

    printf("\n==================== %s SUMMARY (N=%d CPUs) ====================\n",
           policy == POLICY_FCFS ? "FCFS" : "BF", total_cpus);
    printf("%-18s %8s %4s %8s %8s %10s %8s %8s\n",
           "CMD", "PID", "CPUS", "START", "END", "TURNAROUND", "EXEC", "WAIT");
    printf("------------------------------------------------------------------------------\n");

    proc_t *p;
    while ((p = queue_dequeue(&done_q)) != NULL) {
        double turnaround = p->t_end - p->t_submission;
        double exec_time = p->t_end - p->t_start;
        double wait_time = p->t_start - p->t_submission;
        if (wait_time < 0.0) {
            wait_time = 0.0;
        }
        printf("%-18s %8d %4d %8.2f %8.2f %10.2f %8.2f %8.2f\n",
               p->name, (int)p->pid, p->req_cpus,
               p->t_start - global_t, p->t_end - global_t,
               turnaround, exec_time, wait_time);
        sum_turnaround += turnaround;
        sum_wait += wait_time;
        count++;
        free(p);
    }

    double util = 0.0;
    if (makespan > 0.0 && total_cpus > 0) {
        util = (total_slot_secs / ((double)total_cpus * makespan)) * 100.0;
        if (util > 100.0) {
            util = 100.0;
        }
    }

    if (count > 0) {
        printf("------------------------------------------------------------------------------\n");
        printf("Processes: %ld | Avg Turnaround: %.2lf secs | Avg Wait: %.2lf secs\n",
               count, sum_turnaround / count, sum_wait / count);
    }
    printf("CPU SLOT UTILIZATION: %.2lf%%\n", util);
    printf("WORKLOAD TIME: %.2lf secs\n", makespan);
    printf("scheduler_v2 exits\n");
}

int main(int argc, char **argv)
{
    FILE *input = NULL;
    char line[MAX_LINE_LENGTH];
    int line_no = 0;
    int idx = 0;

    setvbuf(stdout, NULL, _IOLBF, 0);

    if (argc != 4) {
        fprintf(stderr, "Usage: %s <FCFS|BF> <N> <input_filename>\n", argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "FCFS") == 0) {
        policy = POLICY_FCFS;
    } else if (strcmp(argv[1], "BF") == 0) {
        policy = POLICY_BF;
    } else {
        fprintf(stderr, "Error: Unimplemented policy '%s'. Supported policies: FCFS, BF\n", argv[1]);
        return 1;
    }

    if (!parse_positive_int(argv[2], &total_cpus)) {
        fprintf(stderr, "Error: N must be a positive integer\n");
        return 1;
    }
    free_cpus = total_cpus;
    used_cpus = 0;

    input = fopen(argv[3], "r");
    if (input == NULL) {
        fprintf(stderr, "Error: cannot open input file '%s'\n", argv[3]);
        return 1;
    }

    queue_init(&wait_q);
    queue_init(&active_q);
    queue_init(&done_q);

    while (fgets(line, sizeof(line), input) != NULL) {
        char exec_path[MAX_LINE_LENGTH];
        char cpus_tok[64];
        char extra[8];
        int req_cpus = 0;

        line_no++;
        int matched = sscanf(line, "%255s %63s %7s", exec_path, cpus_tok, extra);
        if (matched <= 0) {
            continue; /* skip empty/whitespace-only line */
        }
        if (matched != 2) {
            fprintf(stderr, "Error: invalid format on line %d (expected: <executable_path> <requested_cpus>)\n",
                    line_no);
            fclose(input);
            return 1;
        }
        if (!parse_positive_int(cpus_tok, &req_cpus)) {
            fprintf(stderr, "Error: invalid requested_cpus '%s' on line %d (must be a positive integer)\n",
                    cpus_tok, line_no);
            fclose(input);
            return 1;
        }
        if (req_cpus > total_cpus) {
            fprintf(stderr, "Error: line %d (%s) requests %d CPUs, which exceeds available N=%d\n",
                    line_no, exec_path, req_cpus, total_cpus);
            fclose(input);
            return 1;
        }

        proc_t *proc = malloc(sizeof(proc_t));
        if (proc == NULL) {
            fprintf(stderr, "Error: malloc failed\n");
            fclose(input);
            return 1;
        }
        memset(proc, 0, sizeof(proc_t));
        strncpy(proc->name, exec_path, sizeof(proc->name) - 1);
        proc->pid = -1;
        proc->status = PROC_NEW;
        proc->req_cpus = req_cpus;
        proc->arrival_idx = ++idx;
        queue_enqueue(&wait_q, proc);
    }
    fclose(input);

    if (queue_empty(&wait_q)) {
        fprintf(stderr, "Warning: input file contains no processes.\n");
        return 0;
    }

    global_t = proc_gettime();
    for (proc_t *p = wait_q.first; p != NULL; p = p->next) {
        p->t_submission = global_t;
    }

    run_scheduler();

    double makespan = proc_gettime() - global_t;
    print_summary_and_cleanup(makespan);
    return 0;
}
