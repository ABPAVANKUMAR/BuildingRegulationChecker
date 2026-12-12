/*
 * Stack of component IDs implemented with singly linked-list nodes (Phase 3).
 *
 * Push/pop happen at the head of the list, so both are O(1). The head is the
 * top of the stack. Internal layout is private; see buildcheck_dsa.h for the
 * ownership/lifetime rules and error-code contract.
 */

#include "buildcheck_dsa.h"

#include <stdlib.h>

struct bc_stack_node {
    int64_t component_id;
    struct bc_stack_node *next;
};

struct bc_component_stack {
    struct bc_stack_node *top;
    size_t size;
};

bc_component_stack_t *bc_stack_create(void)
{
    bc_component_stack_t *stack = calloc(1, sizeof(*stack));
    if (stack == NULL) {
        return NULL; /* allocation failure: no status channel on create */
    }
    return stack;
}

void bc_stack_destroy(bc_component_stack_t *stack)
{
    struct bc_stack_node *node;
    if (stack == NULL) {
        return;
    }
    node = stack->top;
    while (node != NULL) {
        struct bc_stack_node *next = node->next;
        free(node);
        node = next;
    }
    free(stack);
}

bc_status_t bc_stack_push(bc_component_stack_t *stack, int64_t component_id)
{
    struct bc_stack_node *node;

    if (stack == NULL) {
        return BC_ERR_NULL_HANDLE;
    }
    node = calloc(1, sizeof(*node));
    if (node == NULL) {
        return BC_ERR_NOMEM; /* stack is unchanged on allocation failure */
    }
    node->component_id = component_id;
    node->next = stack->top;
    stack->top = node;
    stack->size++;
    return BC_OK;
}

bc_status_t bc_stack_pop(bc_component_stack_t *stack, int64_t *out)
{
    struct bc_stack_node *node;

    if (stack == NULL || out == NULL) {
        return BC_ERR_NULL_HANDLE;
    }
    if (stack->top == NULL) {
        return BC_ERR_STACK_UNDERFLOW; /* *out is left untouched */
    }
    node = stack->top;
    *out = node->component_id;
    stack->top = node->next;
    stack->size--;
    free(node);
    return BC_OK;
}

bc_status_t bc_stack_peek(const bc_component_stack_t *stack, int64_t *out)
{
    if (stack == NULL || out == NULL) {
        return BC_ERR_NULL_HANDLE;
    }
    if (stack->top == NULL) {
        return BC_ERR_STACK_UNDERFLOW;
    }
    *out = stack->top->component_id;
    return BC_OK;
}

bc_status_t bc_stack_size(const bc_component_stack_t *stack, size_t *out_size)
{
    if (stack == NULL || out_size == NULL) {
        return BC_ERR_NULL_HANDLE;
    }
    *out_size = stack->size;
    return BC_OK;
}

bc_status_t bc_stack_is_empty(const bc_component_stack_t *stack,
                              int *out_is_empty)
{
    if (stack == NULL || out_is_empty == NULL) {
        return BC_ERR_NULL_HANDLE;
    }
    *out_is_empty = (stack->top == NULL) ? 1 : 0;
    return BC_OK;
}

bc_status_t bc_stack_snapshot(const bc_component_stack_t *stack,
                              int64_t *buffer, size_t capacity,
                              size_t *out_total)
{
    struct bc_stack_node *node;
    size_t written = 0;

    if (stack == NULL || out_total == NULL ||
        (buffer == NULL && capacity > 0)) {
        return BC_ERR_NULL_HANDLE;
    }
    *out_total = stack->size;
    if (buffer == NULL) {
        return BC_OK; /* capacity == 0: caller only asked for the total */
    }
    node = stack->top;
    while (node != NULL && written < capacity) {
        buffer[written++] = node->component_id;
        node = node->next;
    }
    return BC_OK;
}

bc_status_t bc_stack_clear(bc_component_stack_t *stack)
{
    struct bc_stack_node *node;

    if (stack == NULL) {
        return BC_ERR_NULL_HANDLE;
    }
    node = stack->top;
    while (node != NULL) {
        struct bc_stack_node *next = node->next;
        free(node);
        node = next;
    }
    stack->top = NULL;
    stack->size = 0;
    return BC_OK;
}
