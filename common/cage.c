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
#include "progression.h"
#include "backgrounds.h"
#include "sounds.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ---- the layout ---------------------------------------------------------- */

enum { P_TOP, P_RIGHT, P_MID, P_LOW, N_PERCH };              /* the four dowels, top to bottom */
enum { W_FLOOR = N_PERCH, W_SWING, W_BARS_L, W_BARS_R, W_FINGER, W_NEST, W_NEST_TOP, N_WHERE };   /* (W_FINGER: the keeper's, held still;
                                                                                   * W_NEST: in the nest box, on its straw; W_NEST_TOP: its roof) */

typedef struct { float x0, x1, y; } perch_t;

static struct {
    bool  ok;
    float k;                         /* drawing scale */
    float cl, cr, cx;                /* the cage's sides and middle */
    float rail, apex, floor_y;       /* the rail (a brace across), the top bar, the litter */
    perch_t p[N_PERCH];
    float sw_px, sw_py, sw_len, sw_half;   /* the swing: its pivot, rope length, half its bar */
    float seed_x0, seed_x1, seed_y;  /* the seed cup (on the left bars, beside the middle perch's end) */
    float water_x0, water_x1;        /* the water dish (on the floor) */
    float mirror_x, mirror_y;        /* the mirror (over the right perch's end) */
    float bell_x, bell_y;            /* the bell (over the top perch's end) */
} L;

/* THE SWING hangs where the keeper hung it (the setup's HANG THE SWING page, in place of the tank's bubbles): its hook
 * anywhere from SW_LO to SW_HI of the width (0.5, the middle, by default), on a wire down from the top bar */
#define SW_LO 0.32f
#define SW_HI 0.68f
static float g_swing_u = 0.5f;          /* 0 .. 1 across SW_LO .. SW_HI */

static void layout(void) {
    if (L.ok) return;
    const float W = TANK_W, H = TANK_H;
    L.k = W / 410.0f;
    /* A SQUARE CAGE THAT FILLS THE SCREEN (2026-12-20: "change from a rounded top cage to a square cage that fills the
       entirety of the screen"): its corner posts on the screen's sides, its top bar along the top edge, no dome. The rail
       stays where the dome's foot was, a brace the perches, the mirror and the bell hang from */
    L.cl = 1.5f * W / 410.0f; L.cr = W - L.cl; L.cx = W * 0.5f;
    L.rail = H * 0.23f; L.apex = 1.5f * W / 410.0f;
    L.floor_y = FOOD_FLOOR_Y + 3 < H - 4 ? FOOD_FLOOR_Y + 3 : H - 4;   /* where tank.c lets a pellet come to rest: the litter */
    const float span = L.floor_y - L.rail;
    L.p[P_TOP]   = (perch_t){ W * 0.14f, W * 0.46f, L.rail + span * 0.16f };
    L.p[P_RIGHT] = (perch_t){ W * 0.54f, W * 0.88f, L.rail + span * 0.34f };
    L.p[P_MID]   = (perch_t){ W * 0.21f, W * 0.62f, L.rail + span * 0.55f };
    L.p[P_LOW]   = (perch_t){ W * 0.56f, W * 0.88f, L.rail + span * 0.76f };
    L.sw_px = W * (SW_LO + (SW_HI - SW_LO) * g_swing_u); L.sw_py = L.apex + (L.rail - L.apex) * 0.45f; L.sw_len = (L.rail - L.sw_py) + span * 0.06f; L.sw_half = W * 0.075f;
    L.seed_x0 = W * 0.07f + 1; L.seed_x1 = L.p[P_MID].x0 - 2 * L.k; L.seed_y = L.p[P_MID].y - 7 * L.k;
    L.water_x0 = W * 0.64f; L.water_x1 = W * 0.80f;
    L.mirror_x = W * 0.82f; L.mirror_y = L.p[P_RIGHT].y - 22 * L.k;
    L.bell_x = W * 0.19f; L.bell_y = L.p[P_TOP].y - 17 * L.k;
    L.ok = true;
}

/* the swing's sway (radians) and where its bar's middle is */
static float g_sway, g_sway_v;
static void swing_bar(float *x, float *y) { *x = L.sw_px + sinf(g_sway) * L.sw_len; *y = L.sw_py + cosf(g_sway) * L.sw_len; }

/* THE NEST BOX (breeding): on the right bars between the right perch and the low one, open in front so its eggs
 * show. The courting pair sits together on the right perch; the spawning (progression.c's) sends one into the box and
 * one onto its roof - tank.c counts the dance there (cage_nest_site) - and eggs appear on the straw. The chick hatches
 * in the box and stays a while before it fledges */
static void nest_box(float *x0, float *y0, float *x1, float *y1) {
    *x1 = L.cr - 2 * L.k; *x0 = *x1 - 58 * L.k;
    *y1 = L.rail + (L.floor_y - L.rail) * 0.66f; *y0 = *y1 - 42 * L.k;
}
#define NEST_LIP      15.0f       /* the front board's height (x L.k): a bird in the box shows its head and shoulders */
#define NEST_CHICK_S  75.0f       /* a hatchling's time in the box before it fledges */
static float g_since_spawn = 1e9f, g_shells;   /* seconds since a spawning was last on; the hatched shells' time left */
static float g_eggs;                          /* eggs on the straw (while the pair sits on them) */

/* THE FINGER (hand-taming): a finger held still in the cage for FINGER_AFTER_S is a perch for up to FINGER_SEATS birds
 * that trust the keeper FINGER_TRUST or more and are not too hungry; it lifts, they fly off. The tank's own hold earns
 * the trust (its fish sit where the birds are) */
#define FINGER_AFTER_S  2.7f      /* tank.c's HOLD_ATTRACT_S */
#define FINGER_TRUST    6.0f
#define FINGER_HUNGER   7.5f      /* tank.c's HOLD_HUNGER_VETO */
#define FINGER_SEATS    2
#define FINGER_SLOPE    0.35f     /* it comes in from the lower right */
static bool g_finger; static float g_finger_x, g_finger_y;
static float finger_top(float x) { return g_finger_y - 4.5f * L.k + (x - g_finger_x) * FINGER_SLOPE; }
static bool g_finger_ok(float x, float y) {                            /* inside the cage, below the rail, clear of the floor, the nest */
    float nx0, ny0, nx1, ny1; nest_box(&nx0, &ny0, &nx1, &ny1);
    if (x > nx0 - 8 * L.k && y > ny0 - 12 * L.k && y < ny1 + 8 * L.k) return false;
    return x > L.cl + 12 * L.k && x < L.cr - 30 * L.k && y > L.rail + 10 * L.k && y < L.floor_y - 24 * L.k;
}
/* where feet stand at place w, x along it */
static float where_y(int w, float x) {
    (void)x;
    if (w < N_PERCH) return L.p[w].y - 2.0f * L.k;
    if (w == W_FLOOR) return L.floor_y;
    if (w == W_SWING) { float sx, sy; swing_bar(&sx, &sy); return sy - 1.5f * L.k; }
    if (w == W_FINGER) return finger_top(x);
    if (w == W_NEST || w == W_NEST_TOP) { float x0, y0, x1, y1; nest_box(&x0, &y0, &x1, &y1); return w == W_NEST ? y1 - (NEST_LIP - 1) * L.k : y0 - 3 * L.k; }
    return 0;
}
/* where a bird clings on the side bars: the first bar in from the corner post (the square cage's posts are on the
   screen's edges, so a bird on the post itself would be half off the screen) */
static float bars_x(int w) {
    const int n = (int)((L.cr - L.cl) / (19 * L.k));
    const float in = (L.cr - L.cl) / (n > 0 ? n : 1) + 4 * L.k;
    return w == W_BARS_L ? L.cl + in : L.cr - in;
}
static void where_span(int w, float *x0, float *x1) {
    const float m = 7 * L.k;
    if (w < N_PERCH) { *x0 = L.p[w].x0 + m; *x1 = L.p[w].x1 - m; }
    else if (w == W_FLOOR) { *x0 = L.cl + 3 * m; *x1 = L.cr - 3 * m; }
    else if (w == W_SWING) { *x0 = L.sw_px - L.sw_half + m; *x1 = L.sw_px + L.sw_half - m; }
    else if (w == W_FINGER) { *x0 = g_finger_x - 2 * L.k; *x1 = g_finger_x + 14 * L.k; }
    else if (w == W_NEST || w == W_NEST_TOP) { float y0, y1; nest_box(x0, &y0, x1, &y1); *x0 += 9 * L.k; *x1 -= 9 * L.k; }
    else *x0 = *x1 = bars_x(w);
}

/* ---- the birds -------------------------------------------------------------- */

enum { ACT_SIT, ACT_PECK, ACT_DRINK, ACT_SLEEP, ACT_LOOK, ACT_CLING, ACT_BATH };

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
    bool  peck_millet;     /* clinging by a millet spray, pecking it */
    float sing;            /* seconds of song left: its beak opens and shuts */
    float nest_s;          /* a hatchling: seconds left in the nest box before it fledges */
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
/* THE SOUNDS: what the cage asks to be heard this frame (cage_take_sound), a few at most; the player's cooldowns keep
 * them from crowding */
static struct { int cue, pitch; } g_snd[8]; static int g_snd_n;
static void hear(int cue, int pitch) { if (g_snd_n < 8) { g_snd[g_snd_n].cue = cue; g_snd[g_snd_n].pitch = pitch; g_snd_n++; } }
int cage_take_sound(int *pitch_q8) {
    if (g_snd_n <= 0) return -1;
    const int c = g_snd[0].cue; *pitch_q8 = g_snd[0].pitch;
    memmove(g_snd, g_snd + 1, sizeof g_snd[0] * (size_t)--g_snd_n);
    return c;
}
static float g_song_in[N_FISH_SLOTS];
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
    if (w == W_BARS_R) { float x0, y0, x1, y1; nest_box(&x0, &y0, &x1, &y1);              /* (not through the nest box) */
                         if (b->by > y0 - 30 * L.k && b->by < y1 + 6 * L.k) b->by = rndr(y1 + 8 * L.k, L.floor_y - 40 * L.k); }
    b->to = w; b->hop = hop; b->ft = 0;
    const float dx = b->bx - b->ax, dy = b->by - b->ay, d = sqrtf(dx * dx + dy * dy);
    b->fdur = hop ? 0.28f : 0.45f + d / (230 * L.k);
    b->arc = hop ? 5 * L.k : 10 * L.k + d * 0.18f;
    if (fabsf(dx) > 0.5f) b->face = dx > 0 ? 1 : -1;
    b->where = -1; b->act = ACT_SIT;
    if (!hop) hear(SND_FLAP, 240 + (int)(rnd() * 40));                  /* wings */
}

