#include "b_plus_tree.h"
#include <arpa/inet.h>
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct IntKey {
    uint8_t bytes[4];
} int_key;

// Stores a non-negative int in big-endian byte order so byte comparison matches numeric order.
static int_key make_int_key(int value) {
    assert(value >= 0);
    uint32_t big_endian = htonl((uint32_t)value);
    int_key k;
    memcpy(k.bytes, &big_endian, sizeof(k.bytes));
    return k;
}

static slice int_key_slice(int_key* k) {
    return (slice){.bytes = k->bytes, .size = sizeof(k->bytes)};
}

static slice str_slice(const char* s) {
    return (slice){.bytes = (uint8_t*)s, .size = strlen(s)};
}

static int test_slice_cmp(slice a, slice b) {
    size_t min = (a.size < b.size) ? a.size : b.size;
    int cmp = memcmp(a.bytes, b.bytes, min);
    if (cmp != 0 || a.size == b.size) {
        return cmp;
    }
    return (a.size > b.size) ? 1 : -1;
}

static bool insert_int(b_plus_tree* tree, int key, int value) {
    int_key k = make_int_key(key);
    return b_plus_tree_insert(tree, int_key_slice(&k), value);
}

static bool find_int(const b_plus_tree* tree, int key, int* result) {
    int_key k = make_int_key(key);
    return b_plus_tree_find(tree, int_key_slice(&k), result);
}

static bool delete_int(b_plus_tree* tree, int key) {
    int_key k = make_int_key(key);
    return b_plus_tree_delete(tree, int_key_slice(&k));
}

static bool slice_equals_int(slice s, int expected) {
    int_key k = make_int_key(expected);
    return test_slice_cmp(s, int_key_slice(&k)) == 0;
}

static void b_plus_tree_test_simple_inserts(void) {
    b_plus_tree* tree = b_plus_tree_new(2);
    int keys[3] = {5, 2, 10};
    for (int i = 0; i < 3; i++) {
        assert(insert_int(tree, keys[i], keys[i]));
    }
    for (int i = 0; i < 3; i++) {
        int result = 0;
        assert(find_int(tree, keys[i], &result));
        assert(result == keys[i]);
    }

    // upsert should update value without increasing size
    int upsert_key = keys[0];
    int upsert_value = 128;
    assert(insert_int(tree, upsert_key, upsert_value));
    assert(tree->size == 3);

    int result = 0;
    assert(find_int(tree, upsert_key, &result));
    assert(result == upsert_value);

    b_plus_tree_free(tree);
    printf("PASS: b_plus_tree_test_simple_inserts()\n");
}

static void b_plus_tree_test_split(void) {
    b_plus_tree* tree = b_plus_tree_new(2);
    assert(tree != nullptr);
    int given_tree_size = 10;
    int keys[10] = {5, 2, 10, 1, 7, 8, 20, 15, 3, 6};
    for (int i = 0; i < given_tree_size; i++) {
        assert(insert_int(tree, keys[i], keys[i]));
    }
    assert(tree->size == 10);
    for (int i = 0; i < given_tree_size; i++) {
        int result = 0;
        assert(find_int(tree, keys[i], &result));
        assert(result == keys[i]);
    }

    b_plus_tree_free(tree);
    printf("PASS: b_plus_tree_test_split()\n");
}

static void b_plus_tree_test_insert_multi_level(void) {
    b_plus_tree* tree = b_plus_tree_new(2);
    assert(tree != nullptr);

    for (int i = 1; i <= 50; i++) {
        assert(insert_int(tree, i, i * 10));
    }
    assert(tree->size == 50);

    int val = 0;
    for (int i = 1; i <= 50; i++) {
        assert(find_int(tree, i, &val));
        assert(val == i * 10);
    }
    assert(!find_int(tree, 0, &val));
    assert(!find_int(tree, 51, &val));

    // upsert after splits should update value without changing size
    assert(insert_int(tree, 25, 999));
    assert(tree->size == 50);
    assert(find_int(tree, 25, &val));
    assert(val == 999);

    b_plus_tree_free(tree);
    printf("PASS: b_plus_tree_test_insert_multi_level()\n");
}

