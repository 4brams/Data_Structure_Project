#include "stack.h"

#include <stdlib.h>

Stack *stack_create(int initial_cap) {
    Stack *s = (Stack *)malloc(sizeof(Stack));
    if (!s) return NULL;
    if (initial_cap < 16) initial_cap = 16;
    s->data = (void **)malloc((size_t)initial_cap * sizeof(void *));
    if (!s->data) {
        free(s);
        return NULL;
    }
    s->top = 0;
    s->capacity = initial_cap;
    return s;
}

int stack_push(Stack *s, void *item) {
    if (!s) return -1;
    if (s->top >= s->capacity) {
        int new_cap = s->capacity * 2;
        void **new_data = (void **)realloc(s->data, (size_t)new_cap * sizeof(void *));
        if (!new_data) return -1;
        s->data = new_data;
        s->capacity = new_cap;
    }
    s->data[s->top++] = item;
    return 0;
}

void *stack_pop(Stack *s) {
    if (!s || s->top <= 0) return NULL;
    return s->data[--s->top];
}

void *stack_peek(const Stack *s) {
    if (!s || s->top <= 0) return NULL;
    return s->data[s->top - 1];
}

int stack_is_empty(const Stack *s) {
    return !s || s->top == 0;
}

int stack_size(const Stack *s) {
    return s ? s->top : 0;
}

void stack_free(Stack *s) {
    if (!s) return;
    free(s->data);
    free(s);
}
