# OS Project 1 (1η Εργαστηριακή Άσκηση 2026-27): everything you need to know

*Based on `eclass/Πρώτη Εργαστηριακή Άσκηση 2026-27/Project_1-OS-2026-2027.pdf`, the tutorials Φ03 to Φ06 and the lecture slides `ipc_27_10.pdf`. Everything in this folder was run and tested on this machine on 7/12/2026 (bash 5.3, GNU awk 5.4, gcc).*

---

## 0. At a glance

| | |
|---|---|
| Weight | 25% of the course grade (exam 50%, Project 1 25%, Project 2 25%). Only the exam has a minimum (>= 5). |
| Team | Up to 4 people. Project 2 asks for the same team and the same person submitting. |
| Deadline | The day of the written exam of the course, 23:59. **The date is not announced yet.** You can submit as many times as you want, the last one counts. |
| Where | eclass, Εργασίες: report in «1ο project 2026-2027, Αναφορά Ομάδων», code in «1ο project 2026-2027, Κώδικας Ομάδων». Email is ignored. |
| Deliverables | 1) report in PDF, 2) code in a zip. |

The three exercises:

| # | Topic | Points | What you hand in | File here |
|---|---|---|---|---|
| 1 | Bash script: book catalog with a 6-option menu, using awk and sed | 40 | code + description and screenshots in the report | `1_shell/books.sh` |
| 2 | C program: EV charging station with processes, shared memory, semaphores | 30 | code + description and screenshots in the report | `2_semaphores/charging_station.c` |
| 3 | Scheduling on paper: Round Robin and preemptive priority, then a comparison | 30 | only text in the report | `3_scheduling/askisi3_lysi.md` |

### What is done and what is not

Done and tested: the code of exercises 1 and 2, the full solution of exercise 3 (in Greek, ready to move into the report).

**Still to do (yours):**
1. **Team.** Both code files have only your name in the header. Add your teammates in the same format, one per line: `# Name Surname, AM`.
2. **The report PDF** (section 4 says exactly what it must contain). It needs **screenshots from your own runs** (section 4.2 lists which).
3. Zip and submit (section 5).

### Read this once: the copying rule

The assignment says copying gives zero plus one more point off the final grade, that the check is automatic, and that outside help counts as copying (the Project 2 text names ChatGPT and Stack Overflow explicitly). It also says that anything you don't cite is taken as your own work. Last year only selected teams were examined orally, picked by Turnitin overlap. So how you use this material is your decision, and the safe way is to understand every line well enough to explain and change it yourself. Section 6 has the questions an examiner would ask.

---

## 1. Exercise 1: the book catalog (`1_shell/books.sh`)

### 1.1 What is asked

A bash program with this menu:

```
[1] Φόρτωση καταλόγου βιβλίων            ask for a path, Enter = books.csv
[2] Αναζήτηση & προβολή βιβλίου με ISBN  find with awk, print nicely, message if missing
[3] Τροποποίηση πεδίου βιβλίου           ISBN, field (number or name), new value; awk and sed; show old and new
[4] Σελιδοποιημένη προβολή καταλόγου     columns with column and/or awk, piped to less or more
[5] Αποθήκευση καταλόγου σε αρχείο       ask for a path, default books.csv, ask before overwriting
[6] Έξοδος                               delete the temp files, stop safely
```

The file has one record per line, 7 fields separated by `;`, no header line:

```
ISBN;Τίτλος;Συγγραφέας;Έτος;Κατηγορία;Διαθεσιμότητα;Τιμή
978-1-0000-0001-6;Crimson Horizon;Julian Bauer;1978;Science Fiction;Borrowed;47.06
```

The given `books.csv` has 1000 records, all with 7 fields, no duplicate ISBN. Availability is always `Available`, `Borrowed` or `Reserved`.

Hard requirements:
- one function per operation, with these exact names: `load_catalog`, `show_book`, `update_book`, `view_catalog`, `save_catalog`, `cleanup_and_exit`
- awk and sed for searching, extracting fields and replacing values
- only fields 2 to 7 can change, and a value can't contain `;`
- ISBN must be unique in the catalog
- input checks and error handling: missing file, invalid ISBN, record not found, invalid field choice, failure to create or write temp files

Note: the sentence about overwriting an existing file is printed under [6] in the PDF, but it only makes sense for [5] (saving), so that is where it is implemented.

### 1.2 How to run it

```bash
cd 1_shell
chmod +x books.sh      # once
./books.sh             # or: bash books.sh
```

A copy of `books.csv` is in the same folder, because the default path is relative to where you run the script from.

