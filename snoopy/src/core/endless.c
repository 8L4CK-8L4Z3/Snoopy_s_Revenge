/* endless.c - structured, multi-mode puzzle generator for Endless Mode.
 *
 * Combines 6 distinct arena archetypes x 4 mirror orientations (24 spatial
 * layouts) with escalating Wave Modes (Classic, Speed Run, Lights Out,
 * Upside Down, Iron Gauntlet, and Chaos), multi-tier risky power-up vaults,
 * and solver-verified minimum solution lengths that grow with wave number.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "endless.h"
#include "platform.h"
#include "solver.h"

enum {
    Q_BREAK,        /* breakable / tough corridor + trap */
    Q_CRATE_PIT,    /* push a crate or arrow block into a pit to cross */
    Q_KEY_LOCK,     /* bird behind C_LOCK, guarded key elsewhere */
    Q_PLATE_DOOR,   /* push a crate onto C_PLATE to open C_DOOR */
    Q_ICE_CHUTE,    /* ice slide puzzle with wall stoppers */
    Q_TELEPORT,     /* walled-off bird reachable only via teleporter */
    Q_CRUMB,        /* one-way crumbling floor bridge */
    Q_BLINK_GATE    /* blinking block timing gate */
};

enum {
    WM_CLASSIC,
    WM_SPEED,
    WM_FOG,
    WM_MIRROR,
    WM_IRON,
    WM_CHAOS
};

static const char *const ARCH_NAME[6] = {
    "Vaults", "Fortress", "Wings", "Courtyards", "Sanctum", "Islands"
};

static const char *const MODE_TAG[6] = {
    "", " [SPEED]", " [FOG]", " [MIRROR]", " [IRON]", " [CHAOS]"
};

/* Advance xorshift32 PRNG state *s and return the next pseudo-random value. */
static unsigned int rng_next(unsigned int *s)
{
    unsigned int x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *s = x ? x : 1u;
    return *s;
}

/* RETURN a pseudo-random integer in [lo, hi] inclusive, advancing *s. */
static int rng_range(unsigned int *s, int lo, int hi)
{
    return lo + (int)(rng_next(s) % (unsigned int)(hi - lo + 1));
}

