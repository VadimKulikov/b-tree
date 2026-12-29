#include "test.h"
#include "b_plus_tree.h"
#include "b_tree.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

static void test_api_edge_cases(void) {
    int val = 12345;

    assert(b_tree_new(0) == nullptr);
    assert(b_tree_new(1025) == nullptr);

    b_tree_free(nullptr);
    assert(!b_tree_add(nullptr, 1, 10));
    assert(!b_tree_find(nullptr, 1, &val));
    assert(val == 12345);
    assert(!b_tree_find(nullptr, 1, nullptr));
    assert(!b_tree_delete(nullptr, 1));

    b_tree* t = b_tree_new(2);
    assert(t != nullptr);

    // Empty tree lookups
    assert(!b_tree_find(t, 0, &val));
    assert(val == 12345);
    assert(!b_tree_find(t, 0, nullptr));

    // Extreme integer keys and nullptr result pointer
    int keys[] = {INT_MIN, -100, 0, 42, INT_MAX};
    size_t count = sizeof(keys) / sizeof(keys[0]);
    for (size_t i = 0; i < count; i++) {
        assert(b_tree_add(t, keys[i], (int)i - 2));
    }
    for (size_t i = 0; i < count; i++) {
        assert(b_tree_find(t, keys[i], nullptr));
        assert(b_tree_find(t, keys[i], &val));
        assert(val == (int)i - 2);
    }

    val = 99999;
    assert(!b_tree_find(t, 1, &val));
    assert(val == 99999);
    assert(!b_tree_find(t, 1, nullptr));

    b_tree_free(t);
    printf("PASS: test_api_edge_cases()\n");
}

static void test_ascending(size_t order, int n) {
    b_tree* t = b_tree_new(order);
    assert(t != nullptr);

    int val = 0;
    assert(!b_tree_find(t, 1, &val));

    for (int i = 1; i <= n; i++) {
        assert(b_tree_add(t, i, i * 10));
        assert(b_tree_find(t, i, &val));
        assert(val == i * 10);
    }
    for (int i = 1; i <= n; i++) {
        assert(b_tree_find(t, i, &val));
        assert(val == i * 10);
    }
    assert(!b_tree_find(t, 0, &val));
    assert(!b_tree_find(t, n + 1, &val));

    b_tree_free(t);
    printf("PASS: test_ascending(order=%zu, n=%d)\n", order, n);
}

static void test_descending(size_t order, int n) {
    b_tree* t = b_tree_new(order);
    assert(t != nullptr);

    int val = 0;
    for (int i = n; i >= 1; i--) {
        assert(b_tree_add(t, i, i * 10));
        assert(b_tree_find(t, i, &val));
        assert(val == i * 10);
    }
    for (int i = 1; i <= n; i++) {
        assert(b_tree_find(t, i, &val));
        assert(val == i * 10);
    }
    assert(!b_tree_find(t, 0, &val));
    assert(!b_tree_find(t, n + 1, &val));

    b_tree_free(t);
    printf("PASS: test_descending(order=%zu, n=%d)\n", order, n);
}

static void test_scrambled(size_t order, int n) {
    b_tree* t = b_tree_new(order);
    assert(t != nullptr);

    // 37 is coprime with 100 and 1000, so this visits every key in [0, n) once
    int val = 0;
    for (int i = 0; i < n; i++) {
        int key = (i * 37) % n;
        assert(b_tree_add(t, key, key + 1000));
        assert(b_tree_find(t, key, &val));
        assert(val == key + 1000);
    }
    for (int key = 0; key < n; key++) {
        assert(b_tree_find(t, key, nullptr));
        assert(b_tree_find(t, key, &val));
        assert(val == key + 1000);
    }
    assert(!b_tree_find(t, -1, &val));
    assert(!b_tree_find(t, n, &val));

    b_tree_free(t);
    printf("PASS: test_scrambled(order=%zu, n=%d)\n", order, n);
}

static void test_upserts(size_t order, int n) {
    b_tree* t = b_tree_new(order);
    assert(t != nullptr);

    int val = 0;
    for (int i = 0; i < n; i++) {
        assert(b_tree_add(t, i, i));
    }
    for (int i = 0; i < n; i++) {
        assert(b_tree_find(t, i, &val));
        assert(val == i);
    }

    // Upsert every key (covers both internal nodes and leaves, including full nodes)
    for (int i = 0; i < n; i++) {
        assert(b_tree_add(t, i, i * -5));
        assert(b_tree_find(t, i, &val));
        assert(val == i * -5);
    }
    for (int i = 0; i < n; i++) {
        assert(b_tree_find(t, i, &val));
        assert(val == i * -5);
    }

    b_tree_free(t);
    printf("PASS: test_upserts(order=%zu, n=%d)\n", order, n);
}

