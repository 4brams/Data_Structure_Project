CC = gcc
CFLAGS = -Wall -Wextra -O2 -g -I.
LDFLAGS = -lm

# Optional open-source tool toggles (set to 1 when libraries are installed):
#   make ENABLE_ASAN=1
#   make ENABLE_SQLITE=1
#   make ENABLE_HDF5=1
#   make ENABLE_REDIS=1
ifeq ($(ENABLE_ASAN),1)
	CFLAGS += -fsanitize=address
	LDFLAGS += -fsanitize=address
endif

ifeq ($(ENABLE_SQLITE),1)
	CFLAGS += -DUSE_SQLITE
	LDFLAGS += -lsqlite3
endif

ifeq ($(ENABLE_HDF5),1)
	CFLAGS += -DUSE_HDF5
	LDFLAGS += -lhdf5
endif

ifeq ($(ENABLE_REDIS),1)
	CFLAGS += -DUSE_REDIS
	LDFLAGS += -lhiredis
endif

CORE_SRCS = \
	model/observation.c \
	ds/hash_table.c \
	ds/avl_tree.c \
	ds/stack.c \
	ds/min_heap.c \
	ds/queue.c \
	engine/db_engine.c \
	engine/query_engine.c \
	adapters/importer.c \
	adapters/ext_benchmark.c

TARGET = main
TEST_TARGET = test_engine

all: $(TARGET)

$(TARGET): main.c $(CORE_SRCS)
	$(CC) $(CFLAGS) main.c $(CORE_SRCS) -o $(TARGET) $(LDFLAGS)

test: ../tests/test_engine.c $(CORE_SRCS)
	$(CC) $(CFLAGS) ../tests/test_engine.c $(CORE_SRCS) -o $(TEST_TARGET) $(LDFLAGS)
	./$(TEST_TARGET)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) $(TARGET).exe $(TEST_TARGET) $(TEST_TARGET).exe
