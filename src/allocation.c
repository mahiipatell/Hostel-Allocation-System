#include <stdarg.h>
#include "../include/allocation.h"

#define STATE_HEADER "HOSTEL-STATE 1"

/* ---------- small helpers ---------- */

static int room_index(allocation *a, int room) {
    return hash_function(room, a->cfg.floors, a->cfg.rooms_per_floor);
}

static bool is_reserved(const student_node *s) { return strcmp(s->category, "reserved") == 0; }

// First quota stack with a seat this student may use, -1 if there is none.
// Order: own branch open, own branch reserved, then (final round) the other branches.
// Reserved seats only ever go to reserved students.
static int find_seat(allocation *a, const student_node *s) {
    int own = branch_index(s->branch);
    if (own == -1) return -1;
    for (int step = 0; step < BRANCH_COUNT; step++) {
        if (step > 0 && !a->final_round) break;
        int b = (own + step) % BRANCH_COUNT;
        if (!is_stack_full(&a->seats[b * 2])) return b * 2;
        if (is_reserved(s) && !is_stack_full(&a->seats[b * 2 + 1])) return b * 2 + 1;
    }
    return -1;
}

static int total_free_beds(allocation *a) {
    int beds = 0;
    for (int i = 0; i < a->fixed_rooms->size; i++)
        beds += alloc_free_beds(a, reverse_hash_function(i, a->cfg.rooms_per_floor));
    return beds;
}

static void release_holds_by(allocation *a, unsigned int inviter) {
    for (int i = 0; i < a->hold_rooms->size; i++) {
        student_node *s = a->hold_rooms->table[i];
        while (s != NULL) {
            student_node *next = s->next;
            if (s->invited_by == inviter) remove_from_bucket(a->hold_rooms, i, s->merit_no);
            s = next;
        }
    }
}

static bool place(allocation *a, student_node *s, int seat, int room) {
    s->status = ST_ALLOCATED;
    s->room_no = room;
    s->seat = seat;
    if (!push(&a->seats[seat], *s)) return false;
    student_node *copy = info_from_merit_no(&a->students, s->merit_no);
    if (append_to_hash(a->fixed_rooms, room_index(a, room), copy) == 1) return true;
    free(copy);
    return false;
}

/* ---------- undo: every change first stores the session as text ---------- */

static void remember(allocation *a, char *before) {
    if (before == NULL) return;
    if (a->undo_count == UNDO_LIMIT) {
        free(a->undo[0]);
        memmove(a->undo, a->undo + 1, (UNDO_LIMIT - 1) * sizeof(char *));
        a->undo_count--;
    }
    a->undo[a->undo_count++] = before;
}

alloc_result alloc_undo(allocation *a) {
    if (a->undo_count == 0) return ERR_NOTHING_TO_UNDO;
    char *before = a->undo[--a->undo_count];
    alloc_result r = alloc_restore(a, before);
    free(before);
    return r;
}

/* ---------- setup ---------- */

const char *alloc_check_config(const alloc_config *c) {
    if (c->floors < 1 || c->floors > 9) return "Floors must be between 1 and 9.";
    if (c->rooms_per_floor < 1 || c->rooms_per_floor > 20) return "Rooms per floor must be between 1 and 20.";
    if (c->hold_hours < 0 || c->hold_hours > 8760) return "Invitation expiry must be between 0 and 8760 hours.";
    int beds = c->floors * c->rooms_per_floor * ROOM_CAPACITY;
    int seats = 0;
    for (int b = 0; b < BRANCH_COUNT; b++) {
        if (c->seats[b] < 0 || c->seats[b] > beds) return "There are more seats than beds.";
        if (c->reserved[b] < 0 || c->reserved[b] > c->seats[b]) return "Reserved seats can't exceed the branch's seats.";
        seats += c->seats[b];
    }
    if (seats > beds) return "There are more seats than beds.";
    return NULL;
}

