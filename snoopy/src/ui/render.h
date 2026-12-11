/*
 * render.h - draws a Game on a Screen, scaled to the size of the terminal.
 * The biggest sprite size that fits is chosen, so everybody sees the same
 * picture, just larger or smaller.
 */
#ifndef RENDER_H
#define RENDER_H

#include "crt.h"
#include "game.h"
#include "hints.h"

typedef struct {
    int size;           /* sprite size 0..3 (see sprites.h)          */
    int cw, ch;         /* size of one board cell in characters      */
    int bw, bh;         /* size of the board with its timer frame    */
    int bx, by;         /* position of the board on the screen       */
} View;

/* Choose the sprite size for a screen of w x h characters.
 * OUT v : the layout.   RETURN 1 if the board fits, 0 if the screen is
 * too small even for the smallest size. */
int view_fit(View *v, int w, int h);

/* Draw the game.
 * IN s : screen (already sized)   g : the game   v : layout from view_fit
 *    title : name of the level   tick : animation counter */
void render_game(Screen *s, const Game *g, const View *v,
                 const char *title, long tick);

/* Draw the centred hints & controls pop-up (only if h->open): matches the
 * board's sprite size from v so full-screen shows full-screen block art. */
void render_hints(Screen *s, const View *v, Hints *h, long tick);

/* A box of centred text on top of the picture.
 * IN n : number of lines   lines : the text */
void render_banner(Screen *s, int n, const char **lines);

/* Draw 2 to 4 players' Games for a LAN multiplayer race (side-by-side for 2P,
 * 2x2 quad grid for 3-4P).
 * IN games : array of nplayers Game states   my_id : local player index (0..nplayers-1) */
void render_versus(Screen *s, const Game *games, int nplayers, int my_id,
                   const char *title, long tick);

#endif
