#pragma once
#include "b_tree.h"

void record_insert_at(b_tree_node *node, b_tree_record *rec, size_t idx);
b_tree_record *record_remove_at(b_tree_node *node, size_t idx);

void child_insert_at(b_tree_node *node, b_tree_node* child, size_t idx);
b_tree_node *child_remove_at(b_tree_node *node, size_t idx);
