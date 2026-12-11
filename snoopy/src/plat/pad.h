/*
 * pad.h - game controller support (Xbox-style layout).
 * The controller is turned into the same key codes as the keyboard, so every
 * screen of the game works with it without knowing about it:
 *     D-pad / left stick   arrows (hold to repeat)
 *     A                    ENTER  (select; in the game it breaks a block)
 *     B                    ESC    (back / menu)
 *     X or BACK            H      (hint bar)          Y   M (sound on/off)
 *     START                P      (pause)
 * Windows: XInput (loaded when the game starts, nothing to link).
 * Linux: the joystick device /dev/input/js0 (or the file named by the
 * SNOOPY_JOYSTICK environment variable).
 * Other systems: no controller support, the keyboard works as usual.
 */
#ifndef PAD_H
#define PAD_H

/* Look for a controller. Called by plat_init; a controller plugged in later is
 * found by itself. */
void pad_init(void);

/* RETURN the next key made by the controller (a K_* code or a letter), or
 * K_NONE. Never blocks. Called by plat_key when the keyboard has nothing. */
int pad_key(void);

/* RETURN 1 if a controller is connected right now. */
int pad_connected(void);

/* Question boxes (Y = yes / N = no): 1 makes A answer y and B answer n,
 * 0 gives them back their normal meaning. */
void pad_yesno(int on);

#endif
