# Λειτουργικά Συστήματα – Project 1 (2026–2027)

Μέλη: Kandilas Georgios (1115510), Karpetas Apostolos (1115507), Mastorea Maria-Varvara (1119116).

## Άσκηση 1
```bash
cd 1_shell
bash books.sh
```
Το books.csv είναι το αρχικό αρχείο των 1000 εγγραφών. Για την προβολή χρησιμοποιείται column αν υπάρχει, διαφορετικά awk· ο pager είναι less ή more.

## Άσκηση 2
```bash
cd 2_semaphores
make
./charging_station 3 8
./charging_station 1 4
./charging_station 5 2
make clean
```
Χρησιμοποιούνται fork, mmap και σημαφόροι POSIX, όχι νήματα.

Η θεωρητική Άσκηση 3 περιλαμβάνεται στο PDF της αναφοράς. Η τεκμηρίωση δοκιμών παρέχεται σε ξεχωριστό αρχείο.

Προέλευση: τα αρχικά αρχεία που παραδόθηκαν για έλεγχο από την ομάδα· οι αλλαγές και οι εκτελέσεις περιγράφονται στην αναφορά.