const char *alloc_message(alloc_result r) {
    switch (r) {
        case ALLOC_OK:            return "Done.";
        case ERR_NO_STUDENT:      return "There is no student with that merit number.";
        case ERR_WRONG_STATUS:    return "That isn't possible for this student right now.";
        case ERR_NO_SEAT:         return "No seat is left in this branch's quota.";
        case ERR_BAD_ROOM:        return "That room doesn't exist.";
        case ERR_ROOM_FULL:       return "That room is full.";
        case ERR_ROOM_HELD:       return "The free beds in that room are held for invited roommates.";
        case ERR_NOT_LOWER_MERIT: return "You can only invite someone ranked below you.";
        case ERR_ALREADY_INVITED: return "That student is already invited to this room.";
        case ERR_INVITE_LIMIT:    return "You have already invited two roommates.";
        case ERR_STILL_PENDING:   return "Call every student before opening the final round.";
        case ERR_NOTHING_TO_UNDO: return "There is nothing to undo.";
        case ERR_BAD_STATE:       return "The saved session is damaged or belongs to a different student list.";
        case ERR_FILE:            return "The file could not be written.";
    }
    return "Unknown error.";
}

static bool build_tables(allocation *a) {
    int rooms = a->cfg.floors * a->cfg.rooms_per_floor;
    a->fixed_rooms = create_hash_table(rooms, a->cfg.floors, a->cfg.rooms_per_floor);
    a->hold_rooms = create_hash_table(rooms, a->cfg.floors, a->cfg.rooms_per_floor);
    for (int b = 0; b < BRANCH_COUNT; b++) {
        init_stack(&a->seats[b * 2], a->cfg.seats[b] - a->cfg.reserved[b]);
        init_stack(&a->seats[b * 2 + 1], a->cfg.reserved[b]);
    }
    init_queue(&a->waiting_list);
    return a->fixed_rooms != NULL && a->hold_rooms != NULL;
}

static void free_tables(allocation *a) {
    free_hash_table(a->fixed_rooms);
    free_hash_table(a->hold_rooms);
    for (int i = 0; i < BRANCH_COUNT * 2; i++) free_stack(&a->seats[i]);
    free_queue(&a->waiting_list);
}

allocation *alloc_create(const alloc_config *cfg, student_node_dll students) {
    if (alloc_check_config(cfg) != NULL) return NULL;
    allocation *a = calloc(1, sizeof(allocation));
    if (a == NULL) return NULL;
    a->cfg = *cfg;
    if (!build_tables(a)) {
        free_tables(a);
        free(a);
        return NULL;
    }
    a->students = students;
    for (student_node *s = students.head; s != NULL; s = s->next) a->student_count++;
    return a;
}

void alloc_free(allocation *a) {
    if (a == NULL) return;
    free_tables(a);
    free_dll(&a->students);
    while (a->undo_count > 0) free(a->undo[--a->undo_count]);
    free(a);
}

/* ---------- questions ---------- */

bool alloc_seat_available(allocation *a, const student_node *s) { return find_seat(a, s) != -1; }

student_node *alloc_next(allocation *a, long long now) {
    alloc_expire_holds(a, now);
    for (queue_node *q = a->waiting_list.front; q != NULL; q = q->next)
        if (alloc_seat_available(a, q->student)) return q->student;
    for (student_node *s = a->students.head; s != NULL; s = s->next)
        if (s->status == ST_PENDING) return s;
    return NULL;
}

int alloc_free_beds(allocation *a, int room) {
    int i = room_index(a, room);
    if (i == -1) return 0;
    int beds = ROOM_CAPACITY - count_in_bucket(a->fixed_rooms, i) - count_in_bucket(a->hold_rooms, i);
    return beds > 0 ? beds : 0;
}

static alloc_result check_room(allocation *a, unsigned int merit_no, int room) {
    int i = room_index(a, room);
    if (i == -1) return ERR_BAD_ROOM;
    if (count_in_bucket(a->fixed_rooms, i) >= ROOM_CAPACITY) return ERR_ROOM_FULL;
    if (find_in_bucket(a->hold_rooms, i, merit_no) != NULL) return ALLOC_OK;   // own invitation
    if (alloc_free_beds(a, room) > 0) return ALLOC_OK;
    // Only held beds are left in the whole hostel: a real student beats an invitation
    return total_free_beds(a) == 0 ? ALLOC_OK : ERR_ROOM_HELD;
}

bool alloc_can_take(allocation *a, unsigned int merit_no, int room) {
    return check_room(a, merit_no, room) == ALLOC_OK;
}

/* ---------- changes: each one either happens completely or not at all ---------- */

