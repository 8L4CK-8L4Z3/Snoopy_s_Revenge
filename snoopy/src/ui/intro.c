/* intro.c - see intro.h */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "intro.h"
#include "crt.h"
#include "platform.h"
#include "room.h"
#include "settings.h"
#include "sfx.h"
#include "sprites.h"
#include "ui.h"

/* ===== EDIT HERE: the credits ===== */
typedef struct { int heading; const char *text; } CreditLine;
static const CreditLine CREDITS[] = {
    { 1, "* SNOOPY'S REVENGE *" },
    { 0, "" },
    { 1, "CREATED BY" },
    { 1, "TH3C0D1NGT34M" },
    { 0, "" },
    { 1, "THE TEAM" },
    { 0, "Ilyasse Bourzigui" },
    { 0, "Yassir Belhou" },
    { 0, "Mohamed El Maimouni" },
    { 0, "Mohamed El Qadi" },
    { 0, "" },
    { 1, "DESIGN, CODE & ART" },
    { 0, "TH3C0D1NGT34M" },
    { 0, "" },
    { 0, "Inspired by Snoopy's Magic Show" },
    { 0, "" },
    { 0, "Powered by ENSET BIOS" },
    { 0, "" },
    { 1, "THANK YOU FOR PLAYING" }
};
#define NCREDITS ((int)(sizeof CREDITS / sizeof CREDITS[0]))

/* brightness levels used on the monitor */
#define NORMAL 2
#define BRIGHT 4

/* Monitor drawing shorthands targeting ui_mon(). */
static void cls(void) { scr_clear(ui_mon(), MON_W, MON_H); }
static void put(int y, int x, const char *s) { scr_text(ui_mon(), y, x, NORMAL, s); }
static void put_hi(int y, int x, const char *s) { scr_text(ui_mon(), y, x, BRIGHT, s); }
static void center(int y, const char *s) { scr_center(ui_mon(), y, NORMAL, s); }
static void center_hi(int y, const char *s) { scr_center(ui_mon(), y, BRIGHT, s); }

/* Ring the terminal bell unless the intro is being skipped or quit. */
static void beep(void)
{
    if (!ui_skipping && !ui_quit) plat_beep();
}

/* type a command one key at a time, lighting the keys */
static void type_text(int y, int x, const char *s)
{
    char one[2] = { 0, 0 };

    for (; *s; s++, x++) {
        one[0] = *s;
        put(y, x, one);
        put(y, x + 1, "_");
        room_tap((unsigned char)*s);
        ui_frame(110 + rand() % 90);
    }
    put(y, x, " ");
    room_tap(K_ENTER);
    ui_frame(400);
}

/* Fill ui_mon() with CRT static noise at percentage density (0..100). */
static void noise(int density)
{
    static const char chars[] = ".:-=+*#%@";
    Screen *s = ui_mon();
    int x, y;

    for (y = 0; y < s->h; y++)
        for (x = 0; x < s->w; x++)
            if (rand() % 100 < density)
                scr_set(s, y, x, chars[rand() % (int)(sizeof chars - 1)],
                        rand() % 5 ? 1 : 4);
}

/* Boot scene 1: power button press, keyboard LED test, CRT warm-up and degauss. */
static void scene_power_on(void)
{
    Screen *s = ui_mon();
    int i, x, y;

    cls();
    room.monitor_on = room.power_led = room.disk_led = room.kb_leds = 0;
    ui_frame(1500);

    room.button_in = 1;                     /* click! */
    ui_frame(250);
    room.button_in = 0;
    room.power_led = 1;
    ui_frame(350);
    for (i = 0; i < 3; i++) {               /* keyboard self test */
        room.kb_leds = 1; ui_frame(120);
        room.kb_leds = 0; ui_frame(120);
    }

    room.monitor_on = 1;                    /* the CRT warms up */
    crt_reset();
    for (i = 0; i <= MON_W / 2; i += 3) {   /* a line grows... */
        cls();
        for (x = MON_W / 2 - i; x < MON_W / 2 + i; x++)
            scr_set(s, MON_H / 2, x, '=', 5);
        ui_frame(30);
    }
    for (i = 1; i <= MON_H / 2; i++) {      /* ...and opens into static */
        cls();
        noise(65);
        for (y = 0; y < MON_H; y++)
            if (y < MON_H / 2 - i || y >= MON_H / 2 + i)
                for (x = 0; x < MON_W; x++) scr_set(s, y, x, ' ', 0);
        ui_frame(50);
    }
    for (i = 50; i >= 0; i -= 10) {
        cls();
        noise(i);
        ui_frame(60);
    }
    cls();
    crt_wobble(22);                         /* degauss: bwoing */
    center_hi(7, "E N S E T");
    center(9, "S Y N C V I E W");
    ui_frame(1400);
    cls();
    ui_frame(300);
}

