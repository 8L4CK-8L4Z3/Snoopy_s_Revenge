/* picker.c - see picker.h */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "picker.h"
#include "platform.h"

static const char ROW0[] = "ABCDEFGHIJKLM";
static const char ROW1[] = "NOPQRSTUVWXYZ";
static const char ROW2_NOSP[] = "0123456789_-";
static const char ROW2_SP[]   = "0123456789_- ";
static const char ROW2_DOT[]  = "0123456789_-.";

/* RETURN the number of selectable columns in picker row r (0..3). */
static int row_len(const Picker *p, int r)
{
    if (r == 0 || r == 1) return 13;
    if (r == 2) return p->spaces ? 13 : 12;
    return 3; /* [DEL], [OK], [CANCEL] */
}

/* RETURN the character displayed at grid position (r, c) for picker p. */
static char row_char(const Picker *p, int r, int c)
{
    if (r == 0) return ROW0[c];
    if (r == 1) return ROW1[c];
    if (p->spaces == 2) return ROW2_DOT[c];
    return p->spaces ? ROW2_SP[c] : ROW2_NOSP[c];
}

void picker_init(Picker *p, int spaces, int first)
{
    p->row = 3;
    p->col = 1; /* start on [OK] so keyboard typing + ENTER works seamlessly */
    p->spaces = spaces;
    p->first = first != 0;
}

/* Append character ch to buf (up to max chars), clearing first if p->first is set. */
static void append_ch(Picker *p, char ch, char *buf, int max)
{
    int len = (int)strlen(buf);
    if (p->first) {
        len = 0;
        buf[0] = 0;
        p->first = 0;
    }
    if (len < max) {
        buf[len++] = ch;
        buf[len] = 0;
    }
}

int picker_key(Picker *p, int k, char *buf, int max)
{
    int len = (int)strlen(buf);

    if (k == K_ESC) return -1;
    if (k == K_BACK) {
        if (len > 0) buf[--len] = 0;
        p->first = 0;
        return 0;
    }
    if (k == K_UP && plat_using_pad()) {
        p->row = (p->row + 3) % 4;
        if (p->col >= row_len(p, p->row)) p->col = row_len(p, p->row) - 1;
        return 0;
    }
    if (k == K_DOWN && plat_using_pad()) {
        p->row = (p->row + 1) % 4;
        if (p->col >= row_len(p, p->row)) p->col = row_len(p, p->row) - 1;
        return 0;
    }
    if (k == K_LEFT && plat_using_pad()) {
        int n = row_len(p, p->row);
        p->col = (p->col + n - 1) % n;
        return 0;
    }
    if (k == K_RIGHT && plat_using_pad()) {
        int n = row_len(p, p->row);
        p->col = (p->col + 1) % n;
        return 0;
    }
    if (k == K_ENTER) {
        if (!plat_using_pad()) return 1;
        if (p->row < 3) {
            append_ch(p, row_char(p, p->row, p->col), buf, max);
            return 0;
        }
        if (p->col == 0) {
            if (len > 0) buf[--len] = 0;
            p->first = 0;
            return 0;
        }
        return p->col == 1 ? 1 : -1;
    }
    if (k > 0 && k < 128 &&
        (isalnum(k) || k == '_' || k == '-' ||
         (p->spaces == 1 && (k == ' ' || k == '\'' || k == '!' || k == '?' ||
                             k == '.' || k == ':' || k == ',')) ||
         (p->spaces == 2 && k == '.'))) {
        append_ch(p, (char)k, buf, max);
        p->row = 3;
        p->col = 1; /* keep [OK] selected so ENTER submits typed text */
    }
    return 0;
}

void picker_draw(const Picker *p, Screen *s, const char *head, const char *buf, long tick)
{
    int pad = plat_using_pad();
    int w = 48, h = pad ? 14 : 8;
    int x = (s->w - w) / 2, y = (s->h - h) / 2;
    int r, c, gx, len = (int)strlen(buf);
    char shown[48];
    const char *btns[3] = { "DEL", "OK", "CANCEL" };

    if (w > s->w) w = s->w;
    if (h > s->h) h = s->h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;

    scr_box(s, y, x, w, h, 4);
    scr_pen(CL_BIRD);
    scr_center(s, y + 1, 5, head);
    scr_pen(CL_TEXT);

    if (len > 34)
        snprintf(shown, sizeof shown, "> ...%s%s", buf + len - 31, (tick / 6) % 2 ? " " : "_");
    else
        snprintf(shown, sizeof shown, "> %s%s", buf, (tick / 6) % 2 ? " " : "_");
    scr_text(s, y + 3, x + 4, 5, shown);

    if (!pad) {
        scr_center(s, y + 5, 2, "TYPE text   ENTER ok   ESC back");
        return;
    }

    gx = x + (w - 37) / 2;
    for (r = 0; r < 3; r++) {
        int n = row_len(p, r);
        for (c = 0; c < n; c++) {
            int sel = (p->row == r && p->col == c);
            char ch = row_char(p, r, c);
            char cell[4];
            if (ch == ' ') {
                snprintf(cell, sizeof cell, sel ? "[_]" : " _ ");
            } else {
                snprintf(cell, sizeof cell, sel ? "[%c]" : " %c ", ch);
            }
            if (sel) scr_pen(CL_BIRD);
            scr_text(s, y + 5 + r, gx + c * 3, sel ? 5 : 3, cell);
            if (sel) scr_pen(CL_TEXT);
        }
    }

    for (c = 0; c < 3; c++) {
        int sel = (p->row == 3 && p->col == c);
        int bx = x + 7 + c * 13;
        char btxt[12];
        snprintf(btxt, sizeof btxt, sel ? "[%s]" : " %s ", btns[c]);
        if (sel) scr_pen(CL_BIRD);
        scr_text(s, y + 9, bx, sel ? 5 : 3, btxt);
        if (sel) scr_pen(CL_TEXT);
    }

    if (p->row < 3) {
        char hint[48];
        char ch = row_char(p, p->row, p->col);
        snprintf(hint, sizeof hint, "A adds '%c'  move to [OK] to submit",
                 ch == ' ' ? '_' : ch);
        scr_center(s, y + 11, 2, hint);
    } else {
        scr_center(s, y + 11, 2, "D-pad move  A ok  B back");
    }
}
