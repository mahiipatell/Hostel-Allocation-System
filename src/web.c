#include <stdarg.h>
#include "../include/allocation.h"

/* Thin layer between the browser and allocation.c. Every call returns or
   updates plain numbers and text; app.js draws the screens from them. */

#define EXPORT(name) __attribute__((export_name(#name))) name

static student_node roster[MAX_STUDENTS];
static int roster_count;
static allocation *session;
static char input[1 << 18];      // text coming from the page
static char *output;             // text going to the page
static size_t out_len, out_cap;

static void put(const char *format, ...) {
    char piece[512];
    va_list args;
    va_start(args, format);
    int n = vsnprintf(piece, sizeof piece, format, args);
    va_end(args);
    if (n < 0) return;
    if (n >= (int)sizeof piece) n = sizeof piece - 1;
    if (out_len + n + 1 > out_cap) {
        size_t cap = (out_cap + n + 1) * 2;
        char *bigger = realloc(output, cap);
        if (bigger == NULL) return;
        output = bigger;
        out_cap = cap;
    }
    memcpy(output + out_len, piece, n + 1);
    out_len += n;
}

static void put_string(const char *s) {   // JSON string
    put("\"");
    for (; *s; s++) {
        unsigned char c = *s;
        if (c == '"' || c == '\\') put("\\%c", c);
        else if (c < 32) put("\\u%04x", c);
        else put("%c", c);
    }
    put("\"");
}

char *EXPORT(web_input)(void) { return input; }
int EXPORT(web_input_size)(void) { return sizeof input; }

// Reads the student list in the input box and ranks it. Returns
// {"count":60,"problems":[{"line":4,"why":"..."}]}
const char *EXPORT(web_load_students)(void) {
    alloc_free(session);
    session = NULL;
    roster_count = 0;
    out_len = 0;
    put("{\"problems\":[");
    int line_no = 0, problems = 0;
    for (char *line = input; line != NULL && *line;) {
        char *end = strchr(line, '\n');
        if (end) *end = '\0';
        line_no++;
        if (line[strspn(line, " \t\r")] != '\0') {
            const char *why = strlen(line) > 500 ? "the line is too long" : add_student(roster, &roster_count, line);
            if (why) {
                put("%s{\"line\":%d,\"why\":", problems++ ? "," : "", line_no);
                put_string(why);
                put("}");
            }
        }
        line = end ? end + 1 : NULL;
    }
    rank_students(roster, roster_count);
    put("],\"count\":%d}", roster_count);
    return output;
}

static alloc_config make_config(int floors, int rooms, int s0, int s1, int s2, int r0, int r1, int r2, int hours) {
    return (alloc_config){floors, rooms, {s0, s1, s2}, {r0, r1, r2}, hours};
}

// Empty text if the setup is fine
const char *EXPORT(web_check)(int f, int r, int s0, int s1, int s2, int r0, int r1, int r2, int hours) {
    alloc_config c = make_config(f, r, s0, s1, s2, r0, r1, r2, hours);
    const char *problem = alloc_check_config(&c);
    return problem ? problem : "";
}

static bool start(const alloc_config *c) {
    student_node_dll list;
    init_dll(&list);
    for (int i = 0; i < roster_count; i++) insert_end_dll(&list, roster[i]);
    alloc_free(session);
    session = alloc_create(c, list);
    if (session == NULL) free_dll(&list);
    return session != NULL;
}

int EXPORT(web_start)(int f, int r, int s0, int s1, int s2, int r0, int r1, int r2, int hours) {
    alloc_config c = make_config(f, r, s0, s1, s2, r0, r1, r2, hours);
    return roster_count > 0 && start(&c);
}

// Continues a saved session from the text in the input box
int EXPORT(web_restore)(void) {
    alloc_config c;
    if (alloc_read_config(input, &c) != ALLOC_OK || !start(&c)) return 0;
    if (alloc_restore(session, input) == ALLOC_OK) return 1;
    alloc_free(session);
    session = NULL;
    return 0;
}

