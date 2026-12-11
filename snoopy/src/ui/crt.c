/* crt.c - see crt.h */
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "crt.h"
#include "canvas.h"

static const unsigned char PHOS[3][6] = {     /* faint -> blazing */
    {  22,  28,  34,  40,  83, 194 },         /* green */
    {  58,  94, 136, 178, 220, 230 },         /* amber */
    { 238, 241, 246, 250, 254, 231 }          /* white */
};
/* the colour theme: ramps per class, faint -> blazing */
static const unsigned char RAMP[CL_COUNT][6] = {
    {  22,  28,  34,  40,  83, 194 },   /* CL_TEXT  green        */
    { 240, 246, 250, 253, 255, 231 },   /* CL_HERO  snoopy white */
    {  53,  89, 125, 162, 199, 213 },   /* CL_BALL  magenta      */
    {  58, 100, 142, 178, 220, 227 },   /* CL_BIRD  yellow       */
    {  52,  94, 130, 166, 208, 215 },   /* CL_BREAK orange       */
    {  58,  94, 137, 180, 216, 223 },   /* CL_CRATE tan          */
    {  23,  30,  37,  44,  51, 159 },   /* CL_ARROW cyan         */
    {  52,  88, 124, 160, 196, 210 },   /* CL_TRAP  red          */
    { 236, 239, 242, 245, 248, 252 },   /* CL_WALL  steel        */
    {  54,  55,  92,  99, 141, 183 },   /* CL_BLINK purple       */
    {  22,  28,  34,  40,  83, 194 },   /* CL_FRAME green        */
    { 237, 238, 239, 240, 242, 244 },   /* CL_FLOOR dim grey     */
    {  88, 124, 166, 202, 208, 226 },   /* CL_BOOM  fire         */
    {  60,  67,  74,  81, 123, 195 },   /* CL_ICE   pale blue    */
    {  22,  29,  36,  72, 114, 157 }    /* CL_DOOR  teal green   */
};
/* colour-blind-friendly theme (Okabe-Ito-inspired high-contrast 256-colour ramps) */
static const unsigned char RAMP_CB[CL_COUNT][6] = {
    {  24,  31,  38,  45,  81, 159 },   /* CL_TEXT  sky blue     */
    { 242, 247, 251, 254, 255, 231 },   /* CL_HERO  bright white */
    {  90, 127, 164, 200, 207, 219 },   /* CL_BALL  vivid pink   */
    {  94, 136, 178, 220, 226, 229 },   /* CL_BIRD  gold/yellow  */
    {  94, 130, 166, 208, 214, 221 },   /* CL_BREAK orange       */
    {  58,  95, 138, 180, 216, 223 },   /* CL_CRATE warm tan     */
    {  25,  32,  39,  75, 117, 159 },   /* CL_ARROW azure blue   */
    {  18,  20,  21,  27,  33,  75 },   /* CL_TRAP  deep blue    */
    { 237, 240, 243, 246, 249, 253 },   /* CL_WALL  neutral grey */
    {  54,  55,  92,  99, 141, 183 },   /* CL_BLINK purple       */
    {  24,  31,  38,  45,  81, 159 },   /* CL_FRAME sky blue     */
    { 237, 238, 239, 240, 242, 244 },   /* CL_FLOOR dim grey     */
    {  94, 130, 172, 208, 220, 231 },   /* CL_BOOM  amber-white  */
    {  60,  67,  74,  81, 123, 195 },   /* CL_ICE   pale blue    */
    {  25,  31,  37,  44,  51, 123 }    /* CL_DOOR  cyan         */
};
/* light-background vibrant CRT theme (saturated 256-colour inks on white 231) */
static const unsigned char RAMP_LIGHT[CL_COUNT][6] = {
    { 114,  77,  41,  35,  34,  28 },   /* CL_TEXT  vivid CRT green  */
    { 248, 245, 241, 237, 234,  16 },   /* CL_HERO  crisp charcoal   */
    { 213, 206, 200, 199, 163, 162 },   /* CL_BALL  electric magenta */
    { 221, 220, 214, 178, 172, 136 },   /* CL_BIRD  sunny gold       */
    { 215, 209, 208, 202, 166, 166 },   /* CL_BREAK bright orange    */
    { 216, 179, 173, 166, 130, 130 },   /* CL_CRATE warm copper      */
    {  81,  45,  39,  38,  31,  30 },   /* CL_ARROW vivid cyan-teal  */
    { 210, 203, 197, 196, 160, 160 },   /* CL_TRAP  vivid crimson    */
    { 146, 103,  67,  60,  24,  23 },   /* CL_WALL  cobalt steel     */
    { 183, 177, 135, 129,  93,  92 },   /* CL_BLINK vivid purple     */
    { 114,  77,  41,  35,  34,  28 },   /* CL_FRAME vivid CRT green  */
    { 254, 252, 250, 151, 108,  65 },   /* CL_FLOOR soft mint-grey   */
    { 220, 214, 208, 202, 196, 160 },   /* CL_BOOM  fiery orange-red */
    { 159, 117,  75,  39,  33,  27 },   /* CL_ICE   bright azure     */
    { 120,  84,  48,  42,  36,  29 }    /* CL_DOOR  vivid jade       */
};
static int theme = 0;                   /* 0 colour, 1 green, 2 amber, 3 white, 4 colour-blind, 5 light */
static int pen = CL_TEXT;
static long ticks = 0;
static int wobble = 0;
static char ghost[SCR_H][SCR_W];
static unsigned char ghostc[SCR_H][SCR_W];
static unsigned char glow[SCR_H][SCR_W];

