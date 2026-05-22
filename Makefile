CC     = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2 -g -I.
LDFLAGS = -Wl,--stack,67108864

VECTOR_OBJ = lab3/vector/generic.o lab3/comparators.o

OBJ_SHARED = posting.o avl/avl.o rbtree/rbtree.o btree/btree.o \
             index/index.o index/search.o $(VECTOR_OBJ)

.PHONY: all app u_tests test bench clean

all: app u_tests

app: $(OBJ_SHARED) main.o
	$(CC) $(CFLAGS) $(LDFLAGS) -o app $(OBJ_SHARED) main.o

test_avl: posting.o avl/avl.o avl/tests.o $(VECTOR_OBJ)
	$(CC) $(CFLAGS) -o test_avl posting.o avl/avl.o avl/tests.o $(VECTOR_OBJ)

test_rb: posting.o rbtree/rbtree.o rbtree/tests.o $(VECTOR_OBJ)
	$(CC) $(CFLAGS) -o test_rb posting.o rbtree/rbtree.o rbtree/tests.o $(VECTOR_OBJ)

test_btree: posting.o btree/btree.o btree/tests.o $(VECTOR_OBJ)
	$(CC) $(CFLAGS) -o test_btree posting.o btree/btree.o btree/tests.o $(VECTOR_OBJ)

u_tests: test_avl test_rb test_btree
	@echo "=== Running unit tests ==="
	./test_avl
	./test_rb
	./test_btree
	@echo "=== All unit tests passed ==="

bench: app
	@echo "=== Benchmark: AVL vs RB-tree vs B-tree ==="
	python bench.py --plot

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f app test_avl test_rb test_btree
	rm -f *.o avl/*.o rbtree/*.o btree/*.o index/*.o lab3/vector/*.o lab3/*.o
	rm -f data/index_*.txt data/bench_tmp/idx_*.txt