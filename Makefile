CC = gcc
CFLAGS = -std=c2x -Wall -Werror -Wextra -Wpedantic

DEBUG_CFLAGS = -fsanitize=address,undefined -g
RELEASE_CFLAGS = -O3

SRC_DIR = src
BENCHMARK_DIR = benchmark
TEST_DIR = test

MAIN_SOURCES := $(wildcard $(SRC_DIR)/*.c)
TEST_SOURCES := $(wildcard $(TEST_DIR)/*.c)
BENCHMARK_SOURCES := $(wildcard $(BENCHMARK_DIR)/*.c)
HEADERS := $(wildcard $(SRC_DIR)/*.h)

TEST_TARGET := build/tests
BENCHMARK_TARGET := build/benchmark

CPPFLAGS := -I$(SRC_DIR)

$(TEST_TARGET): $(MAIN_SOURCES) $(TEST_SOURCES) $(HEADERS) Makefile
	mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(DEBUG_CFLAGS) $(CFLAGS) $(LDFLAGS) $(MAIN_SOURCES) $(TEST_SOURCES) $(LDLIBS) -o $@


$(BENCHMARK_TARGET): $(MAIN_SOURCES) $(BENCHMARK_SOURCES) $(HEADERS) Makefile
	mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(RELEASE_CFLAGS) $(CFLAGS) $(LDFLAGS) $(MAIN_SOURCES) $(BENCHMARK_SOURCES) $(LDLIBS) -o $@


.PHONY: test
test: $(TEST_TARGET)
	./$(TEST_TARGET)

.PHONY: benchmark
benchmark: $(BENCHMARK_TARGET)
	./$(BENCHMARK_TARGET)
