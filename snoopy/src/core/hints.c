/* hints.c - see hints.h */
#include <stdio.h>
#include <string.h>
#include "hints.h"
#include "game.h"
#include "platform.h"

#define HINTS_FILE "userdata/hints_seen.txt"

/* every kind of thing that gets a hint, in the order they are taught */
enum {
    HG_SNOOPY, HG_KEYS_PLAY, HG_KEYS_MENU, HG_PAD,
    HG_BALL, HG_BIRD, HG_WALL, HG_BREAK, HG_CRATE, HG_ARROW,
    HG_TRAP, HG_BLINK, HG_TOUGH, HG_PIT, HG_CRUMB, HG_ICE, HG_KEY, HG_LOCK,
    HG_PLATE, HG_DOOR, HG_IDOOR, HG_TELE, HG_SBALL, HG_PATROL, HG_LASER,
    HG_MBIRD, HG_CLOCK, HG_HEART, HG_SHIELD,
    /* twists of a level (not blocks) */
    HG_FOG, HG_REVERSE, HG_TIME, HG_SPEED,
    HG_COUNT
};

typedef struct {
    int kind;
    const char *name, *tag, *text;
} Info;

static const Info INFO[HG_COUNT] = {
    { C_SNOOPY, "SNOOPY", "YOU",
      "Guide Snoopy to rescue all 4 birds before time runs out." },
    { -1, "KEYBOARD (PLAY)", "CONTROLS",
      "Arrows / WASD: move. SPACE / B: break block. Z / U / Back: undo." },
    { -1, "KEYBOARD (MENU)", "CONTROLS",
      "H: hints. N / Tab: pages. P: pause. M: sound. C: colour. ESC: menu." },
    { -1, "CONTROLLER", "GAMEPAD",
      "D-pad/Stick: move. A: break/ok. B: back. X/BACK: hints. Y: sfx. START: pause." },
    { C_BALL, "BALL", "THREAT",
      "Bounces diagonally and flies over everything. A touch costs a life." },
    { C_BIRD, "BIRD", "GOAL",
      "Walk into it to rescue it. Save all 4 before the clock runs out." },
    { C_HARD, "WALL", "BLOCK",
      "Solid. It never breaks and never moves. Plan a way around it." },
    { C_BREAK, "BREAKABLE", "BLOCK",
      "Face it and press SPACE to smash it." },
    { C_CRATE, "CRATE", "BLOCK",
      "Push it one cell. Each crate moves once per direction." },
    { C_ARROW, "ARROW BLOCK", "BLOCK",
      "Push it: it slides until something stops it. It fills pits." },
    { C_TRAP, "TRAP", "HAZARD",
      "Deadly to step on. Walk around it." },
    { C_BLINK, "BLINKING BLOCK", "BLOCK",
      "Solid, then gone, over and over. Cross it while it is gone." },
    { C_TOUGH, "TOUGH BLOCK", "BLOCK",
      "Takes two SPACE hits. The first one only cracks it." },
    { C_PIT, "PIT", "FLOOR",
      "A hole you cannot cross. Push a crate or arrow block in to fill it." },
    { C_CRUMB, "THIN FLOOR", "FLOOR",
      "Becomes a pit as soon as you step off it. No way back." },
    { C_ICE, "ICE", "FLOOR",
      "You slide until something stops you, and you cannot steer." },
    { C_KEY, "KEY", "ITEM",
      "Walk over it to pick it up. One key opens one lock." },
    { C_LOCK, "LOCK", "BLOCK",
      "A wall that opens when you walk into it carrying a key." },
    { C_PLATE, "PLATE", "FLOOR",
      "Pressed while you or a crate stands on it. It works the doors." },
    { C_DOOR, "DOOR", "BLOCK",
      "Open only while a plate is pressed. Closed the rest of the time." },
    { C_IDOOR, "INVERSE DOOR", "BLOCK",
      "The opposite of a door: closed only while a plate is pressed." },
    { C_TELE_A, "TELEPORTER", "FLOOR",
      "Step in to come out of its twin, the one with the same letter." },
    { C_SBALL, "IRON BALL", "THREAT",
      "Bounces off walls and blocks instead of flying over them." },
    { C_PATROL_H, "RED BARON", "THREAT",
      "Patrols a straight line and turns at obstacles. Do not touch it." },
    { C_LASER_R, "LASER", "THREAT",
      "Blinks a warning, then fires. Stay out of its lane!" },
    { C_MBIRD, "WILD BIRD", "GOAL",
      "Hops between two spots. Touch it, or wait where it will land." },
    { C_CLOCK, "CLOCK", "POWER-UP", "+20 seconds on the clock." },
    { C_HEART, "HEART", "POWER-UP", "One extra life (5 at most)." },
    { C_SHIELD, "SHIELD", "POWER-UP",
      "Absorbs the next hit that would cost you a life." },

    { -1, "FOG", "TWIST",
      "You only see a few cells around Snoopy. Cells you saw stay dim." },
    { -1, "REVERSED", "TWIST",
      "Controls are flipped: up goes down, left goes right." },
    { -1, "TIME LIMIT", "TWIST",
      "This level has its own time limit. Watch the frame." },
    { -1, "SPEED CHANGE", "TWIST",
      "Balls, blinking blocks and Red Barons run at another pace here." }
};

