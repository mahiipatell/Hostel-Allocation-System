#ifndef HASH_H
#define HASH_H

#include <stdbool.h>
#include "setting_up.h"

// One bucket per room; the students in a room are chained in the bucket
typedef struct hash_table {
    student_node **table;
    int size;               // number of rooms
    int floors;
    int rooms_per_floor;
} hash_table;

hash_table *create_hash_table(int size, int floors, int rooms_per_floor);
void free_hash_table(hash_table *ht);

int hash_function(int room_number, int floors, int rooms_per_floor);  // room -> index, -1 if invalid
int reverse_hash_function(int index, int rooms_per_floor);            // index -> room

int count_in_bucket(hash_table *ht, int index);
student_node *find_in_bucket(hash_table *ht, int index, unsigned int merit_no);

// Returns 1, or -1 if the index is invalid, the node is NULL or the room is full
int append_to_hash(hash_table *ht, int index, student_node *node);
bool remove_from_bucket(hash_table *ht, int index, unsigned int merit_no);
void remove_from_hash(hash_table *ht, unsigned int merit_no);         // from every room
bool swap_rooms(hash_table *ht, int room_a, int room_b);

#endif  // HASH_H
