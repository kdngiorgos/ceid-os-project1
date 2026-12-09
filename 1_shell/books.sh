#!/bin/bash
##################################
# Apostolos Karpetas, 1115507
##################################
# Operating Systems 2026-2027, 1st project, exercise 1
# Book catalog: load, search, edit, view and save a CSV file.
# Record format: ISBN;Title;Author;Year;Category;Availability;Price

DEFAULT_FILE="books.csv"
HEADER="ISBN;Τίτλος;Συγγραφέας;Έτος;Κατηγορία;Διαθεσιμότητα;Τιμή"
FIELD_NAMES=("" "ISBN" "Τίτλος" "Συγγραφέας" "Έτος" "Κατηγορία" "Διαθεσιμότητα" "Τιμή")

CATALOG=""   # temp file with the working copy of the catalog
TMPFILE=""   # second temp file, used while loading and editing
LOADED=0     # becomes 1 after a successful load

# [6] remove the temp files and stop
cleanup_and_exit() {
    rm -f "$CATALOG" "$TMPFILE"
    echo "Τα προσωρινά αρχεία διαγράφηκαν. Έξοδος."
    exit "${1:-0}"
}

# options 2-5 need a loaded catalog
check_loaded() {
    if [ "$LOADED" -eq 0 ]; then
        echo "Δεν έχει φορτωθεί κατάλογος. Επιλέξτε πρώτα το [1]."
        return 1
    fi
}

