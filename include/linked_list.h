#ifndef LINKED_LIST_H
#define LINKED_LIST_H

#include "setting_up.h"

void init_dll(student_node_dll *dlls);
void insert_end_dll(student_node_dll *dlls, student_node sn);
student_node *remove_student_node(student_node_dll *dlls, student_node *sn);
student_node *search_student(student_node_dll *dlls, unsigned long long int mis);
student_node *search_merit(student_node_dll *dlls, unsigned int merit_no);
student_node *info_from_merit_no(student_node_dll *dlls, unsigned int merit_no); // returns a copy
void free_dll(student_node_dll *dlls);

#endif // LINKED_LIST_H
