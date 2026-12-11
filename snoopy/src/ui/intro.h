/*
 * intro.h - the animated boot sequence shown on the PC's CRT:
 * power button, ENSET BIOS, Arch Linux terminal, scrolling credits, and the
 * switch-off at the end.
 */
#ifndef INTRO_H
#define INTRO_H

/* Play power-on, BIOS and Arch Linux terminal boot. ENTER/SPACE/A skips ahead,
 * Q/ESC/B quits. RETURN 0 normally, 1 if the viewer asked to quit. */
int intro_boot(void);

/* Play the celebratory winner animation on the monitor (after beating all
 * base game levels, or from the debug menu). ENTER/SPACE/ESC skips ahead. */
void intro_win(void);

/* Roll the credits on the monitor (after the last level, or from the menu).
 * ENTER/SPACE/ESC ends them early. */
void intro_credits(void);

/* The CRT collapses to a dot and the PC powers off. */
void intro_shutdown(void);

#endif
