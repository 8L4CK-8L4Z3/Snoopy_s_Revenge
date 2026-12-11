/* editor.c - see editor.h */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "editor.h"
#include "canvas.h"
#include "crt.h"
#include "game.h"
#include "level.h"
#include "pad.h"
#include "picker.h"
#include "platform.h"
#include "render.h"
#include "session.h"
#include "share.h"
#include "solver.h"
#include "sprites.h"
#include "ui.h"

static Screen full;
static const CrtFx ed_fx = { 0, 1, 0, 1 };

typedef struct {
    LevelData ld;
    int num;            /* level file number, 0 = not saved yet      */
    int cx, cy;         /* cursor                                    */
    int brush;          /* cell kind placed by SPACE                 */
    int dirty;          /* changed since last save/load              */
    int tested;         /* test-played and won since the last change */
    char msg[64];       /* one-line feedback                         */
    long msg_until;     /* tick when it disappears                   */
} Editor;

/* ------------------------------------------------------------ the palette */

typedef struct { int kind; const char *help; } PalItem;
typedef struct { const char *name; const PalItem *items; int n; } PalGroup;

static const PalItem P_BLOCKS[] = {
    { C_EMPTY, "erase the cell" },
    { C_BREAK, "Snoopy breaks it with SPACE" },
    { C_TOUGH, "needs two hits, it cracks first" },
    { C_ARROW, "push it: it slides until it hits something" },
    { C_HARD, "indestructible wall" },
    { C_BLINK, "appears and disappears" },
    { C_CRATE, "push it one cell, once per direction" },
    { C_TRAP, "touching it costs a life" }
};
static const PalItem P_PUZZLE[] = {
    { C_PIT, "hole: nobody crosses it, a crate or arrow block fills it" },
    { C_ICE, "Snoopy slides until he hits something" },
    { C_CRUMB, "floor that falls away once Snoopy steps off" },
    { C_PLATE, "pressed by Snoopy or a crate standing on it" },
    { C_DOOR, "open only while a plate is pressed" },
    { C_IDOOR, "closed only while a plate is pressed" },
    { C_KEY, "pick it up, it opens one lock" },
    { C_LOCK, "wall that opens when you carry a key" },
    { C_TELE_A, "walk in, come out of the other A (2 per letter)" },
    { C_TELE_B, "walk in, come out of the other B (2 per letter)" },
    { C_TELE_C, "walk in, come out of the other C (2 per letter)" }
};
static const PalItem P_THREATS[] = {
    { C_BALL, "bounces diagonally over everything (max 2)" },
    { C_SBALL, "bounces off walls and blocks (max 2)" },
    { C_PATROL_H, "walks left and right, turns at obstacles (max 4)" },
    { C_PATROL_V, "walks up and down, turns at obstacles (max 4)" },
    { C_LASER_U, "warns, then fires upward until something blocks it" },
    { C_LASER_R, "warns, then fires to the right" },
    { C_LASER_D, "warns, then fires downward" },
    { C_LASER_L, "warns, then fires to the left" }
};
static const PalItem P_ITEMS[] = {
    { C_SNOOPY, "where Snoopy starts (exactly 1)" },
    { C_BIRD, "a bird to rescue (4 per level, moving ones count)" },
    { C_MBIRD, "a bird that hops to its other spot (max 1)" },
    { C_MNEST, "the other spot of the moving bird" },
    { C_CLOCK, "+20 seconds. Make it hard and risky to reach!" },
    { C_HEART, "+1 life. Make it hard and risky to reach!" },
    { C_SHIELD, "survives one hit. Make it hard and risky to reach!" }
};
static const PalGroup GROUPS[4] = {
    { "BLOCKS", P_BLOCKS, 8 }, { "PUZZLE", P_PUZZLE, 11 },
    { "THREATS", P_THREATS, 8 }, { "BIRDS & ITEMS", P_ITEMS, 7 }
};

/* the most of each kind a level may have (the rest is checked on saving) */
static int limit_of(int kind)
{
    switch (kind) {
    case C_BALL: case C_SBALL: return 2;
    case C_MBIRD: case C_MNEST: return 1;
    case C_TELE_A: case C_TELE_B: case C_TELE_C: return 2;
    default: return 999;
    }
}

