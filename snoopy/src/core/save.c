/* save.c - see save.h */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "save.h"
#include "platform.h"

static char errbuf[96] = "";
const char *save_error(void) { return errbuf; }

static const char DIGITS[] = "0123456789abcdefghijklmnopqrstuvwxyz";

/* Build a safe, case-normalized save path "userdata/<clean_name>.sav" into path. */
static void file_name(char *path, size_t size, const char *name)
{
    char clean[41];
    int i, j = 0;

    for (i = 0; name[i] && j < 40; i++) {
        unsigned char c = (unsigned char)name[i];
        if (isalnum(c) || c == '_' || c == '-')
            clean[j++] = (char)tolower(c);
    }
    if (j == 0) strcpy(clean, "save");
    else clean[j] = 0;
    snprintf(path, size, "userdata/%s.sav", clean);
}

/* Serialize one LV_H x LV_W byte grid to f using base-36 DIGITS. */
static void write_grid(FILE *f, const unsigned char grid[LV_H][LV_W])
{
    int x, y;
    for (y = 0; y < LV_H; y++) {
        for (x = 0; x < LV_W; x++) fputc(DIGITS[grid[y][x] % 36], f);
        fputc('\n', f);
    }
}

int save_game(const Game *g, const char *name)
{
    char path[64];
    FILE *f;
    int i;

    plat_mkdir("userdata");
    file_name(path, sizeof path, name);
    f = fopen(path, "w");
    if (!f) {
        snprintf(errbuf, sizeof errbuf, "cannot write %s", path);
        return 0;
    }
    fprintf(f, "SNOOPYSAVE 2\n");
    fprintf(f, "%d %d %ld %ld %ld\n", g->level, g->lives, g->score,
            g->time_left_ms, g->time_total_ms);
    fprintf(f, "%d %d %d %d %d %ld\n", g->sx, g->sy, g->face, g->birds,
            g->blink_phase, g->blink_ms);
    fprintf(f, "%d %d %ld\n", g->keys, g->shield, g->inv_ms);
    fprintf(f, "%d %d %d %d %d %d\n", g->mods.fog, g->mods.time_s,
            g->mods.ball_ms, g->mods.blink_ms, g->mods.patrol_ms, g->mods.reverse);
    fprintf(f, "%ld %ld %ld\n", g->ball_ms, g->patrol_ms, g->laser_ms);
    fprintf(f, "%d\n", g->nballs);
    for (i = 0; i < g->nballs; i++)
        fprintf(f, "%d %d %d %d %d\n", g->ball[i].x, g->ball[i].y,
                g->ball[i].dx, g->ball[i].dy, g->ball[i].solid);
    fprintf(f, "%d\n", g->npatrol);
    for (i = 0; i < g->npatrol; i++)
        fprintf(f, "%d %d %d\n", g->patrol[i].x, g->patrol[i].y, g->patrol[i].dir);
    fprintf(f, "%d %d %d %d %d %ld\n", g->mbird.on, g->mbird.x, g->mbird.y,
            g->mbird.ax, g->mbird.ay, g->mbird.ms);
    write_grid(f, g->cell);                                 /* the blocks   */
    write_grid(f, g->floor);                                /* the floor    */
    write_grid(f, g->pushed);                               /* push history */
    write_grid(f, g->seen);                                 /* fog memory   */
    fclose(f);
    return 1;
}

/* read one board-sized block of characters */
static int read_grid(FILE *f, unsigned char grid[LV_H][LV_W])
{
    char line[64];
    int x, y;

    for (y = 0; y < LV_H; y++) {
        if (!fgets(line, sizeof line, f) || (int)strlen(line) < LV_W) return 0;
        for (x = 0; x < LV_W; x++) {
            const char *p = strchr(DIGITS, line[x]);
            if (!p || !line[x]) return 0;
            grid[y][x] = (unsigned char)(p - DIGITS);
        }
    }
    return 1;
}

/* Close f, record an error message for path/why, and return 0. */
static int bad(FILE *f, const char *path, const char *why)
{
    fclose(f);
    snprintf(errbuf, sizeof errbuf, "%.40s %.40s", path, why);
    return 0;
}

