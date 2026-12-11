/* session.c - see session.h */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "session.h"
#include "canvas.h"
#include "crt.h"
#include "endless.h"
#include "hints.h"
#include "level.h"
#include "pad.h"
#include "picker.h"
#include "platform.h"
#include "render.h"
#include "room.h"
#include "save.h"
#include "scores.h"
#include "intro.h"
#include "settings.h"
#include "sfx.h"
#include "ui.h"

#define MOVE_GAP_MS 80          /* fastest Snoopy can walk (key repeat)  */
#define END_PAUSE_MS 1400       /* how long the "boom" is shown          */
#define UNDO_MAX 32             /* max moves kept for rewind             */

enum { PL_WON, PL_LOST, PL_QUIT, PL_SAVED, PL_WIN_ALL };

static Screen full;             /* the whole-terminal CRT picture */
static const CrtFx game_fx = { 1, 1, 0, 1 };
static int force_full = 0;      /* 1 while the editor test-plays a level */
static int testing = 0;         /* 1 during a test play: no saving       */
static int finished = 0;        /* 1 when the last level was beaten      */
static int debug_unlocked = 0;  /* 1 once "DEBUG" password was entered   */
static int debug_god = 0;       /* 1 = invincibility cheat               */
static int debug_win_key = 0;   /* 1 = pressing K wins level             */
static Hints hints;             /* what is new in the level being played */

void session_debug_unlock(void) { debug_unlocked = 1; }
void session_debug_set_god(int on) { debug_god = on != 0; }
int  session_debug_god(void) { return debug_god; }
void session_debug_set_win_key(int on) { debug_win_key = on != 0; }
int  session_debug_win_key(void) { return debug_win_key; }

/* windowed play happens inside the PC's monitor, without zooming in */
static int windowed(void) { return settings.windowed && !force_full; }

/* Poll next key press, routing through ui_key() in windowed mode to light keyboard LEDs. */
static int getkey(void) { return windowed() ? ui_key() : plat_key(); }

/* draw one frame of the game, with an optional box of text or picker on top */
static void draw_frame_ex(const Game *g, const char *title, long tick,
                          int n, const char **lines, const Picker *pk,
                          const char *pk_head, const char *pk_buf)
{
    View v;
    int cols, rows;

    if (windowed()) {                       /* small picture on the PC's CRT */
        Screen *m = ui_mon();
        scr_clear(m, MON_W, MON_H);
        if (view_fit(&v, m->w, m->h)) {
            render_game(m, g, &v, title, tick);
            if (hints.open) render_hints(m, &v, &hints, tick);
        }
        if (pk) picker_draw(pk, m, pk_head, pk_buf, tick);
        else if (n > 0) render_banner(m, n, lines);
        ui_present();
        return;
    }
    cv_begin();
    cols = cv_w();
    rows = cv_h();
    scr_clear(&full, cols - 2, rows - 2);
    if (view_fit(&v, full.w, full.h)) {
        render_game(&full, g, &v, title, tick);
        if (hints.open) render_hints(&full, &v, &hints, tick);
    } else
        scr_center(&full, full.h / 2, 4, "ENLARGE THE WINDOW");
    if (pk) picker_draw(pk, &full, pk_head, pk_buf, tick);
    else if (n > 0) render_banner(&full, n, lines);
    crt_draw(&full, 1, 1, &game_fx);
    cv_flip();
}

static void draw_frame(const Game *g, const char *title, long tick,
                       int n, const char **lines)
{
    draw_frame_ex(g, title, tick, n, lines, NULL, NULL, NULL);
}

/* Show the centred hints & controls pop-up.
 * IN manual : 0 = auto-open at level start (closes after HINT_OPEN_MS),
 *             1 = opened with H (stays open until closed by player). */
static void show_hints_popup(const Game *g, const char *title, int manual)
{
    long last = plat_now(), tick = 0;

    hints_open(&hints);
    if (!manual) hints_mark_seen(&hints);
    sfx_play(SFX_HINT);
    while (hints.open) {
        long now = plat_now();
        int k;
        if (plat_interrupted()) exit(0);
        if (now - last > 200) last = now - 200;
        if (!manual) hints_update(&hints, now - last);
        last = now;
        draw_frame(g, title, tick++, 0, NULL);
        while ((k = getkey()) != K_NONE) {
            if (k == K_ENTER || k == ' ' || k == K_ESC) {
                hints.open = 0;
                hints.offset = 0;
                return;
            }
            if (k == 'h' || k == 'H') {
                hints_toggle(&hints);
                if (!hints.open) return;
                sfx_play(SFX_HINT);
            } else if (k == K_LEFT || k == 'a' || k == 'A') {
                hints_prev_page(&hints);
                sfx_play(SFX_HINT);
            } else if (k == 'n' || k == 'N' || k == K_TAB || k == K_RIGHT || k == 'd' || k == 'D') {
                hints_next_page(&hints);
                sfx_play(SFX_HINT);
            }
        }
        plat_sleep(UI_TICK);
    }
}

/* Open the hint pop-up automatically at level start if enabled and there is
 * something new in this level. */
