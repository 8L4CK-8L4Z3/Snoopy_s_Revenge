/* menu.c - see menu.h */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "menu.h"
#include "hints.h"
#include "level.h"
#include "net.h"
#include "picker.h"
#include "platform.h"
#include "editor.h"
#include "intro.h"
#include "room.h"
#include "settings.h"
#include "sfx.h"
#include "share.h"
#include "save.h"
#include "scores.h"
#include "session.h"
#include "sprites.h"
#include "ui.h"

#define NORMAL 2
#define BRIGHT 4
#define HERO 5

/* Shorthand returning the 54x16 monitor Screen. */
static Screen *scr(void) { return ui_mon(); }

/* The word SNOOPY in big letters, built from 6 glyphs of 4 rows each */
static void draw_logo(int top)
{
    static const char *glyph[6][4] = {
        { " ___ ", "/ __|", "\\__ \\", "|___/" },
        { " _  _ ", "| \\| |", "| .` |", "|_|\\_|" },
        { "  ___  ", " / _ \\ ", "| (_) |", " \\___/ " },
        { "  ___  ", " / _ \\ ", "| (_) |", " \\___/ " },
        { " ___ ", "| _ \\", "|  _/", "|_|  " },
        { "__   __", "\\ \\ / /", " \\ V / ", "  |_|  " }
    };
    int row, g, x;

    scr_pen(CL_BIRD);
    for (row = 0; row < 4; row++) {
        x = (MON_W - 37) / 2;
        for (g = 0; g < 6; g++) {
            scr_text(scr(), top + row, x, HERO, glyph[g][row]);
            x += (int)strlen(glyph[g][row]);
        }
    }
    scr_pen(CL_TEXT);
}

/* a box with a message; waits for ENTER */
static void notice(const char *l1, const char *l2)
{
    for (;;) {
        int t, k;
        scr_clear(scr(), MON_W, MON_H);
        scr_center(scr(), 6, HERO, l1);
        scr_center(scr(), 8, NORMAL, l2);
        scr_center(scr(), 12, NORMAL, plat_using_pad() ? "press A" : "press ENTER");
        ui_present();
        for (t = 0; t < UI_TICK; t += UI_STEP) {
            k = ui_key();
            if (k == K_ENTER || k == K_ESC || k == ' ') return;
            if (plat_interrupted()) return;
            plat_sleep(UI_STEP);
        }
    }
}

/* ask for a word on the monitor (keyboard or controller).
 * RETURN 1 if validated, 0 if cancelled. */
static int ask_ex(const char *head, char *buf, int max, int spaces)
{
    long tick = 0;
    Picker pk;

    buf[0] = 0;
    picker_init(&pk, spaces, 0);
    for (;;) {
        int t, k;

        scr_clear(scr(), MON_W, MON_H);
        picker_draw(&pk, scr(), head, buf, tick++);
        ui_present();
        for (t = 0; t < UI_TICK; t += UI_STEP) {
            k = ui_key();
            if (plat_interrupted()) return 0;
            if (k != K_NONE) {
                int r = picker_key(&pk, k, buf, max);
                if (r != 0) return r > 0;
            }
            plat_sleep(UI_STEP);
        }
    }
}

/* Prompt for a single word without spaces into buf (up to max chars). RETURN 1 if accepted. */
static int ask(const char *head, char *buf, int max)
{
    return ask_ex(head, buf, max, 0);
}

