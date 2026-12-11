/* room.c - see room.h */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "room.h"
#include "canvas.h"
#include "crt.h"
#include "platform.h"

/* xterm-256 colours */
enum {
    HI = 230, BODY = 187, SHADE = 144, DEEP = 101, EDGE = 95, NIGHT = 238,
    RED = 203, AMBER = 214, LIME = 83, BLUE = 75, STEAM = 245
};

RoomState room;
static int lit_key = 0;
static long lit_until = 0;

void room_tap(int key)
{
    lit_key = key;
    lit_until = plat_now() + 160;
}

/* left wall, filling, right wall */
static void slab(int y, int x, int w, int color, char l, char mid, char r)
{
    cv_fill(y, x, w, color, mid);
    cv_ink(y, x, l, color);
    cv_ink(y, x + w - 1, r, color);
}

/* Draw the dark glass and window reflection of a switched-off monitor. */
static void room_dark_glass(void)
{
    cv_art(MON_Y, MON_X, EDGE, "/-");
    cv_art(MON_Y, MON_X + 52, EDGE, "-\\");
    cv_art(MON_Y + 15, MON_X, EDGE, "\\-");
    cv_art(MON_Y + 15, MON_X + 52, EDGE, "-/");
    /* soft reflection of a window */
    cv_art(MON_Y + 1, MON_X + 38, 110, "_.--------._");
    cv_art(MON_Y + 2, MON_X + 37, 153, "/ ////  |  //\\");
    cv_art(MON_Y + 3, MON_X + 37, 110, "|////   |    :|");
    cv_art(MON_Y + 4, MON_X + 37, 67, "|//-----+----:|");
    cv_art(MON_Y + 5, MON_X + 37, 67, "|/      |   .:|");
    cv_art(MON_Y + 6, MON_X + 38, 60, "'-..____|..-'");
    cv_art(MON_Y + 13, MON_X + 4, 23, ".:::..");
    cv_art(MON_Y + 14, MON_X + 3, 23, ":::::::::....");
}

/* wall decorations: the screen's light, a floppy disk, a coffee mug */
static void draw_decor(void)
{
    int i, x, y;

    if (room.monitor_on)
        for (y = 1; y < 16; y++)
            for (i = 1; i < 8; i++) {
                int chance = 46 - i * 6 - abs(y - 9) * 3;
                if ((y * 31 + i * 17) % 40 < chance) {
                    char ch = i < 3 ? ':' : '.';
                    int color = crt_color(i < 4 ? 1 : 0);
                    cv_ink(y, 9 - i, ch, color);
                    cv_ink(y, 70 + i, ch, color);
                }
            }

    cv_art(16, 1, BLUE, " _____ ");
    cv_art(17, 1, BLUE, "| |#| |");
    cv_art(18, 1, BLUE, "|  _  |");
    cv_art(19, 1, BLUE, "| (_) |");
    cv_art(20, 1, BLUE, "|[___]|");
    cv_text(21, 1, STEAM, "DISK 1");

    x = (int)(plat_now() / 250 % 2);
    cv_art(14, 73 + x, STEAM, "( (");
    cv_art(15, 74 - x, STEAM, ") )");
    cv_art(16, 72, RED, "._____.");
    cv_art(17, 72, RED, "|     |]");
    cv_art(18, 72, RED, "|SNOOPY]");
    cv_art(19, 72, RED, "|     |'");
    cv_art(20, 72, RED, "'-----'");
}

/* Draw the CRT monitor casing, recessed bezel, logo, and swivel stand. */
static void draw_monitor(void)
{
    const int mx = 9, mw = 62;
    int y;

    slab(0, mx, mw, HI, '.', '_', '.');
    for (y = 1; y <= 19; y++) {
        slab(y, mx, mw, BODY, '|', ' ', '|');
        cv_ink(y, mx + 1, ':', HI);
        cv_ink(y, mx + mw - 3, ':', SHADE);
        cv_ink(y, mx + mw - 2, ';', DEEP);
    }
    slab(20, mx, mw, DEEP, '\'', '=', '\'');

    /* recessed bezel */
    slab(MON_Y - 1, MON_X - 1, MON_W + 2, DEEP, '.', '-', '.');
    for (y = MON_Y; y < MON_Y + MON_H; y++) {
        cv_ink(y, MON_X - 1, '|', DEEP);
        cv_ink(y, MON_X + MON_W, '|', HI);
    }
    slab(MON_Y + MON_H, MON_X - 1, MON_W + 2, HI, '\'', '-', '\'');

    /* the glass: blank here, crt.c draws it when the monitor is on */
    if (!room.monitor_on) {
        for (y = 0; y < MON_H; y++) cv_fill(MON_Y + y, MON_X, MON_W, NIGHT, ' ');
        room_dark_glass();
    }

    cv_text(19, mx + 4, BLUE, "[ENSET]");
    cv_text(19, mx + 13, EDGE, "SyncView 14");
    cv_text(19, mx + 29, DEEP, "|||||||");
    cv_text(19, mx + 42, EDGE, "(-) (+)  PWR");
    cv_text(19, mx + 55, room.power_led ? LIME : EDGE,
            room.power_led ? "[*]" : "[ ]");

    cv_text(21, 29, SHADE, "\\::::::;;;;;;;;;;;;/");
    cv_text(22, 24, BODY, "(______________________________)");
}