void scr_clear(Screen *s, int w, int h)
{
    s->w = w > SCR_W ? SCR_W : w;
    s->h = h > SCR_H ? SCR_H : h;
    memset(s->ch, ' ', sizeof s->ch);
    memset(s->lv, 0, sizeof s->lv);
    memset(s->cl, 0, sizeof s->cl);
    pen = CL_TEXT;
}

void scr_set(Screen *s, int y, int x, char ch, int lv)
{
    if (y >= 0 && y < s->h && x >= 0 && x < s->w) {
        s->ch[y][x] = ch;
        s->lv[y][x] = (unsigned char)lv;
        s->cl[y][x] = (unsigned char)pen;
    }
}

void scr_text(Screen *s, int y, int x, int lv, const char *str)
{
    for (; *str; str++, x++) scr_set(s, y, x, *str, lv);
}

void scr_art(Screen *s, int y, int x, int lv, const char *str)
{
    for (; *str; str++, x++)
        if (*str != ' ') scr_set(s, y, x, *str, lv);
}

void scr_center(Screen *s, int y, int lv, const char *str)
{
    scr_text(s, y, (s->w - (int)strlen(str)) / 2, lv, str);
}

void scr_box(Screen *s, int y, int x, int w, int h, int lv)
{
    int i, j;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++) {
            int edge_y = (j == 0 || j == h - 1), edge_x = (i == 0 || i == w - 1);
            char c = ' ';
            if (edge_y && edge_x) c = '+';
            else if (edge_y) c = '-';
            else if (edge_x) c = '|';
            scr_set(s, y + j, x + i, c, lv);
        }
}

void crt_set_theme(int t)
{
    theme = t < 0 || t > 5 ? 0 : t;
    cv_bg(theme == 5 ? 231 : -1);
}
int crt_get_theme(void) { return theme; }
const char *crt_theme_name(int t)
{
    static const char *names[6] = { "COLOUR PALETTE", "GREEN PHOSPHOR",
                                    "AMBER PHOSPHOR", "WHITE PHOSPHOR",
                                    "COLOUR-BLIND",   "LIGHT THEME" };
    return names[t < 0 || t > 5 ? 0 : t];
}

int scr_pen(int cls) { int old = pen; pen = cls; return old; }

void crt_next_phosphor(void) { crt_set_theme((theme + 1) % 6); }

/* Map colour class cls and brightness lv (0..5) to an xterm-256 index for the active theme. */
static int crt_color_cl(int cls, int lv)
{
    int c = cls < 0 || cls >= CL_COUNT ? 0 : cls;
    lv = lv < 0 ? 0 : lv > 5 ? 5 : lv;
    if (theme == 0) return RAMP[c][lv];
    if (theme == 4) return RAMP_CB[c][lv];
    if (theme == 5) return RAMP_LIGHT[c][lv];
    return PHOS[theme - 1][lv];
}

