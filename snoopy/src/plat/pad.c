/* pad.c - see pad.h */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#endif

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "pad.h"
#include "platform.h"

#ifdef _WIN32
  #include <windows.h>
#elif defined(__linux__)
  #include <errno.h>
  #include <fcntl.h>
  #include <unistd.h>
#endif

#define POLL_MS 5               /* how often the controller is read          */
#define FIRST_MS 300            /* a held direction repeats after this...    */
#define REPEAT_MS 110           /* ...then at this pace (game: 80 ms apart)  */
#define DEAD 16000              /* stick pushed more than half = a direction */
#define SEARCH_MS 2000          /* look for a missing controller this often  */

enum { D_UP = 1, D_DOWN = 2, D_LEFT = 4, D_RIGHT = 8 };
enum { B_A, B_B, B_X, B_Y, B_START, B_BACK };

static int connected = 0, yesno = 0;
static int held = 0, cur = 0;           /* directions held, the one that repeats */
static long next_rep = 0, last_poll = -1000;
static int queue[16], q_head = 0, q_count = 0;

/* ---------------------------------------------------- shared by all systems */

/* Enqueue key code k into the controller ring buffer (drops if full). */
static void push(int k)
{
    if (q_count < 16) queue[(q_head + q_count++) % 16] = k;
}

/* Convert a D_* direction bit into its matching K_* arrow key code. */
static int dir_key(int d)
{
    return d == D_UP ? K_UP : d == D_DOWN ? K_DOWN : d == D_LEFT ? K_LEFT : K_RIGHT;
}

/* mask : the directions held now. A newly pressed one makes a key at once. */
static void set_dirs(int mask, long now)
{
    int added = mask & ~held, d;

    held = mask;
    if (added) {
        for (d = D_UP; d <= D_RIGHT; d <<= 1)
            if (added & d) { cur = d; break; }
        push(dir_key(cur));
        next_rep = now + FIRST_MS;
    } else if (!(held & cur)) {                 /* the repeating one was let go */
        cur = 0;
        for (d = D_UP; d <= D_RIGHT; d <<= 1)
            if (held & d) { cur = d; break; }
        next_rep = now + FIRST_MS;
    }
}

/* Map logical button B_* to its corresponding key code and enqueue it. */
static void button(int b)
{
    switch (b) {
    case B_A: push(yesno ? 'y' : K_ENTER); break;
    case B_B: push(yesno ? 'n' : K_ESC); break;
    case B_X: case B_BACK: push('h'); break;
    case B_Y: push('m'); break;
    case B_START: push('p'); break;
    }
}

/* Combine stick axes (x, y) and D-pad hat axes (hx, hy) into a D_* bitmask. */
static int dirs_from(int x, int y, int hx, int hy)
{
    int m = 0;

    if (y < -DEAD || hy < 0) m |= D_UP;
    if (y > DEAD || hy > 0) m |= D_DOWN;
    if (x < -DEAD || hx < 0) m |= D_LEFT;
    if (x > DEAD || hx > 0) m |= D_RIGHT;
    return m;
}

void pad_yesno(int on) { yesno = on != 0; }
int pad_connected(void) { return connected; }

/* ----------------------------------------------------------------- Windows */
#ifdef _WIN32

typedef struct { WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; } XPad;
typedef struct { DWORD packet; XPad pad; } XState;
typedef DWORD (WINAPI *XGetStateFn)(DWORD, XState *);

static XGetStateFn xget = NULL;
static int slot = 0;
static WORD prev = 0;
static long retry_at = 0;

/* Poll Windows XInput state at timestamp now and enqueue any new presses. */
static void backend(long now)
{
    XState st;
    int stick_y;
    WORD pressed;
    int m = 0;

    if (!xget) return;
    if (!connected && now < retry_at) return;   /* asking an empty slot is slow */
    if (!connected) {
        int i;
        retry_at = now + SEARCH_MS;
        for (i = 0; i < 4; i++)
            if (xget((DWORD)i, &st) == 0) {
                slot = i;
                connected = 1;
                prev = st.pad.buttons;          /* what is held now is not a press */
                break;
            }
        if (!connected) return;
    }
    if (xget((DWORD)slot, &st) != 0) {          /* unplugged */
        connected = 0;
        set_dirs(0, now);
        return;
    }
    pressed = (WORD)(st.pad.buttons & ~prev);
    prev = st.pad.buttons;
    if (pressed & 0x1000) button(B_A);
    if (pressed & 0x2000) button(B_B);
    if (pressed & 0x4000) button(B_X);
    if (pressed & 0x8000) button(B_Y);
    if (pressed & 0x0010) button(B_START);
    if (pressed & 0x0020) button(B_BACK);
    stick_y = -st.pad.ly;                       /* XInput: up is positive */
    m = dirs_from(st.pad.lx, stick_y, 0, 0);
    if (st.pad.buttons & 0x0001) m |= D_UP;
    if (st.pad.buttons & 0x0002) m |= D_DOWN;
    if (st.pad.buttons & 0x0004) m |= D_LEFT;
    if (st.pad.buttons & 0x0008) m |= D_RIGHT;
    set_dirs(m, now);
}

