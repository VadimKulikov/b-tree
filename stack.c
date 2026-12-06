#include "stack.h"
#include <stdint.h>
#include <stdlib.h>

static const size_t MAX_CAPACITY = SIZE_MAX / sizeof(void *);

stack_t *stack_new(size_t capacity) {
    if (capacity == 0 || capacity > MAX_CAPACITY) {
        return nullptr;
    }
    stack_t *s = malloc(sizeof(stack_t));
    if (s == nullptr) {
        return nullptr;
    }
    void *elements = malloc(sizeof(void *) * capacity);
    if (elements == nullptr) {
        free(s);
        return nullptr;
    }
    s->size = 0;
    s->capacity = capacity;
    s->elements = elements;
    return s;
}

bool stack_push(stack_t *s, void *value) {
    if (s == nullptr || value == nullptr || s->size == MAX_CAPACITY) {
        return false;
    }
    if (s->size < s->capacity) {
        s->elements[s->size] = value;
        s->size += 1;
        return true;
    }
    size_t new_capacity = s->capacity * 2;
    if (new_capacity < s->capacity || new_capacity > MAX_CAPACITY) {
        // overflow
        new_capacity = MAX_CAPACITY;
    }
    void **new_elements = realloc(s->elements, new_capacity * sizeof(void *));
    if (new_elements == nullptr) {
        return false;
    }
    s->capacity = new_capacity;
    s->elements = new_elements;
    s->elements[s->size] = value;
    s->size += 1;
    return true;
}

void *stack_pop(stack_t *s) {
    if (s == nullptr || s->size == 0) {
        return nullptr;
    }
    s->size -= 1;
    void *value = s->elements[s->size];
    s->elements[s->size] = nullptr;
    return value;
}

void stack_free(stack_t *s) {
    if (s == nullptr) {
        return;
    }
    free(s->elements);
    free(s);
}