/* Boot scene 2: ENSET BIOS POST, RAM counter, and drive detection. */
static void scene_bios(void)
{
    static const char spin[] = "|/-\\";
    static const char *dev[4][2] = {
        { "Primary Master ..... ", "ENSET HDD 420MB" },
        { "Primary Slave ...... ", "None" },
        { "Floppy Drive A ..... ", "1.44MB 3.5in" },
        { "Sound Card ......... ", "8-bit at 220h" }
    };
    char buf[MON_W + 1];
    int i, j, mem;

    cls();
    put_hi(0, 3, " ___  _  _  ___  ___  _____");
    put_hi(1, 3, "| __|| \\| |/ __|| __||_   _|");
    scr_text(ui_mon(), 2, 3, BRIGHT, "| _| | .` |\\__ \\| _|   | |");
    scr_text(ui_mon(), 3, 3, BRIGHT, "|___||_|\\_||___/|___|  |_|");
    put_hi(1, 36, "ENERGY SAVER");
    put_hi(4, 1, "ENSET Modular BIOS v4.51   (C) 1992 ENSET");
    put(15, 1, plat_using_pad() ? "A: skip   B: quit" : "ENTER/SPACE: skip   Q/ESC: quit");
    beep();
    ui_frame(900);

    put(6, 1, "CPU : 486DX2 at 66 MHz");
    ui_frame(400);
    for (mem = 0; mem <= 8192; mem += 128) {
        snprintf(buf, sizeof buf, "Memory Test : %5dK", mem);
        put(7, 1, buf);
        ui_frame(25);
    }
    put_hi(7, 23, "OK");
    ui_frame(400);

    for (i = 0; i < 4; i++) {
        put(9 + i, 1, dev[i][0]);
        for (j = 0; j < 10; j++) {
            char c[2] = { spin[j % 4], 0 };
            put_hi(9 + i, 22, c);
            room.disk_led = j % 2;
            ui_frame(70);
        }
        put_hi(9 + i, 22, dev[i][1]);
    }
    room.disk_led = 0;
    put(13, 1, "Keyboard ........... ");
    room.kb_leds = 1;
    ui_frame(400);
    put_hi(13, 22, "Detected");
    put(15, 1, "Press DEL to enter SETUP       ");
    ui_frame(1600);
    beep();
}

/* Boot scene 3: Arch Linux boot hooks, mini Arch banner, and typing "./snoopy". */
static void scene_arch(void)
{
    int i;

    cls();
    put(0, 0, ":: running early hook [udev]");
    for (i = 0; i < 8; i++) {
        room.disk_led = rand() % 2;
        ui_frame(85);
    }
    put(1, 0, ":: mounting '/dev/sda1' on real root");
    for (i = 0; i < 6; i++) {
        room.disk_led = rand() % 2;
        ui_frame(80);
    }
    room.disk_led = 0;
    put_hi(2, 0, "[  OK  ]");
    put(2, 9, "Started Sound & Gamepad Service.");
    ui_frame(300);
    put_hi(3, 0, "[  OK  ]");
    put(3, 9, "Reached target Multi-User System.");
    ui_frame(450);

    scr_pen(CL_ARROW);
    put_hi(5, 1, "     /\\     ");
    put_hi(6, 1, "    /  \\    ");
    put_hi(7, 1, "   /\\   \\   ");
    put_hi(8, 1, "  /      \\  ");
    put_hi(9, 1, " /   ,,   \\ ");
    put_hi(10, 1, "/___|  |___\\");
    scr_pen(CL_TEXT);

    put_hi(5, 16, "Arch Linux 6.12 (tty1)");
    put(6, 16, "Host : ENSET 486DX2");
    put(7, 16, "Team : TH3C0D1NGT34M");
    put(8, 16, "Shell: bash 5.2");
    put(9, 16, "Audio: PipeWire [OK]");
    ui_frame(500);

    scr_pen(CL_ARROW);
    put_hi(12, 0, "[enset@arch ~]$");
    scr_pen(CL_TEXT);
    ui_frame(450);
    type_text(12, 16, "./snoopy");
    for (i = 0; i < 10; i++) {
        room.disk_led = rand() % 2;
        ui_frame(85);
    }
    room.disk_led = 0;
}