### 1.3 The main idea: a working copy in a temp file

The script never edits your file directly. That is why the menu has separate "load" and "save" options.

```
books.csv --[1] load--> CATALOG (temp file) --[5] save--> any file
                           ^   |
                 [3] edit  |   |  [2] search, [4] view
                           +---+
                 TMPFILE = second temp file used as a staging area
```

- `CATALOG` is the "current state of the catalog". Options 2, 3, 4 and 5 all work on it.
- `TMPFILE` is where a new version is written first. Only if everything went well it is copied over `CATALOG`. So a failed load or a failed edit never damages the catalog you already have.
- Both are created at start with `mktemp`, which makes an empty file with a unique name like `/tmp/books_catalog.Ab3xQ9` and permissions only for you. If `mktemp` fails the script stops with an error (this is the "failure to create temp files" case).
- `LOADED` is 0 until a load succeeds. Options 2 to 5 call `check_loaded` first and refuse to run without a catalog.

### 1.4 Function by function

**`cleanup_and_exit [code]`** deletes the two temp files, prints a message and exits. It runs in three cases: option 6, end of input (Ctrl+D), and through `trap` when the script gets Ctrl+C (INT), `kill` (TERM) or the terminal closes (HUP). That is what "safe termination" means here: no matter how the script ends, nothing is left in `/tmp`.

**`valid_isbn`** accepts groups of digits separated by single dashes, with 10 or 13 digits in total.
- `${1//-/}` is the argument with every `-` removed, `${#digits}` is its length.
- `[[ "$1" =~ ^[0-9]+(-[0-9]+)*$ ]]` is a regex match: digits, then zero or more times "dash and digits".
- It does not check the ISBN check digit. That was on purpose: a test file with made-up ISBNs would otherwise be unsearchable.

**`load_catalog`**, in order:
1. `read -r -p "..." file`. `-p` prints the prompt, `-r` keeps backslashes as they are. Empty answer means `books.csv`. A leading `~` is replaced by `$HOME` (bash does not expand `~` inside a variable).
2. Three file tests, each with its own message: `-e` exists, `-f` is a regular file (not a directory), `-r` is readable.
3. `sed -e 's/\r$//' -e '/^[[:space:]]*$/d' "$file" > "$TMPFILE"` copies the file into the staging file. The first command removes a carriage return at the end of each line (files saved on Windows end lines with `\r\n`, and the `\r` would stick to the price). The second deletes empty lines.
4. `[ ! -s "$TMPFILE" ]`: `-s` is true when a file has size above zero, so this catches an empty file.
5. Format check: `awk -F';' 'NF != 7 || $1 == "" { print NR; exit }'`. `-F';'` sets the field separator, `NF` is the number of fields on the current line, `NR` the line number. It prints the number of the first bad record and stops. If anything was printed, the file is rejected.
6. Duplicate check: `awk -F';' 'seen[$1]++ == 1 { print $1 }'`. `seen` is an array indexed by ISBN. `seen[$1]++` gives the old count and then adds one. It equals 1 exactly on the second appearance, so every duplicated ISBN is printed once. If there are any, the file is rejected. Since field 1 can never be edited afterwards, the catalog stays unique for the whole session.
7. Only now `cp "$TMPFILE" "$CATALOG"` and `LOADED=1`. The record count comes from `awk 'END { print NR }'`.

**`show_book`** reads and validates the ISBN, then:

```bash
awk -F';' -v isbn="$isbn" '
    $1 == (isbn "") { print ...; found = 1; exit }
    END { exit !found }' "$CATALOG"
```

- `-v isbn="$isbn"` passes a shell variable into awk. Never paste `$isbn` inside the awk program text.
- `$1 == (isbn "")`: gluing an empty string to `isbn` forces a text comparison. Without it awk may compare two things that look like numbers as numbers, and then `0306406152` equals `306406152`.
- `exit` inside the rule stops reading at the first match, but `END` still runs. `exit !found` makes awk's exit status 0 when found and 1 when not. The shell then checks `$?` to print "Δεν βρέθηκε βιβλίο".
- The labels are padded by hand instead of `printf "%-15s"`. Reason: some awk versions (mawk, the default on Ubuntu) count bytes, and Greek letters are 2 bytes each, so the columns would not line up.