/* Display a temporary status feedback message text on editor e for ~2.5s. */
static void say(Editor *e, long tick, const char *text)
{
    snprintf(e->msg, sizeof e->msg, "%s", text);
    e->msg_until = tick + 50;                   /* about 2.5 seconds */
}

/* a fresh valid level: a bird in each corner, Snoopy in the middle */
static void blank(Editor *e)
{
    memset(&e->ld, 0, sizeof e->ld);
    snprintf(e->ld.password, sizeof e->ld.password, "%s", "NEWLEVEL");
    snprintf(e->ld.title, sizeof e->ld.title, "%s", "My Level");
    e->ld.cell[0][0] = e->ld.cell[0][LV_W - 1] = C_BIRD;
    e->ld.cell[LV_H - 1][0] = e->ld.cell[LV_H - 1][LV_W - 1] = C_BIRD;
    e->ld.cell[LV_H / 2 - 1][LV_W / 2 - 1] = C_SNOOPY;
    e->num = 0;
    e->dirty = e->tested = 0;
    e->cx = LV_W / 2;
    e->cy = LV_H / 2;
}

/* RETURN how many cells on editor e's board currently hold kind. */
static int count_of(const Editor *e, int kind)
{
    int x, y, n = 0;
    for (y = 0; y < LV_H; y++)
        for (x = 0; x < LV_W; x++) n += e->ld.cell[y][x] == kind;
    return n;
}

/* ---------------------------------------------------------------- drawing */

/* draw the board, cursor, help rows and an optional banner or picker */
static void draw_ex(Editor *e, long tick, int n, const char **lines,
                    const Picker *pk, const char *pk_head, const char *pk_buf)
{
    Game g;
    View v;
    LevelData view = e->ld;
    char buf[200], why[64];
    int cols, rows, i;

    cv_begin();
    cols = cv_w();
    rows = cv_h();
    scr_clear(&full, cols - 2, rows - 2);
    view.mods.fog = 0;                          /* always show everything */
    if (view_fit(&v, full.w, full.h - 1)) {
        int px, py, r, x, y;
        game_start_level(&g, e->num ? e->num : level_count() + 1, &view, 3, 0);
        render_game(&full, &g, &v, e->ld.title, tick);
        if (!pk) {
            if (!g.mbird.on)                    /* half-placed moving bird */
                for (y = 0; y < LV_H; y++)
                    for (x = 0; x < LV_W; x++) {
                        int k = e->ld.cell[y][x];
                        if (k == C_MBIRD || k == C_MNEST)
                            sprite_draw(&full, v.by + 1 + y * v.ch, v.bx + 1 + x * v.cw,
                                        v.size, k == C_MBIRD ? SP_MBIRD : SP_NEST, 0, 4);
                    }
            for (i = 0; i < full.w; i++) {      /* replace the game's status */
                scr_set(&full, 0, i, ' ', 0);
                scr_set(&full, full.h - 2, i, ' ', 0);
                scr_set(&full, full.h - 1, i, ' ', 0);
            }
            px = v.bx + 1 + e->cx * v.cw;
            py = v.by + 1 + e->cy * v.ch;
            if ((tick / 4) % 2 == 0) {          /* blinking cursor */
                scr_pen(CL_HERO);
                for (r = 0; r < v.ch; r++) {
                    scr_set(&full, py + r, px, '[', 5);
                    scr_set(&full, py + r, px + v.cw - 1, ']', 5);
                }
                scr_pen(CL_TEXT);
            }
            if (e->num)
                snprintf(buf, sizeof buf, "LEVEL EDITOR  -  %s  (level %d)%s",
                         e->ld.title, e->num, e->dirty ? " *" : "");
            else
                snprintf(buf, sizeof buf, "LEVEL EDITOR  -  %s  (new)%s",
                         e->ld.title, e->dirty ? " *" : "");
            scr_center(&full, 0, 4, buf);

            {                                   /* brush preview matching board mode */
                int bs = sprite_of_cell(e->brush);
                int bsz = v.size >= 1 && full.h >= 20 ? 1 : 0;
                if (bs >= 0 && full.w > 64)
                    sprite_draw(&full, full.h - (bsz ? 3 : 2) - (bsz ? 0 : 1), 2, bsz, bs, 0, 5);
            }
            if (level_check(&e->ld, why, sizeof why))
                snprintf(buf, sizeof buf, "brush: %s    birds %d/4  balls %d  ok%s",
                         cell_name(e->brush), count_of(e, C_BIRD) + count_of(e, C_MBIRD),
                         count_of(e, C_BALL) + count_of(e, C_SBALL),
                         e->tested ? "  TESTED" : "");
            else
                snprintf(buf, sizeof buf, "brush: %s    (!) %s", cell_name(e->brush), why);
            scr_center(&full, full.h - 3, 3, buf);
            scr_center(&full, full.h - 2, 4, e->msg_until > tick ? e->msg :
                       plat_using_pad()
                           ? "START palette   Y modifiers   X actions menu"
                           : "P palette   M modifiers   H actions menu   0-9 quick");
            scr_center(&full, full.h - 1, 2,
                       plat_using_pad()
                           ? "D-pad move  A place  START palette  Y mods  X menu  B quit"
                           : (full.w >= 102
                                  ? "ARROWS move  SPACE place  X erase  H menu  T test  S save  E share  ESC quit"
                                  : "ARROWS  SPACE place  P palette  M mods  H menu  ESC quit"));
        }
    } else if (!pk) {
        scr_center(&full, full.h / 2, 4, "ENLARGE THE WINDOW");
    }
    if (pk) picker_draw(pk, &full, pk_head, pk_buf, tick);
    else if (n > 0) render_banner(&full, n, lines);
    crt_draw(&full, 1, 1, &ed_fx);
    cv_flip();
}