/* celebratory winner animation: Snoopy reunites with the 4 birds + fireworks */
void intro_win(void)
{
    Screen *s = ui_mon();
    int f, i;

    if (!settings.endless_unlocked) {
        settings.endless_unlocked = 1;
        settings_save();
    }
    ui_skipping = ui_quit = 0;
    ui_can_skip = 1;
    room.monitor_on = room.power_led = room.kb_leds = 1;
    room.disk_led = 0;

    /* Phase 1: Snoopy runs toward the 4 rescued birds */
    for (f = 0; f < 18 && !ui_skipping && !ui_quit; f++) {
        cls();
        scr_pen(CL_BIRD);
        center_hi(1, "THE BIRDS ARE FREE!");
        scr_pen(CL_FLOOR);
        for (i = 0; i < MON_W; i++) scr_set(s, 13, i, '=', 2);
        /* 4 birds perched on the right */
        for (i = 0; i < 4; i++) {
            int hop = ((f + i) % 4 == 0) ? -1 : 0;
            sprite_draw(s, 11 + hop, 32 + i * 5, 1, SP_BIRD, f, 5);
        }
        /* Snoopy runs in from the left */
        sprite_draw(s, 11, 2 + f, 1, SP_SNOOPY_R, f, 5);
        scr_pen(CL_TEXT);
        ui_frame(85);
    }

    if (!ui_skipping && !ui_quit) sfx_play(SFX_WIN);

    /* Phase 2: Fireworks & celebration banner */
    for (f = 0; f < 45 && !ui_skipping && !ui_quit; f++) {
        static const char sparks[4] = { '*', '+', 'o', '.' };
        cls();
        /* animated fireworks in the upper sky */
        for (i = 0; i < 16; i++) {
            int bx = (i * 19 + 7) % (MON_W - 4) + 2;
            int by = 1 + (i * 5 + f / 3) % 5;
            scr_pen(i % 2 ? CL_BIRD : CL_ARROW);
            scr_set(s, by, bx, sparks[(f + i) % 4], 5 - ((f + i) % 3));
        }
        scr_pen(CL_BIRD);
        center_hi(2, "* CONGRATULATIONS! *");
        scr_pen(CL_HERO);
        center_hi(4, "ALL FOUR BIRDS ARE SAFE!");
        scr_pen(CL_TEXT);
        center(6, "YOU BEAT SNOOPY'S REVENGE!");

        scr_pen(CL_FLOOR);
        for (i = 0; i < MON_W; i++) scr_set(s, 13, i, '=', 2);

        /* Snoopy & the 4 birds celebrating together */
        sprite_draw(s, 11 - (f % 6 == 0 ? 1 : 0), 19, 1, SP_SNOOPY_R, f, 5);
        for (i = 0; i < 4; i++) {
            int hop = ((f + i) % 3 == 0) ? -1 : 0;
            sprite_draw(s, 11 + hop, 28 + i * 5, 1, SP_BIRD, f, 5);
        }
        scr_pen(CL_TEXT);
        center(15, plat_using_pad() ? "press A to continue" : "press ENTER to continue");
        ui_frame(95);
    }

    ui_skipping = ui_quit = 0;
    ui_can_skip = 0;
}

/* the credits roll up from the bottom of the glass */
void intro_credits(void)
{
    int offset, i;

    ui_skipping = ui_quit = 0;
    ui_can_skip = 1;
    room.monitor_on = room.power_led = room.kb_leds = 1;
    room.disk_led = 0;

    for (offset = 0; offset < NCREDITS + MON_H; offset++) {
        cls();
        for (i = 0; i < 24; i++)            /* drifting stars */
            put((i * 7 + 3) % MON_H, (i * 23 + offset * (1 + i % 2)) % MON_W,
                i % 3 ? "." : "+");
        for (i = 0; i < NCREDITS; i++) {
            int y = MON_H - offset + i;
            if (y >= 0 && y < MON_H && CREDITS[i].text[0]) {
                scr_pen(CREDITS[i].heading ? CL_BIRD : CL_HERO);
                if (CREDITS[i].heading) center_hi(y, CREDITS[i].text);
                else center(y, CREDITS[i].text);
                scr_pen(CL_TEXT);
            }
        }
        ui_frame(380);
        if (ui_skipping || ui_quit) break;
    }
    ui_skipping = ui_quit = 0;
    ui_can_skip = 0;
}

int intro_boot(void)
{
    ui_skipping = ui_quit = 0;
    ui_can_skip = 1;
    scene_power_on();
    scene_bios();
    scene_arch();
    ui_can_skip = 0;
    ui_skipping = 0;
    room.monitor_on = room.power_led = room.kb_leds = 1;
    room.disk_led = 0;
    return ui_quit;
}

void intro_shutdown(void)
{
    Screen *s = ui_mon();
    int i, x, y;

    ui_skipping = ui_quit = 0;
    ui_can_skip = 0;
    for (i = MON_H / 2; i >= 1; i--) {      /* the picture squashes flat */
        cls();
        for (y = MON_H / 2 - i; y < MON_H / 2 + i; y++)
            for (x = 0; x < MON_W; x++) scr_set(s, y, x, ':', 2);
        ui_frame(40);
    }
    for (i = MON_W / 2; i >= 0; i -= 3) {
        cls();
        for (x = MON_W / 2 - i; x < MON_W / 2 + i; x++)
            scr_set(s, MON_H / 2, x, '=', 5);
        ui_frame(30);
    }
    cls();
    scr_set(s, MON_H / 2, MON_W / 2, '@', 5);
    ui_frame(200);
    cls();
    scr_set(s, MON_H / 2, MON_W / 2, 'o', 3);
    ui_frame(200);
    cls();
    scr_set(s, MON_H / 2, MON_W / 2, '.', 1);
    ui_frame(500);
    room.monitor_on = room.power_led = room.disk_led = room.kb_leds = 0;
    ui_frame(900);
}
