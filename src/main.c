#include <ctype.h>
#include <time.h>
#include "../include/allocation.h"

/* Terminal front end. All allocation rules live in allocation.c. */

#define CSV_FILE "data/student_data.csv"
#define SORTED_FILE "sorted_students.csv"
#define STATE_FILE "allocations.dat"
#define ALLOTTED_FILE "allocated_rooms.csv"
#define LINE "------------------------------------------------------\n"

static allocation *session;

static void save_session(void) {
    if (session == NULL) return;
    if (alloc_save(session, STATE_FILE) != ALLOC_OK || alloc_export_csv(session, ALLOTTED_FILE) != ALLOC_OK)
        printf("Warning: the session could not be saved.\n");
}

/* ---------- input: whole lines, so stray letters can't cause a loop ---------- */

static void read_line(const char *prompt, char *out, int size) {
    printf("%s", prompt);
    fflush(stdout);
    if (!fgets(out, size, stdin)) {      // input closed: keep what we have and leave
        printf("\nInput ended. Session saved.\n");
        save_session();
        alloc_free(session);
        exit(0);
    }
    if (strchr(out, '\n') == NULL) {     // throw away the rest of an overlong line
        int c;
        while ((c = getchar()) != '\n' && c != EOF) {}
    }
    out[strcspn(out, "\r\n")] = '\0';
}

static int read_int(const char *prompt, int min, int max) {
    char line[64], extra;
    int value;
    while (1) {
        read_line(prompt, line, sizeof line);
        if (sscanf(line, "%d %c", &value, &extra) == 1 && value >= min && value <= max) return value;
        printf("Please enter a number from %d to %d.\n", min, max);
    }
}

static bool read_yes(const char *prompt) {
    char line[16];
    while (1) {
        read_line(prompt, line, sizeof line);
        char c = tolower((unsigned char)line[0]);
        if (c == 'y') return true;
        if (c == 'n') return false;
        printf("Please answer y or n.\n");
    }
}

/* ---------- screens ---------- */

static alloc_config read_setup(void) {
    static const char *names[BRANCH_COUNT] = {"Computer", "Mechanical", "Electrical"};
    alloc_config c;
    char prompt[100];
    printf("=== ADMIN SETUP ===\n");
    while (1) {
        c.floors = read_int("Number of floors (1-9): ", 1, 9);
        c.rooms_per_floor = read_int("Rooms on each floor (1-20): ", 1, 20);
        int beds = c.floors * c.rooms_per_floor * ROOM_CAPACITY;
        printf("That is %d beds.\n", beds);
        for (int b = 0; b < BRANCH_COUNT; b++) {
            snprintf(prompt, sizeof prompt, "Total seats for %s: ", names[b]);
            c.seats[b] = read_int(prompt, 0, beds);
            snprintf(prompt, sizeof prompt, "  of which reserved (0-%d): ", c.seats[b]);
            c.reserved[b] = read_int(prompt, 0, c.seats[b]);
        }
        c.hold_hours = read_int("Hours before a roommate invitation lapses (0 = never): ", 0, 8760);
        const char *problem = alloc_check_config(&c);
        if (problem == NULL) return c;
        printf("\n%s Let's try again.\n\n", problem);
    }
}

// Each room as number + three beds: # taken, o held, . free
static void print_map(unsigned int merit_no) {
    allocation *a = session;
    printf("\nBeds:  # taken   o held for an invited roommate   . free\n");
    for (int f = 1; f <= a->cfg.floors; f++) {
        printf("Floor %d\n ", f);
        for (int r = 1; r <= a->cfg.rooms_per_floor; r++) {
            int room = f * 100 + r;
            int i = hash_function(room, a->cfg.floors, a->cfg.rooms_per_floor);
            int taken = count_in_bucket(a->fixed_rooms, i), held = count_in_bucket(a->hold_rooms, i);
            char beds[ROOM_CAPACITY + 1] = "";
            for (int k = 0; k < ROOM_CAPACITY; k++) beds[k] = k < taken ? '#' : k < taken + held ? 'o' : '.';
            bool yours = merit_no && find_in_bucket(a->hold_rooms, i, merit_no);
            printf(" %d[%s]%c", room, beds, yours ? '*' : ' ');
            if (r % 5 == 0 && r < a->cfg.rooms_per_floor) printf("\n ");
        }
        printf("\n");
    }
    if (merit_no) printf("* = you are invited to this room\n");
}

static void print_allocations(void) {
    int n = 0;
    for (int i = 0; i < session->fixed_rooms->size; i++) {
        if (session->fixed_rooms->table[i] == NULL) continue;
        printf("Room %d: ", reverse_hash_function(i, session->cfg.rooms_per_floor));
        for (student_node *s = session->fixed_rooms->table[i]; s != NULL; s = s->next, n++)
            printf("%s (#%u)%s", s->name, s->merit_no, s->next ? ", " : "\n");
    }
    printf("%d student(s) allotted.\n", n);
}

static void print_waiting(void) {
    if (is_empty_queue(&session->waiting_list)) printf("The waiting list is empty.\n");
    int n = 1;
    for (queue_node *q = session->waiting_list.front; q != NULL; q = q->next)
        printf("%d. %s (#%u, %s, %s)\n", n++, q->student->name, q->student->merit_no,
               q->student->branch, q->student->category);
}

static bool verify_mis(const student_node *s) {
    char line[64], extra;
    for (int left = 3; left > 0; left--) {
        unsigned long long mis;
        read_line("Enter your MIS number: ", line, sizeof line);
        if (sscanf(line, "%llu %c", &mis, &extra) == 1 && mis == s->mis) return true;
        if (left > 1) printf("That doesn't match. %d attempt(s) left.\n", left - 1);
    }
    return false;
}

