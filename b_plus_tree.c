#include "b_plus_tree.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

/*
 * Node split creates a key, that is promoted
 * and new node which is created during the split.
 * Old node pointer stays the same an does not need to cahnge.
 */
typedef struct split_result {
    // in b+-tree only keys can be promoted up from nodes
    int promoted_key;
    b_plus_tree_node* new_right_sibling;
} split_result;

static b_plus_tree_node* new_node(node_type type, const b_plus_tree* t) {
    b_plus_tree_node* n = malloc(sizeof(b_plus_tree_node));
    if (n == nullptr) {
        return nullptr;
    }
    n->type = type;
    if (type == LEAF_NODE) {
        // we reserve extra space to gracefully handle case when node overflows and needs to be
        // split
        b_plus_tree_record* records =
            malloc(sizeof(b_plus_tree_record) * (t->max_node_records + 1));
        if (records == nullptr) {
            free(n);
            return nullptr;
        }
        n->node.leaf =
            (b_plus_tree_leaf_node){.next = nullptr, .size_records = 0, .records = records};

    } else {
        b_plus_tree_node** children =
            malloc(sizeof(b_plus_tree_node*) * (t->max_node_children + 1));
        if (children == nullptr) {
            free(n);
            return nullptr;
        }
        int* keys = malloc(sizeof(int) * (t->max_keys + 1));
        if (keys == nullptr) {
            free(children);
            free(n);
            return nullptr;
        }
        n->node.internal = (b_plus_tree_internal_node){
            .children = children, .size_children = 0, .keys = keys, .size_keys = 0};
    }
    return n;
}

b_plus_tree* b_plus_tree_new(size_t order) {
    if (order == 0 || order > 1024) {
        return nullptr;
    }
    b_plus_tree* tree = malloc(sizeof(b_plus_tree));
    if (tree == nullptr) {
        return nullptr;
    }

    // each node can store up to 2order keys and (2order + 1) children;
    tree->order = order;
    tree->size = 0;
    tree->max_node_records = 2 * order;
    tree->max_node_children = (2 * order) + 1;
    tree->max_keys = 2 * order;
    b_plus_tree_node* root = new_node(LEAF_NODE, tree);
    if (root == nullptr) {
        free(tree);
        return nullptr;
    }
    tree->root = root;
    return tree;
}

static void free_node(b_plus_tree_node* node) {
    if (node == nullptr) {
        return;
    }
    if (node->type == LEAF_NODE) {
        b_plus_tree_leaf_node leaf = node->node.leaf;
        free(leaf.records);
    } else {
        b_plus_tree_internal_node internal = node->node.internal;
        for (size_t i = 0; i < internal.size_children; i++) {
            free_node(internal.children[i]);
        }
        free(internal.children);
        free(internal.keys);
    }
    free(node);
}

void b_plus_tree_free(b_plus_tree* t) {
    if (t == nullptr) {
        return;
    }

    if (t->root != nullptr) {
        free_node(t->root);
    }

    free(t);
}

/*
 * Finds where record with a certain key is at or at which position is should be inserted
 */
static size_t leaf_search_pos(const b_plus_tree_leaf_node* node, int key) {
    size_t left = 0;
    size_t right = node->size_records;
    while (left < right) {
        // overflow fix
        size_t mid = left + (right - left) / 2;
        int node_key = node->records[mid].key;
        if (node_key >= key) {
            right = mid;
        } else {
            left = mid + 1;
        }
    }
    return left;
}

/*
 * Returns position of a children whose keys range contain given key
 */
static size_t internal_search_pos(const b_plus_tree_internal_node* node, int key) {
    size_t left = 0;
    size_t right = node->size_keys;
    while (left < right) {
        // overflow fix
        size_t mid = left + (right - left) / 2;
        int node_key = node->keys[mid];
        if (node_key <= key) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }
    return left;
}

