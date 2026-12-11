/* render.c - see render.h */
#include <stdio.h>
#include <string.h>
#include "render.h"
#include "platform.h"
#include "settings.h"
#include "sfx.h"
#include "sprites.h"

/* brightness of each kind of thing */
#define LV_FLOOR 0
#define LV_WALL  2
#define LV_BLOCK 3
#define LV_BRIGHT 4
#define LV_HERO  5

int view_fit(View *v, int w, int h)
{
    int size;

    for (size = NSIZES - 1; size >= 0; size--) {
        int bw = LV_W * CELL_W[size] + 2, bh = LV_H * CELL_H[size] + 2;
        if (bw <= w && bh + 3 <= h) {           /* 3 rows kept for the status */
            v->size = size;
            v->cw = CELL_W[size];
            v->ch = CELL_H[size];
            v->bw = bw;
            v->bh = bh;
            v->bx = (w - bw) / 2;
            v->by = 1 + (h - 3 - bh) / 2;
            if (v->by < 1) v->by = 1;
            return 1;
        }
    }
    return 0;
}

/* the frame around the board is the clock: 60 segments of 2 seconds each,
 * running clockwise from the top-left corner; spent time goes dark */
static void draw_timer_frame(Screen *s, const Game *g, const View *v)
{
    long seg = g->time_total_ms / (2 * (LV_W + LV_H)), spent;
    int i, k, n = 0;                            /* n = index of the segment */

    spent = g->time_left_ms >= g->time_total_ms ? 0 :
            (g->time_total_ms - g->time_left_ms) / (seg > 0 ? seg : 1);

    scr_pen(CL_FRAME);
    scr_set(s, v->by, v->bx, '+', LV_BRIGHT);
    scr_set(s, v->by, v->bx + v->bw - 1, '+', LV_BRIGHT);
    scr_set(s, v->by + v->bh - 1, v->bx, '+', LV_BRIGHT);
    scr_set(s, v->by + v->bh - 1, v->bx + v->bw - 1, '+', LV_BRIGHT);

    for (i = 0; i < LV_W; i++, n++)             /* top, left to right */
        for (k = 0; k < v->cw; k++)
            scr_set(s, v->by, v->bx + 1 + i * v->cw + k,
                    n < spent ? '.' : '=', n < spent ? 0 : LV_BRIGHT);
    for (i = 0; i < LV_H; i++, n++)             /* right side, downwards */
        for (k = 0; k < v->ch; k++)
            scr_set(s, v->by + 1 + i * v->ch + k, v->bx + v->bw - 1,
                    n < spent ? ':' : '|', n < spent ? 0 : LV_BRIGHT);
    for (i = LV_W - 1; i >= 0; i--, n++)        /* bottom, right to left */
        for (k = 0; k < v->cw; k++)
            scr_set(s, v->by + v->bh - 1, v->bx + 1 + i * v->cw + k,
                    n < spent ? '.' : '=', n < spent ? 0 : LV_BRIGHT);
    for (i = LV_H - 1; i >= 0; i--, n++)        /* left side, upwards */
        for (k = 0; k < v->ch; k++)
            scr_set(s, v->by + 1 + i * v->ch + k, v->bx,
                    n < spent ? ':' : '|', n < spent ? 0 : LV_BRIGHT);
}

/* the grid: one faint dot in the middle of every cell */
static void draw_floor(Screen *s, const View *v)
{
    int x, y;
    scr_pen(CL_FLOOR);
    for (y = 0; y < LV_H; y++)
        for (x = 0; x < LV_W; x++)
            scr_set(s, v->by + 1 + y * v->ch + v->ch / 2,
                    v->bx + 1 + x * v->cw + v->cw / 2 - (v->cw > 2 ? 0 : 1),
                    (x + y) & 1 && v->size >= 2 ? ',' : '.', LV_FLOOR);
    scr_pen(CL_TEXT);
}

/* draw one sprite in cell (x, y); dim lowers the brightness (remembered fog) */
static void put(Screen *s, const View *v, int x, int y, int id, int frame,
                int lv, int dim)
{
    lv -= dim;
    sprite_draw(s, v->by + 1 + y * v->ch, v->bx + 1 + x * v->cw, v->size, id,
                frame, lv < 0 ? 0 : lv);
}