static void b_plus_tree_test_simple_delete(void) {
    assert(!delete_int(nullptr, 1));

    b_plus_tree* tree = b_plus_tree_new(2);
    assert(tree != nullptr);

    // delete from empty tree
    assert(delete_int(tree, 42));
    assert(tree->size == 0);

    // single-leaf deletes: middle, first, last, sole remaining
    int keys[4] = {10, 20, 30, 40};
    for (int i = 0; i < 4; i++) {
        assert(insert_int(tree, keys[i], keys[i] * 2));
    }
    assert(delete_int(tree, 99)); // missing key
    assert(tree->size == 4);

    int delete_order[4] = {20, 10, 40, 30};
    for (int i = 0; i < 4; i++) {
        assert(delete_int(tree, delete_order[i]));
        assert(!find_int(tree, delete_order[i], nullptr));
        assert(tree->size == (size_t)(3 - i));
    }

    // tree is still usable after becoming empty
    int val = 0;
    assert(insert_int(tree, 7, 70));
    assert(find_int(tree, 7, &val));
    assert(val == 70);
    b_plus_tree_free(tree);

    // deleting a promoted separator key (no underflow yet)
    tree = b_plus_tree_new(2);
    assert(tree != nullptr);
    for (int i = 1; i <= 5; i++) {
        assert(insert_int(tree, i, i * 10));
    }
    assert(delete_int(tree, 3));
    assert(tree->size == 4);
    assert(!find_int(tree, 3, nullptr));

    int remaining[4] = {1, 2, 4, 5};
    for (int i = 0; i < 4; i++) {
        assert(find_int(tree, remaining[i], &val));
        assert(val == remaining[i] * 10);
    }

    b_plus_tree_free(tree);
    printf("PASS: b_plus_tree_test_simple_delete()\n");
}

static void b_plus_tree_test_leaf_borrow(void) {
    int val = 0;

    // 1. Borrow from right leaf (order = 2)
    b_plus_tree* tree = b_plus_tree_new(2);
    assert(tree != nullptr);
    for (int i = 1; i <= 5; i++) {
        assert(insert_int(tree, i, i * 10));
    }
    assert(delete_int(tree, 1));
    assert(tree->size == 4);
    assert(!find_int(tree, 1, nullptr));
    assert(tree->root->type == INTERNAL_NODE);
    assert(slice_equals_int(tree->root->node.internal.keys[0], 4));
    for (int i = 2; i <= 5; i++) {
        assert(find_int(tree, i, &val));
        assert(val == i * 10);
    }
    b_plus_tree_free(tree);

    // 2. Borrow from left leaf (order = 2)
    tree = b_plus_tree_new(2);
    assert(tree != nullptr);
    for (int i = 1; i <= 5; i++) {
        assert(insert_int(tree, i, i * 10));
    }
    assert(insert_int(tree, 0, 0));
    assert(delete_int(tree, 5));
    assert(delete_int(tree, 4));
    assert(tree->size == 4);
    assert(!find_int(tree, 4, nullptr));
    assert(!find_int(tree, 5, nullptr));
    assert(tree->root->type == INTERNAL_NODE);
    assert(slice_equals_int(tree->root->node.internal.keys[0], 2));
    for (int i = 0; i <= 3; i++) {
        assert(find_int(tree, i, &val));
        assert(val == i * 10);
    }
    b_plus_tree_free(tree);

    // 3. Borrow from right leaf when underflowed leaf reaches 0 records (order = 1)
    tree = b_plus_tree_new(1);
    assert(tree != nullptr);
    for (int i = 1; i <= 3; i++) {
        assert(insert_int(tree, i, i * 10));
    }
    assert(delete_int(tree, 1));
    assert(tree->size == 2);
    assert(!find_int(tree, 1, nullptr));
    assert(slice_equals_int(tree->root->node.internal.keys[0], 3));
    for (int i = 2; i <= 3; i++) {
        assert(find_int(tree, i, &val));
        assert(val == i * 10);
    }
    b_plus_tree_free(tree);

    printf("PASS: b_plus_tree_test_leaf_borrow()\n");
}

