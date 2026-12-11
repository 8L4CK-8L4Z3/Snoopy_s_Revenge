/*
 * settings.h - the options saved between runs (settings.txt):
 *   theme      : colour theme the game starts with (0 palette, 1 green,
 *                2 amber, 3 white, 4 colour-blind, 5 light)
 *   windowed   : 0 = full screen (zoom into the monitor and play on the whole
 *                terminal), 1 = windowed (play small, inside the PC's monitor)
 *   sound      : 1 = sound effects on (default), 0 = off
 *   easy_speed : 1 = slower balls/patrols/blinks for speed levels, 0 = normal
 */
#ifndef SETTINGS_H
#define SETTINGS_H

typedef struct {
    int theme;
    int windowed;
    int sound;
    int easy_speed;
    int endless_unlocked;
    int show_hints;
} Settings;

extern Settings settings;

/* Read userdata/settings.txt (missing file = defaults). */
void settings_load(void);

/* Write settings.txt. RETURN 1 on success. */
int settings_save(void);

#endif
