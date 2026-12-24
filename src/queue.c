#include "../include/queue.h"

void init_queue(queue *q) {
    q->front = NULL;
    q->rear = NULL;
}

bool is_empty_queue(queue *q) { return q->front == NULL; }

bool enqueue(queue *q, student_node *value) {
    queue_node *node = malloc(sizeof(queue_node));
    if (node == NULL) return false;
    node->student = value;
    node->next = NULL;
    node->prev = q->rear;
    if (is_empty_queue(q)) q->front = node;
    else q->rear->next = node;
    q->rear = node;
    return true;
}

static void unlink_node(queue *q, queue_node *node) {
    if (node->prev != NULL) node->prev->next = node->next;
    else q->front = node->next;
    if (node->next != NULL) node->next->prev = node->prev;
    else q->rear = node->prev;
    free(node);
}

student_node *dequeue(queue *q, bool *success) {
    *success = !is_empty_queue(q);
    if (!*success) return NULL;
    student_node *value = q->front->student;
    unlink_node(q, q->front);
    return value;
}

bool remove_from_queue(queue *q, unsigned int merit_no) {
    for (queue_node *n = q->front; n != NULL; n = n->next) {
        if (n->student->merit_no == merit_no) {
            unlink_node(q, n);
            return true;
        }
    }
    return false;
}

void free_queue(queue *q) {
    while (!is_empty_queue(q)) unlink_node(q, q->front);
}
