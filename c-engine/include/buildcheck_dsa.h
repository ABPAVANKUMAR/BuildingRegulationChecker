#ifndef BUILDCHECK_DSA_H
#define BUILDCHECK_DSA_H

/*
 * BUILD-CHECK DSA engine — public C API (Phase 3).
 *
 * This header is the contract between C and Python (ctypes). Python code must
 * mirror every signature here exactly; see backend/app/dsa_bridge/client.py.
 *
 * Ownership and lifetime rules
 * ----------------------------
 * - C owns ALL heap memory. Callers (Python) only ever hold opaque handles
 *   (bc_component_list_t*, bc_component_stack_t*) returned by *_create().
 *   Internal node structures are private to the .c files and must never be
 *   accessed or freed from Python.
 * - bc_*_create() returns NULL on allocation failure.
 * - bc_*_destroy() frees the handle and every node, and is NULL-safe
 *   (destroying NULL is a no-op). Destroying the same handle twice is a
 *   caller bug (use-after-free) and is prevented on the Python side.
 * - Input strings are borrowed for the duration of the call: they are copied
 *   into fixed-size buffers inside the node. Callers may free their own
 *   strings immediately after the call returns.
 * - bc_list_search()/snapshots copy values into caller-provided storage
 *   (bc_component_t is a plain value snapshot, not a pointer to a node).
 * - A handle must not be destroyed while another thread is using it.
 *   Distinct handles hold no shared/global state and may be used
 *   independently; concurrent use of the SAME handle from multiple threads
 *   requires external synchronisation (the Python bridge uses one handle
 *   per session).
 *
 * Validation rules (BC_ERR_INVALID_ARGUMENT, no state is mutated on failure)
 * --------------------------------------------------------------------------
 * - type/name/source must be non-NULL on insert and shorter than their
 *   buffer sizes below (overlong strings are rejected, never truncated).
 * - When has_area != 0, area must be finite and >= 0. Same for height.
 *   Dimensions are optional: has_area == 0 means "no area data" and the
 *   area value is ignored (stored as 0.0 with has_area == 0).
 * - Component IDs must be unique within a list (BC_ERR_DUPLICATE_ID).
 *
 * Update semantics
 * ----------------
 * - bc_list_update() replaces the dimension fields (per has_* flags, so a
 *   dimension can be cleared by passing has_* == 0) and replaces any
 *   string field that is non-NULL. NULL string fields keep the old value.
 * - Validation happens before mutation: a rejected update changes nothing.
 *
 * Snapshot semantics
 * ------------------
 * - bc_list_snapshot() copies up to `capacity` components in insertion
 *   order into `buffer` and always stores the total number of components
 *   in *out_total. Passing buffer == NULL with capacity == 0 is legal and
 *   simply reports the total (use this to size a buffer).
 * - bc_stack_snapshot() is the same, storing component IDs top-first.
 */

#include <stddef.h>
#include <stdint.h>

