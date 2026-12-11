/*
 * solver.h - A* puzzle solver on the real rules (game.c).
 * Used both by tools/solve.c (make check) and by the level editor (solvability
 * check before sharing).
 */
#ifndef SOLVER_H
#define SOLVER_H

#include "level.h"

#define SOLVER_PATH_MAX 1024

/* Search for a winning sequence of actions in puzzle mode (no clock, no balls,
 * no patrolling enemies, blinking blocks passable, moving bird stationary).
 * IN ld         : level to solve
 * OUT path      : if non-NULL, receives up to SOLVER_PATH_MAX actions
 *                 (0..3 walk, 4..7 break)
 * OUT expanded  : if non-NULL, receives number of states searched
 * IN node_limit : max states to search (0 = default 250000)
 * IN need_items : 1 if all power-ups must also be collected
 * RETURN length of winning path (> 0), or 0 if no solution was found. */
int solver_solve(const LevelData *ld, unsigned char *path, int *expanded,
                 int node_limit, int need_items);

/* Replay a path from scratch to confirm it wins. RETURN 1 if valid. */
int solver_verify(const LevelData *ld, const unsigned char *path, int len);

#endif
