#include "b_tree.h"
#include <assert.h>
#include <stdio.h>

static size_t validate_node(const b_tree *t, const b_tree_node *node, bool is_root, bool has_min,
                            int min_key, bool has_max, int max_key, size_t depth,
                            int *expected_leaf_depth) {
    assert(node != nullptr);
    assert(node->size_records <= t->max_node_records);
    if (!is_root) {
        assert(node->size_records >= t->order);
    } else if (node->size_children > 0) {
        assert(node->size_records >= 1);
    }

    for (size_t i = 0; i < node->size_records; i++) {
        assert(node->records[i] != nullptr);
        int k = node->records[i]->key;
        if (has_min) {
            assert(k > min_key);
        }
        if (has_max) {
            assert(k < max_key);
        }
        if (i > 0) {
            assert(k > node->records[i - 1]->key);
        }
    }

    size_t total = node->size_records;

    if (node->size_children == 0) {
        if (*expected_leaf_depth == -1) {
            *expected_leaf_depth = (int)depth;
        } else {
            assert((int)depth == *expected_leaf_depth);
        }
        return total;
    }

    assert(node->size_children == node->size_records + 1);
    for (size_t i = 0; i < node->size_children; i++) {
        bool child_has_min = (i > 0) ? true : has_min;
        int child_min = (i > 0) ? node->records[i - 1]->key : min_key;
        bool child_has_max = (i < node->size_records) ? true : has_max;
        int child_max = (i < node->size_records) ? node->records[i]->key : max_key;

        total += validate_node(t, node->children[i], false, child_has_min, child_min, child_has_max,
                               child_max, depth + 1, expected_leaf_depth);
    }

    return total;
}

static void validate_tree(const b_tree *t, size_t expected_count) {
    assert(t != nullptr);
    assert(t->root != nullptr);
    int leaf_depth = -1;
    size_t count = validate_node(t, t->root, true, false, 0, false, 0, 0, &leaf_depth);
    assert(count == expected_count);
}

static bool lookup_value(const b_tree *t, int key, int *out_value) {
    const b_tree_node *cur = t->root;
    while (cur != nullptr) {
        size_t i = 0;
        for (; i < cur->size_records; i++) {
            if (key == cur->records[i]->key) {
                *out_value = cur->records[i]->value;
                return true;
            }
            if (key < cur->records[i]->key) {
                break;
            }
        }
        if (cur->size_children == 0) {
            return false;
        }
        cur = cur->children[i];
    }
    return false;
}

static void test_ascending(size_t order, int n) {
    b_tree *t = new_b_tree(order);
    assert(t != nullptr);
    validate_tree(t, 0);

    for (int i = 1; i <= n; i++) {
        assert(b_tree_add(t, i, i * 10));
        validate_tree(t, (size_t)i);
    }
    for (int i = 1; i <= n; i++) {
        int val = 0;
        assert(lookup_value(t, i, &val));
        assert(val == i * 10);
    }
    free_b_tree(t);
    printf("PASS: test_ascending(order=%zu, n=%d)\n", order, n);
}

static void test_descending(size_t order, int n) {
    b_tree *t = new_b_tree(order);
    assert(t != nullptr);

    for (int i = n; i >= 1; i--) {
        assert(b_tree_add(t, i, i * 10));
        validate_tree(t, (size_t)(n - i + 1));
    }
    for (int i = 1; i <= n; i++) {
        int val = 0;
        assert(lookup_value(t, i, &val));
        assert(val == i * 10);
    }
    free_b_tree(t);
    printf("PASS: test_descending(order=%zu, n=%d)\n", order, n);
}

static void test_scrambled(size_t order, int n) {
    b_tree *t = new_b_tree(order);
    assert(t != nullptr);

    // 37 is coprime with 100 and 1000, so this visits every key in [0, n) once
    for (int i = 0; i < n; i++) {
        int key = (i * 37) % n;
        assert(b_tree_add(t, key, key + 1000));
        validate_tree(t, (size_t)(i + 1));
    }
    for (int key = 0; key < n; key++) {
        int val = 0;
        assert(lookup_value(t, key, &val));
        assert(val == key + 1000);
    }
    free_b_tree(t);
    printf("PASS: test_scrambled(order=%zu, n=%d)\n", order, n);
}

