/*
 * scores.h - the table of best scores, kept in scores.txt (top 10).
 * A name appears only once: a new score replaces the old score of the
 * same player (names are not case sensitive).
 */
#ifndef SCORES_H
#define SCORES_H

#define MAX_SCORES 10

/* 0 : the new score always replaces the old one of the same name.
 * 1 : the old score stays if it is higher (a real "best score" table). */
#ifndef SCORES_KEEP_BEST
#define SCORES_KEEP_BEST 0
#endif

typedef struct { char name[12]; long score; } ScoreEntry;

/* OUT table : up to MAX_SCORES entries, best first.
 * RETURN how many entries were read. */
int scores_load(ScoreEntry table[MAX_SCORES]);

/* Add a result and keep the best MAX_SCORES. If the name is already in the
 * table, its old entry is replaced by this one.
 * IN name : player name (letters/digits, may be empty)   score : points */
void scores_add(const char *name, long score);

/* Best clear time (in milliseconds) per level, stored in times.txt.
 * RETURN best clear time in ms for level (1..MAX_LEVELS), or 0 if none yet. */
long scores_best_time(int level);

/* Record a clear time for level.
 * RETURN 1 if it is a new record (and saves times.txt), 0 otherwise. */
int scores_record_time(int level, long clear_ms);

/* Load Endless Mode records from userdata/endless.txt.
 * OUT best_wave, best_score : highest wave and score (either may be NULL). */
void scores_endless_load(int *best_wave, long *best_score);

/* Record an Endless Mode result if wave or score beats the stored record.
 * IN wave : wave reached   score : points earned
 * RETURN 1 if a new record was saved, 0 otherwise. */
int scores_endless_record(int wave, long score);

#endif