static void hints_auto_open(const Game *g, const char *title)
{
    if (!settings.show_hints || hints.n == 0) return;
    show_hints_popup(g, title, 0);
}

/* the sound that goes with what just happened in the game */
static void play_events(const Game *g)
{
    int ev = g->ev;

    if (g->state == GS_WON) sfx_play(SFX_WIN);
    else if (ev & EV_DIE) sfx_play(SFX_DIE);
    else if (ev & (EV_HIT | EV_LASER)) sfx_play(SFX_HIT);
    else if (ev & EV_BIRD) sfx_play(SFX_BIRD);
    else if (ev & EV_ITEM) sfx_play(SFX_ITEM);
    else if (ev & EV_TELE) sfx_play(SFX_TELE);
    else if (ev & EV_BREAK) sfx_play(SFX_BREAK);
    else if (ev & EV_PUSH) sfx_play(SFX_PUSH);
    if (g->state == GS_PLAY && (ev & EV_LASER_WARN)) sfx_play(SFX_WARN);
}

static void toggle_theme(void);

/* show a box and wait for one of the keys in `accept` (ENTER if NULL).
 * RETURN the key pressed. */
static int banner_wait_(const Game *g, const char *title, int n,
                        const char **lines, const char *accept)
{
    long tick = 0;

    for (;;) {
        int k;
        if (plat_interrupted()) exit(0);
        draw_frame(g, title, tick++, n, lines);
        while ((k = getkey()) != K_NONE) {
            if (k == 'c' || k == 'C') toggle_theme();
            if (accept == NULL ? (k == K_ENTER || k == ' ')
                               : (k > 0 && k < 128 && strchr(accept, tolower(k))))
                return k < 128 ? tolower(k) : k;   /* Y and y are the same */
        }
        plat_sleep(UI_TICK);
    }
}

/* the same, and on a controller A answers y and B answers n in a question box */
static int banner_wait(const Game *g, const char *title, int n,
                       const char **lines, const char *accept)
{
    int yn = accept && strchr(accept, 'y') && strchr(accept, 'n'), r;

    if (yn) pad_yesno(1);
    r = banner_wait_(g, title, n, lines, accept);
    if (yn) pad_yesno(0);
    return r;
}

/* ask for a short word (file or player name) in a box.
 * IN head : the question   buf : initial text   max : size of buf - 1
 * RETURN 1 if validated with ENTER, 0 if cancelled with ESC. */
static int prompt_text(const Game *g, const char *title, const char *head,
                       char *buf, int max)
{
    long tick = 0;
    Picker pk;

    picker_init(&pk, 0, 0);
    for (;;) {
        int k;
        if (plat_interrupted()) exit(0);
        draw_frame_ex(g, title, tick++, 0, NULL, &pk, head, buf);
        while ((k = getkey()) != K_NONE) {
            int r = picker_key(&pk, k, buf, max);
            if (r != 0) return r > 0;
        }
        plat_sleep(UI_TICK);
    }
}

/* the end-of-game record: ask a name and store the score */
static void record_score(const Game *g, const char *title)
{
    char name[12] = "";
    char line[48];

    snprintf(line, sizeof line, "YOUR SCORE: %ld - ENTER YOUR NAME", g->score);
    if (g->score > 0 && prompt_text(g, title, line, name, 10))
        scores_add(name, g->score);
}

/* Apply Easy Speed (40% slower threats) and debug god-mode flag to game g. */
static void apply_easy_speed(Game *g)
{
    long b = g->mods.ball_ms ? g->mods.ball_ms : BALL_STEP_MS;
    long p = g->mods.patrol_ms ? g->mods.patrol_ms : PATROL_STEP_MS;
    long k = g->mods.blink_ms ? g->mods.blink_ms : BLINK_MS;

    if (settings.easy_speed) {
        b = b * 7 / 5;
        p = p * 7 / 5;
        k = k * 7 / 5;
    }
    g->step_ball_ms = b;
    g->step_patrol_ms = p;
    g->step_blink_ms = k;
    g->god = debug_god;
}

/* Flip sound on/off, persist settings, and play confirmation click. */
static void toggle_sound(void)
{
    sfx_set_enabled(!sfx_enabled());
    settings.sound = sfx_enabled();
    settings_save();
    sfx_play(SFX_SELECT);
}

/* Cycle to the next CRT colour/phosphor theme and persist settings. */
static void toggle_theme(void)
{
    crt_next_phosphor();
    settings.theme = crt_get_theme();
    settings_save();
}

/* Toggle Easy/Normal speed on game g, persist settings, and play click. */
static void toggle_speed(Game *g)
{
    settings.easy_speed = !settings.easy_speed;
    apply_easy_speed(g);
    settings_save();
    sfx_play(SFX_SELECT);
}