/* what lies on the ground of a cell (under blocks and Snoopy) */
static void draw_ground(Screen *s, const Game *g, const View *v,
                        int x, int y, long tick, int dim)
{
    switch (g->floor[y][x]) {
    case F_PLATE:
        put(s, v, x, y, game_plate_pressed(g) ? SP_PLATE_DN : SP_PLATE, 0, 3, dim);
        break;
    case F_ICE: put(s, v, x, y, SP_ICE, (int)(tick / 10), 2, dim); break;
    case F_CRUMB: put(s, v, x, y, SP_CRUMBF, 0, 2, dim); break;
    case F_PIT: put(s, v, x, y, SP_PIT, 0, 3, dim); break;
    case F_TELE_A: put(s, v, x, y, SP_TELE_A, (int)(tick / 4), 4, dim); break;
    case F_TELE_B: put(s, v, x, y, SP_TELE_B, (int)(tick / 4), 4, dim); break;
    case F_TELE_C: put(s, v, x, y, SP_TELE_C, (int)(tick / 4), 4, dim); break;
    default: break;
    }
}

static void draw_cell(Screen *s, const Game *g, const View *v,
                      int x, int y, long tick, int dim)
{
    int fx, fy, aim, spark = (int)(tick / 6);

    game_front(g, &fx, &fy);
    aim = fx == x && fy == y;                   /* the block Snoopy faces */

    switch (g->cell[y][x]) {
    case C_BREAK: put(s, v, x, y, SP_BREAK, 0, aim ? LV_HERO : LV_BLOCK, dim); break;
    case C_TOUGH: put(s, v, x, y, SP_TOUGH, 0, aim ? LV_HERO : LV_BLOCK, dim); break;
    case C_CRACKED: put(s, v, x, y, SP_CRACKED, 0, aim ? LV_HERO : LV_BLOCK, dim); break;
    case C_ARROW: {
        int d = game_sliding_dir(g, x, y);
        int id = d == UP ? SP_ARROW_U : d == RIGHT ? SP_ARROW_R :
                 d == DOWN ? SP_ARROW_D : d == LEFT ? SP_ARROW_L : SP_ARROW;
        put(s, v, x, y, id, 0, d >= 0 ? LV_HERO : LV_BRIGHT, dim);
        break;
    }
    case C_TRAP: put(s, v, x, y, SP_TRAP, 0, LV_HERO, dim); break;
    case C_HARD: put(s, v, x, y, SP_HARD, 0, LV_WALL, dim); break;
    case C_BLINK: put(s, v, x, y, g->blink_phase ? SP_BLINK_OFF : SP_BLINK_ON, 0,
                      g->blink_phase ? 1 : LV_BLOCK, dim); break;
    case C_CRATE: put(s, v, x, y, SP_PUSH, 0, LV_BLOCK, dim); break;
    case C_BIRD: put(s, v, x, y, SP_BIRD, (int)(tick / 6), LV_BRIGHT, dim); break;
    case C_KEY: put(s, v, x, y, SP_KEY, 0, LV_HERO, dim); break;
    case C_LOCK: put(s, v, x, y, SP_LOCK, 0, LV_BLOCK, dim); break;
    case C_DOOR: case C_IDOOR:
        if (game_door_open(g, x, y)) put(s, v, x, y, SP_DOOR_OPEN, 0, 2, dim);
        else put(s, v, x, y, SP_DOOR, 0, LV_BLOCK, dim);
        break;
    case C_LASER_U: case C_LASER_R: case C_LASER_D: case C_LASER_L: {
        int st = game_laser_state(g, x, y), k = g->cell[y][x] - C_LASER_U;
        static const int id[4] = { SP_LASER_U, SP_LASER_R, SP_LASER_D, SP_LASER_L };
        put(s, v, x, y, id[k], 0, st == LS_FIRE ? 5 : st == LS_WARN ?
            (tick / 2) % 2 ? 5 : 2 : 3, dim);
        break;
    }
    case C_CLOCK: put(s, v, x, y, SP_CLOCK, spark, 5, dim); break;
    case C_HEART: put(s, v, x, y, SP_HEART, spark, 5, dim); break;
    case C_SHIELD: put(s, v, x, y, SP_SHIELD, spark, 5, dim); break;
    default: break;
    }
}

