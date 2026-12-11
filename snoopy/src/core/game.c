/* game.c - see game.h */
#include <string.h>
#include "game.h"

static const int DX[4] = { 0, 1, 0, -1 };
static const int DY[4] = { -1, 0, 1, 0 };

/* RETURN 1 if board coordinate (x, y) is inside [0, LV_W) x [0, LV_H). */
static int inside(int x, int y) { return x >= 0 && x < LV_W && y >= 0 && y < LV_H; }

/* ---------------------------------------------------------------- setup */

void game_start_level(Game *g, int level, const LevelData *ld,
                      int lives, long score)
{
    int x, y, nest_x = -1, nest_y = -1;

    memset(g, 0, sizeof *g);
    g->level = level;
    g->lives = lives;
    g->score = score;
    g->mods = ld->mods;
    g->time_total_ms = ld->mods.time_s ? ld->mods.time_s * 1000L : LEVEL_TIME_MS;
    g->time_left_ms = g->time_total_ms;
    g->step_ball_ms = ld->mods.ball_ms ? ld->mods.ball_ms : BALL_STEP_MS;
    g->step_blink_ms = ld->mods.blink_ms ? ld->mods.blink_ms : BLINK_MS;
    g->step_patrol_ms = ld->mods.patrol_ms ? ld->mods.patrol_ms : PATROL_STEP_MS;
    g->face = RIGHT;
    g->ice_dir = -1;
    g->state = GS_PLAY;
    for (y = 0; y < LV_H; y++)
        for (x = 0; x < LV_W; x++) {
            int v = ld->cell[y][x];
            switch (v) {
            case C_SNOOPY: g->sx = x; g->sy = y; v = 0; break;
            case C_BALL: case C_SBALL:
                if (g->nballs < MAX_BALLS) {
                    Ball *b = &g->ball[g->nballs];
                    b->x = x;
                    b->y = y;
                    b->dx = g->nballs % 2 == 0 ? 1 : -1;
                    b->dy = 1;
                    b->solid = v == C_SBALL;
                    g->nballs++;
                }
                v = 0;
                break;
            case C_PATROL_H: case C_PATROL_V:
                if (g->npatrol < MAX_PATROLS) {
                    Patrol *p = &g->patrol[g->npatrol++];
                    p->x = x;
                    p->y = y;
                    p->dir = v == C_PATROL_H ? RIGHT : DOWN;
                }
                v = 0;
                break;
            case C_MBIRD: g->mbird.on = 1; g->mbird.x = x; g->mbird.y = y; v = 0; break;
            case C_MNEST: nest_x = x; nest_y = y; v = 0; break;
            case C_CRUMB: g->floor[y][x] = F_CRUMB; v = 0; break;
            case C_PIT: g->floor[y][x] = F_PIT; v = 0; break;
            case C_ICE: g->floor[y][x] = F_ICE; v = 0; break;
            case C_PLATE: g->floor[y][x] = F_PLATE; v = 0; break;
            case C_TELE_A: g->floor[y][x] = F_TELE_A; v = 0; break;
            case C_TELE_B: g->floor[y][x] = F_TELE_B; v = 0; break;
            case C_TELE_C: g->floor[y][x] = F_TELE_C; v = 0; break;
            default: break;
            }
            g->cell[y][x] = (unsigned char)v;
        }
    g->mbird.ax = nest_x;
    g->mbird.ay = nest_y;
    if (nest_x < 0) g->mbird.on = 0;
    game_reveal(g);
}

void game_reveal(Game *g)
{
    int x, y, r = g->mods.fog;

    if (r <= 0) return;
    for (y = 0; y < LV_H; y++)
        for (x = 0; x < LV_W; x++)
            if ((x - g->sx) * (x - g->sx) + (y - g->sy) * (y - g->sy) <= r * r + 1)
                g->seen[y][x] = 1;
}

int game_fogged(const Game *g, int x, int y)
{
    int r = g->mods.fog;
    return r > 0 && (x - g->sx) * (x - g->sx) + (y - g->sy) * (y - g->sy) > r * r + 1;
}

void game_front(const Game *g, int *x, int *y)
{
    *x = g->sx + DX[g->face];
    *y = g->sy + DY[g->face];
}

int game_sliding_dir(const Game *g, int x, int y)
{
    int i;
    for (i = 0; i < MAX_SLIDES; i++)
        if (g->slide[i].active && g->slide[i].x == x && g->slide[i].y == y)
            return g->slide[i].dir;
    return -1;
}

/* ------------------------------------------------------ plates and doors */