**`update_book`** is the one that uses both tools. Steps:
1. Read and validate the ISBN. `awk ... '$1 == (isbn "") { print NR; exit }'` gives the **line number** of the record, empty if it does not exist.
2. Ask for the field. `case "${choice,,}" in` lowercases the answer (`,,`) and matches either the number or the name in Greek (with or without accent) or English. Answering `1` or `isbn` gives its own message, anything else is "invalid field choice".
3. `awk -F';' -v n="$line" -v f="$field" 'NR == n { print $f }'` extracts the old value. `$f` means "the field whose number is in f".
4. Read the new value and check it: not empty, no `;`, and for some fields a format check: year is 1 to 4 digits, availability is one of the three words that appear in the data, price is a number with up to 2 decimals and a dot. If it equals the old value, nothing is changed.
5. awk builds the new record: `NR == n { $f = ENVIRON["NEWVAL"]; print }` with `-v OFS=';'`. Assigning to a field makes awk rebuild the line using `OFS`, so it must be `;` too. The value travels through the environment (`NEWVAL="$new" awk ...`) and not through `-v`, because `-v` interprets backslash sequences (a title containing `\n` would get a real newline).
6. sed swaps the line: `sed "${line}s|.*|${escaped}|" "$CATALOG" > "$TMPFILE"`. `${line}` in front makes the command apply only to that line number, and `s|.*|new|` replaces the whole line. The delimiter is `|` so that `/` in a title is harmless.
7. Before that, `escaped=$(printf '%s\n' "$newrec" | sed 's/[\\&|]/\\&/g')` puts a backslash in front of the three characters that are special in the replacement part: `\`, `&` (means "the whole match") and the delimiter `|`. Without this, a title like `Tom & Jerry` would come out as `Tom <the old line> Jerry`.
8. Copy the staging file over `CATALOG` and print field name, old value, new value.

**`view_catalog`**

```bash
awk -F';' -v OFS=';' -v header="$HEADER" '
    BEGIN { print "Α/Α", header }
    { for (i = 1; i <= NF; i++) if ($i == "") $i = "-"; print NR, $0 }' "$CATALOG" |
    column -t -s ';' | $pager
```

- awk adds a header line and a row number, and replaces empty fields with `-` (old versions of `column` merge two separators in a row and shift the columns).
- `column -t -s ';'` makes a table: it measures the widest value of each column and pads the rest. It handles Greek correctly.
- The pager is `less -S` if `less` exists, else `more`. In both, **Space** goes to the next screen. `-S` cuts long lines instead of wrapping them (the table is about 130 characters wide), with the arrow keys you scroll sideways, `q` quits.

**`save_catalog`** asks for a path (default `books.csv`), refuses a directory, asks `y/n` if the file exists, then `cat "$CATALOG" 2> /dev/null > "$file"`. `cat` with redirection is used instead of `cp` so that the new file gets normal permissions (the temp file is readable only by you, and `cp` would copy that). `2> /dev/null` is written first so that it also hides bash's own message when the path can't be opened, and the script prints its Greek message instead.

**Main program**: set the `trap`, create the temp files, then `while true` prints the menu, reads the choice and dispatches with `case`. If `read` fails (end of input) the script exits through the cleanup instead of looping forever.

### 1.5 Which message covers which required error

| Required case | Where | What you see |
|---|---|---|
| file does not exist | load | `Σφάλμα: το αρχείο '...' δεν υπάρχει.` |
| not a file / no read permission / empty | load | separate messages |
| wrong record format | load | `Σφάλμα: η εγγραφή N δεν έχει τη μορφή ...` |
| duplicate ISBN | load | `Σφάλμα: το αρχείο έχει διπλότυπα ISBN:` + the first 5 |
| invalid ISBN | search, edit | `Σφάλμα: μη έγκυρο ISBN ...` |
| record does not exist | search, edit | `Δεν βρέθηκε βιβλίο με ISBN ...` |
| invalid field choice | edit | `Σφάλμα: μη έγκυρη επιλογή πεδίου.` (and a separate one for field 1) |
| `;` in a value, empty value, bad year / availability / price | edit | separate messages |
| temp file creation or write failure | start, load, edit | `Σφάλμα: αποτυχία δημιουργίας / εγγραφής ...` |
| option before loading | 2 to 5 | `Δεν έχει φορτωθεί κατάλογος. Επιλέξτε πρώτα το [1].` |
| target exists | save | asks `Αντικατάσταση; (y/n)` |
| can't write target | save | `Σφάλμα: αποτυχία εγγραφής στο '...'` |

### 1.6 Decisions and alternatives (the report asks for these)

| Decision | Alternative | Why this one |
|---|---|---|
| Working copy in a temp file | Keep records in a bash array, or edit `books.csv` in place | A file lets awk, sed and column work directly, and the original is untouched until you save. An array of 1000 lines would mean loops in bash for everything. |
| awk builds the record, sed replaces the line | Only awk (one command can do the whole edit), or only sed with `s/[^;]*/new/N` | The assignment wants both tools. awk is the natural one for fields, sed for replacing a line. The sed-only version breaks on empty fields. |
| Reject a file with duplicate ISBNs | Load it and keep the first | The assignment says ISBNs must be unique. Rejecting is simple and nothing is lost silently. |
| Reject the whole file on a bad line | Skip bad lines | Skipping would drop them at the next save. |
| `sed ... > TMPFILE` then copy | `sed -i` | `-i` is a GNU extension, and with the staging file a failure leaves the catalog as it was. |
| No "unsaved changes" question on exit | Ask before exiting | Not asked for, and the assignment says to add nothing. Easy to add if you want it. |

### 1.7 What was tested

All of these were run: every option before loading, load of the default file (1000 records), missing file, directory, unreadable file, empty file, 3-field file, file with duplicates, CRLF file with empty lines and no final newline, Greek text in values, search hit and miss, invalid ISBNs, every field by number and by name, every validation error, values containing `& | \ / " $ *`, save to a new file, refuse and accept overwrite, save into a missing folder, end of input in the middle of a prompt, Ctrl+C at the menu, SIGTERM, and paging with Space and q inside a real terminal. After editing two records, `diff` between the original and the saved file showed exactly those two lines. No temp files were left in `/tmp` in any case.

