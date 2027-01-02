#pragma once
#include <stddef.h>
#include <stdint.h>

typedef enum NodeType { INTERNAL_NODE, LEAF_NODE } node_type;

/*
 * Byte slice to represent keys
 */
typedef struct Slice {
    uint8_t* bytes;
    size_t size;
} slice;

typedef struct BPlusTreeNode b_plus_tree_node;

typedef struct BPlusTreeRecord {
    slice key;
    int value;
} b_plus_tree_record;

typedef struct BPlusTreeLeafNode b_plus_tree_leaf_node;

struct BPlusTreeLeafNode {
    size_t size_records;
    b_plus_tree_record* records;
    b_plus_tree_leaf_node* next;
};

typedef struct BPlusTreeInternalNode {
    size_t size_keys;
    slice* keys;
    size_t size_children;
    b_plus_tree_node** children;
} b_plus_tree_internal_node;

struct BPlusTreeNode {
    node_type type;
    union {
        b_plus_tree_leaf_node leaf;
        b_plus_tree_internal_node internal;
    } node;
};

typedef struct BPlusTree {
    size_t order;

    size_t min_keys;
    size_t max_keys;

    size_t min_records;
    size_t max_records;

    size_t max_children;
    size_t size;
    b_plus_tree_node* root;
} b_plus_tree;

b_plus_tree* b_plus_tree_new(size_t order);
void b_plus_tree_free(b_plus_tree* t);
bool b_plus_tree_find(const b_plus_tree* t, slice key, int* result);
bool b_plus_tree_insert(b_plus_tree* t, slice key, int value);
bool b_plus_tree_delete(b_plus_tree* t, slice key);
