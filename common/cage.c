/* cage.c - THE BIRD CAGE (pocket-cage, 2026-12-13): see cage.h.
 *
 * Everything is measured from the world's size (TANK_W x TANK_H), so the same
 * cage stands in the pocket rectangle, the watch's portrait glass and a tall
 * tablet world. K is the drawing scale: 1 on the watch's 410 px width. */
#include "cage.h"
#include "setup.h"
#ifdef PT_CAGE

#include <math.h>
#include <string.h>
#include "tank.h"
#include "render.h"
#include "tank_events.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ---- the layout ---------------------------------------------------------- */

enum { P_TOP, P_RIGHT, P_MID, P_LOW, N_PERCH };              /* the four dowels, top to bottom */
enum { W_FLOOR = N_PERCH, W_SWING, W_BARS_L, W_BARS_R, N_WHERE };

typedef struct { float x0, x1, y; } perch_t;

static struct {
    bool  ok;
    float k;                         /* drawing scale */
    float cl, cr, cx;                /* the cage's sides and middle */
    float rail, apex, floor_y;       /* the dome's foot, its top, the litter */
    perch_t p[N_PERCH];
    float sw_px, sw_py, sw_len, sw_half;   /* the swing: its pivot, rope length, half its bar */
    float seed_x0, seed_x1, seed_y;  /* the seed cup (on the left bars, beside the middle perch's end) */
    float water_x0, water_x1;        /* the water dish (on the floor) */
    float mirror_x, mirror_y;        /* the mirror (over the right perch's end) */
    float bell_x, bell_y;            /* the bell (over the top perch's end) */
} L;

static void layout(void) {
    if (L.ok) return;
    const float W = TANK_W, H = TANK_H;
    L.k = W / 410.0f;
    L.cl = W * 0.07f; L.cr = W * 0.93f; L.cx = W * 0.5f;
    L.rail = H * 0.23f; L.apex = H * 0.075f;
    L.floor_y = FOOD_FLOOR_Y + 3 < H - 4 ? FOOD_FLOOR_Y + 3 : H - 4;   /* where tank.c lets a pellet come to rest: the litter */
    const float span = L.floor_y - L.rail;
    L.p[P_TOP]   = (perch_t){ W * 0.14f, W * 0.46f, L.rail + span * 0.16f };
    L.p[P_RIGHT] = (perch_t){ W * 0.54f, W * 0.88f, L.rail + span * 0.34f };
    L.p[P_MID]   = (perch_t){ W * 0.21f, W * 0.62f, L.rail + span * 0.55f };
    L.p[P_LOW]   = (perch_t){ W * 0.56f, W * 0.88f, L.rail + span * 0.76f };
    L.sw_px = W * 0.5f; L.sw_py = L.apex + (L.rail - L.apex) * 0.45f; L.sw_len = (L.rail - L.sw_py) + span * 0.06f; L.sw_half = W * 0.075f;
    L.seed_x0 = L.cl + 1; L.seed_x1 = L.p[P_MID].x0 - 2 * L.k; L.seed_y = L.p[P_MID].y - 7 * L.k;
    L.water_x0 = W * 0.64f; L.water_x1 = W * 0.80f;
    L.mirror_x = W * 0.82f; L.mirror_y = L.p[P_RIGHT].y - 22 * L.k;
    L.bell_x = W * 0.19f; L.bell_y = L.p[P_TOP].y - 17 * L.k;
    L.ok = true;
}

/* the swing's sway (radians) and where its bar's middle is */
static float g_sway, g_sway_v;
static void swing_bar(float *x, float *y) { *x = L.sw_px + sinf(g_sway) * L.sw_len; *y = L.sw_py + cosf(g_sway) * L.sw_len; }

/* where feet stand at place w, x along it */
static float where_y(int w, float x) {
    (void)x;
    if (w < N_PERCH) return L.p[w].y - 2.0f * L.k;
    if (w == W_FLOOR) return L.floor_y;
    if (w == W_SWING) { float sx, sy; swing_bar(&sx, &sy); return sy - 1.5f * L.k; }
    return 0;
}
static void where_span(int w, float *x0, float *x1) {
    const float m = 7 * L.k;
    if (w < N_PERCH) { *x0 = L.p[w].x0 + m; *x1 = L.p[w].x1 - m; }
    else if (w == W_FLOOR) { *x0 = L.cl + 3 * m; *x1 = L.cr - 3 * m; }
    else if (w == W_SWING) { *x0 = L.sw_px - L.sw_half + m; *x1 = L.sw_px + L.sw_half - m; }
    else *x0 = *x1 = (w == W_BARS_L ? L.cl + 4 * L.k : L.cr - 4 * L.k);
}

/* ---- the birds -------------------------------------------------------------- */

enum { ACT_SIT, ACT_PECK, ACT_DRINK, ACT_SLEEP, ACT_LOOK, ACT_CLING };

typedef struct {
    bool     init;
    uint32_t uid;
    float    x, y;                   /* the feet */
    int      where;                  /* W_* / P_*; -1 in flight */
    float    off;                    /* on the swing: x from the bar's middle */
    int8_t   face;                   /* +1 right, -1 left */
    /* a flight (or a hop: a short low one) */
    float    ax, ay, bx, by, ft, fdur, arc;
    int      to;
    bool     hop;
    int      act, goal;
    float    dwell, react, hop_in, peck_t, anim, flap;
} bird_t;

static bird_t B[N_FISH_SLOTS];

/* ---- THE CHORES ---- */
#define DROP_MAX 64
#define SEED_PER_PECK 0.02f                  /* 50 pecks to a full cup */
#define WATER_PER_S   0.0025f                /* 400 s of drinking to a full dish */
#define FROM_YOU_PECKS 4                     /* a refill is a feeding: its first pecks are meals from you (a tap's pellets, three or four) */
static struct { float seed, water; int n; float dx[DROP_MAX]; uint8_t kind[DROP_MAX]; int from_you; } C = { 1, 1, 0, {0}, {0}, 0 };
static float g_drop_in[N_FISH_SLOTS];
static float g_cover;                         /* THE COVER: 0 off .. 1 down */
#define COVER_S 1.2f
static float rnd(void);

static void drop_at(float x) {
    if (C.n >= DROP_MAX) return;
    const float x0 = L.cl + 6 * L.k, x1 = L.cr - 6 * L.k;
    C.dx[C.n] = x < x0 ? x0 : x > x1 ? x1 : x;
    C.kind[C.n] = (uint8_t)(rnd() * 3);
    C.n++;
}
static bool   g_on;
static uint32_t g_rng = 0x9e3779b9u;
static float rnd(void) { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return (g_rng >> 8) * (1.0f / 16777216.0f); }
static float rndr(float a, float b) { return a + (b - a) * rnd(); }
static float  g_clock;


void cage_set_on(bool on) { g_on = on; if (!on) memset(B, 0, sizeof B); }
bool cage_on(void) { return g_on; }
bool cage_bird_perched(int i) { return i >= 0 && i < N_FISH_SLOTS && B[i].init && B[i].where >= 0; }
void cage_bird_feet(int i, float *x, float *y) { *x = B[i].x; *y = B[i].y; }
void cage_inside(float *x0, float *x1, float *top, float *floor_y) { layout(); *x0 = L.cl; *x1 = L.cr; *top = L.apex; *floor_y = L.floor_y; }

