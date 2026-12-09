/*
##################################
# Apostolos Karpetas, 1115507
##################################
*/
/*
 * Operating Systems 2026-2027, 1st project, exercise 2
 * EV charging station with M ports. Every vehicle is a process (fork).
 * The processes share one struct (mmap MAP_SHARED) that holds the two
 * semaphores, the port table and the counters.
 *
 * Compile: gcc -Wall -Wextra -pthread -o charging_station charging_station.c
 * Run:     ./charging_station [M N]     (M ports, N vehicles, default 3 8)
 */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/wait.h>

#define MAX_PORTS 64

typedef struct {
    sem_t free_slots;           /* how many ports are free, starts at M */
    sem_t mutex;                /* protects the fields below, starts at 1 */
    int occupied[MAX_PORTS];    /* occupied[k] = 1 while port k is in use */
    int total_charges;          /* charges completed so far */
    int active_vehicles;        /* vehicles charging right now */
} station_t;

static station_t *st;   /* the shared memory */
static int M;           /* number of ports */

/* down: take one unit, wait if there is none */
static void down(sem_t *s)
{
    int rc;

    do {
        rc = sem_wait(s);
    } while (rc == -1 && errno == EINTR);
    if (rc == -1) {
        perror("sem_wait");
        exit(1);
    }
}

/* up: give one unit back, this wakes one process that waits on s */
static void up(sem_t *s)
{
    if (sem_post(s) == -1) {
        perror("sem_post");
        exit(1);
    }
}

/* prints the rest of an event line: port table and counters.
   Call it only with the mutex held. */
static void print_state(void)
{
    int i;

    printf(" | θύρες [");
    for (i = 0; i < M; i++)
        printf(i == 0 ? "%d" : " %d", st->occupied[i]);
    printf("] ενεργά %d φορτίσεις %d\n", st->active_vehicles, st->total_charges);
}

/* the code of one vehicle (child process) */
static void vehicle(int id, int charge_time)
{
    int i, k = -1;

    printf("Όχημα %2d (pid %d): έφτασε στον σταθμό\n", id, getpid());

    /* is there a free port? if not, block until some vehicle leaves */
    if (sem_trywait(&st->free_slots) == -1) {
        if (errno != EAGAIN && errno != EINTR) {
            perror("sem_trywait");
            exit(1);
        }
        printf("Όχημα %2d: όλες οι θύρες είναι κατειλημμένες, περιμένει\n", id);
        down(&st->free_slots);
    }

    /* a port is free for sure now, find which one and take it */
    down(&st->mutex);
    for (i = 0; i < M; i++) {
        if (st->occupied[i] == 0) {
            k = i;
            break;
        }
    }
    if (k == -1) {      /* cannot happen while free_slots is correct */
        fprintf(stderr, "Όχημα %d: δεν βρέθηκε ελεύθερη θύρα\n", id);
        up(&st->mutex);
        up(&st->free_slots);
        exit(1);
    }
    st->occupied[k] = 1;
    st->active_vehicles++;
    printf("Όχημα %2d: ξεκινά φόρτιση στη θύρα %d (%d s)", id, k, charge_time);
    print_state();
    up(&st->mutex);

    /* charging, outside the critical section so the others are not blocked */
    sleep(charge_time);

    /* done and paid: free the port and record the charge */
    down(&st->mutex);
    st->occupied[k] = 0;
    st->active_vehicles--;
    st->total_charges++;
    printf("Όχημα %2d: τέλος και πληρωμή, αφήνει τη θύρα %d", id, k);
    print_state();
    up(&st->mutex);

    /* one more free port, wakes one waiting vehicle if there is any */
    up(&st->free_slots);
}

int main(int argc, char *argv[])
{
    int n = 8;          /* number of vehicles */
    int i, created = 0, failed = 0, status, charge_time;
    pid_t pid;

    M = 3;
    if (argc == 3) {
        M = atoi(argv[1]);
        n = atoi(argv[2]);
    } else if (argc != 1) {
        fprintf(stderr, "Χρήση: %s [M N]   (M θύρες, N οχήματα)\n", argv[0]);
        return 1;
    }
    if (M < 1 || M > MAX_PORTS || n < 1) {
        fprintf(stderr, "Σφάλμα: πρέπει 1 <= M <= %d και N >= 1\n", MAX_PORTS);
        return 1;
    }

    /* line buffering: a line is written when it is complete, in one piece,
       and fork() never copies half written output into the children */
    setvbuf(stdout, NULL, _IOLBF, 0);

    /* shared memory: the mapping stays common after fork() */
    st = mmap(NULL, sizeof(station_t), PROT_READ | PROT_WRITE,
              MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (st == MAP_FAILED) {
        perror("mmap");
        return 1;
    }

    /* second argument 1 = the semaphore is shared between processes */
    if (sem_init(&st->free_slots, 1, M) == -1 || sem_init(&st->mutex, 1, 1) == -1) {
        perror("sem_init");
        return 1;
    }
    for (i = 0; i < M; i++)
        st->occupied[i] = 0;
    st->total_charges = 0;
    st->active_vehicles = 0;

    printf("Σταθμός φόρτισης: %d θύρες, %d οχήματα\n", M, n);

    srand(time(NULL));
    for (i = 1; i <= n; i++) {
        charge_time = 2 + rand() % 4;       /* 2 to 5 seconds */
        pid = fork();
        if (pid == -1) {
            perror("fork");
            break;
        }
        if (pid == 0) {                     /* child = vehicle i */
            vehicle(i, charge_time);
            exit(0);
        }
        created++;
        sleep(rand() % 2);                  /* next vehicle comes in 0 or 1 s */
    }

    /* the parent waits for all the vehicles */
    for (i = 0; i < created; i++) {
        if (wait(&status) == -1) {
            perror("wait");
            break;
        }
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
            failed++;
    }

    printf("\nΤέλος. Οχήματα: %d, ολοκληρωμένες φορτίσεις: %d, ενεργά οχήματα: %d\n",
           created, st->total_charges, st->active_vehicles);
    if (failed > 0)
        printf("%d οχήματα τερμάτισαν με σφάλμα\n", failed);

    sem_destroy(&st->free_slots);
    sem_destroy(&st->mutex);
    munmap(st, sizeof(station_t));
    return 0;
}
