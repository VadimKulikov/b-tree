#pragma once
#include <stddef.h>

typedef struct Stack {
    size_t size;
    size_t capacity;
    void **elements;
} stack_t;

stack_t *stack_new(size_t capacity);
bool stack_push(stack_t *s, void *value);
void *stack_pop(stack_t *s);
void stack_free(stack_t *s);
