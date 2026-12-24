CC       = gcc
CFLAGS   = -std=c11 -Wall -Wextra -O2 -I include
LDLIBS   = -lm
ENGINE   = src/allocation.c src/hash.c src/linked_list.c src/queue.c src/stack.c \
           src/data_to_sorted_csv.c src/sorted_csv_to_dll.c
HEADERS  = $(wildcard include/*.h)

all: bin/hostel

bin:
	mkdir -p bin

bin/hostel: src/main.c $(ENGINE) $(HEADERS) | bin
	$(CC) $(CFLAGS) src/main.c $(ENGINE) -o $@ $(LDLIBS)

bin/test_units: src/test_units.c $(ENGINE) $(HEADERS) | bin
	$(CC) $(CFLAGS) src/test_units.c $(ENGINE) -o $@ $(LDLIBS)

test: bin/test_units
	./bin/test_units

clean:
	rm -rf bin
	rm -f sorted_students.csv allocated_rooms.csv allocations.dat allocations.dat.old

.PHONY: all test clean