/* Draw the editor board with an optional centred banner (no picker). */
static void draw(Editor *e, long tick, int n, const char **lines)
{
    draw_ex(e, tick, n, lines, NULL, NULL, NULL);
}

static int wait_key(Editor *e, long *tick, int n, const char **lines,
                    const char *accept)
{
    int yn = accept && strchr(accept, 'y') && strchr(accept, 'n');

    if (yn) pad_yesno(1);
    for (;;) {
        int k;
        if (plat_interrupted()) exit(0);
        draw(e, (*tick)++, n, lines);
        while ((k = plat_key()) != K_NONE)
            if (accept == NULL ? (k == K_ENTER || k == ' ')
                               : (k > 0 && k < 128 && strchr(accept, tolower(k)))) {
                if (yn) pad_yesno(0);
                return k < 128 ? tolower(k) : k;   /* Y and y are the same */
            }
        plat_sleep(UI_TICK);
    }
}

/* ask for a word (keyboard or controller). RETURN 1 if validated, 0 if cancelled. */
static int prompt(Editor *e, long *tick, const char *head, char *buf, int max,
                  int spaces)
{
    Picker pk;

    picker_init(&pk, spaces, 1);
    for (;;) {
        int k;

        if (plat_interrupted()) exit(0);
        draw_ex(e, (*tick)++, 0, NULL, &pk, head, buf);
        while ((k = plat_key()) != K_NONE) {
            int r = picker_key(&pk, k, buf, max);
            if (r > 0) return buf[0] != 0;
            if (r < 0) return 0;
        }
        plat_sleep(UI_TICK);
    }
}

/* ------------------------------------------------------- palette screen */