Known behaviour: if you press Ctrl+C while `less` is open, `less` keeps running. When you quit it with `q` the script exits and cleans up.

---

## 2. Exercise 2: the charging station (`2_semaphores/charging_station.c`)

### 2.1 What is asked

A station has M charging ports numbered 0 to M-1. Every vehicle is a **separate process created with `fork()`**. Parent and children use **shared memory and semaphores**. A vehicle:

1. checks if a port is free; if all M are taken it **blocks on a semaphore** until one is released
2. takes a free port k, marks it occupied in the shared memory, charges, updates the station statistics
3. when done and paid, releases port k, wakes one waiting vehicle, records the completed charge

In C with POSIX semaphores, **no pthread threads**. The hint gives the design: `sem_t` inside `MAP_SHARED` memory, a semaphore `free_slots` starting at M, a semaphore `mutex` starting at 1 that protects the table `occupied[M]` and the counters `total_charges` and `active_vehicles`. These exact names are used in the code.

The hint says to use semaphores "instead of the arithmetic check E - L <= N and a queue". My reading: E and L are counters of vehicles that entered and left, so E - L is how many are inside, and the alternative would be to compare that with the capacity yourself and keep your own waiting queue. A counting semaphore does both jobs: its value is the number of free ports, and the kernel keeps the queue of blocked processes.

### 2.2 How to run it

```bash
cd 2_semaphores
make                      # gcc -Wall -Wextra -pthread -o charging_station charging_station.c
./charging_station        # default: 3 ports, 8 vehicles
./charging_station 2 6    # M = 2 ports, N = 6 vehicles
make clean                # delete the executable (the zip must not contain it)
```

`-pthread` does **not** mean threads are used. The `sem_*` functions live in the pthread library on older systems, and the lecture slides compile with the same flag. The program never calls `pthread_create`.

Timing is random: a vehicle charges for 2 to 5 seconds and the next one arrives 0 or 1 second later, so vehicles arrive faster than they leave and a queue forms.

### 2.3 The four ideas you must be able to explain

**1. After `fork()` nothing is shared by default.** The child gets a copy of the parent's memory. If `occupied[]` were a normal global array, each vehicle would mark its own private copy and nobody else would see it. The same goes for a normal `sem_t` variable.

**2. `mmap` with `MAP_SHARED | MAP_ANONYMOUS` makes memory that stays common after `fork()`.** `MAP_ANONYMOUS` means "not backed by a file", `MAP_SHARED` means "writes are visible to every process that has this mapping". The mapping is created before the forks, so every child inherits the same physical memory. The whole station is one struct inside it:

```c
typedef struct {
    sem_t free_slots;           /* how many ports are free, starts at M */
    sem_t mutex;                /* protects the fields below, starts at 1 */
    int occupied[MAX_PORTS];    /* occupied[k] = 1 while port k is in use */
    int total_charges;          /* charges completed so far */
    int active_vehicles;        /* vehicles charging right now */
} station_t;
```

**3. A semaphore is a counter with two atomic operations.** `sem_wait` (down, P): if the value is above 0, subtract 1 and continue; if it is 0, the process sleeps. `sem_post` (up, V): add 1, and if someone sleeps on it, wake one. "Atomic" means the check and the change can't be interrupted in between. `sem_init(&s, 1, value)`: the middle argument 1 means "shared between processes" (0 would be for threads of one process), and it only works if the `sem_t` itself is in shared memory.

