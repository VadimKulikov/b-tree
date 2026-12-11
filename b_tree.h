#pragma once
#include <stddef.h>

typedef struct BTreeNode b_tree_node;

typedef struct BTreeRecord {
    // for learning purposes we assume that our keys are always ints
    int key;
    // for learning purposes we assume that our b tree can store only ints
    int value;
} b_tree_record;

struct BTreeNode {
    // current number of records in node;
    size_t size_records;
    size_t size_children;
    b_tree_record **records;
    b_tree_node **children;
};

typedef struct BTree {
    // determines max order of tree
    size_t order;
    size_t max_node_records;
    size_t max_node_children;
    size_t size;
    b_tree_node *root;
} b_tree;

b_tree *new_b_tree(size_t order);
void free_b_tree(b_tree *t);
bool b_tree_add(b_tree *t, int key, int value);
bool b_tree_find(const b_tree *t, int key, int *result);
bool b_tree_delete(b_tree *t, int key);
