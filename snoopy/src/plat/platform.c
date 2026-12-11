/* platform.c - see platform.h */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <time.h>
#include "platform.h"
#include "pad.h"

#ifdef _WIN32
  #include <windows.h>
  #include <direct.h>
#else
  #include <unistd.h>
  #include <termios.h>
  #include <sys/select.h>
  #include <sys/ioctl.h>
  #include <sys/stat.h>
#endif

#define KB_FIRST_MS  220        /* held movement key repeats after this... */
#define KB_REPEAT_MS  90        /* ...then at this pace (game: 80 ms gap)  */

enum {
    KB_UP    = 1 << 0,
    KB_DOWN  = 1 << 1,
    KB_LEFT  = 1 << 2,
    KB_RIGHT = 1 << 3,
    KB_W     = 1 << 4,
    KB_S     = 1 << 5,
    KB_A     = 1 << 6,
    KB_D     = 1 << 7
};

static volatile sig_atomic_t interrupted = 0;
static int resized_by_us = 0, orig_cols = 0, orig_rows = 0;
static int kb_held = 0, kb_cur = 0;     /* held movement keys, repeating one */
static long kb_next_rep = 0;
static int using_pad = 0;               /* 1 if last input came from gamepad */

#ifdef _WIN32
typedef UINT (WINAPI *TimePeriodFn)(UINT);
static HANDLE hOut, hIn;
static DWORD oldMode;
static COORD orig_buffer;
static TimePeriodFn win_time_end = NULL;
static int win_timer_on = 0;
static LARGE_INTEGER qpc_freq;
static int qpc_inited = 0;
#else
static struct termios oldTerm;
static int haveTerm = 0;
static int kitty_kb = 0;        /* 1 if terminal supports Kitty keyboard protocol */
static int kb_dup = 0;          /* suppressed synthetic-burst direction bits */
static long kb_dup_ms = 0;
#endif

#ifndef _WIN32
/* Map a movement key code (arrows or WASD) to its KB_* bit, or 0. */
static int kb_dir_bit(int k)
{
    switch (k) {
    case K_UP:    return KB_UP;
    case K_DOWN:  return KB_DOWN;
    case K_LEFT:  return KB_LEFT;
    case K_RIGHT: return KB_RIGHT;
    case 'w': case 'W': return KB_W;
    case 's': case 'S': return KB_S;
    case 'a': case 'A': return KB_A;
    case 'd': case 'D': return KB_D;
    default: return 0;
    }
}
#endif

/* Convert a KB_* bit back to its key code. */
static int kb_bit_key(int bit)
{
    switch (bit) {
    case KB_UP:    return K_UP;
    case KB_DOWN:  return K_DOWN;
    case KB_LEFT:  return K_LEFT;
    case KB_RIGHT: return K_RIGHT;
    case KB_W:     return 'w';
    case KB_S:     return 's';
    case KB_A:     return 'a';
    case KB_D:     return 'd';
    default: return K_NONE;
    }
}

/* Record a movement key press: make it the active repeating direction. */
static void kb_on_press(int bit, long now)
{
    if (!bit) return;
    kb_held |= bit;
    kb_cur = bit;
    kb_next_rep = now + KB_FIRST_MS;
}

/* Record a movement key release: fall back to any other still-held direction. */
static void kb_on_release(int bit, long now)
{
    int b;
    if (!bit) return;
    kb_held &= ~bit;
    if (kb_cur == bit) {
        kb_cur = 0;
        for (b = KB_UP; b <= KB_D; b <<= 1)
            if (kb_held & b) { kb_cur = b; break; }
        if (kb_cur) kb_next_rep = now + KB_REPEAT_MS;
    }
}

/* Emit a synthetic repeat for the active held movement key when due. */
static int kb_repeat_key(void)
{
    long now;
    if (!kb_cur) return K_NONE;
    now = plat_now();
    if (now >= kb_next_rep) {
        kb_next_rep = now + KB_REPEAT_MS;
        return kb_bit_key(kb_cur);
    }
    return K_NONE;
}

void plat_sleep(int ms)
{
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
#endif
}

long plat_now(void)
{
#ifdef _WIN32
    LARGE_INTEGER now;
    if (!qpc_inited) {
        QueryPerformanceFrequency(&qpc_freq);
        qpc_inited = 1;
    }
    if (qpc_freq.QuadPart > 0 && QueryPerformanceCounter(&now)) {
        LONGLONG s = now.QuadPart / qpc_freq.QuadPart;
        LONGLONG r = now.QuadPart % qpc_freq.QuadPart;
        return (long)(s * 1000LL + (r * 1000LL) / qpc_freq.QuadPart);
    }
    return (long)GetTickCount();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long)(ts.tv_sec * 1000L + ts.tv_nsec / 1000000L);
