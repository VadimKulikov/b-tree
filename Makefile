CC = gcc
CFLAGS = -O2 -std=c2x -Wall -Werror -Wextra -Wpedantic -fsanitize=address,undefined -g

SOURCES := $(wildcard *.c)
HEADERS := $(wildcard *.h)
TARGET := build/b-tree

$(TARGET): $(SOURCES) $(HEADERS) Makefile
	mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $(SOURCES) $(LDLIBS) -o $@

.PHONY: run
run: $(TARGET)
	./$(TARGET)
