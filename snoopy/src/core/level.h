/*
 * level.h - level files. Each level is a text file, levels/levelN.txt:
 *     line 1 : the password of the level
 *     line 2 : its title
 *     optional lines starting with @ : modifiers of this level
 *         @fog 3        you only see 3 cells around Snoopy
 *         @time 90      seconds to clear the level (default 120)
 *         @ballspeed 150  milliseconds per ball step (default 240)
 *         @blink 1200   blinking blocks toggle this often (default 2000)
 *         @patrol 250   patrolling enemies step this often (default 400)
 *         @reverse 1    the arrow keys are reversed
 *     then 10 lines of 20 characters, one per board cell (see cells.h):
 *   0 empty 1 breakable 2 arrow 3 trap 4 wall 5 blinking 6 crate 7 Snoopy
 *   8 ball 9 bird, and letters for the newer blocks, threats and power-ups.
 * Lines starting with # are comments. Drop a new levelN.txt in the folder
 * and it is part of the game.
 */
#ifndef LEVEL_H
#define LEVEL_H

#define LV_W 20
#define LV_H 10
#define MAX_LEVELS 99

#include "cells.h"

/* per-level modifiers; 0 means "use the normal value" */
typedef struct {
    int fog;            /* visible radius around Snoopy in cells      */
    int time_s;         /* seconds to clear the level                 */
    int ball_ms;        /* ball step in milliseconds                  */
    int blink_ms;       /* blinking blocks toggle this often          */
    int patrol_ms;      /* patrolling enemies step this often         */
    int reverse;        /* 1 = arrow keys are reversed                */
} Mods;

typedef struct {
    char password[16];
    char title[40];
    Mods mods;
    unsigned char cell[LV_H][LV_W];     /* cell kinds, see cells.h */
} LevelData;

/* RETURN how many consecutive level files exist (level1.txt, level2.txt...) */
int level_count(void);

/* Load level n (1-based).
 * OUT ld : the level.   RETURN 1 on success, 0 on error (see level_error). */
int level_load(int n, LevelData *ld);

/* Load a level from any file (a level shared by a friend, for instance).
 * OUT ld : the level.   RETURN 1 on success, 0 on error (see level_error). */
int level_load_file(const char *path, LevelData *ld);

/* IN pw : a password (case does not matter).
 * RETURN the level number it opens, or 0 if unknown. */
int level_find_password(const char *pw);

/* Check a level against the rules (1 Snoopy, 4 birds, at most 2 balls,
 * a password and a title, paired teleporters, a key for every lock...).
 * OUT msg : the reason when invalid (may be NULL)   RETURN 1 if valid. */
int level_check(const LevelData *ld, char *msg, int size);

/* Write level n to levels/levelN.txt (replaces the file if it exists).
 * RETURN 1 on success, 0 on error (see level_error). */
int level_save(int n, const LevelData *ld);

/* Write a level to any path, in the same text format as levelN.txt.
 * IN comment : lines starting with # written first (may be NULL)
 * RETURN 1 on success, 0 on error (see level_error). */
int level_write(const char *path, const LevelData *ld, const char *comment);

/* RETURN the number of another level that already uses this password
 * (not counting level `except`), or 0 if it is free. */
int level_password_taken(const char *pw, int except);

/* RETURN a readable message about the last failure. */
const char *level_error(void);

#endif
