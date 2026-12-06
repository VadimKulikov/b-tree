#include "b_tree.h"
#include "stack.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

typedef struct split_result {
    b_tree_record *promoted;
    b_tree_node *right_child;
} split_result;

typedef struct trace_result {
    stack_t *path;
    b_tree_node *node;
    size_t pos;
    bool contains_key;
} trace_result;

static b_tree_node *new_node(b_tree *t) {
    b_tree_node *node = malloc(sizeof(b_tree_node));
    if (node == nullptr) {
        return nullptr;
    }

    // we reserve extra space to gracefully handle case when node overflows and needs to be split
    b_tree_record **records = malloc(sizeof(b_tree_record *) * (t->max_node_records + 1));
    if (records == nullptr) {
        free(node);
        return nullptr;
    }
    b_tree_node **children = malloc(sizeof(b_tree_node *) * (t->max_node_children + 1));
    if (children == nullptr) {
        free(node);
        free(records);
        return nullptr;
    }
    node->records = records;
    node->children = children;
    node->size_records = 0;
    node->size_children = 0;
    return node;
}

b_tree *new_b_tree(size_t order) {
    // for learning we support b trees of order up to 1024
    if (order == 0 || order > 1024) {
        return nullptr;
    }
    b_tree *tree = malloc(sizeof(b_tree));
    if (tree == nullptr) {
        return nullptr;
    }

    // each node can store up to 2order keys and (2order + 1) children;
    tree->max_node_records = 2 * order;
    tree->max_node_children = (2 * order) + 1;

    b_tree_node *root = new_node(tree);
    if (root == nullptr) {
        free(tree);
        return nullptr;
    }
    tree->root = root;
    tree->order = order;
    return tree;
}

static void free_node(b_tree_node *n) {
    if (n == nullptr) {
        return;
    }
    for (size_t i = 0; i < n->size_children; i++) {
        free_node(n->children[i]);
    }
    free(n->children);
    for (size_t i = 0; i < n->size_records; i++) {
        b_tree_record *r = n->records[i];
        free(r);
    }
    free(n->records);
    free(n);
}

void free_b_tree(b_tree *t) {
    if (t == nullptr) {
        return;
    }
    free_node(t->root);
    free(t);
}

static bool is_internal(const b_tree_node *node) {
    return node->size_children != 0;
}

static size_t find_pos(const b_tree_node *node, int key) {
    size_t pos = 0;
    for (; pos < node->size_records; pos++) {
        // found position where our new record should be
        if (node->records[pos]->key >= key) {
            break;
        }
    }
    return pos;
}

static bool insert_record_leaf(b_tree_node *node, int key, int value) {
    size_t size_records = node->size_records;
    b_tree_record **records = node->records;

    size_t pos = find_pos(node, key);

    // upsert in leaf
    if (pos < node->size_records && records[pos]->key == key) {
        records[pos]->value = value;
        return true;
    }

    // insert new record into node
    b_tree_record *r = malloc(sizeof(b_tree_record));
    if (r == nullptr) {
        return false;
    }
    r->key = key;
    r->value = value;
    // perform shift
    size_t move_to = size_records;
    while (move_to != pos) {
        records[move_to] = records[move_to - 1];
        move_to -= 1;
    }
    // insert new record into correct position
    records[pos] = r;
    node->size_records += 1;
    return true;
}

static void insert_record_internal(b_tree_node *node, b_tree_record *record,
                                   b_tree_node *right_child) {
    size_t size_records = node->size_records;
    b_tree_record **records = node->records;

    size_t pos = find_pos(node, record->key);
    // perform shift
    size_t move_to = size_records;
    while (move_to != pos) {
        records[move_to] = records[move_to - 1];
        move_to -= 1;
    }
    // insert new record into correct position
    records[pos] = record;
    node->size_records += 1;

    // shift children to insert new child;
    move_to = node->size_children;
    b_tree_node **children = node->children;
    while (move_to != pos + 1) {
        children[move_to] = children[move_to - 1];
        move_to -= 1;
    }
    children[pos + 1] = right_child;
    node->size_children += 1;
}

// return promoted record and right child
static split_result split_node(b_tree *t, b_tree_node *node) {
    b_tree_node *new = new_node(t);
    if (new == nullptr) {
        return (split_result){};
    }

    // copy right side data to new node
    size_t starting_from = t->order + 1;

    memcpy(new->records, &node->records[starting_from], sizeof(*new->records) * t->order);
    new->size_records = t->order;
    node->size_records = t->order;

    b_tree_record *promoted = node->records[t->order];
    node->records[t->order] = nullptr;

    if (is_internal(node)) {
        // in internal node we also need to copy children
        size_t starting_from = t->order + 1;

        memcpy(new->children, &node->children[starting_from],
               sizeof(*new->children) * (t->order + 1));
        new->size_children = t->order + 1;
        node->size_children = t->order + 1;
    }

    return (split_result){.promoted = promoted, .right_child = new};
}