static float bird_scale(const fish_t *f) { return L.k * 1.45f * (f->size > 0.3f ? f->size : 0.3f); }

/* is x on place w free of the other birds (gap px) */
static bool spot_free(const tank_t *t, int self, int w, float x, float gap) {
    for (int j = 0; j < N_FISH_SLOTS; j++) {
        if (j == self || !tank_swims(t, j) || !B[j].init) continue;
        const int jw = B[j].where >= 0 ? B[j].where : B[j].to;
        const float jx = B[j].where >= 0 ? B[j].x : B[j].bx;
        if (jw == w && fabsf(jx - x) < gap) return false;
    }
    return true;
}
/* a free x on place w near want (or anywhere on it, want < 0) */
static float spot_on(const tank_t *t, int self, int w, float want) {
    float x0, x1; where_span(w, &x0, &x1);
    if (x1 <= x0) return x0;
    const float gap = 15 * L.k;
    if (want < 0) want = rndr(x0, x1);
    for (int n = 0; n < 12; n++) {
        const float d = (n & 1 ? 1 : -1) * gap * 0.5f * (float)((n + 1) / 2);
        float x = want + d; x = x < x0 ? x0 : x > x1 ? x1 : x;
        if (spot_free(t, self, w, x, gap)) return x;
    }
    return want < x0 ? x0 : want > x1 ? x1 : want;
}

static void fly_to(bird_t *b, int w, float x, bool hop) {
    if (b->where == w && fabsf(b->x - x) < 1.5f * L.k) return;
    b->ax = b->x; b->ay = b->y; b->bx = x; b->by = w == W_SWING ? where_y(w, x) : (w == W_BARS_L || w == W_BARS_R) ? b->by : where_y(w, x);
    if (w == W_BARS_L || w == W_BARS_R) b->by = rndr(L.rail + 12 * L.k, L.floor_y - 40 * L.k);
    b->to = w; b->hop = hop; b->ft = 0;
    const float dx = b->bx - b->ax, dy = b->by - b->ay, d = sqrtf(dx * dx + dy * dy);
    b->fdur = hop ? 0.28f : 0.45f + d / (230 * L.k);
    b->arc = hop ? 5 * L.k : 10 * L.k + d * 0.18f;
    if (fabsf(dx) > 0.5f) b->face = dx > 0 ? 1 : -1;
    b->where = -1; b->act = ACT_SIT;
}

/* what the goal asks of a bird: a place and an x on it, and how it faces there */
static void choose(const tank_t *t, int i) {
    bird_t *b = &B[i];
    const fish_t *f = &t->fish[i];
    int w = P_MID; float x = -1; int face = 0;
    switch ((int)f->goal.id) {
    case GOAL_SEEK_FOOD: {
        int best = -1; float bd = 1e9f;
        for (int k = 0; k < MAX_FOOD; k++)
            if (t->food[k].alive && t->food[k].floor_s > 0) { float d = fabsf(t->food[k].x - b->x); if (d < bd) { bd = d; best = k; } }
        if (best >= 0) { w = W_FLOOR; x = t->food[best].x; }
        else { w = P_MID; x = L.p[P_MID].x0 + 8 * L.k; face = -1; }   /* at the seed cup */
        break; }
    case GOAL_VISIT_BUBBLES: w = W_FLOOR; x = L.water_x0 - 7 * L.k; face = 1; break;   /* the water dish */
    case GOAL_FOLLOW_FRIEND: {
        int best = -1; float bd = 1e9f;
        for (int j = 0; j < N_FISH_SLOTS; j++) {
            if (j == i || !tank_swims(t, j) || !B[j].init || B[j].where < 0 || B[j].where == W_BARS_L || B[j].where == W_BARS_R) continue;
            const float d = fabsf(B[j].x - b->x) + fabsf(B[j].y - b->y);
            if (d < bd) { bd = d; best = j; }
        }
        if (best >= 0) { w = B[best].where; x = B[best].x + (rnd() < 0.5f ? -1 : 1) * 15 * L.k; face = B[best].x > x ? 1 : -1; }
        else { w = (int)(rnd() * N_PERCH); }
        break; }
    case GOAL_INSPECT_REEF:
        if (rnd() < 0.5f) { w = P_RIGHT; x = L.mirror_x - 9 * L.k; face = 1; }   /* the mirror */
        else { w = P_TOP; x = L.bell_x + 9 * L.k; face = -1; }                     /* the bell */
        break;
    case GOAL_REST: w = P_TOP; x = -1; break;
    case GOAL_DART_PLAY: w = rnd() < 0.55f ? W_SWING : (int)(rnd() * N_PERCH); break;
    case GOAL_EXPLORE: default: {
        const float r = rnd();
        w = r < 0.14f ? W_BARS_L : r < 0.28f ? W_BARS_R : r < 0.42f ? W_FLOOR : (int)(rnd() * N_PERCH);
        break; }
    }
    if (w == W_BARS_L || w == W_BARS_R) { fly_to(b, w, w == W_BARS_L ? L.cl + 4 * L.k : L.cr - 4 * L.k, false); b->face = w == W_BARS_L ? -1 : 1; }
    else {
        const float sx = spot_on(t, i, w, x);
        if (w == W_SWING) { b->off = sx - L.sw_px; }
        fly_to(b, w, sx, false);
    }
    b->goal = (int)f->goal.id;
    b->react = face;                                     /* (kept until landing: the way to face there; 0 = as it flew) */
}

static float dwell_for(int goal) {
    switch (goal) {
    case GOAL_EXPLORE:    return rndr(3, 7);
    case GOAL_DART_PLAY:  return rndr(2, 4.5f);
    case GOAL_REST:       return rndr(20, 40);
    case GOAL_FOLLOW_FRIEND: return rndr(6, 12);
    default:              return rndr(6, 12);
    }
}

static void land(const tank_t *t, int i) {
    bird_t *b = &B[i];
    b->where = b->to; b->x = b->bx; b->y = b->by;
    if (b->react != 0) b->face = b->react > 0 ? 1 : -1;
    b->dwell = dwell_for(b->goal);
    b->hop_in = rndr(1.5f, 4);
    const fish_t *f = &t->fish[i];
    b->act = ACT_SIT;
    if (b->where == W_BARS_L || b->where == W_BARS_R) b->act = ACT_CLING;
    else if (b->goal == GOAL_SEEK_FOOD && b->where == P_MID && b->x < L.p[P_MID].x0 + 14 * L.k) b->act = ACT_PECK;
    else if (b->goal == GOAL_SEEK_FOOD && b->where == W_FLOOR) b->act = ACT_PECK;
    else if (b->goal == GOAL_VISIT_BUBBLES && b->where == W_FLOOR) b->act = ACT_DRINK;
    else if (b->goal == GOAL_INSPECT_REEF) b->act = ACT_LOOK;
    if (b->goal == GOAL_DART_PLAY && b->where == W_SWING) g_sway_v += 0.9f * b->face;   /* a push on landing */
    (void)f;
}

static void bird_start(const tank_t *t, int i) {
    bird_t *b = &B[i];
    memset(b, 0, sizeof *b);
    b->init = true; b->uid = t->fish[i].uid;
    b->face = rnd() < 0.5f ? -1 : 1;
    b->where = (int)(rnd() * N_PERCH);
    b->x = spot_on(t, i, b->where, -1); b->y = where_y(b->where, b->x);
    b->goal = (int)t->fish[i].goal.id;
    b->dwell = rndr(1, 4); b->hop_in = rndr(1, 4);
    b->anim = rndr(0, 10);
    g_drop_in[i] = rndr(30, 90);
}

