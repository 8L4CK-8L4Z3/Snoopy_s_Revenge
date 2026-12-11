/*
 * save.h - saving and loading a game in progress (plain text file).
 * Saved: Snoopy, balls, every block and bird left, time, lives and score.
 */
#ifndef SAVE_H
#define SAVE_H

#include "game.h"

/* Write the game to "<name>.sav".
 * IN g : game   name : file name without extension (letters, digits, _ -)
 * RETURN 1 on success, 0 on failure (see save_error). */
int save_game(const Game *g, const char *name);

/* Read "<name>.sav".
 * OUT g : the restored game.   RETURN 1 on success, 0 on failure. */
int load_game(Game *g, const char *name);

/* RETURN a readable message about the last failure. */
const char *save_error(void);

#endif