int crt_color(int lv)
{
    lv = lv < 0 ? 0 : lv > 5 ? 5 : lv;
    if (theme == 5) return RAMP_LIGHT[CL_TEXT][lv];
    return PHOS[(theme >= 1 && theme <= 3) ? theme - 1 : 0][lv];
}
void crt_reset(void) { memset(glow, 0, sizeof glow); }
void crt_wobble(int strength) { wobble = strength; }

/* put a bezel around the rectangle, just outside of it */
static void draw_ring(int ox, int oy, int w, int h)
{
    int i, c = crt_color(1);

    for (i = 0; i < w; i++) {
        cv_ink(oy - 1, ox + i, '-', c);
        cv_ink(oy + h, ox + i, '-', c);
    }
    for (i = 0; i < h; i++) {
        cv_ink(oy + i, ox - 1, '|', c);
        cv_ink(oy + i, ox + w, '|', c);
    }
    cv_ink(oy - 1, ox - 1, '/', c);
    cv_ink(oy - 1, ox + w, '\\', c);
    cv_ink(oy + h, ox - 1, '\\', c);
    cv_ink(oy + h, ox + w, '/', c);
}

void crt_draw(const Screen *s, int ox, int oy, const CrtFx *fx)
{
    int beam = (int)(ticks % (s->h + 10));          /* rolling refresh bar */
    int flicker = rand() % 23 == 0;
    int tear = fx->jitter && rand() % 31 == 0 ? rand() % s->h : -1;
    int x, y;

    ticks++;
    for (y = 0; y < s->h; y++) {
        int shift = tear == y ? 1 : 0;
        int busy = 0;

        /* rows with real text keep their picture clean and readable */
        for (x = 0; x < s->w; x++)
            if (isalnum((unsigned char)s->ch[y][x])) busy = 1;
        if (wobble > 0)
            shift += (int)floor(sin(y * 0.9 + ticks * 1.7) * wobble / 4.0 + 0.5);

        for (x = 0; x < s->w; x++) {
            int from = x - shift;
            char ch = from >= 0 && from < s->w ? s->ch[y][from] : ' ';
            int level = 0, cls = CL_TEXT;

            if (ch != ' ') {                        /* lit phosphor */
                level = s->lv[y][from];
                if (y & 1) level--;                 /* scanlines */
                if (y == beam) level++;
                cls = s->cl[y][from];
                ghost[y][x] = ch;
                ghostc[y][x] = (unsigned char)cls;
                glow[y][x] = 3;
            } else if (fx->ghost && !busy && glow[y][x] > 1) {
                glow[y][x]--;                       /* fading afterimage */
                ch = ghost[y][x];
                cls = ghostc[y][x];
                level = glow[y][x] - 1;
            } else {                                /* empty glass */
                glow[y][x] = 0;
                if (!busy && y == beam) {
                    if (x % 2 == 0) ch = '-';
                } else if (!busy && (y & 1) && x % 4 == 1) {
                    ch = '.';
                }
            }
            if (x < 2 || x >= s->w - 2) level--;    /* darker at the edges */
            if (flicker) level--;
            cv_ink(oy + y, ox + x, ch, crt_color_cl(cls, level));
        }
    }

    if (fx->corners) {                              /* rounded tube corners */
        static const char tl[2] = { '/', '-' }, tr[2] = { '-', '\\' };
        static const char bl[2] = { '\\', '-' }, br[2] = { '-', '/' };
        int i;
        for (i = 0; i < 2; i++) {                   /* only over empty glass */
            if (s->ch[0][i] == ' ') cv_ink(oy, ox + i, tl[i], 95);
            if (s->ch[0][s->w - 2 + i] == ' ')
                cv_ink(oy, ox + s->w - 2 + i, tr[i], 95);
            if (s->ch[s->h - 1][i] == ' ')
                cv_ink(oy + s->h - 1, ox + i, bl[i], 95);
            if (s->ch[s->h - 1][s->w - 2 + i] == ' ')
                cv_ink(oy + s->h - 1, ox + s->w - 2 + i, br[i], 95);
        }
    }
    if (fx->ring) draw_ring(ox, oy, s->w, s->h);
    if (wobble > 0) wobble--;
}
