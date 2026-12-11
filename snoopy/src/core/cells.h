/*
 * cells.h - every kind of thing that can be on a board cell, and the
 * character used for it in the level files (levels/levelN.txt).
 *
 * A level file row is 20 characters. Digits 0-9 are the original blocks,
 * letters are the newer ones. The editor shows them with a palette so you
 * never have to remember the letters.
 */
#ifndef CELLS_H
#define CELLS_H

enum {
    /* the original ten */
    C_EMPTY = 0, C_BREAK, C_ARROW, C_TRAP, C_HARD, C_BLINK, C_CRATE,
    C_SNOOPY, C_BALL, C_BIRD,
    /* puzzle blocks */
    C_TOUGH,        /* 'a' breakable block that needs two hits          */
    C_CRUMB,        /* 'f' floor that falls away once Snoopy leaves it  */
    C_PIT,          /* 'p' hole: Snoopy cannot cross, a crate fills it  */
    C_ICE,          /* 'i' ice floor: Snoopy slides until he hits something */
    C_KEY,          /* 'k' picked up by walking over it                 */
    C_LOCK,         /* 'l' wall that opens when you carry a key         */
    C_PLATE,        /* 'w' pressure plate (Snoopy or a crate on it)     */
    C_DOOR,         /* 'd' door: open only while a plate is pressed     */
    C_IDOOR,        /* 'e' inverse door: closed only while pressed      */
    C_TELE_A, C_TELE_B, C_TELE_C,   /* 'A' 'B' 'C' teleporter pairs     */
    /* threats */
    C_SBALL,        /* 's' solid ball: bounces off walls and blocks     */
    C_PATROL_H,     /* 'j' patrolling enemy, left and right             */
    C_PATROL_V,     /* 'q' patrolling enemy, up and down                */
    C_LASER_U, C_LASER_R, C_LASER_D, C_LASER_L,   /* 'U' 'R' 'D' 'L'    */
    C_MBIRD,        /* 'm' bird that hops between two places            */
    C_MNEST,        /* 'n' the other place it hops to                   */
    /* power-ups */
    C_CLOCK,        /* 'c' more time                                    */
    C_HEART,        /* 'H' one more life                                */
    C_SHIELD,       /* 'S' survives one hit                             */
    C_FILE_COUNT,   /* number of kinds that can appear in a file        */
    C_CRACKED = C_FILE_COUNT    /* inside the game only: a hit tough block */
};

/* RETURN the cell kind for a file character, or -1 if it is not valid. */
int cell_from_char(char c);

/* RETURN the file character of a cell kind. */
char cell_to_char(int kind);

/* RETURN a short name ("BREAKABLE", "KEY"...) of a cell kind. */
const char *cell_name(int kind);

#endif
