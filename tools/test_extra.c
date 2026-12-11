/*
 * test_extra.c - checks the extras: level sharing (codes and files),
 * the scoreboard and the "new in this level" hints.
 *   make test        (runs this and test_rules.c)
 * Run from the game folder. It works in a scratch folder (_testwork/), so
 * your own scores.txt and shared/ files are never touched.
 */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
  #include <direct.h>
  #define chdir _chdir
  #define rmdir _rmdir
#else
  #include <unistd.h>
#endif
#include "share.h"
#include "scores.h"
#include "hints.h"
#include "endless.h"
#include "save.h"
#include "settings.h"
#include "net.h"
#include "solver.h"
#include "level.h"
#include "platform.h"
#include "pad.h"
#include <stdint.h>

static int failures, checks;

#define CHECK(cond) do { checks++; if (!(cond)) { failures++; \
    printf("  FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static int same_level(const LevelData *a, const LevelData *b)
{
    return strcmp(a->password, b->password) == 0 &&
           strcmp(a->title, b->title) == 0 &&
           memcmp(&a->mods, &b->mods, sizeof a->mods) == 0 &&
           memcmp(a->cell, b->cell, sizeof a->cell) == 0;
}

/* a minimal level that passes level_check */
static void simple(LevelData *ld)
{
    memset(ld, 0, sizeof *ld);
    strcpy(ld->password, "TEST");
    strcpy(ld->title, "Test Level");
    ld->cell[0][0] = ld->cell[0][19] = ld->cell[9][0] = ld->cell[9][19] = C_BIRD;
    ld->cell[5][10] = C_SNOOPY;
}

/* ------------------------------------------------------------- sharing */

static void t_roundtrip_all_levels(void)
{
    int n, count = level_count(), longest = 0, shortest = 9999;

    CHECK(count >= 26);
    for (n = 1; n <= count; n++) {
        LevelData a, b;
        char code[SHARE_CODE_MAX], why[80];
        int len;
        if (!level_load(n, &a)) { CHECK(0); continue; }
        CHECK(share_encode(&a, code, sizeof code));
        CHECK(share_decode(code, &b, why, sizeof why));
        CHECK(same_level(&a, &b));
        len = (int)strlen(code);
        if (len > longest) longest = len;
        if (len < shortest) shortest = len;
        CHECK(strchr(code, ' ') == NULL);
    }
    printf("  code length over %d levels: %d to %d characters\n", count, shortest, longest);
    CHECK(longest < SHARE_CODE_MAX);
}

static void t_damaged_codes(void)
{
    LevelData a, b;
    char code[SHARE_CODE_MAX], bad[SHARE_CODE_MAX], why[80];
    size_t i, len, pre = strlen(SHARE_PREFIX);
    int detected = 0, tried = 0;

    level_load(24, &a);
    share_encode(&a, code, sizeof code);
    len = strlen(code);
    CHECK(share_decode(code, &b, why, sizeof why));

    for (i = pre; i < len; i++) {               /* change each character in turn */
        strcpy(bad, code);
        bad[i] = bad[i] == 'A' ? 'B' : 'A';
        tried++;
        if (!share_decode(bad, &b, why, sizeof why)) detected++;
    }
    CHECK(detected == tried);                   /* the checksum sees every one */

    strcpy(bad, code);
    bad[len - 5] = 0;                           /* cut short */
    CHECK(!share_decode(bad, &b, why, sizeof why));
    CHECK(!share_decode("", &b, why, sizeof why));
    CHECK(!share_decode("hello", &b, why, sizeof why));
    CHECK(!share_decode(SHARE_PREFIX, &b, why, sizeof why));
    CHECK(!share_decode(SHARE_PREFIX "!!!!!!!!!!", &b, why, sizeof why));
    CHECK(strstr(why, "damaged") != NULL);
    share_decode("hello", &b, why, sizeof why);
    CHECK(strstr(why, "not a Snoopy") != NULL);

    {                                           /* line breaks and spaces are ignored */
        char spaced[SHARE_CODE_MAX + 16];
        snprintf(spaced, sizeof spaced, "  %.20s\n  %s \r\n", code, code + 20);
        CHECK(share_decode(spaced, &b, why, sizeof why));
        CHECK(same_level(&a, &b));
    }
}

static void t_rules_enforced(void)
{
    LevelData ok, bad, out;
    char code[SHARE_CODE_MAX], why[80];

    simple(&ok);
    share_encode(&ok, code, sizeof code);
    CHECK(share_decode(code, &out, why, sizeof why) && same_level(&ok, &out));

    bad = ok;                                   /* three balls: not allowed */
    bad.cell[1][1] = bad.cell[2][2] = bad.cell[3][3] = C_BALL;
    share_encode(&bad, code, sizeof code);
    CHECK(!share_decode(code, &out, why, sizeof why));
    CHECK(strstr(why, "balls") != NULL);

    bad = ok;                                   /* two Snoopies */
    bad.cell[1][1] = C_SNOOPY;
    share_encode(&bad, code, sizeof code);
    CHECK(!share_decode(code, &out, why, sizeof why));

    bad = ok;                                   /* absurd modifiers */
    bad.mods.ball_ms = 1;
    share_encode(&bad, code, sizeof code);
    CHECK(!share_decode(code, &out, why, sizeof why));
    CHECK(strstr(why, "range") != NULL);
    bad = ok;
    bad.mods.fog = 40;
    share_encode(&bad, code, sizeof code);
    CHECK(!share_decode(code, &out, why, sizeof why));

    bad = ok;                                   /* a title that would break a file */
    strcpy(bad.title, "#sneaky");
    share_encode(&bad, code, sizeof code);
    CHECK(!share_decode(code, &out, why, sizeof why));
    bad = ok;
    strcpy(bad.password, "A/B");
    share_encode(&bad, code, sizeof code);
    CHECK(!share_decode(code, &out, why, sizeof why));

    ok.mods.fog = 3; ok.mods.time_s = 90; ok.mods.ball_ms = 150;
    ok.mods.blink_ms = 1200; ok.mods.patrol_ms = 250; ok.mods.reverse = 1;
    share_encode(&ok, code, sizeof code);       /* every modifier survives */
    CHECK(share_decode(code, &out, why, sizeof why) && same_level(&ok, &out));
}

static void t_files(void)
{
    LevelData a, b;
    char path[160], why[80], typed[160];

    level_load(17, &a);
    strcpy(a.password, "SHARETEST");
    CHECK(share_export(&a, path, sizeof path));
    CHECK(strcmp(path, "shared/SHARETEST.snoopy") == 0);
    CHECK(level_load_file(path, &b) && same_level(&a, &b));    /* it is a level file */

    CHECK(share_import("SHARETEST", &b, why, sizeof why) && same_level(&a, &b));
    CHECK(share_import("shared/SHARETEST.snoopy", &b, why, sizeof why));
    CHECK(share_import("  SHARETEST  ", &b, why, sizeof why));
    CHECK(!share_import("NOSUCHFILE", &b, why, sizeof why));
    CHECK(strstr(why, "no such file") != NULL);
    CHECK(!share_import("   ", &b, why, sizeof why));

    {   /* the code inside the file works as a code too */
        char line[512], code[SHARE_CODE_MAX] = "";
        FILE *f = fopen(path, "r");
        while (f && fgets(line, sizeof line, f))
            if (strncmp(line, "# code: ", 8) == 0) {
                snprintf(code, sizeof code, "%.*s", SHARE_CODE_MAX - 1, line + 8);
                code[strcspn(code, "\r\n")] = 0;
            }
        if (f) fclose(f);
        CHECK(strncmp(code, SHARE_PREFIX, 5) == 0);
        snprintf(typed, sizeof typed, "%s", code);
        CHECK(share_import(typed, &b, why, sizeof why) && same_level(&a, &b));
    }

    {   /* a path in the password never escapes the shared/ folder */
        LevelData evil = a;
        strcpy(evil.password, "../../x");
        CHECK(share_export(&evil, path, sizeof path));
        CHECK(strncmp(path, "shared/", 7) == 0 && strstr(path, "..") == NULL);
        remove(path);
    }
    remove("shared/SHARETEST.snoopy");
}

/* ------------------------------------------------------------ scoreboard */

static void t_scores(void)
{
    ScoreEntry t[MAX_SCORES];
    int n, i;

    remove("userdata/scores.txt");
    scores_add("alice", 500);
    scores_add("Bob", 900);
    scores_add("carol", 700);
    n = scores_load(t);
    CHECK(n == 3 && strcmp(t[0].name, "BOB") == 0 && strcmp(t[1].name, "CAROL") == 0);

    scores_add("ALICE", 1200);                  /* same name, any case: replaced */
    n = scores_load(t);
    CHECK(n == 3);
    CHECK(strcmp(t[0].name, "ALICE") == 0 && t[0].score == 1200);
    CHECK(strcmp(t[1].name, "BOB") == 0 && strcmp(t[2].name, "CAROL") == 0);

#if !SCORES_KEEP_BEST
    scores_add("bob", 100);                     /* a lower score replaces too */
    n = scores_load(t);
    CHECK(n == 3 && strcmp(t[2].name, "BOB") == 0 && t[2].score == 100);
#endif

    scores_add("", 50);                         /* empty name = ANON, once */
    scores_add("???", 60);
    n = scores_load(t);
    for (i = 0; i < n; i++) CHECK(strcmp(t[i].name, "ANON") != 0 || t[i].score == 60);

    remove("userdata/scores.txt");                       /* a full table stays at 10 */
    for (i = 0; i < 14; i++) {
        char name[8];
        snprintf(name, sizeof name, "P%d", i);
        scores_add(name, 100 + i * 10);
    }
    n = scores_load(t);
    CHECK(n == MAX_SCORES && t[0].score == 230);
    scores_add("P13", 10);                      /* replaced even though it is lower */
    n = scores_load(t);
    {
        int seen = 0;
        for (i = 0; i < n; i++) seen += strcmp(t[i].name, "P13") == 0;
        CHECK(seen <= 1);
    }

    {   /* doubles left by an older version are cleaned up */
        FILE *f = fopen("userdata/scores.txt", "w");
        fputs("ZED 900\nAMY 800\nZED 700\nZED 100\n", f);
        fclose(f);
        scores_add("zed", 650);
        n = scores_load(t);
        CHECK(n == 2 && strcmp(t[0].name, "AMY") == 0 && strcmp(t[1].name, "ZED") == 0 &&
              t[1].score == 650);
    }
    remove("userdata/scores.txt");
}


/* ----------------------------------------------------------------- hints */

static int has_hint(const Hints *h, const char *name)
{
    int i;
    for (i = 0; i < h->n; i++)
        if (strcmp(h->e[i].name, name) == 0) return 1;
    return 0;
}

static void t_hints(void)
{
    int n, i, j, count = level_count(), seen_total = 0;
    char names[200][24];
    Hints h;
    LevelData ld;

    level_load(1, &ld);                         /* level 1 teaches the basics */
    hints_build(&h, 1, &ld);
    CHECK(has_hint(&h, "SNOOPY") && has_hint(&h, "BIRD") && has_hint(&h, "BALL") &&
          has_hint(&h, "WALL"));

    level_load(2, &ld);                         /* then one new block at a time */
    hints_build(&h, 2, &ld);
    CHECK(h.n == 1 && has_hint(&h, "BREAKABLE"));
    level_load(7, &ld);
    hints_build(&h, 7, &ld);
    CHECK(h.n == 0);                            /* nothing new: no bar by itself */
    level_load(14, &ld);
    hints_build(&h, 14, &ld);
    CHECK(has_hint(&h, "PLATE") && has_hint(&h, "DOOR") && !has_hint(&h, "BREAKABLE"));
    level_load(17, &ld);
    hints_build(&h, 17, &ld);
    CHECK(h.n == 1 && has_hint(&h, "TELEPORTER"));   /* A, B, C are one hint */
    level_load(23, &ld);
    hints_build(&h, 23, &ld);
    CHECK(h.n == 1 && has_hint(&h, "FOG"));
    level_load(25, &ld);
    hints_build(&h, 25, &ld);
    CHECK(h.n == 1 && has_hint(&h, "REVERSED"));
    level_load(26, &ld);
    hints_build(&h, 26, &ld);
    CHECK(h.n == 0);

    /* over the whole game, nothing is announced twice */
    for (n = 1; n <= count; n++) {
        level_load(n, &ld);
        hints_build(&h, n, &ld);
        for (i = 0; i < h.n; i++) {
            CHECK(h.e[i].text && strlen(h.e[i].text) > 10 && strlen(h.e[i].text) < 90);
            CHECK(strlen(h.e[i].name) <= 17);   /* it must fit beside the picture */
            for (j = 0; j < seen_total; j++) CHECK(strcmp(names[j], h.e[i].name) != 0);
            if (seen_total < 200) strcpy(names[seen_total++], h.e[i].name);
        }
    }

    /* a level of your own: only what the earlier levels did not show */
    level_load(3, &ld);
    ld.cell[1][1] = C_TELE_A;                   /* a teleporter in level 3 */
    hints_build(&h, 3, &ld);
    CHECK(has_hint(&h, "TELEPORTER") && has_hint(&h, "CRATE"));
    hints_build(&h, count + 1, &ld);            /* ...but known once all levels are before it */
    CHECK(!has_hint(&h, "TELEPORTER"));

    /* the bar: opens for 10 s, closes by itself, toggles */
    hints_build(&h, 1, &ld);
    CHECK(!h.open);
    hints_open(&h);
    CHECK(h.open && h.left_ms == HINT_OPEN_MS);
    hints_update(&h, 9000);
    CHECK(h.open);
    hints_update(&h, 999);
    CHECK(h.open);
    hints_update(&h, 2);
    CHECK(!h.open);
    hints_toggle(&h);
    CHECK(h.open && h.left_ms == HINT_OPEN_MS);
    hints_toggle(&h);
    CHECK(!h.open);
    hints_update(&h, 5000);                     /* a closed bar stays closed */
    CHECK(!h.open);
}

/* ------------------------------------------------------------ controller */
#ifdef __linux__
/* the events a Linux joystick sends, written into a file we read back */
typedef struct { uint32_t time; int16_t value; uint8_t type, number; } JsEv;

static FILE *joy;

static void joy_send(int type, int number, int value)
{
    JsEv e;
    e.time = 0; e.value = (int16_t)value; e.type = (uint8_t)type; e.number = (uint8_t)number;
    fwrite(&e, sizeof e, 1, joy);
    fflush(joy);
}

#define JB 1                                    /* a button */
#define JA 2                                    /* an axis  */

static void t_pad(void)
{
    remove("joy.bin");
    joy = fopen("joy.bin", "wb");
    setenv("SNOOPY_JOYSTICK", "joy.bin", 1);
    pad_init();
    CHECK(pad_connected());
    CHECK(pad_key() == K_NONE);                 /* nothing sent yet */

    joy_send(JB | 0x80, 0, 0);                  /* connection state: not presses */
    joy_send(JA | 0x80, 0, 0);
    CHECK(pad_key() == K_NONE);

    joy_send(JB, 0, 1); joy_send(JB, 0, 0);     /* A pressed and let go */
    plat_sleep(10);
    CHECK(pad_key() == K_ENTER);
    CHECK(pad_key() == K_NONE);                 /* a release makes no key */

    joy_send(JB, 1, 1); joy_send(JB, 2, 1); joy_send(JB, 3, 1);
    joy_send(JB, 7, 1); joy_send(JB, 6, 1);     /* B, X, Y, START, BACK */
    plat_sleep(10);
    CHECK(pad_key() == K_ESC);
    CHECK(pad_key() == 'h');
    CHECK(pad_key() == 'm');
    CHECK(pad_key() == 'p');
    CHECK(pad_key() == 'h');
    CHECK(pad_key() == K_NONE);
    joy_send(JB, 4, 1); joy_send(JB, 5, 1);     /* shoulders: not used */
    plat_sleep(10);
    CHECK(pad_key() == K_NONE);

    pad_yesno(1);                               /* a question box: A = y, B = n */
    joy_send(JB, 0, 1); joy_send(JB, 1, 1);
    plat_sleep(10);
    CHECK(pad_key() == 'y');
    CHECK(pad_key() == 'n');
    pad_yesno(0);

    joy_send(JA, 0, 32000);                     /* stick right: one key at once... */
    plat_sleep(10);
    CHECK(pad_key() == K_RIGHT);
    CHECK(pad_key() == K_NONE);
    plat_sleep(380);                            /* ...then it repeats while held */
    CHECK(pad_key() == K_RIGHT);
    CHECK(pad_key() == K_NONE);
    plat_sleep(130);
    CHECK(pad_key() == K_RIGHT);
    joy_send(JA, 0, 0);                         /* let go: it stops */
    plat_sleep(400);
    CHECK(pad_key() == K_NONE);

    joy_send(JA, 0, 9000);                      /* a gentle push is not a direction */
    joy_send(JA, 1, -9000);
    plat_sleep(10);
    CHECK(pad_key() == K_NONE);
    joy_send(JA, 0, 0); joy_send(JA, 1, 0);

    joy_send(JA, 7, -32767);                    /* D-pad up, then left (hat axes) */
    plat_sleep(10);
    CHECK(pad_key() == K_UP);
    joy_send(JA, 7, 0); joy_send(JA, 6, -32767);
    plat_sleep(10);
    CHECK(pad_key() == K_LEFT);
    joy_send(JA, 1, 32000);                     /* stick down while left is held */
    plat_sleep(10);
    CHECK(pad_key() == K_DOWN);
    joy_send(JA, 1, 0); joy_send(JA, 6, 0);
    plat_sleep(400);
    CHECK(pad_key() == K_NONE);

    joy_send(JA, 0, -32000); joy_send(JA, 0, 32000);   /* quick flicks are not lost */
    plat_sleep(10);
    CHECK(pad_key() == K_LEFT);
    CHECK(pad_key() == K_RIGHT);
    joy_send(JA, 0, 0);

    fclose(joy);
    unsetenv("SNOOPY_JOYSTICK");
    remove("joy.bin");
}
#endif

static void t_enhancements(void)
{
    LevelData pack[3], out[3];
    char pcode[SHARE_PACK_MAX], why[80];
    int count = 0;
    Hints h;

    /* level packs */
    CHECK(level_load(1, &pack[0]));
    CHECK(level_load(2, &pack[1]));
    CHECK(level_load(3, &pack[2]));
    CHECK(share_pack_encode(pack, 3, pcode, sizeof pcode));
    CHECK(strncmp(pcode, SHARE_PACK_PREFIX, strlen(SHARE_PACK_PREFIX)) == 0);
    CHECK(share_pack_decode(pcode, out, 3, &count, why, sizeof why));
    CHECK(count == 3);
    CHECK(strcmp(out[0].title, pack[0].title) == 0);
    CHECK(strcmp(out[2].password, pack[2].password) == 0);
    pcode[10] = pcode[10] == 'A' ? 'B' : 'A';
    CHECK(!share_pack_decode(pcode, out, 3, &count, why, sizeof why));

    /* best times per level */
    remove("userdata/times.txt");
    CHECK(scores_best_time(1) == 0);
    CHECK(scores_record_time(1, 25000) == 1);
    CHECK(scores_best_time(1) == 25000);
    CHECK(scores_record_time(1, 30000) == 0);
    CHECK(scores_record_time(1, 18500) == 1);
    CHECK(scores_best_time(1) == 18500);
    remove("userdata/times.txt");

    /* per-player hint memory and paging */
    hints_seen_reset();
    hints_build_seen(&h, &pack[0]);
    CHECK(h.n >= 3);
    hints_mark_seen(&h);
    hints_build_seen(&h, &pack[0]);
    CHECK(h.n == 0);
    hints_build_seen(&h, &pack[1]);
    CHECK(h.n >= 1);                            /* crate is still new */
    hints_open(&h);
    h.page_end = 1;
    if (h.n > 1) {
        hints_next_page(&h);
        CHECK(h.offset == 1);
        hints_prev_page(&h);
        CHECK(h.offset == 0);
    }
    hints_build_full(&h, &pack[0]);
    CHECK(has_hint(&h, "KEYBOARD (PLAY)") && has_hint(&h, "KEYBOARD (MENU)") &&
          !has_hint(&h, "CONTROLLER") && has_hint(&h, "SNOOPY") &&
          has_hint(&h, "BIRD"));
    hints_seen_reset();

    /* endless mode generator: waves 1..25 valid, solvable, varied & scaling */
    {
        int w, bw = 0, unique_titles = 0;
        long bs = 0;
        LevelData w1, w10, w20;
        char seen_arch[6] = { 0 };
        static const char *const ARCHS[6] = {
            "Vaults", "Fortress", "Wings", "Courtyards", "Sanctum", "Islands"
        };
        for (w = 1; w <= 25; w++) {
            LevelData eld;
            int a;
            endless_generate(w, (unsigned int)(100 + w * 17), &eld);
            CHECK(level_check(&eld, why, sizeof why));
            CHECK(solver_solve(&eld, NULL, NULL, 60000, 0) > 0);
            for (a = 0; a < 6; a++)
                if (strstr(eld.title, ARCHS[a])) seen_arch[a] = 1;
        }
        for (w = 0; w < 6; w++) unique_titles += seen_arch[w];
        CHECK(unique_titles >= 4);              /* hits multiple distinct archetypes */
        endless_generate(1, 777, &w1);
        endless_generate(10, 777, &w10);
        endless_generate(20, 777, &w20);
        CHECK(level_check(&w20, why, sizeof why));
        CHECK(solver_solve(&w20, NULL, NULL, 60000, 0) > 0);
        CHECK(w10.mods.time_s > 0 && w20.mods.time_s < w10.mods.time_s);
        CHECK(w10.mods.ball_ms > 0 && w20.mods.ball_ms < w10.mods.ball_ms);
        CHECK(w1.mods.time_s == 0 && w10.mods.time_s < 120);
        remove("userdata/endless.txt");
        CHECK(scores_endless_record(4, 12000) == 1);
        scores_endless_load(&bw, &bs);
        CHECK(bw == 4 && bs == 12000);
        CHECK(scores_endless_record(2, 5000) == 0);
        remove("userdata/endless.txt");
    }

    /* LAN multiplayer loopback test */
    {
        NetConn host, cli;
        LevelData ld_in, ld_out;
        Game g1, g2;
        NetSnap s_out, s_in;

        CHECK(level_load(1, &ld_in));
        CHECK(net_host_start(&host, 17777));
        CHECK(net_join(&cli, "127.0.0.1", 17777));
        CHECK(net_host_poll(&host) == 1);
        CHECK(net_send_level(&host, &ld_in));
        CHECK(net_recv_level(&cli, &ld_out, why, sizeof why));
        CHECK(strcmp(ld_in.title, ld_out.title) == 0);

        game_start_level(&g1, 1, &ld_in, 3, 0);
        g1.birds = 2;
        memset(&g2, 0, sizeof g2);
        net_pack_game(&g1, &s_out);
        CHECK(net_send_snap_reliable(&host, &s_out) == 1);
        plat_sleep(10);
        CHECK(net_recv_snap(&cli, &s_in) == 1);
        net_unpack_game(&s_in, &ld_out, &g2);
        CHECK(g2.birds == 2 && g2.sx == g1.sx && g2.sy == g1.sy);

        /* verify fog reveal on opponent unpack */
        ld_out.mods.fog = 2;
        g2.mods.fog = 2;
        memset(g2.seen, 0, sizeof g2.seen);
        g1.sx = 10;
        g1.sy = 5;
        net_pack_game(&g1, &s_out);
        net_unpack_game(&s_out, &ld_out, &g2);
        CHECK(g2.seen[5][10] == 1);

        net_close(&cli);
        net_close(&host);
    }

    /* 4-player LAN loopback star-relay test (host + 3 clients = max 4 players) */
    {
        NetConn host, cli[3];
        LevelData ld_in, ld_c[3];
        Game g_p2;
        NetSnap s_out, s_in[8];
        int i, nr;

        CHECK(level_load(1, &ld_in));
        CHECK(net_host_start(&host, 17778));
        for (i = 0; i < 3; i++) {
            CHECK(net_join(&cli[i], "127.0.0.1", 17778));
            CHECK(net_host_poll(&host) == 1);
        }
        CHECK(host.npeers == 3 && host.nplayers == 4);
        CHECK(net_host_broadcast_level(&host, &ld_in) == 3);
        for (i = 0; i < 3; i++) {
            CHECK(net_recv_level(&cli[i], &ld_c[i], why, sizeof why));
            CHECK(cli[i].nplayers == 4 && cli[i].my_id == i + 1);
            CHECK(strcmp(ld_c[i].title, ld_in.title) == 0);
        }

        /* Client 0 (P2) sends snapshot -> Host receives & relays to Client 1 (P3) and Client 2 (P4) */
        game_start_level(&g_p2, 1, &ld_in, 3, 0);
        g_p2.birds = 3;
        net_pack_game(&g_p2, &s_out);
        CHECK(net_send_snap_reliable(&cli[0], &s_out) == 1);
        plat_sleep(10);
        nr = net_poll_snaps(&host, s_in, 8);
        CHECK(nr == 1 && s_in[0].player_id == 1 && s_in[0].birds == 3);
        plat_sleep(10);
        nr = net_poll_snaps(&cli[1], s_in, 8);
        CHECK(nr == 1 && s_in[0].player_id == 1 && s_in[0].birds == 3);
        nr = net_poll_snaps(&cli[2], s_in, 8);
        CHECK(nr == 1 && s_in[0].player_id == 1 && s_in[0].birds == 3);

        for (i = 0; i < 3; i++) net_close(&cli[i]);
        net_close(&host);
    }

    /* wrapped multi-line whitespace inside SNPK1- pack code */
    {
        char wrapped[SHARE_PACK_MAX + 32];
        size_t i, j = 0;
        CHECK(share_pack_encode(pack, 2, pcode, sizeof pcode));
        for (i = 0; pcode[i] && j < sizeof wrapped - 3; i++) {
            wrapped[j++] = pcode[i];
            if (i > 0 && i % 40 == 0) { wrapped[j++] = '\r'; wrapped[j++] = '\n'; }
        }
        wrapped[j] = 0;
        count = 0;
        CHECK(share_pack_decode(wrapped, out, SHARE_PACK_MAX_LEVELS, &count,
                                why, sizeof why));
        CHECK(count == 2 && strcmp(out[0].title, pack[0].title) == 0 &&
              strcmp(out[1].title, pack[1].title) == 0);
    }

    /* save/load game round-trip, case-insensitivity, CRLF & settings persistence */
    {
        LevelData ld;
        Game g1, g2;
        FILE *f;

        CHECK(level_load(26, &ld));
        game_start_level(&g1, 26, &ld, 4, 12300);
        g1.birds = 2;
        g1.keys = 1;
        g1.shield = 1;
        g1.inv_ms = 500;
        g1.time_left_ms = 43210;
        g1.cell[1][1] = C_CRACKED;
        g1.pushed[2][2] = 5;
        g1.seen[3][3] = 1;

        CHECK(save_game(&g1, "MySlot"));
        /* case-insensitive load (controller uppercase vs keyboard lowercase) */
        CHECK(load_game(&g2, "myslot"));
        CHECK(g2.level == 26 && g2.lives == 4 && g2.score == 12300);
        CHECK(g2.birds == 2 && g2.keys == 1 && g2.shield == 1 && g2.inv_ms == 500);
        CHECK(g2.time_left_ms == 43210 && g2.time_total_ms == g1.time_total_ms);
        CHECK(g2.sx == g1.sx && g2.sy == g1.sy && g2.face == g1.face);
        CHECK(g2.nballs == g1.nballs && g2.npatrol == g1.npatrol);
        CHECK(g2.mods.fog == g1.mods.fog && g2.mods.patrol_ms == g1.mods.patrol_ms);
        CHECK(g2.cell[1][1] == C_CRACKED && g2.pushed[2][2] == 5 && g2.seen[3][3] == 1);

        /* path-traversal sanitization */
        CHECK(save_game(&g1, "../evil"));
        CHECK(load_game(&g2, "evil"));
        remove("userdata/evil.sav");

        /* cross-OS CRLF line endings in save file */
        {
            char raw[4096], crlf[4800];
            size_t n, i, j = 0;
            f = fopen("userdata/myslot.sav", "r");
            CHECK(f != NULL);
            if (f) {
                n = fread(raw, 1, sizeof raw - 1, f);
                fclose(f);
                for (i = 0; i < n && j < sizeof crlf - 2; i++) {
                    if (raw[i] == '\n') crlf[j++] = '\r';
                    crlf[j++] = raw[i];
                }
                f = fopen("userdata/crlfslot.sav", "wb");
                if (f) { fwrite(crlf, 1, j, f); fclose(f); }
                CHECK(load_game(&g2, "crlfslot"));
                CHECK(g2.level == 26 && g2.cell[1][1] == C_CRACKED);
                remove("userdata/crlfslot.sav");
            }
        }
        remove("userdata/myslot.sav");
        CHECK(!load_game(&g2, "does_not_exist"));

        /* settings defaults, save, reload, and out-of-range theme guard */
        remove("userdata/settings.txt");
        settings_load();
        CHECK(settings.theme == 0 && settings.windowed == 0 && settings.sound == 1 &&
              settings.easy_speed == 0 && settings.endless_unlocked == 0 &&
              settings.show_hints == 1);
        settings.theme = 4;
        settings.windowed = 1;
        settings.sound = 0;
        settings.easy_speed = 1;
        settings.endless_unlocked = 1;
        settings.show_hints = 0;
        CHECK(settings_save());
        memset(&settings, 0, sizeof settings);
        settings_load();
        CHECK(settings.theme == 4 && settings.windowed == 1 && settings.sound == 0 &&
              settings.easy_speed == 1 && settings.endless_unlocked == 1 &&
              settings.show_hints == 0);
        f = fopen("userdata/settings.txt", "w");
        if (f) { fprintf(f, "theme 99\nwindowed 1\n"); fclose(f); }
        settings_load();
        CHECK(settings.theme == 0 && settings.windowed == 1);
        remove("userdata/settings.txt");
    }
}

int main(void)
{
    plat_mkdir("_testwork");                    /* the work happens in here */
    if (chdir("_testwork") != 0) { printf("cannot enter _testwork\n"); return 1; }
    t_roundtrip_all_levels();
    t_damaged_codes();
    t_rules_enforced();
    t_files();
    t_scores();
    t_hints();
#ifdef __linux__
    t_pad();
#endif
    t_enhancements();
    if (chdir("..") == 0) {
        rmdir("_testwork/shared");
        rmdir("_testwork/userdata");
        rmdir("_testwork");
    }
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
