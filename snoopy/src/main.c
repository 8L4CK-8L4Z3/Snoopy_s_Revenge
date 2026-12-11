/*
 * main.c - Snoopy's Revenge
 *
 * A beige 90s PC boots in your terminal (ENSET BIOS + Arch Linux),
 * shows the menu on its CRT, then zooms into the screen to play.
 *
 * Run:  ./snoopy              full intro
 *       ./snoopy --skip-intro go straight to the menu
 */
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "crt.h"
#include "intro.h"
#include "menu.h"
#include "platform.h"
#include "room.h"
#include "settings.h"
#include "sfx.h"

#define WANT_COLS 112   /* window size requested at start: room for full-size
                           sprites and 2-to-4-player LAN race layouts */
#define WANT_ROWS 38

int main(int argc, char **argv)
{
    int skip = argc > 1 && strcmp(argv[1], "--skip-intro") == 0;

    srand((unsigned)time(NULL));
    plat_init(WANT_COLS, WANT_ROWS);
    sfx_init();
    settings_load();
    crt_set_theme(settings.theme);
    sfx_set_enabled(settings.sound);

    if (skip) {
        room.monitor_on = room.power_led = room.kb_leds = 1;
    } else if (intro_boot()) {          /* the viewer pressed Q during the intro */
        intro_shutdown();
        return 0;
    }
    menu_run();
    intro_shutdown();
    return 0;
}
