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
  #include <mmsystem.h>

  #define MIX_RATE   22050
  #define MIX_VOICES 8
  #define MIX_BUFS   4
  #define MIX_FRAMES 384

  typedef MMRESULT (WINAPI *WaveOutOpenFn)(LPHWAVEOUT, UINT, LPCWAVEFORMATEX,
                                           DWORD_PTR, DWORD_PTR, DWORD);
  typedef MMRESULT (WINAPI *WaveOutHdrFn)(HWAVEOUT, LPWAVEHDR, UINT);
  typedef MMRESULT (WINAPI *WaveOutCtrlFn)(HWAVEOUT);
  typedef BOOL (WINAPI *PlaySoundFn)(LPCSTR, HMODULE, DWORD);

  typedef struct { short *pcm; int len; } Clip;
  typedef struct { int id, pos; } Voice;

  static PlaySoundFn play_sound = NULL;
  static WaveOutOpenFn wave_open = NULL;
  static WaveOutHdrFn wave_prepare = NULL, wave_write = NULL, wave_unprepare = NULL;
  static WaveOutCtrlFn wave_reset = NULL, wave_close = NULL;

  static Clip clips[SFX_COUNT];
  static Voice voices[MIX_VOICES];
  static HWAVEOUT wave_out = NULL;
  static HANDLE wave_ev = NULL, wave_thr = NULL;
  static CRITICAL_SECTION mix_cs;
  static LONG wave_stop = 0;
  static int win_audio_inited = 0, win_atexit_done = 0;
  static WAVEHDR wave_hdr[MIX_BUFS];
  static short wave_pcm[MIX_BUFS][MIX_FRAMES];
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
static const char *const DIRS[] = { "sounds/", "../sounds/", "snoopy/sounds/" };

static char dir[300] = "";      /* the folder where the sounds were found */
static int enabled = 1, ready = 0;
static long last[SFX_COUNT];

#ifdef _WIN32
/* Read little-endian 16-bit unsigned, 16-bit signed, and 32-bit unsigned values. */
static unsigned rd_u16(const unsigned char *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8);
}

static int rd_s16(const unsigned char *p)
{
    unsigned v = rd_u16(p);
    return v >= 32768U ? (int)v - 65536 : (int)v;
}

static unsigned long rd_u32(const unsigned char *p)
{
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) |
           ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24);
}

/* Decode one mono (or stereo-averaged) sample at frame idx into 16-bit signed PCM. */
static short sample_at(const unsigned char *data, int idx, int ch, int bits)
{
    int stride = ch * (bits / 8);
    const unsigned char *p = data + (size_t)idx * (size_t)stride;
    int s0 = (bits == 8) ? ((int)p[0] - 128) * 256 : rd_s16(p);
    if (ch == 2) {
        const unsigned char *p1 = p + (bits / 8);
        int s1 = (bits == 8) ? ((int)p1[0] - 128) * 256 : rd_s16(p1);
        return (short)((s0 + s1) / 2);
    }
    return (short)s0;
}