/* choose any block from the categories. RETURN the cell kind, or -1 */
static int palette(long *tick)
{
    int grp = 0, sel = 0;

    for (;;) {
        View v;
        int k, i, cols, rows, y0, x0, list_sz, step_y, prev_sz;
        const PalGroup *gp = &GROUPS[grp];
        char buf[100];

        cv_begin();
        cols = cv_w();
        rows = cv_h();
        scr_clear(&full, cols - 2, rows - 2);
        if (!view_fit(&v, full.w, full.h - 1)) v.size = 0;
        scr_center(&full, 0, 5, "- PALETTE -");
        buf[0] = 0;
        for (i = 0; i < 4; i++) {               /* the category tabs */
            char tab[40];
            snprintf(tab, sizeof tab, "%s%d %s%s  ", i == grp ? "[" : " ", i + 1,
                     GROUPS[i].name, i == grp ? "]" : " ");
            strcat(buf, tab);
        }
        scr_center(&full, 2, 4, buf);
        y0 = full.h > 22 ? 4 : 3;
        x0 = full.w > 70 ? full.w / 2 - 34 : 2;
        list_sz = (v.size >= 1 && y0 + gp->n * 2 <= full.h - 4) ? 1 : 0;
        step_y = list_sz ? 2 : 1;
        for (i = 0; i < gp->n; i++) {
            int kind = gp->items[i].kind, sp = sprite_of_cell(kind), on = i == sel;
            int ry = y0 + i * step_y;
            if (ry + step_y - 1 >= full.h - 3) break;
            if (sp >= 0) sprite_draw(&full, ry, x0 + 3, list_sz, sp, (int)(*tick / 4), on ? 5 : 3);
            scr_text(&full, ry, x0 + 4 + CELL_W[list_sz], on ? 5 : 3, cell_name(kind));
            if (on) scr_text(&full, ry, x0, 5, (*tick / 3) % 2 ? ">>" : "> ");
        }
        {                                       /* board-matched preview box + help */
            int kind = gp->items[sel].kind, sp = sprite_of_cell(kind);
            prev_sz = v.size >= 1 ? v.size : 1;
            if (full.w >= 56 && full.h >= 16) {
                int bw = CELL_W[prev_sz] + 6, bh = CELL_H[prev_sz] + 4;
                int px = x0 + 42;
                if (px + bw > full.w - 1) px = full.w - bw - 1;
                scr_box(&full, y0, px, bw, bh, 3);
                scr_text(&full, y0, px + 2, 4, " PREVIEW ");
                if (sp >= 0)
                    sprite_draw(&full, y0 + 2, px + 3, prev_sz, sp, (int)(*tick / 4), 5);
                else
                    scr_text(&full, y0 + 2, px + 3, 2, "(empty)");
            }
            scr_center(&full, full.h - 3, 4, gp->items[sel].help);
        }
        scr_center(&full, full.h - 1, 2,
                   plat_using_pad()
                       ? "D-pad pick   L/R tab   A ok   B back"
                       : "WASD/Arrows pick   A/D or 1-4 tab   ENTER ok   ESC back");
        crt_draw(&full, 1, 1, &ed_fx);
        cv_flip();
        (*tick)++;
        if (plat_interrupted()) exit(0);
        while ((k = plat_key()) != K_NONE) {
            if (k == K_UP || k == 'w' || k == 'W') sel = (sel + gp->n - 1) % gp->n;
            else if (k == K_DOWN || k == 's' || k == 'S') sel = (sel + 1) % gp->n;
            else if (k == K_LEFT || k == 'a' || k == 'A' ||
                     k == K_RIGHT || k == 'd' || k == 'D' || k == K_TAB) {
                grp = (grp + ((k == K_LEFT || k == 'a' || k == 'A') ? 3 : 1)) % 4;
                sel = 0;
            } else if (k >= '1' && k <= '4') { grp = k - '1'; sel = 0; }
            else if (k == K_ENTER || k == ' ') return GROUPS[grp].items[sel].kind;
            else if (k == K_ESC || k == 'p' || k == 'P') return -1;
        }
        plat_sleep(UI_TICK);
    }
}

/* ------------------------------------------------------- modifiers screen */

static const int FOGS[] = { 0, 2, 3, 4, 5 };
static const int TIMES[] = { 0, 45, 60, 75, 90, 150, 180 };
static const int BALLS[] = { 0, 120, 160, 200, 320 };
static const int BLINKS[] = { 0, 800, 1200, 3000 };
static const int PATROLS[] = { 0, 250, 600 };

/* step a value through a list of allowed values */
static int step_value(int cur, const int *list, int n, int dir)
{
    int i, at = 0;
    for (i = 0; i < n; i++) if (list[i] == cur) at = i;
    return list[(at + n + dir) % n];
}