**4. Two semaphores with two different jobs.**
- `free_slots` is a **counting** semaphore: its value is always the number of free ports. It answers "is there room?" and holds the queue of waiting vehicles.
- `mutex` is a **binary** semaphore (0 or 1): only one process at a time may read or change the table and the counters. `free_slots` says that *some* port is free, but not *which*. Without `mutex`, two vehicles could scan the table at the same moment, both see port 0 free and both take it. Also `active_vehicles++` is really read, add, write, and two processes doing it together can lose an update.

### 2.4 The vehicle, step by step

```c
if (sem_trywait(&st->free_slots) == -1) {      /* A */
    printf("... περιμένει\n");
    down(&st->free_slots);                     /* B */
}
down(&st->mutex);                              /* C */
k = first index with occupied[k] == 0;
occupied[k] = 1;  active_vehicles++;
print the event and the state
up(&st->mutex);                                /* D */

sleep(charge_time);                            /* E: charging */

down(&st->mutex);                              /* F */
occupied[k] = 0;  active_vehicles--;  total_charges++;
print the event and the state
up(&st->mutex);

up(&st->free_slots);                           /* G */
```

- **A**: `sem_trywait` is a down that never sleeps. If a port is free it takes the unit and returns 0. If not, it returns -1 with `errno == EAGAIN`. It is there only so the program can print "all ports are busy, waiting" before blocking. Functionally A and B together are one `sem_wait`.
- **B**: the real blocking. The process sleeps inside the kernel, using no CPU, until some vehicle does G.
- **C to D**: the first critical section. Because the vehicle already holds one unit of `free_slots`, a free port certainly exists, so the search always succeeds (the `k == -1` branch is only a safety net).
- **E**: charging happens **outside** the critical section. If the `sleep` were between C and D, only one vehicle could charge at a time and the M ports would be pointless.
- **F**: the second critical section, releasing the port and updating the statistics.
- **G**: gives the unit back. If vehicles are sleeping at B, exactly one wakes up. This is the "wakes one waiting vehicle" of the assignment.

`down()` and `up()` are small wrappers that check for errors. `down` repeats `sem_wait` if it was interrupted by a signal (`EINTR`), exactly as the lecture slide shows. The names follow the tutorial's notation.

### 2.5 The parent (`main`)

1. Reads M and N from the arguments (defaults 3 and 8) and checks `1 <= M <= 64`, `N >= 1`.
2. `setvbuf(stdout, NULL, _IOLBF, 0)` makes the output line buffered. Two reasons: each line is written in one piece, so lines of different processes don't mix; and if the output goes to a file, text that is still in the buffer at the moment of `fork()` would be copied into the child and printed twice.
3. `mmap`, two `sem_init`, zero the table and the counters.
4. Loop N times: choose the charging time, `fork()`. In the child (`pid == 0`): run `vehicle()` and `exit(0)`, so a child never continues the loop and never forks. In the parent: sleep 0 or 1 second before the next arrival. The charging time is chosen in the parent, before the fork, because all children inherit the same random generator state and would otherwise all get the same number.
5. `wait()` once per child, so no zombies remain and the final numbers are read after everybody finished.
6. Prints the totals, then `sem_destroy` both semaphores and `munmap`.

### 2.6 Reading the output

```
Όχημα  3 (pid 8230): έφτασε στον σταθμό
Όχημα  3: ξεκινά φόρτιση στη θύρα 2 (3 s) | θύρες [1 1 1] ενεργά 3 φορτίσεις 0
Όχημα  4 (pid 8231): έφτασε στον σταθμό
Όχημα  4: όλες οι θύρες είναι κατειλημμένες, περιμένει
Όχημα  2: τέλος και πληρωμή, αφήνει τη θύρα 1 | θύρες [1 0 1] ενεργά 2 φορτίσεις 1
Όχημα  4: ξεκινά φόρτιση στη θύρα 1 (5 s) | θύρες [1 1 1] ενεργά 3 φορτίσεις 1
...
Τέλος. Οχήματα: 7, ολοκληρωμένες φορτίσεις: 7, ενεργά οχήματα: 0
```

Every "start" and "end" line shows the state at that moment, printed while holding the mutex, so it is always consistent. What to point at in the report: the pids are all different (separate processes), `ενεργά` never goes above M, a waiting vehicle starts right after another one leaves and takes that same port, and at the end the charges equal the vehicles and nothing is active.

