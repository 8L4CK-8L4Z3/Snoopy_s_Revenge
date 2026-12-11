/* ui.c - see ui.h */
#include <stdlib.h>
#include "ui.h"
#include "canvas.h"
#include "platform.h"
#include "room.h"

int ui_skipping = 0, ui_quit = 0, ui_can_skip = 0;

static Screen mon;
static int room_x = 0, room_y = 0, room_visible = 0;

Screen *ui_mon(void) { return &mon; }

/* how many rows of the room fit in this terminal */
static int room_height(int rows)
{
    return rows >= ROOM_H ? ROOM_H : rows >= 29 ? 29 : rows >= 23 ? 23 : 21;
}

/* draw the room (hardware only, no glass content) at the right place */
static void draw_room_scene(void)
{
    int cols = cv_w(), rows = cv_h(), h = room_height(rows);

    room_x = (cols - ROOM_W) / 2;           /* negative: sides are cropped */
    room_y = (rows - h) / 2;
    cv_origin(room_x, room_y);
    room_draw(h);
    cv_origin(0, 0);
}

void ui_present(void)
{
    static const CrtFx in_room = { 1, 1, 1, 0 };
    static const CrtFx bare = { 1, 1, 0, 1 };
    int cols, rows;

    cv_begin();
    cols = cv_w();
    rows = cv_h();
    room_visible = cols >= 62 && rows >= 21;
    mon.w = MON_W;
    mon.h = MON_H;

    if (room_visible) {
        draw_room_scene();
        if (room.monitor_on)
            crt_draw(&mon, room_x + MON_X, room_y + MON_Y, &in_room);
    } else if (room.monitor_on) {           /* terminal too small: bare tube */
        crt_draw(&mon, (cols - MON_W) / 2, (rows - MON_H) / 2, &bare);
    }
    cv_flip();
}

int ui_key(void)
{
    int k = plat_key();
    if (k != K_NONE) room_tap(k);
    return k;
}

void ui_frame(int ms)
{
    int t;

    if (plat_interrupted()) exit(0);
    if (ui_skipping || ui_quit) return;
    ui_present();
    for (t = 0; t < ms; t += UI_STEP) {
        int k = ui_key();
        if (k == 'q' || k == 'Q' || k == K_ESC) { ui_quit = 1; return; }
        if (ui_can_skip && (k == K_ENTER || k == ' ')) {
            ui_skipping = 1;
            return;
        }
        if (k == 'c' || k == 'C') crt_next_phosphor();
        plat_sleep(UI_STEP);
        if (plat_interrupted()) exit(0);
        if (t % UI_TICK == UI_TICK - UI_STEP) ui_present();
    }
}

/* one frame of the zoom: the room, and a rectangle full of static on top */
static void zoom_frame(int x0, int y0, int w0, int h0, double t)
{
    static const char dust[] = ".:-=+*#%@";
    int cols, rows, x, y, rx, ry, rw, rh;
    double e = t * t * (3 - 2 * t);                 /* smooth start and end */

    cv_begin();
    cols = cv_w();
    rows = cv_h();
    draw_room_scene();
    rx = x0 + (int)((0 - x0) * e);
    ry = y0 + (int)((0 - y0) * e);
    rw = w0 + (int)((cols - w0) * e);
    rh = h0 + (int)((rows - h0) * e);

    for (y = 0; y < rh; y++)
        for (x = 0; x < rw; x++) {
            int edge = y == 0 || y == rh - 1 || x == 0 || x == rw - 1;
            char c = ' ';
            if (edge) c = (y == 0 || y == rh - 1) ? '-' : '|';
            else if (rand() % 100 < 12 + (int)(50 * e))
                c = dust[rand() % (int)(sizeof dust - 1)];
            cv_ink(ry + y, rx + x, c, crt_color(edge ? 1 : rand() % 4));
        }
    cv_flip();
}

void ui_zoom(int dir)
{
    int i, steps = 16;

    ui_present();                                   /* learn where things are */
    if (!room_visible) {                            /* no room: just a flash */
        for (i = 0; i < 6; i++) {
            zoom_frame(0, 0, cv_w(), cv_h(), 1.0);
            plat_sleep(30);
        }
        return;
    }
    for (i = 0; i <= steps; i++) {
        double t = (double)i / steps;
        zoom_frame(room_x + MON_X, room_y + MON_Y, MON_W, MON_H,
                   dir > 0 ? t : 1.0 - t);
        plat_sleep(35);
    }
    crt_reset();
}
