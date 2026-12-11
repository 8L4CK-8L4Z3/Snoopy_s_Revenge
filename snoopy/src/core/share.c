/* share.c - see share.h */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "share.h"
#include "platform.h"

#define SHARE_DIR "shared"
#define SHARE_EXT ".snoopy"
#define BODY_MAX 300            /* the biggest possible code, as bytes */

/* what the mask byte says is present, in this order */
enum { M_FOG, M_TIME, M_BALL, M_BLINK, M_PATROL, M_REVERSE };

/* ------------------------------------------------------------- checksum */

/* CRC-16/CCITT: it catches any single damaged character and any short burst */
static unsigned crc16(const unsigned char *p, size_t n)
{
    unsigned crc = 0xFFFF;
    size_t i;
    int b;

    for (i = 0; i < n; i++) {
        crc ^= (unsigned)p[i] << 8;
        for (b = 0; b < 8; b++)
            crc = crc & 0x8000 ? ((crc << 1) ^ 0x1021) & 0xFFFF : (crc << 1) & 0xFFFF;
    }
    return crc;
}

/* --------------------------------------------------------------- base 64 */

static const char URL64[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
static const char STD64[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/* RETURN the length written. alphabet decides URL-safe or standard,
 * pad : 1 to end with '=' */
static size_t b64_encode(const unsigned char *in, size_t n, char *out,
                         const char *alphabet, int pad)
{
    size_t i, o = 0;

    for (i = 0; i < n; i += 3) {
        unsigned v = (unsigned)in[i] << 16;
        if (i + 1 < n) v |= (unsigned)in[i + 1] << 8;
        if (i + 2 < n) v |= in[i + 2];
        out[o++] = alphabet[(v >> 18) & 63];
        out[o++] = alphabet[(v >> 12) & 63];
        if (i + 1 < n) out[o++] = alphabet[(v >> 6) & 63]; else if (pad) out[o++] = '=';
        if (i + 2 < n) out[o++] = alphabet[v & 63]; else if (pad) out[o++] = '=';
    }
    out[o] = 0;
    return o;
}

/* RETURN the 6-bit value (0..63) of URL-safe base64 char c, or -1 if invalid. */
static int b64_value(char c)
{
    const char *p = strchr(URL64, c);
    return c && p ? (int)(p - URL64) : -1;
}

/* RETURN the number of bytes, or -1 for a bad character or length */
static int b64_decode(const char *in, unsigned char *out, size_t max)
{
    size_t n = strlen(in), i, o = 0;
    unsigned acc = 0;
    int bits = 0;

    while (n > 0 && in[n - 1] == '=') n--;      /* padding is optional */
    if (n % 4 == 1) return -1;
    for (i = 0; i < n; i++) {
        int v = b64_value(in[i]);
        if (v < 0) return -1;
        acc = (acc << 6) | (unsigned)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            if (o >= max) return -1;
            out[o++] = (unsigned char)((acc >> bits) & 0xFF);
        }
    }
    return (int)o;
}

/* ---------------------------------------------------------------- encode */

static int mod_value(const Mods *m, int which)
{
    switch (which) {
    case M_FOG: return m->fog;
    case M_TIME: return m->time_s;
    case M_BALL: return m->ball_ms;
    case M_BLINK: return m->blink_ms;
    case M_PATROL: return m->patrol_ms;
    default: return m->reverse;
    }
}

int share_encode(const LevelData *ld, char *code, size_t size)
{
    unsigned char b[BODY_MAX];
    size_t n = 0, pl = strlen(ld->password), tl = strlen(ld->title);
    int i, mask = 0, run, kind;
    unsigned crc;

    if (size < SHARE_CODE_MAX || pl > 15 || tl > 39) return 0;
    for (i = 0; i <= M_REVERSE; i++)
        if (mod_value(&ld->mods, i)) mask |= 1 << i;
    b[n++] = (unsigned char)mask;
    for (i = 0; i < M_REVERSE; i++)
        if (mask & (1 << i)) {
            int v = mod_value(&ld->mods, i);
            if (v > 65535) v = 65535;
            b[n++] = (unsigned char)(v >> 8);
            b[n++] = (unsigned char)(v & 255);
        }
    b[n++] = (unsigned char)pl;
    memcpy(b + n, ld->password, pl);
    n += pl;
    b[n++] = (unsigned char)tl;
    memcpy(b + n, ld->title, tl);
    n += tl;

    /* the 200 cells, row by row; three or more equal cells become one
     * token with a repeat count: kind | 0x80, then the count */
    for (i = 0; i < LV_W * LV_H; i += run) {
        kind = ld->cell[i / LV_W][i % LV_W];
        for (run = 1; i + run < LV_W * LV_H && run < 255 &&
                      ld->cell[(i + run) / LV_W][(i + run) % LV_W] == kind; run++) { }
        if (run >= 3) {
            b[n++] = (unsigned char)(kind | 0x80);
            b[n++] = (unsigned char)run;
        } else {
            int k;
            for (k = 0; k < run; k++) b[n++] = (unsigned char)kind;
        }
    }
    crc = crc16(b, n);
    b[n++] = (unsigned char)(crc >> 8);
    b[n++] = (unsigned char)(crc & 255);

    strcpy(code, SHARE_PREFIX);
    b64_encode(b, n, code + strlen(SHARE_PREFIX), URL64, 0);
    return 1;
}

/* ---------------------------------------------------------------- decode */

static void fail(char *why, size_t size, const char *text)
{
    if (why && size) snprintf(why, size, "%s", text);
}

/* A password: letters, digits, _ and - (what the editor allows).
 * A title: any printable text, but it may not start with # or @, which the
 * level file reader treats as a comment or a modifier. */
static int clean_text(const unsigned char *p, int n, int is_title, char *out)
{
    int i;

    for (i = 0; i < n; i++) {
        int ok = is_title ? p[i] >= 32 && p[i] < 127
                          : isalnum(p[i]) || p[i] == '_' || p[i] == '-';
        if (!ok) return 0;
        out[i] = (char)p[i];
    }
    out[n] = 0;
    return n > 0 && !(is_title && (p[0] == '#' || p[0] == '@'));
}

int share_decode(const char *code, LevelData *ld, char *why, size_t size)
{
    unsigned char b[BODY_MAX];
    char text[SHARE_CODE_MAX + 8];
    size_t pre = strlen(SHARE_PREFIX);
    int n, pos = 0, i, mask, cells = 0, len;
    unsigned crc;

    /* spaces and line breaks (a code copied from a chat) are ignored */
    for (i = 0, len = 0; code[i]; i++)
        if (!isspace((unsigned char)code[i])) {
            if (len >= (int)sizeof text - 1) { fail(why, size, "that text is too long for a code"); return 0; }
            text[len++] = code[i];
        }
    text[len] = 0;
    if (strncmp(text, SHARE_PREFIX, pre) != 0) {
        fail(why, size, "that is not a Snoopy level code");
        return 0;
    }
    n = b64_decode(text + pre, b, sizeof b);
    if (n < 8) { fail(why, size, "the code is damaged or incomplete"); return 0; }
    crc = crc16(b, (size_t)n - 2);
    if (crc != (((unsigned)b[n - 2] << 8) | b[n - 1])) {
        fail(why, size, "the code is damaged or incomplete");
        return 0;
    }
    n -= 2;                                     /* the body, without the checksum */

    memset(ld, 0, sizeof *ld);
    mask = b[pos++];
    if (mask >= 1 << (M_REVERSE + 1)) { fail(why, size, "the level data is invalid"); return 0; }
    for (i = 0; i < M_REVERSE; i++)
        if (mask & (1 << i)) {
            int v;
            if (pos + 2 > n) { fail(why, size, "the level data is invalid"); return 0; }
            v = (b[pos] << 8) | b[pos + 1];
            pos += 2;
            switch (i) {
            case M_FOG: ld->mods.fog = v; break;
            case M_TIME: ld->mods.time_s = v; break;
            case M_BALL: ld->mods.ball_ms = v; break;
            case M_BLINK: ld->mods.blink_ms = v; break;
            default: ld->mods.patrol_ms = v; break;
            }
        }
    ld->mods.reverse = (mask >> M_REVERSE) & 1;

    for (i = 0; i < 2; i++) {                   /* password, then title */
        int l, max = i == 0 ? 15 : 39;
        if (pos >= n) { fail(why, size, "the level data is invalid"); return 0; }
        l = b[pos++];
        if (l < 1 || l > max || pos + l > n ||
            !clean_text(b + pos, l, i == 1, i == 0 ? ld->password : ld->title)) {
            fail(why, size, "the level data is invalid");
            return 0;
        }
        pos += l;
    }
    for (i = 0; ld->password[i]; i++)
        ld->password[i] = (char)toupper((unsigned char)ld->password[i]);

    while (pos < n && cells < LV_W * LV_H) {    /* the cells */
        int tok = b[pos++], kind = tok & 0x3F, run = 1, k;
        if (tok & 0x40) { fail(why, size, "the level data is invalid"); return 0; }
        if (tok & 0x80) {
            if (pos >= n) { fail(why, size, "the level data is invalid"); return 0; }
            run = b[pos++];
        }
        if (kind >= C_FILE_COUNT || run < 1 || cells + run > LV_W * LV_H) {
            fail(why, size, "the level data is invalid");
            return 0;
        }
        for (k = 0; k < run; k++, cells++)
            ld->cell[cells / LV_W][cells % LV_W] = (unsigned char)kind;
    }
    if (cells != LV_W * LV_H || pos != n) {
        fail(why, size, "the level data is invalid");
        return 0;
    }
    return level_check(ld, why, size);          /* the rules of the game */
}

/* ----------------------------------------------------------------- files */

int share_export(const LevelData *ld, char *path, size_t size)
{
    char code[SHARE_CODE_MAX], stem[24], head[SHARE_CODE_MAX + 300];
    int i, n = 0;

    if (!share_encode(ld, code, sizeof code)) return 0;
    for (i = 0; ld->password[i] && n < 15; i++)     /* a safe file name */
        stem[n++] = isalnum((unsigned char)ld->password[i]) || ld->password[i] == '-'
                        ? ld->password[i] : '_';
    if (n == 0) stem[n++] = 'L';
    stem[n] = 0;
    if (!plat_mkdir(SHARE_DIR)) return 0;
    snprintf(path, size, SHARE_DIR "/%s" SHARE_EXT, stem);
    snprintf(head, sizeof head,
             "# Snoopy's Revenge - shared level: %.39s\n"
             "# To play it: PLAY > IMPORT LEVEL, then type this file's name\n"
             "# (the file goes in the shared/ folder), or paste the code below.\n"
             "# code: %s\n", ld->title, code);
    return level_write(path, ld, head);
}

/* RETURN 1 if the file at path can be opened for reading, 0 otherwise. */
static int exists(const char *path)
{
    FILE *f = fopen(path, "r");
    if (f) fclose(f);
    return f != NULL;
}

int share_import(const char *text, LevelData *ld, char *why, size_t size)
{
    char name[100], path[160];
    size_t a = 0, b = strlen(text);
    static const char *const FORMS[] = { "%s", SHARE_DIR "/%s",
                                         SHARE_DIR "/%s" SHARE_EXT, "%s" SHARE_EXT };
    size_t i;

    while (a < b && isspace((unsigned char)text[a])) a++;
    while (b > a && isspace((unsigned char)text[b - 1])) b--;
    if (a == b) { fail(why, size, "nothing was typed"); return 0; }
    if (strncmp(text + a, SHARE_PREFIX, strlen(SHARE_PREFIX)) == 0)
        return share_decode(text + a, ld, why, size);

    if (b - a >= sizeof name) { fail(why, size, "that file name is too long"); return 0; }
    memcpy(name, text + a, b - a);
    name[b - a] = 0;
    for (i = 0; i < sizeof FORMS / sizeof FORMS[0]; i++) {
        snprintf(path, sizeof path, FORMS[i], name);
        if (exists(path)) {
            if (level_load_file(path, ld)) return 1;
            fail(why, size, level_error());
            return 0;
        }
    }
    fail(why, size, "no such file (put it in the shared/ folder)");
    return 0;
}

int share_add(LevelData *ld, int *number)
{
    int n = level_count() + 1, i;
    char base[16];

    if (n > MAX_LEVELS) return 0;
    snprintf(base, sizeof base, "%s", ld->password);
    for (i = 2; level_password_taken(ld->password, 0); i++) {
        char suffix[12];
        int room;
        if (i > 999) return 0;                      /* cannot find a free one */
        snprintf(suffix, sizeof suffix, "%d", i);
        room = 15 - (int)strlen(suffix);
        snprintf(ld->password, sizeof ld->password, "%.*s%s", room, base, suffix);
    }
    if (!level_save(n, ld)) return 0;
    *number = n;
    return 1;
}

void share_copy(const char *text)
{
    char b64[SHARE_PACK_MAX * 2], seq[SHARE_PACK_MAX * 2 + 16];
    size_t n = strlen(text);

    if (n > SHARE_PACK_MAX) return;
    b64_encode((const unsigned char *)text, n, b64, STD64, 1);
    snprintf(seq, sizeof seq, "\x1b]52;c;%s\x07", b64);
    plat_write(seq, strlen(seq));
}

int share_pack_encode(const LevelData *lds, int count, char *code, size_t size)
{
    size_t pos = 0, pfx = strlen(SHARE_PREFIX);
    int i;

    if (count < 1 || count > SHARE_PACK_MAX_LEVELS || size < 16) return 0;
    pos = (size_t)snprintf(code, size, "%s", SHARE_PACK_PREFIX);
    for (i = 0; i < count; i++) {
        char one[SHARE_CODE_MAX];
        size_t len;
        if (!share_encode(&lds[i], one, sizeof one)) return 0;
        len = strlen(one + pfx);
        if (pos + (i > 0 ? 1 : 0) + len + 1 > size) return 0;
        if (i > 0) code[pos++] = '.';
        memcpy(code + pos, one + pfx, len);
        pos += len;
        code[pos] = 0;
    }
    return 1;
}

int share_pack_decode(const char *code, LevelData *lds, int max_levels,
                      int *count, char *why, size_t size)
{
    char clean[SHARE_PACK_MAX + 8];
    size_t pfx = strlen(SHARE_PACK_PREFIX), spfx = strlen(SHARE_PREFIX), clen = 0;
    const char *p;
    int n = 0;

    /* strip spaces and line breaks so wrapped pack codes from chat still work */
    for (; *code; code++)
        if (!isspace((unsigned char)*code)) {
            if (clen >= sizeof clean - 1) {
                fail(why, size, "pack code is too long");
                return 0;
            }
            clean[clen++] = *code;
        }
    clean[clen] = 0;
    if (strncmp(clean, SHARE_PACK_PREFIX, pfx) != 0) {
        fail(why, size, "not a pack code (must start with SNPK1-)");
        return 0;
    }
    p = clean + pfx;
    while (*p) {
        const char *dot = strchr(p, '.');
        size_t len = dot ? (size_t)(dot - p) : strlen(p);
        char one[SHARE_CODE_MAX];
        if (n >= max_levels) {
            fail(why, size, "too many levels in this pack");
            return 0;
        }
        if (len == 0 || spfx + len >= sizeof one) {
            fail(why, size, "damaged level in pack");
            return 0;
        }
        memcpy(one, SHARE_PREFIX, spfx);
        memcpy(one + spfx, p, len);
        one[spfx + len] = 0;
        if (!share_decode(one, &lds[n], why, size)) return 0;
        n++;
        if (!dot) break;
        p = dot + 1;
    }
    if (n == 0) {
        fail(why, size, "empty level pack");
        return 0;
    }
    *count = n;
    return 1;
}
