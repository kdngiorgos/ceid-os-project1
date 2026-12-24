#!/bin/bash
##################################
# Kandilas Georgios, 1115510
# Karpetas Apostolos, 1115507
# Mastorea Maria-Varvara, 1119116
##################################
# Λειτουργικά Συστήματα 2026-2027, 1η εργαστηριακή άσκηση, άσκηση 1
# Κατάλογος βιβλίων: φόρτωση, αναζήτηση, αλλαγή, προβολή και αποθήκευση αρχείου CSV.
# Μορφή εγγραφής: ISBN;Τίτλος;Συγγραφέας;Έτος;Κατηγορία;Διαθεσιμότητα;Τιμή

DEFAULT_FILE="books.csv"
HEADER="ISBN;Τίτλος;Συγγραφέας;Έτος;Κατηγορία;Διαθεσιμότητα;Τιμή"
FIELD_NAMES=("" "ISBN" "Τίτλος" "Συγγραφέας" "Έτος" "Κατηγορία" "Διαθεσιμότητα" "Τιμή")

CATALOG=""   # προσωρινό αρχείο με το αντίγραφο εργασίας του καταλόγου
TMPFILE=""   # δεύτερο προσωρινό αρχείο, για τη φόρτωση και την αλλαγή
LOADED=0     # γίνεται 1 μετά από επιτυχημένη φόρτωση

# [6] διαγραφή των προσωρινών αρχείων και τερματισμός
cleanup_and_exit() {
    rm -f "$CATALOG" "$TMPFILE"
    echo "Τα προσωρινά αρχεία διαγράφηκαν. Έξοδος."
    exit "${1:-0}"
}

# οι επιλογές 2-5 χρειάζονται φορτωμένο κατάλογο
check_loaded() {
    if [ "$LOADED" -eq 0 ]; then
        echo "Δεν έχει φορτωθεί κατάλογος. Επιλέξτε πρώτα το [1]."
        return 1
    fi
}

