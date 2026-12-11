/*
 * platform.h - everything that differs between Windows and Linux/macOS:
 * raw keyboard, terminal size, timing and output.
 */
#ifndef PLATFORM_H
#define PLATFORM_H

#include <stddef.h>

/* key codes: printable keys use their ASCII value */
enum { K_NONE = -1, K_BACK = 8, K_TAB = 9, K_ENTER = 13, K_ESC = 27,
       K_UP = 256, K_DOWN, K_LEFT, K_RIGHT, K_CTRL_S, K_OTHER };

/* Prepare the terminal (raw keys, alternate screen, hidden cursor).
 * IN  want_cols, want_rows : window size we would like (may be refused). */
void plat_init(int want_cols, int want_rows);

/* OUT cols, rows : current terminal size. */
void plat_size(int *cols, int *rows);

/* IN ms : pause for this many milliseconds. */
void plat_sleep(int ms);

/* RETURN a monotonic clock in milliseconds. */
long plat_now(void);

/* RETURN the next key code (see enum above) or K_NONE. Never blocks. */
int plat_key(void);

/* RETURN 1 if the most recent input came from a controller, 0 for keyboard. */
int plat_using_pad(void);

/* RETURN 1 once Ctrl+C has been pressed. */
int plat_interrupted(void);

/* IN buf, n : bytes sent to the terminal, then flushed. */
void plat_write(const char *buf, size_t n);

/* Ring the terminal bell. */
void plat_beep(void);

/* Create a folder if it does not exist yet. RETURN 1 if it exists now. */
int plat_mkdir(const char *path);

#endif