static void test_delete_ascending(size_t order, int n) {
    b_tree* t = b_tree_new(order);
    assert(t != nullptr);

    for (int i = 1; i <= n; i++) {
        assert(b_tree_add(t, i, i * 10));
    }

    for (int i = 1; i <= n; i++) {
        assert(b_tree_delete(t, i));

        int val = 0;
        assert(!b_tree_find(t, i, &val));
        for (int j = i + 1; j <= n; j++) {
            assert(b_tree_find(t, j, &val));
            assert(val == j * 10);
        }
    }

    b_tree_free(t);
    printf("PASS: test_delete_ascending(order=%zu, n=%d)\n", order, n);
}

static void test_delete_descending(size_t order, int n) {
    b_tree* t = b_tree_new(order);
    assert(t != nullptr);

    for (int i = 1; i <= n; i++) {
        assert(b_tree_add(t, i, i * 10));
    }

    for (int i = n; i >= 1; i--) {
        assert(b_tree_delete(t, i));

        int val = 0;
        assert(!b_tree_find(t, i, &val));
        for (int j = 1; j < i; j++) {
            assert(b_tree_find(t, j, &val));
            assert(val == j * 10);
        }
    }

    b_tree_free(t);
    printf("PASS: test_delete_descending(order=%zu, n=%d)\n", order, n);
}

static void test_delete_scrambled(size_t order, int n) {
    b_tree* t = b_tree_new(order);
    assert(t != nullptr);

    bool* present = calloc((size_t)n, sizeof(bool));
    assert(present != nullptr);

    // 37 and 53 are both coprime with 100 and 1000
    for (int i = 0; i < n; i++) {
        int key = (i * 37) % n;
        assert(b_tree_add(t, key, key + 1000));
        present[key] = true;
    }

    for (int i = 0; i < n; i++) {
        int key = (i * 53) % n;
        assert(b_tree_delete(t, key));
        present[key] = false;

        int val = 0;
        assert(!b_tree_find(t, key, &val));

        if (n <= 100 || i == n / 2) {
            for (int k = 0; k < n; k++) {
                bool found = b_tree_find(t, k, &val);
                assert(found == present[k]);
                if (found) {
                    assert(val == k + 1000);
                }
            }
        }
    }

    for (int k = 0; k < n; k++) {
        assert(!b_tree_find(t, k, nullptr));
    }

    free(present);
    b_tree_free(t);
    printf("PASS: test_delete_scrambled(order=%zu, n=%d)\n", order, n);
}

static void test_delete_edge_cases(size_t order) {
    b_tree* t = b_tree_new(order);
    assert(t != nullptr);

    // Deleting from an empty tree
    assert(b_tree_delete(t, 42));
    assert(!b_tree_find(t, 42, nullptr));

    // Insert even keys [0, 2, 4, ..., 38]
    for (int i = 0; i < 20; i++) {
        assert(b_tree_add(t, i * 2, i * 100));
    }

    // Delete non-existent keys (below min, in between, above max)
    assert(b_tree_delete(t, -10));
    assert(b_tree_delete(t, 1));
    assert(b_tree_delete(t, 17));
    assert(b_tree_delete(t, 999));

    int val = 0;
    for (int i = 0; i < 20; i++) {
        assert(b_tree_find(t, i * 2, &val));
        assert(val == i * 100);
        assert(!b_tree_find(t, i * 2 + 1, &val));
    }

    // Delete all keys down to an empty tree
    for (int i = 0; i < 20; i++) {
        assert(b_tree_delete(t, i * 2));
        assert(!b_tree_find(t, i * 2, &val));
    }

    // Re-insert into the same tree after deleting all keys
    for (int i = 1; i <= 30; i++) {
        assert(b_tree_add(t, i, i * -3));
    }
    for (int i = 1; i <= 30; i++) {
        assert(b_tree_find(t, i, &val));
        assert(val == i * -3);
    }

    b_tree_free(t);
    printf("PASS: test_delete_edge_cases(order=%zu)\n", order);
}

