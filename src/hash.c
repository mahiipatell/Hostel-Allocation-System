#include "../include/hash.h"

hash_table *create_hash_table(int size, int floors, int rooms_per_floor) {
    hash_table *ht = malloc(sizeof(hash_table));
    if (ht == NULL) return NULL;
    ht->size = size;
    ht->floors = floors;
    ht->rooms_per_floor = rooms_per_floor;
    ht->table = calloc(size, sizeof(student_node *));
    if (ht->table == NULL) {
        free(ht);
        return NULL;
    }
    return ht;
}

void free_hash_table(hash_table *ht) {
    if (ht == NULL) return;
    for (int i = 0; i < ht->size; i++) {
        student_node *s = ht->table[i];
        while (s != NULL) {
            student_node *next = s->next;
            free(s);
            s = next;
        }
    }
    free(ht->table);
    free(ht);
}

// 301 -> floor 3, room 1. Works for any number of floors and rooms.
int hash_function(int room_number, int floors, int rooms_per_floor) {
    int floor_no = room_number / 100;
    int room_no = room_number % 100;
    if (floor_no < 1 || floor_no > floors) return -1;
    if (room_no < 1 || room_no > rooms_per_floor) return -1;
    return (floor_no - 1) * rooms_per_floor + (room_no - 1);
}

int reverse_hash_function(int index, int rooms_per_floor) {
    if (index < 0) return -1;
    return (index / rooms_per_floor + 1) * 100 + index % rooms_per_floor + 1;
}

int count_in_bucket(hash_table *ht, int index) {
    if (index < 0 || index >= ht->size) return 0;
    int count = 0;
    for (student_node *s = ht->table[index]; s != NULL; s = s->next) count++;
    return count;
}

student_node *find_in_bucket(hash_table *ht, int index, unsigned int merit_no) {
    if (index < 0 || index >= ht->size) return NULL;
    for (student_node *s = ht->table[index]; s != NULL; s = s->next)
        if (s->merit_no == merit_no) return s;
    return NULL;
}

int append_to_hash(hash_table *ht, int index, student_node *node) {
    if (node == NULL || index < 0 || index >= ht->size) return -1;
    if (count_in_bucket(ht, index) >= ROOM_CAPACITY) return -1;

    node->next = NULL;
    node->prev = NULL;
    if (ht->table[index] == NULL) {
        ht->table[index] = node;
        return 1;
    }
    student_node *last = ht->table[index];
    while (last->next != NULL) last = last->next;
    last->next = node;
    node->prev = last;
    return 1;
}

bool remove_from_bucket(hash_table *ht, int index, unsigned int merit_no) {
    student_node *s = find_in_bucket(ht, index, merit_no);
    if (s == NULL) return false;
    if (s->prev != NULL) s->prev->next = s->next;
    else ht->table[index] = s->next;
    if (s->next != NULL) s->next->prev = s->prev;
    free(s);
    return true;
}

void remove_from_hash(hash_table *ht, unsigned int merit_no) {
    for (int i = 0; i < ht->size; i++)
        while (remove_from_bucket(ht, i, merit_no)) {}
}

bool swap_rooms(hash_table *ht, int room_a, int room_b) {
    int a = hash_function(room_a, ht->floors, ht->rooms_per_floor);
    int b = hash_function(room_b, ht->floors, ht->rooms_per_floor);
    if (a == -1 || b == -1) return false;

    student_node *temp = ht->table[a];
    ht->table[a] = ht->table[b];
    ht->table[b] = temp;
    for (student_node *s = ht->table[a]; s != NULL; s = s->next) s->room_no = room_a;
    for (student_node *s = ht->table[b]; s != NULL; s = s->next) s->room_no = room_b;
    return true;
}