/* the beam of a laser that is warning or firing */
static void draw_beam(Screen *s, const Game *g, const View *v,
                      int x, int y, long tick)
{
    int xs[LV_W + LV_H], ys[LV_W + LV_H], dir = g->cell[y][x] - C_LASER_U;
    int st = game_laser_state(g, x, y), n, i, k;

    if (st == LS_IDLE) return;
    n = game_laser_beam(g, x, y, dir, xs, ys);
    scr_pen(CL_TRAP);
    for (i = 0; i < n; i++) {
        int py = v->by + 1 + ys[i] * v->ch, px = v->bx + 1 + xs[i] * v->cw;
        int lv = st == LS_FIRE ? 5 : (tick / 2) % 2 ? 3 : 1;
        if (game_fogged(g, xs[i], ys[i]) && !g->seen[ys[i]][xs[i]]) continue;
        if (dir == LEFT || dir == RIGHT) {
            for (k = 0; k < v->cw; k++)
                scr_set(s, py + v->ch / 2, px + k, st == LS_FIRE ? '=' : '-', lv);
        } else {
            for (k = 0; k < v->ch; k++)
                scr_set(s, py + k, px + v->cw / 2, st == LS_FIRE ? '#' : ':', lv);
        }
    }
    scr_pen(CL_TEXT);
}

/* Draw the top title/tags row and bottom lives/birds/score/time/help rows. */
static void draw_status(Screen *s, const Game *g, const char *title, int rows)
{
    char buf[160], hearts[40] = "", tags[72] = "";
    int i, secs = (int)((g->time_left_ms + 999) / 1000);

    if (g->mods.fog) strcat(tags, " [FOG]");
    if (g->mods.reverse) strcat(tags, " [REVERSED]");
    if (g->mods.time_s) strcat(tags, " [TIMED]");
    if (g->mods.ball_ms && g->mods.ball_ms < BALL_STEP_MS) strcat(tags, " [FAST]");
    if (settings.easy_speed) strcat(tags, " [EASY]");
    if (g->god) strcat(tags, " [NO-HIT]");
    snprintf(buf, sizeof buf, "SNOOPY'S REVENGE  -  LEVEL %d  %s%s", g->level,
             title, tags);
    scr_center(s, 0, LV_BRIGHT, buf);

    if (s->w >= 70) {
        for (i = 0; i < g->lives && i < MAX_LIVES; i++) strcat(hearts, "<3 ");
        snprintf(buf, sizeof buf, "LIVES %-9s  BIRDS %d/%d   SCORE %06ld   TIME %3d",
                 hearts, g->birds, BIRDS_TO_WIN, g->score, secs);
        if (g->keys) { i = (int)strlen(buf); snprintf(buf + i, sizeof buf - (size_t)i, "   KEY x%d", g->keys); }
        if (g->shield) strcat(buf, "   SHIELD");
    } else {
        snprintf(buf, sizeof buf, "%dUP B%d/%d S%06ld T%3d%s%s", g->lives, g->birds,
                 BIRDS_TO_WIN, g->score, secs, g->keys ? " KEY" : "",
                 g->shield ? " SH" : "");
    }
    scr_center(s, rows - 2, LV_HERO, buf);
    {
        char help[128];
        if (plat_using_pad()) {
            if (s->w >= 80)
                snprintf(help, sizeof help,
                         "D-pad/Stick move  A break  START pause  X hints  Y sfx %s  B menu",
                         sfx_enabled() ? "ON" : "OFF");
            else if (s->w >= 52)
                snprintf(help, sizeof help, "D-pad move  A brk  START pause  X hint  Y sfx  B menu");
            else
                snprintf(help, sizeof help, "D-pad  A brk  ST pause  X hint  B menu");
        } else {
            if (s->w >= 112)
                snprintf(help, sizeof help,
                         "WASD/Arrows move  SPACE break  CTRL+S save  P pause  H hints  M sfx %s  C col  ESC menu",
                         sfx_enabled() ? "ON" : "OFF");
            else if (s->w >= 88)
                snprintf(help, sizeof help,
                         "WASD/Arrows move  SPACE brk  CTRL+S save  P pause  H hints  M sfx %s  ESC",
                         sfx_enabled() ? "ON" : "OFF");
            else if (s->w >= 58)
                snprintf(help, sizeof help, "WASD/Arrows  SPACE brk  CTRL+S save  P pause  H hint");
            else
                snprintf(help, sizeof help, "WASD  SPACE brk  ^S save  P pause  H hint");
        }
        scr_center(s, rows - 1, LV_WALL, help);
    }
}

