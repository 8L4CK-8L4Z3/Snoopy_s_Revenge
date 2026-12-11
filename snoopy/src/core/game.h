/*
 * game.h - the rules of the game, with no screen and no keyboard in it.
 * A Game is the complete state of one level in progress.
 */
#ifndef GAME_H
#define GAME_H

#include "level.h"

/* ===== EDIT HERE: game balance (all times in milliseconds) ===== */
#ifndef LEVEL_TIME_MS
#define LEVEL_TIME_MS 120000L   /* time to clear a level            */
#endif
#define START_LIVES   3
#ifndef BALL_STEP_MS
#define BALL_STEP_MS  240       /* the ball moves one cell per step */
#endif
#define SLIDE_STEP_MS 55        /* a sliding block moves this fast  */
#define BLINK_MS      2000      /* blocks of type 5 toggle this often */
#define POINTS_PER_SEC 100      /* score for each second left       */
#define BIRDS_TO_WIN  4
#define CRUMB_MS      360       /* a broken block crumbles for this long */
#define POSE_MS       260       /* Snoopy keeps his push pose this long  */
#define MAX_CRUMBS    4

/* ----- newer mechanics ----- */
#define PATROL_STEP_MS 400      /* a patrolling enemy steps this often       */
#define MBIRD_MS       4500     /* the moving bird hops this often           */
#define LASER_IDLE_MS  2400     /* laser cycle: quiet, warning, firing       */
#define LASER_WARN_MS  900
#define LASER_FIRE_MS  500
#define INVULN_MS      1400     /* after a shield absorbs a hit              */
#define CLOCK_BONUS_MS 20000    /* a clock power-up adds this much time      */
#define MAX_LIVES      5
#define MAX_BALLS      4
#define MAX_PATROLS    4
#define MAX_SLIDES     8

enum { UP, RIGHT, DOWN, LEFT };                 /* directions */
enum { GS_PLAY, GS_WON, GS_DEAD, GS_TIMEUP };   /* state of the level */
enum { EV_BIRD = 1, EV_BREAK = 2, EV_PUSH = 4, EV_DIE = 8,   /* sound cues */
       EV_ITEM = 16, EV_TELE = 32, EV_HIT = 64, EV_LASER = 128,
       EV_LASER_WARN = 256 };
enum { MV_BLOCKED, MV_MOVED };                  /* result of game_move */
enum { LS_IDLE, LS_WARN, LS_FIRE };             /* state of a laser */

/* floor features: they stay on the ground under blocks and Snoopy */
enum { F_NONE, F_PLATE, F_ICE, F_CRUMB, F_PIT, F_TELE_A, F_TELE_B, F_TELE_C };

typedef struct { int x, y, dx, dy, solid; } Ball;
typedef struct { int active, x, y, dir; } Slide;
typedef struct { int x, y; long ms; } Crumb;   /* a block falling apart */
typedef struct { int x, y, dir; } Patrol;      /* dir: UP/RIGHT/DOWN/LEFT */
typedef struct {
    int on;                             /* 1 if this level has one        */
    int x, y, ax, ay;                   /* where it is now / its other spot */
    long ms;                            /* time since the last hop        */
} MBird;

typedef struct {
    int level;                          /* 1-based level number        */
    unsigned char cell[LV_H][LV_W];     /* what stands on each cell (cells.h):
                                           blocks, keys, doors, items...   */
    unsigned char floor[LV_H][LV_W];    /* F_* under everything        */
    unsigned char pushed[LV_H][LV_W];   /* directions a push block has moved */
    unsigned char seen[LV_H][LV_W];     /* fog: cells already discovered */
    Mods mods;                          /* this level's modifiers      */
    int sx, sy, face;                   /* Snoopy and where he looks   */
    int ice_dir;                        /* -1, or the way he is sliding */
    int keys, shield;                   /* what Snoopy carries         */
    long inv_ms;                        /* > 0: protected after a shield hit */
    Ball ball[MAX_BALLS];
    int nballs;
    Patrol patrol[MAX_PATROLS];
    int npatrol;
    MBird mbird;
    Slide slide[MAX_SLIDES];            /* blocks currently sliding    */
    int birds;                          /* birds rescued               */
    int lives;
    long score;
    long time_left_ms, time_total_ms;
    long step_ball_ms, step_blink_ms, step_patrol_ms;   /* with modifiers */
    int blink_phase;                    /* 0 = solid, 1 = gone         */
    long blink_ms, ball_ms, slide_ms, patrol_ms, laser_ms;
    int state;                          /* GS_*                        */
    int ev;                             /* EV_* flags since last check */
    int puzzle;                         /* 1: no clock, no moving danger
                                           (used by the solver tool)    */
    int god;                            /* 1: debug invincibility       */
    Crumb crumb[MAX_CRUMBS];            /* animation only, not saved   */
    long pose_ms;                       /* > 0: Snoopy is pushing/hitting */
} Game;

/* Start a level.
 * OUT g : the new game.   IN level : its number   ld : its data
 *    lives, score : carried over from the previous level */
void game_start_level(Game *g, int level, const LevelData *ld,
                      int lives, long score);

/* Snoopy tries to walk one cell. IN dir : UP/RIGHT/DOWN/LEFT.
 * RETURN MV_MOVED or MV_BLOCKED. Pushes blocks, grabs birds, springs traps. */
int game_move(Game *g, int dir);

/* Snoopy breaks the breakable block he is facing.
 * RETURN 1 if a block was broken. */
int game_break(Game *g);

/* RETURN 1 if a plate is pressed (Snoopy or a block stands on one). */
int game_plate_pressed(const Game *g);

/* RETURN 1 if the door at (x, y) lets Snoopy through right now. */
int game_door_open(const Game *g, int x, int y);

/* State of the laser emitter at (x, y): LS_IDLE, LS_WARN or LS_FIRE. */
int game_laser_state(const Game *g, int x, int y);

/* The cells a laser at (x, y) pointing in dir would light, up to the first
 * obstacle. OUT xs, ys : the cells (room for LV_W + LV_H)   RETURN how many. */
int game_laser_beam(const Game *g, int x, int y, int dir, int *xs, int *ys);

/* Mark the cells around Snoopy as discovered (fog levels). */
void game_reveal(Game *g);

/* RETURN 1 if a fog level currently hides cell (x, y). */
int game_fogged(const Game *g, int x, int y);

/* Let time pass. IN dt : milliseconds since the last call.
 * Moves the balls and sliding blocks, runs the clock, checks collisions. */
void game_update(Game *g, long dt);

/* RETURN the cell Snoopy faces, as x/y in OUT *x, *y (may be off board). */
void game_front(const Game *g, int *x, int *y);

/* RETURN the slide direction of a block moving at (x, y), or -1. */
int game_sliding_dir(const Game *g, int x, int y);

#endif
