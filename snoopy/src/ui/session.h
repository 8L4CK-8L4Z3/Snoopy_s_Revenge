/*
 * session.h - plays the game full-terminal: zoom in from the PC, run the
 * levels (lives, timer, pause, save), then zoom back out to the menu.
 */
#ifndef SESSION_H
#define SESSION_H

#include "game.h"
#include "net.h"

/* Start a new game at a level (3 lives, score 0).
 * IN level : 1-based level number. Returns when the player is back at the menu. */
void session_new(int level);

/* Continue a loaded game. IN g : the game from load_game(). */
void session_resume(const Game *g);

/* Test-play one level from the editor (already zoomed in, never windowed).
 * IN n : number shown   ld : the level.   RETURN 1 if the player won it. */
int session_test(int n, const LevelData *ld);

/* Play a level of a friend once, from the menu: zooms in and out like a
 * normal game, but nothing is saved and no score is recorded.
 * IN ld : the level (already checked). */
void session_play_one(const LevelData *ld);

/* Play Endless Mode: dynamically generated levels of increasing difficulty. */
void session_endless(void);

/* Play a 2-to-4-player LAN race over an established NetConn (side-by-side for
 * 2P, 2x2 quad grid for 3-4P). */
void session_versus(NetConn *nc, const LevelData *ld);

/* Trigger the base game victory sequence (Winner Animation + Credits). */
void session_win_base_game(void);

/* Unlock runtime-only debug cheats for the current run. */
void session_debug_unlock(void);

/* Enable or disable no-hit invincibility cheat. IN on : non-zero to enable. */
void session_debug_set_god(int on);

/* RETURN 1 if no-hit invincibility cheat is active, 0 otherwise. */
int  session_debug_god(void);

/* Enable or disable the instant-win 'K' hotkey. IN on : non-zero to enable. */
void session_debug_set_win_key(int on);

/* RETURN 1 if the instant-win 'K' hotkey is active, 0 otherwise. */
int  session_debug_win_key(void);

#endif