/* the rules in two pages: text, then what each block does */
static void show_rules(void)
{
    typedef struct { int sprite; const char *a, *b; } Leg;
    static const Leg p2[8] = {
        { SP_BREAK, "BREAKABLE", "face it, press SPACE" },
        { SP_PUSH, "CRATE", "push: once per way" },
        { SP_ARROW, "ARROW BLOCK", "slides far away" },
        { SP_HARD, "WALL", "cannot be moved" },
        { SP_TRAP, "TRAP", "deadly to touch!" },
        { SP_BLINK_ON, "BLINKING", "comes and goes" },
        { SP_BALL, "BALL", "bounces: avoid it" },
        { SP_BIRD, "BIRD", "rescue all four" }
    };
    static const Leg p3[8] = {
        { SP_TOUGH, "TOUGH BLOCK", "break it twice" },
        { SP_KEY, "KEY", "opens one lock" },
        { SP_LOCK, "LOCK", "needs a key" },
        { SP_PLATE, "PLATE + DOOR", "stand/push on it" },
        { SP_ICE, "ICE", "you slide, no steer" },
        { SP_CRUMBF, "THIN FLOOR", "becomes a pit" },
        { SP_PIT, "PIT", "fill with a block" },
        { SP_TELE_A, "TELEPORTER", "pairs A, B, C" }
    };
    static const Leg p4[8] = {
        { SP_SBALL, "IRON BALL", "bounces off blocks" },
        { SP_PLANE_R, "RED BARON", "patrols a line" },
        { SP_LASER_R, "LASER", "dodge when it fires" },
        { SP_MBIRD, "WILD BIRD", "hops to its nest" },
        { SP_CLOCK, "CLOCK", "+20 seconds" },
        { SP_HEART, "HEART", "+1 life (max 5)" },
        { SP_SHIELD, "SHIELD", "absorbs one hit" },
        { SP_PIT, "FOG/TAGS", "set per level" }
    };
    int page = 0;

    for (;;) {
        int t, k, i;

        scr_clear(scr(), MON_W, MON_H);
        if (page == 0) {
            scr_center(scr(), 0, HERO, "- RULES  1/4 -");
            scr_text(scr(), 2, 2, NORMAL, "Rescue the 4 birds in the corners of each");
            scr_text(scr(), 3, 2, NORMAL, "level before time runs out. The frame");
            scr_text(scr(), 4, 2, NORMAL, "around the board is the clock.");
            scr_text(scr(), 6, 2, NORMAL, "Balls bounce around: if one touches you,");
            scr_text(scr(), 7, 2, NORMAL, "you lose a life. You have 3 lives.");
            scr_text(scr(), 8, 2, NORMAL, "Score = seconds left x 100, per level.");
            if (plat_using_pad()) {
                scr_text(scr(), 10, 2, BRIGHT, "D-pad/Stick walk  A break/ok   B back/menu");
                scr_text(scr(), 11, 2, BRIGHT, "X/BACK hints      Y sound      START pause");
            } else {
                scr_text(scr(), 10, 2, BRIGHT, "WASD/Arrows walk  SPACE break");
                scr_text(scr(), 11, 2, BRIGHT, "H hints (N pg)    M sound      C colour");
                scr_text(scr(), 12, 2, BRIGHT, "CTRL+S save       P pause      ESC menu");
            }
        } else {
            const Leg *l = page == 1 ? p2 : page == 2 ? p3 : p4;
            char title[48];

            snprintf(title, sizeof title, "- %s  %d/4 -",
                     page == 1 ? "THE BLOCKS" : page == 2 ? "PUZZLE BLOCKS" : "THREATS & ITEMS",
                     page + 1);
            scr_center(scr(), 0, HERO, title);
            for (i = 0; i < 8; i++) {
                int x = i < 4 ? 2 : 28, y = 2 + (i % 4) * 3;
                if (page == 3 && i == 7) {
                    scr_text(scr(), y, x, HERO, "FOG: short sight");
                    scr_text(scr(), y + 1, x, NORMAL, "[REVERSED] [TIMED]");
                    continue;
                }
                sprite_draw(scr(), y, x, 1, l[i].sprite, 0, BRIGHT);
                scr_text(scr(), y, x + 6, HERO, l[i].a);
                scr_text(scr(), y + 1, x + 6, NORMAL,
                         (page == 1 && i == 0 && plat_using_pad()) ? "face it, press A" : l[i].b);
            }
        }
        scr_center(scr(), 15, NORMAL,
                   plat_using_pad() ? "D-pad L/R page    B back"
                                    : "A/D or <-/-> page    ESC back");
        ui_present();
        for (t = 0; t < UI_TICK; t += UI_STEP) {
            k = ui_key();
            if (k == K_ESC || plat_interrupted()) return;
            if (k == K_RIGHT || k == 'd' || k == 'D' || k == K_ENTER) page = (page + 1) % 4;
            if (k == K_LEFT || k == 'a' || k == 'A') page = (page + 3) % 4;
            plat_sleep(UI_STEP);
        }
    }
}

/* Display the top-10 high score table and Endless Mode record on the monitor. */
static void show_scores(void)
{
    ScoreEntry table[MAX_SCORES];
    int n = scores_load(table), bw = 0;
    long bs = 0;

    scores_endless_load(&bw, &bs);
    for (;;) {
        int t, k, i;
        char line[48];

        scr_clear(scr(), MON_W, MON_H);
        scr_center(scr(), 1, HERO, "- BEST SCORES -");
        if (n == 0) scr_center(scr(), 7, NORMAL, "nobody has played yet");
        for (i = 0; i < n; i++) {
            snprintf(line, sizeof line, "%2d. %-11.11s %8ld", i + 1,
                     table[i].name, table[i].score);
            scr_text(scr(), 3 + i, 14, i == 0 ? HERO : NORMAL, line);
        }
        if (bw > 0) {
            snprintf(line, sizeof line, "ENDLESS BEST: WAVE %d  (%ld)", bw, bs);
            scr_center(scr(), 13, BRIGHT, line);
        }
        scr_center(scr(), 15, NORMAL, plat_using_pad() ? "press A or B" : "press ENTER or ESC");
        ui_present();
        for (t = 0; t < UI_TICK; t += UI_STEP) {
            k = ui_key();
            if (k == K_ESC || k == K_ENTER || plat_interrupted()) return;
            plat_sleep(UI_STEP);
        }
    }
}