int game_plate_pressed(const Game *g)
{
    int x, y;
    for (y = 0; y < LV_H; y++)
        for (x = 0; x < LV_W; x++)
            if (g->floor[y][x] == F_PLATE &&
                ((g->sx == x && g->sy == y) || g->cell[y][x] == C_CRATE ||
                 g->cell[y][x] == C_ARROW))
                return 1;
    return 0;
}

int game_door_open(const Game *g, int x, int y)
{
    int pressed = game_plate_pressed(g);
    int open = g->cell[y][x] == C_DOOR ? pressed : !pressed;
    return open || (g->sx == x && g->sy == y);  /* never closes on Snoopy */
}

/* does this cell stop a laser beam and a solid ball? */
static int hard_cell(const Game *g, int x, int y)
{
    switch (g->cell[y][x]) {
    case C_EMPTY: case C_TRAP: case C_BIRD: case C_KEY:
    case C_CLOCK: case C_HEART: case C_SHIELD:
        return 0;
    case C_BLINK: return g->blink_phase == 0;
    case C_DOOR: case C_IDOOR: return !game_door_open(g, x, y);
    default: return 1;
    }
}

/* ---------------------------------------------------------------- lasers */

/* RETURN the position within the laser cycle at timestamp ms for emitter (x, y). */
static long laser_phase_at(long ms, int x, int y)
{
    long cycle = LASER_IDLE_MS + LASER_WARN_MS + LASER_FIRE_MS;
    return (ms + ((x * 7 + y * 13) % 4) * 700L) % cycle;
}

int game_laser_state(const Game *g, int x, int y)
{
    long t;

    if (g->puzzle) return LS_IDLE;
    t = laser_phase_at(g->laser_ms, x, y);
    if (t < LASER_IDLE_MS) return LS_IDLE;
    return t < LASER_IDLE_MS + LASER_WARN_MS ? LS_WARN : LS_FIRE;
}

int game_laser_beam(const Game *g, int x, int y, int dir, int *xs, int *ys)
{
    int n = 0;

    x += DX[dir];
    y += DY[dir];
    while (inside(x, y) && !hard_cell(g, x, y)) {
        xs[n] = x;
        ys[n++] = y;
        x += DX[dir];
        y += DY[dir];
    }
    return n;
}

/* ------------------------------------------------------- who stands where */

/* RETURN 1 if any patrolling enemy currently occupies (x, y). */
static int patrol_at(const Game *g, int x, int y)
{
    int i;
    for (i = 0; i < g->npatrol; i++)
        if (g->patrol[i].x == x && g->patrol[i].y == y) return 1;
    return 0;
}

/* RETURN 1 if the hopping wild bird is active and currently at (x, y). */
static int mbird_at(const Game *g, int x, int y)
{
    return g->mbird.on && g->mbird.x == x && g->mbird.y == y;
}

/* can a block be pushed or slid onto this cell? (a pit is fine: it fills) */
static int free_for_block(const Game *g, int x, int y)
{
    return inside(x, y) && g->cell[y][x] == C_EMPTY &&
           !(x == g->sx && y == g->sy) && !patrol_at(g, x, y) && !mbird_at(g, x, y);
}

/* ------------------------------------------------------------ being hurt */

/* something deadly touched Snoopy: the shield takes one hit, else he dies */
static void hurt(Game *g)
{
    if (g->state != GS_PLAY || g->inv_ms > 0 || g->god) return;
    if (g->shield) {
        g->shield = 0;
        g->inv_ms = INVULN_MS;
        g->ev |= EV_HIT;
        return;
    }
    g->state = GS_DEAD;
    g->ev |= EV_DIE;
}

/* the score for a finished level: seconds left x 100 */
static void check_win(Game *g)
{
    if (g->state == GS_PLAY && g->birds >= BIRDS_TO_WIN) {
        g->score += (g->time_left_ms / 1000) * POINTS_PER_SEC;
        g->state = GS_WON;
    }
}

/* Check collisions between Snoopy and balls, patrols, or the wild bird. */
static void check_hits(Game *g)
{
    int i;

    for (i = 0; i < g->nballs; i++)
        if (g->ball[i].x == g->sx && g->ball[i].y == g->sy) hurt(g);
    if (patrol_at(g, g->sx, g->sy)) hurt(g);
    if (mbird_at(g, g->sx, g->sy)) {            /* caught the hopping bird */
        g->mbird.on = 0;
        g->birds++;
        g->ev |= EV_BIRD;
    }
    check_win(g);
}

/* ---------------------------------------------------------- Snoopy moves */