# ένα ISBN έχει μόνο ψηφία και παύλες, με 10 ή 13 ψηφία συνολικά
valid_isbn() {
    local digits=${1//-/}
    [[ "$1" =~ ^[0-9]+(-[0-9]+)*$ ]] || return 1
    [ ${#digits} -eq 10 ] || [ ${#digits} -eq 13 ]
}

# [1] φόρτωση αρχείου καταλόγου στο αντίγραφο εργασίας
load_catalog() {
    local file bad dups count swap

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

    # αντιγραφή στο προσωρινό αρχείο χωρίς τα τέλη γραμμής των Windows και τις κενές γραμμές
    if ! sed -e 's/\r$//' -e '/^[[:space:]]*$/d' -- "$file" > "$TMPFILE"; then
        echo "Σφάλμα: αποτυχία εγγραφής στο προσωρινό αρχείο."
        return 1
    fi
    if [ ! -s "$TMPFILE" ]; then
        echo "Σφάλμα: το αρχείο '$file' δεν έχει εγγραφές."
        return 1
    fi

    # κάθε εγγραφή πρέπει να έχει ακριβώς 7 πεδία και ISBN
    bad=$(awk -F';' '
        { digits = $1; gsub(/-/, "", digits) }
        NF != 7 || $1 !~ /^[0-9]+(-[0-9]+)*$/ ||
            (length(digits) != 10 && length(digits) != 13) { print NR; exit }
    ' "$TMPFILE")
    if [ -n "$bad" ]; then
        echo "Σφάλμα: η εγγραφή $bad δεν έχει τη μορφή $HEADER"
        return 1
    fi

    # κάθε ISBN πρέπει να εμφανίζεται μία φορά
    dups=$(awk -F';' '{ key = $1; gsub(/-/, "", key); if (seen["isbn:" key]++ == 1) print $1 }' "$TMPFILE")
    if [ -n "$dups" ]; then
        echo "Σφάλμα: το αρχείο έχει διπλότυπα ISBN:"
        echo "$dups" | head -n 5
        return 1
    fi

    # το αρχείο είναι σωστό, άρα τώρα αντικαθιστά τον τρέχοντα κατάλογο
    swap=$CATALOG
    CATALOG=$TMPFILE
    TMPFILE=$swap
    LOADED=1
    count=$(awk 'END { print NR }' "$CATALOG")
    echo "Φορτώθηκαν $count εγγραφές από το '$file'."
}

# [2] αναζήτηση βιβλίου με ISBN και εμφάνιση των πεδίων του
show_book() {
    local isbn

    check_loaded || return 1
    read -r -p "ISBN: " isbn || return 1
    if ! valid_isbn "$isbn"; then
        echo "Σφάλμα: μη έγκυρο ISBN (ψηφία και παύλες, 10 ή 13 ψηφία, π.χ. 978-1-0000-0001-6)."
        return 1
    fi

    # Κανονικοποίηση παυλών και σύγκριση ως κείμενο
    awk -F';' -v isbn="$isbn" '
        BEGIN { gsub(/-/, "", isbn) }
        { key=$1; gsub(/-/, "", key) }
        ("isbn:" key) == ("isbn:" isbn) {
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

# [3] αλλαγή ενός πεδίου (2-7) ενός βιβλίου
update_book() {
    local isbn line choice field old new newrec escaped swap

    check_loaded || return 1
    read -r -p "ISBN: " isbn || return 1
    if ! valid_isbn "$isbn"; then
        echo "Σφάλμα: μη έγκυρο ISBN (ψηφία και παύλες, 10 ή 13 ψηφία, π.χ. 978-1-0000-0001-6)."
        return 1
    fi

    # αριθμός γραμμής της εγγραφής
    line=$(awk -F';' -v isbn="$isbn"  'BEGIN { gsub(/-/, "", isbn) } { key=$1; gsub(/-/, "", key) } ("isbn:" key) == ("isbn:" isbn) { print NR; exit }' "$CATALOG")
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

    # η awk φτιάχνει τη νέα εγγραφή (η τιμή περνά από το περιβάλλον
    # ώστε η awk να μην αλλάξει χαρακτήρες όπως το \ μέσα της)
    newrec=$(NEWVAL="$new" awk -F';' -v OFS=';' -v n="$line" -v f="$field" \
        'NR == n { $f = ENVIRON["NEWVAL"]; print }' "$CATALOG")

    # η sed τη βάζει στη θέση της παλιάς γραμμής· τα \ & | είναι ειδικά στο
    # τμήμα αντικατάστασης του s|||, οπότε πρώτα παίρνουν ένα \ μπροστά
    escaped=$(printf '%s\n' "$newrec" | sed 's/[\\&|]/\\&/g')
    if ! sed "${line}s|.*|${escaped}|" "$CATALOG" > "$TMPFILE"; then
        echo "Σφάλμα: αποτυχία εγγραφής στο προσωρινό αρχείο."
        return 1
    fi
    swap=$CATALOG
    CATALOG=$TMPFILE
    TMPFILE=$swap

    echo "Η εγγραφή με ISBN $isbn ενημερώθηκε."
    echo "  Πεδίο:       ${FIELD_NAMES[$field]}"
    echo "  Παλιά τιμή:  $old"
    echo "  Νέα τιμή:    $new"
}

# [4] εμφάνιση όλου του καταλόγου σε στήλες, μία οθόνη τη φορά
view_catalog() {
    local pager

    check_loaded || return 1
    if command -v less > /dev/null; then
        pager="less -S"
    else
        pager="more"
    fi

    # Δημιουργία πίνακα και σε περιβάλλοντα όπου δεν υπάρχει column.
    if command -v column >/dev/null 2>&1; then
        if ! (set -o pipefail; awk -F';' -v OFS=';' -v header="$HEADER" '
            BEGIN { print "Α/Α", header }
            { for (i=1; i<=NF; i++) if ($i=="") $i="-"; print NR, $0 }
        ' "$CATALOG" | column -t -s ';' > "$TMPFILE"); then
            echo "Σφάλμα: αποτυχία μορφοποίησης καταλόγου."
            return 1
        fi
    else
        if ! LC_ALL=C awk -F';' -v header="$HEADER" '
            # Μέτρηση UTF-8 χαρακτήρων, όχι byte, για ελληνικά/λατινικά.
            function width(v, copy) {
                copy=v
                gsub(/[\200-\277]/, "", copy)
                return length(copy)
            }
            function put(r,c,v, w) {
                cells[r,c]=v
                w=width(v)
                if (w>max[c]) max[c]=w
            }
            BEGIN {
                put(0,1,"Α/Α")
                split(header,h,";")
                for(i=1;i<=7;i++) put(0,i+1,h[i])
            }
            {
                put(NR,1,NR "")
                for(i=1;i<=7;i++) put(NR,i+1,$i==""?"-":$i)
            }
            END {
                for(r=0;r<=NR;r++) {
                    for(c=1;c<=8;c++) {
                        v=cells[r,c]
                        printf "%s",v
                        if(c<8) printf "%*s",max[c]-width(v)+2,""
                    }
                    printf "\n"
                }
            }
        ' "$CATALOG" > "$TMPFILE"; then
            echo "Σφάλμα: αποτυχία μορφοποίησης καταλόγου."
            return 1
        fi
    fi
    # Η μορφοποίηση ολοκληρώνεται πριν από τη σελιδοποίηση, ώστε το q
    # να μη δημιουργεί διαγνωστικό broken pipe στην awk.
    $pager < "$TMPFILE"
}

# [5] αποθήκευση του αντιγράφου εργασίας σε αρχείο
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

# ---- κύριο πρόγραμμα ----

# και το Ctrl+C ή το kill περνούν από τον καθαρισμό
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
    # η read αποτυγχάνει στο τέλος της εισόδου (Ctrl+D), τότε σταματάμε κι εμείς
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