/* Format active modifiers m into buf (size bytes); compact=1 shortens speed tags. */
static void format_mods(const Mods *m, char *buf, size_t size, int compact)
{
    int n = 0;

    buf[0] = 0;
    if (m->fog) n += snprintf(buf + n, size - (size_t)n, "FOG ");
    if (m->reverse) n += snprintf(buf + n, size - (size_t)n, "REVERSED ");
    if (m->time_s) n += snprintf(buf + n, size - (size_t)n, "%ds ", m->time_s);
    if (compact) {
        if (m->ball_ms && m->ball_ms < BALL_STEP_MS)
            snprintf(buf + n, size - (size_t)n, "FAST ");
    } else {
        if (m->ball_ms) n += snprintf(buf + n, size - (size_t)n, "BALLS-%dms ", m->ball_ms);
        if (m->blink_ms) n += snprintf(buf + n, size - (size_t)n, "BLINK-%dms ", m->blink_ms);
        if (m->patrol_ms) snprintf(buf + n, size - (size_t)n, "PATROL-%dms", m->patrol_ms);
    }
}

/* Show the "OUCH!" / "TIME IS UP!" banner with remaining lives and retry_hint. */
static void show_life_lost(const Game *g, const char *title, int lives,
                           const char *retry_hint)
{
    char s1[32];
    const char *lost[3];

    snprintf(s1, sizeof s1, "%d %s LEFT", lives, lives == 1 ? "LIFE" : "LIVES");
    lost[0] = g->state == GS_TIMEUP ? "TIME IS UP!" : "OUCH!";
    lost[1] = s1;
    lost[2] = retry_hint;
    banner_wait(g, title, 3, lost, NULL);
}

/* rewind one move from the undo stack, preserving current time & lives */
static int undo_pop(Game *g, Game *undo_buf, int *undo_n)
{
    long cur_time;
    int cur_lives;

    if (*undo_n <= 0) return 0;
    cur_time = g->time_left_ms;
    cur_lives = g->lives;
    *g = undo_buf[--(*undo_n)];
    if (cur_time < g->time_left_ms) g->time_left_ms = cur_time;
    if (cur_lives < g->lives) g->lives = cur_lives;
    g->ev = 0;
    sfx_play(SFX_TICK);
    return 1;
}

/* Push a Game snapshot onto undo_buf, dropping the oldest if at UNDO_MAX. */
static void undo_push(const Game *snap, Game *undo_buf, int *undo_n)
{
    if (*undo_n >= UNDO_MAX) {
        memmove(undo_buf, undo_buf + 1, sizeof undo_buf[0] * (UNDO_MAX - 1));
        (*undo_n)--;
    }
    undo_buf[(*undo_n)++] = *snap;
}

/* handle movement, break, and undo keys shared by single-player and LAN race */
static void handle_play_key(Game *g, int k, long now, long *last_move,
                            Game *undo_buf, int *undo_n)
{
    int d = -1;

    if (k == 'z' || k == 'Z' || k == 'u' || k == 'U' || k == K_BACK) {
        undo_pop(g, undo_buf, undo_n);
        return;
    }
    if (k == K_UP || k == 'w' || k == 'W') d = UP;
    else if (k == K_DOWN || k == 's' || k == 'S') d = DOWN;
    else if (k == K_LEFT || k == 'a' || k == 'A') d = LEFT;
    else if (k == K_RIGHT || k == 'd' || k == 'D') d = RIGHT;
    if (d >= 0) {
        if (now - *last_move >= MOVE_GAP_MS) {
            Game snap = *g;
            if (g->mods.reverse) d = (d + 2) % 4;
            if (game_move(g, d) == MV_MOVED && g->state == GS_PLAY)
                undo_push(&snap, undo_buf, undo_n);
            *last_move = now;
        }
    } else if (k == ' ' || k == 'b' || k == 'B' || k == K_ENTER) {
        Game snap = *g;
        if (game_break(g) && g->state == GS_PLAY)
            undo_push(&snap, undo_buf, undo_n);
    }
}