/* find the other end of the teleporter under (x, y); RETURN 1 if found */
static int tele_partner(const Game *g, int x, int y, int *px, int *py)
{
    int f = g->floor[y][x], i, j;

    for (j = 0; j < LV_H; j++)
        for (i = 0; i < LV_W; i++)
            if (g->floor[j][i] == f && !(i == x && j == y)) {
                *px = i;
                *py = j;
                return 1;
            }
    return 0;
}

/* One step of Snoopy.  sliding = 1 while he glides on ice: then he never
 * pushes or unlocks, he just stops.
 * RETURN 0 blocked, 1 moved, 2 did something without moving (unlocked). */
static int step_snoopy(Game *g, int dir, int sliding)
{
    int tx = g->sx + DX[dir], ty = g->sy + DY[dir];
    int bx = tx + DX[dir], by = ty + DY[dir], i;

    if (!inside(tx, ty) || game_sliding_dir(g, tx, ty) >= 0) return 0;
    if (g->floor[ty][tx] == F_PIT) return 0;

    switch (g->cell[ty][tx]) {
    case C_EMPTY: case C_TRAP:
        break;
    case C_BIRD:
        g->cell[ty][tx] = 0;
        g->birds++;
        g->ev |= EV_BIRD;
        break;
    case C_KEY:
        g->cell[ty][tx] = 0;
        g->keys++;
        g->ev |= EV_ITEM;
        break;
    case C_CLOCK:
        g->cell[ty][tx] = 0;
        g->time_left_ms += CLOCK_BONUS_MS;
        g->ev |= EV_ITEM;
        break;
    case C_HEART:
        g->cell[ty][tx] = 0;
        if (g->lives < MAX_LIVES) g->lives++;
        g->ev |= EV_ITEM;
        break;
    case C_SHIELD:
        g->cell[ty][tx] = 0;
        g->shield = 1;
        g->ev |= EV_ITEM;
        break;
    case C_BLINK:                               /* solid only in phase 0 */
        if (g->blink_phase == 0) return 0;
        break;
    case C_DOOR: case C_IDOOR:
        if (!game_door_open(g, tx, ty)) return 0;
        break;
    case C_LOCK:                                /* a key opens it, he stays */
        if (sliding || g->keys <= 0) return 0;
        g->keys--;
        g->cell[ty][tx] = 0;
        g->ev |= EV_BREAK | EV_ITEM;
        g->pose_ms = POSE_MS;
        return 2;
    case C_CRATE:                               /* push one cell, once per way */
        if (sliding || !free_for_block(g, bx, by) ||
            (g->pushed[ty][tx] & (1 << dir)))
            return 0;
        if (g->floor[by][bx] == F_PIT) {        /* it fills the hole */
            g->floor[by][bx] = F_NONE;
        } else {
            g->cell[by][bx] = C_CRATE;
            g->pushed[by][bx] = (unsigned char)(g->pushed[ty][tx] | (1 << dir));
        }
        g->cell[ty][tx] = 0;
        g->pushed[ty][tx] = 0;
        g->ev |= EV_PUSH;
        g->pose_ms = POSE_MS;
        break;
    case C_ARROW:                               /* arrow block: starts to slide */
        if (sliding || !free_for_block(g, bx, by)) return 0;
        g->cell[ty][tx] = 0;
        if (g->floor[by][bx] == F_PIT) {
            g->floor[by][bx] = F_NONE;
        } else {
            for (i = 0; i < MAX_SLIDES && g->slide[i].active; i++) { }
            if (i == MAX_SLIDES) { g->cell[ty][tx] = C_ARROW; return 0; }
            g->cell[by][bx] = C_ARROW;
            g->slide[i].active = 1;
            g->slide[i].x = bx;
            g->slide[i].y = by;
            g->slide[i].dir = dir;
        }
        g->ev |= EV_PUSH;
        g->pose_ms = POSE_MS;
        break;
    default:                                    /* walls, lasers, tough blocks */
        return 0;
    }

    if (g->floor[g->sy][g->sx] == F_CRUMB)      /* the floor he leaves falls away */
        g->floor[g->sy][g->sx] = F_PIT;
    g->sx = tx;
    g->sy = ty;
    if (g->cell[ty][tx] == C_TRAP) hurt(g);
    if (g->floor[ty][tx] >= F_TELE_A) {         /* teleporter */
        int px, py;
        if (tele_partner(g, tx, ty, &px, &py) && g->cell[py][px] == C_EMPTY &&
            !patrol_at(g, px, py)) {
            g->sx = px;
            g->sy = py;
            g->ev |= EV_TELE;
        }
    }
    check_hits(g);
    g->ice_dir = g->state == GS_PLAY && g->floor[g->sy][g->sx] == F_ICE ? dir : -1;
    game_reveal(g);
    return 1;
}