void cage_tick(tank_t *t, float dt) {
    if (!g_on) return;
    layout();
    g_clock += dt;
    {   /* the swing: a damped pendulum, nudged by its riders */
        g_sway_v += (-9.0f * sinf(g_sway) - 0.6f * g_sway_v) * dt;
        g_sway += g_sway_v * dt;
        if (g_sway > 0.5f) g_sway = 0.5f;
        if (g_sway < -0.5f) g_sway = -0.5f;
    }
    {   const float want = t->night ? 1.0f : 0.0f, step = dt / COVER_S;   /* the cover down with the light out, lifted with it on */
        g_cover = g_cover < want ? fminf(want, g_cover + step) : fmaxf(want, g_cover - step); }
    C.water -= dt / (3 * 24 * 3600.0f); if (C.water < 0) C.water = 0;   /* a full dish dries in three days untouched */
    if (C.n > 30)                                                       /* a dirty floor: the birds a touch uneasy */
        for (int i = 0; i < N_FISH_SLOTS; i++) if (tank_swims(t, i)) t->fish[i].stress = fminf(10, t->fish[i].stress + 0.002f * dt * (C.n - 30) / 30.0f);
    for (int i = 0; i < N_FISH_SLOTS; i++) {
        bird_t *b = &B[i];
        if (!tank_swims(t, i)) { b->init = false; continue; }
        fish_t *f = &t->fish[i];
        if (!b->init || b->uid != f->uid) bird_start(t, i);
        b->anim += dt;
        const float s = bird_scale(f);
        if (b->where < 0) {                              /* in flight */
            b->ft += dt;
            b->flap += dt * (b->hop ? 10 : 15);
            float u = b->ft / b->fdur; if (u > 1) u = 1;
            const float e = u * u * (3 - 2 * u);
            if (b->to == W_SWING) { float sx, sy; swing_bar(&sx, &sy); b->bx = sx + b->off; b->by = sy - 1.5f * L.k; }
            b->x = b->ax + (b->bx - b->ax) * e;
            b->y = b->ay + (b->by - b->ay) * e - sinf((float)M_PI * u) * b->arc;
            if (u >= 1) land(t, i);
        } else {                                         /* sitting */
            if (b->where == W_SWING) { float sx, sy; swing_bar(&sx, &sy); b->x = sx + b->off; b->y = sy - 1.5f * L.k; }
            const bool changed = (int)f->goal.id != b->goal;
            b->dwell -= dt;
            if (changed) { b->goal = (int)f->goal.id; b->dwell = fminf(b->dwell, rndr(0.2f, 1.2f)); }   /* a new goal: off shortly (never all at once) */
            if (b->dwell <= 0) {
                const bool stay = !changed && (b->goal == GOAL_REST || b->goal == GOAL_VISIT_BUBBLES || b->goal == GOAL_INSPECT_REEF ||
                                               (b->goal == GOAL_SEEK_FOOD && b->act == ACT_PECK && f->hunger > 1.5f && (b->where != P_MID || C.seed > 0)));
                if (stay) b->dwell = dwell_for(b->goal);
                else choose(t, i);
            } else if (b->where < N_PERCH || b->where == W_FLOOR) {   /* a hop along, now and then */
                b->hop_in -= dt;
                if (b->hop_in <= 0 && b->act == ACT_SIT) {
                    b->hop_in = rndr(2, 6);
                    if (rnd() < 0.35f) b->face = (int8_t)-b->face;
                    else { const float nx = spot_on(t, i, b->where, b->x + rndr(-16, 16) * L.k); fly_to(b, b->where, nx, true); }
                }
            }
            if (b->act == ACT_PECK && b->where == P_MID) {   /* at the seed cup: seed into the beak, which tank.c eats as a meal */
                b->peck_t += dt;
                if (b->peck_t > 1.3f && f->hunger > 1.5f && C.seed > 0) {
                    b->peck_t = 0;
                    for (int k = 0; k < MAX_FOOD; k++) {
                        food_t *p = &t->food[k];
                        if (p->alive) continue;
                        memset(p, 0, sizeof *p);
                        p->alive = true; p->x = b->x; p->y = b->y - 8 * s;   /* (not on the floor: the others don't come for it) */
                        if (C.from_you > 0) { C.from_you--; p->from_player = true; }   /* (a refill's first pecks: meals from your hand) */
                        C.seed -= SEED_PER_PECK; if (C.seed < 0) C.seed = 0;
                        break;
                    }
                }
            }
            if (b->act == ACT_DRINK) {                    /* at the dish: it drinks it down - a dry one worries it */
                if (C.water > 0) { C.water -= WATER_PER_S * dt; if (C.water < 0) C.water = 0; }
                else f->stress = fminf(10, f->stress + 0.05f * dt);
            }
            if (b->where != W_FLOOR && !t->night && (g_drop_in[i] -= dt) <= 0) {   /* now and then, a dropping to the floor below */
                g_drop_in[i] = rndr(50, 120);
                drop_at(b->x - b->face * 4 * L.k);
            }
        }
        /* the fish is where the bird is: its body's middle */
        f->x = b->x; f->y = b->y - (b->where < 0 ? 6 : 8) * s;
        f->facing = b->face;
    }
}

