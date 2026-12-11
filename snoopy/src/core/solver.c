/* solver.c - see solver.h */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "solver.h"
#include "game.h"

#define DEFAULT_LIMIT 250000
#define HEUR_WEIGHT   2

typedef struct { int parent; unsigned char act; int g; } Node;
typedef struct { int f, seq, id; } HeapItem;

typedef struct {
    Node *node;
    int nnodes, limit;
    HeapItem *heap;
    int nheap, seq;
    uint64_t *seen;
    size_t seen_size;
    LevelData start;
    int need_items;
} SolverCtx;

/* Advance slides and ice glides in g until all motion stops (capped at 400 steps). */
static void settle(Game *g)
{
    int n = 0, i, moving;

    do {
        moving = g->ice_dir >= 0;
        for (i = 0; i < MAX_SLIDES; i++) moving |= g->slide[i].active;
        if (moving) game_update(g, SLIDE_STEP_MS);
    } while (moving && ++n < 400);
}

/* Initialize g in puzzle mode from ld (no clock, balls, patrols, or blinking solids). */
static void make_start(Game *g, const LevelData *ld)
{
    game_start_level(g, 1, ld, 3, 0);
    g->puzzle = 1;
    g->blink_phase = 1;
    g->nballs = 0;
    g->npatrol = 0;
    if (g->mbird.on) {                  /* the moving bird counts as a bird */
        g->cell[g->mbird.y][g->mbird.x] = C_BIRD;
        g->mbird.on = 0;
    }
}

/* apply one action (0-3 walk, 4-7 break). RETURN 0 if it is not allowed */
static int apply(Game *g, int a)
{
    int d = a & 3;

    if (a >= 4) {
        int x = g->sx + (d == RIGHT) - (d == LEFT);
        int y = g->sy + (d == DOWN) - (d == UP);
        int k;
        if (x < 0 || x >= LV_W || y < 0 || y >= LV_H) return 0;
        k = g->cell[y][x];
        if (k != C_BREAK && k != C_TOUGH && k != C_CRACKED) return 0;
        game_move(g, d);                /* turns to face it */
        game_break(g);
    } else {
        game_move(g, d);
    }
    settle(g);
    return g->state != GS_DEAD && g->state != GS_TIMEUP;
}

/* Compute a 64-bit FNV-1a hash of the puzzle-relevant state of g (never 0). */
static uint64_t hash_state(const Game *g)
{
    uint64_t h = 1469598103934665603ULL;
    const unsigned char *p;
    size_t i, n;
    const unsigned char *parts[3] = { &g->cell[0][0], &g->floor[0][0], &g->pushed[0][0] };
    int k;

    for (k = 0; k < 3; k++) {
        p = parts[k];
        n = LV_W * LV_H;
        for (i = 0; i < n; i++) { h ^= p[i]; h *= 1099511628211ULL; }
    }
    h ^= (uint64_t)(g->sx + 1); h *= 1099511628211ULL;
    h ^= (uint64_t)(g->sy + 1); h *= 1099511628211ULL;
    h ^= (uint64_t)(g->keys + 1); h *= 1099511628211ULL;
    h ^= (uint64_t)(g->shield + 7); h *= 1099511628211ULL;
    return h ? h : 1;
}

/* Insert hash h into ctx->seen open-addressing table. RETURN 1 if new, 0 if duplicate. */
static int mark_seen(SolverCtx *ctx, uint64_t h)
{
    size_t mask = ctx->seen_size - 1;
    size_t i = (size_t)(h & mask);

    while (ctx->seen[i]) {
        if (ctx->seen[i] == h) return 0;
        i = (i + 1) & mask;
    }
    ctx->seen[i] = h;
    return 1;
}

/* RETURN the number of uncollected power-ups (clock, heart, shield) left in g. */
static int items_left(const Game *g)
{
    int x, y, n = 0;
    for (y = 0; y < LV_H; y++)
        for (x = 0; x < LV_W; x++)
            n += g->cell[y][x] == C_CLOCK || g->cell[y][x] == C_HEART ||
                 g->cell[y][x] == C_SHIELD;
    return n;
}

/* Admissible-style distance estimate from g to collecting all remaining birds (and items). */
static int heuristic(const SolverCtx *ctx, const Game *g)
{
    int x, y, best = 1000, count = 0, items = 0;

    for (y = 0; y < LV_H; y++)
        for (x = 0; x < LV_W; x++) {
            int k = g->cell[y][x];
            if (k == C_BIRD) {
                int d = abs(x - g->sx) + abs(y - g->sy);
                count++;
                if (d < best) best = d;
            } else if (ctx->need_items && (k == C_CLOCK || k == C_HEART || k == C_SHIELD)) {
                items++;
            }
        }
    return count ? best + 8 * (count - 1) + 6 * items : 6 * items;
}

/* Push node id with priority f into ctx->heap (min-heap, FIFO tie-breaking). */
static void heap_push(SolverCtx *ctx, int f, int id)
{
    int i = ctx->nheap++;
    HeapItem it;

    it.f = f;
    it.seq = ctx->seq++;
    it.id = id;
    while (i > 0) {
        int p = (i - 1) / 2;
        if (ctx->heap[p].f < it.f ||
            (ctx->heap[p].f == it.f && ctx->heap[p].seq < it.seq)) break;
        ctx->heap[i] = ctx->heap[p];
        i = p;
    }
    ctx->heap[i] = it;
}

