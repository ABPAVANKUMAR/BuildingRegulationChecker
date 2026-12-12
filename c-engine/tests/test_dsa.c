/*
 * BUILD-CHECK DSA engine — C unit tests (Phase 3).
 *
 * Standalone test runner linked against the built DLL/shared library.
 * Exit code 0 = all checks passed, 1 = at least one failure.
 * NOTE: allocation-failure paths (calloc returning NULL) are code-reviewed
 * but not fault-injected here; NULL-handle validation is tested instead.
 */

#include "buildcheck_dsa.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int g_checks = 0;
static int g_failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        g_checks++;                                                          \
        if (!(cond)) {                                                       \
            g_failures++;                                                    \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
        }                                                                    \
    } while (0)

#define CHECK_STATUS(expr, expected)                                         \
    do {                                                                     \
        bc_status_t got_ = (expr);                                           \
        g_checks++;                                                          \
        if (got_ != (expected)) {                                            \
            g_failures++;                                                    \
            printf("FAIL %s:%d: %s -> status %d, expected %d\n",             \
                   __FILE__, __LINE__, #expr, (int)got_, (int)(expected));   \
        }                                                                    \
    } while (0)

static int close_enough(double a, double b)
{
    return fabs(a - b) < 1e-9;
}

/* ------------------------------------------------------------------ */

static void test_empty_list(void)
{
    bc_component_list_t *list = bc_list_create();
    bc_component_t out;
    size_t count = 999;
    size_t total = 999;
    bc_component_t buffer[2];

    CHECK(list != NULL);
    CHECK_STATUS(bc_list_count(list, &count), BC_OK);
    CHECK(count == 0);
    CHECK_STATUS(bc_list_search(list, 42, &out), BC_ERR_NOT_FOUND);
    CHECK_STATUS(bc_list_delete(list, 42), BC_ERR_NOT_FOUND);
    CHECK_STATUS(bc_list_update(list, 42, NULL, "x", 1.0, 1, 1.0, 1, NULL),
                 BC_ERR_NOT_FOUND);

    /* Snapshot with NULL/0 buffer only reports the total. */
    CHECK_STATUS(bc_list_snapshot(list, NULL, 0, &total), BC_OK);
    CHECK(total == 0);
    CHECK_STATUS(bc_list_snapshot(list, buffer, 2, &total), BC_OK);
    CHECK(total == 0);
    /* NULL buffer with capacity > 0 is rejected. */
    CHECK_STATUS(bc_list_snapshot(list, NULL, 1, &total), BC_ERR_NULL_HANDLE);

    bc_list_destroy(list);
    bc_list_destroy(NULL); /* NULL-safe: must not crash */
}

static void test_insert_and_search(void)
{
    bc_component_list_t *list = bc_list_create();
    bc_component_t out;
    size_t count = 0;

    CHECK_STATUS(bc_list_insert(list, 1, "IfcSpace", "Room 101",
                                12.5, 1, 2.7, 1, "ifc-file"),
                 BC_OK);
    /* Dimensions are optional: values are ignored when has_* == 0. */
    CHECK_STATUS(bc_list_insert(list, 2, "IfcWall", "Wall A",
                                999.0, 0, 999.0, 0, "manual"),
                 BC_OK);

    CHECK_STATUS(bc_list_count(list, &count), BC_OK);
    CHECK(count == 2);

    CHECK_STATUS(bc_list_search(list, 1, &out), BC_OK);
    CHECK(out.id == 1);
    CHECK(strcmp(out.type, "IfcSpace") == 0);
    CHECK(strcmp(out.name, "Room 101") == 0);
    CHECK(strcmp(out.source, "ifc-file") == 0);
    CHECK(out.has_area == 1 && close_enough(out.area, 12.5));
    CHECK(out.has_height == 1 && close_enough(out.height, 2.7));

    CHECK_STATUS(bc_list_search(list, 2, &out), BC_OK);
    CHECK(out.has_area == 0 && out.area == 0.0);
    CHECK(out.has_height == 0 && out.height == 0.0);

    bc_list_destroy(list);
}

static void test_validation(void)
{
    bc_component_list_t *list = bc_list_create();
    bc_component_t out;
    size_t count = 0;
    char long_name[BC_COMPONENT_NAME_MAX + 64];

    memset(long_name, 'a', sizeof(long_name) - 1);
    long_name[sizeof(long_name) - 1] = '\0';

    CHECK_STATUS(bc_list_insert(list, 1, "IfcSpace", "R1", 1.0, 1, 1.0, 1, "s"),
                 BC_OK);
    /* Duplicate ID */
    CHECK_STATUS(bc_list_insert(list, 1, "IfcWall", "dup", 1.0, 1, 1.0, 1, "s"),
                 BC_ERR_DUPLICATE_ID);
    /* NULL strings */
    CHECK_STATUS(bc_list_insert(list, 2, "IfcSpace", NULL, 1.0, 1, 1.0, 1, "s"),
                 BC_ERR_INVALID_ARGUMENT);
    CHECK_STATUS(bc_list_insert(list, 2, NULL, "x", 1.0, 1, 1.0, 1, "s"),
                 BC_ERR_INVALID_ARGUMENT);
    /* Overlong string: rejected, never truncated */
    CHECK_STATUS(bc_list_insert(list, 2, "IfcSpace", long_name, 1.0, 1, 1.0, 1, "s"),
                 BC_ERR_INVALID_ARGUMENT);
    /* Negative / non-finite dimensions when present */
    CHECK_STATUS(bc_list_insert(list, 2, "IfcSpace", "x", -1.0, 1, 1.0, 1, "s"),
                 BC_ERR_INVALID_ARGUMENT);
    CHECK_STATUS(bc_list_insert(list, 2, "IfcSpace", "x", NAN, 1, 1.0, 1, "s"),
                 BC_ERR_INVALID_ARGUMENT);
    CHECK_STATUS(bc_list_insert(list, 2, "IfcSpace", "x", 1.0, 1, INFINITY, 1, "s"),
                 BC_ERR_INVALID_ARGUMENT);
    /* NULL handle / NULL out-pointer */
    CHECK_STATUS(bc_list_insert(NULL, 2, "T", "x", 1.0, 1, 1.0, 1, "s"),
                 BC_ERR_NULL_HANDLE);
    CHECK_STATUS(bc_list_search(list, 1, NULL), BC_ERR_NULL_HANDLE);
    CHECK_STATUS(bc_list_count(list, NULL), BC_ERR_NULL_HANDLE);

    /* Failed inserts must not have changed the list. */
    CHECK_STATUS(bc_list_count(list, &count), BC_OK);
    CHECK(count == 1);
    CHECK_STATUS(bc_list_search(list, 2, &out), BC_ERR_NOT_FOUND);

    bc_list_destroy(list);
}

static void test_update(void)
{
    bc_component_list_t *list = bc_list_create();
    bc_component_t out;

    CHECK_STATUS(bc_list_insert(list, 7, "IfcSpace", "Old", 10.0, 1, 3.0, 1, "ifc"),
                 BC_OK);

    /* Rename + resize; NULL type/source keep old values. */
    CHECK_STATUS(bc_list_update(list, 7, NULL, "New", 20.0, 1, 3.0, 1, NULL),
                 BC_OK);
    CHECK_STATUS(bc_list_search(list, 7, &out), BC_OK);
    CHECK(strcmp(out.name, "New") == 0);
    CHECK(strcmp(out.type, "IfcSpace") == 0);
    CHECK(strcmp(out.source, "ifc") == 0);
    CHECK(close_enough(out.area, 20.0));

    /* Clear the height dimension (has_height == 0). */
    CHECK_STATUS(bc_list_update(list, 7, NULL, NULL, 20.0, 1, 0.0, 0, NULL),
                 BC_OK);
    CHECK_STATUS(bc_list_search(list, 7, &out), BC_OK);
    CHECK(out.has_height == 0 && out.height == 0.0);

    /* Invalid update changes nothing. */
    CHECK_STATUS(bc_list_update(list, 7, NULL, "Bad", -5.0, 1, 1.0, 1, NULL),
                 BC_ERR_INVALID_ARGUMENT);
    CHECK_STATUS(bc_list_search(list, 7, &out), BC_OK);
    CHECK(strcmp(out.name, "New") == 0);
    CHECK(close_enough(out.area, 20.0));

    bc_list_destroy(list);
}

static void test_delete_and_traverse(void)
{
    bc_component_list_t *list = bc_list_create();
    bc_component_t buffer[4];
    size_t total = 0;
    size_t count = 0;

    CHECK_STATUS(bc_list_insert(list, 1, "T", "one", 1.0, 1, 1.0, 1, "s"), BC_OK);
    CHECK_STATUS(bc_list_insert(list, 2, "T", "two", 2.0, 1, 2.0, 1, "s"), BC_OK);
    CHECK_STATUS(bc_list_insert(list, 3, "T", "three", 3.0, 1, 3.0, 1, "s"), BC_OK);

    /* Traversal preserves insertion order. */
    CHECK_STATUS(bc_list_snapshot(list, buffer, 4, &total), BC_OK);
    CHECK(total == 3);
    CHECK(buffer[0].id == 1 && buffer[1].id == 2 && buffer[2].id == 3);

    /* Capacity-limited snapshot: copies prefix, still reports total. */
    CHECK_STATUS(bc_list_snapshot(list, buffer, 2, &total), BC_OK);
    CHECK(total == 3);
    CHECK(buffer[0].id == 1 && buffer[1].id == 2);

    /* Delete middle, then head, then tail/only node. */
    CHECK_STATUS(bc_list_delete(list, 2), BC_OK);
    CHECK_STATUS(bc_list_snapshot(list, buffer, 4, &total), BC_OK);
    CHECK(total == 2 && buffer[0].id == 1 && buffer[1].id == 3);

    CHECK_STATUS(bc_list_delete(list, 1), BC_OK);
    CHECK_STATUS(bc_list_delete(list, 3), BC_OK);
    CHECK_STATUS(bc_list_count(list, &count), BC_OK);
    CHECK(count == 0);
    CHECK_STATUS(bc_list_delete(list, 3), BC_ERR_NOT_FOUND);

    /* Insert still works after deleting tail/only nodes (tail pointer). */
    CHECK_STATUS(bc_list_insert(list, 4, "T", "four", 4.0, 1, 4.0, 1, "s"), BC_OK);
    CHECK_STATUS(bc_list_insert(list, 5, "T", "five", 5.0, 1, 5.0, 1, "s"), BC_OK);
    CHECK_STATUS(bc_list_snapshot(list, buffer, 4, &total), BC_OK);
    CHECK(total == 2 && buffer[0].id == 4 && buffer[1].id == 5);

    bc_list_destroy(list);
}

/* ------------------------------------------------------------------ */

static void test_stack(void)
{
    bc_component_stack_t *stack = bc_stack_create();
    int64_t out = -777;
    size_t size = 999;
    int is_empty = 0;
    int64_t buffer[4];
    size_t total = 999;

    CHECK(stack != NULL);

    /* Empty stack: underflow leaves *out untouched. */
    CHECK_STATUS(bc_stack_is_empty(stack, &is_empty), BC_OK);
    CHECK(is_empty == 1);
    CHECK_STATUS(bc_stack_size(stack, &size), BC_OK);
    CHECK(size == 0);
    CHECK_STATUS(bc_stack_pop(stack, &out), BC_ERR_STACK_UNDERFLOW);
    CHECK(out == -777);
    CHECK_STATUS(bc_stack_peek(stack, &out), BC_ERR_STACK_UNDERFLOW);
    CHECK(out == -777);

    /* Push + LIFO behaviour. */
    CHECK_STATUS(bc_stack_push(stack, 10), BC_OK);
    CHECK_STATUS(bc_stack_push(stack, 20), BC_OK);
    CHECK_STATUS(bc_stack_push(stack, 30), BC_OK);
    CHECK_STATUS(bc_stack_size(stack, &size), BC_OK);
    CHECK(size == 3);
    CHECK_STATUS(bc_stack_is_empty(stack, &is_empty), BC_OK);
    CHECK(is_empty == 0);

    /* Peek does not remove. */
    CHECK_STATUS(bc_stack_peek(stack, &out), BC_OK);
    CHECK(out == 30);
    CHECK_STATUS(bc_stack_size(stack, &size), BC_OK);
    CHECK(size == 3);

    /* Snapshot (display) is top-first. */
    CHECK_STATUS(bc_stack_snapshot(stack, buffer, 4, &total), BC_OK);
    CHECK(total == 3);
    CHECK(buffer[0] == 30 && buffer[1] == 20 && buffer[2] == 10);
    CHECK_STATUS(bc_stack_snapshot(stack, buffer, 2, &total), BC_OK);
    CHECK(total == 3 && buffer[0] == 30 && buffer[1] == 20);
    CHECK_STATUS(bc_stack_snapshot(stack, NULL, 1, &total), BC_ERR_NULL_HANDLE);

    /* Pops come off in LIFO order, then underflow again. */
    CHECK_STATUS(bc_stack_pop(stack, &out), BC_OK);
    CHECK(out == 30);
    CHECK_STATUS(bc_stack_pop(stack, &out), BC_OK);
    CHECK(out == 20);
    CHECK_STATUS(bc_stack_pop(stack, &out), BC_OK);
    CHECK(out == 10);
    CHECK_STATUS(bc_stack_pop(stack, &out), BC_ERR_STACK_UNDERFLOW);

    /* Clear empties the stack but keeps it usable. */
    CHECK_STATUS(bc_stack_push(stack, 1), BC_OK);
    CHECK_STATUS(bc_stack_push(stack, 2), BC_OK);
    CHECK_STATUS(bc_stack_clear(stack), BC_OK);
    CHECK_STATUS(bc_stack_size(stack, &size), BC_OK);
    CHECK(size == 0);
    CHECK_STATUS(bc_stack_push(stack, 99), BC_OK);
    CHECK_STATUS(bc_stack_pop(stack, &out), BC_OK);
    CHECK(out == 99);

    /* NULL handle validation. */
    CHECK_STATUS(bc_stack_push(NULL, 1), BC_ERR_NULL_HANDLE);
    CHECK_STATUS(bc_stack_pop(NULL, &out), BC_ERR_NULL_HANDLE);
    CHECK_STATUS(bc_stack_peek(stack, NULL), BC_ERR_NULL_HANDLE);

    bc_stack_destroy(stack);
    bc_stack_destroy(NULL); /* NULL-safe */
}

static void test_repeated_create_destroy(void)
{
    int i;
    for (i = 0; i < 200; i++) {
        bc_component_list_t *list = bc_list_create();
        bc_component_stack_t *stack = bc_stack_create();
        CHECK(list != NULL && stack != NULL);
        if (list != NULL) {
            CHECK_STATUS(bc_list_insert(list, i, "T", "n", 1.0, 1, 1.0, 1, "s"),
                         BC_OK);
            bc_list_destroy(list);
        }
        if (stack != NULL) {
            CHECK_STATUS(bc_stack_push(stack, i), BC_OK);
            bc_stack_destroy(stack);
        }
        if (g_failures > 0) {
            break;
        }
    }
}

int main(void)
{
    printf("sizeof(bc_component_t) = %zu\n", sizeof(bc_component_t));

    test_empty_list();
    test_insert_and_search();
    test_validation();
    test_update();
    test_delete_and_traverse();
    test_stack();
    test_repeated_create_destroy();

    printf("%d checks, %d failures\n", g_checks, g_failures);
    if (g_failures == 0) {
        printf("ALL C TESTS PASSED\n");
        return 0;
    }
    printf("C TESTS FAILED\n");
    return 1;
}
