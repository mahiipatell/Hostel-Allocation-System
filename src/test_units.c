#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "../include/setting_up.h"
#include "../include/hash.h"
#include "../include/linked_list.h"
#include "../include/queue.h"
#include "../include/stack.h"
#include "../include/allocation.h"

int tests_run = 0;
int tests_passed = 0;

#define TEST(name) printf("Testing %-52s", name); tests_run++
#define PASS() printf("PASS\n"); tests_passed++
#define FAIL(msg) printf("FAIL — %s\n", msg)

// ─── HASH TABLE TESTS ───────────────────────────────────────

void test_hash_create() {
    TEST("hash table creation");
    hash_table *ht = create_hash_table(60, 3, 20);
    assert(ht != NULL);
    assert(ht->size == 60);
    assert(ht->floors == 3);
    assert(ht->rooms_per_floor == 20);
    PASS();
}

void test_hash_function() {
    TEST("hash_function valid rooms");
    assert(hash_function(101, 3, 20) == 0);
    assert(hash_function(120, 3, 20) == 19);
    assert(hash_function(201, 3, 20) == 20);
    assert(hash_function(301, 3, 20) == 40);
    assert(hash_function(320, 3, 20) == 59);
    PASS();
}

void test_hash_function_invalid() {
    TEST("hash_function invalid rooms");
    assert(hash_function(999, 3, 20) == -1);
    assert(hash_function(0,   3, 20) == -1);
    assert(hash_function(121, 3, 20) == -1);
    PASS();
}

void test_reverse_hash() {
    TEST("reverse_hash_function");
    assert(reverse_hash_function(0,  20) == 101);
    assert(reverse_hash_function(19, 20) == 120);
    assert(reverse_hash_function(20, 20) == 201);
    assert(reverse_hash_function(40, 20) == 301);
    PASS();
}

void test_append_and_search() {
    TEST("append_to_hash and search_by_merit_no");
    hash_table *fixed = create_hash_table(60, 3, 20);

    student_node *node = (student_node *)malloc(sizeof(student_node));
    node->merit_no = 1;
    strcpy(node->name, "Test Student");
    node->mis = 123456789;
    strcpy(node->branch, "computer");
    strcpy(node->category, "open");
    node->cgpa = 9.0;
    node->weighted_cgpa = 1.5;
    node->room_no = 101;
    node->next = NULL;
    node->prev = NULL;

    int index = hash_function(101, 3, 20);
    int result = append_to_hash(fixed, index, node);
    assert(result == 1);
    assert(fixed->table[index] != NULL);
    assert(fixed->table[index]->merit_no == 1);
    PASS();
}

void test_append_invalid_index() {
    TEST("append_to_hash invalid index returns -1");
    hash_table *ht = create_hash_table(60, 3, 20);
    student_node *node = (student_node *)malloc(sizeof(student_node));
    node->next = NULL; node->prev = NULL;
    int result = append_to_hash(ht, -1, node);
    assert(result == -1);
    free(node);
    PASS();
}

void test_remove_from_hash() {
    TEST("remove_from_hash");
    hash_table *ht = create_hash_table(60, 3, 20);
    student_node *node = (student_node *)malloc(sizeof(student_node));
    node->merit_no = 5;
    node->next = NULL; node->prev = NULL;
    append_to_hash(ht, 0, node);
    assert(ht->table[0] != NULL);
    remove_from_hash(ht, 5);
    assert(ht->table[0] == NULL);
    PASS();
}

void test_swap_rooms() {
    TEST("swap_rooms");
    hash_table *ht = create_hash_table(60, 3, 20);

    student_node *a = (student_node *)malloc(sizeof(student_node));
    a->merit_no = 1; a->room_no = 101;
    strcpy(a->name, "Student A");
    a->next = NULL; a->prev = NULL;

    student_node *b = (student_node *)malloc(sizeof(student_node));
    b->merit_no = 2; b->room_no = 201;
    strcpy(b->name, "Student B");
    b->next = NULL; b->prev = NULL;

    append_to_hash(ht, hash_function(101, 3, 20), a);
    append_to_hash(ht, hash_function(201, 3, 20), b);

    swap_rooms(ht, 101, 201);

    assert(ht->table[hash_function(101, 3, 20)]->merit_no == 2);
    assert(ht->table[hash_function(201, 3, 20)]->merit_no == 1);
    PASS();
}

// ─── QUEUE TESTS ────────────────────────────────────────────

void test_queue_init() {
    TEST("queue init and is_empty");
    queue q;
    init_queue(&q);
    assert(is_empty_queue(&q));
    PASS();
}

