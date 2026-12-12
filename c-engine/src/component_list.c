/*
 * Singly linked list of normalized building components (Phase 3).
 *
 * Internal node layout is private to this file. The public API exposes only
 * the opaque bc_component_list_t handle and bc_component_t value snapshots.
 * See buildcheck_dsa.h for ownership/lifetime and validation rules.
 */

#include "buildcheck_dsa.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

struct bc_component_node {
    bc_component_t data; /* fixed-size string buffers live inside the node */
    struct bc_component_node *next;
};

struct bc_component_list {
    struct bc_component_node *head;
    struct bc_component_node *tail; /* enables O(1) append; kept in sync on delete */
    size_t count;
};

/* Returns 1 if `s` is non-NULL and fits (with NUL) in a `size`-byte buffer. */
static int string_fits(const char *s, size_t size)
{
    return s != NULL && strlen(s) < size;
}

/* A present dimension must be finite and non-negative. */
static int dimension_valid(double value)
{
    return isfinite(value) && value >= 0.0;
}

static int insert_inputs_valid(const char *type, const char *name,
                               const char *source, double area, int has_area,
                               double height, int has_height)
{
    if (!string_fits(type, BC_COMPONENT_TYPE_MAX) ||
        !string_fits(name, BC_COMPONENT_NAME_MAX) ||
        !string_fits(source, BC_COMPONENT_SOURCE_MAX)) {
        return 0;
    }
    if (has_area && !dimension_valid(area)) {
        return 0;
    }
    if (has_height && !dimension_valid(height)) {
        return 0;
    }
    return 1;
}

static struct bc_component_node *find_node(const bc_component_list_t *list,
                                           int64_t id)
{
    struct bc_component_node *node = list->head;
    while (node != NULL) {
        if (node->data.id == id) {
            return node;
        }
        node = node->next;
    }
    return NULL;
}

bc_component_list_t *bc_list_create(void)
{
    bc_component_list_t *list = calloc(1, sizeof(*list));
    if (list == NULL) {
        return NULL; /* BC_ERR_NOMEM equivalent: no status channel on create */
    }
    return list;
}

void bc_list_destroy(bc_component_list_t *list)
{
    struct bc_component_node *node;
    if (list == NULL) {
        return;
    }
    node = list->head;
    while (node != NULL) {
        struct bc_component_node *next = node->next;
        free(node);
        node = next;
    }
    free(list);
}

bc_status_t bc_list_insert(bc_component_list_t *list, int64_t id,
                           const char *type, const char *name,
                           double area, int has_area,
                           double height, int has_height,
                           const char *source)
{
    struct bc_component_node *node;

    if (list == NULL) {
        return BC_ERR_NULL_HANDLE;
    }
    if (!insert_inputs_valid(type, name, source, area, has_area,
                             height, has_height)) {
        return BC_ERR_INVALID_ARGUMENT;
    }
    if (find_node(list, id) != NULL) {
        return BC_ERR_DUPLICATE_ID;
    }

    node = calloc(1, sizeof(*node));
    if (node == NULL) {
        return BC_ERR_NOMEM;
    }

    node->data.id = id;
    /* Lengths were validated above, so strcpy cannot overflow. */
    strcpy(node->data.type, type);
    strcpy(node->data.name, name);
    strcpy(node->data.source, source);
    node->data.has_area = has_area ? 1 : 0;
    node->data.area = has_area ? area : 0.0;
    node->data.has_height = has_height ? 1 : 0;
    node->data.height = has_height ? height : 0.0;
    node->next = NULL;

    if (list->tail != NULL) {
        list->tail->next = node;
    } else {
        list->head = node;
    }
    list->tail = node;
    list->count++;
    return BC_OK;
}

bc_status_t bc_list_search(const bc_component_list_t *list, int64_t id,
                           bc_component_t *out)
{
    struct bc_component_node *node;

    if (list == NULL || out == NULL) {
        return BC_ERR_NULL_HANDLE;
    }
    node = find_node(list, id);
    if (node == NULL) {
        return BC_ERR_NOT_FOUND;
    }
    *out = node->data; /* value copy; strings stay inside the node */
    return BC_OK;
}

bc_status_t bc_list_update(bc_component_list_t *list, int64_t id,
                           const char *type, const char *name,
                           double area, int has_area,
                           double height, int has_height,
                           const char *source)
{
    struct bc_component_node *node;

    if (list == NULL) {
        return BC_ERR_NULL_HANDLE;
    }
    /* Validate every provided field BEFORE mutating anything. */
    if ((type != NULL && !string_fits(type, BC_COMPONENT_TYPE_MAX)) ||
        (name != NULL && !string_fits(name, BC_COMPONENT_NAME_MAX)) ||
        (source != NULL && !string_fits(source, BC_COMPONENT_SOURCE_MAX)) ||
        (has_area && !dimension_valid(area)) ||
        (has_height && !dimension_valid(height))) {
        return BC_ERR_INVALID_ARGUMENT;
    }

    node = find_node(list, id);
    if (node == NULL) {
        return BC_ERR_NOT_FOUND;
    }

    if (type != NULL) {
        strcpy(node->data.type, type);
    }
    if (name != NULL) {
        strcpy(node->data.name, name);
    }
    if (source != NULL) {
        strcpy(node->data.source, source);
    }
    node->data.has_area = has_area ? 1 : 0;
    node->data.area = has_area ? area : 0.0;
    node->data.has_height = has_height ? 1 : 0;
    node->data.height = has_height ? height : 0.0;
    return BC_OK;
}

bc_status_t bc_list_delete(bc_component_list_t *list, int64_t id)
{
    struct bc_component_node *prev = NULL;
    struct bc_component_node *node;

    if (list == NULL) {
        return BC_ERR_NULL_HANDLE;
    }
    node = list->head;
    while (node != NULL) {
        if (node->data.id == id) {
            if (prev != NULL) {
                prev->next = node->next;
            } else {
                list->head = node->next;
            }
            if (list->tail == node) {
                list->tail = prev;
            }
            free(node);
            list->count--;
            return BC_OK;
        }
        prev = node;
        node = node->next;
    }
    return BC_ERR_NOT_FOUND;
}

bc_status_t bc_list_count(const bc_component_list_t *list, size_t *out_count)
{
    if (list == NULL || out_count == NULL) {
        return BC_ERR_NULL_HANDLE;
    }
    *out_count = list->count;
    return BC_OK;
}

bc_status_t bc_list_snapshot(const bc_component_list_t *list,
                             bc_component_t *buffer, size_t capacity,
                             size_t *out_total)
{
    struct bc_component_node *node;
    size_t written = 0;

    if (list == NULL || out_total == NULL ||
        (buffer == NULL && capacity > 0)) {
        return BC_ERR_NULL_HANDLE;
    }
    *out_total = list->count;
    if (buffer == NULL) {
        return BC_OK; /* capacity == 0: caller only asked for the total */
    }
    node = list->head;
    while (node != NULL && written < capacity) {
        buffer[written++] = node->data;
        node = node->next;
    }
    return BC_OK;
}
