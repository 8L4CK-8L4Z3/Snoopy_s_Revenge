/* platform.c - see platform.h */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#endif

#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <signal.h>
#include <time.h>
#include "platform.h"
#include "pad.h"

#ifdef _WIN32
  #include <windows.h>
  #include <conio.h>
  #include <direct.h>
#else
  #include <unistd.h>
  #include <termios.h>
  #include <sys/select.h>
  #include <sys/ioctl.h>
  #include <sys/stat.h>
#endif

static volatile sig_atomic_t interrupted = 0;
static int resized_by_us = 0, orig_cols = 0, orig_rows = 0;

#ifdef _WIN32
static HANDLE hOut;
static DWORD oldMode;
static COORD orig_buffer;
#else
static struct termios oldTerm;
static int haveTerm = 0;
#endif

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

/* Restore terminal attributes, cursor, alternate screen, and original size on exit. */
static void restore_terminal(void)
{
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
    GetConsoleMode(hOut, &oldMode);
    /* 0x0001 = processed output, 0x0004 = ANSI escape support */
    SetConsoleMode(hOut, oldMode | 0x0001 | 0x0004);
#else
    if (tcgetattr(STDIN_FILENO, &oldTerm) == 0) {
        struct termios t = oldTerm;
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
    pad_init();                                 /* controller, if one is plugged in */
}

int plat_interrupted(void) { return interrupted; }

void plat_write(const char *buf, size_t n)
{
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
#endif

int plat_key(void)
{
    int c;
#ifdef _WIN32
    if (!_kbhit()) return pad_key();            /* no key: ask the controller */
    c = _getch();
    if (c == 0 || c == 224) {               /* arrows and function keys */
        c = _getch();
        if (c == 72) return K_UP;
        if (c == 80) return K_DOWN;
        if (c == 75) return K_LEFT;
        if (c == 77) return K_RIGHT;
        return K_OTHER;
    }
#else
    c = read_byte(0);
    if (c < 0) return pad_key();                /* no key: ask the controller */
    if (c == 27) {                          /* ESC or an arrow sequence */
        int a = read_byte(25), b;
        if (a < 0) return K_ESC;
        if (a != '[' && a != 'O') return K_OTHER;
        b = read_byte(25);
        if (b == 'A') return K_UP;
        if (b == 'B') return K_DOWN;
        if (b == 'C') return K_RIGHT;
        if (b == 'D') return K_LEFT;
        while (b >= 0 && (b < 0x40 || b > 0x7E)) b = read_byte(25);
        return K_OTHER;
    }
#endif
    if (c == '\r' || c == '\n') return K_ENTER;
    if (c == 127 || c == 8) return K_BACK;
    return c;
}
