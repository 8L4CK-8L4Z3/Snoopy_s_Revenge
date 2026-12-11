/*
 * share.h - send a level to a friend.
 *
 * A level travels in two ways:
 *   - as a CODE, one line of text starting with SNP1- (about 150-300
 *     characters). It has a checksum, so a damaged copy is detected.
 *   - as a FILE, shared/<PASSWORD>.snoopy: the normal level text format plus
 *     a comment with the code. Put the file in the friend's shared/ folder.
 * The friend opens PLAY > IMPORT LEVEL and pastes the code or types the
 * file name. Everything that comes from a friend is checked like a level
 * made in the editor (1 Snoopy, 4 birds, sane modifiers...).
 */
#ifndef SHARE_H
#define SHARE_H

#include <stddef.h>
#include "level.h"

#define SHARE_CODE_MAX 400      /* room for any code, with the final 0 */
#define SHARE_PREFIX "SNP1-"
#define SHARE_PACK_PREFIX "SNPK1-"
#define SHARE_PACK_MAX_LEVELS 8
#define SHARE_PACK_MAX 3200     /* room for a multi-level pack code */

/* Turn a level into a code. OUT code : SHARE_CODE_MAX bytes.
 * RETURN 1 on success. */
int share_encode(const LevelData *ld, char *code, size_t size);

/* Read a code. OUT ld : the level.
 * OUT why : the reason when it fails (size bytes)   RETURN 1 on success. */
int share_decode(const char *code, LevelData *ld, char *why, size_t size);

/* Write shared/<PASSWORD>.snoopy (the folder is created if needed).
 * OUT path : where the file went (size bytes)   RETURN 1 on success. */
int share_export(const LevelData *ld, char *path, size_t size);

/* IN text : what the player typed or pasted: a code, or the name of a
 * file (looked for as typed, then in shared/, with or without .snoopy).
 * OUT ld : the level   OUT why : the reason when it fails.
 * RETURN 1 on success. */
int share_import(const char *text, LevelData *ld, char *why, size_t size);

/* Add a level of a friend to the game as the next level (its password is
 * changed if another level already has it).
 * OUT number : the level number   OUT ld->password : the final password.
 * RETURN 1 on success, 0 on failure (see level_error). */
int share_add(LevelData *ld, int *number);

/* Ask the terminal to put text on the clipboard (OSC 52). Many terminals
 * allow it, some ignore it silently. */
void share_copy(const char *text);

/* Encode count levels (1..SHARE_PACK_MAX_LEVELS) into one SNPK1-... pack code.
 * RETURN 1 on success. */
int share_pack_encode(const LevelData *lds, int count, char *code, size_t size);

/* Decode a SNPK1-... pack code into lds[0..*count-1].
 * RETURN 1 on success, 0 on error (reason in why). */
int share_pack_decode(const char *code, LevelData *lds, int max_levels,
                      int *count, char *why, size_t size);

#endif