/* THE MILLET (the tank's grass): a spray for each of the tank's first three beds, clipped to the right bars, the left
 * bars and the dome, hanging as long as its bed is tall (the bed grows as the grass did). The scissors cut a spray where
 * a stroke crosses it; a bird clinging beside one pecks it shorter, and it feeds a little */
#define MILLET_N        4      /* (the 4th: the shop's MILLET SPRAY, the tank's sword plant bed) */
#define MILLET_LEN0     0.04f      /* a spray's length at height 0, of TANK_H ... */
#define MILLET_LEN1     0.30f      /* ... and what a bed's whole height adds */
#define MILLET_PECK_S   0.004f     /* a bed's height a pecking bird takes a second */
#define MILLET_FEED_S   0.06f      /* and the hunger it eases a second */
static float dome_y(float x);
static float millet_x(int m) { return m == 0 ? L.cr - 13 * L.k : m == 1 ? L.cl + 13 * L.k : m == 2 ? L.cx + 0.2f * TANK_W : L.cx - 0.25f * TANK_W; }
static float millet_top(int m) { return m >= 2 ? dome_y(millet_x(m)) + 3 * L.k : L.rail + 8 * L.k; }
static float millet_len(const tank_t *t, int m) {
    if (m >= tank_veg_beds(t)) return 0;
    return (MILLET_LEN0 + MILLET_LEN1 * t->veg_growth[m]) * TANK_H;
}
static int millet_of_bars(int w) { return w == W_BARS_R ? 0 : w == W_BARS_L ? 1 : -1; }

/* ---- THE SHOP (phase 2): the tank's catalogue said of a cage. The same rows, prices, bits and saves; each piece that
 * has a cage meaning is drawn in the cage, at its own place; the rest are not sold in the cage (yet: the companions are
 * phase 3's). Index = SD_ITEMS's row */
static const struct { const char *name, *w1, *w2; } CAGE_ITEM[SD_ITEM_COUNT] = {
    /* 0 PLANT   */ { "MILLET SPRAY", "A FOURTH SPRAY TO PECK,", "CLIPPED UNDER THE TOP BAR" },
    /* 1 SNAIL   */ { "CUTTLEBONE",   "CLIPPED TO THE BARS,", "IT KEEPS BEAKS TRIM AND CALM" },
    /* 2 CASTLE  */ { "LADDER",       "A WOODEN LADDER UP", "FROM THE FLOOR TO A PERCH" },
    /* 3 CORAL   */ { "ROPE PERCH",   "A SOFT ROPE ACROSS THE CAGE,", "IN A COLOUR OF YOUR OWN" },
    /* 4 CLUSTER */ { "BIRD BATH",    "A SHALLOW BATH ON THE FLOOR,", "THEY SPLASH AND PREEN" },
    /* 5 SHRIMP  */ { NULL, NULL, NULL },
    /* 6 URCHIN  */ { NULL, NULL, NULL },
    /* 7 SEAHORSE*/ { "HAND PERCH",   "A PERCH FOR YOUR FINGER,", "TRUST GROWS TWICE AS FAST" },
    /* 8 PUMPKIN */ { NULL, NULL, NULL },
    /* 9 VOLCANO */ { "RATTLE BALL",  "A BALL WITH A BELL IN IT,", "THEY ROLL IT ON THE FLOOR" },
    /* 10 CRAB   */ { NULL, NULL, NULL },
    /* 11 OCTOPUS*/ { NULL, NULL, NULL },
    /* 12 TREE   */ { NULL, NULL, NULL },
};
enum { IT_MILLET = 0, IT_CUTTLE = 1, IT_LADDER = 2, IT_ROPE = 3, IT_BATH = 4, IT_HAND = 7, IT_BALL = 9 };
const sd_item_t *cage_item(int i) {
    static sd_item_t it[SD_ITEM_COUNT];
    if (i < 0 || i >= SD_ITEM_COUNT) return NULL;
    if (!g_on) return &SD_ITEMS[i];
    if (!CAGE_ITEM[i].name) return NULL;
    it[i] = SD_ITEMS[i]; it[i].name = CAGE_ITEM[i].name; it[i].words = CAGE_ITEM[i].w1; it[i].words2 = CAGE_ITEM[i].w2;
    return &it[i];
}
bool cage_item_hidden(int i) { return g_on && i >= 0 && i < SD_ITEM_COUNT && !CAGE_ITEM[i].name; }
static bool has(const tank_t *t, int i) { return (t->sd_unlocks & SD_ITEMS[i].bit) && !(t->sd_shelved & SD_ITEMS[i].bit); }

/* THE WALLS: the backgrounds, a colour each (the cage's wall in place of the water) */
static const struct { const char *name, *w1, *w2; uint32_t top, bot; } WALL[BG_N] = {
    { "CREAM",      "WARM PAPER,",           "THE CAGE'S FIRST WALL",      0xf4ead4, 0xdccba8 },
    { "SAGE",       "A SOFT GREEN-GREY,",    "QUIET AS A GARDEN",          0xe2e8d4, 0xbcc8a8 },
    { "SKY",        "A PALE MORNING BLUE,",  "AS IF BY AN OPEN WINDOW",    0xe0ecf4, 0xb4c8dc },
    { "ROSE",       "A DUSTY PINK,",         "LIKE THE LOVEBIRDS' CHEEKS", 0xf4e0dc, 0xdcb8b0 },
    { "LAVENDER",   "A PALE VIOLET,",        "FOR A CALM EVENING",         0xe8e0f0, 0xc4b8d8 },
    { "BUTTER",     "A SUNNY YELLOW,",       "THE CANARIES' OWN",          0xf8f0c8, 0xe4d494 },
    { "MINT",       "A COOL PALE GREEN,",    "FRESH AS NEW LEAVES",        0xe0f4e8, 0xb4dcc4 },
    { "PEACH",      "A WARM ORANGE BLUSH,",  "LIKE A LATE AFTERNOON",      0xf8e4d0, 0xe4c0a0 },
    { "SLATE",      "A COOL DEEP GREY,",     "THE COLOURS STAND OUT",      0xc8ccd4, 0x9ca4b0 },
    { "DUSK BLUE",  "A DEEP EVENING BLUE,",  "THE BRASS GLOWS ON IT",      0x8c9cbc, 0x5c6c90 },
    { "BRICK",      "AN OLD RED BRICK,",     "A COTTAGE KITCHEN WALL",     0xd8a890, 0xb07860 },
};
const char *cage_bg_name(int bg) { return WALL[(unsigned)bg < BG_N ? bg : 0].name; }
void cage_bg_words(int bg, const char **l1, const char **l2) { bg = (unsigned)bg < BG_N ? bg : 0; *l1 = WALL[bg].w1; *l2 = WALL[bg].w2; }

/* the toys' state: the ball rolls */
static float g_ball_x = -1, g_ball_v, g_ball_spin;
static void ball_tick(float dt) {
    if (g_ball_x < 0) g_ball_x = L.cx - 0.05f * TANK_W;
    g_ball_x += g_ball_v * dt; g_ball_spin += g_ball_v * dt / (5 * L.k);
    g_ball_v *= expf(-1.6f * dt);
    const float lo = L.cl + 7 * L.k, hi = L.cr - 7 * L.k;
    if (g_ball_x < lo) { g_ball_x = lo; g_ball_v = fabsf(g_ball_v) * 0.6f; }
    if (g_ball_x > hi) { g_ball_x = hi; g_ball_v = -fabsf(g_ball_v) * 0.6f; }
}
static float bath_x0(void) { return L.cl + 0.06f * TANK_W; }
static float bath_x1(void) { return L.cl + 0.24f * TANK_W; }
static float bath_top(void) { return L.floor_y - 16 * L.k * 0.95f; }                    /* where a bather stands */
static float cuttle_y(void) { return L.rail + (L.floor_y - L.rail) * 0.38f; }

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
        else if (rnd() < 0.3f && (millet_len(t, 0) > 0.08f * TANK_H || millet_len(t, 1) > 0.08f * TANK_H))   /* the millet */
            w = millet_len(t, 0) >= millet_len(t, 1) ? W_BARS_R : W_BARS_L;
        else { w = P_MID; x = L.p[P_MID].x0 + 8 * L.k; face = -1; }   /* at the seed cup */
        break; }
    case GOAL_VISIT_BUBBLES:
        if (has(t, IT_BATH) && rnd() < 0.5f) { w = W_FLOOR; x = (bath_x0() + bath_x1()) * 0.5f + rndr(-6, 6) * L.k; break; }   /* the bath */
        w = W_FLOOR; x = L.water_x0 - 7 * L.k; face = 1; break;   /* the water dish */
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
    case GOAL_DART_PLAY:
        if (has(t, IT_BALL) && rnd() < 0.4f) { ball_tick(0); w = W_FLOOR; x = g_ball_x + (rnd() < 0.5f ? -1 : 1) * 9 * L.k; face = g_ball_x > x ? 1 : -1; break; }   /* the ball */
        w = rnd() < 0.55f ? W_SWING : (int)(rnd() * N_PERCH); break;
    case GOAL_EXPLORE: default: {
        const float r = rnd();
        w = r < 0.14f ? W_BARS_L : r < 0.28f ? W_BARS_R : r < 0.42f ? W_FLOOR : (int)(rnd() * N_PERCH);
        if (w == W_FLOOR && has(t, IT_BALL) && rnd() < 0.4f) { ball_tick(0); x = g_ball_x + (rnd() < 0.5f ? -1 : 1) * 9 * L.k; face = g_ball_x > x ? 1 : -1; }   /* to the ball */
        break; }
    }
    if (w == W_BARS_L || w == W_BARS_R) {
        fly_to(b, w, bars_x(w), false); b->face = w == W_BARS_L ? -1 : 1;
        const int m = millet_of_bars(w); const float len = m >= 0 ? millet_len(t, m) : 0;
        if (len > 0.06f * TANK_H && (f->goal.id == GOAL_SEEK_FOOD || rnd() < 0.5f))          /* beside the spray, its feet on the bars */
            b->by = fminf(L.floor_y - 40 * L.k, millet_top(m) + 16 * L.k + rnd() * (len - 4 * L.k));
        else if (w == W_BARS_L && has(t, IT_CUTTLE) && rnd() < 0.5f) b->by = cuttle_y() + rndr(-2, 10) * L.k;     /* at the cuttlebone */
    }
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
    else if (b->goal == GOAL_VISIT_BUBBLES && b->where == W_FLOOR && has(t, IT_BATH) && b->x > bath_x0() && b->x < bath_x1()) { b->act = ACT_BATH; b->y = bath_top(); hear(SND_SPLASH, 256); }
    else if (b->goal == GOAL_VISIT_BUBBLES && b->where == W_FLOOR) b->act = ACT_DRINK;
    else if (b->goal == GOAL_INSPECT_REEF) { b->act = ACT_LOOK; if (fabsf(b->x - L.bell_x) < 14 * L.k) hear(SND_BELL, 256); }   /* the bell rung */
    if (b->goal == GOAL_DART_PLAY && b->where == W_SWING) g_sway_v += 0.9f * b->face;   /* a push on landing */
    if ((b->goal == GOAL_DART_PLAY || b->goal == GOAL_EXPLORE) && b->where == W_FLOOR && has(t, IT_BALL) && fabsf(b->x - g_ball_x) < 16 * L.k)
    {   g_ball_v = (g_ball_x >= b->x ? 1 : -1) * rndr(50, 90) * L.k;                     /* a shove, and the bell inside rings */
        hear(SND_BELL, 360); }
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