static void test_mixed_operations(size_t order) {
    enum { KEY_RANGE = 128 };
    bool expected_present[KEY_RANGE] = {false};
    int expected_values[KEY_RANGE] = {0};

    b_tree* t = b_tree_new(order);
    assert(t != nullptr);

    // Deterministic sequence of adds, upserts, and deletes compared against reference arrays
    unsigned int state = 123456789u;
    for (int step = 0; step < 1500; step++) {
        state = state * 1664525u + 1013904223u;
        int key = (int)(state % KEY_RANGE);
        unsigned int op = (state >> 8) % 3;

        if (op == 0 || op == 1) {
            int value = (int)(state & 0xFFFFu) - 32768;
            assert(b_tree_add(t, key, value));
            expected_present[key] = true;
            expected_values[key] = value;
        } else {
            assert(b_tree_delete(t, key));
            expected_present[key] = false;
        }

        int val = 0;
        bool found = b_tree_find(t, key, &val);
        assert(found == expected_present[key]);
        if (found) {
            assert(val == expected_values[key]);
        }
    }

    for (int k = 0; k < KEY_RANGE; k++) {
        int val = 0;
        bool found = b_tree_find(t, k, &val);
        assert(found == expected_present[k]);
        if (found) {
            assert(val == expected_values[k]);
        }
    }

    b_tree_free(t);
    printf("PASS: test_mixed_operations(order=%zu)\n", order);
}

void run_tests() {
    test_api_edge_cases();

    size_t orders[] = {1, 2, 3, 5};
    for (size_t i = 0; i < sizeof(orders) / sizeof(orders[0]); i++) {
        test_ascending(orders[i], 100);
        test_descending(orders[i], 100);
        test_scrambled(orders[i], 100);
        test_upserts(orders[i], 60);
        test_delete_ascending(orders[i], 100);
        test_delete_descending(orders[i], 100);
        test_delete_scrambled(orders[i], 100);
        test_delete_edge_cases(orders[i]);
        test_mixed_operations(orders[i]);
    }
    test_scrambled(2, 1000);
    test_delete_scrambled(1, 1000);
    test_delete_scrambled(2, 1000);

    printf("All B-tree tests passed!\n");
}

static void b_plus_tree_test_simple_inserts() {
    b_plus_tree* tree = b_plus_tree_new(2);
    int keys[3] = {5, 2, 10};
    for (int i = 0; i < 3; i++) {
        assert(b_plus_tree_insert(tree, keys[i], keys[i]));
    }
    // verify that all of the keys are present
    for (int i = 0; i < 3; i++) {
        int result;
        assert(b_plus_tree_find(tree, keys[i], &result));
        assert(result == keys[i]);
    }

    // perform an upsert and verify value has changed
    int upsert_key = keys[0];
    int upsert_value = 128;
    assert(b_plus_tree_insert(tree, upsert_key, upsert_value));

    int result;
    assert(b_plus_tree_find(tree, upsert_key, &result));
    assert(result == upsert_value);

    b_plus_tree_free(tree);
}

static void b_plus_tree_test_split() {
    b_plus_tree* tree = b_plus_tree_new(2);
    assert(tree != nullptr);
    int given_tree_size = 10;
    int keys[10] = {
        5,
        2,
        10,
        1,
        7,
        8,
        20,
        15,
        3,
        6
    };
    for (int i = 0; i < given_tree_size; i++) {
        assert(b_plus_tree_insert(tree, keys[i], keys[i]));
    }
    assert(tree->size == 10);
    // verify that all of the keys are present
    for (int i = 0; i < given_tree_size; i++) {
        int result;
        assert(b_plus_tree_find(tree, keys[i], &result));
        assert(result == keys[i]);
    }

    b_plus_tree_free(tree);
}

static void b_plus_tree_test_insert_multi_level(void) {
    b_plus_tree* tree = b_plus_tree_new(2);
    assert(tree != nullptr);

    for (int i = 1; i <= 50; i++) {
        assert(b_plus_tree_insert(tree, i, i * 10));
    }
    assert(tree->size == 50);

    int val = 0;
    for (int i = 1; i <= 50; i++) {
        assert(b_plus_tree_find(tree, i, &val));
        assert(val == i * 10);
    }
    assert(!b_plus_tree_find(tree, 0, &val));
    assert(!b_plus_tree_find(tree, 51, &val));

    // upsert after splits should update value without changing size
    assert(b_plus_tree_insert(tree, 25, 999));
    assert(tree->size == 50);
    assert(b_plus_tree_find(tree, 25, &val));
    assert(val == 999);

    b_plus_tree_free(tree);
    printf("PASS: b_plus_tree_test_insert_multi_level()\n");
}

