/* cells.c - see cells.h */
#include "cells.h"

static const char CHARS[C_FILE_COUNT + 1] = "0123456789afpiklwdeABCsjqURDLmncHS";

static const char *const NAMES[C_FILE_COUNT] = {
    "EMPTY", "BREAKABLE", "ARROW BLOCK", "TRAP", "WALL", "BLINKING BLOCK",
    "CRATE", "SNOOPY", "BALL", "BIRD", "TOUGH BLOCK", "CRUMBLING FLOOR",
    "PIT", "ICE", "KEY", "LOCK", "PLATE", "DOOR", "INVERSE DOOR",
    "TELEPORTER A", "TELEPORTER B", "TELEPORTER C", "SOLID BALL",
    "PATROL LEFT-RIGHT", "PATROL UP-DOWN", "LASER UP", "LASER RIGHT",
    "LASER DOWN", "LASER LEFT", "MOVING BIRD", "BIRD'S OTHER SPOT",
    "CLOCK", "HEART", "SHIELD"
};

int cell_from_char(char c)
{
    int i;
    for (i = 0; i < C_FILE_COUNT; i++)
        if (CHARS[i] == c) return i;
    return -1;
}

char cell_to_char(int kind)
{
    return kind >= 0 && kind < C_FILE_COUNT ? CHARS[kind] : '0';
}

const char *cell_name(int kind)
{
    return kind >= 0 && kind < C_FILE_COUNT ? NAMES[kind] : "CRACKED BLOCK";
}
