#include "b_plus_tree.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/*
 * returns 1 if slice a is bigger than b
 * -1 if a is less than b
 * 0 if they are equal
 */
static int slice_cmp(slice a, slice b) {
    assert(a.bytes != nullptr);
    assert(a.size > 0);
    assert(b.bytes != nullptr);
    assert(b.size > 0);

    size_t min = (a.size > b.size) ? b.size : a.size;
    int byte_cmp_res = memcmp(a.bytes, b.bytes, min);

    if (byte_cmp_res != 0 || a.size == b.size) {
        return byte_cmp_res;
    }

    int size_res = (a.size > b.size) ? 1 : -1;
    return size_res;
}

static slice slice_clone(slice s) {
    assert(s.bytes != nullptr);
    assert(s.size > 0);

    uint8_t* bytes = malloc(sizeof(uint8_t) * s.size);
    if (bytes == nullptr) {
        return (slice){.bytes = nullptr, .size = 0};
    }
    memcpy(bytes, s.bytes, sizeof(uint8_t) * s.size);

    return (slice){.bytes = bytes, .size = s.size};
}

static void slice_free(slice s) {
    assert(s.bytes != nullptr);
    free(s.bytes);
}

/*
 * Node split creates a key, that is promoted
 * and new node which is created during the split.
 * Old node pointer stays the same an does not need to cahnge.
 */
typedef struct SplitResult {
    // in b+-tree only keys can be promoted up from nodes
    slice promoted_key;
    b_plus_tree_node* new_right_sibling;
} split_result;

typedef struct PathNode {
    b_plus_tree_node* node;
    size_t child_pos;
} path_node;

static b_plus_tree_node* new_node(node_type type, const b_plus_tree* t) {
    b_plus_tree_node* n = malloc(sizeof(b_plus_tree_node));
    if (n == nullptr) {
        return nullptr;
    }
    n->type = type;
    if (type == LEAF_NODE) {
        // we reserve extra space to gracefully handle case when node overflows and needs to be
        // split
        b_plus_tree_record* records = malloc(sizeof(b_plus_tree_record) * (t->max_records + 1));
        if (records == nullptr) {
            free(n);
            return nullptr;
        }
        n->node.leaf =
            (b_plus_tree_leaf_node){.next = nullptr, .size_records = 0, .records = records};

    } else {
        b_plus_tree_node** children = malloc(sizeof(b_plus_tree_node*) * (t->max_children + 1));
        if (children == nullptr) {
            free(n);
            return nullptr;
        }
        slice* keys = malloc(sizeof(slice) * (t->max_keys + 1));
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
    tree->max_records = 2 * order;
    tree->min_records = order;
    tree->max_children = (2 * order) + 1;
    tree->max_keys = 2 * order;
    tree->min_keys = order;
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
        for (size_t i = 0; i < leaf.size_records; i++) {
            slice_free(leaf.records[i].key);
        }
        free(leaf.records);
    } else {
        b_plus_tree_internal_node internal = node->node.internal;
        for (size_t i = 0; i < internal.size_children; i++) {
            free_node(internal.children[i]);
        }
        free(internal.children);
        for (size_t i = 0; i < internal.size_keys; i++) {
            slice_free(internal.keys[i]);
        }
        free(internal.keys);
    }
    free(node);
}