void test_queue_enqueue_dequeue() {
    TEST("queue enqueue and dequeue");
    queue q;
    init_queue(&q);

    student_node *node = (student_node *)malloc(sizeof(student_node));
    node->merit_no = 10;
    node->next = NULL; node->prev = NULL;

    enqueue(&q, node);
    assert(!is_empty_queue(&q));

    bool success;
    student_node *out = dequeue(&q, &success);
    assert(success);
    assert(out->merit_no == 10);
    assert(is_empty_queue(&q));
    PASS();
}

void test_queue_fifo_order() {
    TEST("queue FIFO order");
    queue q;
    init_queue(&q);

    student_node *a = (student_node *)malloc(sizeof(student_node));
    student_node *b = (student_node *)malloc(sizeof(student_node));
    a->merit_no = 1; a->next = NULL; a->prev = NULL;
    b->merit_no = 2; b->next = NULL; b->prev = NULL;

    enqueue(&q, a);
    enqueue(&q, b);

    bool success;
    assert(dequeue(&q, &success)->merit_no == 1);
    assert(dequeue(&q, &success)->merit_no == 2);
    PASS();
}

// ─── STACK TESTS ────────────────────────────────────────────

void test_stack_init() {
    TEST("stack init and is_empty");
    stack s;
    init_stack(&s, 5);
    assert(is_empty_stack(&s));
    assert(!is_stack_full(&s));
    PASS();
}

void test_stack_push_full() {
    TEST("stack push and is_full");
    stack s;
    init_stack(&s, 2);

    student_node a; a.merit_no = 1;
    student_node b; b.merit_no = 2;

    push(&s, a);
    assert(!is_stack_full(&s));
    push(&s, b);
    assert(is_stack_full(&s));
    PASS();
}

// ─── LINKED LIST TESTS ──────────────────────────────────────

void test_dll_insert_search() {
    TEST("DLL insert and search by MIS");
    student_node_dll dll;
    init_dll(&dll);

    student_node sn;
    sn.merit_no = 1;
    sn.mis = 999888777;
    strcpy(sn.name, "Test");
    sn.next = NULL; sn.prev = NULL;

    insert_end_dll(&dll, sn);

    student_node *found = search_student(&dll, 999888777);
    assert(found != NULL);
    assert(found->merit_no == 1);
    PASS();
}

void test_dll_search_not_found() {
    TEST("DLL search returns NULL for missing MIS");
    student_node_dll dll;
    init_dll(&dll);
    student_node *found = search_student(&dll, 000000001);
    assert(found == NULL);
    PASS();
}

// ─── FULL ALLOCATION FLOW ───────────────────────────────────

static student_node make(const char *name, unsigned long long mis, const char *branch, const char *category, float cgpa) {
    student_node s;
    memset(&s, 0, sizeof s);
    strcpy(s.name, name);
    strcpy(s.branch, branch);
    strcpy(s.category, category);
    s.mis = mis;
    s.cgpa = cgpa;
    s.room_no = s.seat = -1;
    return s;
}

// n computer students in merit order; every fourth one is reserved
static allocation *hostel(int n, alloc_config cfg) {
    student_node_dll list;
    init_dll(&list);
    for (int i = 1; i <= n; i++) {
        student_node s = make("S", 1000 + i, "computer", i % 4 == 0 ? "reserved" : "open", 9);
        s.merit_no = i;
        insert_end_dll(&list, s);
    }
    allocation *a = alloc_create(&cfg, list);
    assert(a != NULL);
    return a;
}

void test_room_limit() {
    TEST("a room never takes a 4th person");
    allocation *a = hostel(5, (alloc_config){1, 5, {10, 0, 0}, {0, 0, 0}, 0});
    for (int i = 1; i <= 3; i++) assert(alloc_assign(a, i, 101) == ALLOC_OK);
    assert(alloc_assign(a, 4, 101) == ERR_ROOM_FULL);
    assert(alloc_assign(a, 4, 102) == ALLOC_OK);
    alloc_free(a);
    PASS();
}

void test_bad_input_changes_nothing() {
    TEST("wrong rooms and merit numbers are refused");
    allocation *a = hostel(4, (alloc_config){1, 5, {10, 0, 0}, {0, 0, 0}, 0});
    assert(alloc_assign(a, 1, 999) == ERR_BAD_ROOM);
    assert(alloc_next(a, 0)->merit_no == 1);          // still has the turn
    assert(is_empty_stack(&a->seats[0]));             // and no seat was used
    assert(alloc_assign(a, 2, 101) == ALLOC_OK);
    assert(alloc_assign(a, 2, 102) == ERR_WRONG_STATUS);
    assert(alloc_invite(a, 2, 0, 0) == ERR_NO_STUDENT);
    assert(alloc_invite(a, 2, 99, 0) == ERR_NO_STUDENT);
    assert(alloc_invite(a, 2, 1, 0) == ERR_NOT_LOWER_MERIT);
    assert(alloc_invite(a, 2, 2, 0) == ERR_NOT_LOWER_MERIT);
    alloc_free(a);
    PASS();
}

