/*
 * sfx.h - simple sound effects, no music.
 * The sounds are small WAV files in sounds/ (made by tools/make_sounds.py).
 * They are played with what the system already has, so nothing is linked:
 *   Windows : winmm waveOut mixer (loaded when the game starts)
 *   macOS   : afplay
 *   Linux   : paplay, pw-play, aplay or play (the first one found)
 * Without a player or without the files the game stays silent (the terminal
 * bell rings for the main events, as before).
 */
#ifndef SFX_H
#define SFX_H

enum { SFX_TICK, SFX_SELECT, SFX_HINT,              /* menus, hint bar    */
       SFX_BREAK, SFX_PUSH, SFX_BIRD, SFX_ITEM,     /* in the game        */
       SFX_TELE, SFX_HIT, SFX_WARN, SFX_LOWTIME,
       SFX_DIE, SFX_WIN, SFX_OVER,
       SFX_COUNT };

/* Look for the sound files and a player. Call once at start. */
void sfx_init(void);

/* Play a sound (SFX_*) without waiting for it to end. Does nothing when
 * sound is switched off. */
void sfx_play(int id);

/* Enable or disable sound effects. IN on : non-zero to enable, 0 to mute. */
void sfx_set_enabled(int on);

/* RETURN 1 if sound effects are currently enabled, 0 if muted. */
int sfx_enabled(void);

/* RETURN 1 if sounds can really be played on this computer. */
int sfx_available(void);

#endif