/* Clamp integer v into the inclusive interval [lo, hi]. */
static int clamp_i(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

/* Write cell kind k at (x, y) in ld if coordinates are within the board. */
static void put_cell(LevelData *ld, int x, int y, int k)
{
    if (x >= 0 && x < LV_W && y >= 0 && y < LV_H)
        ld->cell[y][x] = (unsigned char)k;
}

/* Randomly place count instances of kind in the middle band away from Snoopy (sx, sy). */
static void place_mid(LevelData *ld, unsigned int *s, int sx, int sy,
                      int kind, int count)
{
    int left = count, tries = 0;

    while (left > 0 && tries++ < 90) {
        int x = rng_range(s, 5, 14);
        int y = rng_range(s, 1, 8);
        if (ld->cell[y][x] == C_EMPTY && (abs(x - sx) > 2 || abs(y - sy) > 2)) {
            ld->cell[y][x] = (unsigned char)kind;
            left--;
        }
    }
}

/* Mirror the board horizontally (fx) and/or vertically (fy), updating laser
 * directions and Snoopy's tracked position (*sx, *sy). */
static void mirror_board(LevelData *ld, int fx, int fy, int *sx, int *sy)
{
    unsigned char tmp[LV_H][LV_W];
    int x, y;

    if (!fx && !fy) return;
    for (y = 0; y < LV_H; y++)
        for (x = 0; x < LV_W; x++) {
            int nx = fx ? LV_W - 1 - x : x;
            int ny = fy ? LV_H - 1 - y : y;
            int k = ld->cell[y][x];
            if (fx) {
                if (k == C_LASER_L) k = C_LASER_R;
                else if (k == C_LASER_R) k = C_LASER_L;
            }
            if (fy) {
                if (k == C_LASER_U) k = C_LASER_D;
                else if (k == C_LASER_D) k = C_LASER_U;
            }
            tmp[ny][nx] = (unsigned char)k;
        }
    memcpy(ld->cell, tmp, sizeof tmp);
    if (fx) *sx = LV_W - 1 - *sx;
    if (fy) *sy = LV_H - 1 - *sy;
}

/* Place a power-up inside an increasingly hazardous risk pocket based on wave:
 *   waves 3..5  : tough guard + 2 flanking traps
 *   waves 6..9  : crumbling entry + tough guard + trap ring
 *   waves 10+   : crumbling entry + tough guard + trap ring + laser lane */
static void place_risky_powerup(LevelData *ld, int kind, int x, int y, int wave)
{
    if (x < 2 || x > LV_W - 3 || y < 2 || y > LV_H - 3) return;
    if (ld->cell[y][x] != C_EMPTY) return;
    put_cell(ld, x, y, kind);
    if (ld->cell[y - 1][x] == C_EMPTY) put_cell(ld, x, y - 1, C_TRAP);
    if (ld->cell[y + 1][x] == C_EMPTY) put_cell(ld, x, y + 1, C_TRAP);
    if (ld->cell[y][x - 1] == C_EMPTY) put_cell(ld, x - 1, y, C_TOUGH);
    if (ld->cell[y][x + 1] == C_EMPTY) put_cell(ld, x + 1, y, C_HARD);
    if (wave >= 6) {
        if (x >= 3 && ld->cell[y][x - 2] == C_EMPTY)
            put_cell(ld, x - 2, y, C_CRUMB);
        if (ld->cell[y - 1][x - 1] == C_EMPTY)
            put_cell(ld, x - 1, y - 1, C_TRAP);
    }
    if (wave >= 10) {
        if (ld->cell[y + 1][x - 1] == C_EMPTY)
            put_cell(ld, x - 1, y + 1, C_TRAP);
        if (y >= 3 && ld->cell[y - 2][x - 1] == C_EMPTY)
            put_cell(ld, x - 1, y - 2, C_LASER_D);
    }
}

/* Build one of the 4 corner vaults with randomized gate position and quiz. */
static void build_vault(LevelData *ld, int q, int quiz, int tele_kind,
                        int wave, unsigned int *s)
{
    int right = (q == 1 || q == 3);
    int bottom = (q == 2 || q == 3);
    int bx = right ? 19 : 0;
    int by = bottom ? 9 : 0;
    int wx = right ? 15 : 4;
    int wy = bottom ? 7 : 2;
    int dx = right ? -1 : 1;
    int dy = bottom ? -1 : 1;
    int gx = right ? rng_range(s, 16, 18) : rng_range(s, 1, 3);
    int gy = wy;
    int x, y;

    for (y = bottom ? 7 : 0; y <= (bottom ? 9 : 2); y++)
        put_cell(ld, wx, y, C_HARD);
    for (x = right ? 15 : 0; x <= (right ? 19 : 4); x++)
        put_cell(ld, x, wy, C_HARD);

    put_cell(ld, bx, by, C_BIRD);

    switch (quiz) {
    case Q_BREAK:
        put_cell(ld, gx, gy, wave >= 3 ? C_TOUGH : C_BREAK);
        put_cell(ld, gx + dx, gy - dy, wave >= 8 ? C_TOUGH : C_BREAK);
        if (wave >= 3) put_cell(ld, bx + dx * 2, by, C_TRAP);
        break;

    case Q_CRATE_PIT:
        put_cell(ld, gx, gy, C_PIT);
        put_cell(ld, gx, gy + dy, rng_range(s, 0, 1) ? C_CRATE : C_ARROW);
        put_cell(ld, gx, gy + dy * 2, C_EMPTY);
        if (wave >= 4) put_cell(ld, bx + dx, by, wave >= 9 ? C_TOUGH : C_BREAK);
        break;

    case Q_KEY_LOCK:
        put_cell(ld, gx, gy, C_LOCK);
        {
            int kx = right ? 7 : 12;
            int ky = bottom ? 1 : 8;
            put_cell(ld, kx, ky, C_KEY);
            if (wave >= 5) {
                put_cell(ld, kx, ky + dy, C_TOUGH);
                put_cell(ld, kx - dx, ky, C_TRAP);
            }
        }
        break;

    case Q_PLATE_DOOR:
        put_cell(ld, gx, gy, C_DOOR);
        {
            int px = right ? 13 : 6;
            int py = bottom ? 6 : 3;
            put_cell(ld, px, py, C_PLATE);
            put_cell(ld, px - dx, py, C_CRATE);
            put_cell(ld, px - dx * 2, py, C_EMPTY);
        }
        break;

    case Q_ICE_CHUTE:
        put_cell(ld, gx, gy, C_ICE);
        put_cell(ld, gx, gy - dy, C_ICE);
        put_cell(ld, bx + dx, by - dy, C_TRAP);
        if (wave >= 5) put_cell(ld, gx, gy + dy, C_BREAK);
        break;

    case Q_TELEPORT:
        put_cell(ld, bx + dx, by, tele_kind);
        put_cell(ld, right ? 6 : 13, bottom ? 8 : 1, tele_kind);
        if (wave >= 6) put_cell(ld, right ? 6 : 13, bottom ? 7 : 2, C_TOUGH);
        break;

    case Q_CRUMB:
        put_cell(ld, gx, gy, C_CRUMB);
        put_cell(ld, wx, by - dy, C_CRUMB);
        put_cell(ld, bx + dx, by, wave >= 9 ? C_TOUGH : C_BREAK);
        break;

    case Q_BLINK_GATE:
    default:
        put_cell(ld, gx, gy, C_BLINK);
        put_cell(ld, bx + dx, by - dy, C_BLINK);
        if (wave >= 4) put_cell(ld, bx + dx * 2, by, C_TRAP);
        break;
    }
}

/* Archetype 1: Cross Fortress - '+' walls divide the board into 4 big wings. */
static void build_cross(int wave, unsigned int *s, LevelData *ld,
                        int *sx_out, int *sy_out)
{
    int x, y;
    int mx = rng_range(s, 8, 10);
    int my = rng_range(s, 4, 5);

    for (y = 0; y < LV_H; y++) put_cell(ld, mx, y, C_HARD);
    for (x = 0; x < LV_W; x++) put_cell(ld, x, my, C_HARD);

    put_cell(ld, 0, 0, C_BIRD);
    put_cell(ld, 19, 0, C_BIRD);
    put_cell(ld, 0, 9, C_BIRD);
    put_cell(ld, 19, 9, C_BIRD);

    *sx_out = 4;
    *sy_out = 2;
    put_cell(ld, *sx_out, *sy_out, C_SNOOPY);

    /* Gate TL -> TR */
    put_cell(ld, mx, 2, wave >= 4 ? C_BLINK : C_TOUGH);
    /* Gate TL -> BL: crate/arrow + pit bridge */
    put_cell(ld, 4, my, C_PIT);
    put_cell(ld, 4, my - 1, rng_range(s, 0, 1) ? C_CRATE : C_ARROW);
    put_cell(ld, 4, my - 2, C_EMPTY);
    /* Gate TR -> BR: locked door, key guarded in BL */
    if (wave >= 4) {
        put_cell(ld, 15, my, C_LOCK);
        put_cell(ld, 2, 7, C_KEY);
        put_cell(ld, 3, 7, C_TRAP);
        if (wave >= 8) put_cell(ld, 2, 6, C_TOUGH);
    } else {
        put_cell(ld, 15, my, C_BREAK);
    }
    /* Gate BL -> BR: plate + crate or crumbling bridge */
    if (wave >= 6) {
        put_cell(ld, mx, 7, C_DOOR);
        put_cell(ld, mx - 2, 8, C_PLATE);
        put_cell(ld, mx - 3, 8, C_CRATE);
    } else {
        put_cell(ld, mx, 7, C_TOUGH);
    }
    if (wave >= 3) {
        put_cell(ld, 14, 2, C_TRAP);
        put_cell(ld, 14, 7, C_ICE);
    }
    if (wave >= 8 && rng_range(s, 0, 1)) {
        put_cell(ld, 18, 8, C_TELE_A);
        put_cell(ld, 1, 1, C_TELE_A);
    }
}

/* Archetype 2: Layered Wings - 3 vertical zones (Left / Center / Right). */
static void build_tiers(int wave, unsigned int *s, LevelData *ld,
                        int *sx_out, int *sy_out)
{
    int y;

    for (y = 0; y < LV_H; y++) {
        put_cell(ld, 5, y, C_HARD);
        put_cell(ld, 14, y, C_HARD);
    }
    put_cell(ld, 1, 1, C_BIRD);
    put_cell(ld, 1, 8, C_BIRD);
    put_cell(ld, 18, 1, C_BIRD);
    put_cell(ld, 18, 8, C_BIRD);

    *sx_out = 9 + rng_range(s, 0, 1);
    *sy_out = 4 + rng_range(s, 0, 1);
    put_cell(ld, *sx_out, *sy_out, C_SNOOPY);

    /* Left wall gates: pit+arrow top, break/tough bottom, crumbling divider */
    put_cell(ld, 5, 2, C_PIT);
    put_cell(ld, 6, 2, C_ARROW);
    put_cell(ld, 5, 7, wave >= 4 ? C_TOUGH : C_BREAK);
    put_cell(ld, 3, 5, C_HARD);
    put_cell(ld, 2, 5, C_HARD);
    put_cell(ld, 4, 5, C_CRUMB);

    /* Right wall gates: lock (key in left wing) + plate-door */
    if (wave >= 5) {
        put_cell(ld, 14, 2, C_LOCK);
        put_cell(ld, 2, 2, C_KEY);
        put_cell(ld, 14, 7, C_DOOR);
        put_cell(ld, 11, 7, C_PLATE);
        put_cell(ld, 10, 7, C_CRATE);
    } else {
        put_cell(ld, 14, 2, C_BLINK);
        put_cell(ld, 14, 7, C_BREAK);
    }

    if (wave >= 4) {
        put_cell(ld, 16, 4, C_TRAP);
        put_cell(ld, 17, 5, C_ICE);
    }
}

/* Archetype 3: Twin Courtyards - 6-room H-grid split across y = 4. */
static void build_courtyards(int wave, unsigned int *s, LevelData *ld,
                             int *sx_out, int *sy_out)
{
    int x, y;

    for (x = 0; x < LV_W; x++) put_cell(ld, x, 4, C_HARD);
    for (y = 0; y < LV_H; y++) {
        put_cell(ld, 4, y, C_HARD);
        put_cell(ld, 15, y, C_HARD);
    }

    put_cell(ld, 0, 0, C_BIRD);
    put_cell(ld, 19, 0, C_BIRD);
    put_cell(ld, 0, 9, C_BIRD);
    put_cell(ld, 19, 9, C_BIRD);

    *sx_out = 9 + rng_range(s, 0, 1);
    *sy_out = 2;
    put_cell(ld, *sx_out, *sy_out, C_SNOOPY);

    /* Upper-left gate: tough/blink */
    put_cell(ld, 4, rng_range(s, 1, 2), wave >= 5 ? C_BLINK : C_TOUGH);
    /* Upper-right gate: crate-pit bridge */
    put_cell(ld, 15, 2, C_PIT);
    put_cell(ld, 14, 2, rng_range(s, 0, 1) ? C_CRATE : C_ARROW);
    put_cell(ld, 13, 2, C_EMPTY);

    /* Center crossing between upper & lower courtyards */
    put_cell(ld, 8, 4, C_ICE);
    put_cell(ld, 8, 5, C_ICE);
    put_cell(ld, 11, 4, wave >= 6 ? C_CRUMB : C_BREAK);
    if (wave >= 4) put_cell(ld, 8, 7, C_TRAP);

    /* Lower-left gate: locked, key hidden in upper-right room */
    if (wave >= 4) {
        put_cell(ld, 4, 7, C_LOCK);
        put_cell(ld, 18, 1, C_KEY);
        if (wave >= 7) put_cell(ld, 17, 1, C_TOUGH);
    } else {
        put_cell(ld, 4, 7, C_TOUGH);
    }

    /* Lower-right gate: plate-door or teleporter */
    if (wave >= 7 && rng_range(s, 0, 1)) {
        put_cell(ld, 18, 8, C_TELE_A);
        put_cell(ld, 6, 8, C_TELE_A);
        put_cell(ld, 6, 7, C_TOUGH);
    } else if (wave >= 5) {
        put_cell(ld, 15, 7, C_DOOR);
        put_cell(ld, 11, 7, C_PLATE);
        put_cell(ld, 10, 7, C_CRATE);
    } else {
        put_cell(ld, 15, 7, C_BREAK);
    }
}

/* Archetype 4: Central Sanctum - Snoopy starts trapped inside a ringed fortress
 * and must solve his way out before cracking the 4 outer bird pockets. */
static void build_sanctum(int wave, unsigned int *s, LevelData *ld,
                          int *sx_out, int *sy_out)
{
    int x, y;

    /* Central fortress walls (x=6..13, y=2..7) */
    for (x = 6; x <= 13; x++) { put_cell(ld, x, 2, C_HARD); put_cell(ld, x, 7, C_HARD); }
    for (y = 2; y <= 7; y++) { put_cell(ld, 6, y, C_HARD); put_cell(ld, 13, y, C_HARD); }

    *sx_out = 9;
    *sy_out = 4;
    put_cell(ld, *sx_out, *sy_out, C_SNOOPY);

    /* Exits out of the sanctum */
    put_cell(ld, 6, 4, C_PIT);
    put_cell(ld, 7, 4, C_CRATE);
    put_cell(ld, 8, 4, C_EMPTY);
    put_cell(ld, 13, 5, wave >= 4 ? C_BLINK : C_TOUGH);

    /* 4 outer corner pockets */
    put_cell(ld, 0, 0, C_BIRD);
    put_cell(ld, 19, 0, C_BIRD);
    put_cell(ld, 0, 9, C_BIRD);
    put_cell(ld, 19, 9, C_BIRD);

    /* TL pocket */
    put_cell(ld, 3, 0, C_HARD); put_cell(ld, 3, 1, C_TOUGH);
    put_cell(ld, 0, 2, C_HARD); put_cell(ld, 1, 2, C_HARD); put_cell(ld, 2, 2, C_HARD);
    /* TR pocket: locked, key inside sanctum */
    put_cell(ld, 16, 0, C_HARD); put_cell(ld, 16, 1, C_HARD);
    put_cell(ld, 16, 2, C_HARD); put_cell(ld, 17, 2, C_LOCK);
    put_cell(ld, 18, 2, C_HARD); put_cell(ld, 19, 2, C_HARD);
    put_cell(ld, 11, 3, C_KEY);
    /* BL pocket: crumbling approach + break */
    put_cell(ld, 0, 7, C_HARD); put_cell(ld, 1, 7, C_CRUMB); put_cell(ld, 2, 7, C_HARD);
    put_cell(ld, 3, 7, C_HARD); put_cell(ld, 3, 8, C_HARD); put_cell(ld, 3, 9, C_BREAK);
    /* BR pocket: teleporter from inside sanctum or plate-door */
    put_cell(ld, 16, 7, C_HARD); put_cell(ld, 17, 7, C_HARD);
    put_cell(ld, 18, 7, C_HARD); put_cell(ld, 19, 7, C_HARD);
    put_cell(ld, 16, 8, C_HARD); put_cell(ld, 16, 9, C_HARD);
    if (wave >= 6 && rng_range(s, 0, 1)) {
        put_cell(ld, 18, 8, C_TELE_A);
        put_cell(ld, 11, 6, C_TELE_A);
    } else {
        put_cell(ld, 16, 8, C_DOOR);
        put_cell(ld, 9, 6, C_PLATE);
        put_cell(ld, 8, 6, C_CRATE);
    }
    if (wave >= 5) {
        put_cell(ld, 2, 4, C_TRAP);
        put_cell(ld, 17, 4, C_ICE);
    }
}

/* Archetype 5: Teleporter Islands - 3 sealed islands linked by A->B->C warps
 * and a guarded key needed to escape the final island. */
static void build_islands(int wave, unsigned int *s, LevelData *ld,
                          int *sx_out, int *sy_out)
{
    int x, y;

    /* TL island (x=0..4, y=0..3) */
    for (y = 0; y <= 3; y++) put_cell(ld, 4, y, C_HARD);
    for (x = 0; x <= 4; x++) put_cell(ld, x, 3, C_HARD);
    /* TR island (x=15..19, y=0..3) */
    for (y = 0; y <= 3; y++) put_cell(ld, 15, y, C_HARD);
    for (x = 15; x <= 19; x++) put_cell(ld, x, 3, C_HARD);
    /* BR island (x=15..19, y=6..9) */
    for (y = 6; y <= 9; y++) put_cell(ld, 15, y, C_HARD);
    for (x = 15; x <= 19; x++) put_cell(ld, x, 6, C_HARD);

    /* Birds: 3 on islands, 1 in BL guarded by pit + crate */
    put_cell(ld, 0, 0, C_BIRD);
    put_cell(ld, 19, 0, C_BIRD);
    put_cell(ld, 19, 9, C_BIRD);
    put_cell(ld, 0, 9, C_BIRD);
    for (y = 7; y <= 9; y++) put_cell(ld, 4, y, C_HARD);
    for (x = 0; x <= 4; x++) put_cell(ld, x, 7, C_HARD);
    put_cell(ld, 2, 7, C_PIT);
    put_cell(ld, 2, 6, rng_range(s, 0, 1) ? C_CRATE : C_ARROW);
    put_cell(ld, 2, 5, C_EMPTY);

    *sx_out = 9;
    *sy_out = 5;
    put_cell(ld, *sx_out, *sy_out, C_SNOOPY);

    /* Warp chain: Main -> A -> TL (bird + key) -> B -> TR (bird) -> C -> BR (bird + lock exit) */
    put_cell(ld, 7, 2, C_TELE_A);
    put_cell(ld, 2, 2, C_TELE_A);
    put_cell(ld, 3, 0, C_KEY);
    put_cell(ld, 2, 0, C_TOUGH);
    put_cell(ld, 1, 2, C_TELE_B);
    put_cell(ld, 17, 2, C_TELE_B);
    put_cell(ld, 17, 0, C_TELE_C);
    put_cell(ld, 17, 8, C_TELE_C);
    put_cell(ld, 15, 7, C_LOCK);
    if (wave >= 8) {
        put_cell(ld, 7, 1, C_TOUGH);
        put_cell(ld, 18, 1, C_TRAP);
    }
}

/* Select 4 puzzle types for the corner vaults based on wave and RNG *s.
 * OUT q : 4 chosen Q_* puzzle kinds (at most one plate-door and one teleporter). */
static void choose_quizzes(int wave, unsigned int *s, int q[4])
{
    int pool[8], np = 0, i;

    pool[np++] = Q_BREAK;
    pool[np++] = Q_CRATE_PIT;
    if (wave >= 3) { pool[np++] = Q_BLINK_GATE; pool[np++] = Q_ICE_CHUTE; }
    if (wave >= 5) { pool[np++] = Q_KEY_LOCK; pool[np++] = Q_PLATE_DOOR; }
    if (wave >= 6) { pool[np++] = Q_CRUMB; }
    if (wave >= 8) { pool[np++] = Q_TELEPORT; }

    for (i = np - 1; i > 0; i--) {
        int j = rng_range(s, 0, i);
        int t = pool[i];
        pool[i] = pool[j];
        pool[j] = t;
    }
    for (i = 0; i < 4; i++) q[i] = pool[i % np];

    {
        int seen_plate = 0, seen_tele = 0;
        for (i = 0; i < 4; i++) {
            if (q[i] == Q_PLATE_DOOR && seen_plate++) q[i] = Q_CRATE_PIT;
            if (q[i] == Q_TELEPORT && seen_tele++) q[i] = Q_KEY_LOCK;
        }
    }
}

/* Choose a wave mode (mutator) that scales in variety and craziness with wave. */
static int choose_mode(int wave, unsigned int *s)
{
    int pool[8], np = 0;

    if (wave <= 2) return WM_CLASSIC;
    pool[np++] = WM_CLASSIC;
    if (wave >= 3) pool[np++] = WM_SPEED;
    if (wave >= 5) pool[np++] = WM_IRON;
    if (wave >= 6) pool[np++] = WM_FOG;
    if (wave >= 8) pool[np++] = WM_MIRROR;
    if (wave >= 10) { pool[np++] = WM_CHAOS; pool[np++] = WM_CHAOS; }
    return pool[rng_range(s, 0, np - 1)];
}

/* Build a candidate level for wave using RNG *s (before solver verification).
 * IN wave : 1-based wave   IN/OUT s : RNG state   OUT ld : generated level. */
static void build_structured(int wave, unsigned int *s, LevelData *ld)
{
    int max_arch = wave == 1 ? 1 : wave <= 3 ? 3 : wave <= 6 ? 5 : 6;
    int layout = rng_range(s, 0, max_arch - 1);
    int mode = choose_mode(wave, s);
    int q[4], i, sx = 9, sy = 4;
    int n_balls, n_sballs, n_patrol, n_laser;

    memset(ld, 0, sizeof *ld);
    snprintf(ld->password, sizeof ld->password, "WAVE%d", wave > 999 ? 999 : wave);
    snprintf(ld->title, sizeof ld->title, "W%d: %s%s",
             wave, ARCH_NAME[layout], MODE_TAG[mode]);

    switch (layout) {
    case 1: build_cross(wave, s, ld, &sx, &sy); break;
    case 2: build_tiers(wave, s, ld, &sx, &sy); break;
    case 3: build_courtyards(wave, s, ld, &sx, &sy); break;
    case 4: build_sanctum(wave, s, ld, &sx, &sy); break;
    case 5: build_islands(wave, s, ld, &sx, &sy); break;
    default:
        sx = 9 + rng_range(s, 0, 1);
        sy = 4 + rng_range(s, 0, 1);
        choose_quizzes(wave, s, q);
        for (i = 0; i < 4; i++)
            build_vault(ld, i, q[i], C_TELE_A, wave, s);
        put_cell(ld, 7, 4, wave >= 4 ? C_TOUGH : C_BREAK);
        put_cell(ld, 12, 5, wave >= 4 ? C_TOUGH : C_BREAK);
        if (wave >= 3) {
            put_cell(ld, 7, 5, C_HARD);
            put_cell(ld, 12, 4, C_HARD);
        }
        put_cell(ld, sx, sy, C_SNOOPY);
        if (wave >= 7 && q[3] != Q_TELEPORT && rng_range(s, 0, 2) == 0) {
            put_cell(ld, 19, 9, C_MBIRD);
            put_cell(ld, 17, 8, C_MNEST);
        }
        break;
    }

    /* Random 4-way mirror orientation multiplies visual & spatial variety by 4x */
    if (wave >= 2)
        mirror_board(ld, rng_range(s, 0, 1), rng_range(s, 0, 1), &sx, &sy);

    /* Threats scale with wave and mode */
    if (mode == WM_IRON || wave >= 12) {
        n_balls = (mode == WM_CHAOS && wave >= 14) ? 1 : 0;
        n_sballs = 2;
    } else {
        n_balls = wave >= 4 ? 2 : 1;
        n_sballs = (wave >= 6 && rng_range(s, 0, 1)) ? 1 : 0;
        if (n_sballs) n_balls = 1;
    }
    n_patrol = wave >= 5 ? clamp_i((wave - 3) / 3 + (mode == WM_IRON || mode == WM_CHAOS ? 1 : 0), 1, 4) : 0;
    n_laser  = wave >= 7 ? clamp_i((wave - 5) / 3 + (mode == WM_CHAOS ? 1 : 0), 1, 3) : 0;

    place_mid(ld, s, sx, sy, C_BALL, n_balls);
    place_mid(ld, s, sx, sy, C_SBALL, n_sballs);
    for (i = 0; i < n_patrol; i++)
        place_mid(ld, s, sx, sy, i % 2 ? C_PATROL_V : C_PATROL_H, 1);
    {
        static const int LPOS[4][3] = {
            { 14, 4, C_LASER_R }, { 5, 5, C_LASER_L },
            { 14, 6, C_LASER_R }, { 5, 3, C_LASER_L }
        };
        for (i = 0; i < n_laser && i < 4; i++) {
            int lx = LPOS[i][0], ly = LPOS[i][1];
            if (ld->cell[ly][lx] == C_EMPTY && (abs(lx - sx) > 1 || abs(ly - sy) > 1))
                put_cell(ld, lx, ly, LPOS[i][2]);
        }
    }

    /* Escalating hard-to-reach power-up risk vault */
    if (wave >= 3 && rng_range(s, 0, 2) != 0) {
        int pk = rng_range(s, 0, 2);
        int kind = pk == 0 ? C_SHIELD : pk == 1 ? C_CLOCK : C_HEART;
        int tries = 0;
        while (tries++ < 16) {
            int px = rng_range(s, 6, 13);
            int py = rng_range(s, 2, 7);
            if (ld->cell[py][px] == C_EMPTY && (abs(px - sx) > 2 || abs(py - sy) > 2)) {
                place_risky_powerup(ld, kind, px, py, wave);
                break;
            }
        }
    }

    /* Smoothly escalating base modifiers + wave mode twists */
    if (wave >= 3) ld->mods.time_s = clamp_i(120 - (wave - 2) * 2, 50, 120);
    if (wave >= 4) ld->mods.ball_ms = clamp_i(240 - (wave - 3) * 5, 85, 240);
    if (wave >= 6 && n_patrol > 0) ld->mods.patrol_ms = clamp_i(400 - (wave - 5) * 10, 150, 400);
    if (wave >= 6) ld->mods.blink_ms = clamp_i(2000 - (wave - 5) * 55, 700, 2000);

    if (mode == WM_SPEED) {
        if (ld->mods.time_s > 55) ld->mods.time_s -= 8;
        if (ld->mods.ball_ms > 95) ld->mods.ball_ms -= 12;
    } else if (mode == WM_FOG) {
        ld->mods.fog = wave >= 18 ? 2 : 3;
    } else if (mode == WM_MIRROR) {
        ld->mods.reverse = 1;
    } else if (mode == WM_CHAOS) {
        int sub = rng_range(s, 0, 2);
        if (sub == 0) {
            ld->mods.fog = wave >= 18 ? 2 : 3;
            if (ld->mods.ball_ms > 95) ld->mods.ball_ms -= 10;
        } else if (sub == 1) {
            ld->mods.reverse = 1;
            if (ld->mods.time_s > 55) ld->mods.time_s -= 6;
        } else {
            ld->mods.fog = 3;
            ld->mods.reverse = 1;
        }
    }
}

void endless_generate(int wave, unsigned int seed, LevelData *ld)
{
    unsigned int s = seed ? seed : (unsigned int)(plat_now() ^ (long)(wave * 2654435761U));
    char why[64];
    int attempt, min_steps;

    if (s == 0) s = 1;
    if (wave < 1) wave = 1;
    min_steps = wave <= 2 ? 16 : wave <= 5 ? 24 : wave <= 9 ? 30 : 36;

    for (attempt = 0; attempt < 24; attempt++) {
        build_structured(wave, &s, ld);
        if (level_check(ld, why, sizeof why) &&
            solver_solve(ld, NULL, NULL, 60000, 0) >= min_steps)
            return;
    }

    /* Fallback: guaranteed-solvable 4-vault break/crate board */
    memset(ld, 0, sizeof *ld);
    snprintf(ld->password, sizeof ld->password, "WAVE%d", wave > 999 ? 999 : wave);
    snprintf(ld->title, sizeof ld->title, "W%d: Vaults", wave);
    build_vault(ld, 0, Q_BREAK, C_TELE_A, wave, &s);
    build_vault(ld, 1, Q_CRATE_PIT, C_TELE_A, wave, &s);
    build_vault(ld, 2, Q_BREAK, C_TELE_A, wave, &s);
    build_vault(ld, 3, Q_CRATE_PIT, C_TELE_A, wave, &s);
    put_cell(ld, 9, 4, C_SNOOPY);
    put_cell(ld, 6, 3, C_BALL);
    if (wave >= 3) ld->mods.time_s = clamp_i(120 - (wave - 2) * 2, 50, 120);
    if (wave >= 4) ld->mods.ball_ms = clamp_i(240 - (wave - 3) * 5, 85, 240);
}