void test_invitations() {
    TEST("invitations hold beds, lapse and can be refused");
    allocation *a = hostel(8, (alloc_config){1, 5, {15, 0, 0}, {0, 0, 0}, 24});
    alloc_assign(a, 1, 101);
    assert(alloc_invite(a, 1, 2, 0) == ALLOC_OK);
    assert(alloc_invite(a, 1, 2, 0) == ERR_ALREADY_INVITED);
    assert(alloc_invite(a, 1, 3, 0) == ALLOC_OK);
    assert(alloc_invite(a, 1, 4, 0) == ERR_INVITE_LIMIT);
    assert(alloc_assign(a, 4, 101) == ERR_ROOM_HELD);
    assert(alloc_assign(a, 2, 101) == ALLOC_OK);      // invited, so allowed
    assert(alloc_reject_invite(a, 3, 101) == ALLOC_OK);
    assert(alloc_assign(a, 4, 101) == ALLOC_OK);
    alloc_assign(a, 5, 102);
    alloc_invite(a, 5, 6, 0);
    alloc_expire_holds(a, 24 * 3600 - 1);
    assert(alloc_free_beds(a, 102) == 1);
    alloc_expire_holds(a, 24 * 3600);
    assert(alloc_free_beds(a, 102) == 2);
    alloc_free(a);
    PASS();
}

void test_waiting_list() {
    TEST("a cancelled seat goes to the waiting list first");
    allocation *a = hostel(5, (alloc_config){1, 5, {2, 0, 0}, {0, 0, 0}, 0});
    alloc_assign(a, 1, 101);
    alloc_assign(a, 2, 101);
    assert(alloc_waitlist(a, 3) == ALLOC_OK);
    assert(alloc_next(a, 0)->merit_no == 4);
    assert(alloc_cancel(a, 1) == ALLOC_OK);
    assert(alloc_next(a, 0)->merit_no == 3);
    assert(alloc_assign(a, 3, 102) == ALLOC_OK);
    assert(is_empty_queue(&a->waiting_list));
    assert(alloc_next(a, 0)->merit_no == 4);
    alloc_free(a);
    PASS();
}

void test_final_round() {
    TEST("final round opens other branches' seats");
    allocation *a = hostel(4, (alloc_config){1, 5, {1, 2, 0}, {0, 1, 0}, 0});
    alloc_assign(a, 1, 101);
    alloc_waitlist(a, 2);
    assert(alloc_start_final_round(a) == ERR_STILL_PENDING);
    alloc_waitlist(a, 3);
    alloc_waitlist(a, 4);
    assert(alloc_next(a, 0) == NULL);
    assert(alloc_start_final_round(a) == ALLOC_OK);
    assert(alloc_assign(a, 2, 101) == ALLOC_OK);      // mechanical open seat
    assert(alloc_assign(a, 3, 101) == ERR_NO_SEAT);   // open student, only a reserved seat left
    assert(alloc_assign(a, 4, 101) == ALLOC_OK);      // reserved student may use it
    alloc_free(a);
    PASS();
}

void test_swap_and_undo() {
    TEST("swap moves invitations too, undo restores");
    allocation *a = hostel(6, (alloc_config){2, 5, {10, 0, 0}, {0, 0, 0}, 0});
    alloc_assign(a, 1, 101);
    alloc_invite(a, 1, 3, 0);
    alloc_assign(a, 2, 201);
    char *before = alloc_serialize(a);
    assert(alloc_swap(a, 101, 201) == ALLOC_OK);
    assert(search_merit(&a->students, 1)->room_no == 201);
    assert(alloc_free_beds(a, 201) == 1);
    assert(alloc_swap(a, 101, 999) == ERR_BAD_ROOM);
    assert(alloc_undo(a) == ALLOC_OK);
    char *after = alloc_serialize(a);
    assert(strcmp(before, after) == 0);
    free(before);
    free(after);
    while (a->undo_count) assert(alloc_undo(a) == ALLOC_OK);
    assert(alloc_undo(a) == ERR_NOTHING_TO_UNDO);
    assert(alloc_next(a, 0)->merit_no == 1);
    alloc_free(a);
    PASS();
}

