#include "b_tree_helpers.h"
#include "b_tree.h"
#include <assert.h>
#include <string.h>

/*
 * Function assumes that the array does not need memory reallocation and new record will fit in
 * existing memory block
 */
void record_insert_at(b_tree_node *node, b_tree_record *rec, size_t idx) {
    assert(node != nullptr && idx <= node->size_records);

    if (idx != node->size_records) {
        // if not append shift records after given index and insert record
        memmove(&node->records[idx + 1], &node->records[idx],
                sizeof(b_tree_record *) * (node->size_records - idx));
    }
    node->records[idx] = rec;
    node->size_records += 1;
}


/*
 * Nothing is freed or resized. Client owns data
 */
b_tree_record *record_remove_at(b_tree_node *node, size_t idx) {
    assert(node != nullptr && idx < node->size_records);

    b_tree_record *rec = node->records[idx];
    if (idx < node->size_records - 1) {
        memmove(&node->records[idx], &node->records[idx + 1],
                sizeof(b_tree_record *) * (node->size_records - idx - 1));
    }
    node->records[node->size_records - 1] = nullptr;
    node->size_records -= 1;
    return rec;
}

void child_insert_at(b_tree_node *node, b_tree_node* child, size_t idx) {
    assert(node != nullptr && idx <= node->size_children);

    if (idx != node->size_children) {
        // if not append shift children after given index and insert new child
        memmove(&node->children[idx + 1], &node->children[idx],
                sizeof(b_tree_node *) * (node->size_children - idx));
    }
    node->children[idx] = child;
    node->size_children += 1;
}

b_tree_node *child_remove_at(b_tree_node *node, size_t idx) {
    assert(node != nullptr && idx < node->size_children);

    b_tree_node *child = node->children[idx];
    if (idx < node->size_children - 1) {
        memmove(&node->children[idx], &node->children[idx + 1],
                sizeof(b_tree_node *) * (node->size_children - idx - 1));
    }
    node->children[node->size_children - 1] = nullptr;
    node->size_children -= 1;
    return child;
}