/* Display paged per-level fastest clear times on the monitor. */
static void show_best_times(void)
{
    int total = level_count(), page = 0;
    int pages = total > 0 ? (total + 7) / 8 : 1;

    for (;;) {
        int t, k, i, start = page * 8;
        char head[48], line[48];

        scr_clear(scr(), MON_W, MON_H);
        snprintf(head, sizeof head, "- BEST TIMES  %d/%d -", page + 1, pages);
        scr_center(scr(), 1, HERO, head);
        if (total == 0) scr_center(scr(), 7, NORMAL, "no levels found");
        for (i = 0; i < 8 && start + i < total; i++) {
            int lv = start + i + 1;
            long ms = scores_best_time(lv);
            if (ms > 0)
                snprintf(line, sizeof line, "LEVEL %2d      %4ld.%lds", lv, ms / 1000, (ms % 1000) / 100);
            else
                snprintf(line, sizeof line, "LEVEL %2d         --.-s", lv);
            scr_text(scr(), 3 + i, 15, ms > 0 ? HERO : NORMAL, line);
        }
        scr_center(scr(), 15, NORMAL,
                   pages > 1 ? (plat_using_pad() ? "D-pad L/R page    B back"
                                                 : "A/D or <-/-> page    ESC back")
                             : (plat_using_pad() ? "press A or B" : "press ENTER or ESC"));
        ui_present();
        for (t = 0; t < UI_TICK; t += UI_STEP) {
            k = ui_key();
            if (k == K_ESC || k == K_ENTER || plat_interrupted()) return;
            if (k == K_RIGHT || k == 'd' || k == 'D') page = (page + 1) % pages;
            if (k == K_LEFT || k == 'a' || k == 'A') page = (page + pages - 1) % pages;
            plat_sleep(UI_STEP);
        }
    }
}

/* options: colour theme, display, sound, difficulty, auto-hints, reset hints */
static void show_settings(void)
{
    int sel = 0, reset_flash = 0;

    for (;;) {
        int t, k, i;
        char line[48];
        const char *label[6] = { "COLOUR", "DISPLAY", "SOUND", "DIFFICULTY",
                                 "HINTS", "RESET HINTS" };
        const char *value[6];

        value[0] = crt_theme_name(crt_get_theme());
        value[1] = settings.windowed ? "WINDOWED" : "FULL SCREEN";
        value[2] = settings.sound ? "ON" : "OFF";
        value[3] = settings.easy_speed ? "EASY (SLOWER)" : "NORMAL";
        value[4] = settings.show_hints ? "ON (POP-UP)" : "OFF";
        value[5] = reset_flash > 0 ? "RESET!" : (plat_using_pad() ? "PRESS A" : "PRESS ENTER");
        if (reset_flash > 0) reset_flash--;
        scr_clear(scr(), MON_W, MON_H);
        scr_center(scr(), 0, HERO, "- SETTINGS -");
        for (i = 0; i < 6; i++) {
            snprintf(line, sizeof line, "%-11s< %-15s >", label[i], value[i]);
            scr_text(scr(), 2 + i * 2, 7, i == sel ? HERO : NORMAL, line);
            if (i == sel) scr_text(scr(), 2 + i * 2, 4, BRIGHT, ">>");
        }
        scr_center(scr(), 14, NORMAL, sel == 0 ? "the colour of the screen" :
                   sel == 1 ? (settings.windowed ? "play small, inside this monitor" :
                                                   "zoom in and play on the whole terminal") :
                   sel == 2 ? (sfx_available() ? "simple sound effects, no music" :
                                                 "no sound player or no sounds/ folder found") :
                   sel == 3 ? "slower balls, patrols & blinks on speed levels" :
                   sel == 4 ? "show new-block pop-up at level start" :
                   "clear remembered hints so tutorials show again");
        scr_center(scr(), 15, NORMAL,
                   plat_using_pad() ? "D-pad move & change   B back"
                                    : "WASD/Arrows move & change   ESC back");
        ui_present();
        for (t = 0; t < UI_TICK; t += UI_STEP) {
            k = ui_key();
            if (k == K_ESC || plat_interrupted()) { settings_save(); return; }
            if (k == K_UP || k == 'w' || k == 'W') { sel = (sel + 5) % 6; sfx_play(SFX_TICK); break; }
            else if (k == K_DOWN || k == 's' || k == 'S') { sel = (sel + 1) % 6; sfx_play(SFX_TICK); break; }
            else if (k == K_LEFT || k == 'a' || k == 'A' ||
                     k == K_RIGHT || k == 'd' || k == 'D' || k == K_ENTER || k == ' ') {
                int dir = (k == K_LEFT || k == 'a' || k == 'A') ? 5 : 1;
                if (sel == 0) {
                    crt_set_theme((crt_get_theme() + dir) % 6);
                    settings.theme = crt_get_theme();
                } else if (sel == 1) {
                    settings.windowed = !settings.windowed;
                } else if (sel == 2) {
                    settings.sound = !settings.sound;
                    sfx_set_enabled(settings.sound);
                    sfx_play(SFX_SELECT);           /* a sample, when it was switched on */
                } else if (sel == 3) {
                    settings.easy_speed = !settings.easy_speed;
                    sfx_play(SFX_SELECT);
                } else if (sel == 4) {
                    settings.show_hints = !settings.show_hints;
                    sfx_play(SFX_SELECT);
                } else if (k == K_ENTER || k == ' ') {
                    hints_seen_reset();
                    reset_flash = 20;
                    sfx_play(SFX_SELECT);
                }
                settings_save();
                break;
            }
            plat_sleep(UI_STEP);
        }
    }
}

