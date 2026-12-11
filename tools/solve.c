/*
 * solve.c - proves that levels can be won, using the real rules (src/game.c)
 *           via src/solver.c.
 *
 *   build and run from the project root:   make check
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "solver.h"

#define SOLVE_LIMIT 1500000

static int items_left(const Game *g)
{
    int x, y, n = 0;
    for (y = 0; y < LV_H; y++)
        for (x = 0; x < LV_W; x++)
            n += g->cell[y][x] == C_CLOCK || g->cell[y][x] == C_HEART ||
                 g->cell[y][x] == C_SHIELD;
    return n;
}

static void remove_kinds(LevelData *ld, const int *kinds, int nk)
{
    int x, y, i;
    for (y = 0; y < LV_H; y++)
        for (x = 0; x < LV_W; x++)
            for (i = 0; i < nk; i++)
                if (ld->cell[y][x] == kinds[i]) ld->cell[y][x] = C_EMPTY;
}

typedef struct { const char *name; int kinds[4]; int nk; } Mech;
static const Mech MECHS[] = {
    { "breakable blocks", { C_BREAK }, 1 },
    { "tough blocks", { C_TOUGH }, 1 },
    { "arrow blocks", { C_ARROW }, 1 },
    { "crates", { C_CRATE }, 1 },
    { "traps", { C_TRAP }, 1 },
    { "blinking blocks", { C_BLINK }, 1 },
    { "crumbling floor", { C_CRUMB }, 1 },
    { "pits", { C_PIT }, 1 },
    { "ice", { C_ICE }, 1 },
    { "keys and locks", { C_KEY, C_LOCK }, 2 },
    { "plates and doors", { C_PLATE, C_DOOR, C_IDOOR }, 3 },
    { "teleporter A", { C_TELE_A }, 1 },
    { "teleporter B", { C_TELE_B }, 1 },
    { "teleporter C", { C_TELE_C }, 1 }
};

static int present(const LevelData *ld, const Mech *m)
{
    int x, y, i;
    for (y = 0; y < LV_H; y++)
        for (x = 0; x < LV_W; x++)
            for (i = 0; i < m->nk; i++)
                if (ld->cell[y][x] == m->kinds[i]) return 1;
    return 0;
}

int main(int argc, char **argv)
{
    int show_path = 0, ablate = 0, grab = 0, i, n, total = 0, bad = 0;
    int wanted[100], nwanted = 0;
    unsigned char path[SOLVER_PATH_MAX];

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--path")) show_path = 1;
        else if (!strcmp(argv[i], "--ablate")) ablate = 1;
        else if (!strcmp(argv[i], "--grab")) grab = 1;
        else if (atoi(argv[i]) > 0 && nwanted < 100) wanted[nwanted++] = atoi(argv[i]);
    }
    total = level_count();
    for (n = 1; n <= total; n++) {
        LevelData ld;
        int len, expanded, j, take = nwanted == 0;

        for (j = 0; j < nwanted; j++) take |= wanted[j] == n;
        if (!take) continue;
        if (!level_load(n, &ld)) {
            printf("level %2d: CANNOT LOAD: %s\n", n, level_error());
            bad++;
            continue;
        }
        len = solver_solve(&ld, path, &expanded, SOLVE_LIMIT, 0);
        if (!len || !solver_verify(&ld, path, len)) {
            printf("level %2d %-18s: NO SOLUTION (searched %d states)\n", n, ld.title, expanded);
            bad++;
            continue;
        }
        printf("level %2d %-18s: solved in %3d actions (%d states)\n", n, ld.title, len, expanded);
        if (show_path) {
            for (j = 0; j < len; j++) printf("%c%d ", path[j] < 4 ? 'm' : 'b', path[j] & 3);
            putchar('\n');
        }
        if (grab) {                         /* the price of every power-up */
            Game g0;
            int l2, e2;
            game_start_level(&g0, 1, &ld, 3, 0);
            if (items_left(&g0)) {
                l2 = solver_solve(&ld, path, &e2, SOLVE_LIMIT, 1);
                if (!l2) printf("          power-ups: CANNOT BE TAKEN\n");
                else printf("          power-ups: %d items, +%d actions (%s)\n", items_left(&g0),
                            l2 - len, l2 - len >= 8 ? "costly, good" : "TOO CHEAP");
            }
        }
        if (ablate) {
            size_t m;
            for (m = 0; m < sizeof MECHS / sizeof MECHS[0]; m++) {
                LevelData t = ld;
                int l2, e2;
                if (!present(&ld, &MECHS[m])) continue;
                remove_kinds(&t, MECHS[m].kinds, MECHS[m].nk);
                l2 = solver_solve(&t, path, &e2, SOLVE_LIMIT, 0);
                if (!l2) printf("          without %-18s: unsolvable  -> needed\n", MECHS[m].name);
                else printf("          without %-18s: %3d actions -> %s\n", MECHS[m].name, l2,
                            abs(l2 - len) >= 5 ? "matters" : "NOT NEEDED?");
            }
        }
    }
    return bad ? 1 : 0;
}