# an ISBN has only digits and dashes, with 10 or 13 digits in total
valid_isbn() {
    local digits=${1//-/}
    [[ "$1" =~ ^[0-9]+(-[0-9]+)*$ ]] || return 1
    [ ${#digits} -eq 10 ] || [ ${#digits} -eq 13 ]
}

# [1] load a catalog file into the working copy
load_catalog() {
    local file bad dups count

    read -r -p "Διαδρομή αρχείου [$DEFAULT_FILE]: " file || return 1
    [ -z "$file" ] && file="$DEFAULT_FILE"
    file="${file/#\~/$HOME}"

    if [ ! -e "$file" ]; then
        echo "Σφάλμα: το αρχείο '$file' δεν υπάρχει."
        return 1
    fi
    if [ ! -f "$file" ]; then
        echo "Σφάλμα: το '$file' δεν είναι κανονικό αρχείο."
        return 1
    fi
    if [ ! -r "$file" ]; then
        echo "Σφάλμα: δεν υπάρχει δικαίωμα ανάγνωσης για το '$file'."
        return 1
    fi

    # copy to the temp file without Windows line endings and empty lines
    if ! sed -e 's/\r$//' -e '/^[[:space:]]*$/d' "$file" > "$TMPFILE"; then
        echo "Σφάλμα: αποτυχία εγγραφής στο προσωρινό αρχείο."
        return 1
    fi
    if [ ! -s "$TMPFILE" ]; then
        echo "Σφάλμα: το αρχείο '$file' δεν έχει εγγραφές."
        return 1
    fi

    # every record needs exactly 7 fields and an ISBN
    bad=$(awk -F';' 'NF != 7 || $1 == "" { print NR; exit }' "$TMPFILE")
    if [ -n "$bad" ]; then
        echo "Σφάλμα: η εγγραφή $bad δεν έχει τη μορφή $HEADER"
        return 1
    fi

    # every ISBN must appear once
    dups=$(awk -F';' 'seen[$1]++ == 1 { print $1 }' "$TMPFILE")
    if [ -n "$dups" ]; then
        echo "Σφάλμα: το αρχείο έχει διπλότυπα ISBN:"
        echo "$dups" | head -n 5
        return 1
    fi

    # the file is fine, so now it replaces the current catalog
    if ! cp "$TMPFILE" "$CATALOG"; then
        echo "Σφάλμα: αποτυχία εγγραφής στο προσωρινό αρχείο."
        return 1
    fi
    LOADED=1
    count=$(awk 'END { print NR }' "$CATALOG")
    echo "Φορτώθηκαν $count εγγραφές από το '$file'."
}

# [2] find a book by ISBN and print its fields
show_book() {
    local isbn

    check_loaded || return 1
    read -r -p "ISBN: " isbn || return 1
    if ! valid_isbn "$isbn"; then
        echo "Σφάλμα: μη έγκυρο ISBN (ψηφία και παύλες, 10 ή 13 ψηφία, π.χ. 978-1-0000-0001-6)."
        return 1
    fi

    # (isbn "") makes awk compare the two as text
    awk -F';' -v isbn="$isbn" '
        $1 == (isbn "") {
            print "----------------------------------------"
            print "ISBN:           " $1
            print "Τίτλος:         " $2
            print "Συγγραφέας:     " $3
            print "Έτος:           " $4
            print "Κατηγορία:      " $5
            print "Διαθεσιμότητα:  " $6
            print "Τιμή:           " $7
            print "----------------------------------------"
            found = 1
            exit
        }
        END { exit !found }' "$CATALOG"

    if [ $? -ne 0 ]; then
        echo "Δεν βρέθηκε βιβλίο με ISBN $isbn."
        return 1
    fi
}

# [3] change one field (2-7) of a book
update_book() {
    local isbn line choice field old new newrec escaped

    check_loaded || return 1
    read -r -p "ISBN: " isbn || return 1
    if ! valid_isbn "$isbn"; then
        echo "Σφάλμα: μη έγκυρο ISBN (ψηφία και παύλες, 10 ή 13 ψηφία, π.χ. 978-1-0000-0001-6)."
        return 1
    fi

    # line number of the record
    line=$(awk -F';' -v isbn="$isbn" '$1 == (isbn "") { print NR; exit }' "$CATALOG")
    if [ -z "$line" ]; then
        echo "Δεν βρέθηκε βιβλίο με ISBN $isbn."
        return 1
    fi

    echo "Πεδία: [2] Τίτλος  [3] Συγγραφέας  [4] Έτος  [5] Κατηγορία  [6] Διαθεσιμότητα  [7] Τιμή"
    read -r -p "Πεδίο (αριθμός ή όνομα): " choice || return 1
    case "${choice,,}" in
        2|τίτλος|τιτλος|title)                      field=2 ;;
        3|συγγραφέας|συγγραφεας|author)             field=3 ;;
        4|έτος|ετος|year)                           field=4 ;;
        5|κατηγορία|κατηγορια|category)             field=5 ;;
        6|διαθεσιμότητα|διαθεσιμοτητα|availability) field=6 ;;
        7|τιμή|τιμη|price)                          field=7 ;;
        1|isbn)
            echo "Σφάλμα: το ISBN δεν τροποποιείται (μόνο τα πεδία 2-7)."
            return 1 ;;
        *)
            echo "Σφάλμα: μη έγκυρη επιλογή πεδίου."
            return 1 ;;
    esac

    old=$(awk -F';' -v n="$line" -v f="$field" 'NR == n { print $f }' "$CATALOG")
    echo "Τρέχουσα τιμή: $old"
    read -r -p "Νέα τιμή: " new || return 1

    if [ -z "$new" ]; then
        echo "Σφάλμα: η νέα τιμή είναι κενή."
        return 1
    fi
    if [[ "$new" == *";"* ]]; then
        echo "Σφάλμα: ο χαρακτήρας ';' δεν επιτρέπεται, είναι το διαχωριστικό των πεδίων."
        return 1
    fi
    case $field in
        4)
            if ! [[ "$new" =~ ^[0-9]{1,4}$ ]]; then
                echo "Σφάλμα: το έτος πρέπει να είναι αριθμός με έως 4 ψηφία."
                return 1
            fi ;;
        6)
            if [ "$new" != "Available" ] && [ "$new" != "Borrowed" ] && [ "$new" != "Reserved" ]; then
                echo "Σφάλμα: η διαθεσιμότητα είναι Available, Borrowed ή Reserved."
                return 1
            fi ;;
        7)
            if ! [[ "$new" =~ ^[0-9]+(\.[0-9]{1,2})?$ ]]; then
                echo "Σφάλμα: η τιμή πρέπει να είναι αριθμός, π.χ. 24.90"
                return 1
            fi ;;
    esac
    if [ "$new" = "$old" ]; then
        echo "Η νέα τιμή είναι ίδια με την παλιά, δεν έγινε αλλαγή."
        return 0
    fi

    # awk builds the new record (the value goes through the environment
    # so that awk does not change characters like \ in it)
    newrec=$(NEWVAL="$new" awk -F';' -v OFS=';' -v n="$line" -v f="$field" \
        'NR == n { $f = ENVIRON["NEWVAL"]; print }' "$CATALOG")

    # sed puts it in place of the old line; \ & | are special in the
    # replacement part of s|||, so they get a \ in front first
    escaped=$(printf '%s\n' "$newrec" | sed 's/[\\&|]/\\&/g')
    if ! sed "${line}s|.*|${escaped}|" "$CATALOG" > "$TMPFILE"; then
        echo "Σφάλμα: αποτυχία εγγραφής στο προσωρινό αρχείο."
        return 1
    fi
    if ! cp "$TMPFILE" "$CATALOG"; then
        echo "Σφάλμα: αποτυχία ενημέρωσης του καταλόγου."
        return 1
    fi

    echo "Η εγγραφή με ISBN $isbn ενημερώθηκε."
    echo "  Πεδίο:       ${FIELD_NAMES[$field]}"
    echo "  Παλιά τιμή:  $old"
    echo "  Νέα τιμή:    $new"
}

