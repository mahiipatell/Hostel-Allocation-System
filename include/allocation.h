#ifndef ALLOCATION_H
#define ALLOCATION_H

#include <stdbool.h>
#include "setting_up.h"
#include "hash.h"
#include "linked_list.h"
#include "queue.h"
#include "stack.h"

/* The allocation engine. No printing and no keyboard input in here, so the
   terminal program, the tests and a web version can all use the same rules. */

#define MAX_INVITES 2
#define UNDO_LIMIT 50

typedef struct {
    int floors;                   // 1-9
    int rooms_per_floor;          // 1-20
    int seats[BRANCH_COUNT];      // total seats per branch, reserved included
    int reserved[BRANCH_COUNT];
    int hold_hours;               // roommate invitations lapse after this, 0 = never
} alloc_config;

typedef enum {
    ALLOC_OK,
    ERR_NO_STUDENT,       // merit number does not exist
    ERR_WRONG_STATUS,     // e.g. allotting a room to someone who already has one
    ERR_NO_SEAT,          // branch quota is full
    ERR_BAD_ROOM,         // room number does not exist
    ERR_ROOM_FULL,        // three people already live there
    ERR_ROOM_HELD,        // the free beds are held for invited roommates
    ERR_NOT_LOWER_MERIT,  // can only invite someone ranked below you
    ERR_ALREADY_INVITED,
    ERR_INVITE_LIMIT,
    ERR_STILL_PENDING,    // final round needs everyone to have been called
    ERR_NOTHING_TO_UNDO,
    ERR_BAD_STATE,        // saved data is damaged or belongs to another roster
    ERR_FILE
} alloc_result;

typedef struct {
    alloc_config cfg;
    bool final_round;                 // unused seats are open to every branch
    student_node_dll students;        // merit order, owns the student records
    int student_count;
    hash_table *fixed_rooms;          // copies of allotted students
    hash_table *hold_rooms;           // copies of invited students
    stack seats[BRANCH_COUNT * 2];    // branch * 2 = open, branch * 2 + 1 = reserved
    queue waiting_list;
    char *undo[UNDO_LIMIT];
    int undo_count;
} allocation;

// Returns NULL if the setup is usable, otherwise a message saying what is wrong
const char *alloc_check_config(const alloc_config *cfg);
const char *alloc_message(alloc_result r);

// Takes ownership of the list. Returns NULL if the setup is not usable.
allocation *alloc_create(const alloc_config *cfg, student_node_dll students);
void alloc_free(allocation *a);

// Who should be called now: waiting students whose seat has opened up come first,
// then the next student in merit order. NULL when nobody can be called.
student_node *alloc_next(allocation *a, long long now);
bool alloc_seat_available(allocation *a, const student_node *s);

int alloc_free_beds(allocation *a, int room);                 // not lived in and not held
bool alloc_can_take(allocation *a, unsigned int merit_no, int room);

alloc_result alloc_assign(allocation *a, unsigned int merit_no, int room);
alloc_result alloc_change_room(allocation *a, unsigned int merit_no, int room);
alloc_result alloc_waitlist(allocation *a, unsigned int merit_no);
alloc_result alloc_decline(allocation *a, unsigned int merit_no);
alloc_result alloc_skip(allocation *a, unsigned int merit_no);
alloc_result alloc_recall(allocation *a, unsigned int merit_no);
alloc_result alloc_cancel(allocation *a, unsigned int merit_no);
alloc_result alloc_invite(allocation *a, unsigned int inviter, unsigned int invitee, long long now);
alloc_result alloc_reject_invite(allocation *a, unsigned int merit_no, int room);
alloc_result alloc_swap(allocation *a, int room_a, int room_b);
alloc_result alloc_start_final_round(allocation *a);
void alloc_expire_holds(allocation *a, long long now);

alloc_result alloc_undo(allocation *a);

// Whole session as text (caller frees). Restore changes nothing if it fails.
char *alloc_serialize(allocation *a);
alloc_result alloc_restore(allocation *a, const char *text);
alloc_result alloc_read_config(const char *text, alloc_config *cfg);

alloc_result alloc_save(allocation *a, const char *filename);
char *alloc_read_file(const char *filename);                  // NULL if missing, caller frees
alloc_result alloc_export_csv(allocation *a, const char *filename);

#endif // ALLOCATION_H