bool b_plus_tree_find(const b_plus_tree* t, int key, int* result) {
    if (t == nullptr || t->root == nullptr) {
        return false;
    }
    b_plus_tree_node* current_node = t->root;

    while (current_node->type != LEAF_NODE) {
        size_t child_pos = internal_search_pos(&current_node->node.internal, key);
        current_node = current_node->node.internal.children[child_pos];
    }

    b_plus_tree_leaf_node* leaf = &current_node->node.leaf;

    size_t rec_pos = leaf_search_pos(leaf, key);
    if (rec_pos >= leaf->size_records) {
        return false;
    }
    b_plus_tree_record rec = leaf->records[rec_pos];
    if (rec.key != key) {
        return false;
    }

    if (result != nullptr) {
        *result = rec.value;
    }

    return true;
}

static void leaf_insert_at(b_plus_tree_leaf_node* node, size_t pos, int key, int value) {
    assert(node != nullptr && pos <= node->size_records);
    b_plus_tree_record rec = {.key = key, .value = value};
    if (pos >= node->size_records) {
        // simple append
        node->records[pos] = rec;
        node->size_records += 1;
        return;
    }

    // otherwise shift records after pos to the right and insert new record
    memmove(&(node->records[pos + 1]), &(node->records[pos]),
            (sizeof(*(node->records)) * (node->size_records - pos)));
    node->records[pos] = rec;
    node->size_records += 1;
}

static split_result leaf_split(b_plus_tree_leaf_node* leaf, const b_plus_tree* t) {
    assert(leaf->size_records == t->max_node_records + 1); // node must be overflown
    b_plus_tree_node* new_right_sibling = new_node(LEAF_NODE, t);
    if (new_right_sibling == nullptr) {
        return (split_result){.new_right_sibling = nullptr};
    }

    // copy records from existing node to the new starting from order
    // because order always points to the middle of full node
    b_plus_tree_leaf_node* new_right_leaf = &new_right_sibling->node.leaf;
    size_t records_to_copy = t->order + 1;
    memcpy(new_right_leaf->records, &(leaf->records[t->order]),
           sizeof(*(leaf->records)) * records_to_copy);
    new_right_leaf->size_records = records_to_copy;
    leaf->size_records = t->order;

    // update pointers
    new_right_leaf->next = leaf->next;
    leaf->next = new_right_leaf;
    return (split_result){.promoted_key = new_right_leaf->records[0].key,
                          .new_right_sibling = new_right_sibling};
}

bool b_plus_tree_insert(b_plus_tree* t, int key, int value) {
    if (t == nullptr || t->root == nullptr) {
        return false;
    }
    // using stack allocated array instead of heap allocated stack like in b-tree
    // so we can reduce number of malloc calls and have less ways to fail an insert
    [[maybe_unused]]
    b_plus_tree_node* path[64];
    size_t current_depth = 0;
    b_plus_tree_node* current_node = t->root;

    while (current_node->type != LEAF_NODE) {
        size_t child_pos = internal_search_pos(&current_node->node.internal, key);
        assert(current_depth < 64);
        path[current_depth] = current_node;
        current_node = current_node->node.internal.children[child_pos];
        current_depth += 1;
    }

    b_plus_tree_leaf_node* leaf = &current_node->node.leaf;
    size_t record_pos = leaf_search_pos(leaf, key);
    if (record_pos < leaf->size_records && leaf->records[record_pos].key == key) {
        leaf->records[record_pos].value = value;
        return true;
    }

    leaf_insert_at(leaf, record_pos, key, value);
    if (leaf->size_records > t->max_node_records) {
        split_result sr = leaf_split(leaf, t);
        if (sr.new_right_sibling == nullptr) {
            return false;
        }
        if (current_depth == 0) {
            b_plus_tree_node* new_root = new_node(INTERNAL_NODE, t);
            if (new_root == nullptr) {
                free_node(sr.new_right_sibling); // the tree is actually broken at this point and we
                                                 // lost half of splitted node keys
                return false;
            }
            b_plus_tree_internal_node* root_as_internal = &new_root->node.internal;
            root_as_internal->keys[0] = sr.promoted_key;
            root_as_internal->size_keys += 1;
            root_as_internal->children[0] = current_node;
            root_as_internal->children[1] = sr.new_right_sibling;
            root_as_internal->size_children += 2;
            t->root = new_root;
        }
    }

    t->size += 1;
    return true;
}