/* Pop and RETURN the node id with lowest (f, seq) from ctx->heap. */
static int heap_pop(SolverCtx *ctx)
{
    int top = ctx->heap[0].id, i = 0;
    HeapItem it = ctx->heap[--ctx->nheap];

    for (;;) {
        int c = 2 * i + 1;
        if (c >= ctx->nheap) break;
        if (c + 1 < ctx->nheap && (ctx->heap[c + 1].f < ctx->heap[c].f ||
            (ctx->heap[c + 1].f == ctx->heap[c].f &&
             ctx->heap[c + 1].seq < ctx->heap[c].seq))) c++;
        if (it.f < ctx->heap[c].f ||
            (it.f == ctx->heap[c].f && it.seq < ctx->heap[c].seq)) break;
        ctx->heap[i] = ctx->heap[c];
        i = c;
    }
    if (ctx->nheap > 0) ctx->heap[i] = it;
    return top;
}

/* Reconstruct the Game state at search node id by replaying actions from ctx->start. */
static void rebuild(const SolverCtx *ctx, Game *g, int id)
{
    unsigned char acts[SOLVER_PATH_MAX];
    int n = 0, i;

    while (ctx->node[id].parent >= 0 && n < SOLVER_PATH_MAX) {
        acts[n++] = ctx->node[id].act;
        id = ctx->node[id].parent;
    }
    make_start(g, &ctx->start);
    for (i = n - 1; i >= 0; i--) apply(g, acts[i]);
}

int solver_solve(const LevelData *ld, unsigned char *path, int *expanded,
                 int node_limit, int need_items)
{
    SolverCtx ctx;
    Game g, c;
    int found = 0, len = 0;

    if (node_limit <= 0) node_limit = DEFAULT_LIMIT;
    memset(&ctx, 0, sizeof ctx);
    ctx.limit = node_limit;
    ctx.start = *ld;
    ctx.need_items = need_items;
    ctx.seen_size = (size_t)1 << 20;
    while (ctx.seen_size < (size_t)node_limit * 4 && ctx.seen_size < ((size_t)1 << 23))
        ctx.seen_size <<= 1;

    ctx.node = malloc(sizeof *ctx.node * (size_t)node_limit);
    ctx.heap = malloc(sizeof *ctx.heap * (size_t)node_limit);
    ctx.seen = calloc(ctx.seen_size, sizeof *ctx.seen);
    if (!ctx.node || !ctx.heap || !ctx.seen) {
        free(ctx.node);
        free(ctx.heap);
        free(ctx.seen);
        if (expanded) *expanded = 0;
        return 0;
    }

    make_start(&g, ld);
    ctx.node[0].parent = -1;
    ctx.node[0].g = 0;
    ctx.nnodes = 1;
    mark_seen(&ctx, hash_state(&g));
    heap_push(&ctx, HEUR_WEIGHT * heuristic(&ctx, &g), 0);

    while (ctx.nheap > 0 && !found && ctx.nnodes < ctx.limit - 8) {
        int id = heap_pop(&ctx), a;
        rebuild(&ctx, &g, id);
        for (a = 0; a < 8; a++) {
            c = g;
            if (!apply(&c, a)) continue;
            if (c.state == GS_WON) {
                if (ctx.need_items && items_left(&c)) continue;
                ctx.node[ctx.nnodes].parent = id;
                ctx.node[ctx.nnodes].act = (unsigned char)a;
                ctx.node[ctx.nnodes].g = ctx.node[id].g + 1;
                found = ctx.nnodes++;
                break;
            }
            if (!mark_seen(&ctx, hash_state(&c))) continue;
            ctx.node[ctx.nnodes].parent = id;
            ctx.node[ctx.nnodes].act = (unsigned char)a;
            ctx.node[ctx.nnodes].g = ctx.node[id].g + 1;
            heap_push(&ctx, ctx.node[ctx.nnodes].g + HEUR_WEIGHT * heuristic(&ctx, &c),
                      ctx.nnodes);
            ctx.nnodes++;
        }
    }

    if (expanded) *expanded = ctx.nnodes;
    if (found) {
        unsigned char tmp[SOLVER_PATH_MAX];
        int i, id = found;
        while (ctx.node[id].parent >= 0 && len < SOLVER_PATH_MAX) {
            tmp[len++] = ctx.node[id].act;
            id = ctx.node[id].parent;
        }
        if (path)
            for (i = 0; i < len; i++) path[i] = tmp[len - 1 - i];
    }

    free(ctx.node);
    free(ctx.heap);
    free(ctx.seen);
    return len;
}

int solver_verify(const LevelData *ld, const unsigned char *path, int len)
{
    Game g;
    int i;
    make_start(&g, ld);
    for (i = 0; i < len; i++)
        if (!apply(&g, path[i])) return 0;
    return g.state == GS_WON;
}