// Drops the student's own invitations and, if only held beds are left, the newest hold
static void make_space(allocation *a, unsigned int merit_no, int room) {
    int i = room_index(a, room);
    if (find_in_bucket(a->hold_rooms, i, merit_no) == NULL && alloc_free_beds(a, room) == 0) {
        student_node *last = a->hold_rooms->table[i];
        while (last->next != NULL) last = last->next;
        remove_from_bucket(a->hold_rooms, i, last->merit_no);
    }
    remove_from_hash(a->hold_rooms, merit_no);
}

alloc_result alloc_assign(allocation *a, unsigned int merit_no, int room) {
    student_node *s = search_merit(&a->students, merit_no);
    if (s == NULL) return ERR_NO_STUDENT;
    if (s->status != ST_PENDING && s->status != ST_WAITING) return ERR_WRONG_STATUS;
    int seat = find_seat(a, s);
    if (seat == -1) return ERR_NO_SEAT;
    alloc_result r = check_room(a, merit_no, room);
    if (r != ALLOC_OK) return r;

    remember(a, alloc_serialize(a));
    make_space(a, merit_no, room);
    remove_from_queue(&a->waiting_list, merit_no);
    place(a, s, seat, room);
    return ALLOC_OK;
}

// Another room, same seat. Invitations to the old room are withdrawn.
alloc_result alloc_change_room(allocation *a, unsigned int merit_no, int room) {
    student_node *s = search_merit(&a->students, merit_no);
    if (s == NULL) return ERR_NO_STUDENT;
    if (s->status != ST_ALLOCATED || s->room_no == room) return ERR_WRONG_STATUS;
    alloc_result r = check_room(a, merit_no, room);
    if (r != ALLOC_OK) return r;

    remember(a, alloc_serialize(a));
    release_holds_by(a, merit_no);
    remove_from_hash(a->fixed_rooms, merit_no);
    if (count_in_bucket(a->hold_rooms, room_index(a, room)) > 0) make_space(a, merit_no, room);
    s->room_no = room;
    append_to_hash(a->fixed_rooms, room_index(a, room), info_from_merit_no(&a->students, merit_no));
    return ALLOC_OK;
}

// Shared by waitlist, decline, skip and cancel: the student gives up everything they had
static alloc_result move_to(allocation *a, student_node *s, student_status status) {
    remember(a, alloc_serialize(a));
    if (s->status == ST_ALLOCATED) {
        remove_from_stack(&a->seats[s->seat], s->merit_no);
        remove_from_hash(a->fixed_rooms, s->merit_no);
        release_holds_by(a, s->merit_no);
    }
    remove_from_hash(a->hold_rooms, s->merit_no);
    remove_from_queue(&a->waiting_list, s->merit_no);
    s->room_no = -1;
    s->seat = -1;
    s->status = status;
    if (status == ST_WAITING) enqueue(&a->waiting_list, s);
    return ALLOC_OK;
}

alloc_result alloc_waitlist(allocation *a, unsigned int merit_no) {
    student_node *s = search_merit(&a->students, merit_no);
    if (s == NULL) return ERR_NO_STUDENT;
    if (s->status != ST_PENDING || alloc_seat_available(a, s)) return ERR_WRONG_STATUS;
    return move_to(a, s, ST_WAITING);
}

alloc_result alloc_decline(allocation *a, unsigned int merit_no) {
    student_node *s = search_merit(&a->students, merit_no);
    if (s == NULL) return ERR_NO_STUDENT;
    if (s->status != ST_PENDING && s->status != ST_WAITING) return ERR_WRONG_STATUS;
    return move_to(a, s, ST_DECLINED);
}

alloc_result alloc_skip(allocation *a, unsigned int merit_no) {
    student_node *s = search_merit(&a->students, merit_no);
    if (s == NULL) return ERR_NO_STUDENT;
    if (s->status != ST_PENDING && s->status != ST_WAITING) return ERR_WRONG_STATUS;
    return move_to(a, s, ST_SKIPPED);
}

alloc_result alloc_recall(allocation *a, unsigned int merit_no) {
    student_node *s = search_merit(&a->students, merit_no);
    if (s == NULL) return ERR_NO_STUDENT;
    if (s->status != ST_SKIPPED && s->status != ST_DECLINED) return ERR_WRONG_STATUS;
    return move_to(a, s, ST_PENDING);
}

