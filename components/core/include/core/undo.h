/* What Undo can take back: every dictation typed since the last Send, as the
 * number of characters each one put on screen, the newest on top. Each Undo
 * pops one and backspaces that many, so a run of Undos peels the dictations
 * off one at a time, newest first.
 *
 * Bounded: a push onto a full stack merges the two oldest entries into one,
 * so the last Undo takes those back together. Nothing typed ever drops out of
 * the count, so Send, which is lit while the stack is non-empty, never goes
 * dark over dictations still waiting to be sent. (Dropping the oldest would
 * do just that; refusing the push would make the NEWEST dictation the one
 * that cannot be undone.)
 *
 * Pure, so that test/host can check it; app_sm.c decides when to push, pop and
 * clear. */
#pragma once

#include <stdint.h>

#define UNDO_DEPTH 32

typedef struct {
    int chars[UNDO_DEPTH]; /* [0] the oldest (perhaps several merged), [n - 1] the newest */
    uint8_t n;
} undo_stack_t;

/* Records a dictation that put `chars` characters on screen. A dictation that
 * typed nothing is not recorded: there is nothing for an Undo to take back,
 * and an Undo that did nothing would read as a dead button. */
void undo_push(undo_stack_t *u, int chars);

/* Takes the newest dictation off the stack and returns its length, or 0 when
 * there is none. */
int undo_pop(undo_stack_t *u);

/* Forgets every dictation: the text on screen is no longer known to be what
 * the stack says. */
void undo_clear(undo_stack_t *u);

/* How many dictations an Undo could still take back, one per Undo. */
int undo_depth(const undo_stack_t *u);
