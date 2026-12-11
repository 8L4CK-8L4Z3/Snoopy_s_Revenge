/*
 * canvas.h - a coloured character buffer the size of the terminal.
 * Everything is drawn here first; cv_flip() then sends only the cells that
 * changed since the previous frame (fast, and no flicker).
 */
#ifndef CANVAS_H
#define CANVAS_H

#define CV_MAXW 240
#define CV_MAXH 70

/* Start a frame: read the terminal size and clear the buffer. */
void cv_begin(void);

/* RETURN the usable width of the canvas (terminal columns, clamped). */
int cv_w(void);

/* RETURN the usable height of the canvas (terminal rows, clamped). */
int cv_h(void);

/* IN ox, oy : every following draw call is shifted by this offset. */
void cv_origin(int ox, int oy);

/* IN y, x : position   ch : character   fg : xterm-256 colour number.
 * Anything outside the canvas is silently clipped. */
void cv_ink(int y, int x, char ch, int fg);

/* IN s : text written from (y, x). */
void cv_text(int y, int x, int fg, const char *s);

/* Like cv_text, but spaces in s are transparent. */
void cv_art(int y, int x, int fg, const char *s);

/* IN w : number of cells filled with ch. */
void cv_fill(int y, int x, int w, int fg, char ch);

/* Set the terminal background xterm-256 colour index, or -1 for default. */
void cv_bg(int bg);

/* Send the frame to the terminal (only what changed). */
void cv_flip(void);

#endif
