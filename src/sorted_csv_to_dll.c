#include "../include/linked_list.h"

student_node_dll create_dll_from_csv(const char *filename) {
    student_node_dll list;
    init_dll(&list);
    FILE *file = fopen(filename, "r");
    if (!file) {
        perror(filename);
        return list;
    }

    student_node s;
    memset(&s, 0, sizeof s);
    s.room_no = -1;
    s.seat = -1;
    while (fscanf(file, "%u,%99[^,],%llu,%14[^,],%14[^,],%f,%f\n",
                  &s.merit_no, s.name, &s.mis, s.branch, s.category, &s.cgpa, &s.weighted_cgpa) == 7)
        insert_end_dll(&list, s);

    fclose(file);
    return list;
}