/* pad-friendly pause menu. RETURN -1 to resume, or PL_QUIT / PL_SAVED. */
static int pause_menu(Game *g, const char *title, Game *undo_buf, int *undo_n)
{
    int sel = 0;
    long tick = 0;

    for (;;) {
        char rows[11][48];
        const char *lines[12];
        int map[11], n = 0, i, k;
        char undo_lbl[32], snd_lbl[32], col_lbl[36], spd_lbl[32], god_lbl[32];

        if (plat_interrupted()) exit(0);
        if (*undo_n > 0) snprintf(undo_lbl, sizeof undo_lbl, "UNDO MOVE (%d)", *undo_n);
        else snprintf(undo_lbl, sizeof undo_lbl, "UNDO MOVE (none)");
        snprintf(snd_lbl, sizeof snd_lbl, "SOUND: %s", sfx_enabled() ? "ON" : "OFF");
        snprintf(col_lbl, sizeof col_lbl, "COLOUR: %s", crt_theme_name(crt_get_theme()));
        snprintf(spd_lbl, sizeof spd_lbl, "SPEED: %s", settings.easy_speed ? "EASY" : "NORMAL");
        snprintf(god_lbl, sizeof god_lbl, "DEBUG NO-HIT: %s", debug_god ? "ON" : "OFF");

        lines[n++] = "- PAUSED -";
        {
            const char *txt[10];
            int count = 0;
            txt[count] = "RESUME"; map[count++] = 0;
            txt[count] = undo_lbl; map[count++] = 1;
            if (!testing) { txt[count] = "SAVE GAME"; map[count++] = 2; }
            txt[count] = spd_lbl; map[count++] = 6;
            txt[count] = snd_lbl; map[count++] = 3;
            txt[count] = col_lbl; map[count++] = 4;
            if (debug_unlocked) {
                txt[count] = god_lbl; map[count++] = 7;
                txt[count] = "DEBUG: WIN LEVEL"; map[count++] = 8;
                txt[count] = "DEBUG: WIN BASE GAME"; map[count++] = 9;
            }
            txt[count] = "QUIT TO MENU"; map[count++] = 5;
            if (sel >= count) sel = count - 1;
            for (i = 0; i < count; i++) {
                snprintf(rows[i], sizeof rows[i], "%s %-26s", i == sel ? ">>" : "  ", txt[i]);
                lines[n++] = rows[i];
            }
            lines[n++] = plat_using_pad()
                             ? "D-pad choose  A ok  B/START resume"
                             : "WASD/Arrows choose  ENTER ok  ESC/P resume";
            draw_frame(g, title, tick++, n, lines);
            while ((k = getkey()) != K_NONE) {
                if (k == K_ESC || k == 'p' || k == 'P') { sfx_play(SFX_TICK); return -1; }
                if (k == K_UP || k == 'w' || k == 'W') { sel = (sel + count - 1) % count; sfx_play(SFX_TICK); }
                else if (k == K_DOWN || k == 's' || k == 'S') { sel = (sel + 1) % count; sfx_play(SFX_TICK); }
                else if (k == K_LEFT || k == 'a' || k == 'A' ||
                         k == K_RIGHT || k == 'd' || k == 'D') {
                    if (map[sel] == 3) toggle_sound();
                    else if (map[sel] == 4) toggle_theme();
                    else if (map[sel] == 6) toggle_speed(g);
                } else if (k == K_ENTER || k == ' ') {
                    switch (map[sel]) {
                    case 0: sfx_play(SFX_TICK); return -1;
                    case 1:
                        if (undo_pop(g, undo_buf, undo_n)) return -1;
                        break;
                    case 2: {
                        char name[32] = "";
                        if (prompt_text(g, title, "SAVE GAME - FILE NAME", name, 20) && name[0]) {
                            const char *ok[2] = { "GAME SAVED", "BACK TO THE MENU" };
                            const char *bad[2] = { "SAVE FAILED", save_error() };
                            if (save_game(g, name)) {
                                banner_wait(g, title, 2, ok, NULL);
                                return PL_SAVED;
                            }
                            banner_wait(g, title, 2, bad, NULL);
                        }
                        break;
                    }
                    case 3: toggle_sound(); break;
                    case 4: toggle_theme(); break;
                    case 6: toggle_speed(g); break;
                    case 7:
                        debug_god = !debug_god;
                        g->god = debug_god;
                        sfx_play(SFX_SELECT);
                        break;
                    case 8:
                        g->score += (g->time_left_ms / 1000) * POINTS_PER_SEC;
                        g->state = GS_WON;
                        sfx_play(SFX_WIN);
                        return PL_WON;
                    case 9:
                        g->score += (g->time_left_ms / 1000) * POINTS_PER_SEC;
                        g->state = GS_WON;
                        sfx_play(SFX_WIN);
                        return PL_WIN_ALL;
                    case 5: {
                        const char *ql[2];
                        ql[0] = "QUIT TO THE MENU?";
                        ql[1] = plat_using_pad() ? "A = yes     B = no" : "Y = yes     N = no";
                        if (banner_wait(g, title, 2, ql, "yn") == 'y') return PL_QUIT;
                        break;
                    }
                    }
                }
            }
        }
        plat_sleep(UI_TICK);
    }
}