static bool in_box(float x, float y, float x0, float y0, float x1, float y1) { return x >= x0 && x <= x1 && y >= y0 && y <= y1; }
bool cage_tap(tank_t *t, float x, float y) {
    if (!g_on) return false;
    layout();
    const float k = L.k;
    if (in_box(x, y, L.seed_x0 - 4 * k, L.seed_y - 10 * k, L.seed_x1 + 4 * k, L.seed_y + 16 * k)) {   /* the seed cup: filled */
        C.seed = 1; C.from_you = FROM_YOU_PECKS;
        t->feed_open = true;                                                /* a feeding: a meal once somebody eats from it */
        tank_handled(t); tank_emit(TEV_FEED, -1);
        return true;
    }
    if (in_box(x, y, L.water_x0 - 4 * k, L.floor_y - 12 * k, L.water_x1 + 4 * k, L.floor_y + 6 * k)) {   /* the water dish: filled */
        C.water = 1;
        tank_handled(t); tank_emit(TEV_FEED, -1);
        return true;
    }
    return false;
}
void cage_wipe(tank_t *t, float x, float y) {
    if (!g_on) return;
    layout();
    if (y < L.floor_y - 30 * L.k) return;                                  /* only a stroke along the floor ... */
    if (!t->drag_has_prev || fabsf(x - t->drag_px) + fabsf(y - t->drag_py) < 1) return;   /* ... a moving one (a finger at rest cleans nothing) */
    int gone = 0;
    for (int i = 0; i < C.n; ) {
        if (fabsf(C.dx[i] - x) < 16 * L.k) { C.dx[i] = C.dx[C.n - 1]; C.kind[i] = C.kind[C.n - 1]; C.n--; gone++; }
        else i++;
    }
    if (gone) tank_handled(t);
}
/* THE WORDS */
static const struct { const char *tank, *cage; } WORDS[] = {
    { "FISH", "BIRD" }, { "FISHES", "BIRDS" }, { "FRY", "CHICK" }, { "TANK", "CAGE" }, { "TANKS", "CAGES" },
    { "SWIM", "FLY" }, { "SWIMS", "FLIES" }, { "SWIMMING", "FLYING" }, { "SWAM", "FLEW" }, { "SWIMMER", "FLIER" },
    { "PELLET", "SEED" }, { "PELLETS", "SEEDS" }, { "GLASS", "CAGE" }, { "AQUARIUM", "AVIARY" },
    { "FIN", "WING" }, { "FINS", "WINGS" },
};
static bool is_letter(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
static bool word_is(const char *a, const char *b, size_t len) {      /* the word at a (len letters) is b, any case */
    if (strlen(b) != len) return false;
    for (size_t i = 0; i < len; i++) if ((a[i] & ~0x20) != b[i]) return false;
    return true;
}
/* is the FISH at [w, e) many? After ALL, TWO ... or a number (a %d too), or before ARE, WERE, GROW */
static bool many_fish(const char *s, const char *w, const char *e) {
    const char *q = w; while (q > s && q[-1] == ' ') q--;
    if (q > s && ((q[-1] >= '0' && q[-1] <= '9') || (q[-1] == 'd' && q - 1 > s && q[-2] == '%'))) return true;
    const char *b = q; while (b > s && is_letter(b[-1])) b--;
    static const char *const BEFORE[] = { "ALL", "TWO", "THREE", "FOUR", "FIVE", "SIX", "MANY", "MORE", "OTHER", "BOTH", "SOME", "FEW" };
    for (unsigned i = 0; i < sizeof BEFORE / sizeof *BEFORE; i++) if (word_is(b, BEFORE[i], (size_t)(q - b))) return true;
    while (*e == ' ') e++;
    size_t l = 0; while (is_letter(e[l])) l++;
    return word_is(e, "ARE", l) || word_is(e, "WERE", l) || word_is(e, "GROW", l);
}
const char *cage_words(const char *s) {
    if (!g_on || !s) return s;
    static char ring[8][256]; static unsigned turn;
    char *o = ring[turn++ & 7]; size_t n = 0; bool changed = false;
    for (const char *p = s; *p; ) {
        if (!is_letter(*p) || (p > s && is_letter(p[-1]))) { if (n + 1 >= sizeof ring[0]) return s; o[n++] = *p++; continue; }
        size_t len = 0; while (is_letter(p[len])) len++;
        const char *to = NULL;
        for (unsigned w = 0; w < sizeof WORDS / sizeof *WORDS && !to; w++) {
            if (strlen(WORDS[w].tank) != len) continue;
            size_t i = 0; while (i < len && (p[i] & ~0x20) == WORDS[w].tank[i]) i++;
            if (i == len) to = WORDS[w].cage;
        }
        if (!to) { if (n + len >= sizeof ring[0]) return s; memcpy(o + n, p, len); n += len; p += len; continue; }
        if (to == WORDS[0].cage && many_fish(s, p, p + len)) to = "BIRDS";      /* FISH is one or many; a bird is not */
        const bool lower = p[0] >= 'a', title = lower ? false : len > 1 && p[1] >= 'a';
        const size_t tl = strlen(to);
        if (n + tl >= sizeof ring[0]) return s;
        for (size_t i = 0; i < tl; i++) o[n + i] = (char)(lower || (title && i) ? to[i] | 0x20 : to[i]);
        n += tl; p += len; changed = true;
    }
    o[n] = 0;
    return changed ? o : s;
}

int cage_autokeep(tank_t *t) {
    if (!g_on) return 0;
    int did = 0;
    if (!t->autofeed_off && C.seed < AK_CAGE_LOW) { C.seed = 1; did |= 1; }   /* (no from_you: the tank's own seed) */
    if (C.water < AK_CAGE_LOW) { C.water = 1; did |= 2; }
    if (C.n >= AK_CAGE_DIRTY) { C.n = 0; did |= 4; }
    return did;
}
float cage_cover(void) { return g_cover; }
float cage_seed_level(void) { return C.seed; }
float cage_water_level(void) { return C.water; }
int   cage_droppings(void) { return C.n; }
void  cage_seed_spot(float *x, float *y) { layout(); *x = (L.seed_x0 + L.seed_x1) * 0.5f; *y = L.seed_y + 4 * L.k; }
void  cage_water_spot(float *x, float *y) { layout(); *x = (L.water_x0 + L.water_x1) * 0.5f; *y = L.floor_y - 3 * L.k; }

typedef struct { uint32_t magic; float seed, water; int32_t n; uint16_t x[DROP_MAX]; uint8_t kind[DROP_MAX]; } cage_save_t;
#define CAGE_MAGIC 0x31474350u   /* "PCG1" */
int  cage_state_size(void) { return (int)sizeof(cage_save_t); }
void cage_state_get(void *buf) {
    layout();
    cage_save_t S; memset(&S, 0, sizeof S);
    S.magic = CAGE_MAGIC; S.seed = C.seed; S.water = C.water; S.n = C.n;
    for (int i = 0; i < C.n; i++) { const float u = (C.dx[i] - L.cl) / (L.cr - L.cl); S.x[i] = (uint16_t)(65535 * (u < 0 ? 0 : u > 1 ? 1 : u)); S.kind[i] = C.kind[i]; }
    memcpy(buf, &S, sizeof S);
}
bool cage_state_set(const void *buf, int n) {
    if (n != (int)sizeof(cage_save_t)) return false;
    cage_save_t S; memcpy(&S, buf, sizeof S);
    if (S.magic != CAGE_MAGIC || S.n < 0 || S.n > DROP_MAX || !(S.seed >= 0 && S.seed <= 1) || !(S.water >= 0 && S.water <= 1)) return false;
    layout();
    C.seed = S.seed; C.water = S.water; C.n = S.n; C.from_you = 0;
    for (int i = 0; i < C.n; i++) { C.dx[i] = L.cl + (L.cr - L.cl) * S.x[i] / 65535.0f; C.kind[i] = S.kind[i] % 3; }
    return true;
}

/* ---- drawing ------------------------------------------------------------------- */

static uint16_t *g_fb; static int g_stride; static float g_dim;
static int g_ox, g_oy, g_w = TANK_W, g_h = TANK_H;   /* the target: frame pixel (x, y) is g_fb[(y - g_oy) * g_stride + x - g_ox], inside g_w x g_h */

static uint32_t mix(uint32_t a, uint32_t b, float t) {
    const int ar = (a >> 16) & 255, ag = (a >> 8) & 255, ab = a & 255, br = (b >> 16) & 255, bg = (b >> 8) & 255, bb = b & 255;
    return ((uint32_t)(ar + (br - ar) * t) << 16) | ((uint32_t)(ag + (bg - ag) * t) << 8) | (uint32_t)(ab + (bb - ab) * t);
}
static uint32_t shade(uint32_t c, float f) { return mix(0, c, f > 1 ? 1 : f); }
static uint32_t tint(uint32_t c, float f) { return mix(c, 0xffffff, f); }
static uint16_t pk(uint32_t c) {
    int r = (int)(((c >> 16) & 255) * g_dim), g = (int)(((c >> 8) & 255) * g_dim), b = (int)((c & 255) * g_dim * (g_dim < 1 ? 1.15f : 1));
    if (b > 255) b = 255;
    return FB_SWAP16((uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)));
}
static void hspan(int x0, int x1, int y, uint16_t c) {
    x0 -= g_ox; x1 -= g_ox; y -= g_oy;
    if (y < 0 || y >= g_h) return;
    if (x0 < 0) x0 = 0;
    if (x1 > g_w - 1) x1 = g_w - 1;
    uint16_t *row = g_fb + (size_t)y * g_stride;
    for (int x = x0; x <= x1; x++) row[x] = c;
}
static void rect(float x0, float y0, float x1, float y1, uint32_t c) {
    const uint16_t p = pk(c);
    for (int y = (int)floorf(y0); y < (int)ceilf(y1); y++) hspan((int)floorf(x0), (int)ceilf(x1) - 1, y, p);
}
static void ellipse(float cx, float cy, float rx, float ry, uint32_t c) {
    if (rx <= 0 || ry <= 0) return;
    const uint16_t p = pk(c);
    for (int y = (int)floorf(cy - ry); y <= (int)ceilf(cy + ry); y++) {
        const float v = (y + 0.5f - cy) / ry; if (v * v > 1) continue;
        const float h = rx * sqrtf(1 - v * v);
        hspan((int)lroundf(cx - h), (int)lroundf(cx + h) - 1, y, p);
    }
}
static void tri(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t c) {
    const uint16_t p = pk(c);
    const int ya = (int)floorf(fminf(y0, fminf(y1, y2))), yb = (int)ceilf(fmaxf(y0, fmaxf(y1, y2)));
    for (int y = ya; y <= yb; y++) {
        const float yc = y + 0.5f; float lo = 1e9f, hi = -1e9f;
        const float X[3] = { x0, x1, x2 }, Y[3] = { y0, y1, y2 };
        for (int e = 0; e < 3; e++) {
            const float xa = X[e], ya2 = Y[e], xb = X[(e + 1) % 3], yb2 = Y[(e + 1) % 3];
            if ((yc < ya2) == (yc < yb2)) continue;
            const float x = xa + (yc - ya2) / (yb2 - ya2) * (xb - xa);
            if (x < lo) lo = x;
            if (x > hi) hi = x;
        }
        if (lo <= hi) hspan((int)lroundf(lo), (int)lroundf(hi) - 1, y, p);
    }
}
static void line(float x0, float y0, float x1, float y1, float w, uint32_t c) {
    const float dx = x1 - x0, dy = y1 - y0, d = sqrtf(dx * dx + dy * dy);
    if (d < 0.01f) { ellipse(x0, y0, w * 0.5f, w * 0.5f, c); return; }
    const float nx = -dy / d * w * 0.5f, ny = dx / d * w * 0.5f;
    tri(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, c);
    tri(x0 + nx, y0 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, c);
}