/* the courting pair's places: side by side on the right perch for an episode of the tell, in the nest box and on
 * its roof for the spawning. False: bird i goes its own way */
static bool pair_place(const tank_t *t, int i, int *w, float *x, int8_t *face) {
    const int a = t->court_a, b = t->court_b;
    if ((i != a && i != b) || a < 0 || b < 0 || !tank_swims(t, a) || !tank_swims(t, b)) return false;
    if (t->fish[i].hunger >= 8.0f) return false;                       /* a starving parent begs first */
    if (t->spawning) {
        float x0, y0, x1, y1; nest_box(&x0, &y0, &x1, &y1);
        const float cx = (x0 + x1) * 0.5f;
        *w = i == a ? W_NEST : W_NEST_TOP; *x = i == a ? cx - 3 * L.k : cx + 5 * L.k; *face = -1;
        return true;
    }
    if (t->courting && t->court_active > 0 && !t->night) {
        const perch_t *p = &L.p[P_RIGHT];
        *w = P_RIGHT; *x = i == a ? p->x1 - 34 * L.k : p->x1 - 20 * L.k; *face = i == a ? 1 : -1;
        return true;
    }
    return false;
}
void cage_nest_site(float *cx, float *cy, float *r) {
    layout();
    float x0, y0, x1, y1; nest_box(&x0, &y0, &x1, &y1);
    *cx = (x0 + x1) * 0.5f; *cy = (y0 + y1) * 0.5f; *r = 24 * L.k;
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
    ball_tick(dt);
    memset(t->algae, 0, sizeof t->algae);              /* (a cage has no glass to film: its dirt is the droppings) */
    {   const float want = t->night ? 1.0f : 0.0f, step = dt / COVER_S;   /* the cover down with the light out, lifted with it on */
        g_cover = g_cover < want ? fminf(want, g_cover + step) : fmaxf(want, g_cover - step); }
    C.water -= dt / (3 * 24 * 3600.0f); if (C.water < 0) C.water = 0;   /* a full dish dries in three days untouched */
    if (C.n > 30)                                                       /* a dirty floor: the birds a touch uneasy */
        for (int i = 0; i < N_FISH_SLOTS; i++) if (tank_swims(t, i)) t->fish[i].stress = fminf(10, t->fish[i].stress + 0.002f * dt * (C.n - 30) / 30.0f);
    if (t->spawning) {                                                    /* THE NEST: eggs as they sit */
        g_since_spawn = 0;
        g_eggs = t->spawn_danced >= 7 ? 2 : t->spawn_danced >= 2.5f ? 1 : 0;
    } else { g_since_spawn += dt; if (g_since_spawn > 4) g_eggs = 0; }
    if (g_shells > 0) g_shells -= dt;
    {   const bool was = g_finger;                                     /* THE FINGER */
        g_finger = t->hold_time >= FINGER_AFTER_S        /* (hold_time: the tick consumes hold_active; the time drops to 0 when it lifts) */
                 && !t->night && !t->startled
                && g_finger_ok(t->hold_x, t->hold_y);
        if (g_finger && !was) { g_finger_x = t->hold_x; g_finger_y = t->hold_y; }
        if (g_finger && fabsf(t->hold_x - g_finger_x) + fabsf(t->hold_y - g_finger_y) > 6 * L.k) g_finger = false;   /* (it moved: not a perch) */
        int seated = 0;
        for (int i = 0; i < N_FISH_SLOTS; i++) if (B[i].init && (B[i].where == W_FINGER || (B[i].where < 0 && B[i].to == W_FINGER))) {
            if (!g_finger) choose(t, i);                                  /* lifted: off they go */
            else seated++;
        }
        while (g_finger && seated < FINGER_SEATS) {                       /* the most trusting comes first */
            int best = -1;
            for (int i = 0; i < N_FISH_SLOTS; i++) {
                if (!tank_swims(t, i) || !B[i].init || B[i].where == W_FINGER || (B[i].where < 0 && B[i].to == W_FINGER)) continue;
                const fish_t *f = &t->fish[i];
                if (f->trust < FINGER_TRUST || f->hunger >= FINGER_HUNGER || f->stage < STAGE_JUV) continue;
                if (t->spawning && (i == t->court_a || i == t->court_b)) continue;   /* (the pair is at the nest) */
                if (best < 0 || f->trust > t->fish[best].trust) best = i;
            }
            if (best < 0) break;
            bird_t *b = &B[best];
            const float x = seated == 0 ? g_finger_x + 1 * L.k : g_finger_x + 11 * L.k;
            fly_to(b, W_FINGER, x, false);
            b->by = finger_top(x); b->face = -1; b->goal = (int)t->fish[best].goal.id; b->react = -1;
            hear(SND_INVESTIGATE, 280);
            seated++;
        }
    }
    for (int i = 0; i < N_FISH_SLOTS; i++) {
        bird_t *b = &B[i];
        if (!tank_swims(t, i)) { b->init = false; continue; }
        fish_t *f = &t->fish[i];
        if (!b->init || b->uid != f->uid) {
            bird_start(t, i);
            if (g_since_spawn < 3 && f->stage == STAGE_FRY) {           /* born of the spawning: hatched in the box */
                b->where = W_NEST; b->x = spot_on(t, i, W_NEST, -1); b->y = where_y(W_NEST, b->x);
                b->nest_s = NEST_CHICK_S; b->face = -1; g_shells = NEST_CHICK_S; g_eggs = 0; g_since_spawn = 1e9f;
            }
        }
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
            int pw; float px; int8_t pf;
            const bool paired = pair_place(t, i, &pw, &px, &pf);
            if (b->nest_s > 0) b->nest_s -= dt;
            if (paired) {                                                /* the pair: together, or to the nest */
                if (b->where != pw || fabsf(b->x - px) > 5 * L.k) { fly_to(b, pw, px, false); b->by = where_y(pw, px); }
                else { b->face = pf; if (b->act != ACT_SLEEP) b->act = ACT_SIT; b->dwell = fmaxf(b->dwell, 1); }
            } else if (b->where == W_NEST && b->nest_s > 0) {             /* a hatchling, in the box */
                b->dwell = fmaxf(b->dwell, 1);
            } else if (b->dwell <= 0) {
                const bool stay = (b->where == W_FINGER && g_finger) || (!changed && (b->goal == GOAL_REST || b->goal == GOAL_INSPECT_REEF ||
                                               (b->goal == GOAL_VISIT_BUBBLES && (!has(t, IT_BATH) || rnd() < 0.5f)) ||   /* (with a bath: now and then the other) */
                                               (b->goal == GOAL_SEEK_FOOD && b->act == ACT_PECK && f->hunger > 1.5f && (b->where != P_MID || C.seed > 0))));
                if (stay) b->dwell = dwell_for(b->goal);
                else choose(t, i);
            } else if (!paired && (b->where < N_PERCH || b->where == W_FLOOR)) {   /* a hop along, now and then */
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
            if (b->act == ACT_BATH) f->stress = fmaxf(0, f->stress - 0.3f * dt);           /* a splash: it settles */
            if (!t->night && b->act != ACT_SLEEP && f->stage >= STAGE_JUV && (g_song_in[i] -= dt) <= 0) {   /* a song, now and then: */
                const bool content = f->stress < 3.5f && f->hunger < 6.5f;                  /* more often from a content bird */
                g_song_in[i] = content ? rndr(20, 55) : rndr(60, 140);
                const int sp = f->shape % SHAPE_N;
                if (content || rnd() < 0.3f) { hear(SND_SONG, sp == SHAPE_CLASSIC ? 272 : sp == SHAPE_BULBOUS ? 236 : 252); b->sing = 1.4f; }
            }
            if (b->sing > 0) b->sing -= dt;
            if (b->where == W_BARS_L && has(t, IT_CUTTLE) && fabsf(b->y - cuttle_y()) < 16 * L.k)
                f->stress = fmaxf(0, f->stress - 0.15f * dt);                                /* at the cuttlebone */
            if (b->act == ACT_DRINK) {                    /* at the dish: it drinks it down - a dry one worries it */
                if (C.water > 0) { C.water -= WATER_PER_S * dt; if (C.water < 0) C.water = 0; }
                else f->stress = fminf(10, f->stress + 0.05f * dt);
            }
            {   const int m = millet_of_bars(b->where);                                 /* clinging by a spray: it pecks */
                if (m >= 0 && !t->night && m < tank_veg_beds(t) && t->veg_growth[m] > VEG_NUB + 0.01f) {
                    const float top = millet_top(m), len = millet_len(t, m);
                    if (b->y > top && b->y < top + len + 10 * L.k) {
                        tank_veg_set(t, m, fmaxf(VEG_NUB, t->veg_growth[m] - MILLET_PECK_S * dt));
                        f->hunger = fmaxf(0, f->hunger - MILLET_FEED_S * dt);
                        b->act = ACT_CLING; b->peck_millet = true;
                    } else b->peck_millet = false;
                } else b->peck_millet = false;
            }
            if (b->where != W_FLOOR && b->where != W_NEST && !t->night && (g_drop_in[i] -= dt) <= 0) {   /* now and then, a dropping to the floor below */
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
/* THE COVER BY HAND: a tap on the folded cloth on top of the cage draws it down (the light out); a tap on the cage
 * while it is down lifts it (the light on). The light flipped as the double-tap flips it, so MANUAL, AUTO and the
 * auto-keeper's switch all go on working */
static void roll_box(float *x0, float *y0, float *x1, float *y1);
static void flip_light(tank_t *t) {
    const bool dark = tank_light_off_kept(t);
    if (t->light_override) t->light_on = dark;                                 /* (the auto-keeper's switch has it) */
    else if (!t->light_auto) { t->light_manual_off = !dark; if (!dark) t->light_tip_seen = true; }
    else if (dark) t->idle_s = 0;                                              /* AUTO: lit as any touch lights it ... */
    else { t->idle_s = (float)t->light_idle_s + 1; t->still_hush = STILL_HUSH_S; }   /* ... or dark at once, as its double-tap */
}
bool cage_tap(tank_t *t, float x, float y) {
    if (!g_on) return false;
    layout();
    const float k = L.k;
    if (tank_light_off_kept(t)) {                                              /* covered (or on its way down): lift it */
        if (g_cover > 0.5f && in_box(x, y, L.cl - 8 * k, L.apex - 12 * k, L.cr + 8 * k, L.floor_y)) { flip_light(t); tank_handled(t); return true; }
    } else if (g_cover < 0.05f) {
        float x0, y0, x1, y1; roll_box(&x0, &y0, &x1, &y1);
        if (in_box(x, y, x0 - 8 * k, y0 - 8 * k, x1 + 8 * k, y1 + 8 * k)) { flip_light(t); tank_handled(t); return true; }
    }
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
/* THE SCISSORS: a mostly sideways stroke across a spray cuts it at the height it crosses (never under VEG_NUB); the
 * first cut of a stroke is a trim, as a cut through the grass was */
void cage_cut(tank_t *t, float x, float y) {
    static bool cut_this_stroke;
    if (!g_on) return;
    layout();
    if (!t->drag_has_prev) { cut_this_stroke = false; return; }
    if (t->tool != TOOL_SCISSORS) return;
    const float px = t->drag_px, py = t->drag_py;
    if (fabsf(x - px) < fabsf(y - py) || fabsf(x - px) < 0.5f) return;                   /* only the sideways segments cut */
    int cuts = 0;
    for (int m = 0; m < MILLET_N && m < tank_veg_beds(t); m++) {
        const float mx = millet_x(m), top = millet_top(m), len = millet_len(t, m);
        if (fminf(px, x) > mx + 4 * L.k || fmaxf(px, x) < mx - 4 * L.k) continue;
        const float u = (mx - px) / (x - px), yc = py + (y - py) * (u < 0 ? 0 : u > 1 ? 1 : u);
        if (yc < top || yc > top + len) continue;
        const float g = fmaxf(VEG_NUB, ((yc - top) / TANK_H - MILLET_LEN0) / MILLET_LEN1);
        if (g < t->veg_growth[m] - 0.01f) { tank_veg_set(t, m, g); cuts++; }
    }
    if (cuts) { tank_handled(t); tank_emit(TEV_SNIP, -1); if (!cut_this_stroke) { cut_this_stroke = true; t->trims++; } }
}
void cage_millet_spot(const tank_t *t, int m, float *x, float *top, float *len) { layout(); *x = millet_x(m); *top = millet_top(m); *len = millet_len(t, m); }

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
    { "BUBBLES", "SPLASH" },                   /* (the bubbles' badge: FIRST SPLASH, at the water dish or the bath) */
};
/* THE PHRASES (2026-12-15: "there are still fish references in the app"): what the words alone can't say - the sand dollars,
 * the sea floor, the tank's pieces and doings - before the word pass, the longest that fits at each word, whole words only.
 * A line the tank wraps over several (a tip) is said line by line, each about as long as the tank's */
static const struct { const char *tank, *cage; } PHRASES[] = {
    /* the money */
    { "SAND DOLLARS", "FEATHERS" }, { "SAND DOLLAR", "FEATHER" },
    /* the floor, the millet, the seed cup */
    { "WILL BE BORN IN THE GRASS", "WILL HATCH IN THE NEST BOX" }, { "DOWN IN THE GRASS.", "IN THE NEST BOX." },
    { "IN AT THE SURFACE.", "IN THROUGH THE DOOR." }, { "TAP THE SURFACE TO FEED", "TAP THE SEED CUP TO FEED" },
    { "TAP THE WATER AT THE TOP", "TAP THE SEED CUP TO FILL" }, { "OF THE TANK TO DROP FOOD.", "IT WITH FRESH SEED." },
    { "WIPE THE GLASS WITH THE", "STROKE A FINGER ALONG" }, { "SPONGE UNDER A FISH'S CARD.", "THE FLOOR TO SWEEP IT." },
    { "UNLOCKABLE CRITTERS CAN", "A CLEAN CAGE KEEPS" }, { "HELP KEEP IT CLEAN.", "YOUR BIRDS HAPPY." },
    { "GRASS REGROWS ON ITS OWN,", "MILLET REGROWS ON ITS OWN," }, { "ONE GRASS BED MUST GROW", "ONE MILLET SPRAY MUST GROW" },
    { "TALL GRASS", "MILLET" }, { "SEAGRASS", "MILLET" }, { "GRASS", "MILLET" }, { "SWORD PLANT", "MILLET SPRAY" },
    { "THE PLANTS", "THE MILLET" }, { "THE GRASS AND THE FISH", "THE MILLET AND THE BIRDS" },
    { "IN THE SAND", "ON THE FLOOR" }, { "ON THE SAND", "ON THE FLOOR" }, { "AT THE SAND", "AT THE FLOOR" },
    { "THE SAND", "THE FLOOR" }, { "THE SEABED", "THE FLOOR" }, { "THE SURFACE", "THE SEED CUP" },
    { "ALGAE COVERAGE", "DROPPINGS" }, { "ALGAE GRAZED SO FAR", "BEAKS TRIMMED SO FAR" }, { "TOO MUCH ALGAE TO EAT", "TOO MESSY TO KEEP UP" },
    { "ALGAE", "MESS" },
    /* the tank's pieces as the cage's (cage.c's CAGE_ITEM) and the birds' doings by them */
    { "NAPS IN THE CASTLE OR CAVE", "NAPS ON THE TOP PERCH" }, { "ROOSTING IN THE CASTLE", "ROOSTING UP HIGH" },
    { "ROOSTING IN THE CAVE", "ROOSTING IN THE NEST BOX" }, { "HIDING IN THE CASTLE", "HIDING BY THE LADDER" },
    { "IN THE CASTLE", "ON THE LADDER" }, { "THE CASTLE", "THE LADDER" }, { "CASTLE", "LADDER" },
    { "THE CAVE", "THE NEST BOX" }, { "CLIMBING THE VOLCANO", "ROLLING THE BALL" }, { "THE VOLCANO", "THE RATTLE BALL" },
    { "VOLCANO", "RATTLE BALL" }, { "UNDER THE CORAL", "UNDER THE ROPE PERCH" }, { "THE CORAL", "THE ROPE PERCH" },
    { "THE REEF CLUSTER", "THE BIRD BATH" }, { "REEF CLUSTER", "BIRD BATH" }, { "OR THE FISH WILL SWIM HOME", "OR THE BIRDS WILL FLY HOME" }, { "THE REEF", "THE BATH" }, { "SEAHORSE", "HAND PERCH" }, { "SNAIL", "CUTTLEBONE" },
    { "ADRIFT", "FLUTTERING" }, { "TAP A SHELL", "TAP A CUP" }, { "THE SCHOOL IS FULL", "THE CAGE IS FULL" }, { "SCHOOL", "FLOCK" },
    /* the tank's backgrounds by name, should one be said: the cage's walls in their place (WALL, below); the bath's looks */
    { "OPEN WATER", "CREAM" }, { "ATLANTIS", "SAGE" }, { "KELP FOREST", "SKY" }, { "TWILIGHT DEEP", "ROSE" }, { "LAGOON", "LAVENDER" },
    { "ROCK RIDGES", "BUTTER" }, { "REEF WALLS", "MINT" }, { "GROTTO", "PEACH" }, { "SUNKEN SHIP", "SLATE" }, { "MANGROVES", "BRICK" },
    { "REEF", "SUNSET" },
    /* the tank's web site: the cage has none of its own yet */
    { "GET HELP AT", "GET HELP ON" }, { "POCKETANK.COM/HELP", "POCKET-CAGE'S GITHUB" }, { "FROM POCKETANK.COM/INSTALL", "WITH ITS INSTALLER" },
    { "REINSTALL AT POCKETANK.COM", "REINSTALL POCKET CAGE" },
    /* side by side */
    { "THE TANKS DRIFTED", "THE CAGES MOVED APART" }, { "FAR WATERS", "FAR AWAY" },
    /* the new traits (tank.c's mutations), said of a bird */
    { "BANNER FIN", "BANNER TAIL" }, { "FEELERS", "HEAD PLUMES" }, { "BACK SPINES", "BACK QUILLS" }, { "BELLY LIGHTS", "BRIGHT BELLY" },
    { "BUMPY CAP", "FLUFFY CAP" }, { "BIG LIPS", "BIG BEAK" }, { "GILL PLUMES", "CHEEK PLUMES" }, { "SPIKES", "SPIKY CREST" },
    { "ARMOR", "SCALY FEET" }, { "FINLETS", "TAIL STREAMERS" },
};
static bool is_letter(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'); }
/* s's phrases said of a cage into o (cap bytes): true if any was */
static bool phrase_pass(const char *s, char *o, size_t cap) {
    size_t n = 0; bool changed = false;
    for (const char *p = s; *p; ) {
        size_t best = 0; const char *to = NULL;
        if (is_letter(*p) && (p == s || !is_letter(p[-1])))
            for (unsigned k = 0; k < sizeof PHRASES / sizeof *PHRASES; k++) {
                const char *f = PHRASES[k].tank; size_t l = strlen(f), i = 0;
                if (l <= best) continue;
                while (i < l && p[i] && (is_letter(f[i]) ? (p[i] & ~0x20) == f[i] : p[i] == f[i])) i++;
                if (i == l && !(is_letter(f[l - 1]) && is_letter(p[l]))) { best = l; to = PHRASES[k].cage; }
            }
        if (!to) { if (n + 1 >= cap) return false; o[n++] = *p++; continue; }
        const bool lower = p[0] >= 'a', title = !lower && best > 1 && p[1] >= 'a';   /* "sand dollars", "Sand dollars", "SAND DOLLARS" */
        const size_t tl = strlen(to);
        if (n + tl >= cap) return false;
        for (size_t i = 0; i < tl; i++) o[n + i] = (char)((lower || (title && i)) && is_letter(to[i]) ? to[i] | 0x20 : to[i]);
        n += tl; p += best; changed = true;
    }
    o[n] = 0;
    return changed;
}
static bool word_is(const char *a, const char *b, size_t len) {      /* the word at a (len letters) is b, any case */
    if (strlen(b) != len) return false;
    for (size_t i = 0; i < len; i++) if ((a[i] & ~0x20) != b[i]) return false;
    return true;
}
/* is the FISH (or FRY) at [w, e) many? After ALL, TWO ... or a number (a %d too), or before ARE, WERE, GROW */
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
/* THE SPECIES: family (the body gene: CLASSIC a finch, SLENDER a parakeet, BULBOUS a parrot) x kind (the fins gene:
 * CLASSIC plain, VEIL crested, SAIL painted) */
enum { CREST_NONE, CREST_MOP, CREST_TALL, CREST_FAN };
enum { SPECIES_CANARY, SPECIES_GLOSTER, SPECIES_GOULDIAN, SPECIES_BUDGIE, SPECIES_COCKATIEL, SPECIES_RINGNECK, SPECIES_LOVEBIRD, SPECIES_COCKATOO, SPECIES_CONURE };
static const struct {
    const char *name;
    float    tail, fat;
    uint32_t beak;
    uint8_t  crest;
    uint32_t cheek;          /* a cheek disc (0: none; 1: the accent) */
    bool     ring, mask;     /* a ring round the neck; the face in the accent colour, an eye ring */
    uint32_t chest;          /* a chest band (0: none) */
} SPECIES[SHAPE_N * FINS_N] = {
    /* the finches */
    { "CANARY",    0.95f, 1.00f, 0xf0a070, CREST_NONE, 1,        false, false, 0 },
    { "GLOSTER",   0.90f, 1.05f, 0xf0a070, CREST_MOP,  0,        false, false, 0 },
    { "GOULDIAN",  1.30f, 0.98f, 0xf0c8b0, CREST_NONE, 0,        false, true,  0x9050c8 },
    /* the parakeets */
    { "BUDGIE",    1.50f, 0.92f, 0xd8b898, CREST_NONE, 0,        false, false, 0 },
    { "COCKATIEL", 1.85f, 0.94f, 0xb8b0a8, CREST_TALL, 0xf07a30, false, false, 0 },
    { "RINGNECK",  2.05f, 0.88f, 0xc83030, CREST_NONE, 0,        true,  false, 0 },
    /* the parrots */
    { "LOVEBIRD",  0.65f, 1.15f, 0xd8402a, CREST_NONE, 0,        false, false, 0 },
    { "COCKATOO",  0.80f, 1.20f, 0x48484c, CREST_FAN,  0,        false, false, 0 },
    { "CONURE",    1.30f, 1.08f, 0x3a3a3c, CREST_NONE, 0,        false, true,  0 },
};
static int species_of(const fish_t *f) { return (f->shape % SHAPE_N) * FINS_N + f->fins % FINS_N; }
static const char *const CAGE_SHAPE_NAMES[SHAPE_N] = { "FINCH", "PARAKEET", "PARROT" };
static const char *const CAGE_FINS_NAMES[FINS_N]   = { "PLAIN", "CRESTED", "PAINTED" };
const char *const *cage_shape_names(void) { return g_on ? CAGE_SHAPE_NAMES : NULL; }
const char *const *cage_fins_names(void)  { return g_on ? CAGE_FINS_NAMES : NULL; }
const char *cage_species_name(int shape, int fins) { return SPECIES[(shape % SHAPE_N + SHAPE_N) % SHAPE_N * FINS_N + (fins % FINS_N + FINS_N) % FINS_N].name; }

/* a family and a kind side by side ("FINCH CRESTED", "PARROT  PAINTED  BARS") say the species ("GLOSTER") */
static bool species_pass(const char *s, char *o, size_t cap) {
    size_t n = 0; bool changed = false;
    for (const char *p = s; *p; ) {
        int sh = -1, fi = -1; size_t used = 0;
        if (p == s || !is_letter(p[-1]))
            for (int a = 0; a < SHAPE_N && sh < 0; a++) {
                const size_t la = strlen(CAGE_SHAPE_NAMES[a]);
                if (strncmp(p, CAGE_SHAPE_NAMES[a], la) || is_letter(p[la])) continue;
                size_t sp = la; while (p[sp] == ' ' && sp < la + 2) sp++;
                if (sp == la) continue;
                for (int b = 0; b < FINS_N; b++) {
                    const size_t lb = strlen(CAGE_FINS_NAMES[b]);
                    if (!strncmp(p + sp, CAGE_FINS_NAMES[b], lb) && !is_letter(p[sp + lb])) { sh = a; fi = b; used = sp + lb; break; }
                }
            }
        if (sh >= 0) {
            const char *nm = SPECIES[sh * FINS_N + fi].name; const size_t l = strlen(nm);
            if (n + l >= cap) return false;
            memcpy(o + n, nm, l); n += l; p += used; changed = true;
        } else { if (n + 1 >= cap) return false; o[n++] = *p++; }
    }
    o[n] = 0;
    return changed;
}
const char *cage_words(const char *s) {
    if (!g_on || !s) return s;
    static char ring[8][256]; static unsigned turn;
    static char pre[8][256], ph[8][256];
    const unsigned slot = turn & 7;
    if (phrase_pass(s, ph[slot], sizeof ph[slot])) s = ph[slot];
    const bool named = species_pass(s, pre[slot], sizeof pre[slot]);
    if (named) s = pre[slot];
    char *o = ring[turn++ & 7]; size_t n = 0; bool changed = true;   /* (s may already be a pass's: o is returned either way) */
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
        if (to == WORDS[2].cage && many_fish(s, p, p + len)) to = "CHICKS";     /* nor is a chick (TWO FRY) */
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
bool cage_bird_bathing(int i) { return i >= 0 && i < N_FISH_SLOTS && B[i].init && B[i].act == ACT_BATH; }
bool cage_ball_rolling(void) { return fabsf(g_ball_v) > 5 * L.k; }
bool cage_bird_on_finger(int i) { return i >= 0 && i < N_FISH_SLOTS && B[i].init && B[i].where == W_FINGER; }
bool cage_bird_in_nest(int i) { return i >= 0 && i < N_FISH_SLOTS && B[i].init && (B[i].where == W_NEST || B[i].where == W_NEST_TOP); }
int  cage_nest_eggs(void) { return (int)g_eggs; }
float cage_cover(void) { return g_cover; }
void cage_cover_toggle(tank_t *t) { flip_light(t); tank_handled(t); }
void cage_cover_spot(float *x, float *y) { layout(); float x0, y0, x1, y1; roll_box(&x0, &y0, &x1, &y1); *x = (x0 + x1) / 2; *y = (y0 + y1) / 2; }
float cage_seed_level(void) { return C.seed; }
float cage_water_level(void) { return C.water; }
int   cage_droppings(void) { return C.n; }
void  cage_seed_spot(float *x, float *y) { layout(); *x = (L.seed_x0 + L.seed_x1) * 0.5f; *y = L.seed_y + 4 * L.k; }
void  cage_water_spot(float *x, float *y) { layout(); *x = (L.water_x0 + L.water_x1) * 0.5f; *y = L.floor_y - 3 * L.k; }
void  cage_set_swing_x(float x) {
    layout();
    const float u = (x / TANK_W - SW_LO) / (SW_HI - SW_LO);
    g_swing_u = u < 0 ? 0 : u > 1 ? 1 : u;
    L.sw_px = TANK_W * (SW_LO + (SW_HI - SW_LO) * g_swing_u);
}
void  cage_swing_box(float *x0, float *y0, float *x1, float *y1) {
    layout(); float sx, sy; swing_bar(&sx, &sy);
    *x0 = L.sw_px - L.sw_half; *x1 = L.sw_px + L.sw_half; *y0 = dome_y(L.sw_px); *y1 = sy + 3 * L.k;
}

typedef struct { uint32_t magic; float seed, water; int32_t n; uint16_t x[DROP_MAX]; uint8_t kind[DROP_MAX]; } cage_save1_t;
typedef struct { cage_save1_t c; float swing; } cage_save_t;      /* (+ where the swing hangs: a state without it hangs it in the middle) */
#define CAGE_MAGIC 0x31474350u   /* "PCG1" */
int  cage_state_size(void) { return (int)sizeof(cage_save_t); }
void cage_state_get(void *buf) {
    layout();
    cage_save_t S; memset(&S, 0, sizeof S);
    S.c.magic = CAGE_MAGIC; S.c.seed = C.seed; S.c.water = C.water; S.c.n = C.n; S.swing = g_swing_u;
    for (int i = 0; i < C.n; i++) { const float u = (C.dx[i] - L.cl) / (L.cr - L.cl); S.c.x[i] = (uint16_t)(65535 * (u < 0 ? 0 : u > 1 ? 1 : u)); S.c.kind[i] = C.kind[i]; }
    memcpy(buf, &S, sizeof S);
}
bool cage_state_set(const void *buf, int n) {
    if (n != (int)sizeof(cage_save_t) && n != (int)sizeof(cage_save1_t)) return false;
    cage_save_t S; memset(&S, 0, sizeof S); S.swing = 0.5f; memcpy(&S, buf, (size_t)n);
    if (S.c.magic != CAGE_MAGIC || S.c.n < 0 || S.c.n > DROP_MAX || !(S.c.seed >= 0 && S.c.seed <= 1) || !(S.c.water >= 0 && S.c.water <= 1) ||
        !(S.swing >= 0 && S.swing <= 1)) return false;
    layout();
    C.seed = S.c.seed; C.water = S.c.water; C.n = S.c.n; C.from_you = 0;
    for (int i = 0; i < C.n; i++) { C.dx[i] = L.cl + (L.cr - L.cl) * S.c.x[i] / 65535.0f; C.kind[i] = S.c.kind[i] % 3; }
    cage_set_swing_x(TANK_W * (SW_LO + (SW_HI - SW_LO) * S.swing));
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
static bool g_sil; static uint32_t g_sil_c;     /* SILHOUETTE: every colour drawn as g_sil_c (a bird's outline, below) */
static uint16_t pk(uint32_t c) {
    if (g_sil) c = g_sil_c;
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
static uint32_t g_wall_mid = 0xe8d8b8;           /* the wall's middle colour, the bars are drawn toward it */
static void draw_wall(const tank_t *t) {
    const float k = L.k;
    const int bg = t->bg_now < BG_N ? t->bg_now : 0;                      /* THE WALLS: the shop's backgrounds */
    g_wall_mid = mix(WALL[bg].top, WALL[bg].bot, 0.5f);
    for (int y = 0; y < TANK_H; y++) {
        const uint16_t a = pk(mix(WALL[bg].top, WALL[bg].bot, (float)y / TANK_H));   /* a plain wall, lighter at the top */
        uint16_t *row = g_fb + (size_t)y * g_stride;
        for (int x = 0; x < TANK_W; x++) row[x] = a;
    }
    rect(0, L.floor_y + 5 * k, TANK_W, TANK_H, 0xa07850);   /* the shelf the cage stands on */
    rect(0, L.floor_y + 5 * k, TANK_W, L.floor_y + 7 * k, 0xc49a6c);
}

static const uint32_t BRASS = 0xc9a24a, BRASS_D = 0x8a6a2a;

static float dome_y(float x) {                 /* the cage's top: a straight bar along the screen's top edge (the dome is gone) */
    (void)x;
    return L.apex;
}

/* the folded cover by day: a roll of the cloth tied up under the top bar, left of the middle */
static void roll_box(float *x0, float *y0, float *x1, float *y1) {
    const float k = L.k;
    *x0 = L.cx - 58 * k; *x1 = L.cx - 16 * k;
    *y0 = L.apex + 1.5f * k; *y1 = *y0 + 10 * k;
}
static void draw_roll(void) {
    if (g_cover >= 0.05f) return;
    float x0, y0, x1, y1; roll_box(&x0, &y0, &x1, &y1);
    const float k = L.k, r = (y1 - y0) * 0.5f;
    const float ya = (y0 + y1) * 0.5f, yb = ya;                                           /* its middle line, under the top bar */
    line(x0 + r, ya + 1 * k, x1 - r, yb + 1 * k, 2 * r, 0x3a2048);                       /* its shadow side */
    line(x0 + r, ya, x1 - r, yb, 2 * r - 1.5f * k, 0x6a3e7a);
    line(x0 + r, ya - r * 0.35f, x1 - r, yb - r * 0.35f, r * 0.5f, 0x9a6aaa);           /* the light along its top */
    for (int i = 1; i < 4; i++) {                                                      /* where it is folded */
        const float u = i / 4.0f, fx = x0 + r + (x1 - x0 - 2 * r) * u, fy = ya + (yb - ya) * u;
        line(fx - 1 * k, fy - r + 1 * k, fx + 1 * k, fy + r - 1 * k, 0.8f * k, 0x4a2a5a);
    }
    ellipse(x0 + r, ya, r, r, 0x5a3468); ellipse(x0 + r, ya, r * 0.45f, r * 0.45f, 0x3a2048);   /* its rolled end */
    ellipse(x1 - r, yb, r * 0.95f, r * 0.95f, 0x7a4a8a);
}

/* THE TOYS (the shop's pieces in the cage). At a box (x, y) of side `z` for the shop's icons, or at their places */
static void ladder_at(float x0, float y0, float x1, float y1, float w, int rungs) {     /* foot (x0, y0) to top (x1, y1) */
    const float dx = x1 - x0, dy = y1 - y0, d = sqrtf(dx * dx + dy * dy), nx = -dy / d * w * 0.5f, ny = dx / d * w * 0.5f;
    const float lw = fmaxf(1.2f, w * 0.14f);
    for (int r = 1; r <= rungs; r++) { const float u = (r - 0.3f) / rungs; line(x0 + dx * u + nx, y0 + dy * u + ny, x0 + dx * u - nx, y0 + dy * u - ny, lw * 0.8f, 0xa87848); }
    line(x0 + nx, y0 + ny, x1 + nx, y1 + ny, lw, 0x8a5a2b); line(x0 - nx, y0 - ny, x1 - nx, y1 - ny, lw, 0x8a5a2b);
}
static void rope_at(float x0, float y0, float x1, float y1, float sag, float w, uint32_t c) {  /* a sagging rope, striped */
    const int n = (int)(fabsf(x1 - x0) / (w * 0.6f)) + 2;
    for (int i = 0; i < n; i++) {
        const float u = (float)i / (n - 1), x = x0 + (x1 - x0) * u, y = y0 + (y1 - y0) * u + sag * 4 * u * (1 - u);
        ellipse(x, y, w * 0.55f, w * 0.5f, (i & 1) ? c : tint(c, 0.35f));
    }
}
static void bath_at(float x0, float x1, float y, float h) {                               /* a bird bath: a white bowl on a foot (y the floor) */
    const float cx = (x0 + x1) * 0.5f, rx = (x1 - x0) * 0.5f;
    rect(cx - rx * 0.45f, y - h * 0.25f, cx + rx * 0.45f, y, 0xd8d4cc);                   /* its foot */
    rect(cx - rx * 0.18f, y - h * 0.75f, cx + rx * 0.18f, y - h * 0.2f, 0xe8e4dc);
    ellipse(cx, y - h * 0.8f, rx, h * 0.32f, 0xb8b4ac);                                      /* the bowl: its underside, */
    ellipse(cx, y - h * 0.92f, rx, h * 0.3f, 0xf4f0e8);                                      /* its rim, */
    ellipse(cx, y - h * 0.95f, rx * 0.85f, h * 0.2f, 0x6ab0e0);                              /* the water */
    ellipse(cx - rx * 0.3f, y - h * 1.0f, rx * 0.25f, h * 0.06f, 0xc8e8f8);
}
static void ball_at(float x, float y, float r, float spin) {                              /* a wicker ball with a bell in it */
    ellipse(x, y, r, r, 0xd84838);
    for (int i = 0; i < 3; i++) {                                                          /* its weave, turning as it rolls */
        const float a = spin + i * 1.047f, cx = x + cosf(a) * r * 0.45f;
        ellipse(cx, y, r * 0.18f, r * 0.85f, 0xf0c040);
    }
    ellipse(x, y, r * 0.3f, r * 0.3f, 0xe8c050);
    ellipse(x - r * 0.35f, y - r * 0.4f, r * 0.22f, r * 0.18f, 0xf8a090);
}
static void cuttle_at(float x, float y, float h) {                                        /* a cuttlebone and its clip */
    ellipse(x, y, h * 0.22f, h * 0.5f, 0xe8e0d0);
    ellipse(x + h * 0.05f, y, h * 0.14f, h * 0.42f, 0xfaf6ee);
    rect(x - h * 0.08f, y - h * 0.55f, x + h * 0.08f, y - h * 0.3f, 0xb8b8b8);
}
static void hand_perch_at(float x0, float x1, float y, float h) {                          /* a T: a dowel on a handle */
    line(x0, y, x1, y, h * 0.22f, 0x8a5a2b);
    line((x0 + x1) * 0.5f, y, (x0 + x1) * 0.5f + h * 0.15f, y + h, h * 0.2f, 0x9a6a3b);
    ellipse((x0 + x1) * 0.5f + h * 0.17f, y + h, h * 0.18f, h * 0.12f, 0x6a4a2b);
}
static void millet_at(float x, float y0, float y1, float k);
/* the nest box: behind the birds, its inside and its roof; in front, its lip, the straw, the eggs, the shells */
static void draw_nest_back(void) {
    const float k = L.k; float x0, y0, x1, y1; nest_box(&x0, &y0, &x1, &y1);
    rect(x0, y0, x1, y1, 0x9a7048);                                          /* the inside, in shadow (lighter: the UX pass) */
    rect(x0 + 2 * k, y0 + 2 * k, x1 - 2 * k, y0 + 6 * k, 0x86603c);         /* (the roof's shadow on it) */
    rect(x0 - 3 * k, y0 - 4 * k, x1 + 2 * k, y0, 0xb98552);                 /* the roof, a plank overhanging */
    rect(x0 - 3 * k, y0 - 4 * k, x1 + 2 * k, y0 - 3 * k, 0xd09a62);         /* its lit edge */
    rect(x1 - 1 * k, y0 + 4 * k, x1 + 2 * k, y0 + 12 * k, 0x8a8a90);        /* a hook on the bars */
}
static void draw_nest_front(void) {
    const float k = L.k; float x0, y0, x1, y1; nest_box(&x0, &y0, &x1, &y1);
    const float lip = y1 - NEST_LIP * k;
    for (int j = 0; j < 9; j++) {                                            /* the straw, poking over the lip */
        const float sx = x0 + 5 * k + j * (x1 - x0 - 10 * k) / 8;
        line(sx, lip + 1 * k, sx + ((j * 7) % 5 - 2) * k, lip - 2.5f * k, 1.0f * k, j & 1 ? 0xe0c060 : 0xc8a448);
    }
    const float cx = (x0 + x1) * 0.5f;
    for (int e = 0; e < (int)g_eggs; e++) {                                  /* the eggs */
        const float ex = cx + (e ? 5.5f : -1.5f) * k;
        ellipse(ex, lip - 2.2f * k, 2.6f * k, 3.3f * k, 0xf6efe0);
        ellipse(ex + 0.7f * k, lip - 1.4f * k, 1.6f * k, 2.0f * k, 0xe4dccb);
    }
    if (g_shells > 0) {                                                      /* the hatched egg's halves */
        tri(cx + 6 * k, lip - 0.5f * k, cx + 11 * k, lip - 0.5f * k, cx + 8.5f * k, lip - 4.5f * k, 0xf6efe0);
        tri(cx + 11.5f * k, lip - 0.5f * k, cx + 15 * k, lip - 0.5f * k, cx + 13.5f * k, lip - 3.5f * k, 0xeee6d4);
    }
    rect(x0, lip, x1, y1, 0xb98552);                                         /* the lip, the front's low board */
    rect(x0, lip, x1, lip + 1 * k, 0xd09a62);
    for (int g = 1; g <= 2; g++) rect(x0 + 2.5f * k, lip + g * (NEST_LIP / 3) * k, x1 - 2.5f * k, lip + g * (NEST_LIP / 3) * k + 0.8f * k, 0x9a6a3c);   /* its planks */
    rect(x0, y0, x0 + 2.5f * k, y1, 0xa87444);                              /* the sides' front edges */
    rect(x1 - 2.5f * k, y0, x1, y1, 0xa87444);
    rect(x0, y1, x1, y1 + 1.5f * k, 0x7a5030);                              /* its floor's edge */
}
static void draw_toys(const tank_t *t) {
    const float k = L.k, span = L.floor_y - L.rail;
    draw_nest_back();
    if (has(t, IT_CUTTLE)) cuttle_at(L.cl + 7 * k, cuttle_y(), 30 * k);
    if (has(t, IT_ROPE)) rope_at(L.cl + 2 * k, L.rail + span * 0.66f, L.cx - 0.05f * TANK_W, L.rail + span * 0.62f, 12 * k, 6 * k, tank_coral_rgb(t));
    if (has(t, IT_LADDER)) {
        const perch_t *p = &L.p[P_LOW];
        ladder_at(p->x0 - 30 * k, L.floor_y - 1 * k, p->x0 + 4 * k, p->y + 2 * k, 13 * k, 4 + progression_stage(t, IT_LADDER));
    }
    if (has(t, IT_BATH)) bath_at(bath_x0(), bath_x1(), L.floor_y - 2 * k, 16 * k);
    if (has(t, IT_BALL)) ball_at(g_ball_x < 0 ? L.cx : g_ball_x, L.floor_y - 9 * k, 7 * k, g_ball_spin);
}
/* the keeper's finger, held in through the bars: from the lower right, its nail at the tip */
static void draw_finger(const tank_t *t) {
    if (t->hold_time < 0.4f || t->night) return;
    const float k = L.k, x0 = g_finger ? g_finger_x : t->hold_x, y0 = g_finger ? g_finger_y : t->hold_y;
    if (!g_finger_ok(x0, y0)) return;
    const float x1 = TANK_W + 30 * k, y1 = y0 + (x1 - x0) * FINGER_SLOPE;
    line(x0 + 1 * k, y0 + 1.2f * k, x1, y1 + 1.2f * k, 10 * k, 0xc89878);                       /* its shade underneath */
    line(x0, y0, x1, y1, 9 * k, 0xf0c8a8);
    line(x0 + 2 * k, y0 - 2.6f * k, x1, y1 - 2.6f * k, 2.2f * k, 0xf8dcc4);                     /* the light along its top */
    ellipse(x0, y0, 4.5f * k, 4.5f * k, 0xf0c8a8);
    ellipse(x0 + 0.8f * k, y0 - 1.2f * k, 2.6f * k, 2.0f * k, 0xf8e4dc);                         /* the nail */
    for (int i = 1; i <= 2; i++) {                                                               /* a knuckle's creases */
        const float cx = x0 + (18 + 3 * i) * k, cy = y0 + (cx - x0) * FINGER_SLOPE;
        line(cx, cy - 3.5f * k, cx - 1 * k, cy + 3.5f * k, 0.8f * k, 0xd0a888);
    }
}
static void draw_toys_front(const tank_t *t) {                                            /* outside the bars, leaning on them */
    const float k = L.k;
    if (has(t, IT_HAND)) {                                                                  /* (the square cage: inside, in its corner) */
        const float x = L.cr - 0.05f * TANK_W, y = L.floor_y - 48 * k;
        line(x, y, x - 3 * k, L.floor_y + 4 * k, 3.5f * k, 0x9a6a3b);                       /* the handle, on the shelf */
        line(x - 9 * k, y, x + 9 * k, y, 4 * k, 0x8a5a2b);                                   /* the dowel */
        ellipse(x - 3 * k, L.floor_y + 4 * k, 4 * k, 2 * k, 0x6a4a2b);
    }
}

/* THE SHOP'S PICTURES: the piece in a 32 x 32 box at (x, y) times s (render.c's rows and modals); lit or locked (dim) */
void cage_item_icon(uint16_t *fb, int stride, int ox, int oy, int w, int h, int x, int y, int sc, int item, bool lit, const tank_t *t) {
    layout();
    g_fb = fb; g_stride = stride; g_ox = ox; g_oy = oy; g_w = w; g_h = h; g_dim = lit ? 1.0f : 0.4f;
    const float z = 32.0f * sc, X = (float)x, Y = (float)y, q = z / 32;
    switch (item) {
    case IT_MILLET: millet_at(X + z * 0.5f, Y + 2 * q, Y + z - 2 * q, q * 0.9f); break;
    case IT_CUTTLE: cuttle_at(X + z * 0.5f, Y + z * 0.55f, z * 0.8f); break;
    case IT_LADDER: ladder_at(X + z * 0.3f, Y + z - 2 * q, X + z * 0.7f, Y + 2 * q, 10 * q, 5); break;
    case IT_ROPE:   rope_at(X + 2 * q, Y + z * 0.35f, X + z - 2 * q, Y + z * 0.35f, 9 * q, 4.5f * q, t ? tank_coral_rgb(t) : 0xe87040); break;
    case IT_BATH:   bath_at(X + 2 * q, X + z - 2 * q, Y + z * 0.85f, 14 * q); break;
    case IT_HAND:   hand_perch_at(X + 3 * q, X + z - 3 * q, Y + z * 0.3f, 18 * q); break;
    case IT_BALL:   ball_at(X + z * 0.5f, Y + z * 0.5f, 12 * q, 0.6f); break;
    default: break;
    }
}
/* a wall's swatch: its colour, a square of brass bars over it */
void cage_bg_icon(uint16_t *fb, int stride, int ox, int oy, int w, int h, int x, int y, int sc, int bg, bool lit) {
    layout();
    g_fb = fb; g_stride = stride; g_ox = ox; g_oy = oy; g_w = w; g_h = h; g_dim = lit ? 1.0f : 0.4f;
    bg = (unsigned)bg < BG_N ? bg : 0;
    const float z = 32.0f * sc, q = z / 32;
    for (int r = 0; r < (int)z; r++) rect((float)x, (float)(y + r), x + z, (float)(y + r + 1), mix(WALL[bg].top, WALL[bg].bot, r / z));
    for (int i = 0; i < 5; i++) { const float bx = x + (6 + i * 5) * q; rect(bx, y + 10 * q, bx + 1 * q, y + z - 3 * q, BRASS); }
    rect(x + 5 * q, y + 9 * q, x + 28 * q, y + 10.2f * q, BRASS);   /* the top bar */
    rect((float)x, y + z - 3 * q, x + z, y + z, 0xa07850);
}

static void draw_millet(const tank_t *t) {
    const float k = L.k;
    for (int m = 0; m < MILLET_N && m < tank_veg_beds(t); m++) {
        const float x = millet_x(m), top = millet_top(m), len = millet_len(t, m);
        const float sway = sinf((float)t->clock * 0.7f + m * 2.1f) * 1.2f * k * len / (0.2f * TANK_H);
        rect(x - 3 * k, top - 3 * k, x + 3 * k, top + 1 * k, 0xb8b8b8);                     /* its clip */
        rect(x - 3 * k, top - 3 * k, x + 3 * k, top - 2 * k, 0xe0e0e0);
        line(x, top, x + sway * 0.3f, top + 10 * k, 1.4f * k, 0xa88a4a);                     /* the stem */
        const float h0 = top + 7 * k, h1 = top + len;
        if (h1 > h0) millet_at(x + sway, h0, h1, k);
    }
}
static void millet_at(float x, float h0, float h1, float k) {                               /* a seed head from h0 down to h1 */
    for (float y = h0; y < h1; y += 1.5f * k) {
        const float u = (y - h0) / (h1 - h0 + 1e-3f), w = (5.2f - 3.0f * u * u) * k;    /* plump, then a tapering tip */
        const int n = (int)((y - h0) / (1.5f * k));
        const float j = ((n * 7) % 5 - 2) * 0.3f * k;                                     /* the seeds lie unevenly */
        ellipse(x - w * 0.6f + j, y, 1.7f * k, 1.3f * k, 0xb08838);
        ellipse(x + w * 0.6f - j, y + 0.7f * k, 1.7f * k, 1.3f * k, 0xc49640);
        ellipse(x - w * 0.2f, y + 0.3f * k, 1.6f * k, 1.2f * k, 0xd8b058);
        ellipse(x + w * 0.2f + j, y + 1.0f * k, 1.5f * k, 1.1f * k, 0xead078);
    }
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
    /* THE BARS (the UX pass, 2026-12-14: "the bars of the cage and other elements detract from the birds"): fewer, thinner,
       no glint, and coloured part way from brass to the wall, so they read as the cage's back and the birds stand on them */
    const int n = (int)((L.cr - L.cl) / (19 * k));
    const uint32_t bar = mix(g_wall_mid, BRASS_D, 0.42f);
    for (int i = 1; i < n; i++) {
        const float x = L.cl + (L.cr - L.cl) * i / n;
        line(x, dome_y(x), x, L.floor_y, 1.1f * k, bar);
    }
    line(L.cl, L.apex, L.cr, L.apex, 2.6f * k, BRASS);                       /* the top bar */
    line(L.cl, L.rail, L.cr, L.rail, 2.6f * k, BRASS);                       /* the rails */
    line(L.cl, L.rail + (L.floor_y - L.rail) * 0.5f, L.cr, L.rail + (L.floor_y - L.rail) * 0.5f, 1.1f * k, bar);   /* (the middle rail as soft) */
    line(L.cl, L.apex, L.cl, L.floor_y, 2.6f * k, BRASS);                    /* the corner posts, up the screen's sides */
    line(L.cr, L.apex, L.cr, L.floor_y, 2.6f * k, BRASS);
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
        line(L.sw_px, dome_y(L.sw_px), L.sw_px, L.sw_py, 1.0f * k, BRASS_D);    /* its wire from the top bar */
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

/* THE COVER: a plum cloth over the cage's top and down the sides, folds in it, a fringed hem; drawn down from the top */
static void draw_cover(void) {
    if (g_cover <= 0) return;
    const float k = L.k, e = g_cover * g_cover * (3 - 2 * g_cover);
    const float x0 = L.cl - 7 * k, x1 = L.cr + 7 * k, bottom = L.floor_y - 2 * k;
    const float top_min = L.apex - 9 * k, reach = top_min + (bottom - top_min) * e;   /* how far down it has come */
    const float rx = (x1 - x0) * 0.5f;
    for (int x = (int)x0; x <= (int)x1; x++) {
        const float u = (x + 0.5f - L.cx) / rx;
        const float top = L.apex - 8 * k;                                      /* (the square cage: straight across) */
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
/* a bird with its OUTLINE (the UX pass): its silhouette a pixel out each way in a dark warm edge, then the bird - so it
   reads against the bars, the perches and the wall whatever its colours */
#define BIRD_EDGE 0x3a2c22
static void draw_bird_edged(const fish_t *f, const bird_t *b, float s) {
    const int ox = g_ox, oy = g_oy;
    static const int D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    g_sil = true; g_sil_c = BIRD_EDGE;
    for (int d = 0; d < 4; d++) { g_ox = ox - D[d][0]; g_oy = oy - D[d][1]; draw_bird_s(f, b, s); }
    g_sil = false; g_ox = ox; g_oy = oy;
    draw_bird_s(f, b, s);
}
static void draw_bird(const fish_t *f, const bird_t *b) { draw_bird_edged(f, b, bird_scale(f)); }
static void draw_bird_s(const fish_t *f, const bird_t *b, float s) {
    const int sp = f->shape % SHAPE_N, spc = species_of(f);
    const uint32_t body = f->color ? f->color & 0xffffff : 0xe8c838;
    const uint32_t wing = f->fin ? shade(f->fin & 0xffffff, 0.8f) : shade(body, 0.65f);
    const uint32_t acc = f->accent ? f->accent & 0xffffff : tint(body, 0.6f);
    const uint32_t belly = tint(body, 0.35f), dark = 0x202020;
    const float tail = SPECIES[spc].tail, fat = SPECIES[spc].fat;
    const uint32_t beak = SPECIES[spc].beak;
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
        if (SPECIES[spc].crest) b_tri(F, 6, oy - 6.5f, 9, oy - 6.5f, 2.5f, oy - (SPECIES[spc].crest == CREST_MOP ? 8 : 12), sp == SHAPE_CLASSIC ? body : acc);
        b_tri(F, 10.5f, oy - 4.2f, 10.5f, oy - 1.5f, 13.5f, oy - 2.6f, beak);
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
        if (SPECIES[spc].crest) b_tri(F, 1.5f, -20.5f, 4.5f, -21, -1, -21 - (SPECIES[spc].crest == CREST_MOP ? 2 : 7), sp == SHAPE_CLASSIC ? body : acc);
        b_tri(F, 7, -18, 7, -15, 10, -16.5f, beak);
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
    if (SPECIES[spc].chest) b_ell(F, 3.2f, -10 + bob, 2.6f * ff, 2.6f * ff, SPECIES[spc].chest);   /* a gouldian's chest */
    float hx = 2.5f + dip * 3.5f, hy = -15.5f + dip * 6 + bob;
    if (asleep) { hx = 0.5f; hy = -13.5f; }
    const uint32_t head = sp == SHAPE_CLASSIC && spc != SPECIES_GOULDIAN ? body : acc;
    const uint8_t crest = SPECIES[spc].crest;
    if (crest == CREST_TALL) {                                                 /* a cockatiel's crest, swept up and back */
        b_tri(F, hx + 0.5f, hy - 3.5f, hx + 2.5f, hy - 3.8f, hx - 2.5f, hy - 13, head);
        b_tri(F, hx - 0.5f, hy - 3.5f, hx + 1.5f, hy - 4, hx - 4.5f, hy - 11, shade(head, 0.9f));
    } else if (crest == CREST_FAN) {                                           /* a cockatoo's: a fan of feathers */
        for (int i = 0; i < 4; i++) b_tri(F, hx - 1 + i * 0.8f, hy - 3.5f, hx + 0.8f + i * 0.8f, hy - 3.5f, hx - 6 + i * 2.6f, hy - 11 + i * 0.6f, i & 1 ? shade(acc, 0.9f) : acc);
    }
    b_ell(F, hx, hy, 4.9f, 4.7f, head);
    if (crest == CREST_MOP) {                                                  /* a gloster's mop, a fringe over the eyes */
        b_ell(F, hx - 0.4f, hy - 2.8f, 5.2f, 2.6f, shade(wing, 0.9f));
        for (int i = 0; i < 4; i++) b_line(F, hx - 3 + i * 1.8f, hy - 1.6f, hx - 2.6f + i * 1.9f, hy - 0.2f, 0.8f, shade(wing, 0.75f));
    }
    if (SPECIES[spc].mask) {                                                   /* the face in the accent: a gouldian's, a conure's */
        b_ell(F, hx + 1.8f, hy - 0.2f, 3.0f, 3.2f, spc == SPECIES_GOULDIAN ? 0x202020 : tint(acc, 0.1f));
        b_ell(F, hx + 1.9f, hy - 1.2f, 1.8f, 1.8f, spc == SPECIES_GOULDIAN ? acc : 0xf4f4f4);   /* (a conure's eye ring) */
    }
    if (SPECIES[spc].cheek > 1) b_ell(F, hx + 1.0f, hy + 1.2f, 1.8f, 1.6f, SPECIES[spc].cheek);   /* a cockatiel's orange cheek */
    if (SPECIES[spc].ring) {                                                   /* a ringneck's ring */
        b_line(F, hx - 3.5f, hy + 3.2f, hx + 2.5f, hy + 4.6f, 1.1f, 0x202020);
        b_line(F, hx - 3.6f, hy + 2.2f, hx + 1.8f, hy + 3.4f, 0.8f, 0xe890a8);
    }
    if (spc == SPECIES_BUDGIE) {                                               /* a budgie: the crown is the body's colour, the throat spotted */
        b_ell(F, hx - 1.2f, hy - 2.6f, 3.6f, 2.0f, shade(body, 0.95f));
        for (int i = 0; i < 3; i++) b_ell(F, hx + 1.5f + i * 1.1f, hy + 4.2f, 0.6f, 0.6f, dark);
    }
    if (SPECIES[spc].cheek == 1) b_ell(F, hx + 1.2f, hy + 1, 1.7f, 1.4f, acc);   /* a canary's cheek patch */
    if (sp == SHAPE_CLASSIC) b_tri(F, hx + 4, hy - 1.5f, hx + 4, hy + 1.3f, hx + 7.5f, hy + 0.2f + dip, beak);
    else { b_tri(F, hx + 3.8f, hy - 1.8f, hx + 3.8f, hy + 1.8f, hx + 6.6f, hy + 0.8f, beak); b_ell(F, hx + 5.8f, hy + 1.4f, 0.8f, 1.0f, shade(beak, 0.8f)); }
    if (spc == SPECIES_BUDGIE) b_ell(F, hx + 3.7f, hy - 1.9f, 1.0f, 0.7f, 0x6a8ad8);  /* the cere */
    if (b->sing > 0 && sinf(b->anim * 26) > 0) b_tri(F, hx + 4, hy + 0.6f, hx + 4, hy + 2.6f, hx + 6.8f, hy + 2.2f, beak);   /* singing: the beak open */
    if (b->act == ACT_BATH) {                                                  /* splashing: drops thrown up round it */
        for (int i = 0; i < 6; i++) {
            const float ph = fmodf(b->anim * 1.7f + i * 0.37f, 1.0f), side = (i & 1) ? 1 : -1;
            b_ell(F, side * (4 + 9 * ph) + (i % 3), -2 - 10 * ph * (1.2f - ph), 0.9f, 1.1f, 0x9ad0f0);
        }
    }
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
    const float tail = SPECIES[species_of(f)].tail;
    float s = size * 1.25f * (f->stage == STAGE_FRY ? 0.7f : f->stage == STAGE_JUV ? 0.85f : 1.0f);
    const float wide = 18 + 9 * tail;                                  /* its width at s = 1, the tail's tip to the beak's */
    if (room > 0 && wide * s > room * 30 * size) s = room * 30 * size / wide;   /* room: times a grown classic fish's length (~30 a size) */
    bird_t b; memset(&b, 0, sizeof b);
    b.x = x + (9 * tail - 9) * 0.5f * s; b.y = y + 10 * s;             /* the feet, so the whole bird sits round (x, y) */
    b.where = P_TOP; b.act = ACT_SIT; b.face = 1; b.anim = (float)fmod(clock, 1000.0);
    rect(b.x - 9 * s, b.y, b.x + 9 * s, b.y + 2.5f * s, 0x8a5a2b);     /* its perch */
    rect(b.x - 9 * s, b.y, b.x + 9 * s, b.y + 1.0f * s, 0xb07a40);
    draw_bird_edged(f, &b, s);
}

/* a bird alone, outlined, no perch: for the pictures (tools/gen_cage_art.py's sprites, the selftest's "sprites" shot).
   pose 0 sitting, 1 flying wings up, 2 flying wings down, 3 asleep, 4 pecking */
void cage_draw_sprite(uint16_t *fb, int stride, int w, int h, float x, float y, float s, const fish_t *f, int face, int pose) {
    layout();
    g_fb = fb; g_stride = stride; g_ox = 0; g_oy = 0; g_w = w; g_h = h; g_dim = 1;
    bird_t b; memset(&b, 0, sizeof b);
    b.x = x; b.y = y; b.face = (int8_t)(face < 0 ? -1 : 1);
    b.where = pose == 1 || pose == 2 ? -1 : P_TOP;
    b.act = pose == 3 ? ACT_SLEEP : pose == 4 ? ACT_PECK : ACT_SIT;
    b.flap = pose == 1 ? 1.5708f : pose == 2 ? -1.0f : 0;
    b.peck_t = pose == 4 ? 0.1f : 0;
    draw_bird_edged(f, &b, s);
}

void cage_render(const tank_t *t, uint16_t *fb, int stride) {
    layout();
    g_fb = fb; g_stride = stride; g_ox = g_oy = 0; g_w = TANK_W; g_h = TANK_H;
    g_dim = t->night ? 0.42f : setup_active() ? 0.38f : 1.0f;   /* the setup's light words need the dark the tank's water gave them */
    draw_wall(t);
    draw_cage_back();
    draw_fixtures(t);
    draw_millet(t);
    draw_toys(t);
    draw_finger(t);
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
    draw_nest_front();
    draw_toys_front(t);
    draw_roll();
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
void cage_cut(tank_t *t, float x, float y) { (void)t; (void)x; (void)y; }
void cage_millet_spot(const tank_t *t, int m, float *x, float *top, float *len) { (void)t; (void)m; *x = *top = *len = 0; }
float cage_seed_level(void) { return 0; }
float cage_water_level(void) { return 0; }
int cage_droppings(void) { return 0; }
void cage_seed_spot(float *x, float *y) { *x = *y = 0; }
void cage_water_spot(float *x, float *y) { *x = *y = 0; }
void cage_cover_spot(float *x, float *y) { *x = *y = 0; }
void cage_cover_toggle(tank_t *t) { (void)t; }
const sd_item_t *cage_item(int i) { return i >= 0 && i < SD_ITEM_COUNT ? &SD_ITEMS[i] : NULL; }
bool cage_item_hidden(int i) { (void)i; return false; }
int cage_take_sound(int *pitch_q8) { (void)pitch_q8; return -1; }
bool cage_bird_bathing(int i) { (void)i; return false; }
bool cage_ball_rolling(void) { return false; }
bool cage_bird_on_finger(int i) { (void)i; return false; }
bool cage_bird_in_nest(int i) { (void)i; return false; }
int  cage_nest_eggs(void) { return 0; }
const char *const *cage_shape_names(void) { return NULL; }
const char *const *cage_fins_names(void) { return NULL; }
const char *cage_species_name(int shape, int fins) { (void)shape; (void)fins; return ""; }
void cage_nest_site(float *cx, float *cy, float *r) { *cx = *cy = *r = 0; }
const char *cage_bg_name(int bg) { (void)bg; return ""; }
void cage_bg_words(int bg, const char **l1, const char **l2) { (void)bg; *l1 = *l2 = ""; }
void cage_item_icon(uint16_t *fb, int stride, int ox, int oy, int w, int h, int x, int y, int sc, int item, bool lit, const tank_t *t) { (void)fb; (void)stride; (void)ox; (void)oy; (void)w; (void)h; (void)x; (void)y; (void)sc; (void)item; (void)lit; (void)t; }
void cage_bg_icon(uint16_t *fb, int stride, int ox, int oy, int w, int h, int x, int y, int sc, int bg, bool lit) { (void)fb; (void)stride; (void)ox; (void)oy; (void)w; (void)h; (void)x; (void)y; (void)sc; (void)bg; (void)lit; }
int cage_state_size(void) { return 1; }
void cage_state_get(void *buf) { (void)buf; }
bool cage_state_set(const void *buf, int n) { (void)buf; (void)n; return false; }
void cage_set_swing_x(float x) { (void)x; }
void cage_swing_box(float *x0, float *y0, float *x1, float *y1) { *x0 = *y0 = *x1 = *y1 = 0; }
#endif