/* Draw the beige 486 desktop case, vents, floppy drive, and power/HDD LEDs. */
static void draw_case(void)
{
    const int x = 4, w = 72;
    int y;

    slab(23, x, w, HI, '.', '_', '.');
    for (y = 24; y <= 27; y++) {
        slab(y, x, w, BODY, '|', ' ', '|');
        cv_ink(y, x + w - 3, ':', SHADE);
        cv_ink(y, x + w - 2, ';', DEEP);
        cv_text(y, x + 3, DEEP, "|||||||||");               /* vents */
    }
    slab(28, x, w, DEEP, '\'', '=', '\'');

    cv_text(24, x + 16, SHADE, ".---------.");
    cv_text(25, x + 16, SHADE, "|         |");
    cv_text(25, x + 19, BLUE, "ENSET");
    cv_text(26, x + 16, SHADE, "'---------'");
    cv_text(27, x + 18, EDGE, "486 DX2");

    cv_text(24, x + 34, DEEP, ".----------------.");
    cv_text(25, x + 34, DEEP, "|  ====[__]====  |");
    cv_text(26, x + 34, DEEP, "'----------------'");
    cv_text(25, x + 49, room.disk_led ? AMBER : EDGE, room.disk_led ? "#" : "o");
    cv_text(27, x + 36, EDGE, "3.5\" 1.44MB");

    cv_text(24, x + 57, EDGE, "PWR  HDD");
    cv_text(25, x + 57, room.power_led ? LIME : EDGE,
            room.power_led ? "(*)" : "( )");
    cv_text(25, x + 62, room.disk_led ? AMBER : EDGE,
            room.disk_led ? "(*)" : "( )");
    cv_text(26, x + 57, room.button_in ? DEEP : HI,
            room.button_in ? " [_] " : "[(|)]");
}

/* does the key cap with this label light up right now? */
static int key_is_lit(const char *l, int len)
{
    int k = lit_key;

    if (plat_now() >= lit_until) return 0;
    if (k == ' ') return len > 5 && strstr(l, "SPACE") != NULL;
    if (k == K_ENTER) return len == 5 && strncmp(l, "Enter", 5) == 0;
    if (k == K_ESC) return len == 2 && strncmp(l, "Es", 2) == 0;
    if (k == K_BACK) return len == 2 && strncmp(l, "Bk", 2) == 0;
    if (k == K_TAB) return len == 3 && strncmp(l, "Tab", 3) == 0;
    if (k == K_UP) return len == 1 && l[0] == '^';
    if (k == K_DOWN) return len == 1 && l[0] == 'v';
    if (k == K_LEFT) return len == 1 && l[0] == '<';
    if (k == K_RIGHT) return len == 1 && l[0] == '>';
    if (k > 32 && k < 128) return len == 1 && toupper(k) == l[0];
    return 0;
}

/* one keyboard row; a lit key shows as [#] */
static void key_row(int y, int x, const char *s)
{
    int i = 0, n = (int)strlen(s);

    while (i < n) {
        const char *end;
        if (s[i] == '[' && i + 2 <= n && (end = strchr(s + i + 2, ']'))) {
            int len = (int)(end - (s + i + 1)), lit = key_is_lit(s + i + 1, len);
            int j;
            cv_ink(y, x + i, '[', lit ? AMBER : DEEP);
            for (j = 1; j <= len; j++)
                cv_ink(y, x + i + j, lit ? '#' : s[i + j], lit ? AMBER : HI);
            cv_ink(y, x + i + len + 1, ']', lit ? AMBER : DEEP);
            i += len + 2;
        } else {
            cv_ink(y, x + i, s[i], SHADE);
            i++;
        }
    }
}

/* Draw the 6-row mechanical keyboard with live key-press highlighting. */
static void draw_keyboard(void)
{
    static const char *rows[6][3] = {
        { "[Es] [F1][F2][F3][F4] [F5][F6][F7][F8]", "[Ps][Sl][Pa]", "" },
        { "[`][1][2][3][4][5][6][7][8][9][0][-][=][Bk]", "[In][Hm][Pu]",
          "[7][8][9]" },
        { "[Tab][Q][W][E][R][T][Y][U][I][O][P][[][]][\\]", "[De][En][Pd]",
          "[4][5][6]" },
        { "[Caps][A][S][D][F][G][H][J][K][L][;]['][Enter]", "", "[1][2][3]" },
        { "[Shift][Z][X][C][V][B][N][M][,][.][/][Shift]", "    [^]",
          "[ 0  ][.]" },
        { "[Ctl]    [Alt][     SPACE     ][Alt]    [Ctl]", "[<][v][>]", "" }
    };
    char line[128];
    int i;

    for (i = 0; i < 6; i++) {
        int y = 29 + i, x = i < 3 ? 3 - i : 0;       /* slight perspective */
        slab(y, x, ROOM_W - 2 * x, BODY, '/', ' ', '\\');
        snprintf(line, sizeof line, "%-48s%-13s%s",
                 rows[i][0], rows[i][1], rows[i][2]);
        key_row(y, 4, line);
    }
    slab(35, 0, ROOM_W, DEEP, '\'', '_', '\'');
    cv_text(29, 66, room.kb_leds ? LIME : EDGE,
            room.kb_leds ? "* * *" : "o o o");
    cv_fill(36, 2, ROOM_W - 4, NIGHT, '"');                 /* shadow */
}

void room_draw(int height)
{
    draw_decor();
    draw_monitor();
    if (height >= 29) draw_case();
    if (height >= 37) draw_keyboard();
}