void test_change_room() {
    TEST("changing rooms keeps the seat, drops old invitations");
    allocation *a = hostel(8, (alloc_config){1, 5, {8, 0, 0}, {0, 0, 0}, 0});
    alloc_assign(a, 1, 101);
    alloc_invite(a, 1, 5, 0);
    for (int i = 2; i <= 4; i++) alloc_assign(a, i, 102);
    assert(alloc_change_room(a, 1, 102) == ERR_ROOM_FULL);
    assert(alloc_change_room(a, 1, 101) == ERR_WRONG_STATUS);
    assert(alloc_change_room(a, 5, 103) == ERR_WRONG_STATUS);
    assert(alloc_change_room(a, 1, 103) == ALLOC_OK);
    assert(alloc_free_beds(a, 101) == 3 && alloc_free_beds(a, 103) == 2);
    assert(a->seats[0].top + 1 == 4);
    assert(alloc_undo(a) == ALLOC_OK);
    assert(alloc_free_beds(a, 101) == 1);
    alloc_free(a);
    PASS();
}

void test_save_and_damaged_file() {
    TEST("save/load round trip, damaged data refused");
    alloc_config cfg = {1, 5, {4, 0, 0}, {1, 0, 0}, 5};
    allocation *a = hostel(6, cfg), *b = hostel(6, cfg), *other = hostel(5, cfg);
    alloc_assign(a, 1, 102);
    alloc_invite(a, 1, 5, 100);
    alloc_skip(a, 2);
    assert(alloc_save(a, "test_state.tmp") == ALLOC_OK);
    char *text = alloc_read_file("test_state.tmp");
    remove("test_state.tmp");
    assert(alloc_restore(b, text) == ALLOC_OK);
    char *copy = alloc_serialize(b);
    assert(strcmp(text, copy) == 0);
    assert(alloc_next(b, 0)->merit_no == 3);          // resumes with the right student
    assert(alloc_restore(other, text) == ERR_BAD_STATE);
    // cutting the file anywhere must never crash or change the session
    for (size_t n = 0; n + 12 < strlen(copy); n++) {
        char keep = text[n];
        text[n] = '\0';
        assert(alloc_restore(b, text) == ERR_BAD_STATE);
        text[n] = keep;
    }
    free(text);
    text = alloc_serialize(b);
    assert(strcmp(text, copy) == 0);
    free(text);
    free(copy);
    alloc_free(a);
    alloc_free(b);
    alloc_free(other);
    PASS();
}

void test_csv_input() {
    TEST("CSV: bad rows skipped, ranking, big MIS numbers");
    FILE *f = fopen("test_in.tmp", "w");
    fputs("-1,Low,612303004,computer,open,6\r\n-1,High,99912303005,computer,open,9\n\n"
          "-1,Twice,612303004,computer,open,7\n-1,Bad,1,civil,open,7\n-1,Bad,2,computer,open,11\n"
          "broken line\n-1,Alone,3,electrical,reserved,5", f);
    fclose(f);
    student_node s[10];
    printf("\n(four \"skipped\" lines are expected here) ");
    fflush(stdout);
    student_node *many = calloc(MAX_STUDENTS, sizeof *many);
    int n = read_students("test_in.tmp", many);
    assert(n == 3);
    memcpy(s, many, sizeof(student_node) * 3);
    free(many);
    rank_students(s, 3);
    assert(strcmp(s[0].name, "High") == 0 && strcmp(s[1].name, "Alone") == 0);
    write_students("test_in.tmp", s, 3);
    student_node_dll list = create_dll_from_csv("test_in.tmp");
    remove("test_in.tmp");
    assert(list.head->mis == 99912303005ULL && list.head->cgpa == 9);
    assert(list.tail->merit_no == 3);
    free_dll(&list);
    PASS();
}