/* Interactive screen to edit per-level modifiers (fog, time, speeds, reverse) on e. */
static void modifiers(Editor *e, long *tick)
{
    int sel = 0;

    for (;;) {
        int k, cols, rows, i;
        Mods *m = &e->ld.mods;
        char line[6][60];
        const char *names[6] = { "FOG", "TIME LIMIT", "BALL SPEED", "BLINK SPEED",
                                 "PATROL SPEED", "CONTROLS" };

        snprintf(line[0], sizeof line[0], m->fog ? "see %d cells around Snoopy" : "off", m->fog);
        snprintf(line[1], sizeof line[1], m->time_s ? "%d seconds" : "normal (120)", m->time_s);
        snprintf(line[2], sizeof line[2], m->ball_ms ? "%d ms per step" : "normal (240)", m->ball_ms);
        snprintf(line[3], sizeof line[3], m->blink_ms ? "%d ms" : "normal (2000)", m->blink_ms);
        snprintf(line[4], sizeof line[4], m->patrol_ms ? "%d ms per step" : "normal (400)", m->patrol_ms);
        snprintf(line[5], sizeof line[5], "%s", m->reverse ? "REVERSED" : "normal");
        cv_begin();
        cols = cv_w();
        rows = cv_h();
        scr_clear(&full, cols - 2, rows - 2);
        scr_center(&full, 1, 5, "- LEVEL MODIFIERS -");
        for (i = 0; i < 6; i++) {
            char row[100];
            snprintf(row, sizeof row, "%-14.14s < %-26.26s >", names[i], line[i]);
            scr_text(&full, 4 + i * 2, full.w / 2 - 25, i == sel ? 5 : 3, row);
            if (i == sel) scr_text(&full, 4 + i * 2, full.w / 2 - 29, 5, ">>");
        }
        scr_center(&full, full.h - 3, 4, "these twists apply to this level only");
        scr_center(&full, full.h - 1, 2,
                   plat_using_pad()
                       ? "D-pad pick   L/R change   B back"
                       : "WASD/Arrows pick   A/D or <-/-> change   ESC back");
        crt_draw(&full, 1, 1, &ed_fx);
        cv_flip();
        (*tick)++;
        if (plat_interrupted()) exit(0);
        while ((k = plat_key()) != K_NONE) {
            int d = (k == K_RIGHT || k == 'd' || k == 'D' || k == K_ENTER || k == ' ') ? 1
                  : (k == K_LEFT || k == 'a' || k == 'A') ? -1 : 0;
            if (k == K_ESC) return;
            if (k == K_UP || k == 'w' || k == 'W') sel = (sel + 5) % 6;
            else if (k == K_DOWN || k == 's' || k == 'S') sel = (sel + 1) % 6;
            else if (d) {
                if (sel == 0) m->fog = step_value(m->fog, FOGS, 5, d);
                else if (sel == 1) m->time_s = step_value(m->time_s, TIMES, 7, d);
                else if (sel == 2) m->ball_ms = step_value(m->ball_ms, BALLS, 5, d);
                else if (sel == 3) m->blink_ms = step_value(m->blink_ms, BLINKS, 4, d);
                else if (sel == 4) m->patrol_ms = step_value(m->patrol_ms, PATROLS, 3, d);
                else m->reverse = !m->reverse;
                e->dirty = 1;
                e->tested = 0;
            }
        }
        plat_sleep(UI_TICK);
    }
}

/* --------------------------------------------------------------- editing */

/* place a block under the cursor, keeping the counts legal */
static void place(Editor *e, long tick, int kind)
{
    unsigned char *c = &e->ld.cell[e->cy][e->cx];
    int x, y;

    if (*c == kind) return;
    if ((kind == C_BIRD || kind == C_MBIRD) &&
        count_of(e, C_BIRD) + count_of(e, C_MBIRD) -
            (*c == C_BIRD || *c == C_MBIRD) >= 4) {
        say(e, tick, "ALREADY 4 BIRDS");
        return;
    }
    if (kind != C_EMPTY && kind != C_SNOOPY && kind != C_BIRD &&
        count_of(e, kind) >= limit_of(kind)) {
        char m[64];
        snprintf(m, sizeof m, "ALREADY %d OF THESE", limit_of(kind));
        say(e, tick, m);
        return;
    }
    if (kind == C_PATROL_H || kind == C_PATROL_V)
        if (count_of(e, C_PATROL_H) + count_of(e, C_PATROL_V) >= 4) {
            say(e, tick, "AT MOST 4 PATROLS");
            return;
        }
    if (kind == C_SNOOPY)                        /* only one Snoopy: move him */
        for (y = 0; y < LV_H; y++)
            for (x = 0; x < LV_W; x++)
                if (e->ld.cell[y][x] == C_SNOOPY) e->ld.cell[y][x] = 0;
    *c = (unsigned char)kind;
    e->brush = kind;
    e->dirty = 1;
    e->tested = 0;
    if (kind >= C_CLOCK && kind <= C_SHIELD)
        say(e, tick, "POWER-UP: put it where reaching it is risky!");
}