/* Load a PCM WAV file from disk into a mono MIX_RATE 16-bit buffer in RAM. */
static int load_wav_pcm(const char *path, Clip *out)
{
    FILE *f = fopen(path, "rb");
    long fsz;
    unsigned char *raw;
    size_t nread, off = 12, data_off = 0, data_sz = 0;
    unsigned fmt = 0, ch = 0, bits = 0;
    unsigned long sr = 0;
    int n_in, n_out, i;
    short *pcm;

    out->pcm = NULL;
    out->len = 0;
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    fsz = ftell(f);
    if (fsz < 44 || fsz > 16L * 1024L * 1024L || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return 0;
    }
    raw = (unsigned char *)malloc((size_t)fsz);
    if (!raw) { fclose(f); return 0; }
    nread = fread(raw, 1, (size_t)fsz, f);
    fclose(f);
    if (nread < 44 || memcmp(raw, "RIFF", 4) != 0 || memcmp(raw + 8, "WAVE", 4) != 0) {
        free(raw);
        return 0;
    }
    while (off + 8 <= nread) {
        size_t csz = (size_t)rd_u32(raw + off + 4);
        if (csz > nread - (off + 8)) csz = nread - (off + 8);
        if (memcmp(raw + off, "fmt ", 4) == 0 && csz >= 16) {
            fmt = rd_u16(raw + off + 8);
            ch = rd_u16(raw + off + 10);
            sr = rd_u32(raw + off + 12);
            bits = rd_u16(raw + off + 22);
        } else if (memcmp(raw + off, "data", 4) == 0) {
            data_off = off + 8;
            data_sz = csz;
        }
        off += 8 + csz + (csz & 1U);
    }
    if (fmt != 1 || (ch != 1 && ch != 2) || (bits != 8 && bits != 16) ||
        sr == 0 || sr > 192000UL || !data_off || data_sz == 0) {
        free(raw);
        return 0;
    }
    n_in = (int)(data_sz / (size_t)(ch * (bits / 8)));
    if (n_in <= 0) { free(raw); return 0; }
    n_out = (sr == MIX_RATE) ? n_in : (int)(((long long)n_in * MIX_RATE) / (long long)sr);
    if (n_out <= 0) n_out = 1;
    pcm = (short *)malloc((size_t)n_out * sizeof(short));
    if (!pcm) { free(raw); return 0; }
    for (i = 0; i < n_out; i++) {
        int src_i = (sr == MIX_RATE) ? i : (int)(((long long)i * (long long)sr) / MIX_RATE);
        if (src_i >= n_in) src_i = n_in - 1;
        pcm[i] = sample_at(raw + data_off, src_i, (int)ch, (int)bits);
    }
    free(raw);
    out->pcm = pcm;
    out->len = n_out;
    return 1;
}

/* Mix up to MIX_FRAMES of active voices into dst, clamping to 16-bit signed PCM. */
static void mix_fill(short *dst, int frames)
{
    int acc[MIX_FRAMES];
    int i, v;

    memset(acc, 0, (size_t)frames * sizeof acc[0]);
    EnterCriticalSection(&mix_cs);
    for (v = 0; v < MIX_VOICES; v++) {
        int id = voices[v].id, pos = voices[v].pos;
        const short *pcm;
        int len, avail;
        if (id < 0 || id >= SFX_COUNT || !clips[id].pcm) continue;
        pcm = clips[id].pcm;
        len = clips[id].len;
        avail = len - pos;
        if (avail <= 0) { voices[v].id = -1; continue; }
        if (avail > frames) avail = frames;
        for (i = 0; i < avail; i++) acc[i] += pcm[pos + i];
        voices[v].pos = pos + avail;
        if (voices[v].pos >= len) voices[v].id = -1;
    }
    LeaveCriticalSection(&mix_cs);
    for (i = 0; i < frames; i++) {
        int s = acc[i];
        if (s > 32767) s = 32767;
        else if (s < -32768) s = -32768;
        dst[i] = (short)s;
    }
}

/* Background thread: keep waveOut buffers fed with mixed SFX or silence. */
static DWORD WINAPI wave_thread(LPVOID arg)
{
    int b;
    (void)arg;
    while (!InterlockedCompareExchange(&wave_stop, 0, 0)) {
        WaitForSingleObject(wave_ev, 50);
        if (InterlockedCompareExchange(&wave_stop, 0, 0)) break;
        for (b = 0; b < MIX_BUFS; b++) {
            if (wave_hdr[b].dwFlags & WHDR_DONE) {
                mix_fill(wave_pcm[b], MIX_FRAMES);
                wave_hdr[b].dwFlags &= ~(DWORD)WHDR_DONE;
                wave_write(wave_out, &wave_hdr[b], sizeof(WAVEHDR));
            }
        }
    }
    return 0;
}