### 2.7 Why it is correct

- **Never more than M charging.** A vehicle charges only after a successful down on `free_slots`, which started at M. At any moment: value of `free_slots` + vehicles holding a unit = M.
- **No two vehicles on one port.** Choosing and marking the port happen together inside the mutex.
- **No deadlock.** A process never holds `mutex` while it waits for `free_slots`. It takes `free_slots` first, and `mutex` is held only for a few instructions with no blocking call inside. The classic mistake is the opposite order: take `mutex`, then wait on `free_slots`. Then a vehicle sleeping for a port would hold the mutex, the vehicle that wants to leave could never get it to release its port, and everything stops.
- **No starvation in practice**, but POSIX does not promise that waiting processes wake in arrival order, so the program does not depend on it.

Test that was run: a copy of the program with millisecond delays instead of seconds, with (M, N) = (1, 300), (3, 2000), (4, 600), (7, 1000), (64, 500). A script read every line of the output and checked that a port is never given while taken, the printed table always matches, active never exceeds M, the lowest free port is chosen, and the final count equals N. All passed, also with the output piped.

### 2.8 Decisions and alternatives

| Decision | Alternative | Why this one |
|---|---|---|
| Unnamed semaphores (`sem_init`) inside the shared struct | Named semaphores (`sem_open("/name")`) | This is what the hint describes. Named ones live in the system under a name and stay behind if the program dies before `sem_unlink`. |
| Anonymous shared mapping | `shm_open` + `ftruncate` + `mmap`, or System V `shmget` | All processes are children of one parent, so no name is needed, and the memory disappears by itself when the last process ends. `shm_open` is for unrelated programs. |
| `sem_trywait` then `sem_wait` | Only `sem_wait` | Same behaviour, but it allows the "waiting" message. Reading the value with `sem_getvalue` first would be wrong: the value can change between the check and the wait. |
| Fixed `MAX_PORTS` array | Size the mapping as `sizeof(struct) + M * sizeof(int)` | Simpler, and 64 ports are plenty. |
| First free port (lowest k) | Any free port | Deterministic and easy to follow in the output. |

Limits worth knowing: if a vehicle process is killed while charging, its port stays occupied forever (nobody does its `up`). Ctrl+C kills the whole group, and because the memory is anonymous nothing is left behind.

---

## 3. Exercise 3: scheduling on paper

The report-ready Greek text is in `3_scheduling/askisi3_lysi.md`. Here is the reasoning.

### 3.1 Data and the two traps

| Process | Arrival | Burst | Priority (1 = highest) | Memory KB |
|---|---|---|---|---|
| P1 | 0 | 24 | 3 | 320 |
| P2 | 4 | 12 | 1 | 256 |
| P3 | 8 | 18 | 2 | 384 |
| P4 | 14 | 8 | 1 | 224 |
| P5 | 20 | 15 | 4 | 300 |
| P6 | 26 | 6 | 2 | 192 |

- **Trap 1, memory.** The demands add up to 1676 KB and the system has 1024 KB, so it looks like a memory problem. The note says to assume every arriving process can be placed in memory and in the ready queue. So the memory column changes nothing, and you should write one sentence in the report saying you noticed.
- **Trap 2, the tie at t = 8.** In RR, P3 arrives exactly when P1's quantum ends. The assignment says new arrivals go in **before** the process that just ran. So the queue becomes P2, P3, P1 and not P2, P1, P3. It is the only moment where this happens (the other arrivals are at 4, 14, 20, 26 and quanta end at 16, 24, 32).

Total burst = 83, the CPU is never idle, so both schedules end at 83. Definitions (tutorial Φ06): **ΧΔ** = finish - arrival, **ΧΑ** = ΧΔ - burst.

### 3.2 (i) Round Robin, q = 8

Keep three things: the clock, the remaining time of each process, the queue. Each step: take the head, run it for min(8, remaining), add whoever arrived during that time to the tail, then put the process back at the tail if it is not finished.

```
| P1 | P2 | P3 | P1 | P4 | P2 | P5 | P3 | P6 | P1 | P5 | P3 |
0    8    16   24   32   40   44   52   60   66   74   81   83
```