/* the wall behind: plain warm paper */
static void draw_wall(void) {
    const float k = L.k;
    for (int y = 0; y < TANK_H; y++) {
        const uint16_t a = pk(mix(0xf4ead4, 0xdccba8, (float)y / TANK_H));   /* a plain wall, lighter at the top */
        uint16_t *row = g_fb + (size_t)y * g_stride;
        for (int x = 0; x < TANK_W; x++) row[x] = a;
    }
    rect(0, L.floor_y + 5 * k, TANK_W, TANK_H, 0xa07850);   /* the shelf the cage stands on */
    rect(0, L.floor_y + 5 * k, TANK_W, L.floor_y + 7 * k, 0xc49a6c);
}

static const uint32_t BRASS = 0xc9a24a, BRASS_D = 0x8a6a2a, BRASS_L = 0xead39a;

static float dome_y(float x) {                 /* the dome's outline above the rail */
    const float rx = (L.cr - L.cl) * 0.5f, u = (x - L.cx) / rx;
    return u * u >= 1 ? L.rail : L.rail - (L.rail - L.apex) * sqrtf(1 - u * u);
}

static void draw_cage_back(void) {
    const float k = L.k;
    rect(L.cl, L.floor_y - 2 * k, L.cr, L.floor_y + 3 * k, 0xe9dcc0);       /* the litter */
    for (int i = 0; i < 18; i++) {                                           /* a few husks in it */
        const float x = L.cl + 6 * k + (L.cr - L.cl - 12 * k) * ((i * 37 % 101) / 101.0f);
        rect(x, L.floor_y - 1 * k, x + 2 * k, L.floor_y, i & 1 ? 0xb89a68 : 0xa88850);
    }
    for (int i = 0; i < C.n; i++) {                                          /* the droppings: a dark speck in a white splash */
        const float x = C.dx[i], y = L.floor_y - 0.5f * k - (C.kind[i] == 2) * 0.8f * k;
        ellipse(x, y, (2.2f + 0.4f * C.kind[i]) * k, 1.3f * k, 0xf6f6f0);
        ellipse(x + (C.kind[i] - 1) * 0.5f * k, y - 0.2f * k, 1.0f * k, 0.8f * k, C.kind[i] == 1 ? 0x5a6a3a : 0x4a3a2a);
    }
    const int n = (int)((L.cr - L.cl) / (13 * k));
    for (int i = 0; i <= n; i++) {                                           /* the bars */
        const float x = L.cl + (L.cr - L.cl) * i / n;
        line(x, dome_y(x), x, L.floor_y, 1.6f * k, BRASS_D);
        line(x - 0.4f * k, dome_y(x) + 2, x - 0.4f * k, L.floor_y, 0.6f * k, BRASS_L);
    }
    float px = L.cl, py = L.rail;                                            /* the dome's rim */
    for (int i = 1; i <= 40; i++) {
        const float x = L.cl + (L.cr - L.cl) * i / 40.0f, y = dome_y(x);
        line(px, py, x, y, 2.4f * k, BRASS);
        px = x; py = y;
    }
    line(L.cl, L.rail, L.cr, L.rail, 2.6f * k, BRASS);                       /* the rails */
    line(L.cl, L.rail + (L.floor_y - L.rail) * 0.5f, L.cr, L.rail + (L.floor_y - L.rail) * 0.5f, 1.4f * k, BRASS_D);
    line(L.cl, L.rail, L.cl, L.floor_y, 2.6f * k, BRASS);                    /* the corner posts */
    line(L.cr, L.rail, L.cr, L.floor_y, 2.6f * k, BRASS);
    ellipse(L.cx, L.apex - 7 * k, 6 * k, 6 * k, BRASS);                      /* the ring on top */
    ellipse(L.cx, L.apex - 7 * k, 3.5f * k, 3.5f * k, 0xf4ead4);
}

static void draw_perch(const perch_t *p) {
    const float k = L.k;
    rect(p->x0, p->y - 2.2f * k, p->x1, p->y + 2.2f * k, 0x8a5a2b);
    rect(p->x0, p->y - 2.2f * k, p->x1, p->y - 1.0f * k, 0xb07a40);
    rect(p->x0 - 1.5f * k, p->y - 2.6f * k, p->x0, p->y + 2.6f * k, BRASS_D);  /* the clips on the bars */
    rect(p->x1, p->y - 2.6f * k, p->x1 + 1.5f * k, p->y + 2.6f * k, BRASS_D);
}

