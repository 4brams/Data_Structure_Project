#ifndef SATNOGS_STACK_H
#define SATNOGS_STACK_H

/**
 * Generic pointer stack used for Shunting-yard (Infix -> Postfix)
 * and Postfix boolean expression evaluation in Query Engine.
 */
typedef struct Stack {
    void **data;
    int top;
    int capacity;
} Stack;

Stack *stack_create(int initial_cap);
int stack_push(Stack *s, void *item);
void *stack_pop(Stack *s);
void *stack_peek(const Stack *s);
int stack_is_empty(const Stack *s);
int stack_size(const Stack *s);
void stack_free(Stack *s);

#endif /* SATNOGS_STACK_H */