static void b_plus_tree_test_leaf_merge(void) {
    int val = 0;

    // 1. Merge into left sibling + root collapse (order = 2)
    b_plus_tree* tree = b_plus_tree_new(2);
    assert(tree != nullptr);
    for (int i = 1; i <= 5; i++) {
        assert(insert_int(tree, i, i * 10));
    }
    assert(delete_int(tree, 3));
    assert(delete_int(tree, 5));
    assert(tree->size == 3);
    assert(tree->root->type == LEAF_NODE);
    assert(tree->root->node.leaf.next == nullptr);
    assert(!find_int(tree, 3, nullptr));
    assert(!find_int(tree, 5, nullptr));

    int expected1[3] = {1, 2, 4};
    for (int i = 0; i < 3; i++) {
        assert(find_int(tree, expected1[i], &val));
        assert(val == expected1[i] * 10);
    }
    for (int i = 0; i < 3; i++) {
        assert(delete_int(tree, expected1[i]));
    }
    assert(tree->size == 0);
    b_plus_tree_free(tree);

    // 2. Merge with right sibling + verify leaf->next chain
    tree = b_plus_tree_new(2);
    assert(tree != nullptr);
    for (int i = 1; i <= 7; i++) {
        assert(insert_int(tree, i, i * 10));
    }
    assert(delete_int(tree, 1));
    assert(tree->size == 6);
    assert(tree->root->type == INTERNAL_NODE);
    assert(tree->root->node.internal.size_keys == 1);
    assert(slice_equals_int(tree->root->node.internal.keys[0], 5));
    assert(!find_int(tree, 1, nullptr));
    for (int i = 2; i <= 7; i++) {
        assert(find_int(tree, i, &val));
        assert(val == i * 10);
    }

    b_plus_tree_leaf_node* leaf = &tree->root->node.internal.children[0]->node.leaf;
    int expected_key = 2;
    while (leaf != nullptr) {
        for (size_t i = 0; i < leaf->size_records; i++) {
            assert(slice_equals_int(leaf->records[i].key, expected_key));
            expected_key++;
        }
        leaf = leaf->next;
    }
    assert(expected_key == 8);

    b_plus_tree_free(tree);
    printf("PASS: b_plus_tree_test_leaf_merge()\n");
}

static size_t verify_node(const b_plus_tree* t, const b_plus_tree_node* node, bool is_root,
                          bool has_min, slice min_key, bool has_max, slice max_key, size_t depth,
                          int* expected_leaf_depth) {
    assert(node != nullptr);

    if (node->type == LEAF_NODE) {
        const b_plus_tree_leaf_node* leaf = &node->node.leaf;
        assert(leaf->size_records <= t->max_records);
        if (!is_root) {
            assert(leaf->size_records >= t->min_records);
        }
        if (*expected_leaf_depth == -1) {
            *expected_leaf_depth = (int)depth;
        } else {
            assert(*expected_leaf_depth == (int)depth);
        }
        for (size_t i = 0; i < leaf->size_records; i++) {
            slice k = leaf->records[i].key;
            if (has_min) {
                assert(test_slice_cmp(k, min_key) >= 0);
            }
            if (has_max) {
                assert(test_slice_cmp(k, max_key) < 0);
            }
            if (i > 0) {
                assert(test_slice_cmp(leaf->records[i - 1].key, k) < 0);
            }
        }
        return leaf->size_records;
    }

    const b_plus_tree_internal_node* internal = &node->node.internal;
    assert(internal->size_keys <= t->max_keys);
    assert(internal->size_children == internal->size_keys + 1);
    if (is_root) {
        assert(internal->size_keys >= 1);
    } else {
        assert(internal->size_keys >= t->min_keys);
    }

    for (size_t i = 0; i < internal->size_keys; i++) {
        slice k = internal->keys[i];
        if (has_min) {
            assert(test_slice_cmp(k, min_key) >= 0);
        }
        if (has_max) {
            assert(test_slice_cmp(k, max_key) < 0);
        }
        if (i > 0) {
            assert(test_slice_cmp(internal->keys[i - 1], k) < 0);
        }
    }

    size_t total = 0;
    for (size_t i = 0; i < internal->size_children; i++) {
        bool child_has_min = (i > 0) ? true : has_min;
        slice child_min = (i > 0) ? internal->keys[i - 1] : min_key;
        bool child_has_max = (i < internal->size_keys) ? true : has_max;
        slice child_max = (i < internal->size_keys) ? internal->keys[i] : max_key;
        total += verify_node(t, internal->children[i], false, child_has_min, child_min,
                             child_has_max, child_max, depth + 1, expected_leaf_depth);
    }
    return total;
}

