/* sfx.c - see sfx.h */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sfx.h"
#include "platform.h"

#ifdef _WIN32
  #include <windows.h>
  #define SND_ASYNC_    0x0001
  #define SND_NODEFAULT_ 0x0002
  #define SND_FILENAME_ 0x00020000
  #define MCI_SLOTS     8
  typedef BOOL (WINAPI *PlaySoundFn)(LPCSTR, HMODULE, DWORD);
  typedef DWORD (WINAPI *MciFn)(LPCSTR, LPSTR, UINT, HANDLE);
  static PlaySoundFn play_sound = NULL;
  static MciFn mci_send = NULL;
  static int mci_slot = 0;
#else
  #include <fcntl.h>
  #include <signal.h>
  #include <sys/types.h>
  #include <unistd.h>
  static const char *player = NULL, *player_flag = NULL;
#endif

#define SAME_SOUND_MS 60        /* the same sound is not restarted faster */

static const char *const NAME[SFX_COUNT] = {
    "tick", "select", "hint", "break", "push", "bird", "item", "tele",
    "hit", "warn", "lowtime", "die", "win", "over" };
static const char *const DIRS[] = { "sounds/", "../sounds/" };

static char dir[16] = "";       /* the folder where the sounds were found */
static int enabled = 1, ready = 0;
static long last[SFX_COUNT];

#ifndef _WIN32
/* RETURN 1 if the program is in one of the PATH folders */
static int on_path(const char *prog)
{
    const char *p = getenv("PATH");
    char full[512];

    while (p && *p) {
        size_t n = strcspn(p, ":");
        if (n > 0 && n < 400) {
            snprintf(full, sizeof full, "%.*s/%s", (int)n, p, prog);
            if (access(full, X_OK) == 0) return 1;
        }
        p += n;
        if (*p == ':') p++;
    }
    return 0;
}

/* Probe PATH for the first available CLI WAV player and record player/player_flag. */
static void find_player(void)
{
    static const char *const LIST[][2] = {
#ifdef __APPLE__
        { "afplay", NULL },
#endif
        { "paplay", NULL }, { "pw-play", NULL }, { "aplay", "-q" },
        { "play", "-q" }
    };
    size_t i;

    for (i = 0; i < sizeof LIST / sizeof LIST[0]; i++)
        if (on_path(LIST[i][0])) {
            player = LIST[i][0];
            player_flag = LIST[i][1];
            return;
        }
}

/* start the player on a file and do not wait for it */
static void spawn(const char *file)
{
    pid_t pid = fork();

    if (pid != 0) return;                       /* the game goes on (or fork failed) */
    {
        int fd = open("/dev/null", O_RDWR);     /* the player must not touch the screen */
        if (fd >= 0) {
            dup2(fd, 0);
            dup2(fd, 1);
            dup2(fd, 2);
            if (fd > 2) close(fd);
        }
    }
    if (player_flag) execlp(player, player, player_flag, file, (char *)NULL);
    else execlp(player, player, file, (char *)NULL);
    _exit(127);                                 /* not exit(): no stdio flush */
}
#endif

void sfx_init(void)
{
    char path[64];
    size_t i;
    FILE *f;

    ready = 0;
    dir[0] = 0;
    for (i = 0; i < SFX_COUNT; i++) last[i] = -10000;
    for (i = 0; i < sizeof DIRS / sizeof DIRS[0]; i++) {
        snprintf(path, sizeof path, "%s%s.wav", DIRS[i], NAME[SFX_TICK]);
        f = fopen(path, "rb");
        if (f) {
            fclose(f);
            snprintf(dir, sizeof dir, "%s", DIRS[i]);
            break;
        }
    }
    if (!dir[0]) return;                        /* no sound files */

#ifdef _WIN32
    {
        HMODULE mm = LoadLibraryA("winmm.dll"); /* loaded here: no -lwinmm needed */
        FARPROC p = mm ? GetProcAddress(mm, "PlaySoundA") : NULL;
        FARPROC m = mm ? GetProcAddress(mm, "mciSendStringA") : NULL;
        if (p) memcpy(&play_sound, &p, sizeof p);
        if (m) memcpy(&mci_send, &m, sizeof m);
        if (play_sound || mci_send) ready = 1;
    }
#else
    find_player();
    if (player) {
        signal(SIGCHLD, SIG_IGN);               /* finished players do not linger */
        ready = 1;
    }
#endif
}

void sfx_set_enabled(int on) { enabled = on != 0; }
int sfx_enabled(void) { return enabled; }
int sfx_available(void) { return ready; }

void sfx_play(int id)
{
    char path[80];
    long now;

    if (!enabled || id < 0 || id >= SFX_COUNT) return;
    if (!ready) {                               /* no way to play: the old bell */
        if (id == SFX_BIRD || id == SFX_ITEM || id == SFX_TELE ||
            id == SFX_HIT || id == SFX_DIE)
            plat_beep();
        return;
    }
    now = plat_now();
    if (now - last[id] < SAME_SOUND_MS) return;
    last[id] = now;
    snprintf(path, sizeof path, "%s%s.wav", dir, NAME[id]);
#ifdef _WIN32
    if (mci_send) {
        char cmd[200];
        int slot = mci_slot;
        mci_slot = (mci_slot + 1) % MCI_SLOTS;
        snprintf(cmd, sizeof cmd, "close s%d", slot);
        mci_send(cmd, NULL, 0, NULL);
        snprintf(cmd, sizeof cmd, "open \"%s\" type waveaudio alias s%d", path, slot);
        if (mci_send(cmd, NULL, 0, NULL) == 0) {
            snprintf(cmd, sizeof cmd, "play s%d", slot);
            mci_send(cmd, NULL, 0, NULL);
            return;
        }
    }
    if (play_sound)
        play_sound(path, NULL, SND_FILENAME_ | SND_ASYNC_ | SND_NODEFAULT_);
#else
    spawn(path);
#endif
}