#endif
}

void plat_size(int *cols, int *rows)
{
    *cols = 80;
    *rows = 24;
#ifdef _WIN32
    {
        CONSOLE_SCREEN_BUFFER_INFO info;
        if (GetConsoleScreenBufferInfo(hOut, &info)) {
            *cols = info.srWindow.Right - info.srWindow.Left + 1;
            *rows = info.srWindow.Bottom - info.srWindow.Top + 1;
        }
    }
#else
    {
        struct winsize ws;
        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 &&
            ws.ws_col > 0 && ws.ws_row > 0) {
            *cols = ws.ws_col;
            *rows = ws.ws_row;
        }
    }
#endif
}

#ifdef _WIN32
/* shrink first so the buffer is never smaller than the window */
static void set_console_size(int cols, int rows, COORD buffer)
{
    SMALL_RECT tiny = { 0, 0, 0, 0 };
    SMALL_RECT win;

    win.Left = 0;
    win.Top = 0;
    win.Right = (SHORT)(cols - 1);
    win.Bottom = (SHORT)(rows - 1);
    SetConsoleWindowInfo(hOut, TRUE, &tiny);
    SetConsoleScreenBufferSize(hOut, buffer);
    SetConsoleWindowInfo(hOut, TRUE, &win);
}
#endif

/* ask for a bigger window; the terminal may refuse */
static void request_size(int want_cols, int want_rows)
{
    int cols, rows;

    plat_size(&orig_cols, &orig_rows);
    if (orig_cols >= want_cols && orig_rows >= want_rows) return;
    cols = orig_cols > want_cols ? orig_cols : want_cols;
    rows = orig_rows > want_rows ? orig_rows : want_rows;

#ifdef _WIN32
    {
        CONSOLE_SCREEN_BUFFER_INFO info;
        COORD largest, buffer;

        if (!GetConsoleScreenBufferInfo(hOut, &info)) return;
        orig_buffer = info.dwSize;
        largest = GetLargestConsoleWindowSize(hOut);
        if (largest.X <= 0 || largest.Y <= 0) return;
        if (cols > largest.X) cols = largest.X;
        if (rows > largest.Y) rows = largest.Y;
        buffer.X = (SHORT)cols;
        buffer.Y = (SHORT)rows;
        set_console_size(cols, rows, buffer);
    }
#else
    printf("\x1b[8;%d;%dt", rows, cols);
    fflush(stdout);
#endif
    resized_by_us = 1;
    plat_sleep(200);
}

#ifndef _WIN32
/* one byte from stdin, waiting at most timeout_ms; -1 if none */
static int read_byte(int timeout_ms)
{
    fd_set set;
    struct timeval tv;
    unsigned char c;

    FD_ZERO(&set);
    FD_SET(STDIN_FILENO, &set);
    tv.tv_sec = 0;
    tv.tv_usec = timeout_ms * 1000;
    if (select(STDIN_FILENO + 1, &set, NULL, NULL, &tv) > 0 &&
        read(STDIN_FILENO, &c, 1) == 1)
        return c;
    return -1;
}

/* Query whether the terminal supports the Kitty keyboard protocol (CSI ? u),
 * using DA1 (CSI c) as a sentinel so non-supporting terminals return right away. */
static void probe_kitty_kb(void)
{
    long deadline = plat_now() + 120;
    int state = 0; /* 0=idle, 1=ESC, 2=ESC[, 3=ESC[? */

    printf("\x1b[?u\x1b[c");
    fflush(stdout);
    while (plat_now() < deadline) {
        int c = read_byte(30);
        if (c < 0) break;
        if (c == 27) { state = 1; continue; }
        if (state == 1) { state = (c == '[') ? 2 : 0; continue; }
        if (state == 2) { state = (c == '?') ? 3 : 0; continue; }
        if (state == 3) {
            if (c >= 0x40 && c <= 0x7E) {
                if (c == 'u') kitty_kb = 1;
                else if (c == 'c') break;           /* DA1 arrived: done */
                state = 0;
            } else if (c < 0x20 || c > 0x3F) {
                state = 0;
            }
        }
    }
    if (kitty_kb) {
        /* flags: 1=disambiguate, 2=event types, 8=all keys as CSI, 16=text */
        printf("\x1b[>27u\x1b[?1004h");
        fflush(stdout);
    }
}

