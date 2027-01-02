#define _POSIX_C_SOURCE 200809L
#include "b_plus_tree.h"
#include <arpa/inet.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// so our reads are not optimized out
static volatile unsigned long long sink;
static int TREE_SIZE = 10000000;
static int TREE_ORDER = 1024;

typedef struct IntKey {
    uint8_t bytes[4];
} int_key;

// Converts a non-negative int to big-endian bytes so byte order matches numeric order.
static int_key make_int_key(int value) {
    uint32_t big_endian = htonl((uint32_t)value);
    int_key k;
    memcpy(k.bytes, &big_endian, sizeof(k.bytes));
    return k;
}

static slice int_key_slice(int_key* k) {
    return (slice){.bytes = k->bytes, .size = sizeof(k->bytes)};
}

static struct timespec monotonic_now(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == -1) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return ts;
}

static double elapsed_ms(struct timespec start, struct timespec finish) {
    return (finish.tv_sec - start.tv_sec) * 1000.0 + (finish.tv_nsec - start.tv_nsec) / 1e6;
}

static void run_b_plus_tree_benchmark(void) {
    srand(42);
    int_key* keys = malloc(sizeof(int_key) * (size_t)TREE_SIZE);
    if (keys == nullptr) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    for (int i = 0; i < TREE_SIZE; i++) {
        keys[i] = make_int_key(rand());
    }

    struct timespec start = monotonic_now();
    b_plus_tree* t = b_plus_tree_new(TREE_ORDER);
    for (int i = 0; i < TREE_SIZE; i++) {
        b_plus_tree_insert(t, int_key_slice(&keys[i]), rand());
    }
    struct timespec add_finish = monotonic_now();

    for (int i = 0; i < TREE_SIZE / 3; i++) {
        int res = 0;
        if (i % 2 == 0) {
            b_plus_tree_find(t, int_key_slice(&keys[i]), &res);
        } else {
            int_key miss_key = make_int_key(rand());
            b_plus_tree_find(t, int_key_slice(&miss_key), &res);
        }
        sink = (unsigned long long)res;
    }
    struct timespec find_finish = monotonic_now();

    for (int i = 0; i < TREE_SIZE; i++) {
        b_plus_tree_delete(t, int_key_slice(&keys[i]));
    }
    struct timespec finish = monotonic_now();

    printf("B+-Tree add finished in %.2f ms\n", elapsed_ms(start, add_finish));
    printf("B+-Tree find finished in %.2f ms\n", elapsed_ms(add_finish, find_finish));
    printf("B+-Tree delete finished in %.2f ms\n", elapsed_ms(find_finish, finish));
    printf("B+-Tree benchmark finished in %.2f ms\n", elapsed_ms(start, finish));

    free(keys);
    b_plus_tree_free(t);
}

int main(int argc, char* argv[]) {
    if (argc > 1) {
        char* tree = argv[1];
        if (strcmp("bplustree", tree) == 0) {
            run_b_plus_tree_benchmark();
        } else {
            printf("Unknown command line argument passed\n");
        }
    } else {
        printf("No command line arguments passed\n");
    }
}
