/*
 * test_rules.c - checks every mechanic of src/game.c on tiny hand-made boards.
 *   make test        (or see the Makefile)
 * Each test draws a board with the level-file characters (see cells.h),
 * plays a few actions and checks what happened.
 */
#include <stdio.h>
#include <string.h>
#include "game.h"

static int failures, checks;

#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    printf("  FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

/* rows: up to 10 strings, shorter rows are padded with empty cells */
static void board(Game *g, const char **rows, int n, int puzzle)
{
    LevelData ld;
    int x, y;

    memset(&ld, 0, sizeof ld);
    for (y = 0; y < n; y++)
        for (x = 0; x < LV_W && rows[y][x]; x++) {
            int k = cell_from_char(rows[y][x]);
            ld.cell[y][x] = (unsigned char)(k < 0 ? 0 : k);
        }
    game_start_level(g, 1, &ld, 3, 0);
    g->puzzle = puzzle;
    g->blink_phase = 1;
}

static void settle(Game *g) { int i; for (i = 0; i < 60; i++) game_update(g, SLIDE_STEP_MS); }

static void t_tough(void)
{
    const char *r[] = { "7a.." };
    Game g; board(&g, r, 1, 1);
    CHECK(game_move(&g, RIGHT) == MV_BLOCKED);
    CHECK(game_break(&g) == 1 && g.cell[0][1] == C_CRACKED);
    CHECK(game_move(&g, RIGHT) == MV_BLOCKED);
    CHECK(game_break(&g) == 1 && g.cell[0][1] == C_EMPTY);
    CHECK(game_move(&g, RIGHT) == MV_MOVED);
}

static void t_key_lock(void)
{
    const char *r[] = { "7kl." };
    Game g; board(&g, r, 1, 1);
    CHECK(game_move(&g, RIGHT) == MV_MOVED && g.keys == 1);
    CHECK(game_move(&g, RIGHT) == MV_BLOCKED && g.keys == 0 && g.cell[0][2] == C_EMPTY);
    CHECK(g.sx == 1);                       /* unlocking does not move him */
    CHECK(game_move(&g, RIGHT) == MV_MOVED && g.sx == 2);
    { const char *r2[] = { "7l" }; board(&g, r2, 1, 1);
      CHECK(game_move(&g, RIGHT) == MV_BLOCKED && g.cell[0][1] == C_LOCK); }
}

static void t_plate_door(void)
{
    const char *r[] = { "7wd.", "...." };
    Game g; board(&g, r, 2, 1);
    CHECK(!game_plate_pressed(&g) && !game_door_open(&g, 2, 0));
    CHECK(game_move(&g, RIGHT) == MV_MOVED && game_plate_pressed(&g));
    CHECK(game_door_open(&g, 2, 0));
    CHECK(game_move(&g, DOWN) == MV_MOVED && !game_door_open(&g, 2, 0));
    { const char *r2[] = { "7ee." }; board(&g, r2, 1, 1);          /* needs a plate to exist: */
      CHECK(game_door_open(&g, 1, 0)); }                           /* inverse door open at rest */
    { const char *r3[] = { "76we" }; Game h; board(&h, r3, 1, 1);
      CHECK(game_door_open(&h, 3, 0));                              /* inverse: open */
      CHECK(game_move(&h, RIGHT) == MV_MOVED && h.sx == 1);         /* push it onto the plate */
      CHECK(game_plate_pressed(&h) && !game_door_open(&h, 3, 0)); } /* crate presses: inverse closes */
}

static void t_teleport(void)
{
    const char *r[] = { "7A.....A.." };
    Game g; board(&g, r, 1, 1);
    CHECK(game_move(&g, RIGHT) == MV_MOVED);
    CHECK(g.sx == 7 && g.sy == 0);          /* came out of the other end */
    CHECK(game_move(&g, RIGHT) == MV_MOVED && g.sx == 8);
}

static void t_ice(void)
{
    const char *r[] = { "7iii.4" };
    Game g; board(&g, r, 1, 1);
    CHECK(game_move(&g, RIGHT) == MV_MOVED);
    CHECK(game_move(&g, RIGHT) == MV_BLOCKED);       /* cannot steer while gliding */
    settle(&g);
    CHECK(g.sx == 4 && g.ice_dir == -1);             /* glided off the ice, stopped at wall */
}

static void t_crumble_pit(void)
{
    const char *r[] = { "7f.." };
    Game g; board(&g, r, 1, 1);
    CHECK(game_move(&g, RIGHT) == MV_MOVED && g.floor[0][1] == F_CRUMB);
    CHECK(game_move(&g, RIGHT) == MV_MOVED && g.floor[0][1] == F_PIT);
    CHECK(game_move(&g, LEFT) == MV_BLOCKED);        /* no way back */
    { const char *r2[] = { "76p." }; board(&g, r2, 1, 1);
      CHECK(game_move(&g, RIGHT) == MV_MOVED);       /* pushes the crate into the pit */
      CHECK(g.floor[0][2] == F_NONE && g.cell[0][2] == C_EMPTY);
      CHECK(game_move(&g, RIGHT) == MV_MOVED && g.sx == 2); }
    { const char *r3[] = { "7p." }; board(&g, r3, 1, 1);
      CHECK(game_move(&g, RIGHT) == MV_BLOCKED); }   /* cannot cross a pit */
}