static void verify_b_plus_tree(const b_plus_tree* t) {
    assert(t != nullptr && t->root != nullptr);
    int leaf_depth = -1;
    slice empty = {.bytes = nullptr, .size = 0};
    size_t tree_count = verify_node(t, t->root, true, false, empty, false, empty, 0, &leaf_depth);
    assert(tree_count == t->size);

    const b_plus_tree_node* cur = t->root;
    while (cur->type != LEAF_NODE) {
        cur = cur->node.internal.children[0];
    }
    const b_plus_tree_leaf_node* leaf = &cur->node.leaf;
    size_t chain_count = 0;
    bool has_prev = false;
    slice prev_key = empty;
    while (leaf != nullptr) {
        for (size_t i = 0; i < leaf->size_records; i++) {
            slice k = leaf->records[i].key;
            if (has_prev) {
                assert(test_slice_cmp(prev_key, k) < 0);
            }
            prev_key = k;
            has_prev = true;
            chain_count += 1;
        }
        leaf = leaf->next;
    }
    assert(chain_count == t->size);
}

static void b_plus_tree_test_delete_ascending(size_t order, int n) {
    b_plus_tree* tree = b_plus_tree_new(order);
    assert(tree != nullptr);

    for (int i = 1; i <= n; i++) {
        assert(insert_int(tree, i, i * 10));
    }
    verify_b_plus_tree(tree);

    int val = 0;
    for (int i = 1; i <= n; i++) {
        assert(delete_int(tree, i));
        verify_b_plus_tree(tree);
        assert(!find_int(tree, i, &val));
    }
    assert(tree->size == 0);
    assert(tree->root->type == LEAF_NODE);

    b_plus_tree_free(tree);
    printf("PASS: b_plus_tree_test_delete_ascending(order=%zu, n=%d)\n", order, n);
}

static void b_plus_tree_test_delete_descending(size_t order, int n) {
    b_plus_tree* tree = b_plus_tree_new(order);
    assert(tree != nullptr);

    for (int i = 1; i <= n; i++) {
        assert(insert_int(tree, i, i * 10));
    }
    verify_b_plus_tree(tree);

    int val = 0;
    for (int i = n; i >= 1; i--) {
        assert(delete_int(tree, i));
        verify_b_plus_tree(tree);
        assert(!find_int(tree, i, &val));
    }
    assert(tree->size == 0);
    assert(tree->root->type == LEAF_NODE);

    b_plus_tree_free(tree);
    printf("PASS: b_plus_tree_test_delete_descending(order=%zu, n=%d)\n", order, n);
}

static void b_plus_tree_test_mixed_operations(size_t order) {
    enum { KEY_RANGE = 128 };
    bool expected_present[KEY_RANGE] = {false};
    int expected_values[KEY_RANGE] = {0};

    b_plus_tree* tree = b_plus_tree_new(order);
    assert(tree != nullptr);

    unsigned int state = 123456789u;
    for (int step = 0; step < 1500; step++) {
        state = state * 1664525u + 1013904223u;
        int key = (int)(state % KEY_RANGE);
        unsigned int op = (state / 256u) % 3;

        if (op == 0 || op == 1) {
            int value = (int)(state % 65536u) - 32768;
            assert(insert_int(tree, key, value));
            expected_present[key] = true;
            expected_values[key] = value;
        } else {
            assert(delete_int(tree, key));
            expected_present[key] = false;
        }

        if (step % 25 == 0) {
            verify_b_plus_tree(tree);
        }

        int val = 0;
        bool found = find_int(tree, key, &val);
        assert(found == expected_present[key]);
        if (found) {
            assert(val == expected_values[key]);
        }
    }

    verify_b_plus_tree(tree);
    for (int k = 0; k < KEY_RANGE; k++) {
        int val = 0;
        bool found = find_int(tree, k, &val);
        assert(found == expected_present[k]);
        if (found) {
            assert(val == expected_values[k]);
        }
    }

    b_plus_tree_free(tree);
    printf("PASS: b_plus_tree_test_mixed_operations(order=%zu)\n", order);
}

