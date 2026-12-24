#ifndef STACK_H
#define STACK_H

#include <stdbool.h>
#include "setting_up.h"

// Seat counter for one branch + category: full when every seat is taken
typedef struct stack {
    student_node *student_stack;
    int top;
    int max_size;
} stack;

void init_stack(stack *s, int size);
void free_stack(stack *s);
int is_stack_full(stack *s);
int is_empty_stack(stack *s);
bool push(stack *s, student_node sn);
bool pop(stack *s, student_node *out);
bool remove_from_stack(stack *s, unsigned int merit_no);  // frees a seat, keeps the order

#endif // STACK_H