int load_game(Game *g, const char *name)
{
    char path[64], head[32];
    FILE *f;
    Game t;
    int i, x, y, ver = 0;

    plat_mkdir("userdata");
    file_name(path, sizeof path, name);
    f = fopen(path, "r");
    if (!f) {
        snprintf(errbuf, sizeof errbuf, "%s not found", path);
        return 0;
    }
    memset(&t, 0, sizeof t);
    if (fscanf(f, "%31s %d", head, &ver) != 2 || strcmp(head, "SNOOPYSAVE") != 0 ||
        ver != 2)
        return bad(f, path, "is not a valid save (or from an older version)");
    if (fscanf(f, "%d %d %ld %ld %ld", &t.level, &t.lives, &t.score,
               &t.time_left_ms, &t.time_total_ms) != 5 ||
        fscanf(f, "%d %d %d %d %d %ld", &t.sx, &t.sy, &t.face, &t.birds,
               &t.blink_phase, &t.blink_ms) != 6 ||
        fscanf(f, "%d %d %ld", &t.keys, &t.shield, &t.inv_ms) != 3 ||
        fscanf(f, "%d %d %d %d %d %d", &t.mods.fog, &t.mods.time_s,
               &t.mods.ball_ms, &t.mods.blink_ms, &t.mods.patrol_ms,
               &t.mods.reverse) != 6 ||
        fscanf(f, "%ld %ld %ld", &t.ball_ms, &t.patrol_ms, &t.laser_ms) != 3 ||
        fscanf(f, "%d", &t.nballs) != 1 || t.nballs < 0 || t.nballs > MAX_BALLS)
        return bad(f, path, "is not a valid save");
    for (i = 0; i < t.nballs; i++)
        if (fscanf(f, "%d %d %d %d %d", &t.ball[i].x, &t.ball[i].y,
                   &t.ball[i].dx, &t.ball[i].dy, &t.ball[i].solid) != 5 ||
            t.ball[i].x < 0 || t.ball[i].x >= LV_W || t.ball[i].y < 0 ||
            t.ball[i].y >= LV_H)
            return bad(f, path, "is damaged");
    if (fscanf(f, "%d", &t.npatrol) != 1 || t.npatrol < 0 || t.npatrol > MAX_PATROLS)
        return bad(f, path, "is damaged");
    for (i = 0; i < t.npatrol; i++)
        if (fscanf(f, "%d %d %d", &t.patrol[i].x, &t.patrol[i].y,
                   &t.patrol[i].dir) != 3 || t.patrol[i].x < 0 ||
            t.patrol[i].x >= LV_W || t.patrol[i].y < 0 || t.patrol[i].y >= LV_H ||
            t.patrol[i].dir < 0 || t.patrol[i].dir > 3)
            return bad(f, path, "is damaged");
    if (fscanf(f, "%d %d %d %d %d %ld", &t.mbird.on, &t.mbird.x, &t.mbird.y,
               &t.mbird.ax, &t.mbird.ay, &t.mbird.ms) != 6)
        return bad(f, path, "is damaged");
    if (t.mbird.on && (t.mbird.x < 0 || t.mbird.x >= LV_W || t.mbird.y < 0 ||
                       t.mbird.y >= LV_H || t.mbird.ax < 0 || t.mbird.ax >= LV_W ||
                       t.mbird.ay < 0 || t.mbird.ay >= LV_H))
        return bad(f, path, "is damaged");
    {
        int ch;
        while ((ch = fgetc(f)) != '\n' && ch != EOF) { }   /* rest of line (LF or CRLF) */
    }
    if (!read_grid(f, t.cell) || !read_grid(f, t.floor) ||
        !read_grid(f, t.pushed) || !read_grid(f, t.seen) ||
        t.sx < 0 || t.sx >= LV_W || t.sy < 0 || t.sy >= LV_H ||
        t.face < 0 || t.face > 3 || t.level < 1 || t.lives < 1)
        return bad(f, path, "is damaged");
    for (y = 0; y < LV_H; y++)
        for (x = 0; x < LV_W; x++) {
            t.pushed[y][x] &= 15;
            if (t.cell[y][x] > C_CRACKED || t.floor[y][x] > F_TELE_C)
                return bad(f, path, "is damaged");
        }
    t.step_ball_ms = t.mods.ball_ms ? t.mods.ball_ms : BALL_STEP_MS;
    t.step_blink_ms = t.mods.blink_ms ? t.mods.blink_ms : BLINK_MS;
    t.step_patrol_ms = t.mods.patrol_ms ? t.mods.patrol_ms : PATROL_STEP_MS;
    t.ice_dir = -1;
    t.state = GS_PLAY;
    fclose(f);
    *g = t;
    return 1;
}