/* play one level until it is won, lost, abandoned or saved */
static int play_level(Game *g, const char *title, const LevelData *ld)
{
    long last = plat_now(), last_draw = 0, last_move = 0, tick = 0;
    Game undo_buf[UNDO_MAX];
    int undo_n = 0, last_low_sec = -1;

    for (;;) {
        long now, end;
        int k;

        if (plat_interrupted()) exit(0);
        while ((k = getkey()) != K_NONE) {
            now = plat_now();
            if (k == 'c' || k == 'C') toggle_theme();
            else if (k == K_ESC) {
                const char *lines[2];
                lines[0] = "QUIT TO THE MENU?";
                lines[1] = plat_using_pad() ? "A = yes     B = no" : "Y = yes     N = no";
                if (banner_wait(g, title, 2, lines, "yn") == 'y') return PL_QUIT;
                last = plat_now();
            } else if (k == 'p' || k == 'P') {
                int pr;
                sfx_play(SFX_TICK);
                pr = pause_menu(g, title, undo_buf, &undo_n);
                if (pr >= 0) return pr;
                last = plat_now();
            } else if (k == 'h' || k == 'H') {      /* show full hints & controls pop-up */
                hints_build_full(&hints, ld);
                show_hints_popup(g, title, 1);
                last = plat_now();
            } else if (k == 'm' || k == 'M') {      /* sound on / off */
                toggle_sound();
            } else if (debug_unlocked && debug_win_key && (k == 'k' || k == 'K')) {
                g->score += (g->time_left_ms / 1000) * POINTS_PER_SEC;
                g->state = GS_WON;
            } else {
                handle_play_key(g, k, now, &last_move, undo_buf, &undo_n);
            }
        }

        now = plat_now();
        if (now - last > 200) last = now - 200;     /* never jump far ahead */
        game_update(g, now - last);
        last = now;
        play_events(g);
        g->ev = 0;
        if (g->state == GS_PLAY && g->time_left_ms > 0 && g->time_left_ms <= 10000) {
            int sec = (int)((g->time_left_ms + 999) / 1000);
            if (sec != last_low_sec) {
                last_low_sec = sec;
                sfx_play(SFX_LOWTIME);
            }
        } else {
            last_low_sec = -1;
        }

        if (g->state != GS_PLAY) {                  /* the level just ended */
            for (end = plat_now() + END_PAUSE_MS; plat_now() < end; ) {
                draw_frame(g, title, tick++, 0, NULL);
                plat_sleep(UI_TICK);
            }
            return g->state == GS_WON ? PL_WON : PL_LOST;
        }
        if (now - last_draw >= UI_TICK) {
            draw_frame(g, title, tick++, 0, NULL);
            last_draw = now;
        }
        plat_sleep(5);
    }
}

/* Main campaign loop: run levels sequentially from g->level until win, game over, or quit.
 * IN/OUT g : initial or resumed game state   IN resumed : 1 if loaded from a save file. */
static void run(Game *g, int resumed)
{
    LevelData ld;
    int total = level_count();

    if (!windowed()) ui_zoom(1);
    crt_reset();
    finished = 0;
    for (;;) {
        char l1[24], l2[40], l3[40], l5[32];
        const char *splash[6];
        char l4[64] = "";
        int result, ns = 4;
        long best_ms;

        if (!level_load(g->level, &ld)) {
            const char *err[2] = { "LEVEL ERROR", level_error() };
            banner_wait(g, "", 2, err, NULL);
            break;
        }
        if (!resumed)
            game_start_level(g, g->level, &ld, g->lives, g->score);
        apply_easy_speed(g);
        resumed = 0;
        hints_build_seen(&hints, &ld);              /* what is new for this player */

        snprintf(l1, sizeof l1, "LEVEL %d", g->level);
        snprintf(l2, sizeof l2, "%s", ld.title);
        snprintf(l3, sizeof l3, "PASSWORD: %s", ld.password);
        splash[0] = l1;
        splash[1] = l2;
        splash[2] = l3;
        ns = 3;
        format_mods(&ld.mods, l4, sizeof l4, 0);
        if (l4[0]) splash[ns++] = l4;
        best_ms = scores_best_time(g->level);
        if (best_ms > 0) {
            snprintf(l5, sizeof l5, "BEST TIME: %ld.%lds", best_ms / 1000, (best_ms % 1000) / 100);
            splash[ns++] = l5;
        }
        splash[ns++] = plat_using_pad() ? "PRESS A" : "PRESS ENTER";
        banner_wait(g, ld.title, ns, splash, NULL);

        hints_auto_open(g, ld.title);
        result = play_level(g, ld.title, &ld);
        if (result == PL_QUIT || result == PL_SAVED) break;
        if (result == PL_WIN_ALL) {
            const char *end[2] = { "THE BIRDS ARE SAFE", "YOU WIN!" };
            banner_wait(g, ld.title, 2, end, NULL);
            record_score(g, ld.title);
            finished = 1;
            break;
        }

        if (result == PL_WON) {
            char s1[48], s2[40];
            const char *won[4];
            long clear_ms = g->time_total_ms - g->time_left_ms;
            int nw = 0, rec;
            if (clear_ms < 100) clear_ms = 100;
            rec = scores_record_time(g->level, clear_ms);
            snprintf(s1, sizeof s1, "TIME %ld.%lds   SCORE %ld",
                     clear_ms / 1000, (clear_ms % 1000) / 100, g->score);
            won[nw++] = rec ? "NEW RECORD!" : "LEVEL COMPLETE!";
            won[nw++] = s1;
            if (rec) {
                snprintf(s2, sizeof s2, "LEVEL %d FASTEST CLEAR", g->level);
                won[nw++] = s2;
            }
            won[nw++] = g->level < total
                            ? (plat_using_pad() ? "A: next level" : "ENTER: next level")
                            : (plat_using_pad() ? "A: finish" : "ENTER: finish");
            banner_wait(g, ld.title, nw, won, NULL);
            if (g->level >= total) {
                const char *end[2] = { "THE BIRDS ARE SAFE", "YOU WIN!" };
                banner_wait(g, ld.title, 2, end, NULL);
                record_score(g, ld.title);
                finished = 1;
                break;
            }
            g->level++;
        } else {                                    /* a life is lost */
            g->lives--;
            if (g->lives <= 0) {
                const char *over[2] = { "GAME OVER", "NO LIVES LEFT" };
                sfx_play(SFX_OVER);
                banner_wait(g, ld.title, 2, over, NULL);
                record_score(g, ld.title);
                break;
            } else {
                show_life_lost(g, ld.title, g->lives,
                               plat_using_pad() ? "A: try again" : "ENTER: try again");
            }
        }
    }
    if (!windowed()) ui_zoom(-1);
    if (finished) {                         /* the game is beaten: win anim + credits */
        intro_win();
        intro_credits();
    }
}

