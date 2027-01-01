#define _POSIX_C_SOURCE 200809L
#include "b_tree.h"
#include "b_plus_tree.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

// so our reads are not optimized out
static volatile unsigned long long sink;
static int TREE_SIZE = 10000000;
static int TREE_ORDER = 1024;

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

static void run_benchmark() {
    srand(42);
    int* keys = malloc(sizeof(int) * TREE_SIZE);
    for (int i = 0; i < TREE_SIZE; i++) {
        keys[i] = rand();
    }
    struct timespec start = monotonic_now();
    b_tree* t = b_tree_new(TREE_ORDER);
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

    printf("B-tree add finished in %.2f ms\n", elapsed_ms(start, add_finish));
    printf("B-tree find finished in %.2f ms\n", elapsed_ms(add_finish, find_finish));
    printf("B-tree delete finished in %.2f ms\n", elapsed_ms(find_finish, finish));
    printf("B-tree benchmark finished in %.2f ms\n", elapsed_ms(start, finish));

    free(keys);
    b_tree_free(t);
}

static void run_b_plus_tree_benchmark() {
    srand(42);
    int* keys = malloc(sizeof(int) * TREE_SIZE);
    for (int i = 0; i < TREE_SIZE; i++) {
        keys[i] = rand();
    }
    struct timespec start = monotonic_now();
    b_plus_tree* t = b_plus_tree_new(TREE_ORDER);
    for (int i = 0; i < TREE_SIZE; i++) {
        b_plus_tree_insert(t, keys[i], rand());
    }
    struct timespec add_finish = monotonic_now();
    for (int i = 0; i < TREE_SIZE / 3; i++) {
        int res = 0;
        if (i % 2 == 0) {
            b_plus_tree_find(t, keys[i], &res);
        } else {
            b_plus_tree_find(t, rand(), &res);
        }
        sink = res;
    }
    struct timespec find_finish = monotonic_now();

    for (int i = 0; i < TREE_SIZE; i++) {
        b_plus_tree_delete(t, keys[i]);
    }
    struct timespec finish = monotonic_now();

    printf("B+-Tree add finished in %.2f ms\n", elapsed_ms(start, add_finish));
    printf("B+-Tree find finished in %.2f ms\n", elapsed_ms(add_finish, find_finish));
    printf("B+-Tree delete finished in %.2f ms\n", elapsed_ms(find_finish, finish));
    printf("B+-Tree benchmark finished in %.2f ms\n", elapsed_ms(start, finish));

    free(keys);
    b_plus_tree_free(t);
}

int main(int argc, char *argv[]) {
    if (argc > 1) {
        char* tree = argv[1];
        if (strcmp("bplustree", tree) == 0) {
            run_b_plus_tree_benchmark();
        } else if (strcmp("btree", tree) == 0) {
            run_benchmark();
        } else {
            printf("Unknown command line argument passed");
        }
    } else {
        printf("No command line arguments passed\n");
    }
}
