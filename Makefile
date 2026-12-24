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

# Web version: compiles the same engine to WebAssembly and packs it, with the
# sample list, into one script. Needs Python with ziglang (pip install ziglang).
web: web/engine-data.js

web/engine-data.js: src/web.c $(ENGINE) $(HEADERS) data/sample_60.csv tools/pack_web.py | bin
	python3 -m ziglang cc -target wasm32-wasi -mexec-model=reactor -std=gnu11 -Oz -Wall -Wextra -I include src/web.c $(ENGINE) \
		-o bin/hostel.wasm -Wl,--gc-sections -Wl,-z,stack-size=262144 -s
	python3 tools/pack_web.py bin/hostel.wasm data/sample_60.csv > $@

clean:
	rm -rf bin
	rm -f sorted_students.csv allocated_rooms.csv allocations.dat allocations.dat.old

.PHONY: all test web clean