// Random actions, checking after each one that no rule has been broken
static void check_rules(allocation *a) {
    int allotted = 0, seated = 0, waiting = 0, queued = 0, in_rooms = 0;
    for (student_node *s = a->students.head; s; s = s->next) {
        if (s->status == ST_ALLOCATED) {
            allotted++;
            int i = hash_function(s->room_no, a->cfg.floors, a->cfg.rooms_per_floor);
            student_node *copy = find_in_bucket(a->fixed_rooms, i, s->merit_no);
            assert(copy != NULL && copy->room_no == s->room_no);
        } else {
            assert(s->room_no == -1 && s->seat == -1);
        }
        waiting += s->status == ST_WAITING;
    }
    for (int i = 0; i < a->fixed_rooms->size; i++) {
        int in = count_in_bucket(a->fixed_rooms, i), held = count_in_bucket(a->hold_rooms, i);
        in_rooms += in;
        assert(in + held <= ROOM_CAPACITY);
        for (student_node *h = a->hold_rooms->table[i]; h; h = h->next) {
            assert(search_merit(&a->students, h->merit_no)->status == ST_PENDING);
            assert(search_merit(&a->students, h->invited_by)->room_no == reverse_hash_function(i, a->cfg.rooms_per_floor));
        }
    }
    for (int k = 0; k < BRANCH_COUNT * 2; k++) {
        assert(a->seats[k].top < a->seats[k].max_size);
        seated += a->seats[k].top + 1;
    }
    for (queue_node *q = a->waiting_list.front; q; q = q->next) queued++;
    assert(allotted == seated && allotted == in_rooms && waiting == queued);
}

void test_random_sessions() {
    TEST("40,000 random actions never break a rule");
    srand(7);
    for (int run = 0; run < 100; run++) {
        // small hostel where seats == beds, so rooms and quotas really fill up
        allocation *a = hostel(16, (alloc_config){1 + run % 2, 2, {4 + run % 2 * 3, 1, 1 + run % 2 * 3}, {1, 0, 1}, 1});
        long long now = 0;
        for (int step = 0; step < 400; step++) {
            unsigned int m = rand() % 18, n = rand() % 18;
            int room = (1 + rand() % 2) * 100 + rand() % 4;
            now += rand() % 900;
            student_node *next = alloc_next(a, now);
            if (next != NULL && rand() % 2) m = next->merit_no;
            // whoever has a seat must always find a bed
            if (next != NULL && alloc_seat_available(a, next)) {
                bool any = false;
                for (int i = 0; i < a->fixed_rooms->size; i++)
                    any |= alloc_can_take(a, next->merit_no, reverse_hash_function(i, 2));
                assert(any);
            }
            char *before = alloc_serialize(a);
            alloc_result r = ALLOC_OK;
            int action = rand() % 15;
            switch (action) {
                case 0: r = alloc_waitlist(a, m); break;
                case 1: r = alloc_decline(a, m); break;
                case 2: r = alloc_skip(a, m); break;
                case 3: r = alloc_recall(a, m); break;
                case 4: r = alloc_cancel(a, m); break;
                case 5: r = alloc_swap(a, room, 101 + rand() % 3); break;
                case 6: r = alloc_start_final_round(a); break;
                case 7: r = alloc_reject_invite(a, m, room); break;
                case 8: case 9: r = alloc_invite(a, n, m, now); break;
                case 10: alloc_undo(a); break;
                case 14: r = alloc_change_room(a, m, room); break;
                default: r = alloc_assign(a, m, room); break;
            }
            check_rules(a);
            char *after = alloc_serialize(a);
            if (r != ALLOC_OK) assert(strcmp(before, after) == 0);   // refused = unchanged
            allocation *b = hostel(16, a->cfg);
            assert(alloc_restore(b, after) == ALLOC_OK);              // every state can be saved
            alloc_free(b);
            if (action != 10 && r == ALLOC_OK) {
                assert(alloc_undo(a) == ALLOC_OK);
                char *undone = alloc_serialize(a);
                assert(strcmp(before, undone) == 0);
                free(undone);
                assert(alloc_restore(a, after) == ALLOC_OK);
            }
            free(before);
            free(after);
        }
        alloc_free(a);
    }
    PASS();
}

// ─── MAIN ───────────────────────────────────────────────────

int main() {
    printf("\n=== UNIT TESTS ===\n\n");

    // Hash table
    test_hash_create();
    test_hash_function();
    test_hash_function_invalid();
    test_reverse_hash();
    test_append_and_search();
    test_append_invalid_index();
    test_remove_from_hash();
    test_swap_rooms();

    // Queue
    test_queue_init();
    test_queue_enqueue_dequeue();
    test_queue_fifo_order();

    // Stack
    test_stack_init();
    test_stack_push_full();

    // Linked list
    test_dll_insert_search();
    test_dll_search_not_found();

    // Full flow
    test_room_limit();
    test_bad_input_changes_nothing();
    test_invitations();
    test_waiting_list();
    test_final_round();
    test_swap_and_undo();
    test_change_room();
    test_save_and_damaged_file();
    test_csv_input();
    test_random_sessions();

    printf("\n=== RESULTS: %d/%d tests passed ===\n\n", tests_passed, tests_run);
    return (tests_passed == tests_run) ? 0 : 1;
}