/* Validate, prompt for password and title, and save editor e's level to disk. */
static void do_save(Editor *e, long *tick)
{
    char pw[16], title[40], why[64];
    int n;

    if (!level_check(&e->ld, why, sizeof why)) { say(e, *tick, why); return; }
    snprintf(pw, sizeof pw, "%s", e->ld.password);
    snprintf(title, sizeof title, "%s", e->ld.title);
    if (!prompt(e, tick, "PASSWORD OF THIS LEVEL", pw, 15, 0)) return;
    {
        int i;
        for (i = 0; pw[i]; i++) pw[i] = (char)toupper((unsigned char)pw[i]);
    }
    n = e->num ? e->num : level_count() + 1;
    if (level_password_taken(pw, n)) { say(e, *tick, "PASSWORD ALREADY USED"); return; }
    if (!prompt(e, tick, "TITLE OF THIS LEVEL", title, 38, 1)) return;
    snprintf(e->ld.password, sizeof e->ld.password, "%s", pw);
    snprintf(e->ld.title, sizeof e->ld.title, "%s", title);
    if (level_save(n, &e->ld)) {
        char m[64];
        e->num = n;
        e->dirty = 0;
        snprintf(m, sizeof m, "SAVED AS LEVEL %d", n);
        say(e, *tick, m);
    } else {
        say(e, *tick, level_error());
    }
}

/* E: send this level to a friend - a file in shared/ and a one-line code */
static void do_share(Editor *e, long *tick)
{
    char why[64], code[SHARE_CODE_MAX], path[100], l2[120];
    char rows[8][64];
    const char *lines[14];
    int n = 0, i, len;

    if (!level_check(&e->ld, why, sizeof why)) { say(e, *tick, why); return; }
    say(e, *tick, "checking solvability...");
    draw(e, *tick, 0, NULL);
    if (!solver_solve(&e->ld, NULL, NULL, 250000, 0)) {
        const char *warn[2];
        warn[0] = "WARNING: THIS LEVEL CANNOT BE COMPLETED";
        warn[1] = plat_using_pad() ? "Share anyway?   A = yes     B = no"
                                   : "Share anyway?   Y = yes     N = no";
        if (wait_key(e, tick, 2, warn, "yn") != 'y') return;
    }
    if (!share_encode(&e->ld, code, sizeof code) ||
        !share_export(&e->ld, path, sizeof path)) {
        say(e, *tick, "CANNOT WRITE THE shared/ FOLDER");
        return;
    }
    share_copy(code);                           /* clipboard, where the terminal allows it */
    snprintf(l2, sizeof l2, "file: %s", path);
    lines[n++] = "LEVEL READY TO SHARE";
    lines[n++] = l2;
    lines[n++] = "Send that file, or send this code:";
    len = (int)strlen(code);
    for (i = 0; i < len && n < 11; i += 56) {
        snprintf(rows[(n - 3)], sizeof rows[0], "%.56s", code + i);
        lines[n] = rows[n - 3];
        n++;
    }
    lines[n++] = "(copied to the clipboard if the terminal allows it)";
    lines[n++] = plat_using_pad()
                     ? "Your friend: PLAY > IMPORT LEVEL   A close"
                     : "Your friend: PLAY > IMPORT LEVEL   ENTER close";
    wait_key(e, tick, n, lines, NULL);
}

/* Prompt for a level number and load it into editor e. */
static void do_load(Editor *e, long *tick)
{
    char buf[8] = "";
    int n;
    LevelData ld;

    if (!prompt(e, tick, "LOAD LEVEL NUMBER", buf, 3, 0)) return;
    n = atoi(buf);
    if (n >= 1 && level_load(n, &ld)) {
        e->ld = ld;
        e->num = n;
        e->dirty = e->tested = 0;
    } else {
        say(e, *tick, "NO SUCH LEVEL");
    }
}