static void free_single_node(b_plus_tree_node* node) {
    if (node == nullptr) {
        return;
    }

    if (node->type == LEAF_NODE) {
        free(node->node.leaf.records);
    } else {
        free(node->node.internal.children);
        free(node->node.internal.keys);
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
static size_t leaf_search_pos(const b_plus_tree_leaf_node* node, slice key) {
    size_t left = 0;
    size_t right = node->size_records;
    while (left < right) {
        // overflow fix
        size_t mid = left + (right - left) / 2;
        slice node_key = node->records[mid].key;
        if (slice_cmp(node_key, key) >= 0) {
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
static size_t internal_search_pos(const b_plus_tree_internal_node* node, slice key) {
    size_t left = 0;
    size_t right = node->size_keys;
    while (left < right) {
        // overflow fix
        size_t mid = left + (right - left) / 2;
        slice node_key = node->keys[mid];
        if (slice_cmp(node_key, key) <= 0) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }
    return left;
}

bool b_plus_tree_find(const b_plus_tree* t, slice key, int* result) {
    if (t == nullptr || t->root == nullptr) {
        return false;
    }
    if (key.bytes == nullptr || key.size == 0) {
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
    if (slice_cmp(rec.key, key) != 0) {
        return false;
    }

    if (result != nullptr) {
        *result = rec.value;
    }

    return true;
}

static void leaf_insert_at(b_plus_tree_leaf_node* node, size_t pos, slice key, int value) {
    assert(node != nullptr && pos <= node->size_records);
    b_plus_tree_record rec = {.key = key, .value = value};
    if (pos == node->size_records) {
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

static split_result leaf_split(b_plus_tree_leaf_node* leaf, b_plus_tree_node* new_right_sibling,
                               const b_plus_tree* t, slice promoted_key) {
    assert(leaf->size_records == t->max_records + 1); // node must be overflown
    assert(new_right_sibling != nullptr && new_right_sibling->type == LEAF_NODE);

    // copy records from existing node to the new starting from order
    // because order always points to the middle of full node
    b_plus_tree_leaf_node* new_right_leaf = &new_right_sibling->node.leaf;
    size_t records_to_copy = t->order + 1;
    memcpy(new_right_leaf->records, &(leaf->records[t->order]),
           sizeof(*(leaf->records)) * records_to_copy);
    new_right_leaf->size_records = records_to_copy;
    leaf->size_records = t->order;

    // assert that we have selected promoted key in preallocation phase correctly
    assert(slice_cmp(promoted_key, new_right_leaf->records[0].key) == 0);

    // update pointers
    new_right_leaf->next = leaf->next;
    leaf->next = new_right_leaf;

    return (split_result){.promoted_key = promoted_key, .new_right_sibling = new_right_sibling};
}

static split_result internal_split(b_plus_tree_internal_node* node,
                                   b_plus_tree_node* new_right_sibling, const b_plus_tree* t) {
    assert(node->size_keys == t->max_keys + 1);
    assert(node->size_children == t->max_children + 1);
    assert(new_right_sibling != nullptr && new_right_sibling->type == INTERNAL_NODE);

    slice promoted_key = node->keys[t->order];
    b_plus_tree_internal_node* internal_sibling = &new_right_sibling->node.internal;

    size_t keys_to_copy = t->order;
    memcpy(internal_sibling->keys, &(node->keys[t->order + 1]),
           sizeof(*(node->keys)) * keys_to_copy);
    internal_sibling->size_keys = keys_to_copy;

    size_t children_to_copy = keys_to_copy + 1;
    memcpy(internal_sibling->children, &(node->children[t->order + 1]),
           sizeof(*(node->children)) * children_to_copy);
    internal_sibling->size_children = children_to_copy;
    node->size_keys = t->order;
    node->size_children = node->size_keys + 1;

    return (split_result){.new_right_sibling = new_right_sibling, .promoted_key = promoted_key};
}

static void internal_insert_at(b_plus_tree_internal_node* node, size_t pos, slice key,
                               b_plus_tree_node* right_child) {
    assert(node != nullptr && pos <= node->size_keys);
    if (pos == node->size_keys) {
        // simple append
        node->keys[pos] = key;
        node->size_keys += 1;
        node->children[pos + 1] = right_child;
        node->size_children += 1;
        return;
    }

    // otherwise shift keys and children after pos to the right and insert new record
    memmove(&(node->keys[pos + 1]), &(node->keys[pos]),
            (sizeof(*(node->keys)) * (node->size_keys - pos)));
    node->keys[pos] = key;
    node->size_keys += 1;

    size_t child_pos = pos + 1;
    memmove(&(node->children[child_pos + 1]), &(node->children[child_pos]),
            (sizeof(*(node->children)) * (node->size_children - child_pos)));
    node->children[child_pos] = right_child;
    node->size_children += 1;
}

static bool is_overflown(const b_plus_tree_node* node, const b_plus_tree* t) {
    if (node->type == LEAF_NODE) {
        return node->node.leaf.size_records > t->max_records;
    }

    return node->node.internal.size_keys > t->max_keys;
}

static bool is_full(const b_plus_tree_node* node, const b_plus_tree* t) {
    if (node->type == LEAF_NODE) {
        return node->node.leaf.size_records == t->max_records;
    }

    return node->node.internal.size_keys == t->max_keys;
}

bool b_plus_tree_insert(b_plus_tree* t, slice key, int value) {
    if (t == nullptr || t->root == nullptr) {
        return false;
    }
    if (key.bytes == nullptr || key.size == 0) {
        return false;
    }

    // using stack allocated array instead of heap allocated stack like in b-tree
    // so we can reduce number of malloc calls and have less ways to fail an insert
    path_node path[64];
    size_t current_depth = 0;
    b_plus_tree_node* current_node = t->root;

    while (current_node->type != LEAF_NODE) {
        size_t child_pos = internal_search_pos(&current_node->node.internal, key);
        assert(current_depth < 64);
        path[current_depth] = (path_node){.node = current_node, .child_pos = child_pos};
        current_node = current_node->node.internal.children[child_pos];
        current_depth += 1;
    }

    b_plus_tree_leaf_node* leaf = &current_node->node.leaf;
    size_t record_pos = leaf_search_pos(leaf, key);
    if (record_pos < leaf->size_records && slice_cmp(leaf->records[record_pos].key, key) == 0) {
        leaf->records[record_pos].value = value;
        return true;
    }

    // Tree needs its own copy of key
    slice owned_key = slice_clone(key);
    if (owned_key.bytes == nullptr) {
        return false;
    }
    bool need_leaf = is_full(current_node, t);
    size_t internal_nodes_needed = 0;
    if (need_leaf) {
        // count number of internal nodes needed for a complete insert
        size_t i = current_depth;
        for (; i > 0; i--) {
            if (is_full(path[i - 1].node, t)) {
                internal_nodes_needed += 1;
            } else {
                break;
            }
        }
        // if we run all the way up, that means our root is also full and we need to get an extra
        // internal node for it
        if (i == 0) {
            internal_nodes_needed += 1;
        }
    }

    // pointers to preallocated nodes;
    b_plus_tree_node* prealloc_leaf = nullptr;
    b_plus_tree_node* prealloc_internals[65];
    slice prealloc_promoted_key = {};

    if (need_leaf) {
        // prealloc promoted key slice
        if (record_pos < t->order) {
            prealloc_promoted_key = slice_clone(leaf->records[t->order - 1].key);
        } else if (record_pos > t->order) {
            prealloc_promoted_key = slice_clone(leaf->records[t->order].key);
        } else {
            prealloc_promoted_key = slice_clone(owned_key);
        }
        if (prealloc_promoted_key.bytes == nullptr) {
            slice_free(owned_key);
            return false;
        }
        prealloc_leaf = new_node(LEAF_NODE, t);
        if (prealloc_leaf == nullptr) {
            slice_free(owned_key);
            slice_free(prealloc_promoted_key);
            return false;
        }

        for (size_t i = 0; i < internal_nodes_needed; i++) {
            b_plus_tree_node* node = new_node(INTERNAL_NODE, t);
            if (node == nullptr) {
                slice_free(owned_key);
                slice_free(prealloc_promoted_key);
                free_node(prealloc_leaf);
                for (size_t j = 0; j < i; j++) {
                    free_node(prealloc_internals[j]);
                }
                return false;
            }
            prealloc_internals[i] = node;
        }
    }

    leaf_insert_at(leaf, record_pos, owned_key, value);
    b_plus_tree_node* left_child = current_node;
    size_t next_internal = 0;

    while (is_overflown(left_child, t)) {
        b_plus_tree_node* new_right_sibling = nullptr;

        // use prallocated nodes depending on current node type
        split_result sr;
        if (left_child->type == LEAF_NODE) {
            new_right_sibling = prealloc_leaf;
            sr = leaf_split(&left_child->node.leaf, new_right_sibling, t, prealloc_promoted_key);
            prealloc_leaf = nullptr;
            prealloc_promoted_key = (slice){.bytes = nullptr, .size = 0};
        } else {
            assert(next_internal < internal_nodes_needed);
            new_right_sibling = prealloc_internals[next_internal];
            next_internal += 1;
            sr = internal_split(&left_child->node.internal, new_right_sibling, t);
        }
        if (current_depth == 0) {
            // pull new root node from preallocated array
            assert(next_internal < internal_nodes_needed);
            b_plus_tree_node* new_root = prealloc_internals[next_internal];
            next_internal += 1;

            b_plus_tree_internal_node* root_as_internal = &new_root->node.internal;
            root_as_internal->keys[0] = sr.promoted_key;
            root_as_internal->size_keys += 1;
            root_as_internal->children[0] = left_child;
            root_as_internal->children[1] = sr.new_right_sibling;
            root_as_internal->size_children += 2;
            t->root = new_root;
        } else {
            current_depth -= 1;
            path_node p = path[current_depth];
            b_plus_tree_node* parent = p.node;
            left_child = parent;
            // on the way down we have recorded position of child we descended to, so we use that
            // here when key propogates up
            internal_insert_at(&parent->node.internal, p.child_pos, sr.promoted_key,
                               sr.new_right_sibling);
        }
    }

    assert(prealloc_leaf == 0);
    assert(next_internal == internal_nodes_needed);
    t->size += 1;
    return true;
}

static bool is_underflown(const b_plus_tree_node* node, const b_plus_tree* t) {
    if (node->type == LEAF_NODE) {
        return node->node.leaf.size_records < t->min_records;
    }

    return node->node.internal.size_keys < t->min_keys;
}

/*
 * Removes record from leaf at given index and transfers ownership of that record to the caller
 */
static b_plus_tree_record leaf_pop_at(b_plus_tree_leaf_node* node, size_t pos) {
    assert(node != nullptr && pos < node->size_records);
    b_plus_tree_record rec = node->records[pos];
    if (pos == node->size_records - 1) {
        // delete from the end
        node->size_records -= 1;
        return rec;
    }

    // otherwise shift records after pos to the left
    memmove(&node->records[pos], &node->records[pos + 1],
            sizeof(*(node->records)) * (node->size_records - (pos + 1)));
    node->size_records -= 1;
    return rec;
}

static void borrow_from_left_leaf(b_plus_tree_leaf_node* left, b_plus_tree_leaf_node* right,
                                  b_plus_tree_internal_node* parent, size_t separator_idx) {
    b_plus_tree_record borrowed = leaf_pop_at(left, left->size_records - 1);
    leaf_insert_at(right, 0, borrowed.key, borrowed.value);
    // TODO: This will fail and break tree structure on OMM. Need to fix
    slice new_separator = slice_clone(right->records[0].key);
    slice_free(parent->keys[separator_idx]);
    parent->keys[separator_idx] = new_separator;
}

static void borrow_from_right_leaf(b_plus_tree_leaf_node* left, b_plus_tree_leaf_node* right,
                                   b_plus_tree_internal_node* parent, size_t separator_idx) {
    b_plus_tree_record borrowed = leaf_pop_at(right, 0);
    leaf_insert_at(left, left->size_records, borrowed.key, borrowed.value);
    // TODO: This will fail and break tree structure on OMM. Need to fix
    slice new_separator = slice_clone(right->records[0].key);
    slice_free(parent->keys[separator_idx]);
    parent->keys[separator_idx] = new_separator;
}

static void borrow_from_left_internal(b_plus_tree_internal_node* left,
                                      b_plus_tree_internal_node* right,
                                      b_plus_tree_internal_node* parent, size_t separator_idx) {
    memmove(&right->keys[1], right->keys, sizeof(*(right->keys)) * right->size_keys);
    right->keys[0] = parent->keys[separator_idx];
    right->size_keys += 1;

    memmove(&right->children[1], right->children,
            sizeof(*(right->children)) * right->size_children);
    right->children[0] = left->children[left->size_children - 1];
    right->size_children += 1;

    parent->keys[separator_idx] = left->keys[left->size_keys - 1];
    left->size_keys -= 1;
    left->size_children -= 1;
}

static void borrow_from_right_internal(b_plus_tree_internal_node* left,
                                       b_plus_tree_internal_node* right,
                                       b_plus_tree_internal_node* parent, size_t separator_idx) {
    left->keys[left->size_keys] = parent->keys[separator_idx];
    left->children[left->size_children] = right->children[0];
    left->size_keys += 1;
    left->size_children += 1;

    parent->keys[separator_idx] = right->keys[0];

    memmove(right->keys, &right->keys[1], sizeof(*(right->keys)) * (right->size_keys - 1));
    memmove(right->children, &right->children[1],
            sizeof(*(right->children)) * (right->size_children - 1));
    right->size_keys -= 1;
    right->size_children -= 1;
}

static void borrow_from_left(b_plus_tree_node* left, b_plus_tree_node* right,
                             b_plus_tree_internal_node* parent, size_t separator_idx) {
    assert(left != nullptr);
    assert(right != nullptr);
    assert(parent != nullptr);

    if (left->type == LEAF_NODE) {
        assert(right->type == LEAF_NODE);
        borrow_from_left_leaf(&left->node.leaf, &right->node.leaf, parent, separator_idx);
    } else {
        assert(right->type == INTERNAL_NODE);
        borrow_from_left_internal(&left->node.internal, &right->node.internal, parent,
                                  separator_idx);
    }
}

static void borrow_from_right(b_plus_tree_node* left, b_plus_tree_node* right,
                              b_plus_tree_internal_node* parent, size_t separator_idx) {
    assert(left != nullptr);
    assert(right != nullptr);
    assert(parent != nullptr);

    if (left->type == LEAF_NODE) {
        assert(right->type == LEAF_NODE);
        borrow_from_right_leaf(&left->node.leaf, &right->node.leaf, parent, separator_idx);
    } else {
        assert(right->type == INTERNAL_NODE);
        borrow_from_right_internal(&left->node.internal, &right->node.internal, parent,
                                   separator_idx);
    }
}

static bool can_lend(const b_plus_tree_node* node, const b_plus_tree* t) {
    if (node == nullptr) {
        return false;
    }
    if (node->type == LEAF_NODE) {
        return node->node.leaf.size_records > t->min_records;
    }

    return node->node.internal.size_keys > t->min_keys;
}

/*
 * Removes key at given position and transfers it's ownership to the caller
 */
static slice internal_pop_at(b_plus_tree_internal_node* node, size_t pos) {
    assert(node != nullptr);
    assert(pos < node->size_keys);

    slice key = node->keys[pos];
    if (pos == node->size_keys - 1) {
        node->size_keys -= 1;
        node->size_children -= 1;
        return key;
    }

    size_t keys_to_move = node->size_keys - (pos + 1);
    memmove(&node->keys[pos], &node->keys[pos + 1], sizeof(*(node->keys)) * keys_to_move);
    node->size_keys -= 1;

    // remove right child of the key we have removed
    size_t children_to_move = node->size_children - (pos + 2);
    memmove(&node->children[pos + 1], &node->children[pos + 2],
            sizeof(*(node->children)) * children_to_move);
    node->size_children -= 1;

    return key;
}

static void merge_leaf_nodes(b_plus_tree_leaf_node* left, b_plus_tree_leaf_node* right,
                             b_plus_tree_internal_node* parent, size_t separator_idx) {

    memcpy(&left->records[left->size_records], right->records,
           sizeof(*(right->records)) * right->size_records);
    left->next = right->next;
    left->size_records += right->size_records;

    slice removed_key = internal_pop_at(parent, separator_idx);
    slice_free(removed_key);
}

static void merge_internal_nodes(b_plus_tree_internal_node* left, b_plus_tree_internal_node* right,
                                 b_plus_tree_internal_node* parent, size_t separator_idx) {
    slice separator_key = internal_pop_at(parent, separator_idx);
    left->keys[left->size_keys] = separator_key;
    left->size_keys += 1;

    memcpy(&left->keys[left->size_keys], right->keys, sizeof(*(right->keys)) * right->size_keys);
    left->size_keys += right->size_keys;

    memcpy(&left->children[left->size_children], right->children,
           sizeof(*(right->children)) * right->size_children);
    left->size_children += right->size_children;
}

static void merge_nodes(b_plus_tree_node* left, b_plus_tree_node* right,
                        b_plus_tree_internal_node* parent, size_t separator_idx) {
    assert(left != nullptr);
    assert(right != nullptr);
    assert(parent != nullptr);

    if (left->type == LEAF_NODE) {
        assert(right->type == LEAF_NODE);
        merge_leaf_nodes(&left->node.leaf, &right->node.leaf, parent, separator_idx);
    } else {
        assert(right->type == INTERNAL_NODE);
        merge_internal_nodes(&left->node.internal, &right->node.internal, parent, separator_idx);
    }

    free_single_node(right);
}

bool b_plus_tree_delete(b_plus_tree* t, slice key) {
    if (t == nullptr || t->root == nullptr) {
        return false;
    }
    if (key.bytes == nullptr || key.size == 0) {
        return false;
    }

    path_node path[64];
    size_t current_depth = 0;
    b_plus_tree_node* current_node = t->root;

    while (current_node->type != LEAF_NODE) {
        size_t child_pos = internal_search_pos(&current_node->node.internal, key);
        assert(current_depth < 64);
        path[current_depth] = (path_node){.node = current_node, .child_pos = child_pos};
        current_node = current_node->node.internal.children[child_pos];
        current_depth += 1;
    }

    b_plus_tree_leaf_node* leaf = &current_node->node.leaf;
    size_t record_pos = leaf_search_pos(leaf, key);

    // key not found
    if (record_pos >= leaf->size_records || slice_cmp(leaf->records[record_pos].key, key) != 0) {
        return true;
    }

    b_plus_tree_record removed_rec = leaf_pop_at(leaf, record_pos);
    slice_free(removed_rec.key);
    t->size -= 1;

    while (current_depth > 0 && is_underflown(current_node, t)) {
        current_depth -= 1;
        path_node p = path[current_depth];
        assert(p.node->type == INTERNAL_NODE);
        b_plus_tree_internal_node* parent = &p.node->node.internal;
        b_plus_tree_node* left_sibling = nullptr;
        b_plus_tree_node* right_sibling = nullptr;

        if (p.child_pos > 0) {
            left_sibling = parent->children[p.child_pos - 1];
        }
        if (p.child_pos + 1 < parent->size_children) {
            right_sibling = parent->children[p.child_pos + 1];
        }

        if (can_lend(left_sibling, t)) {
            borrow_from_left(left_sibling, current_node, parent, p.child_pos - 1);
            break;
        } else if (can_lend(right_sibling, t)) {
            borrow_from_right(current_node, right_sibling, parent, p.child_pos);
            break;
        } else {
            b_plus_tree_node* left = nullptr;
            b_plus_tree_node* right = nullptr;
            size_t separator_idx = 0;

            if (left_sibling != nullptr) {
                left = left_sibling;
                right = current_node;
                separator_idx = p.child_pos - 1;
            } else if (right_sibling != nullptr) {
                left = current_node;
                right = right_sibling;
                separator_idx = p.child_pos;
            }
            merge_nodes(left, right, parent, separator_idx);

            // check for empty root
            if (p.node == t->root && p.node->node.internal.size_keys == 0) {
                t->root = left;
                free_single_node(p.node);
                break;
            }
            current_node = p.node;
        }
    }

    return true;
}