void pad_init(void)
{
    static const char *const LIBS[] = { "xinput1_4.dll", "xinput1_3.dll",
                                        "xinput9_1_0.dll" };
    size_t i;

    for (i = 0; i < sizeof LIBS / sizeof LIBS[0] && !xget; i++) {
        HMODULE h = LoadLibraryA(LIBS[i]);      /* loaded here: nothing to link */
        FARPROC p = h ? GetProcAddress(h, "XInputGetState") : NULL;
        if (p) memcpy(&xget, &p, sizeof p);
    }
}

/* ------------------------------------------------------------------- Linux */
#elif defined(__linux__)

/* what the kernel sends for every change (see linux/joystick.h) */
typedef struct { uint32_t time; int16_t value; uint8_t type; uint8_t number; } JsEvent;
#define JS_BUTTON 0x01
#define JS_AXIS 0x02
#define JS_INIT 0x80            /* the state at connection, not a real change */

static int fd = -1;
static long retry_at = 0;
static int ax = 0, ay = 0, hx = 0, hy = 0;      /* left stick and D-pad (hat) */

static void open_device(long now)
{
    const char *path = getenv("SNOOPY_JOYSTICK");

    retry_at = now + SEARCH_MS;
    fd = open(path && *path ? path : "/dev/input/js0", O_RDONLY | O_NONBLOCK);
    if (fd >= 0) {
        connected = 1;
        ax = ay = hx = hy = 0;
    }
}

/* Poll Linux /dev/input/js* events at timestamp now and enqueue presses. */
static void backend(long now)
{
    JsEvent ev;

    if (fd < 0) {
        if (now < retry_at) return;
        open_device(now);
        if (fd < 0) return;
    }
    for (;;) {
        ssize_t n = read(fd, &ev, sizeof ev);
        if (n == (ssize_t)sizeof ev) {
            int init = ev.type & JS_INIT, t = ev.type & ~JS_INIT;
            if (t == JS_BUTTON && ev.value && !init) {
                switch (ev.number) {            /* Xbox layout; PlayStation pads fit too */
                case 0: button(B_A); break;
                case 1: button(B_B); break;
                case 2: button(B_X); break;
                case 3: button(B_Y); break;
                case 6: case 8: button(B_BACK); break;
                case 7: case 9: button(B_START); break;
                default: break;
                }
            } else if (t == JS_AXIS) {
                if (ev.number == 0) ax = ev.value;
                else if (ev.number == 1) ay = ev.value;
                else if (ev.number == 6) hx = ev.value;
                else if (ev.number == 7) hy = ev.value;
                set_dirs(dirs_from(ax, ay, hx, hy), now);
            }
            continue;
        }
        if (n < 0 && errno != EAGAIN && errno != EINTR) {   /* unplugged */
            close(fd);
            fd = -1;
            connected = 0;
            set_dirs(0, now);
        }
        break;                                  /* nothing more to read now */
    }
}

void pad_init(void)
{
    open_device(plat_now());
}

/* ------------------------------------------------------------ other systems */
#else

/* No-op controller backend on unsupported platforms. */
static void backend(long now) { (void)now; }
void pad_init(void) { }

#endif

int pad_key(void)
{
    long now = plat_now();
    int k;

    if (now - last_poll >= POLL_MS) {
        last_poll = now;
        backend(now);
    }
    if (cur && now >= next_rep) {               /* a direction held down repeats */
        push(dir_key(cur));
        next_rep = now + REPEAT_MS;
    }
    if (q_count == 0) return K_NONE;
    k = queue[q_head];
    q_head = (q_head + 1) % 16;
    q_count--;
    return k;
}