static void invite_roommates(unsigned int merit_no, int room) {
    for (int n = 1; n <= MAX_INVITES && alloc_free_beds(session, room) > 0;) {
        printf("Roommate %d of %d. ", n, MAX_INVITES);
        int other = read_int("Merit no. to invite (0 = done): ", 0, MAX_STUDENTS);
        if (other == 0) return;
        alloc_result r = alloc_invite(session, merit_no, other, (long long)time(NULL));
        if (r == ALLOC_OK) {
            printf("Invited %s.\n", search_merit(&session->students, other)->name);
            save_session();
            n++;
        } else {
            printf("%s\n", alloc_message(r));
        }
    }
}

static void call_next(void) {
    student_node *s = alloc_next(session, (long long)time(NULL));
    if (s == NULL) {
        printf("Everyone has been called.\n");
        if (!is_empty_queue(&session->waiting_list))
            printf("Students are still waiting: a cancelled room or the final round can open a seat.\n");
        return;
    }
    unsigned int merit_no = s->merit_no;   // s may be replaced by undo or restore
    printf(LINE "#%u  %s  (%s, %s)%s\n", merit_no, s->name, s->branch, s->category,
           s->status == ST_WAITING ? "  - from the waiting list" : "");

    if (!read_yes("Do you want a hostel room? (y/n): ")) {
        alloc_decline(session, merit_no);
        return;
    }
    if (!verify_mis(s)) {
        printf("No attempts left. The admin can recall this student later.\n");
        alloc_skip(session, merit_no);
        return;
    }
    if (!alloc_seat_available(session, s)) {
        alloc_waitlist(session, merit_no);
        printf("The %s quota is full. Added to the waiting list.\n", s->branch);
        return;
    }

    for (int i = 0; i < session->hold_rooms->size; i++) {
        student_node *h = find_in_bucket(session->hold_rooms, i, merit_no);
        if (h != NULL)
            printf("%s invited you to room %d.\n", search_merit(&session->students, h->invited_by)->name,
                   reverse_hash_function(i, session->cfg.rooms_per_floor));
    }
    print_map(merit_no);
    while (1) {
        int room = read_int("Choose a room (0 = go back, stay next in line): ", 0, 999);
        if (room == 0) return;
        alloc_result r = alloc_assign(session, merit_no, room);
        printf("%s\n", r == ALLOC_OK ? "Your room has been allotted." : alloc_message(r));
        if (r != ALLOC_OK) continue;
        save_session();
        invite_roommates(merit_no, room);
        return;
    }
}

static void menu(void) {
    while (1) {
        printf("\n" LINE "1 Call next student   2 Floor map        3 Allocations\n"
               "4 Waiting list        5 Swap rooms       6 Cancel a room\n"
               "7 Recall a student    8 Open final round 9 Undo\n0 Save and exit\n");
        int choice = read_int("Choose: ", 0, 9);
        alloc_result r = ALLOC_OK;
        switch (choice) {
            case 0: return;
            case 1: call_next(); break;
            case 2: alloc_expire_holds(session, (long long)time(NULL)); print_map(0); break;
            case 3: print_allocations(); break;
            case 4: print_waiting(); break;
            case 5: {
                int x = read_int("First room: ", 1, 999), y = read_int("Second room: ", 1, 999);
                r = alloc_swap(session, x, y);
                break;
            }
            case 6: r = alloc_cancel(session, read_int("Merit no.: ", 1, MAX_STUDENTS)); break;
            case 7: r = alloc_recall(session, read_int("Merit no.: ", 1, MAX_STUDENTS)); break;
            case 8: r = alloc_start_final_round(session); break;
            case 9: r = alloc_undo(session); break;
        }
        if (choice >= 5) printf("%s\n", alloc_message(r));
        save_session();
    }
}

int main(void) {
    student_node *students = calloc(MAX_STUDENTS, sizeof(student_node));
    if (students == NULL) return 1;
    int count = read_students(CSV_FILE, students);
    if (count == 0) {
        printf("No students found in %s.\n", CSV_FILE);
        free(students);
        return 1;
    }
    rank_students(students, count);
    int written = write_students(SORTED_FILE, students, count);
    free(students);
    if (!written) return 1;
    printf("%d students ranked by branch-adjusted CGPA.\n", count);

    char *saved = alloc_read_file(STATE_FILE);
    alloc_config cfg;
    if (saved != NULL) {
        bool ok = alloc_read_config(saved, &cfg) == ALLOC_OK;
        if (ok) {
            allocation *a = alloc_create(&cfg, create_dll_from_csv(SORTED_FILE));
            ok = a != NULL && alloc_restore(a, saved) == ALLOC_OK;
            if (ok) session = a;
            else alloc_free(a);
        }
        if (!ok) {
            printf("%s\nIt has been kept as %s.old.\n", alloc_message(ERR_BAD_STATE), STATE_FILE);
            remove(STATE_FILE ".old");
            rename(STATE_FILE, STATE_FILE ".old");
        } else {
            printf("Resumed the previous session.\n");
        }
        free(saved);
    }
    if (session == NULL) {
        cfg = read_setup();
        session = alloc_create(&cfg, create_dll_from_csv(SORTED_FILE));
        if (session == NULL) return 1;
    }

    menu();
    save_session();
    printf("Saved to %s and %s.\n", STATE_FILE, ALLOTTED_FILE);
    alloc_free(session);
    return 0;
}