| t | runs | remaining after | queue after |
|---|---|---|---|
| 0-8 | P1 | 16 | P2, P3, P1 |
| 8-16 | P2 | 4 | P3, P1, P4, P2 |
| 16-24 | P3 | 10 | P1, P4, P2, P5, P3 |
| 24-32 | P1 | 8 | P4, P2, P5, P3, P6, P1 |
| 32-40 | P4 | 0, done | P2, P5, P3, P6, P1 |
| 40-44 | P2 | 0, done | P5, P3, P6, P1 |
| 44-52 | P5 | 7 | P3, P6, P1, P5 |
| 52-60 | P3 | 2 | P6, P1, P5, P3 |
| 60-66 | P6 | 0, done | P1, P5, P3 |
| 66-74 | P1 | 0, done | P5, P3 |
| 74-81 | P5 | 0, done | P3 |
| 81-83 | P3 | 0, done | |

| | P1 | P2 | P3 | P4 | P5 | P6 | sum | average |
|---|---|---|---|---|---|---|---|---|
| finish | 74 | 44 | 83 | 40 | 81 | 66 | | |
| ΧΔ | 74 | 40 | 75 | 26 | 61 | 40 | 316 | **52.67** |
| ΧΑ | 50 | 28 | 57 | 18 | 46 | 34 | 233 | **38.83** |

Quick check that always works: sum of ΧΔ minus sum of ΧΑ must equal the total burst. 316 - 233 = 83.

### 3.3 (ii) Preemptive priority

Only look at the moments when something arrives or finishes. On an arrival, preempt only if the newcomer's number is **strictly smaller** than the running one. On a finish, pick the smallest number among the ready ones, and the earliest arrival on a tie.

```
| P1 |    P2    |   P4   |       P3       |  P6  |       P1       |     P5     |
0    4          16       24               42     48               68           83
```

- t = 4: P2 (1) beats P1 (3). P1 stops with 20 left.
- t = 8: P3 (2) does not beat P2 (1).
- t = 14: P4 (1) **ties** with P2 (1), so no preemption.
- t = 16: P2 done. Ready: P4 (1), P3 (2), P1 (3). P4 runs.
- t = 20: P5 (4) waits.
- t = 24: P4 done. P3 (2) runs.
- t = 26: P6 (2) **ties** with P3, so no preemption.
- t = 42: P3 done. P6 (2) runs, then P1 (3) at 48, then P5 (4) at 68.

| | P1 | P2 | P3 | P4 | P5 | P6 | sum | average |
|---|---|---|---|---|---|---|---|---|
| finish | 68 | 16 | 42 | 24 | 83 | 48 | | |
| ΧΔ | 68 | 12 | 34 | 10 | 63 | 22 | 209 | **34.83** |
| ΧΑ | 44 | 0 | 16 | 2 | 48 | 16 | 126 | **21.00** |

Check: 209 - 126 = 83.

### 3.4 (iii) The comparison, in three points

- **Average waiting time**: priority wins clearly, 21.00 against 38.83 ms (and 34.83 against 52.67 for ΧΔ). The reason is in this particular data: the high-priority processes are also the short ones (12, 8, 6 ms), so the schedule behaves a bit like SJF. RR makes everybody finish late because nobody gets more than 8 ms at a time; even the 6 ms P6 waits 34 ms. Say that this is not a general result.
- **Fairness**: RR wins. Everyone gets an equal share in turn and waits at most (n - 1) quanta between turns. Under priority, P2 and P4 wait 0 and 2 ms while P1, which came first, is stopped at t = 4 and gets the CPU back at t = 48, and P5 does not run at all before t = 68.
- **Starvation**: impossible in RR. Possible with static priorities: if processes with priority 1 or 2 kept arriving, P1 and P5 might never run. Here there are only six processes so it does not actually happen, P5 is just served last. The standard fix is aging.

Extra number if you want it: RR makes 11 switches between processes, priority makes 6.

---

## 4. The report (PDF)

### 4.1 What the assignment requires in it

- **Cover**: names, AM and **email** of every team member.
- At the start of the implementation part: **which parts you implemented and which not, which work and which don't**. For this solution: all three exercises implemented, all working.
- For each exercise a short description of the design. For the theory part, the reasoning, with diagrams or pseudocode where useful.
- **Do not paste the assignment text and do not paste your code.** Describe the algorithm in words.
- **Screenshots of the programs running** for every answer that involves code.
- The **problems you met** and how you solved them. If there was more than one approach, name them and justify the choice. Sections 1.6 and 2.8 are written for this.
- **Sources**, cited properly: lecture slides (`ipc_27_10.pdf` for semaphores and shared memory), tutorials Φ04 (sed, awk) and Φ06 (scheduling definitions), man pages (`man sem_overview`, `man mmap`, `man awk`, `man sed`, `man column`).