static trace_result find_node(b_tree *t, int key) {
    stack_t *path = stack_new(8);
    if (path == nullptr) {
        return (trace_result){.path = nullptr, .node = nullptr, .pos = 0};
    }
    b_tree_node *current_node = t->root;
    size_t pos = 0;
    while (is_internal(current_node)) {
        //  linear search for correct child index
        pos = find_pos(current_node, key);
        // current node contains needed key
        if (pos < current_node->size_records && key == current_node->records[pos]->key) {
            return (trace_result){
                .path = path, .node = current_node, .pos = pos, .contains_key = true};
        }
        if (!stack_push(path, current_node)) {
            // we have failed to trace path correctly so any operation depending on it will not be
            // performed correctly
            stack_free(path);
            return (trace_result){
                .path = nullptr, .node = nullptr, .pos = 0, .contains_key = false};
        }
        current_node = current_node->children[pos];
    }
    // search in leaf
    pos = find_pos(current_node, key);
    bool contains_key = false;
    if (pos < current_node->size_records && key == current_node->records[pos]->key) {
        contains_key = true;
    }

    return (trace_result){
        .path = path, .node = current_node, .pos = pos, .contains_key = contains_key};
}

bool b_tree_add(b_tree *t, int key, int value) {
    // validate
    if (t == nullptr || t->root == nullptr) {
        return false;
    }
    trace_result tr = find_node(t, key);
    if (tr.node == nullptr) {
        return false;
    }
    b_tree_node *current_node = tr.node;

    // upsert case
    if (tr.contains_key) {
        current_node->records[tr.pos]->value = value;
        stack_free(tr.path);
        return true;
    }

    // current node is the node to insert value to
    if (!insert_record_leaf(current_node, key, value)) {
        // failed to insert, terminate here
        stack_free(tr.path);
        return false;
    }

    while (current_node->size_records > t->max_node_records) {
        // while current node is overflown
        split_result r = split_node(t, current_node);
        if (r.promoted == nullptr) {
            stack_free(tr.path);
            return false;
        }
        b_tree_node *parent = (b_tree_node *)stack_pop(tr.path);
        if (parent != nullptr) {
            // if not at root insert record and move on
            current_node = parent;
            insert_record_internal(current_node, r.promoted, r.right_child);
        } else {
            // we are at root, need to create new root
            b_tree_node *new_root = new_node(t);
            if (new_root == nullptr) {
                stack_free(tr.path);
                return false;
            }
            new_root->records[0] = r.promoted;
            new_root->children[0] = current_node;
            new_root->children[1] = r.right_child;
            new_root->size_children += 2;
            new_root->size_records += 1;
            t->root = new_root;
            break;
        }
    }

    stack_free(tr.path);
    return true;
}

bool b_tree_find(const b_tree *t, int key, int *result) {
    if (t == nullptr) {
        return false;
    }
    const b_tree_node *current_node = t->root;

    while (current_node != nullptr) {
        size_t pos = find_pos(current_node, key);
        if (pos < current_node->size_records && current_node->records[pos]->key == key) {
            if (result != nullptr) {
                *result = current_node->records[pos]->value;
            }
            return true;
        } else if (pos < current_node->size_children) {
            current_node = current_node->children[pos];
        } else {
            break;
        }
    }

    return false;
}

static void borrow_from_left(b_tree_node *left, b_tree_node *parent, size_t separator_idx,
                             b_tree_node *current) {
    // shift records to the right
    size_t move_to = current->size_records;
    while (move_to != 0) {
        current->records[move_to] = current->records[move_to - 1];
        move_to -= 1;
    }
    // move separator into current node
    current->records[0] = parent->records[separator_idx];
    current->size_records += 1;

    // move left sibling last record to parent
    size_t left_last_idx = left->size_records - 1;
    parent->records[separator_idx] = left->records[left_last_idx];
    left->records[left_last_idx] = nullptr;
    left->size_records -= 1;
    if (is_internal(current)) {
        // shift children to the right and move lefts last children to the first spot
        size_t move_to = current->size_children;
        while (move_to != 0) {
            current->children[move_to] = current->children[move_to - 1];
            move_to -= 1;
        }
        size_t left_last_children_idx = left->size_children - 1;
        current->children[0] = left->children[left_last_children_idx];
        current->size_children += 1;
        left->children[left_last_children_idx] = nullptr;
        left->size_children -= 1;
    }
}

static void borrow_from_right(b_tree_node *right, b_tree_node *parent, size_t separator_idx,
                              b_tree_node *current) {
    // move separator into current node
    current->records[current->size_records] = parent->records[separator_idx];
    current->size_records += 1;

    // move left sibling last record to parent
    parent->records[separator_idx] = right->records[0];
    // shift all records to the left
    for (size_t moved = 1; moved < right->size_records; moved++) {
        right->records[moved - 1] = right->records[moved];
    }
    right->records[right->size_records - 1] = nullptr;
    right->size_records -= 1;

    if (is_internal(current)) {
        // move right first children to the last spot
        current->children[current->size_children] = right->children[0];
        for (size_t moved = 1; moved < right->size_children; moved++) {
            right->children[moved - 1] = right->children[moved];
        }
        right->children[right->size_children - 1] = nullptr;
        right->size_children -= 1;
        current->size_children += 1;
    }
}