/* Prompt for a save filename and resume it if valid. */
static void do_load(void)
{
    char name[32];
    Game g;

    if (!ask("LOAD GAME - FILE NAME", name, 20) || !name[0]) return;
    if (load_game(&g, name)) session_resume(&g);
    else notice("CANNOT LOAD", save_error());
}

static int pick(const char *head, const char *const *items,
                const char *const *hints, int n, int top, int *sel, long *tick);

/* ask the player to pick Normal or Easy difficulty before starting */
static int choose_difficulty(long *tick)
{
    static const char *const items[2] = { "NORMAL SPEED", "EASY (SLOWER)" };
    static const char *const hints[2] = {
        "classic speed for balls, Red Barons & blinks",
        "40% slower threats for speed levels" };
    int sel = settings.easy_speed ? 1 : 0;
    int c = pick("- CHOOSE DIFFICULTY -", items, hints, 2, 0, &sel, tick);

    if (plat_interrupted() || c < 0) return 0;
    settings.easy_speed = (c == 1);
    settings_save();
    return 1;
}

/* Case-insensitive string equality check. RETURN 1 if a and b match. */
static int same_ci(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b)) return 0;
    return *a == *b;
}

/* Runtime-only Debug Menu (cheats, Endless unlock, ending preview, level jump). */
static void debug_menu(long *tick)
{
    int sel = 0;

    for (;;) {
        char l0[24], l1[24], l2[24];
        const char *items[6];
        static const char *const hints[6] = {
            "invincibility: ignore balls, traps, lasers & time",
            "press K in-game (or Pause) to win the level",
            "unlock or lock Endless Mode in the Play menu",
            "win the base game and play the ending",
            "preview the base game winner animation",
            "start at any base level with cheats active" };
        int c;

        snprintf(l0, sizeof l0, "NO-HIT MODE: %s", session_debug_god() ? "ON" : "OFF");
        snprintf(l1, sizeof l1, "WIN KEY K: %s", session_debug_win_key() ? "ON" : "OFF");
        snprintf(l2, sizeof l2, "ENDLESS: %s", settings.endless_unlocked ? "UNLOCKED" : "LOCKED");
        items[0] = l0;
        items[1] = l1;
        items[2] = l2;
        items[3] = "WIN BASE GAME";
        items[4] = "WINNER ANIMATION";
        items[5] = "JUMP TO LEVEL";

        c = pick("- DEBUG MENU -", items, hints, 6, 0, &sel, tick);
        if (plat_interrupted() || c < 0) return;
        switch (c) {
        case 0: session_debug_set_god(!session_debug_god()); break;
        case 1: session_debug_set_win_key(!session_debug_win_key()); break;
        case 2:
            settings.endless_unlocked = !settings.endless_unlocked;
            settings_save();
            break;
        case 3: session_win_base_game(); break;
        case 4: intro_win(); break;
        default: {
            char b[8];
            int lv;
            if (ask("JUMP TO LEVEL NUMBER", b, 3) && b[0]) {
                lv = atoi(b);
                if (lv >= 1 && lv <= level_count()) session_new(lv);
                else notice("NO SUCH LEVEL", "check level number");
            }
            break;
        }
        }
    }
}