/* Prompt for an SNP1- code or shared/ filename and import it into editor e. */
static void do_import_code(Editor *e, long *tick)
{
    char buf[SHARE_CODE_MAX] = "", shown[64], why[64];
    const char *lines[4];
    LevelData ld;

    for (;;) {
        int k, len = (int)strlen(buf);
        if (plat_interrupted()) exit(0);
        if (len > 44) snprintf(shown, sizeof shown, "> ...%s%s", buf + len - 41,
                               (*tick / 6) % 2 ? " " : "_");
        else snprintf(shown, sizeof shown, "> %s%s", buf, (*tick / 6) % 2 ? " " : "_");
        lines[0] = "IMPORT LEVEL CODE INTO EDITOR";
        lines[1] = "paste a SNP1- code or shared/ file name";
        lines[2] = shown;
        lines[3] = plat_using_pad() ? "A ok    B cancel" : "ENTER ok    ESC cancel";
        draw(e, (*tick)++, 4, lines);
        {
            int k_next = K_NONE;
            while ((k = (k_next != K_NONE ? k_next : plat_key())) != K_NONE) {
                k_next = K_NONE;
                if (k == K_ENTER) {
                    /* ignore embedded newlines inside a multi-line paste burst */
                    k_next = plat_key();
                    if (k_next != K_NONE) continue;
                    goto done_in;
                }
                if (k == K_ESC) return;
                if (k == K_BACK && len > 0) buf[--len] = 0;
                else if (k > 32 && k < 127 && len < (int)sizeof buf - 1) {
                    buf[len++] = (char)k;
                    buf[len] = 0;
                }
            }
        }
        plat_sleep(UI_TICK);
    }
done_in:
    if (!buf[0]) return;
    if (share_import(buf, &ld, why, sizeof why)) {
        e->ld = ld;
        e->num = 0;
        e->dirty = 1;
        e->tested = 0;
        say(e, *tick, "IMPORTED - EDIT AND SAVE");
    } else {
        say(e, *tick, why);
    }
}

/* RETURN 1 if it is fine to throw the current work away */
static int may_discard(Editor *e, long *tick)
{
    const char *lines[2];
    lines[0] = "UNSAVED CHANGES - DISCARD?";
    lines[1] = plat_using_pad() ? "A = yes     B = no" : "Y = yes     N = no";

    if (!e->dirty) return 1;
    return wait_key(e, tick, 2, lines, "yn") == 'y';
}

/* Run test-play on the editor's current level and report result. */
static void do_test(Editor *e, long tick)
{
    char why[64];

    if (!level_check(&e->ld, why, sizeof why)) {
        say(e, tick, why);
    } else if (session_test(e->num ? e->num : level_count() + 1, &e->ld)) {
        e->tested = 1;
        say(e, tick, "YOU WON IT - LEVEL IS WINNABLE");
    } else {
        say(e, tick, "NOT WON (try again or change it)");
    }
    crt_reset();
}

/* Pad-friendly editor actions menu (H on keyboard, X/BACK on controller)
 * so every level-creation feature can be used with a controller alone. */
