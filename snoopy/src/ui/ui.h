/*
 * ui.h - shows the "monitor screen" (54x16) either inside the room, on the
 * PC's CRT, or, if the terminal is too small for the room, as a bare tube.
 * Also owns the zoom between the room and the full-terminal game.
 */
#ifndef UI_H
#define UI_H

#include "crt.h"

#define UI_STEP 10      /* input polling interval, ms */
#define UI_TICK 50      /* time between two CRT refreshes, ms */

extern int ui_skipping;   /* the viewer pressed ENTER/SPACE during the intro */
extern int ui_quit;       /* the viewer pressed Q/ESC during the intro       */
extern int ui_can_skip;   /* 1 while the intro may be skipped                */

/* RETURN the screen that menus and intro scenes draw on (54x16). */
Screen *ui_mon(void);

/* Show the monitor screen now (room, CRT effects, flip). */
void ui_present(void);

/* Show the current picture, then wait ms while keeping the tube alive.
 * Honours ui_can_skip and Q/ESC. */
void ui_frame(int ms);

/* RETURN one key press (or K_NONE) and light the matching key cap. */
int ui_key(void);

/* Camera move between the room and the full terminal.
 * IN dir : 1 = zoom into the screen, -1 = zoom back out. */
void ui_zoom(int dir);

#endif