/* Parse a decimal integer starting at *p, advancing *p past digits. */
static int parse_int(const char **p, int def)
{
    int v = 0, any = 0;
    while (**p >= '0' && **p <= '9') {
        if (v < 1000000) v = v * 10 + (**p - '0');
        (*p)++;
        any = 1;
    }
    return any ? v : def;
}

/* Skip any colon-separated subparameters until ';' or end of string. */
static void skip_subparams(const char **p)
{
    while (**p && **p != ';') (*p)++;
}

/* Parse Kitty CSI parameters: field0[:...] ; mod[:ev_type] ; text_cp[:...] */
static void parse_kitty_params(const char *seq, int *p0, int *mod,
                               int *ev_type, int *text_cp)
{
    const char *p = seq;
    *p0 = 0;
    *mod = 1;
    *ev_type = 1;
    *text_cp = 0;
    if (!*p) return;
    *p0 = parse_int(&p, 0);
    skip_subparams(&p);
    if (*p != ';') return;
    p++;
    *mod = parse_int(&p, 1);
    if (*p == ':') {
        p++;
        *ev_type = parse_int(&p, 1);
    }
    skip_subparams(&p);
    if (*p != ';') return;
    p++;
    *text_cp = parse_int(&p, 0);
}
#endif

/* Restore terminal attributes, cursor, alternate screen, and original size on exit. */
static void restore_terminal(void)
{
#ifndef _WIN32
    if (kitty_kb) printf("\x1b[<u\x1b[?1004l");
    if (haveTerm) printf("\x1b[?1006l\x1b[?1000l\x1b[?1007r");
#endif
    printf("\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l");
    fflush(stdout);
    if (resized_by_us) {
#ifdef _WIN32
        set_console_size(orig_cols, orig_rows, orig_buffer);
#else
        printf("\x1b[8;%d;%dt", orig_rows, orig_cols);
        fflush(stdout);
#endif
    }
#ifdef _WIN32
    if (win_timer_on && win_time_end) {
        win_time_end(1);
        win_timer_on = 0;
    }
    SetConsoleMode(hOut, oldMode);
#else
    if (haveTerm) tcsetattr(STDIN_FILENO, TCSANOW, &oldTerm);
#endif
}

/* SIGINT handler: set the interrupted flag for graceful shutdown. */
static void on_sigint(int sig) { (void)sig; interrupted = 1; }

void plat_init(int want_cols, int want_rows)
{
#ifdef _WIN32
    hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    hIn = GetStdHandle(STD_INPUT_HANDLE);
    GetConsoleMode(hOut, &oldMode);
    /* 0x0001 = processed output, 0x0004 = ANSI escape support */
    SetConsoleMode(hOut, oldMode | 0x0001 | 0x0004);
    {
        HMODULE mm = LoadLibraryA("winmm.dll");
        FARPROC p_begin = mm ? GetProcAddress(mm, "timeBeginPeriod") : NULL;
        FARPROC p_end = mm ? GetProcAddress(mm, "timeEndPeriod") : NULL;
        TimePeriodFn win_time_begin = NULL;
        if (p_begin) memcpy(&win_time_begin, &p_begin, sizeof p_begin);
        if (p_end) memcpy(&win_time_end, &p_end, sizeof p_end);
        if (win_time_begin && win_time_begin(1) == 0) win_timer_on = 1;
    }
#else
    if (tcgetattr(STDIN_FILENO, &oldTerm) == 0) {
        struct termios t = oldTerm;
        t.c_iflag &= ~(IXON | IXOFF);
        t.c_lflag &= ~(ICANON | ECHO);
        t.c_cc[VMIN] = 0;
        t.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &t);
        haveTerm = 1;
    }
#endif
    atexit(restore_terminal);
    signal(SIGINT, on_sigint);
    request_size(want_cols, want_rows);
    /* alternate screen, hide cursor, no line wrap, clear */
    printf("\x1b[?1049h\x1b[?25l\x1b[?7l\x1b[2J");
    fflush(stdout);
#ifndef _WIN32
    if (haveTerm) {
        /* disable alt-scroll wheel->arrow synthesis; route mouse as SGR so we can ignore it */
        printf("\x1b[?1007s\x1b[?1007l\x1b[?1000h\x1b[?1006h");
        fflush(stdout);
        probe_kitty_kb();
    }
#endif
    pad_init();                                 /* controller, if one is plugged in */
    using_pad = pad_connected();
}