static void test_upserts(size_t order, int n) {
    b_tree *t = new_b_tree(order);
    assert(t != nullptr);

    for (int i = 0; i < n; i++) {
        assert(b_tree_add(t, i, i));
    }
    validate_tree(t, (size_t)n);

    // Upsert every key (covers both internal nodes and leaves, including full nodes)
    for (int i = 0; i < n; i++) {
        assert(b_tree_add(t, i, i * -5));
        validate_tree(t, (size_t)n);
    }
    for (int i = 0; i < n; i++) {
        int val = 0;
        assert(lookup_value(t, i, &val));
        assert(val == i * -5);
    }
    free_b_tree(t);
    printf("PASS: test_upserts(order=%zu, n=%d)\n", order, n);
}

static void test_delete_ascending(size_t order, int n) {
    b_tree *t = new_b_tree(order);
    assert(t != nullptr);

    for (int i = 1; i <= n; i++) {
        assert(b_tree_add(t, i, i * 10));
    }
    validate_tree(t, (size_t)n);

    for (int i = 1; i <= n; i++) {
        assert(b_tree_delete(t, i));
        validate_tree(t, (size_t)(n - i));

        int val = 0;
        assert(!lookup_value(t, i, &val));
        for (int j = i + 1; j <= n; j++) {
            assert(lookup_value(t, j, &val));
            assert(val == j * 10);
        }
    }

    free_b_tree(t);
    printf("PASS: test_delete_ascending(order=%zu, n=%d)\n", order, n);
}

static void test_delete_descending(size_t order, int n) {
    b_tree *t = new_b_tree(order);
    assert(t != nullptr);

    for (int i = 1; i <= n; i++) {
        assert(b_tree_add(t, i, i * 10));
    }
    validate_tree(t, (size_t)n);

    for (int i = n; i >= 1; i--) {
        assert(b_tree_delete(t, i));
        validate_tree(t, (size_t)(i - 1));

        int val = 0;
        assert(!lookup_value(t, i, &val));
        for (int j = 1; j < i; j++) {
            assert(lookup_value(t, j, &val));
            assert(val == j * 10);
        }
    }

    free_b_tree(t);
    printf("PASS: test_delete_descending(order=%zu, n=%d)\n", order, n);
}

static void test_delete_scrambled(size_t order, int n) {
    b_tree *t = new_b_tree(order);
    assert(t != nullptr);

    // 37 and 53 are both coprime with 100 and 1000
    for (int i = 0; i < n; i++) {
        int key = (i * 37) % n;
        assert(b_tree_add(t, key, key + 1000));
    }
    validate_tree(t, (size_t)n);

    for (int i = 0; i < n; i++) {
        int key = (i * 53) % n;
        assert(b_tree_delete(t, key));
        validate_tree(t, (size_t)(n - i - 1));

        int val = 0;
        assert(!lookup_value(t, key, &val));
    }

    free_b_tree(t);
    printf("PASS: test_delete_scrambled(order=%zu, n=%d)\n", order, n);
}

static void test_delete_edge_cases(size_t order) {
    b_tree *t = new_b_tree(order);
    assert(t != nullptr);

    // Deleting from an empty tree
    assert(b_tree_delete(t, 42));
    validate_tree(t, 0);

    // Insert even keys [0, 2, 4, ..., 38]
    for (int i = 0; i < 20; i++) {
        assert(b_tree_add(t, i * 2, i * 100));
    }
    validate_tree(t, 20);

    // Delete non-existent keys (below min, in between, above max)
    assert(b_tree_delete(t, -10));
    assert(b_tree_delete(t, 1));
    assert(b_tree_delete(t, 17));
    assert(b_tree_delete(t, 999));
    validate_tree(t, 20);

    // Delete all keys down to an empty root
    for (int i = 0; i < 20; i++) {
        assert(b_tree_delete(t, i * 2));
        validate_tree(t, (size_t)(19 - i));
    }

    // Re-insert into the same tree after shrinking back to an empty root
    for (int i = 1; i <= 30; i++) {
        assert(b_tree_add(t, i, i * -3));
        validate_tree(t, (size_t)i);
    }
    for (int i = 1; i <= 30; i++) {
        int val = 0;
        assert(lookup_value(t, i, &val));
        assert(val == i * -3);
    }

    free_b_tree(t);
    printf("PASS: test_delete_edge_cases(order=%zu)\n", order);
}

int main(void) {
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
    }
    test_scrambled(2, 1000);
    test_delete_scrambled(1, 1000);
    test_delete_scrambled(2, 1000);

    printf("All B-tree tests passed!\n");
    return 0;
}
