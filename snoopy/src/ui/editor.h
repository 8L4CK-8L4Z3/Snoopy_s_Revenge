/*
 * editor.h - the level editor: draw a level with the real sprites, test-play
 * it, and save it as levels/levelN.txt (it is then part of the game).
 */
#ifndef EDITOR_H
#define EDITOR_H

/* Run the editor full-terminal (zoom in, edit, zoom out).
 * Returns when the player leaves with ESC. */
void editor_run(void);

#endif
