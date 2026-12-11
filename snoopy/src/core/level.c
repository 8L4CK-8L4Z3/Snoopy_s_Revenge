/* level.c - see level.h */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "level.h"

static char errbuf[128] = "";
static const char *FOLDERS[] = { "levels/", "../levels/", "./" };

const char *level_error(void) { return errbuf; }

/* open levelN.txt, looking in a few folders */
static FILE *open_level(int n)
{
    char path[64];
    size_t i;

    for (i = 0; i < sizeof FOLDERS / sizeof FOLDERS[0]; i++) {
        FILE *f;
        snprintf(path, sizeof path, "%slevel%d.txt", FOLDERS[i], n);
        f = fopen(path, "r");
        if (f) return f;
    }
    return NULL;
}

int level_count(void)
{
    int n = 0;
    while (n < MAX_LEVELS) {
        FILE *f = open_level(n + 1);
        if (!f) break;
        fclose(f);
        n++;
    }
    return n;
}

/* case-insensitive string comparison (portable) */
static int same_text(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b)) return 0;
    return *a == *b;
}

/* read one "@name value" modifier line. RETURN 1 if it was understood. */
static int read_modifier(Mods *m, const char *line)
{
    char name[16];
    int v;

    if (sscanf(line, "@%15s %d", name, &v) != 2 || v < 0) return 0;
    if (!strcmp(name, "fog")) m->fog = v;
    else if (!strcmp(name, "time")) m->time_s = v;
    else if (!strcmp(name, "ballspeed")) m->ball_ms = v;
    else if (!strcmp(name, "blink")) m->blink_ms = v;
    else if (!strcmp(name, "patrol")) m->patrol_ms = v;
    else if (!strcmp(name, "reverse")) m->reverse = v != 0;
    else return 0;
    return 1;
}

/* read a level from an open file. label : what to call it in messages.
 * RETURN 1 on success, 0 on error (see level_error). Closes f. */
static int parse_level(FILE *f, const char *label, LevelData *ld)
{
    char line[160];
    int stage = 0, row = 0, x;

    memset(ld, 0, sizeof *ld);
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0] == '#' || line[0] == 0) continue;
        if (line[0] == '@') {
            if (!read_modifier(&ld->mods, line)) {
                snprintf(errbuf, sizeof errbuf, "%s: bad line %.60s", label, line);
                fclose(f);
                return 0;
            }
        } else if (stage == 0) {
            snprintf(ld->password, sizeof ld->password, "%.15s", line);
            for (x = 0; ld->password[x]; x++)
                ld->password[x] = (char)toupper((unsigned char)ld->password[x]);
            stage = 1;
        } else if (stage == 1) {
            snprintf(ld->title, sizeof ld->title, "%.39s", line);
            stage = 2;
        } else if (row < LV_H) {
            if ((int)strlen(line) < LV_W) {
                snprintf(errbuf, sizeof errbuf,
                         "%s: row %d is shorter than %d", label, row + 1, LV_W);
                fclose(f);
                return 0;
            }
            for (x = 0; x < LV_W; x++) {
                int k = cell_from_char(line[x]);
                if (k < 0) {
                    snprintf(errbuf, sizeof errbuf,
                             "%s: bad character '%c' in row %d",
                             label, line[x], row + 1);
                    fclose(f);
                    return 0;
                }
                ld->cell[row][x] = (unsigned char)k;
            }
            row++;
        }
    }
    fclose(f);
    if (row < LV_H) {
        snprintf(errbuf, sizeof errbuf, "%s: needs %d rows", label, LV_H);
        return 0;
    }
    if (!level_check(ld, errbuf, sizeof errbuf)) {
        char why[128];
        snprintf(why, sizeof why, "%s", errbuf);
        snprintf(errbuf, sizeof errbuf, "%s: %.100s", label, why);
        return 0;
    }
    return 1;
}

int level_load(int n, LevelData *ld)
{
    FILE *f = open_level(n);
    char label[32];

    memset(ld, 0, sizeof *ld);
    if (!f) {
        snprintf(errbuf, sizeof errbuf, "level%d.txt not found in levels/", n);
        return 0;
    }
    snprintf(label, sizeof label, "level%d.txt", n);
    return parse_level(f, label, ld);
}

int level_load_file(const char *path, LevelData *ld)
{
    FILE *f = fopen(path, "r");
    char label[48];

    memset(ld, 0, sizeof *ld);
    if (!f) {
        snprintf(errbuf, sizeof errbuf, "cannot open %.80s", path);
        return 0;
    }
    snprintf(label, sizeof label, "%.40s", path);
    return parse_level(f, label, ld);
}

