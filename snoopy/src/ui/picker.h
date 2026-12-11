/*
 * picker.h - pad-friendly text entry with an on-screen letter grid.
 * Keyboard users can type normally and press ENTER; controller users can
 * navigate the grid with D-pad/stick and press A (ENTER) to pick letters.
 */
#ifndef PICKER_H
#define PICKER_H

#include "crt.h"

typedef struct {
    int row;        /* 0..2 = character rows, 3 = [DEL] [OK] [CANCEL] */
    int col;        /* column in current row */
    int spaces;     /* 1 = allow space character */
    int first;      /* 1 = first input replaces existing buffer */
} Picker;

/* Initialise the picker (cursor starts on [OK]). */
void picker_init(Picker *p, int spaces, int first);

/* Process one key press (K_* or ASCII).
 * IN/OUT buf : string buffer (room for max + 1 bytes).
 * RETURN 1 when accepted (OK / ENTER), -1 when cancelled (CANCEL / ESC),
 * or 0 while still editing. */
int picker_key(Picker *p, int k, char *buf, int max);

/* Draw the picker as a centred box on s. */
void picker_draw(const Picker *p, Screen *s, const char *head, const char *buf, long tick);

#endif