const char *EXPORT(web_save)(void) {
    static char *saved;
    free(saved);
    saved = session ? alloc_serialize(session) : NULL;
    return saved ? saved : "";
}

// Everything the screens need, as JSON
const char *EXPORT(web_state)(double now) {
    out_len = 0;
    if (session == NULL) {
        put("null");
        return output;
    }
    const alloc_config *c = &session->cfg;
    student_node *next = alloc_next(session, (long long)now);
    put("{\"floors\":%d,\"rooms\":%d,\"seats\":[%d,%d,%d],\"reserved\":[%d,%d,%d],\"finalRound\":%s,\"next\":%u,\"undo\":%d,\"taken\":[",
        c->floors, c->rooms_per_floor, c->seats[0], c->seats[1], c->seats[2], c->reserved[0], c->reserved[1],
        c->reserved[2], session->final_round ? "true" : "false", next ? next->merit_no : 0, session->undo_count);
    for (int i = 0; i < BRANCH_COUNT * 2; i++) put("%s%d", i ? "," : "", session->seats[i].top + 1);

    put("],\"students\":[");
    for (student_node *s = session->students.head; s != NULL; s = s->next) {
        float mean, stddev;
        put("%s{\"id\":%u,\"name\":", s->prev ? "," : "", s->merit_no);
        put_string(s->name);
        calculate_statistics(roster, roster_count, s->branch, &mean, &stddev);
        put(",\"mis\":\"%llu\",\"branch\":%d,\"reserved\":%s,\"cgpa\":%.2f,\"average\":%.2f,\"status\":%d,\"room\":%d}",
            s->mis, branch_index(s->branch), strcmp(s->category, "reserved") == 0 ? "true" : "false",
            s->cgpa, mean, (int)s->status, s->room_no);
    }
    put("],\"waiting\":[");
    for (queue_node *q = session->waiting_list.front; q != NULL; q = q->next)
        put("%s%u", q->prev ? "," : "", q->student->merit_no);
    put("],\"holds\":[");
    int n = 0;
    for (int i = 0; i < session->hold_rooms->size; i++)
        for (student_node *s = session->hold_rooms->table[i]; s != NULL; s = s->next)
            put("%s{\"room\":%d,\"id\":%u,\"by\":%u,\"expires\":%lld}", n++ ? "," : "",
                reverse_hash_function(i, c->rooms_per_floor), s->merit_no, s->invited_by, s->hold_expires);
    put("]}");
    return output;
}

int EXPORT(web_can_take)(int id, int room) { return session && alloc_can_take(session, id, room); }

int EXPORT(web_has_seat)(int id) {
    student_node *s = session ? search_merit(&session->students, id) : NULL;
    return s != NULL && alloc_seat_available(session, s);
}

// One entry for every action, so the page has a single place to call. 0 = done.
enum { ASSIGN, CHANGE, WAITLIST, DECLINE, SKIP, RECALL, CANCEL, INVITE, REJECT, SWAP, FINAL_ROUND, UNDO };

int EXPORT(web_do)(int action, int a, int b, double now) {
    if (session == NULL) return ERR_BAD_STATE;
    switch (action) {
        case ASSIGN:      return alloc_assign(session, a, b);
        case CHANGE:      return alloc_change_room(session, a, b);
        case WAITLIST:    return alloc_waitlist(session, a);
        case DECLINE:     return alloc_decline(session, a);
        case SKIP:        return alloc_skip(session, a);
        case RECALL:      return alloc_recall(session, a);
        case CANCEL:      return alloc_cancel(session, a);
        case INVITE:      return alloc_invite(session, a, b, (long long)now);
        case REJECT:      return alloc_reject_invite(session, a, b);
        case SWAP:        return alloc_swap(session, a, b);
        case FINAL_ROUND: return alloc_start_final_round(session);
        case UNDO:        return alloc_undo(session);
    }
    return ERR_BAD_STATE;
}

const char *EXPORT(web_message)(int result) { return alloc_message((alloc_result)result); }