static void draw_fixtures(const tank_t *t) {
    const float k = L.k;
    for (int i = 0; i < N_PERCH; i++) draw_perch(&L.p[i]);
    {   /* the swing */
        float sx, sy; swing_bar(&sx, &sy);
        const float c = cosf(g_sway), s = sinf(g_sway);
        const float ax = L.sw_px - L.sw_half * c, ay = L.sw_py + L.sw_half * s, bx = L.sw_px + L.sw_half * c, by = L.sw_py - L.sw_half * s;
        (void)ay; (void)by;
        line(L.sw_px, L.sw_py, sx - L.sw_half * c, sy + L.sw_half * s, 1.0f * k, 0x7a6a50);
        line(L.sw_px, L.sw_py, sx + L.sw_half * c, sy - L.sw_half * s, 1.0f * k, 0x7a6a50);
        line(sx - L.sw_half * c, sy + L.sw_half * s, sx + L.sw_half * c, sy - L.sw_half * s, 3.2f * k, 0x8a5a2b);
        ellipse(L.sw_px, L.sw_py, 2 * k, 2 * k, BRASS);
        (void)ax; (void)bx;
    }
    {   /* the seed cup: a white tub on the left bars, seed heaped in it */
        rect(L.seed_x0, L.seed_y, L.seed_x1, L.seed_y + 12 * k, 0xf2f2ee);
        rect(L.seed_x0, L.seed_y, L.seed_x1, L.seed_y + 2 * k, 0xd8d8d0);
        const float lv = C.seed, top = L.seed_y + 10 * k * (1 - lv);         /* the seed's surface sinks as it is eaten */
        if (lv > 0.01f) {
            rect(L.seed_x0 + 1.5f * k, top, L.seed_x1 - 1.5f * k, L.seed_y + 10.5f * k, 0xc89858);
            ellipse((L.seed_x0 + L.seed_x1) * 0.5f, top, (L.seed_x1 - L.seed_x0) * 0.42f, 2.5f * k * (0.4f + 0.6f * lv), 0xd8a868);
            if (lv > 0.85f) for (int i = 0; i < 6; i++) rect(L.seed_x0 + (2 + i * 3) * k, top - 1.2f * k, L.seed_x0 + (3 + i * 3) * k, top, i & 1 ? 0x8a6a3a : 0xe0b878);
        } else for (int i = 0; i < 4; i++) rect(L.seed_x0 + (3 + i * 4) * k, L.seed_y + 9 * k, L.seed_x0 + (4.5f + i * 4) * k, L.seed_y + 10 * k, 0xb89a68);   /* husks */
        rect(L.seed_x0, L.seed_y, L.seed_x0 + 1.5f * k, L.seed_y + 12 * k, 0xe2e2da);   /* the tub's walls, in front of the seed */
        rect(L.seed_x1 - 1.5f * k, L.seed_y, L.seed_x1, L.seed_y + 12 * k, 0xe2e2da);
        rect(L.seed_x0, L.seed_y + 10.5f * k, L.seed_x1, L.seed_y + 12 * k, 0xe2e2da);
    }
    {   /* the water dish on the floor */
        const float y = L.floor_y;
        ellipse((L.water_x0 + L.water_x1) * 0.5f, y - 3 * k, (L.water_x1 - L.water_x0) * 0.5f, 4.5f * k, 0x6aa0c8);
        rect(L.water_x0, y - 3 * k, L.water_x1, y + 1 * k, 0x3a78b0);
        ellipse((L.water_x0 + L.water_x1) * 0.5f, y - 3.5f * k, (L.water_x1 - L.water_x0) * 0.42f, 2.2f * k, 0x2a5a88);   /* its inside */
        if (C.water > 0.01f) ellipse((L.water_x0 + L.water_x1) * 0.5f, y - 3.5f * k, (L.water_x1 - L.water_x0) * 0.42f * (0.45f + 0.55f * C.water), 2.2f * k * (0.45f + 0.55f * C.water), 0xa8d8f0);
    }
    {   /* the mirror, hung from the rail on a chain */
        line(L.mirror_x, L.rail, L.mirror_x, L.mirror_y - 9 * k, 0.8f * k, BRASS_D);
        ellipse(L.mirror_x, L.mirror_y, 7 * k, 9 * k, 0xd05a8a);
        ellipse(L.mirror_x, L.mirror_y, 5.5f * k, 7.5f * k, 0xd6e6ee);
        line(L.mirror_x - 2 * k, L.mirror_y - 4 * k, L.mirror_x + 1 * k, L.mirror_y - 6 * k, 1.2f * k, 0xffffff);
    }
    {   /* the bell, rung a little by a bird beside it */
        float ring = 0;
        for (int i = 0; i < N_FISH_SLOTS; i++)
            if (B[i].init && tank_swims(t, i) && B[i].act == ACT_LOOK && B[i].where == P_TOP && fabsf(B[i].x - L.bell_x) < 14 * k) ring = 1;
        const float a = ring * 0.35f * sinf(g_clock * 9);
        const float bx = L.bell_x + sinf(a) * 10 * k;
        line(L.bell_x, L.rail, bx, L.bell_y - 5 * k, 0.8f * k, BRASS_D);
        tri(bx - 6 * k, L.bell_y + 5 * k, bx + 6 * k, L.bell_y + 5 * k, bx, L.bell_y - 6 * k, 0xe8c030);
        ellipse(bx, L.bell_y - 1 * k, 4.2f * k, 5.5f * k, 0xe8c030);
        ellipse(bx - 1.5f * k, L.bell_y - 2 * k, 1.2f * k, 2.5f * k, 0xfff0a0);
        ellipse(bx, L.bell_y + 6 * k, 1.6f * k, 1.6f * k, 0x8a6a2a);
    }
}

/* THE COVER: a plum cloth over the dome and down the sides, folds in it, a fringed hem; drawn down from the top */
static void draw_cover(void) {
    if (g_cover <= 0) return;
    const float k = L.k, e = g_cover * g_cover * (3 - 2 * g_cover);
    const float x0 = L.cl - 7 * k, x1 = L.cr + 7 * k, bottom = L.floor_y - 2 * k;
    const float top_min = L.apex - 9 * k, reach = top_min + (bottom - top_min) * e;   /* how far down it has come */
    const float rx = (x1 - x0) * 0.5f;
    for (int x = (int)x0; x <= (int)x1; x++) {
        const float u = (x + 0.5f - L.cx) / rx;
        const float top = (u * u >= 1 ? L.rail : L.rail - (L.rail - L.apex) * sqrtf(1 - u * u)) - 8 * k;
        const float hem = reach + sinf(x * 0.21f / k) * 1.5f * k;              /* the hem hangs in soft waves */
        if (hem <= top) continue;
        const float fold = 0.5f + 0.5f * sinf((x - x0) * 0.16f / k);            /* folds: light and shade across the cloth */
        const uint32_t c = mix(0x4a2a5a, 0x7a4a8a, fold * 0.8f + 0.2f * (1 - fabsf(u)));
        const uint16_t p = pk(c), ph = pk(0x9a6aaa), pd = pk(0x2a1a3a);
        for (int y = (int)top; y < (int)hem && y < TANK_H; y++) {
            if (y < 0) continue;
            const bool edge = y < top + 1.5f * k;
            g_fb[(size_t)y * g_stride + x] = edge ? ph : p;
        }
        for (int y = (int)hem; y < (int)(hem + 2.5f * k) && y < TANK_H; y++) if (y >= 0) g_fb[(size_t)y * g_stride + x] = pd;   /* the hem */
        if (((int)((x - x0) / (4 * k)) & 1) && hem + 4.5f * k < TANK_H)                                                       /* its fringe */
            for (int y = (int)(hem + 2.5f * k); y < (int)(hem + 4.5f * k); y++) if (y >= 0) g_fb[(size_t)y * g_stride + x] = pd;
    }
}

