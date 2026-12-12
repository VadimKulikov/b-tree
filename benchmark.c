#define _POSIX_C_SOURCE 200809L
#include "b_tree.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "benchmark.h"

// so our reads are not optimized out
static volatile unsigned long long sink;
static int TREE_SIZE = 10000000;

static struct timespec monotonic_now(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == -1) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return ts;
}

static double elapsed_ms(struct timespec start, struct timespec finish) {
    return (finish.tv_sec - start.tv_sec) * 1000.0
                      + (finish.tv_nsec - start.tv_nsec) / 1e6;
}

void run_benchmark() {
    srand(42);
    int *keys = malloc(sizeof(int) * TREE_SIZE);
    for (int i = 0; i < TREE_SIZE; i++) {
        keys[i] = rand();
    }
    struct timespec start = monotonic_now();
    b_tree *t = new_b_tree(1024);
    for (int i = 0; i < TREE_SIZE; i++) {
        b_tree_add(t, keys[i], rand());
    }
    struct timespec add_finish = monotonic_now();
    for (int i = 0; i < TREE_SIZE / 3; i++) {
        int res = 0;
        if (i % 2 == 0) {
            b_tree_find(t, keys[i], &res);
        } else {
            b_tree_find(t, rand(), &res);
        }
        sink = res;
    }
    struct timespec find_finish = monotonic_now();

    for (int i = 0; i < TREE_SIZE; i++) {
        b_tree_delete(t, keys[i]);
    }
    struct timespec finish = monotonic_now();

    printf("Add finished in %f.2 ms\n", elapsed_ms(start, add_finish));
    printf("Find finished in %f.2 ms\n", elapsed_ms(add_finish, find_finish));
    printf("Delete finished in %f.2 ms\n", elapsed_ms(find_finish, finish));
    printf("Benchmark finished in %f.2 ms\n", elapsed_ms(start, finish));

    free(keys);
    free_b_tree(t);
}
