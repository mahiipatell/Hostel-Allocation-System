#ifndef SETTING_UP_H
#define SETTING_UP_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define MAX_STUDENTS 1000
#define BRANCH_COUNT 3      // computer, mechanical, electrical
#define ROOM_CAPACITY 3     // beds in every room

// Where a student is in the allocation process
typedef enum {
    ST_PENDING,     // not called yet
    ST_ALLOCATED,   // has a room
    ST_WAITING,     // branch quota was full, in the waiting list
    ST_DECLINED,    // does not want hostel, or gave the room up
    ST_SKIPPED      // failed the MIS check, can be recalled by the admin
} student_status;

typedef struct student_node {
    unsigned int merit_no;       // 1 = highest merit
    char name[100];
    unsigned long long int mis;
    char branch[15];
    char category[15];           // "open" or "reserved"
    float cgpa;
    float weighted_cgpa;         // z-score within the branch
    int room_no;                 // -1 until a room is allotted
    student_status status;
    int seat;                    // which quota stack the student sits in, -1 if none
    unsigned int invited_by;     // hold table only: merit no of the inviter
    long long hold_expires;      // hold table only: 0 = never
    struct student_node *next;
    struct student_node *prev;
} student_node;

typedef struct student_node_dll {
    student_node *head;
    student_node *tail;
} student_node_dll;

// student_data.csv -> ranked array -> sorted_students.csv
int branch_index(const char *branch);   // -1 if the branch is unknown
void calculate_statistics(student_node *students, int count, const char *branch, float *mean, float *stddev);
const char *add_student(student_node *students, int *count, const char *line);  // NULL = added
int read_students(const char *filename, student_node *students);
void calculate_weighted_cgpa(student_node *students, int count);
int compare_students(const void *a, const void *b);
void rank_students(student_node *students, int count);
int write_students(const char *filename, student_node *students, int count);

// sorted_students.csv -> doubly linked list in merit order
student_node_dll create_dll_from_csv(const char *filename);

#endif  // SETTING_UP_H
