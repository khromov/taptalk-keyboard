#include "core/undo.h"

#include <string.h>

void undo_push(undo_stack_t *u, int chars)
{
    if (chars <= 0) {
        return;
    }
    if (u->n == UNDO_DEPTH) {
        u->chars[0] += u->chars[1];
        memmove(&u->chars[1], &u->chars[2], (UNDO_DEPTH - 2) * sizeof(u->chars[0]));
        u->n--;
    }
    u->chars[u->n++] = chars;
}

int undo_pop(undo_stack_t *u)
{
    return u->n > 0 ? u->chars[--u->n] : 0;
}

void undo_clear(undo_stack_t *u) { u->n = 0; }

int undo_depth(const undo_stack_t *u) { return u->n; }
