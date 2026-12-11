/* canvas.c - see canvas.h */
#include <stdio.h>
#include <string.h>
#include "canvas.h"
#include "platform.h"

typedef struct { char ch; unsigned char fg; } Px;

static Px cur[CV_MAXH][CV_MAXW];    /* the frame being drawn        */
static Px prev[CV_MAXH][CV_MAXW];   /* what the terminal shows now  */
static char out[CV_MAXW * CV_MAXH * 14 + CV_MAXH * 16 + 64];
static int W = 80, H = 24, ox = 0, oy = 0;
static int old_w = 0, old_h = 0, forced = 1;
static int bg_col = -1;

void cv_bg(int bg)
{
    if (bg != bg_col) {
        bg_col = bg;
        forced = 1;
    }
}

void cv_begin(void)
{
    int c, r, x, y;

    plat_size(&c, &r);
    if (c > CV_MAXW) c = CV_MAXW;
    if (r > CV_MAXH) r = CV_MAXH;
    if (c != old_w || r != old_h) {         /* resized: redraw everything */
        old_w = c;
        old_h = r;
        forced = 1;
    }
    W = c;
    H = r;
    ox = oy = 0;
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++) {
            cur[y][x].ch = ' ';
            cur[y][x].fg = 0;
        }
}

int cv_w(void) { return W; }
int cv_h(void) { return H; }

void cv_origin(int x, int y) { ox = x; oy = y; }

void cv_ink(int y, int x, char ch, int fg)
{
    y += oy;
    x += ox;
    if (y >= 0 && y < H && x >= 0 && x < W) {
        cur[y][x].ch = ch;
        cur[y][x].fg = (unsigned char)fg;
    }
}

void cv_text(int y, int x, int fg, const char *s)
{
    for (; *s; s++, x++) cv_ink(y, x, *s, fg);
}

void cv_art(int y, int x, int fg, const char *s)
{
    for (; *s; s++, x++)
        if (*s != ' ') cv_ink(y, x, *s, fg);
}

void cv_fill(int y, int x, int w, int fg, char ch)
{
    for (; w > 0; w--, x++) cv_ink(y, x, ch, fg);
}

/* two pixels look the same on screen */
static int same(Px a, Px b)
{
    return a.ch == b.ch && (a.ch == ' ' || a.fg == b.fg);
}

void cv_flip(void)
{
    int x, y, n = 0;

    if (forced) {                           /* wipe the terminal */
        if (bg_col >= 0) n += sprintf(out + n, "\x1b[0;48;5;%dm\x1b[2J", bg_col);
        else n += sprintf(out + n, "\x1b[0m\x1b[2J");
        for (y = 0; y < CV_MAXH; y++)
            for (x = 0; x < CV_MAXW; x++) {
                prev[y][x].ch = ' ';
                prev[y][x].fg = 0;
            }
        forced = 0;
    }
    if (bg_col >= 0) n += sprintf(out + n, "\x1b[48;5;%dm", bg_col);
    for (y = 0; y < H; y++) {
        int first = -1, last = -1, color = -1;

        for (x = 0; x < W; x++)
            if (!same(cur[y][x], prev[y][x])) {
                if (first < 0) first = x;
                last = x;
            }
        if (first < 0) continue;
        n += sprintf(out + n, "\x1b[%d;%dH", y + 1, first + 1);
        for (x = first; x <= last; x++) {
            Px p = cur[y][x];
            if (p.ch != ' ' && p.fg != color) {
                color = p.fg;
                n += sprintf(out + n, "\x1b[38;5;%dm", color);
            }
            out[n++] = p.ch;
            prev[y][x] = p;
        }
    }
    n += sprintf(out + n, "\x1b[0m");
    plat_write(out, (size_t)n);
}
