/*
 * sprites.h - ASCII art for every thing on the board, at four sizes.
 *   size 0 : 2x1 characters per cell (small windows)
 *   size 1 : 4x2      size 2 : 6x3      size 3 : 8x4 (big windows)
 */
#ifndef SPRITES_H
#define SPRITES_H

#include "crt.h"

#define NSIZES 4

enum {
    SP_BREAK, SP_ARROW, SP_ARROW_R, SP_ARROW_L, SP_ARROW_U, SP_ARROW_D,
    SP_TRAP, SP_HARD, SP_BLINK_ON, SP_BLINK_OFF, SP_PUSH,
    SP_SNOOPY_R, SP_SNOOPY_L, SP_BALL, SP_BIRD, SP_BOOM,
    SP_SNOOPY_PUSH_R, SP_SNOOPY_PUSH_L,         /* leaning into a block   */
    SP_CRUMB0, SP_CRUMB1, SP_CRUMB2,            /* a block falling apart  */
    SP_TOUGH, SP_CRACKED, SP_KEY, SP_LOCK, SP_DOOR, SP_DOOR_OPEN,
    SP_PLATE, SP_PLATE_DN, SP_ICE, SP_CRUMBF, SP_PIT,
    SP_TELE_A, SP_TELE_B, SP_TELE_C,
    SP_SBALL, SP_PLANE_R, SP_PLANE_L, SP_PLANE_U, SP_PLANE_D,
    SP_LASER_U, SP_LASER_R, SP_LASER_D, SP_LASER_L,
    SP_NEST, SP_MBIRD, SP_CLOCK, SP_HEART, SP_SHIELD,
    SP_COUNT
};

extern const int CELL_W[NSIZES];    /* width of one board cell, per size  */
extern const int CELL_H[NSIZES];    /* height of one board cell, per size */

/* Draw one sprite.
 * IN s : screen   y, x : top-left character   size : 0..3
 *    id : SP_*    frame : animation frame (any number, even/odd)
 *    lv : brightness */
void sprite_draw(Screen *s, int y, int x, int size, int id, int frame, int lv);

/* RETURN the sprite (SP_*) that shows a cell kind (cells.h), or -1 for none. */
int sprite_of_cell(int kind);

/* Same, forcing the colour class (CL_*): used for Snoopy's shield glow. */
void sprite_draw_cl(Screen *s, int y, int x, int size, int id, int frame,
                    int lv, int cls);

#endif