/* Prompt for a level password (or debug secret) and launch the matching level/menu. */
static void do_password(long *tick)
{
    char pw[20];
    int n;

    if (!ask_ex("ENTER A LEVEL PASSWORD", pw, 15, 1) || !pw[0]) return;
    if (same_ci(pw, "HAKUNA MATATA")) {
        session_debug_unlock();
        debug_menu(tick);
        return;
    }
    n = level_find_password(pw);
    if (n > 0) {
        if (choose_difficulty(tick)) session_new(n);
    } else {
        notice("UNKNOWN PASSWORD", "check the spelling");
    }
}

/* One page of the menu: a list of entries on the monitor.
 * IN head  : text under the logo      items : the entries (n of them)
 *    hints : one-line description of each entry (or NULL)
 *    top   : 1 for the main page (q quits), 0 for a group (ESC/q go back)
 * IN/OUT sel : highlighted entry, kept between calls   tick : animation clock
 * RETURN the chosen entry 0..n-1, or -1 for "back" on a group page. */
static int pick(const char *head, const char *const *items,
                const char *const *hints, int n, int top, int *sel, long *tick)
{
    int gap = n <= 4 ? 2 : 1;

    for (;;) {
        int t, k, i;

        scr_clear(scr(), MON_W, MON_H);
        draw_logo(0);
        scr_center(scr(), 4, NORMAL, head);
        for (i = 0; i < n; i++) {
            char line[40];
            int y = 6 + i * gap, on = i == *sel;
            snprintf(line, sizeof line, "%d  %s", i + 1, items[i]);
            scr_text(scr(), y, 18, on ? HERO : NORMAL, line);
            if (on) {
                scr_text(scr(), y, (*tick / 4) % 2 ? 13 : 14, BRIGHT, ">>");
                scr_text(scr(), y, (*tick / 4) % 2 ? 37 : 36, BRIGHT, "<<");
            }
        }
        if (hints) scr_center(scr(), 14, NORMAL, hints[*sel]);
        scr_center(scr(), 15, 1,
                   plat_using_pad()
                       ? (top ? "D-pad + A select"
                              : "D-pad + A select                  B back")
                       : (top ? "WASD/Arrows + ENTER   C col   Q quit"
                              : "WASD/Arrows + ENTER           ESC back"));
        ui_present();
        (*tick)++;
        for (t = 0; t < UI_TICK; t += UI_STEP) {
            k = ui_key();
            if (plat_interrupted()) return top ? n - 1 : -1;
            if (k == K_UP || k == 'w' || k == 'W') { *sel = (*sel + n - 1) % n; sfx_play(SFX_TICK); break; }
            else if (k == K_DOWN || k == 's' || k == 'S') { *sel = (*sel + 1) % n; sfx_play(SFX_TICK); break; }
            else if (k >= '1' && k < '1' + n) { sfx_play(SFX_SELECT); return k - '1'; }
            else if (k == K_ENTER || k == ' ') { sfx_play(SFX_SELECT); return *sel; }
            else if (k == 'q' || k == 'Q') return top ? n - 1 : -1;
            else if (k == K_ESC && !top) return -1;
            else if (k == 'c' || k == 'C') {
                crt_next_phosphor();
                settings.theme = crt_get_theme();
                settings_save();
                break;
            }
            plat_sleep(UI_STEP);
        }
    }
}

/* ask for a long text on the monitor, such as a level code (200+ characters
 * pasted at once). Shows the end of what was typed and how long it is.
 * RETURN 1 if validated, 0 if cancelled. */
static int ask_long(const char *head, const char *help, char *buf, int max)
{
    long tick = 0;

    buf[0] = 0;
    for (;;) {
        int t, k, len = (int)strlen(buf);
        char line[64];

        if (len > 44) snprintf(line, sizeof line, "> ...%s%s", buf + len - 41,
                               (tick / 6) % 2 ? " " : "_");
        else snprintf(line, sizeof line, "> %s%s", buf, (tick / 6) % 2 ? " " : "_");
        tick++;
        scr_clear(scr(), MON_W, MON_H);
        scr_center(scr(), 4, HERO, head);
        scr_center(scr(), 6, NORMAL, help);
        scr_text(scr(), 8, 2, BRIGHT, line);
        snprintf(line, sizeof line, "%d characters", len);
        scr_center(scr(), 10, NORMAL, line);
        scr_center(scr(), 13, NORMAL,
                   plat_using_pad() ? "A ok     B cancel" : "ENTER ok     ESC cancel");
        ui_present();
        for (t = 0; t < UI_TICK; t += UI_STEP) {
            int k_next = K_NONE;
            while ((k = (k_next != K_NONE ? k_next : ui_key())) != K_NONE) {
                k_next = K_NONE;
                if (k == K_ENTER) {
                    /* ignore embedded newlines inside a multi-line paste burst */
                    k_next = ui_key();
                    if (k_next != K_NONE) continue;
                    return 1;
                }
                if (k == K_ESC) return 0;
                if (k == K_BACK && len > 0) buf[--len] = 0;
                else if (k > 32 && k < 127 && len < max) {
                    buf[len++] = (char)k;
                    buf[len] = 0;
                }
            }
            if (plat_interrupted()) return 0;
            plat_sleep(UI_STEP);
        }
    }
}