static void merge_nodes(b_tree_node *left, b_tree_node *parent, size_t sep_idx,
                        b_tree_node *right) {
    // move separator from parent to the end of left
    left->records[left->size_records] = parent->records[sep_idx];
    left->size_records += 1;

    // copy all right data to the end of left
    memcpy(&left->records[left->size_records], right->records,
           sizeof(*right->records) * right->size_records);
    left->size_records += right->size_records;
    if (is_internal(right)) {
        memcpy(&left->children[left->size_children], right->children, sizeof(*right->children) * right->size_children);
        left->size_children += right->size_children;
    }
    free(right->records);
    free(right->children);
    free(right);

    // remove separator from parent
    for (size_t moved = sep_idx + 1; moved < parent->size_records; moved++) {
        parent->records[moved - 1] = parent->records[moved];
    }
    parent->records[parent->size_records - 1] = nullptr;
    parent->size_records -= 1;

    // remove pointer to the right from parent
    for (size_t moved = sep_idx + 2; moved < parent->size_children; moved++) {
        parent->children[moved - 1] = parent->children[moved];
    }
    parent->children[parent->size_children - 1] = nullptr;
    parent->size_children -= 1;
}

bool b_tree_delete(b_tree *t, int key) {
    if (t == nullptr) {
        return false;
    }

    trace_result tr = find_node(t, key);
    if (tr.node == nullptr) {
        stack_free(tr.path);
        return false;
    }
    if (!tr.contains_key) {
        stack_free(tr.path);
        return true;
    }

    // search for predecessor
    if (is_internal(tr.node)) {
        if (!stack_push(tr.path, tr.node)) {
            // we have failed to trace path
            stack_free(tr.path);
            return false;
        }
        b_tree_node *predecessor_node = tr.node->children[tr.pos];
        while (is_internal(predecessor_node)) {
            if (!stack_push(tr.path, predecessor_node)) {
                // we have failed to trace path
                stack_free(tr.path);
                return false;
            }
            predecessor_node = predecessor_node->children[predecessor_node->size_children - 1];
        }

        // current node is leaf with predecessor of removed record
        size_t predecessor_idx = predecessor_node->size_records - 1;
        // swap predecessor record with deleted record
        b_tree_record *tmp = tr.node->records[tr.pos];
        tr.node->records[tr.pos] = predecessor_node->records[predecessor_idx];
        predecessor_node->records[predecessor_idx] = tmp;

        // now record to remove lives in leaf
        tr.node = predecessor_node;
        tr.pos = predecessor_node->size_records - 1;
    }

    // remove record from leaf
    free(tr.node->records[tr.pos]);
    size_t moved = tr.pos + 1;
    while (moved < tr.node->size_records) {
        tr.node->records[moved - 1] = tr.node->records[moved];
        moved += 1;
    }
    tr.node->records[tr.node->size_records - 1] = nullptr;
    tr.node->size_records -= 1;

    // fix underflow
    b_tree_node *current_node = tr.node;
    while (current_node != t->root && current_node->size_records < t->order) {
        b_tree_node *parent = stack_pop(tr.path);
        // find which index current node occupies
        size_t idx = 0;
        for (; idx < parent->size_children; idx++) {
            if (parent->children[idx] == current_node) {
                break;
            }
        }
        b_tree_node *left_sibling = nullptr;
        b_tree_node *right_sibling = nullptr;
        if (idx > 0) {
            left_sibling = parent->children[idx - 1];
        }
        if (idx < parent->size_children - 1) {
            right_sibling = parent->children[idx + 1];
        }

        if (left_sibling != nullptr && left_sibling->size_records > t->order) {
            borrow_from_left(left_sibling, parent, idx - 1, current_node);
            // parent record number did not change so we are safe to return here
            break;
        } else if (right_sibling != nullptr && right_sibling->size_records > t->order) {
            borrow_from_right(right_sibling, parent, idx, current_node);
            break;
        } else {
            b_tree_node *left = nullptr;
            b_tree_node *right = nullptr;
            size_t sep_idx = 0;
            // merge
            if (left_sibling != nullptr) {
                left = left_sibling;
                right = current_node;
                sep_idx = idx - 1;
            } else {
                left = current_node;
                right = right_sibling;
                sep_idx = 0;
            }

            merge_nodes(left, parent, sep_idx, right);

            if (parent == t->root && parent->size_records == 0) {
                // set new root and break;
                t->root = left;
                free(parent->records);
                free(parent->children);
                free(parent);
                break;
            }

            current_node = parent;
        }
    }

    stack_free(tr.path);
    return true;
}
