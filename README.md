# Hostel Allocation System

A merit-based hostel room allocation system built in C as a DSA semester project. Students are ranked by branch-normalized CGPA (z-score), then allocated rooms through a web app or a terminal session with MIS-based identity verification, roommate preference selection, and a waiting list for quota overflow.

---

## Web version

**Live demo: https://hostel-allocation-demo.vercel.app**

The `web` folder is a full app on top of the same C code, compiled to WebAssembly. Open `web/index.html` in a browser; there is nothing to install and no server. The hostel is drawn as a floor plan, students pick a room and invite roommates on it, and the admin sees seats, the waiting list and room swaps. It opens on a half-full demo hostel, where you can be a student or the admin. Students waiting for their turn see how many people are ahead and can shortlist three rooms. Sessions are kept in that browser only, and the sample students are made up.

---

## Features

- **Z-score merit ranking**: CGPA is normalized per branch, so an 8.5 in Mechanical and an 8.5 in Computer are compared fairly
- **Branch quotas**: separate open and reserved seat counters for each branch
- **Roommate invitations**: students can invite up to two lower-ranked students, which holds a bed for them. Invitations lapse after a set number of hours
- **Waiting list**: when a room is cancelled, the seat is offered to the first eligible waiting student before anyone else is called
- **Final round**: once everyone has been called, unused seats open up to other branches. Unused reserved seats only go to reserved students
- **MIS check**: three attempts, then the student is skipped. The admin can recall them later
- **Swap, cancel, recall and undo** for the admin (undo covers the last 50 changes)
- **Autosave**: the session is saved after every step and picks up where it stopped

---

## Data Structures Used

| Structure | Role | Why |
|---|---|---|
| Doubly linked list | Students in merit order | Tail insert in O(1), easy traversal in rank order |
| Hash table (chaining) | Allotted rooms and held beds | Room number maps straight to its bucket; each chain holds at most 3 students |
| Stack x 6 | Seat counters per branch and category | Full when `top == max_size - 1`; a cancelled seat is removed using a second stack |
| Queue | Waiting list | First in, first out |

A pointer diagram is in `docs/pointer diagram.drawio` (open with [draw.io](https://app.diagrams.net)). It shows the original design.

---

## Setup

Needs GCC and Make. Run these from the project folder:

```bash
make          # builds bin/hostel
./bin/hostel
make test     # runs the unit and full-flow tests
make web      # rebuilds the web engine (needs Python and: pip install ziglang)
make clean
```

Without Make:

```bash
gcc -std=c11 -I include src/main.c src/allocation.c src/hash.c src/linked_list.c src/queue.c src/stack.c src/data_to_sorted_csv.c src/sorted_csv_to_dll.c -o hostel -lm
./hostel
```

The program reads `data/student_data.csv` and writes `sorted_students.csv`, `allocated_rooms.csv` and `allocations.dat` (the saved session). Delete `allocations.dat` to start again.

### Input format

One student per line, no header row:

```
-1,Siddharth Soman,612303004,computer,open,7.8
```

The columns are serial, name, MIS, branch (`computer`, `mechanical`, `electrical`), category (`open`, `reserved`) and CGPA (0 to 10). Rows with a mistake or a repeated MIS are reported and skipped.

---

## Architecture

```
student_data.csv -> z-score ranking -> sorted_students.csv -> linked list
                                                                  |
main.c (terminal menu)  ->  allocation.c (all rules)  ->  hash tables, stacks, queue
                                      |
                       allocations.dat, allocated_rooms.csv
```

`allocation.c` never prints or reads the keyboard, so another interface can use the same rules. Every change either happens completely or is refused with a reason.

## Project Structure

```
include/                  headers
src/main.c                terminal interface
src/allocation.c          allocation rules, undo, saving
src/hash.c                rooms and held beds
src/linked_list.c         student list
src/queue.c               waiting list
src/stack.c               seat counters
src/data_to_sorted_csv.c  reads and ranks the students
src/sorted_csv_to_dll.c   sorted CSV to linked list
src/web.c                 bridge between the browser and allocation.c
src/test_units.c          tests
web/                      the web app: app.js draws the screens, engine.js calls the C code
tools/pack_web.py         packs the compiled engine and sample list for the page
data/student_data.csv     sample input for the terminal (12 students)
data/sample_60.csv        sample input for the web app (60 made-up students)
```

## Limits

- Up to 1000 students, 9 floors and 20 rooms per floor
- Every room has 3 beds, and the three branches are fixed
- An MIS number is an identity check, not a password. In the web version everything runs on one device, so it is a demo, not a secure system
- The Anek Latin font is by Ek Type, under the SIL Open Font License