/* If name points to a file (as typed or in shared/) containing an SNPK1- code,
 * read the file contents into out (size bytes). RETURN 1 if it is a pack file. */
static int try_read_pack_file(const char *name, char *out, size_t size)
{
    static const char *const FORMS[] = { "%s", "shared/%s", "shared/%s.txt", "%s.txt" };
    char path[160];
    size_t i;

    if (strlen(name) > 100) return 0;
    for (i = 0; i < sizeof FORMS / sizeof FORMS[0]; i++) {
        FILE *f;
        size_t n;
        const char *p;
        snprintf(path, sizeof path, FORMS[i], name);
        f = fopen(path, "r");
        if (!f) continue;
        n = fread(out, 1, size - 1, f);
        fclose(f);
        out[n] = 0;
        p = out;
        while (*p && isspace((unsigned char)*p)) p++;
        if (strncmp(p, SHARE_PACK_PREFIX, strlen(SHARE_PACK_PREFIX)) == 0)
            return 1;
    }
    return 0;
}

/* PLAY > IMPORT LEVEL: a level or pack sent by a friend, as a code or a file */
static void do_import(long *tick)
{
    static const char *const items[2] = { "PLAY IT NOW", "ADD TO THE GAME" };
    static const char *const hints[2] = { "one try, nothing is saved",
                                          "it becomes the last level of the game" };
    char text[SHARE_PACK_MAX], file_buf[SHARE_PACK_MAX], why[80], head[64];
    LevelData ld;
    int sel = 0;
    const char *p;

    if (!ask_long("- IMPORT LEVEL OR PACK -",
                  "paste a code (SNP1-/SNPK1-) or file name",
                  text, (int)sizeof text - 1) || !text[0])
        return;
    p = text;
    while (*p && isspace((unsigned char)*p)) p++;
    if (strncmp(p, SHARE_PACK_PREFIX, strlen(SHARE_PACK_PREFIX)) != 0 &&
        try_read_pack_file(p, file_buf, sizeof file_buf))
        p = file_buf;
    if (strncmp(p, SHARE_PACK_PREFIX, strlen(SHARE_PACK_PREFIX)) == 0) {
        LevelData pack[SHARE_PACK_MAX_LEVELS];
        int count = 0, i, first_n = 0, added = 0;
        if (!share_pack_decode(p, pack, SHARE_PACK_MAX_LEVELS, &count, why, sizeof why)) {
            notice("CANNOT IMPORT PACK", why);
            return;
        }
        for (i = 0; i < count; i++) {
            int n;
            if (share_add(&pack[i], &n)) {
                if (first_n == 0) first_n = n;
                added++;
            }
        }
        if (added > 0) {
            char l2[64];
            snprintf(l2, sizeof l2, "added %d level%s (starting at level %d)",
                     added, added == 1 ? "" : "s", first_n);
            notice("LEVEL PACK ADDED", l2);
        } else {
            notice("CANNOT ADD PACK", level_error());
        }
        return;
    }
    if (!share_import(text, &ld, why, sizeof why)) {
        notice("CANNOT IMPORT THIS LEVEL", why);
        return;
    }
    snprintf(head, sizeof head, "~ %.36s ~", ld.title);
    for (;;) {
        int c = pick(head, items, hints, 2, 0, &sel, tick);
        if (plat_interrupted() || c < 0) return;
        if (c == 0) {
            session_play_one(&ld);
        } else {
            int n;
            char l2[64];
            if (share_add(&ld, &n)) {
                snprintf(l2, sizeof l2, "level %d - password %s", n, ld.password);
                notice("LEVEL ADDED", l2);
            } else {
                notice("CANNOT ADD THE LEVEL", level_error());
            }
            return;
        }
    }
}