int plat_using_pad(void) { return using_pad && pad_connected(); }

int plat_interrupted(void) { return interrupted; }

void plat_write(const char *buf, size_t n)
{
#ifdef _WIN32
    if (hOut && hOut != INVALID_HANDLE_VALUE) {
        size_t off = 0;
        while (off < n) {
            DWORD written = 0;
            if (!WriteFile(hOut, buf + off, (DWORD)(n - off), &written, NULL) ||
                written == 0)
                break;
            off += (size_t)written;
        }
        if (off == n) return;
    }
#endif
    fwrite(buf, 1, n, stdout);
    fflush(stdout);
}

void plat_beep(void)
{
    putchar('\a');
    fflush(stdout);
}

int plat_mkdir(const char *path)
{
#ifdef _WIN32
    return _mkdir(path) == 0 || errno == EEXIST;
#else
    return mkdir(path, 0755) == 0 || errno == EEXIST;
#endif
}

/* Poll raw keyboard input (without controller or synthetic repeat). */
static int plat_key_kb(void)
{
#ifdef _WIN32
    DWORD avail = 0;
    while (hIn && GetNumberOfConsoleInputEvents(hIn, &avail) && avail > 0) {
        INPUT_RECORD rec;
        DWORD nread = 0;
        if (!ReadConsoleInputA(hIn, &rec, 1, &nread) || nread == 0) break;
        if (rec.EventType == FOCUS_EVENT) {
            if (!rec.Event.FocusEvent.bSetFocus) { kb_held = 0; kb_cur = 0; }
            continue;
        }
        if (rec.EventType != KEY_EVENT) continue;
        {
            const KEY_EVENT_RECORD *ke = &rec.Event.KeyEvent;
            WORD vk = ke->wVirtualKeyCode;
            int ctrl_alt = (ke->dwControlKeyState &
                (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED |
                 LEFT_ALT_PRESSED | RIGHT_ALT_PRESSED)) != 0;
            int bit = 0;
            if (!ctrl_alt) {
                if (vk == VK_UP) bit = KB_UP;
                else if (vk == VK_DOWN) bit = KB_DOWN;
                else if (vk == VK_LEFT) bit = KB_LEFT;
                else if (vk == VK_RIGHT) bit = KB_RIGHT;
                else if (vk == 'W') bit = KB_W;
                else if (vk == 'S') bit = KB_S;
                else if (vk == 'A') bit = KB_A;
                else if (vk == 'D') bit = KB_D;
            }
            if (!ke->bKeyDown) {
                if (bit) kb_on_release(bit, plat_now());
                continue;
            }
            if (bit) {
                if (kb_held & bit) continue;    /* suppress OS repeat */
                kb_on_press(bit, plat_now());
            }
            if (vk == VK_UP) return K_UP;
            if (vk == VK_DOWN) return K_DOWN;
            if (vk == VK_LEFT) return K_LEFT;
            if (vk == VK_RIGHT) return K_RIGHT;
            if (vk == VK_ESCAPE) return K_ESC;
            if (vk == VK_RETURN) return K_ENTER;
            if (vk == VK_BACK) return K_BACK;
            if (vk == VK_TAB) return K_TAB;
            {
                unsigned char ch = (unsigned char)ke->uChar.AsciiChar;
                if (ch == 3) { interrupted = 1; continue; }
                if (ch == 19 || ((ke->dwControlKeyState &
                    (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) && vk == 'S')) {
                    kb_held = 0;
                    kb_cur = 0;
                    return K_CTRL_S;
                }
                if (ch == '\r' || ch == '\n') return K_ENTER;
                if (ch == 127 || ch == 8) return K_BACK;
                if (ch != 0) return ch;
            }
        }
    }
#else
    for (;;) {
        int c = read_byte(0);
        if (c < 0) break;
        if (c == 27) {                          /* ESC or CSI / SS3 sequence */
            int a = read_byte(25);
            if (a < 0) return K_ESC;
            if (a == 'O') {
                int b = read_byte(25);
                if (b == 'A') return K_UP;
                if (b == 'B') return K_DOWN;
                if (b == 'C') return K_RIGHT;
                if (b == 'D') return K_LEFT;
                return K_OTHER;
            }
            if (a != '[') return K_OTHER;
            {
                char seq[64];
                int n = 0, b;
                for (;;) {
                    b = read_byte(25);
                    if (b < 0 || (b >= 0x40 && b <= 0x7E)) break;
                    if (n < (int)sizeof seq - 1) seq[n++] = (char)b;
                }
                seq[n] = 0;
                if (b < 0) return K_OTHER;
                if (n == 0 && b == 'O') {       /* focus out: release held keys */
                    kb_held = 0;
                    kb_cur = 0;
                    continue;
                }
                if (n == 0 && b == 'I') continue;   /* focus in */
                if (seq[0] == '<' && (b == 'M' || b == 'm')) continue; /* ignore SGR mouse / wheel */
                if (n == 0 && b == 'M') {                              /* ignore legacy X10 mouse */
                    (void)read_byte(25);
                    (void)read_byte(25);
                    (void)read_byte(25);
                    continue;
                }
                if (b == 'A' || b == 'B' || b == 'C' || b == 'D') {
                    int arrow = b == 'A' ? K_UP : b == 'B' ? K_DOWN
                              : b == 'C' ? K_RIGHT : K_LEFT;
                    if (kitty_kb) {
                        int p0, mod, ev, txt, bit = kb_dir_bit(arrow);
                        long now = plat_now();
                        parse_kitty_params(seq, &p0, &mod, &ev, &txt);
                        if (ev == 3) {
                            kb_dup &= ~bit;
                            kb_on_release(bit, now);
                            continue;
                        }
                        if (ev == 2) continue;  /* our timer handles repeats */
                        if (kb_held & bit) {
                            /* Duplicate press without release: synthetic burst (e.g. scroll wheel),
                               not a held physical key — clear stuck hold state and suppress burst. */
                            kb_on_release(bit, now);
                            kb_dup |= bit;
                            kb_dup_ms = now;
                            return arrow;
                        }
                        if ((kb_dup & bit) && now - kb_dup_ms < 300) {
                            kb_dup_ms = now;
                            return arrow;
                        }
                        kb_dup &= ~bit;
                        kb_on_press(bit, now);
                    }
                    return arrow;
                }
                if (b == 'u') {                 /* Kitty CSI u key event */
                    int key_cp, mod, ev, txt, mods, bit, k;
                    parse_kitty_params(seq, &key_cp, &mod, &ev, &txt);
                    mods = mod - 1;
                    if (ev != 3 && (mods & 4) && (key_cp == 'c' || key_cp == 'C')) {
                        interrupted = 1;
                        continue;
                    }
                    if (ev != 3 && (mods & 4) && (key_cp == 's' || key_cp == 'S')) {
                        if (ev == 1) {
                            kb_held = 0;
                            kb_cur = 0;
                            return K_CTRL_S;
                        }
                        continue;
                    }
                    bit = (mods & (2 | 4 | 8)) ? 0 : kb_dir_bit(key_cp);
                    if (ev == 3) {
                        if (bit) kb_on_release(bit, plat_now());
                        continue;
                    }
                    if (ev == 2 && bit) continue;   /* our timer handles repeats */
                    if (key_cp == 27) k = K_ESC;
                    else if (key_cp == 13 || key_cp == 57414) k = K_ENTER;
                    else if (key_cp == 9) k = K_TAB;
                    else if (key_cp == 127 || key_cp == 8) k = K_BACK;
                    else if (key_cp >= 57344) continue; /* modifier / PUA key */
                    else if (txt >= 32 && txt < 127) k = txt;
                    else if (key_cp >= 32 && key_cp < 127) {
                        k = ((mods & 1) && key_cp >= 'a' && key_cp <= 'z')
                          ? key_cp - 32 : key_cp;
                    } else continue;
                    if (ev == 1 && bit) kb_on_press(bit, plat_now());
                    return k;
                }
                if (kitty_kb) {
                    int p0, mod, ev, txt;
                    parse_kitty_params(seq, &p0, &mod, &ev, &txt);
                    if (ev == 3) continue;      /* ignore release of other keys */
                }
                return K_OTHER;
            }
        }
        if (c == '\r' || c == '\n') return K_ENTER;
        if (c == 127 || c == 8) return K_BACK;
        if (c == 19) {
            kb_held = 0;
            kb_cur = 0;
            return K_CTRL_S;
        }
        return c;
    }
#endif
    return K_NONE;
}

int plat_key(void)
{
    int k = plat_key_kb();
    if (k != K_NONE) {
        using_pad = 0;
        return k;
    }
    k = kb_repeat_key();
    if (k != K_NONE) {
        using_pad = 0;
        return k;
    }
    k = pad_key();
    if (k != K_NONE) using_pad = 1;
    return k;
}