alloc_result alloc_cancel(allocation *a, unsigned int merit_no) {
    student_node *s = search_merit(&a->students, merit_no);
    if (s == NULL) return ERR_NO_STUDENT;
    if (s->status != ST_ALLOCATED) return ERR_WRONG_STATUS;
    return move_to(a, s, ST_DECLINED);
}

alloc_result alloc_invite(allocation *a, unsigned int inviter, unsigned int invitee, long long now) {
    student_node *from = search_merit(&a->students, inviter);
    student_node *to = search_merit(&a->students, invitee);
    if (from == NULL || to == NULL) return ERR_NO_STUDENT;
    if (from->status != ST_ALLOCATED) return ERR_WRONG_STATUS;
    if (invitee <= inviter) return ERR_NOT_LOWER_MERIT;
    if (to->status != ST_PENDING) return ERR_WRONG_STATUS;

    int i = room_index(a, from->room_no);
    if (find_in_bucket(a->hold_rooms, i, invitee) != NULL) return ERR_ALREADY_INVITED;
    int sent = 0;
    for (int b = 0; b < a->hold_rooms->size; b++)
        for (student_node *s = a->hold_rooms->table[b]; s != NULL; s = s->next)
            if (s->invited_by == inviter) sent++;
    if (sent >= MAX_INVITES) return ERR_INVITE_LIMIT;
    if (count_in_bucket(a->fixed_rooms, i) >= ROOM_CAPACITY) return ERR_ROOM_FULL;
    if (alloc_free_beds(a, from->room_no) == 0) return ERR_ROOM_HELD;

    remember(a, alloc_serialize(a));
    student_node *hold = info_from_merit_no(&a->students, invitee);
    hold->invited_by = inviter;
    hold->hold_expires = a->cfg.hold_hours > 0 ? now + a->cfg.hold_hours * 3600LL : 0;
    append_to_hash(a->hold_rooms, i, hold);
    return ALLOC_OK;
}

alloc_result alloc_reject_invite(allocation *a, unsigned int merit_no, int room) {
    int i = room_index(a, room);
    if (i == -1) return ERR_BAD_ROOM;
    if (find_in_bucket(a->hold_rooms, i, merit_no) == NULL) return ERR_WRONG_STATUS;
    remember(a, alloc_serialize(a));
    remove_from_bucket(a->hold_rooms, i, merit_no);
    return ALLOC_OK;
}

alloc_result alloc_swap(allocation *a, int room_a, int room_b) {
    if (room_index(a, room_a) == -1 || room_index(a, room_b) == -1) return ERR_BAD_ROOM;
    remember(a, alloc_serialize(a));
    swap_rooms(a->fixed_rooms, room_a, room_b);
    swap_rooms(a->hold_rooms, room_a, room_b);   // invitations move with the inviter
    for (student_node *s = a->students.head; s != NULL; s = s->next) {
        if (s->room_no == room_a) s->room_no = room_b;
        else if (s->room_no == room_b) s->room_no = room_a;
    }
    return ALLOC_OK;
}

alloc_result alloc_start_final_round(allocation *a) {
    if (a->final_round) return ERR_WRONG_STATUS;
    for (student_node *s = a->students.head; s != NULL; s = s->next)
        if (s->status == ST_PENDING) return ERR_STILL_PENDING;
    remember(a, alloc_serialize(a));
    a->final_round = true;
    return ALLOC_OK;
}

void alloc_expire_holds(allocation *a, long long now) {
    for (int i = 0; i < a->hold_rooms->size; i++) {
        student_node *s = a->hold_rooms->table[i];
        while (s != NULL) {
            student_node *next = s->next;
            if (s->hold_expires != 0 && s->hold_expires <= now)
                remove_from_bucket(a->hold_rooms, i, s->merit_no);
            s = next;
        }
    }
}

/* ---------- saving ----------
   HOSTEL-STATE 1
   floors rooms seats[3] reserved[3] hold_hours final_round
   students <n>   then: mis status room seat        (merit order)
   waiting <n>    then: mis                         (queue order)
   holds <n>      then: room mis inviter_mis expires                */

typedef struct { char *text; size_t len, cap; } text_buffer;

