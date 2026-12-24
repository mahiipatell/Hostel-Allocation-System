#include "../include/setting_up.h"

static const char *BRANCHES[BRANCH_COUNT] = {"computer", "mechanical", "electrical"};

int branch_index(const char *branch) {
    for (int i = 0; i < BRANCH_COUNT; i++)
        if (strcmp(branch, BRANCHES[i]) == 0) return i;
    return -1;
}

void calculate_statistics(student_node *students, int count, const char *branch, float *mean, float *stddev) {
    double sum = 0.0;
    int n = 0;
    *mean = 0.0f;
    *stddev = 0.0f;

    for (int i = 0; i < count; i++) {
        if (strcmp(students[i].branch, branch) == 0) {
            sum += students[i].cgpa;
            n++;
        }
    }
    if (n == 0) return;
    double avg = sum / n;

    sum = 0.0;
    for (int i = 0; i < count; i++)
        if (strcmp(students[i].branch, branch) == 0) sum += pow(students[i].cgpa - avg, 2);
    *mean = (float)avg;
    *stddev = (float)sqrt(sum / n);
}

// Reads one CSV line into the next free slot. Returns NULL if it was added,
// otherwise what is wrong with it.
const char *add_student(student_node *students, int *count, const char *line) {
    if (*count == MAX_STUDENTS) return "the list is full";
    student_node s;
    memset(&s, 0, sizeof s);
    char extra;
    if (sscanf(line, "%*[^,],%99[^,],%llu,%14[^,],%14[^,],%f %c",
               s.name, &s.mis, s.branch, s.category, &s.cgpa, &extra) != 5)
        return "expected serial,name,MIS,branch,category,cgpa";
    if (branch_index(s.branch) == -1) return "branch must be computer, mechanical or electrical";
    if (strcmp(s.category, "open") != 0 && strcmp(s.category, "reserved") != 0)
        return "category must be open or reserved";
    if (!(s.cgpa >= 0 && s.cgpa <= 10)) return "cgpa must be between 0 and 10";
    for (int i = 0; i < *count; i++)
        if (students[i].mis == s.mis) return "this MIS is already in the file";
    s.room_no = -1;
    s.seat = -1;
    students[(*count)++] = s;
    return NULL;
}

// Bad lines are reported and left out, not guessed at
int read_students(const char *filename, student_node *students) {
    FILE *file = fopen(filename, "r");
    if (!file) {
        perror(filename);
        return 0;
    }
    char line[512];
    int count = 0, line_no = 0;
    while (fgets(line, sizeof line, file)) {
        line_no++;
        if (line[strspn(line, " \t\r\n")] == '\0') continue;   // blank line
        const char *problem = add_student(students, &count, line);
        if (problem) fprintf(stderr, "%s line %d skipped: %s\n", filename, line_no, problem);
    }
    fclose(file);
    return count;
}

void calculate_weighted_cgpa(student_node *students, int count) {
    for (int b = 0; b < BRANCH_COUNT; b++) {
        float mean, stddev;
        calculate_statistics(students, count, BRANCHES[b], &mean, &stddev);
        for (int i = 0; i < count; i++)
            if (strcmp(students[i].branch, BRANCHES[b]) == 0)
                students[i].weighted_cgpa = stddev > 0 ? (students[i].cgpa - mean) / stddev : 0;
    }
}

// Highest weighted CGPA first; equal scores go by name, then MIS
int compare_students(const void *a, const void *b) {
    const student_node *x = a, *y = b;
    if (x->weighted_cgpa != y->weighted_cgpa) return x->weighted_cgpa < y->weighted_cgpa ? 1 : -1;
    int by_name = strcmp(x->name, y->name);
    if (by_name != 0) return by_name;
    return (x->mis > y->mis) - (x->mis < y->mis);
}

void rank_students(student_node *students, int count) {
    calculate_weighted_cgpa(students, count);
    qsort(students, count, sizeof(student_node), compare_students);
    for (int i = 0; i < count; i++) students[i].merit_no = i + 1;
}

int write_students(const char *filename, student_node *students, int count) {
    FILE *file = fopen(filename, "w");
    if (!file) {
        perror(filename);
        return 0;
    }
    for (int i = 0; i < count; i++)
        fprintf(file, "%u,%s,%llu,%s,%s,%.2f,%f\n",
                students[i].merit_no, students[i].name, students[i].mis,
                students[i].branch, students[i].category, students[i].cgpa, students[i].weighted_cgpa);
    return fclose(file) == 0;
}
