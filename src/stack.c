#include "../include/stack.h"

void init_stack(stack *s, int size) {
    s->student_stack = malloc((size > 0 ? size : 1) * sizeof(student_node));
    if (s->student_stack == NULL) {
        fprintf(stderr, "Memory allocation failed\n");
        exit(1);
    }
    s->top = -1;
    s->max_size = size;
}

void free_stack(stack *s) {
    free(s->student_stack);
    s->student_stack = NULL;
    s->top = -1;
    s->max_size = 0;
}

int is_stack_full(stack *s) { return s->top == s->max_size - 1; }

int is_empty_stack(stack *s) { return s->top == -1; }

bool push(stack *s, student_node sn) {
    if (is_stack_full(s)) return false;
    s->student_stack[++s->top] = sn;
    return true;
}

bool pop(stack *s, student_node *out) {
    if (is_empty_stack(s)) return false;
    *out = s->student_stack[s->top--];
    return true;
}

// Pops onto a second stack until the student is found, then pushes the rest back
bool remove_from_stack(stack *s, unsigned int merit_no) {
    stack temp;
    student_node sn;
    bool found = false;
    init_stack(&temp, s->max_size);
    while (!found && pop(s, &sn)) {
        if (sn.merit_no == merit_no) found = true;
        else push(&temp, sn);
    }
    while (pop(&temp, &sn)) push(s, sn);
    free_stack(&temp);
    return found;
}