static void add(text_buffer *b, const char *format, ...) {
    char line[256];
    va_list args;
    va_start(args, format);
    int n = vsnprintf(line, sizeof line, format, args);
    va_end(args);
    if (b->text == NULL && b->cap > 0) return;    // an earlier allocation failed
    if (b->len + n + 1 > b->cap) {
        b->cap = (b->cap + n + 1) * 2;
        char *bigger = realloc(b->text, b->cap);
        if (bigger == NULL) free(b->text);
        b->text = bigger;
        if (bigger == NULL) return;
    }
    memcpy(b->text + b->len, line, n + 1);
    b->len += n;
}

char *alloc_serialize(allocation *a) {
    text_buffer b = {NULL, 0, 0};
    const alloc_config *c = &a->cfg;
    add(&b, "%s\n%d %d %d %d %d %d %d %d %d %d\n", STATE_HEADER, c->floors, c->rooms_per_floor,
        c->seats[0], c->seats[1], c->seats[2], c->reserved[0], c->reserved[1], c->reserved[2],
        c->hold_hours, a->final_round ? 1 : 0);

    add(&b, "students %d\n", a->student_count);
    for (student_node *s = a->students.head; s != NULL; s = s->next)
        add(&b, "%llu %d %d %d\n", s->mis, (int)s->status, s->room_no, s->seat);

    int n = 0;
    for (queue_node *q = a->waiting_list.front; q != NULL; q = q->next) n++;
    add(&b, "waiting %d\n", n);
    for (queue_node *q = a->waiting_list.front; q != NULL; q = q->next) add(&b, "%llu\n", q->student->mis);

    n = 0;
    for (int i = 0; i < a->hold_rooms->size; i++) n += count_in_bucket(a->hold_rooms, i);
    add(&b, "holds %d\n", n);
    for (int i = 0; i < a->hold_rooms->size; i++)
        for (student_node *s = a->hold_rooms->table[i]; s != NULL; s = s->next) {
            student_node *inviter = search_merit(&a->students, s->invited_by);
            add(&b, "%d %llu %llu %lld\n", reverse_hash_function(i, c->rooms_per_floor), s->mis,
                inviter ? inviter->mis : 0ULL, s->hold_expires);
        }
    return b.text;
}

static bool parse_config(const char **p, alloc_config *c, int *final_round) {
    int used = 0;
    if (strncmp(*p, STATE_HEADER "\n", strlen(STATE_HEADER) + 1) != 0) return false;
    *p += strlen(STATE_HEADER) + 1;
    if (sscanf(*p, "%d %d %d %d %d %d %d %d %d %d%n", &c->floors, &c->rooms_per_floor,
               &c->seats[0], &c->seats[1], &c->seats[2], &c->reserved[0], &c->reserved[1], &c->reserved[2],
               &c->hold_hours, final_round, &used) != 10) return false;
    *p += used;
    return alloc_check_config(c) == NULL;
}

alloc_result alloc_read_config(const char *text, alloc_config *cfg) {
    int final_round;
    return parse_config(&text, cfg, &final_round) ? ALLOC_OK : ERR_BAD_STATE;
}

// Fills an empty allocation from text, checking every rule on the way
static bool load_into(allocation *a, const char *p) {
    int n, used;
    if (sscanf(p, " students %d%n", &n, &used) != 1 || n != a->student_count) return false;
    p += used;
    for (int i = 0; i < n; i++) {
        unsigned long long mis;
        int status, room, seat;
        if (sscanf(p, "%llu %d %d %d%n", &mis, &status, &room, &seat, &used) != 4) return false;
        p += used;
        student_node *s = search_student(&a->students, mis);
        if (s == NULL || s->status != ST_PENDING) return false;
        if (status < ST_PENDING || status > ST_SKIPPED) return false;
        s->status = status;
        if (status == ST_ALLOCATED) {
            if (seat < 0 || seat >= BRANCH_COUNT * 2 || room_index(a, room) == -1) return false;
            if (seat % 2 == 1 && !is_reserved(s)) return false;
            if (!place(a, s, seat, room)) return false;
        }
    }

    if (sscanf(p, " waiting %d%n", &n, &used) != 1) return false;
    p += used;
    int waiting = 0, listed = 0;
    for (student_node *s = a->students.head; s != NULL; s = s->next) waiting += s->status == ST_WAITING;
    if (n != waiting) return false;
    for (; listed < n; listed++) {
        unsigned long long mis;
        if (sscanf(p, "%llu%n", &mis, &used) != 1) return false;
        p += used;
        student_node *s = search_student(&a->students, mis);
        if (s == NULL || s->status != ST_WAITING) return false;
        for (queue_node *q = a->waiting_list.front; q != NULL; q = q->next)
            if (q->student == s) return false;
        enqueue(&a->waiting_list, s);
    }

    if (sscanf(p, " holds %d%n", &n, &used) != 1) return false;
    p += used;
    for (int i = 0; i < n; i++) {
        int room;
        unsigned long long mis, inviter_mis;
        long long expires;
        if (sscanf(p, "%d %llu %llu %lld%n", &room, &mis, &inviter_mis, &expires, &used) != 4) return false;
        p += used;
        student_node *s = search_student(&a->students, mis);
        student_node *inviter = search_student(&a->students, inviter_mis);
        if (s == NULL || s->status != ST_PENDING || inviter == NULL || inviter->room_no != room) return false;
        if (alloc_free_beds(a, room) == 0) return false;
        student_node *hold = info_from_merit_no(&a->students, s->merit_no);
        hold->invited_by = inviter->merit_no;
        hold->hold_expires = expires;
        append_to_hash(a->hold_rooms, room_index(a, room), hold);
    }
    return true;
}