static void b_plus_tree_test_variable_length_keys(void) {
    b_plus_tree* tree = b_plus_tree_new(2);
    assert(tree != nullptr);

    // Invalid empty/null slices should be rejected cleanly
    slice null_slice = {.bytes = nullptr, .size = 0};
    uint8_t dummy = 'x';
    slice zero_len = {.bytes = &dummy, .size = 0};
    assert(!b_plus_tree_insert(tree, null_slice, 1));
    assert(!b_plus_tree_insert(tree, zero_len, 1));
    assert(!b_plus_tree_find(tree, null_slice, nullptr));
    assert(!b_plus_tree_delete(tree, zero_len));

    // Shared prefixes and different lengths
    const char* words[] = {"a", "ab", "abc", "aa", "b", "ba", "banana", "band", "cat", "car"};
    size_t word_count = sizeof(words) / sizeof(words[0]);
    for (size_t i = 0; i < word_count; i++) {
        assert(b_plus_tree_insert(tree, str_slice(words[i]), (int)i));
    }
    verify_b_plus_tree(tree);

    int val = 0;
    for (size_t i = 0; i < word_count; i++) {
        assert(b_plus_tree_find(tree, str_slice(words[i]), &val));
        assert(val == (int)i);
    }

    // Binary keys containing zero bytes (must not stop at '\0')
    uint8_t bin1[3] = {'a', 0, 'x'};
    uint8_t bin2[3] = {'a', 0, 'y'};
    assert(b_plus_tree_insert(tree, (slice){.bytes = bin1, .size = 3}, 101));
    assert(b_plus_tree_insert(tree, (slice){.bytes = bin2, .size = 3}, 102));
    assert(b_plus_tree_find(tree, (slice){.bytes = bin1, .size = 3}, &val) && val == 101);
    assert(b_plus_tree_find(tree, (slice){.bytes = bin2, .size = 3}, &val) && val == 102);

    // Reusing one stack buffer across inserts proves the tree clones key bytes
    char buf[16];
    for (int i = 0; i < 20; i++) {
        int len = snprintf(buf, sizeof(buf), "key-%02d", i);
        assert(len > 0);
        assert(b_plus_tree_insert(tree, (slice){.bytes = (uint8_t*)buf, .size = (size_t)len}, i));
    }
    verify_b_plus_tree(tree);

    for (int i = 0; i < 20; i++) {
        int len = snprintf(buf, sizeof(buf), "key-%02d", i);
        assert(b_plus_tree_find(tree, (slice){.bytes = (uint8_t*)buf, .size = (size_t)len}, &val));
        assert(val == i);
    }

    // Delete everything and check invariants
    for (size_t i = 0; i < word_count; i++) {
        assert(b_plus_tree_delete(tree, str_slice(words[i])));
        verify_b_plus_tree(tree);
    }
    assert(b_plus_tree_delete(tree, (slice){.bytes = bin1, .size = 3}));
    assert(b_plus_tree_delete(tree, (slice){.bytes = bin2, .size = 3}));
    for (int i = 0; i < 20; i++) {
        int len = snprintf(buf, sizeof(buf), "key-%02d", i);
        assert(b_plus_tree_delete(tree, (slice){.bytes = (uint8_t*)buf, .size = (size_t)len}));
        verify_b_plus_tree(tree);
    }
    assert(tree->size == 0);

    b_plus_tree_free(tree);
    printf("PASS: b_plus_tree_test_variable_length_keys()\n");
}

static void run_b_plus_tree_tests(void) {
    b_plus_tree_test_simple_inserts();
    b_plus_tree_test_split();
    b_plus_tree_test_insert_multi_level();
    b_plus_tree_test_simple_delete();
    b_plus_tree_test_leaf_borrow();
    b_plus_tree_test_leaf_merge();
    b_plus_tree_test_variable_length_keys();

    size_t orders[] = {1, 2, 3, 5};
    for (size_t i = 0; i < sizeof(orders) / sizeof(orders[0]); i++) {
        b_plus_tree_test_delete_ascending(orders[i], 100);
        b_plus_tree_test_delete_descending(orders[i], 100);
        b_plus_tree_test_mixed_operations(orders[i]);
    }
    printf("All B+ tree tests passed!\n");
}

int main(void) {
    run_b_plus_tree_tests();
}
