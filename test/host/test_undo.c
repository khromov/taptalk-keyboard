#include "core/undo.h"
#include "test_util.h"

TEST_MAIN("undo", {
    undo_stack_t u = {0};

    /* --- empty --- */
    CHECK_EQ_INT(undo_depth(&u), 0);
    CHECK_EQ_INT(undo_pop(&u), 0);
    CHECK_EQ_INT(undo_depth(&u), 0); /* popping nothing leaves nothing */

    /* --- several dictations come back off newest first --- */
    undo_push(&u, 12); /* "Hello there " */
    undo_push(&u, 7);
    undo_push(&u, 30);
    CHECK_EQ_INT(undo_depth(&u), 3);
    CHECK_EQ_INT(undo_pop(&u), 30);
    CHECK_EQ_INT(undo_depth(&u), 2);
    CHECK_EQ_INT(undo_pop(&u), 7);
    /* A dictation after an Undo goes on top of what is left. */
    undo_push(&u, 4);
    CHECK_EQ_INT(undo_pop(&u), 4);
    CHECK_EQ_INT(undo_pop(&u), 12);
    CHECK_EQ_INT(undo_depth(&u), 0);
    CHECK_EQ_INT(undo_pop(&u), 0);

    /* --- a dictation that typed nothing is not an entry --- */
    undo_push(&u, 5);
    undo_push(&u, 0);
    undo_push(&u, -1);
    CHECK_EQ_INT(undo_depth(&u), 1);
    CHECK_EQ_INT(undo_pop(&u), 5);

    /* --- Send (or anything that loses track of the screen) forgets them all --- */
    undo_push(&u, 1);
    undo_push(&u, 2);
    undo_clear(&u);
    CHECK_EQ_INT(undo_depth(&u), 0);
    CHECK_EQ_INT(undo_pop(&u), 0);

    /* --- full: the oldest drops off the bottom, the newest are all kept --- */
    for (int i = 1; i <= UNDO_DEPTH; i++) {
        undo_push(&u, i);
    }
    CHECK_EQ_INT(undo_depth(&u), UNDO_DEPTH);
    undo_push(&u, 100);
    undo_push(&u, 101);
    CHECK_EQ_INT(undo_depth(&u), UNDO_DEPTH);
    CHECK_EQ_INT(undo_pop(&u), 101);
    CHECK_EQ_INT(undo_pop(&u), 100);
    for (int i = UNDO_DEPTH; i >= 3; i--) { /* 1 and 2 were dropped */
        CHECK_EQ_INT(undo_pop(&u), i);
    }
    CHECK_EQ_INT(undo_depth(&u), 0);
    CHECK_EQ_INT(undo_pop(&u), 0);
});