static void editor_menu(Editor *e, long *tick, int *done)
{
    static const char *const ITEMS_KB[12] = {
        "RESUME EDITING",
        "BLOCK PALETTE (P)",
        "ERASE CELL (X)",
        "LEVEL MODIFIERS (M)",
        "TEST PLAY (T)",
        "SAVE LEVEL (S)",
        "SHARE LEVEL (E)",
        "IMPORT CODE (I)",
        "LOAD LEVEL (L)",
        "NEW BLANK LEVEL (N)",
        "COLOUR THEME (C)",
        "QUIT EDITOR (ESC)"
    };
    static const char *const ITEMS_PAD[12] = {
        "RESUME EDITING",
        "BLOCK PALETTE (START)",
        "ERASE CELL",
        "LEVEL MODIFIERS (Y)",
        "TEST PLAY",
        "SAVE LEVEL",
        "SHARE LEVEL",
        "IMPORT CODE",
        "LOAD LEVEL",
        "NEW BLANK LEVEL",
        "COLOUR THEME",
        "QUIT EDITOR (B)"
    };
    int sel = 0;

    for (;;) {
        const char *const *items = plat_using_pad() ? ITEMS_PAD : ITEMS_KB;
        char rows[12][44];
        const char *lines[14];
        int i, k, n = 0;

        if (plat_interrupted()) { *done = 1; return; }
        lines[n++] = "- EDITOR MENU -";
        for (i = 0; i < 12; i++) {
            snprintf(rows[i], sizeof rows[i], "%s %-28s", i == sel ? ">>" : "  ", items[i]);
            lines[n++] = rows[i];
        }
        lines[n++] = plat_using_pad()
                         ? "D-pad pick  A ok  B close"
                         : "WASD/Arrows pick  ENTER ok  ESC close";
        draw(e, (*tick)++, n, lines);
        while ((k = plat_key()) != K_NONE) {
            if (k == K_ESC || k == 'h' || k == 'H') return;
            if (k == K_UP || k == 'w' || k == 'W') sel = (sel + 11) % 12;
            else if (k == K_DOWN || k == 's' || k == 'S') sel = (sel + 1) % 12;
            else if (k == K_ENTER || k == ' ') {
                switch (sel) {
                case 0: return;
                case 1: {
                    int kind = palette(tick);
                    if (kind >= 0) place(e, *tick, kind);
                    return;
                }
                case 2: place(e, *tick, C_EMPTY); return;
                case 3: modifiers(e, tick); return;
                case 4: do_test(e, *tick); return;
                case 5: do_save(e, tick); return;
                case 6: do_share(e, tick); return;
                case 7: if (may_discard(e, tick)) do_import_code(e, tick); return;
                case 8: if (may_discard(e, tick)) do_load(e, tick); return;
                case 9: if (may_discard(e, tick)) blank(e); return;
                case 10: crt_next_phosphor(); break;
                default: if (may_discard(e, tick)) *done = 1; return;
                }
            }
        }
        plat_sleep(UI_TICK);
    }
}

void editor_run(void)
{
    Editor e;
    long tick = 0;
    int done = 0;

    memset(&e, 0, sizeof e);
    blank(&e);
    e.brush = C_HARD;
    ui_zoom(1);
    crt_reset();
    while (!done) {
        int k;

        if (plat_interrupted()) break;
        draw(&e, tick++, 0, NULL);
        while ((k = plat_key()) != K_NONE) {
            if (k == K_UP && e.cy > 0) e.cy--;
            else if (k == K_DOWN && e.cy < LV_H - 1) e.cy++;
            else if (k == K_LEFT && e.cx > 0) e.cx--;
            else if (k == K_RIGHT && e.cx < LV_W - 1) e.cx++;
            else if (k >= '0' && k <= '9') place(&e, tick, k - '0');
            else if (k == ' ' || k == K_ENTER) place(&e, tick, e.brush);
            else if (k == 'x' || k == 'X' || k == K_BACK) place(&e, tick, C_EMPTY);
            else if (k == 'h' || k == 'H') editor_menu(&e, &tick, &done);
            else if (k == 'p' || k == 'P' || k == K_TAB) {
                int kind = palette(&tick);
                if (kind >= 0) place(&e, tick, kind);
            } else if (k == 'm' || k == 'M') modifiers(&e, &tick);
            else if (k == 'c' || k == 'C') crt_next_phosphor();
            else if (k == 't' || k == 'T') do_test(&e, tick);
            else if (k == 's' || k == 'S') do_save(&e, &tick);
            else if (k == 'e' || k == 'E') do_share(&e, &tick);
            else if (k == 'i' || k == 'I') { if (may_discard(&e, &tick)) do_import_code(&e, &tick); }
            else if (k == 'l' || k == 'L') { if (may_discard(&e, &tick)) do_load(&e, &tick); }
            else if (k == 'n' || k == 'N') { if (may_discard(&e, &tick)) blank(&e); }
            else if (k == K_ESC) { if (may_discard(&e, &tick)) done = 1; }
        }
        plat_sleep(UI_TICK);
    }
    ui_zoom(-1);
}
