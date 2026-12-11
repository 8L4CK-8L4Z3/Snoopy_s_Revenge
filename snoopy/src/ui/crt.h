/*
 * crt.h - the "picture tube": turns a clean grid of characters into
 * something that looks like a glowing phosphor screen (scanlines, flicker,
 * afterimages, a rolling refresh bar, jitter, degauss wobble).
 */
#ifndef CRT_H
#define CRT_H

#define SCR_W 230
#define SCR_H 66

/* A logical screen: what the game wants to show, before the CRT effects.
 * lv is the brightness of each character, 0 (faint) to 5 (blazing). */
typedef struct {
    int w, h;
    char ch[SCR_H][SCR_W];
    unsigned char lv[SCR_H][SCR_W];
    unsigned char cl[SCR_H][SCR_W];     /* colour class of each character */
} Screen;

/* Colour classes. In the colour theme each class has its own 6-step ramp;
 * in the phosphor themes the class is ignored (everything is one colour). */
enum { CL_TEXT, CL_HERO, CL_BALL, CL_BIRD, CL_BREAK, CL_CRATE, CL_ARROW,
       CL_TRAP, CL_WALL, CL_BLINK, CL_FRAME, CL_FLOOR, CL_BOOM, CL_ICE, CL_DOOR,
       CL_COUNT };

/* Set the colour class used by the next scr_* writes (reset by scr_clear).
 * IN cls : CL_*   OUT : the previous class. */
int scr_pen(int cls);

typedef struct {
    int ghost;      /* 1 = fading afterimages                     */
    int jitter;     /* 1 = occasional horizontal tearing          */
    int corners;    /* 1 = rounded corners drawn over the glass   */
    int ring;       /* 1 = a bezel drawn around the screen        */
} CrtFx;

/* Empty the screen and set its size. IN w, h : size (clamped). */
void scr_clear(Screen *s, int w, int h);

/* IN s : screen   y, x : position   lv : brightness   str : text.
 * Spaces are written too (they erase). Clipped to the screen. */
void scr_text(Screen *s, int y, int x, int lv, const char *str);

/* Like scr_text but spaces are transparent. */
void scr_art(Screen *s, int y, int x, int lv, const char *str);

/* Centre str on row y. */
void scr_center(Screen *s, int y, int lv, const char *str);

/* Write one character. */
void scr_set(Screen *s, int y, int x, char ch, int lv);

/* A box with a border, interior cleared. IN y, x, w, h : outer size. */
void scr_box(Screen *s, int y, int x, int w, int h, int lv);

/* Cycle colour palette -> green -> amber -> white -> colour-blind -> light. */
void crt_next_phosphor(void);

/* Choose the active theme. IN t : 0 palette, 1 green, 2 amber, 3 white,
 * 4 colour-blind, 5 light. */
void crt_set_theme(int t);

/* RETURN the active theme index (0..5). */
int crt_get_theme(void);

/* RETURN the display name of theme index t (0..5). */
const char *crt_theme_name(int t);

/* Colour of palette entry lv (0..5) in the current theme (green when the
 * theme is the colour palette: the PC hardware stays phosphor). */
int crt_color(int lv);

/* Forget the afterimages (call when switching screens). */
void crt_reset(void);

/* Start a degauss wobble. IN strength : 0..30 */
void crt_wobble(int strength);

/* Draw the screen on the canvas.
 * IN s : screen   ox, oy : canvas position of its top-left character
 *    fx : effects to apply */
void crt_draw(const Screen *s, int ox, int oy, const CrtFx *fx);

#endif
