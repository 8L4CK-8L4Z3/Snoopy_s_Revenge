/*
 * hints.h - the "new in this level" hints.
 * A level is compared with all the levels before it: everything that
 * appears for the first time (a new block, a new danger, a new twist such
 * as fog or reversed controls) gets a short explanation. The pop-up in
 * render.c shows them. No screen code in here.
 */
#ifndef HINTS_H
#define HINTS_H

#include "level.h"

#define HINT_MAX 36             /* room for all mechanics + controls in full view */
#define HINT_OPEN_MS 10000L     /* the pop-up closes by itself after this         */

typedef struct {
    int kind;                   /* cell kind to draw (cells.h), -1 = no picture */
    const char *name;           /* "BREAKABLE"                                  */
    const char *tag;            /* "BLOCK", "THREAT", "TWIST"...                */
    const char *text;           /* one or two sentences                         */
} HintEntry;

typedef struct {
    int n;                      /* number of new things (0 = nothing new)  */
    HintEntry e[HINT_MAX];
    int open;                   /* 1 while the pop-up is shown             */
    long left_ms;               /* time before it closes by itself         */
    int offset;                 /* first entry on the current page         */
    int page_end;               /* one past the last entry on current page */
} Hints;

/* Work out what is new in a level, and close the pop-up.
 * OUT h : the hints   IN level : its number (levels 1..level-1 are the
 * "before")   ld : the level itself */
void hints_build(Hints *h, int level, const LevelData *ld);

/* Work out what is new for THIS player, using hints_seen.txt to remember
 * which blocks/twists the player has already seen. */
void hints_build_seen(Hints *h, const LevelData *ld);

/* Build the complete in-game hint & controls guide for ld: keyboard buttons,
 * arrows, controller buttons, and every mechanic/twist present in ld. */
void hints_build_full(Hints *h, const LevelData *ld);

/* Record all hints currently in h as seen by the player (in hints_seen.txt). */
void hints_mark_seen(const Hints *h);

/* Forget all remembered hints (delete hints_seen.txt). */
void hints_seen_reset(void);

/* Flip to the next page of hints (wraps to 0). */
void hints_next_page(Hints *h);

/* Flip to the previous page of hints (or wrap to the first page). */
void hints_prev_page(Hints *h);

/* Show the pop-up for HINT_OPEN_MS. */
void hints_open(Hints *h);

/* Show it if it is hidden, hide it if it is shown. */
void hints_toggle(Hints *h);

/* IN dt : milliseconds passed (not while the game is paused). */
void hints_update(Hints *h, long dt);

#endif