void session_new(int level)
{
    Game g;

    memset(&g, 0, sizeof g);
    g.level = level;
    g.lives = START_LIVES;
    g.score = 0;
    run(&g, 0);
}

void session_resume(const Game *g)
{
    Game copy = *g;
    run(&copy, 1);
}

int session_test(int n, const LevelData *ld)
{
    Game g;
    int lives = START_LIVES, won = 0;

    force_full = testing = 1;
    crt_reset();
    while (lives > 0) {
        const char *intro[2];
        int r;
        intro[0] = "TEST PLAY";
        intro[1] = plat_using_pad() ? "A: start" : "ENTER: start";
        game_start_level(&g, n, ld, lives, 0);
        apply_easy_speed(&g);
        hints_build_seen(&hints, ld);
        banner_wait(&g, ld->title, 2, intro, NULL);
        hints_auto_open(&g, ld->title);
        r = play_level(&g, ld->title, ld);
        if (r == PL_WON) { won = 1; break; }
        if (r == PL_QUIT) break;
        lives--;
    }
    force_full = testing = 0;
    return won;
}

void session_play_one(const LevelData *ld)
{
    Game g;
    int n = level_count() + 1, lives = START_LIVES;

    if (!windowed()) ui_zoom(1);
    testing = 1;                                /* one try: nothing is saved or scored */
    crt_reset();
    while (lives > 0) {
        const char *intro[3];
        int r;

        intro[0] = "A FRIEND'S LEVEL";
        intro[1] = ld->title;
        intro[2] = plat_using_pad() ? "PRESS A" : "PRESS ENTER";
        game_start_level(&g, n, ld, lives, 0);
        apply_easy_speed(&g);
        hints_build_seen(&hints, ld);
        banner_wait(&g, ld->title, 3, intro, NULL);
        hints_auto_open(&g, ld->title);
        r = play_level(&g, ld->title, ld);
        if (r == PL_QUIT) break;
        if (r == PL_WON) {
            char s1[40];
            const char *won[3];
            snprintf(s1, sizeof s1, "SCORE %ld", g.score);
            won[0] = "LEVEL COMPLETE!";
            won[1] = s1;
            won[2] = plat_using_pad() ? "A: back to the menu" : "ENTER: back to the menu";
            banner_wait(&g, ld->title, 3, won, NULL);
            break;
        }
        if (--lives <= 0) {
            const char *over[2] = { "GAME OVER", "NO LIVES LEFT" };
            sfx_play(SFX_OVER);
            banner_wait(&g, ld->title, 2, over, NULL);
        } else {
            show_life_lost(&g, ld->title, lives,
                           plat_using_pad() ? "A: try again" : "ENTER: try again");
        }
    }
    testing = 0;
    if (!windowed()) ui_zoom(-1);
}
void session_win_base_game(void)
{
    intro_win();
    intro_credits();
}