/* RETURN the HG_* of a cell kind, or -1 if it has no hint (empty cells...) */
static int group_of(int k)
{
    switch (k) {
    case C_SNOOPY: return HG_SNOOPY;
    case C_BALL: return HG_BALL;
    case C_BIRD: return HG_BIRD;
    case C_HARD: return HG_WALL;
    case C_BREAK: return HG_BREAK;
    case C_CRATE: return HG_CRATE;
    case C_ARROW: return HG_ARROW;
    case C_TRAP: return HG_TRAP;
    case C_BLINK: return HG_BLINK;
    case C_TOUGH: return HG_TOUGH;
    case C_PIT: return HG_PIT;
    case C_CRUMB: return HG_CRUMB;
    case C_ICE: return HG_ICE;
    case C_KEY: return HG_KEY;
    case C_LOCK: return HG_LOCK;
    case C_PLATE: return HG_PLATE;
    case C_DOOR: return HG_DOOR;
    case C_IDOOR: return HG_IDOOR;
    case C_TELE_A: case C_TELE_B: case C_TELE_C: return HG_TELE;
    case C_SBALL: return HG_SBALL;
    case C_PATROL_H: case C_PATROL_V: return HG_PATROL;
    case C_LASER_U: case C_LASER_R: case C_LASER_D: case C_LASER_L: return HG_LASER;
    case C_MBIRD: case C_MNEST: return HG_MBIRD;
    case C_CLOCK: return HG_CLOCK;
    case C_HEART: return HG_HEART;
    case C_SHIELD: return HG_SHIELD;
    default: return -1;
    }
}

/* note everything a level contains: seen[HG_*] = 1 */
static void mark(const LevelData *ld, char seen[HG_COUNT])
{
    int x, y;

    for (y = 0; y < LV_H; y++)
        for (x = 0; x < LV_W; x++) {
            int g = group_of(ld->cell[y][x]);
            if (g >= 0) seen[g] = 1;
        }
    if (seen[HG_SNOOPY]) {
        if (plat_using_pad()) {
            seen[HG_PAD] = 1;
        } else {
            seen[HG_KEYS_PLAY] = 1;
            seen[HG_KEYS_MENU] = 1;
        }
    }
    if (ld->mods.fog) seen[HG_FOG] = 1;
    if (ld->mods.reverse) seen[HG_REVERSE] = 1;
    if (ld->mods.time_s) seen[HG_TIME] = 1;
    if (ld->mods.ball_ms || ld->mods.blink_ms || ld->mods.patrol_ms)
        seen[HG_SPEED] = 1;
}