/* LAN Multiplayer submenu: host a level race or join a host by IP. */
static void do_multiplayer(long *tick)
{
    static const char *const items[2] = { "HOST A RACE", "JOIN A RACE" };
    static const char *const hints[2] = {
        "pick any level (including custom) and wait for a friend",
        "connect to a friend's IP on the same network" };
    int sel = 0, c;

    for (;;) {
        c = pick("- LAN MULTIPLAYER -", items, hints, 2, 0, &sel, tick);
        if (plat_interrupted() || c < 0) return;
        if (c == 0) {
            char b[8], ip[32], l1[64];
            int lv;
            LevelData ld;
            NetConn nc;

            if (!ask("RACE LEVEL NUMBER", b, 3) || !b[0]) continue;
            lv = atoi(b);
            if (lv < 1 || !level_load(lv, &ld)) {
                notice("NO SUCH LEVEL", level_error());
                continue;
            }
            if (!net_host_start(&nc, NET_PORT)) {
                notice("CANNOT HOST", "port 7777 is busy");
                continue;
            }
            net_local_ip(ip, sizeof ip);
            snprintf(l1, sizeof l1, "YOUR IP: %s   PORT: %d", ip, NET_PORT);
            for (;;) {
                char l2[64];
                int r = net_host_poll(&nc), t, k;
                if (r > 0) sfx_play(SFX_SELECT);
                if (r < 0) {
                    net_close(&nc);
                    notice("HOST ERROR", "could not accept connection");
                    goto next_mp;
                }
                snprintf(l2, sizeof l2, "PLAYERS IN LOBBY: %d / %d",
                         1 + nc.npeers, NET_MAX_PLAYERS);
                scr_clear(scr(), MON_W, MON_H);
                scr_center(scr(), 3, HERO, "- LAN LOBBY (UP TO 4 PLAYERS) -");
                scr_center(scr(), 6, BRIGHT, l1);
                scr_center(scr(), 8, NORMAL, ld.title);
                scr_center(scr(), 10, HERO, l2);
                scr_center(scr(), 13, NORMAL,
                           nc.npeers > 0
                               ? (plat_using_pad() ? "A start race    B cancel"
                                                   : "ENTER start race    ESC cancel")
                               : (plat_using_pad() ? "waiting for players...  B cancel"
                                                   : "waiting for players...  ESC cancel"));
                ui_present();
                for (t = 0; t < UI_TICK; t += UI_STEP) {
                    k = ui_key();
                    if (k == K_ESC || plat_interrupted()) { net_close(&nc); goto next_mp; }
                    if (nc.npeers > 0 && (k == K_ENTER || k == ' ')) goto start_host;
                    plat_sleep(UI_STEP);
                }
            }
start_host:
            if (!net_host_broadcast_level(&nc, &ld)) {
                net_close(&nc);
                notice("SEND FAILED", "all players disconnected");
                continue;
            }
            session_versus(&nc, &ld);
        } else {
            char ip[32], why[80];
            NetConn nc;
            LevelData ld;

            if (!ask_ex("HOST IP (e.g. 127.0.0.1)", ip, 24, 2)) continue;
            if (!ip[0]) strcpy(ip, "127.0.0.1");
            if (!net_join(&nc, ip, NET_PORT)) {
                notice("CANNOT CONNECT", "check IP and make sure host is waiting");
                continue;
            }
            scr_clear(scr(), MON_W, MON_H);
            scr_center(scr(), 6, HERO, "- JOINED LAN LOBBY -");
            scr_center(scr(), 9, NORMAL, "waiting for host to start the race...");
            ui_present();
            if (!net_recv_level(&nc, &ld, why, sizeof why)) {
                net_close(&nc);
                notice("SYNC FAILED", why);
                continue;
            }
            session_versus(&nc, &ld);
        }
next_mp:;
    }
}

/* PLAY: everything to do with playing levels */
static void play_menu(long *tick)
{
    int sel = 0;

    for (;;) {
        const char *items[6], *hints[6];
        int map[6], count = 0, c;

        items[count] = "NEW GAME";
        hints[count] = "start from level 1 (choose difficulty)";
        map[count++] = 0;
        if (settings.endless_unlocked) {
            items[count] = "ENDLESS MODE";
            hints[count] = "infinite generated levels, rising difficulty";
            map[count++] = 1;
        }
        items[count] = "MULTIPLAYER";
        hints[count] = "2 to 4-player LAN race on the same network";
        map[count++] = 5;
        items[count] = "LOAD GAME";
        hints[count] = "resume a saved game";
        map[count++] = 2;
        items[count] = "LEVEL PASSWORD";
        hints[count] = "jump to a level by its password";
        map[count++] = 3;
        items[count] = "IMPORT LEVEL";
        hints[count] = "play or add a friend's level or pack";
        map[count++] = 4;

        if (sel >= count) sel = count - 1;
        c = pick("- PLAY -", items, hints, count, 0, &sel, tick);
        if (plat_interrupted() || c < 0) return;
        switch (map[c]) {
        case 0: if (choose_difficulty(tick)) session_new(1); break;
        case 1: if (choose_difficulty(tick)) session_endless(); break;
        case 5: do_multiplayer(tick); break;
        case 2: do_load(); break;
        case 3: do_password(tick); break;
        default: do_import(tick); break;
        }
    }
}