static void t_slide_pit(void)
{
    const char *r[] = { "72.p." };
    Game g; board(&g, r, 1, 1);
    CHECK(game_move(&g, RIGHT) == MV_MOVED);
    settle(&g);
    CHECK(g.floor[0][3] == F_NONE);                  /* the arrow block plugged the pit */
}

static void t_shield_items(void)
{
    const char *r[] = { "7Sc.H3" };
    Game g; board(&g, r, 1, 1);
    game_move(&g, RIGHT);
    CHECK(g.shield == 1);
    { long t0 = g.time_left_ms; game_move(&g, RIGHT); CHECK(g.time_left_ms == t0 + CLOCK_BONUS_MS); }
    game_move(&g, RIGHT); game_move(&g, RIGHT);
    CHECK(g.lives == 4);
    game_move(&g, RIGHT);                            /* the trap */
    CHECK(g.state == GS_PLAY && g.shield == 0 && g.inv_ms > 0);
    { const char *r2[] = { "73" }; board(&g, r2, 1, 1); game_move(&g, RIGHT);
      CHECK(g.state == GS_DEAD); }
}

static void t_laser(void)
{
    const char *r[] = { "R...7...." };
    Game g; board(&g, r, 1, 0);
    CHECK(game_laser_state(&g, 0, 0) == LS_IDLE);
    { int xs[40], ys[40];
      CHECK(game_laser_beam(&g, 0, 0, RIGHT, xs, ys) == 19); }
    g.laser_ms = LASER_IDLE_MS + LASER_WARN_MS;      /* the firing window */
    CHECK(game_laser_state(&g, 0, 0) == LS_FIRE);
    game_update(&g, 10);
    CHECK(g.state == GS_DEAD);
    { const char *r2[] = { "R.4.7..." }; board(&g, r2, 1, 0);   /* a wall shades him */
      g.laser_ms = LASER_IDLE_MS + LASER_WARN_MS; game_update(&g, 10);
      CHECK(g.state == GS_PLAY); }
}

static void t_patrol(void)
{
    const char *r[] = { "j.....4", "......." };
    Game g; board(&g, r, 2, 0);
    g.sx = 5; g.sy = 1;
    game_update(&g, PATROL_STEP_MS);
    CHECK(g.patrol[0].x == 1);
    { int i; for (i = 0; i < 20; i++) game_update(&g, PATROL_STEP_MS);
      CHECK(g.patrol[0].x >= 0 && g.patrol[0].x <= 5); }       /* turns at the wall */
    { const char *r2[] = { "7j" }; board(&g, r2, 1, 0);
      game_update(&g, PATROL_STEP_MS);
      CHECK(g.state == GS_DEAD || g.patrol[0].x != 1); }
}

static void t_solid_ball(void)
{
    const char *r[] = { "4444444", "4.....4", "4.s...4", "4.....4", "4444444" };
    Game g; int i;
    board(&g, r, 5, 0);
    g.sx = 19; g.sy = 9;
    for (i = 0; i < 200; i++) {
        game_update(&g, BALL_STEP_MS);
        CHECK(g.cell[g.ball[0].y][g.ball[0].x] == C_EMPTY);   /* never inside a wall */
    }
}


static void t_moving_bird(void)
{
    const char *r[] = { "m..n.......7" };
    Game g; board(&g, r, 1, 0);
    CHECK(g.mbird.on && g.mbird.x == 0 && g.mbird.ax == 3);
    game_update(&g, MBIRD_MS + 10);
    CHECK(g.mbird.x == 3 && g.mbird.ax == 0);       /* it hopped to its other spot */
    g.sx = 2; g.sy = 0;
    game_move(&g, RIGHT);
    CHECK(g.birds == 1 && !g.mbird.on);             /* caught */
}

static void t_fog(void)
{
    const char *r[] = { "7..........." };
    Game g; board(&g, r, 1, 1);
    g.mods.fog = 2; game_reveal(&g);
    CHECK(!game_fogged(&g, 1, 0) && game_fogged(&g, 8, 0));
    CHECK(g.seen[0][1] == 1 && g.seen[0][8] == 0);
}

int main(void)
{
    t_tough(); t_key_lock(); t_plate_door(); t_teleport(); t_ice();
    t_crumble_pit(); t_slide_pit(); t_shield_items(); t_laser(); t_patrol();
    t_solid_ball(); t_moving_bird(); t_fog();
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
