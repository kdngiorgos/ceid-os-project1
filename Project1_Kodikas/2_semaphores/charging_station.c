/*
##################################
# Kandilas Georgios, 1115510
# Karpetas Apostolos, 1115507
# Mastorea Maria-Varvara, 1119116
##################################
*/
/*
 * Λειτουργικά Συστήματα 2026-2027, 1η εργαστηριακή άσκηση, άσκηση 2
 * Σταθμός φόρτισης ηλεκτρικών οχημάτων με M θύρες. Κάθε όχημα είναι
 * μια διεργασία (fork). Οι διεργασίες μοιράζονται μία δομή (mmap MAP_SHARED)
 * με τους δύο σημαφόρους, τον πίνακα θυρών και τους μετρητές.
 *
 * Μεταγλώττιση: gcc -Wall -Wextra -pthread -o charging_station charging_station.c
 * Εκτέλεση:     ./charging_station [M N]   (M θύρες, N οχήματα, προεπιλογή 3 8)
 */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <limits.h>
#include <time.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/wait.h>

#define MAX_PORTS 64

typedef struct {
    sem_t free_slots;           /* πόσες θύρες είναι ελεύθερες, ξεκινά από M */
    sem_t mutex;                /* προστατεύει τα παρακάτω πεδία, ξεκινά από 1 */
    int occupied[MAX_PORTS];    /* occupied[k] = 1 όσο η θύρα k είναι σε χρήση */
    int total_charges;          /* φορτίσεις που έχουν ολοκληρωθεί */
    int active_vehicles;        /* οχήματα που φορτίζουν τώρα */
} station_t;

static station_t *st;   /* η κοινόχρηστη μνήμη */
static int M;           /* πλήθος θυρών */

static int positive_int(const char *arg, int max, int *out)
{
    char *end;
    long value;
    errno = 0;
    value = strtol(arg, &end, 10);
    if (errno || end == arg || *end != '\0' || value < 1 || value > max)
        return 0;
    *out = (int)value;
    return 1;
}

/* down: παίρνει μία μονάδα, περιμένει αν δεν υπάρχει καμία */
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

/* up: επιστρέφει μία μονάδα, ξυπνά μία διεργασία που περιμένει στον s */
static void up(sem_t *s)
{
    if (sem_post(s) == -1) {
        perror("sem_post");
        exit(1);
    }
}

/* τυπώνει το υπόλοιπο μιας γραμμής γεγονότος: πίνακα θυρών και μετρητές.
   Καλείται μόνο όταν κρατάμε το mutex. */
static void print_state(void)
{
    int i;

    printf(" | θύρες [");
    for (i = 0; i < M; i++)
        printf(i == 0 ? "%d" : " %d", st->occupied[i]);
    printf("] ενεργά %d φορτίσεις %d\n", st->active_vehicles, st->total_charges);
}