/* decorations in the spare width beside the board (wide windows only) */
static void draw_panels(Screen *s, const View *v, long tick)
{
    static const char *house[] = {
        "      ,--.   ", "     ( - >)  ", "  ___,\\__/,___",
        " /____________\\", " |  .------.  |", " |  |      |  |",
        " |__|      |__|" };
    static const char *nest[] = {
        "   \\\\  //   ", "    (o>)    ", "   __/\\__   ",
        "  ( ~~~~~~ )  ", "   `------'   " };
    int i, room = v->bx - 1, y = v->by + v->bh / 2 - 4;

    if (room < 17) return;
    scr_pen(CL_CRATE);
    for (i = 0; i < 7; i++)
        scr_art(s, y + i, (room - 16) / 2 + 1, i < 3 ? 3 : 2, house[i]);
    scr_pen(CL_HERO);
    scr_art(s, y - 1, (room - 16) / 2 + 15, 2, (tick / 12) % 2 ? "z" : "Z");
    scr_pen(CL_BIRD);
    for (i = 0; i < 5; i++)
        scr_art(s, y + 1 + i, v->bx + v->bw + 1 + (room - 16) / 2, i < 3 ? 4 : 2,
                i == 0 && (tick / 8) % 2 ? "   ////   " : nest[i]);
    scr_pen(CL_TEXT);
}

void render_game(Screen *s, const Game *g, const View *v,
                 const char *title, long tick)
{
    int i, x, y;

    scr_clear(s, s->w, s->h);
    draw_status(s, g, title, s->h);
    draw_timer_frame(s, g, v);
    draw_floor(s, v);
    draw_panels(s, v, tick);

    for (y = 0; y < LV_H; y++)                  /* laser beams first */
        for (x = 0; x < LV_W; x++)
            if (g->cell[y][x] >= C_LASER_U && g->cell[y][x] <= C_LASER_L &&
                (!game_fogged(g, x, y) || g->seen[y][x]))
                draw_beam(s, g, v, x, y, tick);

    for (y = 0; y < LV_H; y++)
        for (x = 0; x < LV_W; x++) {
            int fog = game_fogged(g, x, y);
            if (fog && !g->seen[y][x]) {        /* never seen: just mist */
                scr_pen(CL_FLOOR);
                scr_set(s, v->by + 1 + y * v->ch + v->ch / 2,
                        v->bx + 1 + x * v->cw + v->cw / 2 - (v->cw > 2 ? 0 : 1),
                        (x + y) & 1 ? '~' : ' ', 0);
                scr_pen(CL_TEXT);
                continue;
            }
            draw_ground(s, g, v, x, y, tick, fog ? 2 : 0);
            draw_cell(s, g, v, x, y, tick, fog ? 2 : 0);
        }

    if (g->mbird.on) {                          /* the bird that hops */
        int soon = g->mbird.ms > MBIRD_MS - 1200;
        if (!game_fogged(g, g->mbird.ax, g->mbird.ay))
            put(s, v, g->mbird.ax, g->mbird.ay, SP_NEST, 0, soon ? 3 : 1, 0);
        if (!game_fogged(g, g->mbird.x, g->mbird.y) && !(soon && (tick / 2) % 2))
            put(s, v, g->mbird.x, g->mbird.y, SP_MBIRD, (int)(tick / 6), LV_BRIGHT, 0);
    }
    for (i = 0; i < g->npatrol; i++) {          /* enemies on patrol */
        static const int id[4] = { SP_PLANE_U, SP_PLANE_R, SP_PLANE_D, SP_PLANE_L };
        if (!game_fogged(g, g->patrol[i].x, g->patrol[i].y))
            put(s, v, g->patrol[i].x, g->patrol[i].y, id[g->patrol[i].dir],
                (int)(tick / 3), LV_HERO, 0);
    }
    for (i = 0; i < g->nballs; i++)             /* balls */
        if (!game_fogged(g, g->ball[i].x, g->ball[i].y))
            put(s, v, g->ball[i].x, g->ball[i].y,
                g->ball[i].solid ? SP_SBALL : SP_BALL, (int)(tick / 3), LV_HERO, 0);

    for (i = 0; i < MAX_CRUMBS; i++)            /* blocks falling apart */
        if (g->crumb[i].ms > 0) {
            int id = g->crumb[i].ms > CRUMB_MS * 2 / 3 ? SP_CRUMB0 :
                     g->crumb[i].ms > CRUMB_MS / 3 ? SP_CRUMB1 : SP_CRUMB2;
            put(s, v, g->crumb[i].x, g->crumb[i].y, id, 0,
                id == SP_CRUMB2 ? 2 : LV_BRIGHT, 0);
        }

    if (g->state == GS_DEAD || g->state == GS_TIMEUP) {
        put(s, v, g->sx, g->sy, SP_BOOM, (int)(tick / 3), LV_HERO, 0);
    } else if (!(g->inv_ms > 0 && (tick / 2) % 2)) {   /* blinks when shielded */
        int id = g->pose_ms > 0
                     ? (g->face == LEFT ? SP_SNOOPY_PUSH_L : SP_SNOOPY_PUSH_R)
                     : (g->face == LEFT ? SP_SNOOPY_L : SP_SNOOPY_R);
        int py = v->by + 1 + g->sy * v->ch, px = v->bx + 1 + g->sx * v->cw;
        if (g->shield)
            sprite_draw_cl(s, py, px, v->size, id, g->sx + g->sy, LV_HERO, CL_ARROW);
        else
            sprite_draw(s, py, px, v->size, id, g->sx + g->sy, LV_HERO);
    }
}

