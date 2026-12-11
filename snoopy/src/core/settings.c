/* settings.c - see settings.h */
#include <stdio.h>
#include <string.h>
#include "settings.h"
#include "platform.h"

#define SETTINGS_FILE "userdata/settings.txt"

Settings settings = { 0, 0, 1, 0, 0, 1 };

void settings_load(void)
{
    FILE *f = fopen(SETTINGS_FILE, "r");
    char key[32];
    int val;

    settings.theme = 0;
    settings.windowed = 0;
    settings.sound = 1;
    settings.easy_speed = 0;
    settings.endless_unlocked = 0;
    settings.show_hints = 1;
    if (f) {
        while (fscanf(f, "%31s %d", key, &val) == 2) {
            if (strcmp(key, "theme") == 0 && val >= 0 && val <= 5)
                settings.theme = val;
            else if (strcmp(key, "windowed") == 0)
                settings.windowed = val != 0;
            else if (strcmp(key, "sound") == 0)
                settings.sound = val != 0;
            else if (strcmp(key, "easy_speed") == 0)
                settings.easy_speed = val != 0;
            else if (strcmp(key, "endless_unlocked") == 0)
                settings.endless_unlocked = val != 0;
            else if (strcmp(key, "show_hints") == 0)
                settings.show_hints = val != 0;
        }
        fclose(f);
    }
}

int settings_save(void)
{
    FILE *f;
    plat_mkdir("userdata");
    f = fopen(SETTINGS_FILE, "w");

    if (!f) return 0;
    fprintf(f, "theme %d\nwindowed %d\nsound %d\neasy_speed %d\nendless_unlocked %d\nshow_hints %d\n",
            settings.theme, settings.windowed, settings.sound,
            settings.easy_speed, settings.endless_unlocked, settings.show_hints);
    fclose(f);
    return 1;
}