/* Prompt for a level range (1..8 levels), encode as SNPK1-, copy and save to shared/pack.txt. */
static void do_export_pack(void)
{
    char b1[8], b2[8], code[SHARE_PACK_MAX];
    LevelData pack[SHARE_PACK_MAX_LEVELS];
    int from, to, count = 0, i;

    if (!ask("EXPORT PACK - FIRST LEVEL", b1, 3) || !b1[0]) return;
    if (!ask("EXPORT PACK - LAST LEVEL", b2, 3) || !b2[0]) return;
    from = atoi(b1);
    to = atoi(b2);
    if (from < 1 || to < from || to - from + 1 > SHARE_PACK_MAX_LEVELS) {
        notice("INVALID RANGE", "choose 1 to 8 levels (e.g. 27 to 30)");
        return;
    }
    for (i = from; i <= to; i++) {
        if (!level_load(i, &pack[count])) {
            notice("CANNOT LOAD LEVEL", level_error());
            return;
        }
        count++;
    }
    if (!share_pack_encode(pack, count, code, sizeof code)) {
        notice("PACK TOO LARGE", "try fewer levels in one pack");
        return;
    }
    share_copy(code);
    {
        FILE *f;
        plat_mkdir("shared");
        f = fopen("shared/pack.txt", "w");
        if (f) { fprintf(f, "%s\n", code); fclose(f); }
    }
    notice("PACK COPIED & SAVED", "clipboard + shared/pack.txt");
}

/* EDITOR & SHARE: level editor, pack export, code import */
static void editor_share_menu(long *tick)
{
    static const char *const items[3] = { "LEVEL EDITOR", "EXPORT PACK", "IMPORT LEVEL" };
    static const char *const hints[3] = {
        "create, test, and share your own levels",
        "bundle 1 to 8 levels into one SNPK1- code",
        "add a friend's level or pack to the game" };
    int sel = 0;

    for (;;) {
        int c = pick("- EDITOR & SHARE -", items, hints, 3, 0, &sel, tick);
        if (plat_interrupted() || c < 0) return;
        switch (c) {
        case 0: editor_run(); break;
        case 1: do_export_pack(); break;
        default: do_import(tick); break;
        }
    }
}

/* RECORDS & RULES: high scores, best level times, rules, credits */
static void records_menu(long *tick)
{
    static const char *const items[4] = { "HIGH SCORES", "BEST TIMES",
                                          "HOW TO PLAY", "CREDITS" };
    static const char *const hints[4] = {
        "top 10 overall scores",
        "fastest clear time per level",
        "rules, controls, and block guide",
        "who made Snoopy's Revenge" };
    int sel = 0;

    for (;;) {
        int c = pick("- RECORDS & RULES -", items, hints, 4, 0, &sel, tick);
        if (plat_interrupted() || c < 0) return;
        switch (c) {
        case 0: show_scores(); break;
        case 1: show_best_times(); break;
        case 2: show_rules(); break;
        default: intro_credits(); break;
        }
    }
}

void menu_run(void)
{
    static const char *const items[5] = { "PLAY", "EDITOR & SHARE",
                                          "RECORDS & RULES", "SETTINGS", "QUIT" };
    static const char *const hints[5] = {
        "new game, load, password, import a level",
        "level editor, export pack, import codes",
        "high scores, best times, rules, credits",
        "colour theme, display, sound, difficulty",
        "leave the game" };
    int sel = 0;
    long tick = 0;

    if (level_count() == 0)
        notice("NO LEVELS FOUND", "put level1.txt in a levels/ folder");
    for (;;) {
        int choice = pick("~ rescue the four birds ~", items, hints, 5, 1,
                          &sel, &tick);
        if (plat_interrupted()) return;
        switch (choice) {
        case 0: play_menu(&tick); break;
        case 1: editor_share_menu(&tick); break;
        case 2: records_menu(&tick); break;
        case 3: show_settings(); break;
        default: return;
        }
    }
}
