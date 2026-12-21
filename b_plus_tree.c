#include "b_plus_tree.h"
#include <stdlib.h>

static b_plus_tree_node* new_node(node_type type, b_plus_tree* t) {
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