void session_endless(void)
{
    Game g;
    LevelData ld;
    int wave = 1, gen_wave = 0, lives = START_LIVES, best_wave = 0;
    long score = 0, best_score = 0;

    if (!windowed()) ui_zoom(1);
    testing = 1;                                /* endless uses its own wave record */
    crt_reset();
    scores_endless_load(&best_wave, &best_score);

    for (;;) {
        char l1[56], l2[44], l3[64] = "", l4[56] = "";
        const char *splash[6];
        int ns = 0, r;

        if (wave != gen_wave) {                 /* keep same level on retry! */
            endless_generate(wave, 0, &ld);
            gen_wave = wave;
            if (ld.mods.fog || ld.mods.reverse || wave % 5 == 0)
                crt_wobble(12);
        }
        game_start_level(&g, wave, &ld, lives, score);
        apply_easy_speed(&g);
        memset(&hints, 0, sizeof hints);        /* H still opens full hints & controls */

        snprintf(l1, sizeof l1, "ENDLESS  -  %s", ld.title);
        snprintf(l2, sizeof l2, "BEST WAVE: %d   BEST SCORE: %ld",
                 best_wave, best_score);
        splash[ns++] = l1;
        if (best_wave > 0) splash[ns++] = l2;
        {
            int nlas = 0, x, y, pos = 0;
            for (y = 0; y < LV_H; y++)
                for (x = 0; x < LV_W; x++)
                    if (ld.cell[y][x] >= C_LASER_U && ld.cell[y][x] <= C_LASER_L) nlas++;
            if (g.nballs) pos += snprintf(l4 + pos, sizeof l4 - (size_t)pos, "BALLS x%d  ", g.nballs);
            if (g.npatrol) pos += snprintf(l4 + pos, sizeof l4 - (size_t)pos, "PATROLS x%d  ", g.npatrol);
            if (nlas) snprintf(l4 + pos, sizeof l4 - (size_t)pos, "LASERS x%d", nlas);
            if (l4[0]) splash[ns++] = l4;
        }
        format_mods(&ld.mods, l3, sizeof l3, 1);
        if (l3[0]) splash[ns++] = l3;
        splash[ns++] = plat_using_pad() ? "PRESS A  (X in-game for hints)"
                                        : "PRESS ENTER  (H in-game for hints)";
        banner_wait(&g, ld.title, ns, splash, NULL);

        r = play_level(&g, ld.title, &ld);
        if (r == PL_QUIT || r == PL_SAVED) break;
        if (r == PL_WIN_ALL) {
            scores_endless_record(wave, g.score);
            break;
        }
        if (r == PL_WON) {
            char s1[48];
            const char *won[4];
            int nw = 0, rec;
            score = g.score;
            lives = g.lives;
            rec = scores_endless_record(wave, score);
            if (rec) scores_endless_load(&best_wave, &best_score);
            snprintf(s1, sizeof s1, "WAVE %d CLEAR!   SCORE %ld", wave, score);
            won[nw++] = rec ? "NEW ENDLESS RECORD!" : "WAVE COMPLETE!";
            won[nw++] = s1;
            won[nw++] = plat_using_pad() ? "A: next wave" : "ENTER: next wave";
            banner_wait(&g, ld.title, nw, won, NULL);
            wave++;
        } else {
            lives--;
            if (lives <= 0) {
                char s1[48];
                const char *over[3];
                scores_endless_record(wave - 1, score);
                snprintf(s1, sizeof s1, "REACHED WAVE %d   SCORE %ld", wave, score);
                over[0] = "ENDLESS GAME OVER";
                over[1] = s1;
                over[2] = plat_using_pad() ? "A: back to menu" : "ENTER: back to menu";
                sfx_play(SFX_OVER);
                banner_wait(&g, ld.title, 3, over, NULL);
                break;
            } else {
                show_life_lost(&g, ld.title, lives,
                               plat_using_pad() ? "A: retry wave" : "ENTER: retry wave");
            }
        }
    }
    testing = 0;
    if (!windowed()) ui_zoom(-1);
}

static void draw_versus_frame(const Game *games, int nplayers, int my_id,
                              const char *title, long tick,
                              int n, const char **lines)
{
    int cols, rows;

    cv_begin();
    cols = cv_w();
    rows = cv_h();
    scr_clear(&full, cols - 2, rows - 2);
    render_versus(&full, games, nplayers, my_id, title, tick);
    if (n > 0) render_banner(&full, n, lines);
    crt_draw(&full, 1, 1, &game_fx);
    cv_flip();
}

