#ifndef QUEUE_H
#define QUEUE_H

#include <stdbool.h>
#include "setting_up.h"

typedef struct queue_node {
    student_node *student;
    struct queue_node *next;
    struct queue_node *prev;
} queue_node;

typedef struct {
    queue_node *front;
    queue_node *rear;
} queue;

void init_queue(queue *q);
bool enqueue(queue *q, student_node *value);
student_node *dequeue(queue *q, bool *success);
bool remove_from_queue(queue *q, unsigned int merit_no);  // student left the waiting list
bool is_empty_queue(queue *q);
void free_queue(queue *q);

#endif // QUEUE_H