alloc_result alloc_restore(allocation *a, const char *text) {
    alloc_config cfg;
    int final_round;
    if (!parse_config(&text, &cfg, &final_round)) return ERR_BAD_STATE;

    // Build the restored session on the side, so a damaged file can't half-change this one
    student_node_dll roster;
    init_dll(&roster);
    for (student_node *s = a->students.head; s != NULL; s = s->next) {
        student_node copy = *s;
        copy.status = ST_PENDING;
        copy.room_no = -1;
        copy.seat = -1;
        insert_end_dll(&roster, copy);
    }
    allocation *fresh = alloc_create(&cfg, roster);
    if (fresh == NULL) {
        free_dll(&roster);
        return ERR_BAD_STATE;
    }
    fresh->final_round = final_round != 0;
    if (!load_into(fresh, text)) {
        alloc_free(fresh);
        return ERR_BAD_STATE;
    }

    allocation old = *a;
    *a = *fresh;
    memcpy(a->undo, old.undo, sizeof old.undo);
    a->undo_count = old.undo_count;
    old.undo_count = 0;
    *fresh = old;
    alloc_free(fresh);
    return ALLOC_OK;
}

// Writes a temporary file first, so a crash while saving can't destroy the last good save
static alloc_result write_file(const char *filename, const char *text) {
    char temp[512];
    snprintf(temp, sizeof temp, "%s.tmp", filename);
    FILE *f = fopen(temp, "wb");
    if (f == NULL) return ERR_FILE;
    bool ok = fputs(text, f) >= 0;
    ok = fclose(f) == 0 && ok;
    if (!ok) {
        remove(temp);
        return ERR_FILE;
    }
#ifdef _WIN32
    remove(filename);    // Windows won't rename over an existing file
#endif
    return rename(temp, filename) == 0 ? ALLOC_OK : ERR_FILE;
}

alloc_result alloc_save(allocation *a, const char *filename) {
    char *text = alloc_serialize(a);
    if (text == NULL) return ERR_FILE;
    alloc_result r = write_file(filename, text);
    free(text);
    return r;
}

char *alloc_read_file(const char *filename) {
    FILE *f = fopen(filename, "rb");
    if (f == NULL) return NULL;
    text_buffer b = {NULL, 0, 0};
    char line[200];
    while (fgets(line, sizeof line, f)) add(&b, "%s", line);
    fclose(f);
    if (b.text == NULL) add(&b, "");   // empty file: exists, but not a valid session
    return b.text;
}

alloc_result alloc_export_csv(allocation *a, const char *filename) {
    text_buffer b = {NULL, 0, 0};
    add(&b, "merit_no,name,mis,branch,category,room\n");
    for (student_node *s = a->students.head; s != NULL; s = s->next)
        if (s->status == ST_ALLOCATED)
            add(&b, "%u,%s,%llu,%s,%s,%d\n", s->merit_no, s->name, s->mis, s->branch, s->category, s->room_no);
    if (b.text == NULL) return ERR_FILE;
    alloc_result r = write_file(filename, b.text);
    free(b.text);
    return r;
}