/* Populate h with every mechanic in ld that is not marked in before[]. */
static void fill_hints(Hints *h, const LevelData *ld, const char before[HG_COUNT])
{
    char now[HG_COUNT];
    int g;

    memset(h, 0, sizeof *h);
    memset(now, 0, sizeof now);
    mark(ld, now);

    for (g = 0; g < HG_COUNT && h->n < HINT_MAX; g++) {
        HintEntry *e;
        if (!now[g] || before[g]) continue;
        e = &h->e[h->n++];
        e->kind = INFO[g].kind;
        e->name = INFO[g].name;
        e->tag = INFO[g].tag;
        e->text = INFO[g].text;
        if (g == HG_BREAK)
            e->text = plat_using_pad()
                          ? "Face it and press A to smash it."
                          : "Face it and press SPACE or B to smash it.";
        else if (g == HG_TOUGH)
            e->text = plat_using_pad()
                          ? "Takes two A hits. The first one only cracks it."
                          : "Takes two SPACE hits. The first one only cracks it.";
        else if (g == HG_TIME)
            e->text = ld->mods.time_s < LEVEL_TIME_MS / 1000
                          ? "You have LESS time than usual here. Watch the frame."
                          : "You have MORE time than usual here. Watch the frame.";
        else if (g == HG_SPEED) {
            const Mods *m = &ld->mods;
            int fast = (m->ball_ms && m->ball_ms < BALL_STEP_MS) ||
                       (m->blink_ms && m->blink_ms < BLINK_MS) ||
                       (m->patrol_ms && m->patrol_ms < PATROL_STEP_MS);
            int slow = (m->ball_ms > BALL_STEP_MS) || (m->blink_ms > BLINK_MS) ||
                       (m->patrol_ms > PATROL_STEP_MS);
            e->text = fast && !slow ? "Balls, blinking blocks and Red Barons are FASTER than usual."
                    : slow && !fast ? "Balls, blinking blocks and Red Barons are SLOWER than usual."
                    : "Balls, blinking blocks and Red Barons run at another pace here.";
        }
    }
}

void hints_build(Hints *h, int level, const LevelData *ld)
{
    char before[HG_COUNT];
    LevelData prev;
    int n;

    memset(before, 0, sizeof before);
    for (n = 1; n < level; n++)
        if (level_load(n, &prev)) mark(&prev, before);
    fill_hints(h, ld, before);
}

/* Load previously seen hint group indices from userdata/hints_seen.txt into seen[]. */
static void load_seen(char seen[HG_COUNT])
{
    FILE *f = fopen(HINTS_FILE, "r");
    int g;

    memset(seen, 0, HG_COUNT);
    if (!f) return;
    while (fscanf(f, "%d", &g) == 1)
        if (g >= 0 && g < HG_COUNT) seen[g] = 1;
    fclose(f);
}

void hints_build_seen(Hints *h, const LevelData *ld)
{
    char seen[HG_COUNT];
    load_seen(seen);
    fill_hints(h, ld, seen);
}

void hints_build_full(Hints *h, const LevelData *ld)
{
    char none[HG_COUNT];
    memset(none, 0, sizeof none);
    fill_hints(h, ld, none);
}

void hints_mark_seen(const Hints *h)
{
    char seen[HG_COUNT];
    FILE *f;
    int i, g;

    if (!h || h->n == 0) return;
    load_seen(seen);
    for (i = 0; i < h->n; i++)
        for (g = 0; g < HG_COUNT; g++)
            if (h->e[i].name == INFO[g].name) seen[g] = 1;
    plat_mkdir("userdata");
    f = fopen(HINTS_FILE, "w");
    if (!f) return;
    for (g = 0; g < HG_COUNT; g++)
        if (seen[g]) fprintf(f, "%d\n", g);
    fclose(f);
}

void hints_seen_reset(void)
{
    remove(HINTS_FILE);
}

void hints_open(Hints *h)
{
    h->open = 1;
    h->offset = 0;
    h->left_ms = HINT_OPEN_MS;
}

void hints_next_page(Hints *h)
{
    if (!h->open) {
        hints_open(h);
        return;
    }
    if (h->page_end > h->offset && h->page_end < h->n) {
        h->offset = h->page_end;
        h->left_ms = HINT_OPEN_MS;
    } else {
        h->offset = 0;
        h->left_ms = HINT_OPEN_MS;
    }
}

void hints_prev_page(Hints *h)
{
    int step;

    if (!h->open) {
        hints_open(h);
        return;
    }
    step = h->page_end > h->offset ? h->page_end - h->offset : 1;
    h->offset = h->offset > step ? h->offset - step : 0;
    h->left_ms = HINT_OPEN_MS;
}

void hints_toggle(Hints *h)
{
    if (!h->open) {
        hints_open(h);
    } else if (h->page_end > h->offset && h->page_end < h->n) {
        h->offset = h->page_end;
        h->left_ms = HINT_OPEN_MS;
    } else {
        h->open = 0;
        h->offset = 0;
    }
}

void hints_update(Hints *h, long dt)
{
    if (!h->open) return;
    h->left_ms -= dt;
    if (h->left_ms <= 0) {
        h->left_ms = 0;
        h->open = 0;
    }
}