/* Tear down the waveOut thread, device, and preloaded PCM clips cleanly. */
static void win_audio_shutdown(void)
{
    int b;
    if (!win_audio_inited) return;
    win_audio_inited = 0;
    InterlockedExchange(&wave_stop, 1);
    if (wave_ev) SetEvent(wave_ev);
    if (wave_thr) {
        if (WaitForSingleObject(wave_thr, 500) == WAIT_OBJECT_0 && wave_out) {
            wave_reset(wave_out);
            for (b = 0; b < MIX_BUFS; b++)
                if (wave_hdr[b].dwFlags & WHDR_PREPARED)
                    wave_unprepare(wave_out, &wave_hdr[b], sizeof(WAVEHDR));
            wave_close(wave_out);
            wave_out = NULL;
        }
        CloseHandle(wave_thr);
        wave_thr = NULL;
    } else if (wave_out) {
        wave_reset(wave_out);
        for (b = 0; b < MIX_BUFS; b++)
            if (wave_hdr[b].dwFlags & WHDR_PREPARED)
                wave_unprepare(wave_out, &wave_hdr[b], sizeof(WAVEHDR));
        wave_close(wave_out);
        wave_out = NULL;
    }
    if (wave_ev) { CloseHandle(wave_ev); wave_ev = NULL; }
    DeleteCriticalSection(&mix_cs);
    for (b = 0; b < SFX_COUNT; b++) {
        free(clips[b].pcm);
        clips[b].pcm = NULL;
        clips[b].len = 0;
    }
}

/* Open waveOut mixer and preload all WAVs into RAM; fallback cleanly on failure. */
static void win_audio_init(HMODULE mm)
{
    FARPROC fp;
    WAVEFORMATEX wf;
    int i, any_clip = 0;

    fp = mm ? GetProcAddress(mm, "PlaySoundA") : NULL;
    if (fp) memcpy(&play_sound, &fp, sizeof fp);
    fp = mm ? GetProcAddress(mm, "waveOutOpen") : NULL;
    if (fp) memcpy(&wave_open, &fp, sizeof fp);
    fp = mm ? GetProcAddress(mm, "waveOutPrepareHeader") : NULL;
    if (fp) memcpy(&wave_prepare, &fp, sizeof fp);
    fp = mm ? GetProcAddress(mm, "waveOutWrite") : NULL;
    if (fp) memcpy(&wave_write, &fp, sizeof fp);
    fp = mm ? GetProcAddress(mm, "waveOutUnprepareHeader") : NULL;
    if (fp) memcpy(&wave_unprepare, &fp, sizeof fp);
    fp = mm ? GetProcAddress(mm, "waveOutReset") : NULL;
    if (fp) memcpy(&wave_reset, &fp, sizeof fp);
    fp = mm ? GetProcAddress(mm, "waveOutClose") : NULL;
    if (fp) memcpy(&wave_close, &fp, sizeof fp);

    if (wave_open && wave_prepare && wave_write &&
        wave_unprepare && wave_reset && wave_close) {
        for (i = 0; i < MIX_VOICES; i++) { voices[i].id = -1; voices[i].pos = 0; }
        for (i = 0; i < SFX_COUNT; i++) {
            char path[384];
            snprintf(path, sizeof path, "%s%s.wav", dir, NAME[i]);
            if (load_wav_pcm(path, &clips[i])) any_clip = 1;
        }
        wave_ev = CreateEventA(NULL, FALSE, FALSE, NULL);
        if (any_clip && wave_ev) {
            memset(&wf, 0, sizeof wf);
            wf.wFormatTag = WAVE_FORMAT_PCM;
            wf.nChannels = 1;
            wf.nSamplesPerSec = MIX_RATE;
            wf.wBitsPerSample = 16;
            wf.nBlockAlign = 2;
            wf.nAvgBytesPerSec = MIX_RATE * 2;
            if (wave_open(&wave_out, WAVE_MAPPER, &wf, (DWORD_PTR)wave_ev, 0,
                          CALLBACK_EVENT) == MMSYSERR_NOERROR) {
                InitializeCriticalSection(&mix_cs);
                win_audio_inited = 1;
                wave_stop = 0;
                for (i = 0; i < MIX_BUFS; i++) {
                    memset(&wave_hdr[i], 0, sizeof(WAVEHDR));
                    memset(wave_pcm[i], 0, sizeof(wave_pcm[i]));
                    wave_hdr[i].lpData = (LPSTR)wave_pcm[i];
                    wave_hdr[i].dwBufferLength = (DWORD)(MIX_FRAMES * sizeof(short));
                    wave_prepare(wave_out, &wave_hdr[i], sizeof(WAVEHDR));
                    wave_write(wave_out, &wave_hdr[i], sizeof(WAVEHDR));
                }
                wave_thr = CreateThread(NULL, 0, wave_thread, NULL, 0, NULL);
                if (wave_thr) {
                    SetThreadPriority(wave_thr, THREAD_PRIORITY_ABOVE_NORMAL);
                    if (!win_atexit_done) {
                        atexit(win_audio_shutdown);
                        win_atexit_done = 1;
                    }
                    ready = 1;
                    return;
                }
                win_audio_shutdown();
            } else {
                CloseHandle(wave_ev);
                wave_ev = NULL;
            }
        } else if (wave_ev) {
            CloseHandle(wave_ev);
            wave_ev = NULL;
        }
        for (i = 0; i < SFX_COUNT; i++) {
            free(clips[i].pcm);
            clips[i].pcm = NULL;
            clips[i].len = 0;
        }
    }
    if (play_sound) ready = 1;
}
#else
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