static void draw_cage_front(void) {
    const float k = L.k;
    rect(L.cl - 5 * k, L.floor_y + 1 * k, L.cr + 5 * k, L.floor_y + 6 * k, 0x5a7a9a);   /* the tray's front */
    rect(L.cl - 5 * k, L.floor_y + 1 * k, L.cr + 5 * k, L.floor_y + 2.2f * k, 0x8aaac8);
}

/* ---- a bird -------------------------------------------------------------------------------
 * Drawn in its own frame: x forward (the way it faces), y down, feet at (0, 0), in units of s.
 * The species is its fish's body shape: CLASSIC a canary-like finch (short tail, cone beak), SLENDER a
 * budgie (long tail, hooked beak, face mask, throat spots), BULBOUS a lovebird (stocky, red beak, the
 * accent its face). Its colours are its fish's own: inherited, so a family looks like a family. */

typedef struct { float ox, oy, s; int face; } bf_t;
#define BX(lx) (F->ox + F->face * (lx) * F->s)
#define BY(ly) (F->oy + (ly) * F->s)

static void b_ell(const bf_t *F, float x, float y, float rx, float ry, uint32_t c) { ellipse(BX(x), BY(y), rx * F->s, ry * F->s, c); }
static void b_tri(const bf_t *F, float x0, float y0, float x1, float y1, float x2, float y2, uint32_t c) { tri(BX(x0), BY(y0), BX(x1), BY(y1), BX(x2), BY(y2), c); }
static void b_line(const bf_t *F, float x0, float y0, float x1, float y1, float w, uint32_t c) { line(BX(x0), BY(y0), BX(x1), BY(y1), w * F->s, c); }

static void draw_bird_s(const fish_t *f, const bird_t *b, float s);
static void draw_bird(const fish_t *f, const bird_t *b) { draw_bird_s(f, b, bird_scale(f)); }
static void draw_bird_s(const fish_t *f, const bird_t *b, float s) {
    const int sp = f->shape % SHAPE_N;
    const uint32_t body = f->color ? f->color & 0xffffff : 0xe8c838;
    const uint32_t wing = f->fin ? shade(f->fin & 0xffffff, 0.8f) : shade(body, 0.65f);
    const uint32_t acc = f->accent ? f->accent & 0xffffff : tint(body, 0.6f);
    const uint32_t belly = tint(body, 0.35f), dark = 0x202020;
    const float tail = (sp == SHAPE_SLENDER ? 1.5f : sp == SHAPE_BULBOUS ? 0.65f : 0.95f) * (0.85f + 0.1f * (f->fins % 4));
    const float fat = sp == SHAPE_BULBOUS ? 1.15f : sp == SHAPE_SLENDER ? 0.92f : 1.0f;
    const bool asleep = b->act == ACT_SLEEP;
    const bf_t F0 = { b->x, b->y, s, b->face }, *F = &F0;

    if (b->where < 0 && !b->hop) {                         /* in flight: level, wings beating */
        const float fl = sinf(b->flap);
        const float oy = -7;
        b_tri(F, -1, oy - 1, 3, oy - 1, -3 + fl * 2, oy - 2 - 10 * fl, shade(wing, 0.7f));   /* the far wing */
        b_tri(F, -5, oy - 2, -5, oy + 2, -7 - 10 * tail, oy - 1, wing);                          /* the tail: a fan */
        b_tri(F, -5, oy - 2, -7 - 10 * tail, oy - 1, -7 - 10 * tail, oy + 2.5f, shade(wing, 0.85f));
        b_ell(F, 0, oy, 8 * fat, 4.6f * fat, body);
        b_ell(F, 1, oy + 1.5f, 5.5f, 2.6f, belly);
        b_ell(F, 7, oy - 3, 4.6f, 4.4f, sp == SHAPE_SLENDER || sp == SHAPE_BULBOUS ? acc : body);
        if (sp == SHAPE_CLASSIC) b_ell(F, 8, oy - 2, 1.6f, 1.4f, acc);
        b_tri(F, 10.5f, oy - 4.2f, 10.5f, oy - 1.5f, 13.5f, oy - 2.6f, sp == SHAPE_BULBOUS ? 0xd8402a : sp == SHAPE_SLENDER ? 0xd8b898 : 0xf0a070);
        b_ell(F, 8.4f, oy - 3.8f, 0.9f, 0.9f, dark);
        b_tri(F, -2, oy - 1, 4, oy - 1, -1 - fl * 3, oy - 1 - 12 * fl, wing);                     /* the near wing */
        return;
    }
    if (b->act == ACT_CLING) {                              /* on the bars: upright, side on, tail down along them */
        b_tri(F, -2, -6, 2, -6, -1.5f, 7 + 7 * tail, wing);
        b_tri(F, -2, -6, -1.5f, 7 + 7 * tail, -3.5f, 6 + 7 * tail, shade(wing, 0.85f));
        b_ell(F, 1, -9, 5 * fat, 7.5f * fat, body);
        b_ell(F, 2.5f, -8, 3.2f, 5, belly);
        b_ell(F, 3, -17, 4.6f, 4.6f, sp == SHAPE_CLASSIC ? body : acc);
        b_tri(F, 7, -18, 7, -15, 10, -16.5f, sp == SHAPE_BULBOUS ? 0xd8402a : 0xd8b898);
        b_ell(F, 4.8f, -18, 0.9f, 0.9f, dark);
        b_line(F, -3, -4, -4.5f, -4, 1.2f, 0x909090);
        b_line(F, -3, -12, -4.5f, -12, 1.2f, 0x909090);
        return;
    }
    /* sitting: on a perch, the swing, the floor */
    const bool down = b->act == ACT_PECK || b->act == ACT_DRINK;
    const float dip = down ? (0.5f + 0.5f * sinf(b->anim * 7)) : 0;          /* the head going down to the cup and up */
    const float bob = asleep ? 0 : 0.4f * sinf(b->anim * 2.1f);
    const float ff = asleep ? 1.2f : 1.0f;                                     /* fluffed when asleep */
    b_tri(F, -2, -7, -1, -3, -6 - 8 * tail, 4 + 7 * tail, wing);                /* the tail: two feathers' width */
    b_tri(F, -2, -7, -6 - 8 * tail, 4 + 7 * tail, -8.5f - 8 * tail, 2 + 7 * tail, shade(wing, 0.85f));
    b_line(F, -1, -2, -1, 0, 1.0f, 0x9a8878);                                  /* the legs */
    b_line(F, 1.5f, -2, 1.5f, 0, 1.0f, 0x9a8878);
    b_ell(F, -0.5f, -8 + bob, 6.3f * fat * ff, 7.8f * ff, body);               /* the body */
    b_ell(F, 1.5f, -6.5f + bob, 4.2f * fat * ff, 5.2f * ff, belly);
    b_ell(F, -2.5f, -8.5f + bob, 4.2f * ff, 6.3f * ff, wing);                  /* the folded wing */
    b_tri(F, -4, -5 + bob, -1, -4 + bob, -7, 0, wing);
    if (f->pattern) {                                                          /* its markings: bars across the wing */
        for (int i = 0; i < 3; i++) b_line(F, -5.5f, -11.5f + 2.6f * i + bob, -0.5f, -11 + 2.6f * i + bob, 0.7f, shade(wing, 0.45f));
    }
    float hx = 2.5f + dip * 3.5f, hy = -15.5f + dip * 6 + bob;
    if (asleep) { hx = 0.5f; hy = -13.5f; }
    const uint32_t head = sp == SHAPE_CLASSIC ? body : acc;
    b_ell(F, hx, hy, 4.9f, 4.7f, head);
    if (sp == SHAPE_SLENDER) {                                                 /* a budgie: the crown is the body's colour, the throat spotted */
        b_ell(F, hx - 1.2f, hy - 2.6f, 3.6f, 2.0f, shade(body, 0.95f));
        for (int i = 0; i < 3; i++) b_ell(F, hx + 1.5f + i * 1.1f, hy + 4.2f, 0.6f, 0.6f, dark);
    }
    if (sp == SHAPE_CLASSIC) b_ell(F, hx + 1.2f, hy + 1, 1.7f, 1.4f, acc);   /* a cheek patch */
    const uint32_t beak = sp == SHAPE_BULBOUS ? 0xd8402a : sp == SHAPE_SLENDER ? 0xd8b898 : 0xf0a070;
    if (sp == SHAPE_CLASSIC) b_tri(F, hx + 4, hy - 1.5f, hx + 4, hy + 1.3f, hx + 7.5f, hy + 0.2f + dip, beak);
    else { b_tri(F, hx + 3.8f, hy - 1.8f, hx + 3.8f, hy + 1.8f, hx + 6.6f, hy + 0.8f, beak); b_ell(F, hx + 5.8f, hy + 1.4f, 0.8f, 1.0f, shade(beak, 0.8f)); }
    if (sp == SHAPE_SLENDER) b_ell(F, hx + 3.7f, hy - 1.9f, 1.0f, 0.7f, 0x6a8ad8);  /* the cere */
    if (asleep) b_line(F, hx + 0.8f, hy - 1, hx + 2.8f, hy - 0.8f, 0.8f, dark);
    else { b_ell(F, hx + 1.9f, hy - 1.2f, 1.0f, 1.0f, dark); b_ell(F, hx + 2.2f, hy - 1.6f, 0.35f, 0.35f, 0xffffff); }
}

