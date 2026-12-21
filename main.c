#include "b_plus_tree.h"

int main(void) {
    b_plus_tree * t = b_plus_tree_new(4);
    b_plus_tree_free(t);
    return 0;
}