void session_versus(NetConn *nc, const LevelData *ld)
{
    Game games[NET_MAX_PLAYERS];
    Game *me;
    Game undo_buf[UNDO_MAX];
    int nplayers = nc->nplayers >= 2 && nc->nplayers <= NET_MAX_PLAYERS ? nc->nplayers : 2;
    int my_id = nc->my_id >= 0 && nc->my_id < nplayers ? nc->my_id : 0;
    int undo_n = 0, i;
    long last, last_draw = 0, last_net = 0, last_move = 0, tick = 0;
    char result_buf[64] = "";
    const char *result_msg = NULL;

    ui_zoom(1);
    crt_reset();
    for (i = 0; i < nplayers; i++)
        game_start_level(&games[i], 1, ld, START_LIVES, 0);
    me = &games[my_id];

    /* Synchronized ready-up across all 2..4 players */
    {
        char hdr[48], rdy_line[48];
        const char *intro[4];
        const char *wait_msg[3];
        int ready_mask = 0, full_mask = (1 << nplayers) - 1;
        long t0 = 0;

        snprintf(hdr, sizeof hdr, "LAN RACE - %d PLAYERS (YOU = P%d)", nplayers, my_id + 1);
        intro[0] = hdr;
        intro[1] = ld->title;
        intro[2] = "FIRST TO RESCUE 4 BIRDS WINS!";
        intro[3] = plat_using_pad() ? "PRESS A TO READY UP (B CANCEL)"
                                    : "PRESS ENTER TO READY UP (ESC CANCEL)";
        wait_msg[0] = "READY!";
        wait_msg[2] = plat_using_pad() ? "B cancel" : "ESC cancel";

        for (;;) {
            NetSnap snaps[8];
            int k, nr, rc = 0;

            if (plat_interrupted()) { net_close(nc); ui_zoom(-1); return; }
            nr = net_poll_snaps(nc, snaps, 8);
            if (nr < 0) {
                result_msg = "OPPONENTS DISCONNECTED";
                goto end_race;
            }
            for (i = 0; i < nr; i++) {
                int pid = snaps[i].player_id;
                if (pid >= 0 && pid < nplayers) {
                    ready_mask |= 1 << pid;
                    if (pid != my_id) net_unpack_game(&snaps[i], ld, &games[pid]);
                }
            }
            if ((ready_mask & full_mask) == full_mask) goto start_race;
            for (i = 0; i < nplayers; i++) if (ready_mask & (1 << i)) rc++;
            snprintf(rdy_line, sizeof rdy_line, "WAITING FOR PLAYERS (%d / %d READY)...",
                     rc, nplayers);
            wait_msg[1] = rdy_line;
            if (ready_mask & (1 << my_id))
                draw_versus_frame(games, nplayers, my_id, ld->title, t0++, 3, wait_msg);
            else
                draw_versus_frame(games, nplayers, my_id, ld->title, t0++, 4, intro);
            while ((k = plat_key()) != K_NONE) {
                if (k == K_ESC) {
                    result_msg = "YOU LEFT THE RACE";
                    goto end_race;
                }
                if (!(ready_mask & (1 << my_id)) && (k == K_ENTER || k == ' ')) {
                    NetSnap s0;
                    ready_mask |= 1 << my_id;
                    net_pack_game(me, &s0);
                    if (!net_send_snap_reliable(nc, &s0)) {
                        result_msg = "OPPONENTS DISCONNECTED";
                        goto end_race;
                    }
                    if ((ready_mask & full_mask) == full_mask) goto start_race;
                }
            }
            plat_sleep(UI_TICK);
        }
    }

start_race:
    last = plat_now();
    for (;;) {
        long now;
        int k, nr, alive_others = 0;
        NetSnap snap, snaps[12];

        if (plat_interrupted()) break;
        while ((k = plat_key()) != K_NONE) {
            now = plat_now();
            if (k == 'c' || k == 'C') toggle_theme();
            else if (k == 'm' || k == 'M') toggle_sound();
            else if (k == K_ESC) {
                result_msg = "YOU LEFT THE RACE";
                goto end_race;
            } else if (me->lives > 0) {
                handle_play_key(me, k, now, &last_move, undo_buf, &undo_n);
            }
        }

        now = plat_now();
        if (now - last > 200) last = now - 200;
        if (me->lives > 0) {
            game_update(me, now - last);
            play_events(me);
            me->ev = 0;
        }
        last = now;

        if (me->state == GS_WON) {
            net_pack_game(me, &snap);
            net_send_snap_reliable(nc, &snap);
            sfx_play(SFX_WIN);
            result_msg = "YOU WIN THE RACE!";
            break;
        }
        if (me->lives > 0 && (me->state == GS_DEAD || me->state == GS_TIMEUP)) {
            me->lives--;
            if (me->lives <= 0) {
                net_pack_game(me, &snap);
                net_send_snap_reliable(nc, &snap);
                sfx_play(SFX_OVER);
                if (nplayers == 2) {
                    result_msg = "OUT OF LIVES - OPPONENT WINS!";
                    break;
                }
            } else {
                game_start_level(me, 1, ld, me->lives, 0);
                undo_n = 0;
            }
        }

        if (now - last_net >= 50) {
            net_pack_game(me, &snap);
            net_send_snap(nc, &snap);
            last_net = now;
        }

        nr = net_poll_snaps(nc, snaps, 12);
        if (nr < 0) {
            result_msg = "ALL OPPONENTS DISCONNECTED";
            break;
        }
        for (i = 0; i < nr; i++) {
            int pid = snaps[i].player_id;
            if (pid >= 0 && pid < nplayers && pid != my_id) {
                net_unpack_game(&snaps[i], ld, &games[pid]);
                if (games[pid].state == GS_WON) {
                    sfx_play(SFX_OVER);
                    snprintf(result_buf, sizeof result_buf,
                             "PLAYER %d WINS THE RACE!", pid + 1);
                    result_msg = result_buf;
                    goto end_race;
                }
            }
        }
        for (i = 0; i < nplayers; i++)
            if (i != my_id && (games[i].lives > 0 || games[i].state == GS_PLAY))
                alive_others++;
        if (alive_others == 0 && me->lives > 0) {
            sfx_play(SFX_WIN);
            result_msg = "ALL OPPONENTS OUT - YOU WIN!";
            break;
        }
        if (alive_others == 0 && me->lives <= 0) {
            result_msg = "EVERYONE RAN OUT OF LIVES!";
            break;
        }

        if (now - last_draw >= UI_TICK) {
            draw_versus_frame(games, nplayers, my_id, ld->title, tick++, 0, NULL);
            last_draw = now;
        }
        plat_sleep(5);
    }

end_race:
    if (result_msg) {
        const char *end[2];
        end[0] = result_msg;
        end[1] = plat_using_pad() ? "PRESS A" : "PRESS ENTER";
        for (;;) {
            int k;
            if (plat_interrupted()) break;
            draw_versus_frame(games, nplayers, my_id, ld->title, tick++, 2, end);
            while ((k = plat_key()) != K_NONE)
                if (k == K_ENTER || k == ' ' || k == K_ESC) goto done_race;
            plat_sleep(UI_TICK);
        }
    }
done_race:
    net_close(nc);
    ui_zoom(-1);
}