int game_move(Game *g, int dir)
{
    if (g->ice_dir < 0) g->face = dir;          /* he cannot turn on the ice */
    if (g->state != GS_PLAY || g->ice_dir >= 0) return MV_BLOCKED;
    return step_snoopy(g, dir, 0) == 1 ? MV_MOVED : MV_BLOCKED;
}

int game_break(Game *g)
{
    int x, y, kind;

    if (g->state != GS_PLAY || g->ice_dir >= 0) return 0;
    game_front(g, &x, &y);
    if (!inside(x, y)) return 0;
    kind = g->cell[y][x];
    if (kind == C_TOUGH) {                      /* first hit: it cracks */
        g->cell[y][x] = C_CRACKED;
        g->ev |= EV_BREAK;
        g->pose_ms = POSE_MS;
        return 1;
    }
    if (kind == C_BREAK || kind == C_CRACKED) {
        int i, slot = 0;
        g->cell[y][x] = 0;
        g->ev |= EV_BREAK;
        for (i = 0; i < MAX_CRUMBS; i++)        /* start the crumble animation */
            if (g->crumb[i].ms <= 0) { slot = i; break; }
        g->crumb[slot].x = x;
        g->crumb[slot].y = y;
        g->crumb[slot].ms = CRUMB_MS;
        g->pose_ms = POSE_MS;
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------- the world */

/* sliding blocks run until something is in the way */
static void step_slides(Game *g)
{
    int i;

    for (i = 0; i < MAX_SLIDES; i++) {
        Slide *s = &g->slide[i];
        int nx, ny;
        if (!s->active) continue;
        nx = s->x + DX[s->dir];
        ny = s->y + DY[s->dir];
        if (free_for_block(g, nx, ny)) {
            g->cell[s->y][s->x] = 0;
            if (g->floor[ny][nx] == F_PIT) {    /* it plugs the hole */
                g->floor[ny][nx] = F_NONE;
                s->active = 0;
            } else {
                g->cell[ny][nx] = C_ARROW;
                s->x = nx;
                s->y = ny;
            }
        } else {
            s->active = 0;
        }
    }
}

/* Snoopy glides on ice */
static void step_ice(Game *g)
{
    if (g->ice_dir < 0 || g->state != GS_PLAY) return;
    if (!step_snoopy(g, g->ice_dir, 1)) g->ice_dir = -1;
}

/* RETURN 1 if a solid ball cannot enter (x, y). */
static int ball_blocked(const Game *g, int x, int y)
{
    return !inside(x, y) || hard_cell(g, x, y);
}

/* ordinary balls cross everything; solid balls bounce off what is hard */
static void step_balls(Game *g)
{
    int i;

    for (i = 0; i < g->nballs; i++) {
        Ball *b = &g->ball[i];
        if (!b->solid) {
            if (b->x + b->dx < 0 || b->x + b->dx >= LV_W) b->dx = -b->dx;
            if (b->y + b->dy < 0 || b->y + b->dy >= LV_H) b->dy = -b->dy;
            b->x += b->dx;
            b->y += b->dy;
        } else {
            int nx = b->x + b->dx, ny = b->y + b->dy;
            if (ball_blocked(g, nx, ny)) {
                int bh = ball_blocked(g, nx, b->y), bv = ball_blocked(g, b->x, ny);
                if (bh == bv) { b->dx = -b->dx; b->dy = -b->dy; }
                else if (bh) b->dx = -b->dx;
                else b->dy = -b->dy;
                nx = b->x + b->dx;
                ny = b->y + b->dy;
                if (ball_blocked(g, nx, ny)) continue;      /* wedged: wait */
            }
            b->x = nx;
            b->y = ny;
        }
    }
    check_hits(g);
}

/* RETURN 1 if a patrolling enemy cannot step onto (x, y). */
static int patrol_blocked(const Game *g, int x, int y)
{
    return !inside(x, y) || g->cell[y][x] != C_EMPTY || g->floor[y][x] == F_PIT ||
           patrol_at(g, x, y) || mbird_at(g, x, y);
}

/* enemies walk their line and turn round at anything in the way */
static void step_patrols(Game *g)
{
    int i;

    for (i = 0; i < g->npatrol; i++) {
        Patrol *p = &g->patrol[i];
        int nx = p->x + DX[p->dir], ny = p->y + DY[p->dir];
        if (patrol_blocked(g, nx, ny)) {
            p->dir = (p->dir + 2) % 4;
            nx = p->x + DX[p->dir];
            ny = p->y + DY[p->dir];
            if (patrol_blocked(g, nx, ny)) continue;
        }
        p->x = nx;
        p->y = ny;
    }
    check_hits(g);
}

/* Advance the hopping wild bird's timer by dt ms and hop when ready. */
static void step_mbird(Game *g, long dt)
{
    MBird *m = &g->mbird;

    if (!m->on) return;
    m->ms += dt;
    if (m->ms < MBIRD_MS) return;
    if (g->sx == m->ax && g->sy == m->ay) {     /* it hops into Snoopy's arms */
        m->on = 0;
        g->birds++;
        g->ev |= EV_BIRD;
        check_win(g);
    } else if (g->cell[m->ay][m->ax] == C_EMPTY && !patrol_at(g, m->ax, m->ay)) {
        int t = m->x;
        m->x = m->ax;
        m->ax = t;
        t = m->y;
        m->y = m->ay;
        m->ay = t;
        m->ms = 0;
    }                                           /* else it waits for room */
}

/* Test every firing laser beam and hurt Snoopy if he stands in one. */
static void check_lasers(Game *g)
{
    int x, y, xs[LV_W + LV_H], ys[LV_W + LV_H];

    for (y = 0; y < LV_H; y++)
        for (x = 0; x < LV_W; x++) {
            int k = g->cell[y][x], n, i;
            if (k < C_LASER_U || k > C_LASER_L) continue;
            if (game_laser_state(g, x, y) != LS_FIRE) continue;
            n = game_laser_beam(g, x, y, k - C_LASER_U, xs, ys);
            for (i = 0; i < n; i++)
                if (xs[i] == g->sx && ys[i] == g->sy) {
                    g->ev |= EV_LASER;
                    hurt(g);
                }
        }
}

/* blocks of type 5 come and go; they wait if Snoopy is standing in one */
static void step_blink(Game *g)
{
    if (g->blink_ms < g->step_blink_ms) return;
    if (g->blink_phase == 1 && g->cell[g->sy][g->sx] == C_BLINK) return;
    g->blink_phase = !g->blink_phase;
    g->blink_ms = 0;
}

void game_update(Game *g, long dt)
{
    int i;

    for (i = 0; i < MAX_CRUMBS; i++)            /* animations keep running */
        if (g->crumb[i].ms > 0) g->crumb[i].ms -= dt;
    if (g->pose_ms > 0) g->pose_ms -= dt;
    if (g->state != GS_PLAY) return;
    if (g->inv_ms > 0) g->inv_ms -= dt;
    if (!g->puzzle) {
        g->time_left_ms -= dt;
        if (g->time_left_ms <= 0) {
            if (g->god) {
                g->time_left_ms = 1000;
            } else {
                g->time_left_ms = 0;
                g->state = GS_TIMEUP;
                g->ev |= EV_DIE;
                return;
            }
        }
        g->blink_ms += dt;
        step_blink(g);
    } else {
        g->blink_phase = 1;                     /* the solver waits for them */
    }
    g->slide_ms += dt;
    while (g->slide_ms >= SLIDE_STEP_MS) {
        step_slides(g);
        step_ice(g);
        g->slide_ms -= SLIDE_STEP_MS;
    }
    if (g->puzzle) return;
    g->ball_ms += dt;
    while (g->ball_ms >= g->step_ball_ms && g->state == GS_PLAY) {
        step_balls(g);
        g->ball_ms -= g->step_ball_ms;
    }
    g->patrol_ms += dt;
    while (g->patrol_ms >= g->step_patrol_ms && g->state == GS_PLAY) {
        step_patrols(g);
        g->patrol_ms -= g->step_patrol_ms;
    }
    step_mbird(g, dt);
    if (g->state == GS_PLAY && dt > 0) {
        int x, y;
        long old_ms = g->laser_ms;
        g->laser_ms += dt;
        for (y = 0; y < LV_H; y++)
            for (x = 0; x < LV_W; x++)
                if (g->cell[y][x] >= C_LASER_U && g->cell[y][x] <= C_LASER_L) {
                    if (game_laser_state(g, x, y) == LS_WARN &&
                        laser_phase_at(old_ms, x, y) < LASER_IDLE_MS)
                        g->ev |= EV_LASER_WARN;
                }
        check_lasers(g);
    } else {
        g->laser_ms += dt;
        if (g->state == GS_PLAY) check_lasers(g);
    }
}
