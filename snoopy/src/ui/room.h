/*
 * room.h - the beige 90s PC drawn in ASCII: monitor, swivel stand, desktop
 * case, keyboard, and the little things around it. The CRT glass itself is
 * drawn by crt.c, this module draws everything around it.
 */
#ifndef ROOM_MODULE_H
#define ROOM_MODULE_H

#define ROOM_W 80       /* whole picture              */
#define ROOM_H 37
#define MON_X 13        /* glass position in the room */
#define MON_Y 2
#define MON_W 54        /* glass size (what menus use) */
#define MON_H 16

typedef struct {
    int monitor_on;     /* 0 = dark glass with a reflection */
    int power_led, disk_led, kb_leds, button_in;
} RoomState;

extern RoomState room;

/* Draw the hardware at the canvas origin (see cv_origin).
 * IN height : how much of the picture fits: 21, 23, 29 or 37 rows. */
void room_draw(int height);

/* Light the key that produces this key code for a moment.
 * IN key : a plat_key() code or an ASCII character. */
void room_tap(int key);

#endif