static void b_plus_tree_test_simple_delete(void) {
    assert(!b_plus_tree_delete(nullptr, 1));

    b_plus_tree* tree = b_plus_tree_new(2);
    assert(tree != nullptr);

    // delete from empty tree
    assert(b_plus_tree_delete(tree, 42));
    assert(tree->size == 0);

    // single-leaf deletes: middle, first, last, sole remaining
    int keys[4] = {10, 20, 30, 40};
    for (int i = 0; i < 4; i++) {
        assert(b_plus_tree_insert(tree, keys[i], keys[i] * 2));
    }
    assert(b_plus_tree_delete(tree, 99)); // missing key
    assert(tree->size == 4);

    int delete_order[4] = {20, 10, 40, 30};
    for (int i = 0; i < 4; i++) {
        assert(b_plus_tree_delete(tree, delete_order[i]));
        assert(!b_plus_tree_find(tree, delete_order[i], nullptr));
        assert(tree->size == (size_t)(3 - i));
    }

    // tree is still usable after becoming empty
    int val = 0;
    assert(b_plus_tree_insert(tree, 7, 70));
    assert(b_plus_tree_find(tree, 7, &val));
    assert(val == 70);
    b_plus_tree_free(tree);

    // Deleting a promoted separator key (no underflow yet)
    tree = b_plus_tree_new(2);
    assert(tree != nullptr);
    for (int i = 1; i <= 5; i++) {
        assert(b_plus_tree_insert(tree, i, i * 10));
    }
    // left leaf: [1, 2], right leaf: [3, 4, 5], root separator: 3
    assert(b_plus_tree_delete(tree, 3));
    assert(tree->size == 4);
    assert(!b_plus_tree_find(tree, 3, nullptr));

    int remaining[4] = {1, 2, 4, 5};
    for (int i = 0; i < 4; i++) {
        assert(b_plus_tree_find(tree, remaining[i], &val));
        assert(val == remaining[i] * 10);
    }

    b_plus_tree_free(tree);
    printf("PASS: b_plus_tree_test_simple_delete()\n");
}

static void b_plus_tree_test_leaf_borrow(void) {
    int val = 0;

    // 1. Borrow from right leaf (order = 2)
    // After inserting 1..5: left=[1, 2], right=[3, 4, 5], root key=3
    b_plus_tree* tree = b_plus_tree_new(2);
    assert(tree != nullptr);
    for (int i = 1; i <= 5; i++) {
        assert(b_plus_tree_insert(tree, i, i * 10));
    }
    assert(b_plus_tree_delete(tree, 1));
    assert(tree->size == 4);
    assert(!b_plus_tree_find(tree, 1, nullptr));
    // Left should now be [2, 3], right [4, 5], root separator updated to 4
    assert(tree->root->type == INTERNAL_NODE);
    assert(tree->root->node.internal.keys[0] == 4);
    for (int i = 2; i <= 5; i++) {
        assert(b_plus_tree_find(tree, i, &val));
        assert(val == i * 10);
    }
    b_plus_tree_free(tree);

    // 2. Borrow from left leaf (order = 2)
    // After inserting 1..5 and 0: left=[0, 1, 2], right=[3, 4, 5], root key=3
    tree = b_plus_tree_new(2);
    assert(tree != nullptr);
    for (int i = 1; i <= 5; i++) {
        assert(b_plus_tree_insert(tree, i, i * 10));
    }
    assert(b_plus_tree_insert(tree, 0, 0));
    assert(b_plus_tree_delete(tree, 5)); // right=[3, 4], no underflow yet
    assert(b_plus_tree_delete(tree, 4)); // right=[3] -> borrows 2 from left
    assert(tree->size == 4);
    assert(!b_plus_tree_find(tree, 4, nullptr));
    assert(!b_plus_tree_find(tree, 5, nullptr));
    // Left should now be [0, 1], right [2, 3], root separator updated to 2
    assert(tree->root->type == INTERNAL_NODE);
    assert(tree->root->node.internal.keys[0] == 2);
    for (int i = 0; i <= 3; i++) {
        assert(b_plus_tree_find(tree, i, &val));
        assert(val == i * 10);
    }
    b_plus_tree_free(tree);

    // 3. Borrow from right leaf when underflowed leaf reaches 0 records (order = 1)
    tree = b_plus_tree_new(1);
    assert(tree != nullptr);
    for (int i = 1; i <= 3; i++) {
        assert(b_plus_tree_insert(tree, i, i * 10));
    }
    assert(b_plus_tree_delete(tree, 1));
    assert(tree->size == 2);
    assert(!b_plus_tree_find(tree, 1, nullptr));
    assert(tree->root->node.internal.keys[0] == 3);
    for (int i = 2; i <= 3; i++) {
        assert(b_plus_tree_find(tree, i, &val));
        assert(val == i * 10);
    }
    b_plus_tree_free(tree);

    printf("PASS: b_plus_tree_test_leaf_borrow()\n");
}

void run_b_plus_tree_tests() {
    b_plus_tree_test_simple_inserts();
    b_plus_tree_test_split();
    b_plus_tree_test_insert_multi_level();
    b_plus_tree_test_simple_delete();
    b_plus_tree_test_leaf_borrow();
}
