CC = gcc
CFLAGS = -std=c2x -Wall -Werror -Wextra -Wpedantic

DEBUG_CFLAGS = -fsanitize=address,undefined -g
RELEASE_CFLAGS = -O3

SRC_DIR = src
BENCHMARK_DIR = benchmark
TEST_DIR = test

SOURCES := main.c $(wildcard $(SRC_DIR)/*.c) $(wildcard $(TEST_DIR)/*.c) $(wildcard $(BENCHMARK_DIR)/*.c)
HEADERS := $(wildcard $(SRC_DIR)/*.h) $(wildcard $(TEST_DIR)/*.h) $(wildcard $(BENCHMARK_DIR)/*.h)
TARGET := build/b-tree

CPPFLAGS = -I$(SRC_DIR) -I$(BENCHMARK_DIR) -I$(TEST_DIR)

$(TARGET): $(SOURCES) $(HEADERS) Makefile
	mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(DEBUG_CFLAGS) $(CFLAGS) $(LDFLAGS) $(SOURCES) $(LDLIBS) -o $@

RELEASE_TARGET := build/b-tree-release

$(RELEASE_TARGET): $(SOURCES) $(HEADERS) Makefile
	mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(RELEASE_CFLAGS) $(CFLAGS) $(LDFLAGS) $(SOURCES) $(LDLIBS) -o $@



.PHONY: run
run: $(TARGET)
	./$(TARGET)

.PHONY: run-release
run-release: $(RELEASE_TARGET)
	./$(RELEASE_TARGET)
