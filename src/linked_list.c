#include "../include/linked_list.h"

void init_dll(student_node_dll *dlls) {
    dlls->head = NULL;
    dlls->tail = NULL;
}

// Adds a copy of the student at the end, O(1) thanks to the tail pointer
void insert_end_dll(student_node_dll *dlls, student_node sn) {
    student_node *node = malloc(sizeof(student_node));
    if (node == NULL) return;
    *node = sn;
    node->next = NULL;
    node->prev = dlls->tail;
    if (dlls->tail != NULL) dlls->tail->next = node;
    else dlls->head = node;
    dlls->tail = node;
}

// Unlinks a node and returns it (the caller frees it)
student_node *remove_student_node(student_node_dll *dlls, student_node *sn) {
    if (sn == NULL) return NULL;
    if (sn->prev != NULL) sn->prev->next = sn->next;
    else dlls->head = sn->next;
    if (sn->next != NULL) sn->next->prev = sn->prev;
    else dlls->tail = sn->prev;
    sn->next = sn->prev = NULL;
    return sn;
}

student_node *search_student(student_node_dll *dlls, unsigned long long int mis) {
    for (student_node *s = dlls->head; s != NULL; s = s->next)
        if (s->mis == mis) return s;
    return NULL;
}

student_node *search_merit(student_node_dll *dlls, unsigned int merit_no) {
    for (student_node *s = dlls->head; s != NULL; s = s->next)
        if (s->merit_no == merit_no) return s;
    return NULL;
}

// Standalone copy of a student for the hash tables, NULL if there is no such student
student_node *info_from_merit_no(student_node_dll *dlls, unsigned int merit_no) {
    student_node *found = search_merit(dlls, merit_no);
    if (found == NULL) return NULL;
    student_node *copy = malloc(sizeof(student_node));
    if (copy == NULL) return NULL;
    *copy = *found;
    copy->next = copy->prev = NULL;
    return copy;
}

void free_dll(student_node_dll *dlls) {
    student_node *s = dlls->head;
    while (s != NULL) {
        student_node *next = s->next;
        free(s);
        s = next;
    }
    init_dll(dlls);
}