/* ο κώδικας ενός οχήματος (διεργασία παιδί) */
static void vehicle(int id, int charge_time)
{
    int i, k = -1;

    printf("Όχημα %2d (pid %d): έφτασε στον σταθμό\n", id, getpid());

    /* υπάρχει ελεύθερη θύρα; αν όχι, μπλοκάρει μέχρι να φύγει κάποιο όχημα */
    if (sem_trywait(&st->free_slots) == -1) {
        if (errno != EAGAIN && errno != EINTR) {
            perror("sem_trywait");
            exit(1);
        }
        printf("Όχημα %2d: όλες οι θύρες είναι κατειλημμένες, περιμένει\n", id);
        down(&st->free_slots);
    }

    /* τώρα σίγουρα υπάρχει ελεύθερη θύρα: βρίσκουμε ποια και την πιάνουμε */
    down(&st->mutex);
    for (i = 0; i < M; i++) {
        if (st->occupied[i] == 0) {
            k = i;
            break;
        }
    }
    if (k == -1) {      /* δεν μπορεί να συμβεί όσο ο free_slots είναι σωστός */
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

    /* φόρτιση, έξω από την κρίσιμη περιοχή ώστε να μη μπλοκάρονται οι άλλοι */
    sleep(charge_time);

    /* τέλος και πληρωμή: ελευθερώνουμε τη θύρα και καταγράφουμε τη φόρτιση */
    down(&st->mutex);
    st->occupied[k] = 0;
    st->active_vehicles--;
    st->total_charges++;
    printf("Όχημα %2d: τέλος και πληρωμή, αφήνει τη θύρα %d", id, k);
    print_state();
    up(&st->mutex);

    /* μία ελεύθερη θύρα ακόμα, ξυπνά ένα όχημα που περιμένει, αν υπάρχει */
    up(&st->free_slots);
}

int main(int argc, char *argv[])
{
    int n = 8;          /* πλήθος οχημάτων */
    int i, created = 0, failed = 0, status, charge_time;
    pid_t pid;

    M = 3;
    if (argc == 3) {
        if (!positive_int(argv[1], MAX_PORTS, &M) ||
            !positive_int(argv[2], INT_MAX - 1, &n)) {
            fprintf(stderr, "Σφάλμα: πρέπει 1 <= M <= %d και N >= 1 (ακέραιοι)\n", MAX_PORTS);
            return 1;
        }
    } else if (argc != 1) {
        fprintf(stderr, "Χρήση: %s [M N]   (M θύρες, N οχήματα)\n", argv[0]);
        return 1;
    }
    if (M < 1 || M > MAX_PORTS || n < 1) {
        fprintf(stderr, "Σφάλμα: πρέπει 1 <= M <= %d και N >= 1\n", MAX_PORTS);
        return 1;
    }

    /* line buffering: μια γραμμή γράφεται όταν ολοκληρωθεί, ολόκληρη μαζί,
       και η fork() δεν αντιγράφει ποτέ μισογραμμένη έξοδο στα παιδιά */
    setvbuf(stdout, NULL, _IOLBF, 0);

    /* κοινόχρηστη μνήμη: η απεικόνιση μένει κοινή μετά τη fork() */
    st = mmap(NULL, sizeof(station_t), PROT_READ | PROT_WRITE,
              MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (st == MAP_FAILED) {
        perror("mmap");
        return 1;
    }

    /* δεύτερο όρισμα 1 = ο σημαφόρος είναι κοινός μεταξύ διεργασιών */
    if (sem_init(&st->free_slots, 1, M) == -1) {
        perror("sem_init free_slots");
        munmap(st, sizeof(station_t));
        return 1;
    }
    if (sem_init(&st->mutex, 1, 1) == -1) {
        perror("sem_init mutex");
        sem_destroy(&st->free_slots);
        munmap(st, sizeof(station_t));
        return 1;
    }
    for (i = 0; i < M; i++)
        st->occupied[i] = 0;
    st->total_charges = 0;
    st->active_vehicles = 0;

    printf("Σταθμός φόρτισης: %d θύρες, %d οχήματα\n", M, n);

    srand(time(NULL));
    for (i = 1; i <= n; i++) {
        charge_time = 2 + rand() % 4;       /* 2 έως 5 δευτερόλεπτα */
        pid = fork();
        if (pid == -1) {
            perror("fork");
            break;
        }
        if (pid == 0) {                     /* παιδί = όχημα i */
            vehicle(i, charge_time);
            exit(0);
        }
        created++;
        sleep(rand() % 2);                  /* το επόμενο όχημα έρχεται σε 0 ή 1 s */
    }

    /* ο γονέας περιμένει όλα τα οχήματα */
    for (i = 0; i < created; i++) {
        do {
            pid = wait(&status);
        } while (pid == -1 && errno == EINTR);
        if (pid == -1) {
            perror("wait");
            failed++;
            break;
        }
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
            failed++;
    }

    printf("\nΤέλος. Οχήματα: %d, ολοκληρωμένες φορτίσεις: %d, ενεργά οχήματα: %d\n",
           created, st->total_charges, st->active_vehicles);
    if (failed > 0)
        printf("%d οχήματα τερμάτισαν με σφάλμα\n", failed);

    int ok = created == n && failed == 0 &&
             st->total_charges == n && st->active_vehicles == 0;
    sem_destroy(&st->free_slots);
    sem_destroy(&st->mutex);
    munmap(st, sizeof(station_t));
    return ok ? 0 : 1;
}