#if defined(__cplusplus)
extern "C" {
#endif

/* Export macro: dllexport when building the DLL, dllimport for C consumers
 * linking against it, plain visibility on non-Windows platforms. */
#if defined(_WIN32)
#if defined(BC_BUILDING_DLL)
#define BC_API __declspec(dllexport)
#elif defined(BC_USING_DLL)
#define BC_API __declspec(dllimport)
#else
#define BC_API
#endif
#else
#define BC_API __attribute__((visibility("default")))
#endif

/* Fixed string buffer sizes (including the NUL terminator). */
#define BC_COMPONENT_TYPE_MAX 32
#define BC_COMPONENT_NAME_MAX 128
#define BC_COMPONENT_SOURCE_MAX 64

typedef enum {
    BC_OK = 0,
    BC_ERR_NULL_HANDLE = 1,       /* a required handle or out-pointer was NULL */
    BC_ERR_INVALID_ARGUMENT = 2,  /* bad string/dimension input (see above)    */
    BC_ERR_DUPLICATE_ID = 3,      /* insert with an ID already in the list     */
    BC_ERR_NOT_FOUND = 4,         /* no component with the requested ID        */
    BC_ERR_NOMEM = 5,             /* malloc/calloc failed                      */
    BC_ERR_STACK_UNDERFLOW = 6    /* pop/peek on an empty stack                */
} bc_status_t;

/* Value snapshot of one component. Strings are always NUL-terminated.
 * area/height are meaningful only when has_area/has_height are non-zero. */
typedef struct {
    int64_t id;
    char type[BC_COMPONENT_TYPE_MAX];
    char name[BC_COMPONENT_NAME_MAX];
    double area;
    int has_area;
    double height;
    int has_height;
    char source[BC_COMPONENT_SOURCE_MAX];
} bc_component_t;

/* Opaque handles: internal layout is private to the implementation. */
typedef struct bc_component_list bc_component_list_t;
typedef struct bc_component_stack bc_component_stack_t;

/* ------------------------------------------------------------------ */
/* Singly linked list of normalized building components               */
/* ------------------------------------------------------------------ */

/* Creates an empty list. Returns NULL on allocation failure. */
BC_API bc_component_list_t *bc_list_create(void);

/* Frees the list and every node. NULL-safe. */
BC_API void bc_list_destroy(bc_component_list_t *list);

/* Appends a component (insertion order is preserved for snapshots).
 * type/name/source: required, non-NULL, within length limits. */
BC_API bc_status_t bc_list_insert(bc_component_list_t *list, int64_t id,
                                  const char *type, const char *name,
                                  double area, int has_area,
                                  double height, int has_height,
                                  const char *source);

/* Copies the component with `id` into *out. BC_ERR_NOT_FOUND if absent. */
BC_API bc_status_t bc_list_search(const bc_component_list_t *list, int64_t id,
                                  bc_component_t *out);

/* Updates the component with `id`. NULL strings keep the old value;
 * dimensions are replaced according to has_area/has_height.
 * BC_ERR_NOT_FOUND if absent. Nothing changes on validation failure. */
BC_API bc_status_t bc_list_update(bc_component_list_t *list, int64_t id,
                                  const char *type, const char *name,
                                  double area, int has_area,
                                  double height, int has_height,
                                  const char *source);

/* Removes the component with `id`. BC_ERR_NOT_FOUND if absent. */
BC_API bc_status_t bc_list_delete(bc_component_list_t *list, int64_t id);

/* Stores the number of components in *out_count. */
BC_API bc_status_t bc_list_count(const bc_component_list_t *list,
                                 size_t *out_count);

/* Traversal: copies components in insertion order (see snapshot rules). */
BC_API bc_status_t bc_list_snapshot(const bc_component_list_t *list,
                                    bc_component_t *buffer, size_t capacity,
                                    size_t *out_total);

/* ------------------------------------------------------------------ */
/* Stack of component IDs, implemented with linked-list nodes         */
/* (push/pop at the head: O(1)). Top of stack is the most recent push. */
/* ------------------------------------------------------------------ */

/* Creates an empty stack. Returns NULL on allocation failure. */
BC_API bc_component_stack_t *bc_stack_create(void);

/* Frees the stack and every node. NULL-safe. */
BC_API void bc_stack_destroy(bc_component_stack_t *stack);

/* Pushes a component ID onto the top of the stack. */
BC_API bc_status_t bc_stack_push(bc_component_stack_t *stack,
                                 int64_t component_id);

/* Removes and returns the top ID in *out.
 * BC_ERR_STACK_UNDERFLOW (and *out untouched) when empty. */
BC_API bc_status_t bc_stack_pop(bc_component_stack_t *stack, int64_t *out);

/* Copies the top ID into *out without removing it.
 * BC_ERR_STACK_UNDERFLOW when empty. */
BC_API bc_status_t bc_stack_peek(const bc_component_stack_t *stack,
                                 int64_t *out);

/* Stores the number of items in *out_size. */
BC_API bc_status_t bc_stack_size(const bc_component_stack_t *stack,
                                 size_t *out_size);

/* Stores 1 in *out_is_empty when empty, 0 otherwise. */
BC_API bc_status_t bc_stack_is_empty(const bc_component_stack_t *stack,
                                     int *out_is_empty);

/* Display/traversal: copies IDs top-first (see snapshot rules). */
BC_API bc_status_t bc_stack_snapshot(const bc_component_stack_t *stack,
                                     int64_t *buffer, size_t capacity,
                                     size_t *out_total);

/* Removes all items; the (now empty) stack remains usable. */
BC_API bc_status_t bc_stack_clear(bc_component_stack_t *stack);

#if defined(__cplusplus)
}
#endif

#endif /* BUILDCHECK_DSA_H */