/* ---------------------------------------------------------------- hint bar */

/* cut text into lines of at most width characters, breaking at spaces.
 * OUT start/len : where each line is   RETURN the number of lines */
static int wrap_text(const char *t, int width, int start[], int len[], int max)
{
    int n = 0, i = 0, tl = (int)strlen(t);

    while (i < tl && n < max) {
        int end;
        while (i < tl && t[i] == ' ') i++;
        if (i >= tl) break;
        end = i + width;
        if (end >= tl) {
            end = tl;
        } else {
            int brk = end;
            while (brk > i && t[brk] != ' ') brk--;
            if (brk > i) end = brk;
        }
        start[n] = i;
        len[n] = end - i;
        while (len[n] > 0 && t[start[n] + len[n] - 1] == ' ') len[n]--;
        n++;
        i = end;
    }
    return n;
}

#define BAR_LINES 6             /* text lines kept for one explanation */

void render_hints(Screen *s, const View *v, Hints *h, long tick)
{
    HintEntry none = { -1, "NOTHING NEW", "",
                       "This level only uses things you already know." };
    const HintEntry *e = h->n ? h->e : &none;
    int n = h->n ? h->n : 1;
    int start = h->offset >= 0 && h->offset < n ? h->offset : 0;
    int sp_size = v ? v->size : 0;
    int w = s->w >= 72 ? 66 : s->w >= 54 ? 52 : s->w - 2;
    int x, y0, avail = s->h - 2, gap;
    int st[HINT_MAX][BAR_LINES], ln[HINT_MAX][BAR_LINES], nl[HINT_MAX];
    int eh[HINT_MAX], tx_off[HINT_MAX];
    int i, k, shown = 0, used = 0, y;
    char buf[80];

    if (sp_size < 0) sp_size = 0;
    if (sp_size >= NSIZES) sp_size = NSIZES - 1;
    if (w < 24) w = s->w;
    if (!h->open || w < 18 || avail < 7) return;

    /* Match the board's sprite size; only shrink if not even 1 entry fits. */
    for (; sp_size >= 0; sp_size--) {
        int cw = CELL_W[sp_size], ch = CELL_H[sp_size];
        gap = sp_size >= 1 ? 1 : 0;
        used = sp_size >= 1 ? 6 : 4;            /* borders, title, footer (+ padding) */
        for (shown = 0; start + shown < n; shown++) {
            int idx = start + shown;
            int sp = e[idx].kind >= 0 ? sprite_of_cell(e[idx].kind) : -1;
            int off = (sp >= 0 && sp_size >= 1) ? cw + 2 : 0;
            int tw = w - 4 - off;
            int h_item;
            if (tw < 14) { off = 0; tw = w - 4; }
            tx_off[idx] = off;
            nl[idx] = wrap_text(e[idx].text, tw, st[idx], ln[idx], BAR_LINES);
            h_item = (sp >= 0 && sp_size >= 1 && ch > 1 + nl[idx]) ? ch : 1 + nl[idx];
            eh[idx] = h_item;
            if (used + h_item + (shown ? gap : 0) > avail) break;
            used += h_item + (shown ? gap : 0);
        }
        if (shown > 0) break;
    }
    if (shown == 0) return;                     /* no room at all */
    h->page_end = start + shown;
    x = (s->w - w) / 2;
    y0 = (s->h - used) / 2;
    if (x < 0) x = 0;
    if (y0 < 0) y0 = 0;

    scr_box(s, y0, x, w, used, LV_BRIGHT);
    scr_pen(CL_TEXT);
    y = y0 + 1;
    scr_center(s, y++, LV_HERO, "HINTS & CONTROLS");
    if (sp_size >= 1) y++;
    for (i = 0; i < shown; i++) {
        int idx = start + i;
        int sp = e[idx].kind >= 0 ? sprite_of_cell(e[idx].kind) : -1;
        int nx = x + 2 + (sp < 0 ? 0 : sp_size >= 1 ? tx_off[idx] : CELL_W[0] + 1);
        int ty = y;
        if (i && gap) y++;
        ty = y;
        if (sp >= 0) sprite_draw(s, ty, x + 2, sp_size, sp, (int)(tick / 6), LV_BRIGHT);
        scr_pen(CL_TEXT);
        scr_text(s, ty, nx, LV_HERO, e[idx].name);
        if (e[idx].tag[0] && nx + (int)strlen(e[idx].name) + (int)strlen(e[idx].tag) + 4 < x + w - 1) {
            snprintf(buf, sizeof buf, " [%s]", e[idx].tag);
            scr_text(s, ty, nx + (int)strlen(e[idx].name), 2, buf);
        }
        for (k = 0; k < nl[idx]; k++) {
            snprintf(buf, sizeof buf, "%.*s", ln[idx][k], e[idx].text + st[idx][k]);
            scr_text(s, ty + 1 + k, x + 2 + tx_off[idx], LV_BLOCK, buf);
        }
        y += eh[idx];
    }
    if (plat_using_pad()) {
        if (h->page_end < n && start > 0)
            snprintf(buf, sizeof buf, "D-pad L/R page (+%d)  A/B ok",
                     n - h->page_end);
        else if (h->page_end < n)
            snprintf(buf, sizeof buf, "+%d more: D-pad R next  A/B ok (%lds)",
                     n - h->page_end, (h->left_ms + 999) / 1000);
        else if (start > 0)
            snprintf(buf, sizeof buf, "D-pad L prev  A/B ok");
        else
            snprintf(buf, sizeof buf, "A / B continue (%lds)",
                     (h->left_ms + 999) / 1000);
    } else {
        if (h->page_end < n && start > 0)
            snprintf(buf, sizeof buf, "A/D or <-/-> page (+%d)  ENTER/ESC ok",
                     n - h->page_end);
        else if (h->page_end < n)
            snprintf(buf, sizeof buf, "+%d more: D/->/N next  ENTER/ESC ok (%lds)",
                     n - h->page_end, (h->left_ms + 999) / 1000);
        else if (start > 0)
            snprintf(buf, sizeof buf, "A/<- prev  N page 1  ENTER/ESC ok");
        else
            snprintf(buf, sizeof buf, "ENTER / SPACE continue (%lds)",
                     (h->left_ms + 999) / 1000);
    }
    scr_center(s, y0 + used - 2, 2, buf);
}

