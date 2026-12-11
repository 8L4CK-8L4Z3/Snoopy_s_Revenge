/* scores.c - see scores.h */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "scores.h"
#include "level.h"
#include "platform.h"

#define SCORE_FILE "userdata/scores.txt"

int scores_load(ScoreEntry table[MAX_SCORES])
{
    FILE *f = fopen(SCORE_FILE, "r");
    int n = 0;

    if (!f) return 0;
    while (n < MAX_SCORES &&
           fscanf(f, "%11s %ld", table[n].name, &table[n].score) == 2)
        n++;
    fclose(f);
    return n;
}

/* case-insensitive comparison of two player names */
static int same_name(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if (toupper((unsigned char)*a) != toupper((unsigned char)*b)) return 0;
    return *a == *b;
}

void scores_add(const char *name, long score)
{
    ScoreEntry table[MAX_SCORES + 1], e;
    int n = scores_load(table), i, j = 0;
    FILE *f;

    memset(&e, 0, sizeof e);
    for (i = 0; name[i] && j < 11; i++)
        if (isalnum((unsigned char)name[i]))
            e.name[j++] = (char)toupper((unsigned char)name[i]);
    if (j == 0) strcpy(e.name, "ANON");
    e.score = score;

    /* the same player is already in the table: take the old entry out
     * (all of them, in case an older version of the game left doubles) */
    for (i = 0; i < n; ) {
        if (same_name(table[i].name, e.name)) {
#if SCORES_KEEP_BEST
            if (table[i].score > score) return;
#endif
            for (j = i; j < n - 1; j++) table[j] = table[j + 1];
            n--;
        } else {
            i++;
        }
    }

    for (i = n; i > 0 && table[i - 1].score < score; i--)   /* insertion sort */
        table[i] = table[i - 1];
    table[i] = e;
    if (n < MAX_SCORES) n++;

    plat_mkdir("userdata");
    f = fopen(SCORE_FILE, "w");
    if (!f) return;
    for (i = 0; i < n; i++) fprintf(f, "%s %ld\n", table[i].name, table[i].score);
    fclose(f);
}

#define TIMES_FILE "userdata/times.txt"

/* Read per-level best clear times from userdata/times.txt into best[1..MAX_LEVELS]. */
static void load_times(long best[MAX_LEVELS + 1])
{
    FILE *f = fopen(TIMES_FILE, "r");
    int lv;
    long ms;

    memset(best, 0, sizeof(long) * (MAX_LEVELS + 1));
    if (!f) return;
    while (fscanf(f, "%d %ld", &lv, &ms) == 2)
        if (lv >= 1 && lv <= MAX_LEVELS && ms > 0) best[lv] = ms;
    fclose(f);
}

long scores_best_time(int level)
{
    long best[MAX_LEVELS + 1];
    if (level < 1 || level > MAX_LEVELS) return 0;
    load_times(best);
    return best[level];
}

int scores_record_time(int level, long clear_ms)
{
    long best[MAX_LEVELS + 1];
    FILE *f;
    int i;

    if (level < 1 || level > MAX_LEVELS || clear_ms <= 0) return 0;
    load_times(best);
    if (best[level] > 0 && clear_ms >= best[level]) return 0;
    best[level] = clear_ms;
    plat_mkdir("userdata");
    f = fopen(TIMES_FILE, "w");
    if (!f) return 1;
    for (i = 1; i <= MAX_LEVELS; i++)
        if (best[i] > 0) fprintf(f, "%d %ld\n", i, best[i]);
    fclose(f);
    return 1;
}

#define ENDLESS_FILE "userdata/endless.txt"

void scores_endless_load(int *best_wave, long *best_score)
{
    FILE *f = fopen(ENDLESS_FILE, "r");
    int w = 0;
    long s = 0;

    if (f) {
        if (fscanf(f, "%d %ld", &w, &s) != 2) { w = 0; s = 0; }
        fclose(f);
    }
    if (best_wave) *best_wave = w;
    if (best_score) *best_score = s;
}

int scores_endless_record(int wave, long score)
{
    int bw = 0, rec = 0;
    long bs = 0;
    FILE *f;

    scores_endless_load(&bw, &bs);
    if (wave > bw) { bw = wave; rec = 1; }
    if (score > bs) { bs = score; rec = 1; }
    if (!rec) return 0;
    plat_mkdir("userdata");
    f = fopen(ENDLESS_FILE, "w");
    if (f) {
        fprintf(f, "%d %ld\n", bw, bs);
        fclose(f);
    }
    return 1;
}