# [4] show the whole catalog in columns, one screen at a time
view_catalog() {
    local pager

    check_loaded || return 1
    if command -v less > /dev/null; then
        pager="less -S"
    else
        pager="more"
    fi

    # awk adds a header and a row number and fills empty fields with "-",
    # column lines the fields up, the pager stops at every screen
    awk -F';' -v OFS=';' -v header="$HEADER" '
        BEGIN { print "Α/Α", header }
        {
            for (i = 1; i <= NF; i++)
                if ($i == "") $i = "-"
            print NR, $0
        }' "$CATALOG" | column -t -s ';' | $pager
}

# [5] write the working copy to a file
save_catalog() {
    local file answer count

    check_loaded || return 1
    read -r -p "Διαδρομή αρχείου αποθήκευσης [$DEFAULT_FILE]: " file || return 1
    [ -z "$file" ] && file="$DEFAULT_FILE"
    file="${file/#\~/$HOME}"

    if [ -d "$file" ]; then
        echo "Σφάλμα: το '$file' είναι κατάλογος."
        return 1
    fi
    if [ -e "$file" ]; then
        read -r -p "Το αρχείο '$file' υπάρχει ήδη. Αντικατάσταση; (y/n): " answer || return 1
        if [ "$answer" != "y" ] && [ "$answer" != "Y" ]; then
            echo "Η αποθήκευση ακυρώθηκε."
            return 1
        fi
    fi

    if ! cat "$CATALOG" 2> /dev/null > "$file"; then
        echo "Σφάλμα: αποτυχία εγγραφής στο '$file'."
        return 1
    fi
    count=$(awk 'END { print NR }' "$CATALOG")
    echo "Ο κατάλογος αποθηκεύτηκε στο '$file' ($count εγγραφές)."
}

# ---- main program ----

# Ctrl+C or kill also go through the cleanup
trap 'echo; cleanup_and_exit 1' INT TERM HUP

CATALOG=$(mktemp /tmp/books_catalog.XXXXXX)
if [ $? -ne 0 ]; then
    echo "Σφάλμα: αποτυχία δημιουργίας προσωρινού αρχείου." >&2
    exit 1
fi
TMPFILE=$(mktemp /tmp/books_tmp.XXXXXX)
if [ $? -ne 0 ]; then
    echo "Σφάλμα: αποτυχία δημιουργίας προσωρινού αρχείου." >&2
    rm -f "$CATALOG"
    exit 1
fi

while true; do
    echo
    echo "========== Κατάλογος Βιβλίων =========="
    echo "[1] Φόρτωση καταλόγου βιβλίων"
    echo "[2] Αναζήτηση & προβολή βιβλίου με ISBN"
    echo "[3] Τροποποίηση πεδίου βιβλίου"
    echo "[4] Σελιδοποιημένη προβολή καταλόγου"
    echo "[5] Αποθήκευση καταλόγου σε αρχείο"
    echo "[6] Έξοδος"
    # read fails at end of input (Ctrl+D), then we stop too
    if ! read -r -p "Επιλογή: " choice; then
        echo
        cleanup_and_exit 0
    fi
    case "$choice" in
        1) load_catalog ;;
        2) show_book ;;
        3) update_book ;;
        4) view_catalog ;;
        5) save_catalog ;;
        6) cleanup_and_exit 0 ;;
        *) echo "Μη έγκυρη επιλογή. Δώστε αριθμό από 1 έως 6." ;;
    esac
done