int level_find_password(const char *pw)
{
    return level_password_taken(pw, 0);
}

int level_check(const LevelData *ld, char *msg, int size)
{
    int x, y, count[C_FILE_COUNT] = { 0 };
    const char *why = NULL;

    for (y = 0; y < LV_H; y++)
        for (x = 0; x < LV_W; x++)
            if (ld->cell[y][x] < C_FILE_COUNT) count[ld->cell[y][x]]++;
    if (count[C_SNOOPY] != 1) why = "needs exactly 1 Snoopy";
    else if (count[C_BIRD] + count[C_MBIRD] != 4) why = "needs exactly 4 birds (moving ones count)";
    else if (count[C_BALL] > 2) why = "at most 2 balls";
    else if (count[C_SBALL] > 2) why = "at most 2 solid balls";
    else if (count[C_PATROL_H] + count[C_PATROL_V] > 4) why = "at most 4 patrolling enemies";
    else if (count[C_MBIRD] > 1) why = "only 1 moving bird";
    else if (count[C_MBIRD] != count[C_MNEST]) why = "a moving bird needs its other spot";
    else if (count[C_TELE_A] % 2 || count[C_TELE_B] % 2 || count[C_TELE_C] % 2 ||
             count[C_TELE_A] > 2 || count[C_TELE_B] > 2 || count[C_TELE_C] > 2)
        why = "each teleporter letter needs exactly 2 ends";
    else if (count[C_LOCK] > count[C_KEY]) why = "more locks than keys";
    else if ((count[C_DOOR] + count[C_IDOOR] > 0) != (count[C_PLATE] > 0))
        why = "doors and plates go together";
    else if (ld->mods.fog > 9 || ld->mods.time_s > 999 ||
             (ld->mods.ball_ms && (ld->mods.ball_ms < 40 || ld->mods.ball_ms > 5000)) ||
             (ld->mods.blink_ms && (ld->mods.blink_ms < 200 || ld->mods.blink_ms > 20000)) ||
             (ld->mods.patrol_ms && (ld->mods.patrol_ms < 40 || ld->mods.patrol_ms > 5000)))
        why = "a modifier is out of range";
    else if (!ld->password[0]) why = "needs a password";
    else if (!ld->title[0]) why = "needs a title";
    if (why && msg) snprintf(msg, (size_t)size, "%s", why);
    return why == NULL;
}

/* the part every level file has: password, title, modifiers, 10 rows */
static void write_body(FILE *f, const LevelData *ld)
{
    int x, y;

    fprintf(f, "%s\n%s\n", ld->password, ld->title);
    if (ld->mods.fog) fprintf(f, "@fog %d\n", ld->mods.fog);
    if (ld->mods.time_s) fprintf(f, "@time %d\n", ld->mods.time_s);
    if (ld->mods.ball_ms) fprintf(f, "@ballspeed %d\n", ld->mods.ball_ms);
    if (ld->mods.blink_ms) fprintf(f, "@blink %d\n", ld->mods.blink_ms);
    if (ld->mods.patrol_ms) fprintf(f, "@patrol %d\n", ld->mods.patrol_ms);
    if (ld->mods.reverse) fprintf(f, "@reverse 1\n");
    for (y = 0; y < LV_H; y++) {
        for (x = 0; x < LV_W; x++) fputc(cell_to_char(ld->cell[y][x]), f);
        fputc('\n', f);
    }
}

int level_write(const char *path, const LevelData *ld, const char *comment)
{
    FILE *f = fopen(path, "w");

    if (!f) {
        snprintf(errbuf, sizeof errbuf, "cannot write %.80s", path);
        return 0;
    }
    if (comment) fputs(comment, f);
    write_body(f, ld);
    fclose(f);
    return 1;
}

int level_save(int n, const LevelData *ld)
{
    char path[64], head[80];
    size_t i;

    snprintf(head, sizeof head, "# Level %d: %.39s\n", n, ld->title);
    for (i = 0; i < sizeof FOLDERS / sizeof FOLDERS[0] - 1; i++) {
        snprintf(path, sizeof path, "%slevel%d.txt", FOLDERS[i], n);
        if (level_write(path, ld, head)) return 1;
    }
    snprintf(errbuf, sizeof errbuf, "cannot write levels/level%d.txt", n);
    return 0;
}

int level_password_taken(const char *pw, int except)
{
    int n, count = level_count();
    LevelData ld;

    for (n = 1; n <= count; n++)
        if (n != except && level_load(n, &ld) && same_text(ld.password, pw))
            return n;
    return 0;
}