Problems you can honestly describe, because they are the ones this solution deals with:
- a `&` or `\` in a new value breaking the sed replacement, solved by escaping
- awk comparing ISBNs as numbers, solved by forcing a text comparison
- Greek labels not lining up with `printf` widths, solved by using `column`
- files with Windows line endings
- output of several processes mixing or appearing twice when redirected, solved with line buffering
- all children getting the same random number after `fork()`, solved by choosing it in the parent
- the order of the two downs and the deadlock that the wrong order gives

### 4.2 Screenshots to take

Exercise 1:
1. the menu, then [1] with Enter (default file, 1000 records)
2. [1] with a file that does not exist
3. [2] with an existing ISBN, e.g. `978-1-0000-0003-0`
4. [2] with a missing ISBN and with an invalid one (e.g. `abc`)
5. [3] changing a field by number and another by name, showing old and new value
6. [3] error cases: field `1`, field `9`, a value with `;`
7. [4] the first page inside `less`, and the second after Space
8. [5] save to a new file, and save again to show the overwrite question
9. [6] exit, then `ls /tmp/books_*` showing that nothing is left

Exercise 2:
1. `make` with no warnings
2. `./charging_station 3 8` whole run
3. `./charging_station 1 4` (one port: pure mutual exclusion, everybody queues)
4. optional: `ps -ef | grep charging_station` in a second terminal during a run, to show the separate processes

Exercise 3 needs no screenshots, only the Gantt charts and tables.

---

## 5. Submission checklist

- [ ] Header with **all** team members at the top of `books.sh` and `charging_station.c`
- [ ] `make clean` so that no executable is in the zip
- [ ] Zip with the code: `books.sh`, `charging_station.c`, `Makefile` (adding `books.csv` does no harm)
- [ ] Report as PDF with cover, status of each part, descriptions, screenshots, problems, sources
- [ ] Upload the PDF to «1ο project 2026-2027, Αναφορά Ομάδων» and the zip to «1ο project 2026-2027, Κώδικας Ομάδων»
- [ ] The same team member submits Project 2 later
- [ ] Deadline: the day of the OS exam, 23:59

---

## 6. Self-check: can you answer these without looking?

**Exercise 1**

1. *Why two temp files and not one?* One holds the catalog, the other is the staging area. A new version is written to the second and copied over only on success.
2. *What do `-F';'`, `NR`, `NF` and `$f` mean in awk?* Field separator, current line number, number of fields on the line, the field whose number is in the variable f.
3. *How does the script know that awk found nothing in `show_book`?* The `END` block exits with status 1 when `found` was never set, and the script checks `$?`.
4. *Why must `&` be escaped before the sed replacement?* In the replacement part `&` means "the text that matched", so it would insert the old line.
5. *How are duplicate ISBNs found?* `seen[$1]++ == 1` is true exactly the second time an ISBN appears.
6. *What happens on Ctrl+C?* The `trap` runs `cleanup_and_exit`, which deletes the temp files.
7. *Why can't the catalog get duplicate ISBNs after loading?* Duplicates are rejected at load and field 1 can't be edited.

**Exercise 2**

8. *Why would a global array not work as the port table?* After `fork()` each process has its own copy.
9. *What does the 1 in `sem_init(&s, 1, M)` do, and what else is needed?* It marks the semaphore as shared between processes, and the `sem_t` must itself be in shared memory.
10. *What is each semaphore for?* `free_slots` counts free ports and blocks vehicles when it is 0. `mutex` lets one process at a time touch the table and counters.
11. *Why is `sleep` outside the mutex?* Otherwise only one vehicle could charge at a time.
12. *What goes wrong if a vehicle takes `mutex` first and then waits on `free_slots`?* Deadlock: it sleeps holding the mutex, and the vehicle that should free a port can't enter its critical section.
13. *Which line wakes a waiting vehicle?* The final `up(&st->free_slots)`.
14. *Why is `-pthread` in the compile command if threads are forbidden?* It only links the library that contains the semaphore functions.
15. *Why does the parent call `wait()`?* To collect every child (no zombies) and to print the totals only after all vehicles finished.

**Exercise 3**

16. *At t = 8 in RR, who enters the queue first, P3 or P1?* P3, the new arrival goes before the process whose quantum just ended.
17. *Why doesn't P4 preempt P2 at t = 14?* Equal priority. Preemption needs strictly higher priority.
18. *How do you check your tables quickly?* Sum of ΧΔ minus sum of ΧΑ equals the total burst time, 83.
19. *Why is the average waiting time lower with priorities here, and is that general?* Because the high-priority processes happen to be the short ones. No.
20. *What is starvation and how is it prevented?* A ready process never gets the CPU because others always go first. Aging raises the priority of processes that wait long.