void render_banner(Screen *s, int n, const char **lines)
{
    int i, w = 0, h = n + 4, x, y;

    for (i = 0; i < n; i++)
        if ((int)strlen(lines[i]) > w) w = (int)strlen(lines[i]);
    w += 8;
    x = (s->w - w) / 2;
    y = (s->h - h) / 2;
    scr_box(s, y, x, w, h, LV_BRIGHT);
    for (i = 0; i < n; i++) scr_center(s, y + 2 + i, i == 0 ? LV_HERO : LV_BRIGHT, lines[i]);
}

/* Copy a rendered sub-screen src into dst at top-left offset (ox, oy). */
static void blit_screen(Screen *dst, const Screen *src, int ox, int oy)
{
    int y, x;

    for (y = 0; y < src->h && oy + y < dst->h; y++)
        for (x = 0; x < src->w && ox + x < dst->w; x++) {
            dst->ch[oy + y][ox + x] = src->ch[y][x];
            dst->lv[oy + y][ox + x] = src->lv[y][x];
            dst->cl[oy + y][ox + x] = src->cl[y][x];
        }
}

void render_versus(Screen *s, const Game *games, int nplayers, int my_id,
                   const char *title, long tick)
{
    static Screen sub;
    View v;
    int hw = (s->w - 1) / 2;
    int y, x, i, pos = 0;
    int secs = (int)((games[my_id].time_left_ms + 999) / 1000);
    char hdr[192], lbl[24];

    scr_clear(s, s->w, s->h);
    if (nplayers <= 2) {
        int hh = s->h - 2;
        int peer_id = my_id == 0 ? 1 : 0;
        if (hw < 44 || hh < 15) {
            scr_center(s, s->h / 2, LV_HERO, "ENLARGE WINDOW FOR 2P RACE (MIN 90x18)");
            return;
        }
        scr_clear(&sub, hw, hh);
        if (view_fit(&v, hw, hh)) render_game(&sub, &games[my_id], &v, "YOU", tick);
        blit_screen(s, &sub, 0, 2);

        snprintf(lbl, sizeof lbl, "PLAYER %d", peer_id + 1);
        scr_clear(&sub, hw, hh);
        if (view_fit(&v, hw, hh)) render_game(&sub, &games[peer_id], &v, lbl, tick);
        blit_screen(s, &sub, hw + 1, 2);

        scr_pen(CL_FRAME);
        for (y = 2; y < s->h; y++) scr_set(s, y, hw, '|', 3);
    } else {
        int hh = (s->h - 3) / 2;
        if (hw < 42 || hh < 15) {
            scr_center(s, s->h / 2, LV_HERO, "ENLARGE WINDOW FOR 3-4P RACE (MIN 86x34)");
            return;
        }
        for (i = 0; i < nplayers && i < 4; i++) {
            int ox = (i & 1) ? hw + 1 : 0;
            int oy = (i & 2) ? 2 + hh + 1 : 2;
            snprintf(lbl, sizeof lbl, i == my_id ? "P%d (YOU)" : "PLAYER %d", i + 1);
            scr_clear(&sub, hw, hh);
            if (view_fit(&v, hw, hh)) render_game(&sub, &games[i], &v, lbl, tick);
            blit_screen(s, &sub, ox, oy);
        }
        scr_pen(CL_FRAME);
        for (y = 2; y < s->h; y++) scr_set(s, y, hw, '|', 3);
        for (x = 0; x < s->w; x++) scr_set(s, 2 + hh, x, x == hw ? '+' : '-', 3);
    }
    scr_pen(CL_TEXT);
    pos += snprintf(hdr + pos, sizeof hdr - (size_t)pos, "RACE: %-12.12s |", title);
    for (i = 0; i < nplayers && i < 4; i++)
        pos += snprintf(hdr + pos, sizeof hdr - (size_t)pos,
                        i == my_id ? " P%d*:%d/4(%d)" : " P%d:%d/4(%d)",
                        i + 1, games[i].birds, games[i].lives);
    snprintf(hdr + pos, sizeof hdr - (size_t)pos, " | T:%3d", secs);
    scr_center(s, 0, LV_HERO, hdr);
}
