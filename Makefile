CC = gcc
CFLAGS = -std=c2x -Wall -Werror -Wextra -Wpedantic

DEBUG_CFLAGS = -fsanitize=address,undefined -g
RELEASE_CFLAGS = -O3

SOURCES := $(wildcard *.c)
HEADERS := $(wildcard *.h)
TARGET := build/b-tree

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
