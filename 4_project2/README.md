# Λειτουργικά Συστήματα, Project 2 (CEID, 2026-27)

2η εργαστηριακή άσκηση: **Επέκταση Χρονοπρογραμματιστή Διεργασιών** (`scheduler_v1` για MLFQ και `scheduler_v2` για FCFS & Backfilling με λογική δέσμευση CPU slots).

## Δομή φακέλων

| Φάκελος / Αρχείο | Περιγραφή |
|---|---|
| `work/` | Βοηθητικές εφαρμογές `work1`–`work7` (`work.c`, `Makefile`) |
| `scheduler/scheduler_v0.c` | Αρχικός κώδικας (FCFS, RR) |
| `scheduler/scheduler_v1.c` | **Φάση 1:** Multilevel Feedback Queue (`Q0=q`, `Q1=2q`, `Q2=4q`) |
| `scheduler/scheduler_v2.c` | **Φάση 2:** Λογική δέσμευση `N` CPU slots (`FCFS` και greedy `BF`) |
| `scheduler/Makefile` | Μεταγλωττίζει `scheduler_v0`, `scheduler_v1`, `scheduler_v2` |
| `scheduler/mlfq_mixed.txt` | Μικτό φορτίο (μικρές & μεγάλες διεργασίες) για Φάση 1 |
| `scheduler/workload.txt` | Ενδεικτικό φορτίο Φάσης 2 (από εκφώνηση §3.4) |
| `scheduler/hol_blocking.txt` | Σενάριο head-of-line blocking (FCFS vs BF) |
| `scheduler/invalid_exceed.txt`, `invalid_zero.txt` | Οριακές περιπτώσεις ελέγχου σφαλμάτων (`requested_cpus > N`, `<= 0`) |
| `scheduler/run_v1.sh`, `scheduler/run_v2.sh` | Scripts αυτοματοποιημένων δοκιμών και πειραμάτων |

## Μεταγλώττιση (Linux)

```bash
cd work && make
cd ../scheduler && make
```

Για καθαρισμό εκτελέσιμων πριν τη δημιουργία του zip υποβολής:

```bash
cd work && make clean
cd ../scheduler && make clean
```

## Εκτέλεση

### Φάση 1: MLFQ
```bash
cd scheduler
./scheduler_v1 MLFQ 1000 homogeneous.txt
./scheduler_v1 MLFQ 2000 reverse.txt
./scheduler_v1 MLFQ 500 mlfq_mixed.txt
./run_v1.sh
```

### Φάση 2: FCFS & Backfilling
```bash
cd scheduler
./scheduler_v2 FCFS 4 workload.txt
./scheduler_v2 BF 4 workload.txt
./scheduler_v2 FCFS 4 hol_blocking.txt
./scheduler_v2 BF 4 hol_blocking.txt
./run_v2.sh
```

## Πριν την υποβολή στο eClass
1. Συμπληρώστε τον ΑΜ του George Kandilas στα σχόλια στην κορυφή των `scheduler/scheduler_v1.c` και `scheduler/scheduler_v2.c` (`/* George Kandilas, <AM> */`).
2. Ελέγξτε ότι δεν υπάρχουν εκτελέσιμα μέσα στο zip (`make clean` σε `work/` και `scheduler/`).
3. Υποβάλετε από το ίδιο μέλος της ομάδας που παρέδωσε το Project 1 (αναφορά PDF + κώδικας zip).