static void draw_seed(const tank_t *t) {
    const float k = L.k;
    for (int i = 0; i < MAX_FOOD; i++) {
        const food_t *p = &t->food[i];
        if (!p->alive) continue;
        const float y = p->y < L.floor_y - 1 ? p->y : L.floor_y - 1;
        ellipse(p->x, y, 1.6f * k, 1.1f * k, 0xc89858);
        ellipse(p->x + 0.4f * k, y - 0.3f * k, 0.6f * k, 0.4f * k, 0xf0d098);
    }
}

/* A BIRD AS A PICTURE (render.c's draw_still: the cards, the keeper's rows, the setup's and family pages): side on,
 * facing right, on a short perch, about the size the fish's picture was, inside `room` grown classic fishes' length */
void cage_draw_still(uint16_t *fb, int stride, int ox, int oy, int w, int h, float x, float y, float size, const fish_t *f, float room, double clock) {
    layout();
    g_fb = fb; g_stride = stride; g_ox = ox; g_oy = oy; g_w = w; g_h = h; g_dim = 1;
    const int sp = f->shape % SHAPE_N;
    const float tail = (sp == SHAPE_SLENDER ? 1.5f : sp == SHAPE_BULBOUS ? 0.65f : 0.95f) * (0.85f + 0.1f * (f->fins % 4));
    float s = size * 1.25f * (f->stage == STAGE_FRY ? 0.7f : f->stage == STAGE_JUV ? 0.85f : 1.0f);
    const float wide = 18 + 9 * tail;                                  /* its width at s = 1, the tail's tip to the beak's */
    if (room > 0 && wide * s > room * 30 * size) s = room * 30 * size / wide;   /* room: times a grown classic fish's length (~30 a size) */
    bird_t b; memset(&b, 0, sizeof b);
    b.x = x + (9 * tail - 9) * 0.5f * s; b.y = y + 10 * s;             /* the feet, so the whole bird sits round (x, y) */
    b.where = P_TOP; b.act = ACT_SIT; b.face = 1; b.anim = (float)fmod(clock, 1000.0);
    rect(b.x - 9 * s, b.y, b.x + 9 * s, b.y + 2.5f * s, 0x8a5a2b);     /* its perch */
    rect(b.x - 9 * s, b.y, b.x + 9 * s, b.y + 1.0f * s, 0xb07a40);
    draw_bird_s(f, &b, s);
}

void cage_render(const tank_t *t, uint16_t *fb, int stride) {
    layout();
    g_fb = fb; g_stride = stride; g_ox = g_oy = 0; g_w = TANK_W; g_h = TANK_H;
    g_dim = t->night ? 0.42f : setup_active() ? 0.38f : 1.0f;   /* the setup's light words need the dark the tank's water gave them */
    draw_wall();
    draw_cage_back();
    draw_fixtures(t);
    draw_seed(t);
    for (int pass = 0; pass < 2; pass++)                  /* the sitting birds, then the flying ones over them */
        for (int i = 0; i < N_FISH_SLOTS; i++) {
            if (!tank_swims(t, i) || !B[i].init) continue;
            if ((B[i].where < 0 && !B[i].hop) != (pass == 1)) continue;
            bird_t *b = &B[i];
            const fish_t *f = &t->fish[i];
            if (b->where >= 0 && b->act == ACT_SIT && (t->night || (b->goal == GOAL_REST && f->energy < 4))) b->act = ACT_SLEEP;
            else if (b->act == ACT_SLEEP && !t->night && !(b->goal == GOAL_REST && f->energy < 4)) b->act = ACT_SIT;
            draw_bird(f, b);
        }
    draw_cage_front();
    draw_cover();
}

#else
/* (a tank build: the cage is not there) */
void cage_set_on(bool on) { (void)on; }
bool cage_on(void) { return false; }
void cage_tick(struct tank *t, float dt) { (void)t; (void)dt; }
void cage_render(const struct tank *t, uint16_t *fb, int stride) { (void)t; (void)fb; (void)stride; }
bool cage_bird_perched(int i) { (void)i; return false; }
void cage_bird_feet(int i, float *x, float *y) { (void)i; *x = *y = 0; }
void cage_inside(float *x0, float *x1, float *top, float *floor_y) { *x0 = *x1 = *top = *floor_y = 0; }
const char *cage_words(const char *s) { return s; }
void cage_draw_still(uint16_t *fb, int stride, int ox, int oy, int w, int h, float x, float y, float size, const fish_t *f, float room, double clock) { (void)fb; (void)stride; (void)ox; (void)oy; (void)w; (void)h; (void)x; (void)y; (void)size; (void)f; (void)room; (void)clock; }
bool cage_tap(struct tank *t, float x, float y) { (void)t; (void)x; (void)y; return false; }
void cage_wipe(struct tank *t, float x, float y) { (void)t; (void)x; (void)y; }
float cage_seed_level(void) { return 0; }
float cage_water_level(void) { return 0; }
int cage_droppings(void) { return 0; }
void cage_seed_spot(float *x, float *y) { *x = *y = 0; }
void cage_water_spot(float *x, float *y) { *x = *y = 0; }
int cage_state_size(void) { return 1; }
void cage_state_get(void *buf) { (void)buf; }
bool cage_state_set(const void *buf, int n) { (void)buf; (void)n; return false; }
#endif