/* Check whether candidate/tick.wav exists; if so record dir = candidate. */
static int try_sounds_dir(const char *candidate)
{
    char path[384];
    FILE *f;

    snprintf(path, sizeof path, "%s%s.wav", candidate, NAME[SFX_TICK]);
    f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    snprintf(dir, sizeof dir, "%s", candidate);
    return 1;
}

void sfx_init(void)
{
    size_t i;

    ready = 0;
    dir[0] = 0;
    for (i = 0; i < SFX_COUNT; i++) last[i] = -10000;
    for (i = 0; i < sizeof DIRS / sizeof DIRS[0]; i++)
        if (try_sounds_dir(DIRS[i])) break;
#ifdef _WIN32
    if (!dir[0]) {
        char exe[260];
        DWORD n = GetModuleFileNameA(NULL, exe, (DWORD)sizeof exe);
        if (n > 0 && n < sizeof exe) {
            char *sep = NULL;
            char cand[300];
            DWORD j;
            for (j = 0; exe[j]; j++)
                if (exe[j] == '\\' || exe[j] == '/') sep = &exe[j];
            if (sep) {
                sep[1] = 0;
                snprintf(cand, sizeof cand, "%ssounds\\", exe);
                if (!try_sounds_dir(cand)) {
                    snprintf(cand, sizeof cand, "%s..\\sounds\\", exe);
                    try_sounds_dir(cand);
                }
            }
        }
    }
#endif
    if (!dir[0]) return;                        /* no sound files */

#ifdef _WIN32
    win_audio_init(LoadLibraryA("winmm.dll"));  /* loaded here: no -lwinmm needed */
#else
    find_player();
    if (player) {
        signal(SIGCHLD, SIG_IGN);               /* finished players do not linger */
        ready = 1;
    }
#endif
}

void sfx_set_enabled(int on)
{
    enabled = on != 0;
#ifdef _WIN32
    if (!enabled && wave_out && win_audio_inited) {
        int v;
        EnterCriticalSection(&mix_cs);
        for (v = 0; v < MIX_VOICES; v++) voices[v].id = -1;
        LeaveCriticalSection(&mix_cs);
    }
#endif
}

int sfx_enabled(void) { return enabled; }
int sfx_available(void) { return ready; }

void sfx_play(int id)
{
    char path[384];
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
#ifdef _WIN32
    if (wave_out && clips[id].pcm) {
        int v, pick = 0, max_pos = -1;
        EnterCriticalSection(&mix_cs);
        for (v = 0; v < MIX_VOICES; v++) {
            if (voices[v].id < 0) { pick = v; break; }
            if (voices[v].pos > max_pos) { max_pos = voices[v].pos; pick = v; }
        }
        voices[pick].id = id;
        voices[pick].pos = 0;
        LeaveCriticalSection(&mix_cs);
        return;
    }
    if (play_sound) {
        size_t j;
        snprintf(path, sizeof path, "%s%s.wav", dir, NAME[id]);
        for (j = 0; path[j]; j++) if (path[j] == '/') path[j] = '\\';
        play_sound(path, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    }
#else
    snprintf(path, sizeof path, "%s%s.wav", dir, NAME[id]);
    spawn(path);
#endif
}
