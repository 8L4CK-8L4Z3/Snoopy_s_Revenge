/*
 * endless.h - procedural level generator for Endless Mode.
 * Generates valid, solver-verified levels of increasing difficulty.
 */
#ifndef ENDLESS_H
#define ENDLESS_H

#include "level.h"

/* Generate a valid, solvable level for Endless Mode wave (1, 2, 3, ...).
 * IN wave : 1-based wave number
 * IN seed : RNG seed (0 = pick a fresh seed automatically)
 * OUT ld  : generated LevelData */
void endless_generate(int wave, unsigned int seed, LevelData *ld);

#endif
