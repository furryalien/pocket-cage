#define _DEFAULT_SOURCE   /* setenv under -std=c11 (glibc) */
/* selftest_cage.c - --selftest-cage (pocket-cage, 2026-12-13): THE BIRD CAGE (common/cage.c).
 *
 * A cage of four birds, of the three bodies (canary, budgie, lovebird), lives two minutes on the rule
 * brain with the cage on:
 *   - every bird's feet stay inside the cage, every frame;
 *   - the birds sit far more than they fly (most of the samples perched);
 *   - a hungry bird eats: the seed cup's seed is taken as a meal by tank.c (eaten counts go up, hunger down);
 *   - THE CHORES: seed is used, droppings gather; a tap fills the cup (a feeding) and the dish, a stroke along the floor
 *     cleans it, and the chores' state comes back from its bytes (and a damaged one does not);
 *   - THE SOUNDS: songs and take-offs are asked for in two minutes by day;
 *   - HAND-TAMING: under a still finger the trusting bird steps up (not the shy ones) and flies off when it lifts;
 *   - BREEDING: a staged arrival - the pair at the nest box, two eggs, the chick hatched in the box with two parents, fledged;
 *   - THE SPECIES: a family and a kind name the species, the tank's names with the cage off; the nine drawn;
 *   - THE SHOP: the cage's names, no shrimp or crab for sale; with every toy, a bird bathes and the ball rolls;
 *   - THE MILLET: the scissors cut a spray where they cross it (a trim), a bare finger does not;
 *   - THE COVER BY HAND: a tap on the folded cloth covers the cage, a tap on the cover lifts it;
 *   - THE WORDS: the tank's said of a cage (FISH one BIRD or many BIRDS), and left alone with the cage off;
 *   - a frame is drawn (the wall, the cage, the birds), at day and at night.
 * CAGE_SHOT=<prefix>: <prefix>_<s>.ppm at a few moments, and <prefix>_night.ppm. A tank build has no cage: it passes
 * at once. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "tank.h"
#include "render.h"
#include "advisor.h"
#include "progression.h"
#include "cage.h"
#include "setup.h"
#include "passport.h"
#include "sounds.h"
#include "backgrounds.h"

#ifndef PT_CAGE
int selftest_cage(void) { printf("selftest-cage: a tank build, no cage\n"); return 0; }
#else

static uint16_t g_fb[TANK_W * TANK_H];

static void shot(const char *prefix, const char *tag) {
    char path[512]; snprintf(path, sizeof path, "%s_%s.ppm", prefix, tag);
    FILE *f = fopen(path, "wb"); if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", TANK_W, TANK_H);
    for (int i = 0; i < TANK_W * TANK_H; i++) {
        uint16_t p = FB_SWAP16(g_fb[i]);
        unsigned char rgb[3] = { (unsigned char)(((p >> 11) & 31) << 3), (unsigned char)(((p >> 5) & 63) << 2), (unsigned char)((p & 31) << 3) };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    printf("selftest-cage: %s\n", path);
}

/* a brain for the bath's check: bird 0 always wants the water (it goes to the dish or the bath); the rest, the rules */
static goal_t wants_water(const tank_t *t, int i, bool request) {
    goal_t g = advisor_rules(t, i, request);
    if (i == 0) { g.id = GOAL_VISIT_BUBBLES; g.urgency = 3; }
    return g;
}

int selftest_cage(void) {
    int fails = 0;
#define CCHECK(c, ...) do { if (!(c)) { printf("FAIL: selftest-cage: " __VA_ARGS__); printf("\n"); fails++; } } while (0)
    setenv("POCKET_TANK_SAVE", "/tmp/pocket-cage-selftest-cage.sav", 1);
    persist_port_erase();
    static tank_t T;
    progression_reset(&T, 4242); progression_setup_done(&T);
    while (T.n_fish < 4 && tank_add_fish(&T, 0, 1) >= 0) {}
    tank_ensure_ids(&T);
    static const uint32_t BODY[4] = { 0xf2c832, 0x5ab84a, 0x4a9ad8, 0x58c050 }, ACC[4] = { 0xe07838, 0xf0e050, 0xf4f4f4, 0xf07848 }, FIN[4] = { 0xc8a020, 0x2a5a1e, 0x24507a, 0x2a7a3a };
    for (int i = 0; i < T.n_fish; i++) {
        fish_t *f = &T.fish[i];
        f->shape = (uint8_t)(i == 0 ? SHAPE_CLASSIC : i == 3 ? SHAPE_BULBOUS : SHAPE_SLENDER);
        f->pattern = (uint8_t)(i & 1);
        f->color = BODY[i]; f->accent = ACC[i]; f->fin = FIN[i];
        f->stage = STAGE_ADULT; f->size = f->base_size = 1.0f;
        f->hunger = i == 0 ? 8.5f : 3.0f;
    }
    CCHECK(T.n_fish == 4, "4 birds wanted, %d", T.n_fish);
    cage_set_on(true);
    {   /* THE WORDS */
        static const char *const W[][2] = {
            { "ALL FISH MUST HAVE TRUST", "ALL BIRDS MUST HAVE TRUST" }, { "A NEW FRY!", "A NEW CHICK!" }, { "BACK TO TANK", "BACK TO CAGE" },
            { "%d OF %d FISH SO FAR", "%d OF %d BIRDS SO FAR" }, { "HOLD THE OTHER TANK'S ARROW", "HOLD THE OTHER CAGE'S ARROW" },
            { "Pocket Tank, a fish", "Pocket Cage, a bird" }, { "SELFISH FRYING TANKARD", "SELFISH FRYING TANKARD" },
            { "FISH ARE QUIET AT NIGHT", "BIRDS ARE QUIET AT NIGHT" }, { "A PELLET DROPS FOR A HUNGRY FISH", "A SEED DROPS FOR A HUNGRY BIRD" },
            { "DOUBLE-TAP THE GLASS FOR THE LIGHT", "DOUBLE-TAP THE CAGE FOR THE LIGHT" }, { "TWO FRY HAVE MOVED IN", "TWO CHICKS HAVE MOVED IN" }, { "", "" },
        };
        for (unsigned i = 0; i < sizeof W / sizeof *W; i++)
            CCHECK(strcmp(cage_words(W[i][0]), W[i][1]) == 0, "the words: \"%s\" said \"%s\", not \"%s\"", W[i][0], cage_words(W[i][0]), W[i][1]);
        cage_set_on(false);
        CCHECK(strcmp(cage_words("A NEW FRY!"), "A NEW FRY!") == 0, "the words changed with the cage off");
        cage_set_on(true); }
    float x0, x1, top, floor_y; cage_inside(&x0, &x1, &top, &floor_y);
    const char *prefix = getenv("CAGE_SHOT");   /* (not const: the breeding check takes one picture of its nest) */
    int eaten0 = 0; for (int i = 0; i < T.n_fish; i++) eaten0 += T.fish[i].eaten;
    const float hunger0 = T.fish[0].hunger;
    long samples = 0, perched = 0, outside = 0;
    const float dt = 1.0f / 30;
    for (int n = 0; n < 30 * 120; n++) {
        tank_tick(&T, dt, advisor_rules);
        cage_tick(&T, dt);
        for (int i = 0; i < T.n_fish; i++) {
            if (!tank_swims(&T, i)) continue;
            float fx, fy; cage_bird_feet(i, &fx, &fy);
            samples++; perched += cage_bird_perched(i);
            if (fx < x0 - 1 || fx > x1 + 1 || fy < top - 1 || fy > floor_y + 1) { if (outside < 3) printf("selftest-cage: bird %d's feet at %.0f,%.0f, outside\n", i, fx, fy); outside++; }
        }
        if (prefix && (n == 30 * 5 || n == 30 * 20 || n == 30 * 45 || n == 30 * 90)) {
            render_tank(&T, g_fb, TANK_W);
            char tag[16]; snprintf(tag, sizeof tag, "%03d", n / 30); shot(prefix, tag);
        }
    }
    int eaten1 = 0; for (int i = 0; i < T.n_fish; i++) eaten1 += T.fish[i].eaten;
    CCHECK(outside == 0, "%ld bird-frames with the feet outside the cage", outside);
    CCHECK(samples && perched * 10 >= samples * 6, "perched %ld of %ld bird-frames (6 in 10 wanted)", perched, samples);
    CCHECK(eaten1 > eaten0, "no seed eaten in two minutes (eaten %d -> %d, the hungry bird's hunger %.1f -> %.1f)", eaten0, eaten1, hunger0, T.fish[0].hunger);
    /* THE CHORES */
    const float seed_used = cage_seed_level();
    CCHECK(seed_used < 1, "the seed cup is still full after the meals (%.2f)", seed_used);
    const int drops = cage_droppings();
    CCHECK(drops > 0, "no droppings in two minutes of four birds");
    {   unsigned char st[1024]; CCHECK(cage_state_size() <= (int)sizeof st, "the state is %d bytes", cage_state_size());
        cage_state_get(st);
        float sx, sy; cage_seed_spot(&sx, &sy); tank_touch_tap(&T, sx, sy);
        CCHECK(cage_seed_level() == 1, "a tap on the cup left it at %.2f", cage_seed_level());
        CCHECK(T.feed_open, "a refill is not a feeding (feed_open)");
        float wx, wy; cage_water_spot(&wx, &wy); tank_touch_tap(&T, wx, wy);
        CCHECK(cage_water_level() == 1, "a tap on the dish left it at %.2f", cage_water_level());
        for (float x = x0; x <= x1; x += 4) tank_touch_drag(&T, x, floor_y - 3);
        CCHECK(cage_droppings() == 0, "a stroke along the floor left %d of %d droppings", cage_droppings(), drops);
        CCHECK(cage_state_set(st, cage_state_size()), "the state did not load back");
        CCHECK(cage_droppings() == drops && cage_seed_level() == seed_used, "the state came back as %d droppings, seed %.2f (was %d, %.2f)",
               cage_droppings(), cage_seed_level(), drops, seed_used);
        st[0] ^= 0xff; CCHECK(!cage_state_set(st, cage_state_size()), "a damaged state was taken"); st[0] ^= 0xff;
        /* THE SWING's place (the setup's HANG THE SWING): kept within its reach, saved, and a state from before it hangs it mid-cage */
        float bx0, by0, bx1, by1;
        cage_set_swing_x(0); cage_swing_box(&bx0, &by0, &bx1, &by1);
        CCHECK((bx0 + bx1) / 2 > TANK_W * 0.3f && by0 < by1, "the swing hung at %.0f (wanted within reach, past %.0f)", (bx0 + bx1) / 2, TANK_W * 0.3f);
        const float lo = (bx0 + bx1) / 2;
        cage_set_swing_x(TANK_W); cage_swing_box(&bx0, &by0, &bx1, &by1);
        const float hi = (bx0 + bx1) / 2;
        CCHECK(hi < TANK_W * 0.7f && hi > lo + 50, "the swing's reach is %.0f .. %.0f", lo, hi);
        cage_state_get(st); cage_set_swing_x(TANK_W / 2.0f);
        CCHECK(cage_state_set(st, cage_state_size()), "the state with the swing did not load");
        cage_swing_box(&bx0, &by0, &bx1, &by1);
        CCHECK(fabsf((bx0 + bx1) / 2 - hi) < 1, "the swing came back at %.0f, not %.0f", (bx0 + bx1) / 2, hi);
        CCHECK(cage_state_set(st, cage_state_size() - (int)sizeof(float)), "a state from before the swing's place was refused");
        cage_swing_box(&bx0, &by0, &bx1, &by1);
        CCHECK(fabsf((bx0 + bx1) / 2 - TANK_W / 2.0f) < 1, "a state from before the swing's place hung it at %.0f", (bx0 + bx1) / 2); }
    {   /* the setup's page for it: HANG THE SWING (the tank's PLACE THE BUBBLES), a press and a drag below the buttons */
        setup_begin(&T);
        for (int n = 0; n < 20 && setup_page() != SETUP_PG_BUBBLES; n++) setup_activate(&T, SETUP_HIT_NEXT);
        CCHECK(setup_page() == SETUP_PG_BUBBLES, "NEXT did not reach the swing's page (%d)", setup_page());
        const float bub = T.bubble_x, ty = TANK_H * 0.6f;
        setup_touch(&T, TANK_W * 0.36f, ty, true); setup_touch(&T, TANK_W * 0.40f, ty, true);
        float sx0, sy0, sx1, sy1; cage_swing_box(&sx0, &sy0, &sx1, &sy1);
        CCHECK(fabsf((sx0 + sx1) / 2 - TANK_W * 0.40f) < 2, "the drag hung the swing at %.0f, not %.0f", (sx0 + sx1) / 2, TANK_W * 0.40f);
        CCHECK(T.bubble_x == bub, "the swing's page moved the bubble column");
        render_tank(&T, g_fb, TANK_W); render_setup(&T, g_fb, TANK_W, 1.0f);
        if (prefix) shot(prefix, "hang");
        setup_touch(&T, TANK_W * 0.40f, ty, false);
        setup_cancel(&T); cage_set_swing_x(TANK_W / 2.0f); }
    {   /* THE AUTO-KEEPER's cage: a low cup and dish filled, a dirty floor cleaned - never a feeding */
        cage_wipe(&T, 0, 0);                                         /* (nothing: not on the floor) */
        unsigned char st[1024]; cage_state_get(st);
        for (int n = 0; n < 30 * 1200 && cage_droppings() < AK_CAGE_DIRTY; n++) cage_tick(&T, dt);   /* (the cage alone: the birds sit and drop) */
        T.feed_open = false;
        const int dirty = cage_droppings();
        CCHECK(dirty >= AK_CAGE_DIRTY, "only %d droppings in 20 minutes", dirty);
        int did = cage_autokeep(&T);
        CCHECK(did & 4, "the auto-keeper left %d droppings", dirty);
        CCHECK(cage_droppings() == 0, "%d droppings after the auto-keeper", cage_droppings());
        CCHECK(!(did & 1), "the auto-keeper filled a cup at %.2f", cage_seed_level());   /* (not low: left alone) */
        CCHECK(!T.feed_open, "the auto-keeper's fill was a feeding");
        printf("selftest-cage: the auto-keeper: %d droppings -> %d (did %d)\n", dirty, cage_droppings(), did);
        CCHECK(cage_state_set(st, cage_state_size()), "the state did not load back (2)"); }
    render_tank(&T, g_fb, TANK_W);
    if (prefix) shot(prefix, "chores");
    {   int diff = 0; for (int i = 1; i < TANK_W * TANK_H; i++) diff += g_fb[i] != g_fb[0];
        CCHECK(diff > TANK_W * TANK_H / 4, "the frame is nearly one colour (%d px differ)", diff); }
    {   /* THE SOUNDS: in two minutes of a cage by day, songs and wings are asked for */
        int songs = 0, flaps = 0, pq8, c;
        while (cage_take_sound(&pq8) >= 0) {}
        for (int n = 0; n < 30 * 120; n++) {
            tank_tick(&T, dt, advisor_rules); cage_tick(&T, dt);
            while ((c = cage_take_sound(&pq8)) >= 0) { songs += c == SND_SONG; flaps += c == SND_FLAP; }
        }
        CCHECK(songs > 0 && flaps > 0, "two minutes asked for %d songs and %d flaps", songs, flaps);
        printf("selftest-cage: the sounds: %d songs, %d take-offs in two minutes\n", songs, flaps); }
    {   /* HAND-TAMING: a finger held still; the trusting bird steps up, the shy one does not; lifted, it flies off */
        for (int i = 0; i < N_FISH_SLOTS; i++) if (tank_swims(&T, i)) { T.fish[i].trust = 2; T.fish[i].hunger = fminf(T.fish[i].hunger, 4); }
        T.fish[1].trust = 9;
        float x0, x1, top, floor_y2; cage_inside(&x0, &x1, &top, &floor_y2);
        const float hx = (x0 + x1) * 0.5f, hy = top + (floor_y2 - top) * 0.62f;
        int up = -1;
        for (int n = 0; n < 30 * 12 && up < 0; n++) {
            tank_touch_hold(&T, hx, hy); tank_tick(&T, dt, advisor_rules); cage_tick(&T, dt);
            for (int i = 0; i < N_FISH_SLOTS; i++) if (cage_bird_on_finger(i)) up = i;
        }
        CCHECK(up == 1, "on the finger: bird %d (the trusting one is 1)", up);
        if (up >= 0) CCHECK(fabsf(T.fish[up].x - hx) < 20, "the bird on the finger is %.0f px from it", fabsf(T.fish[up].x - hx));
        render_tank(&T, g_fb, TANK_W);
        if (prefix) shot(prefix, "finger");
        for (int n = 0; n < 30 * 3; n++) { tank_tick(&T, dt, advisor_rules); cage_tick(&T, dt); }
        CCHECK(!cage_bird_on_finger(1), "the finger lifted and the bird stayed on it");
        printf("selftest-cage: hand-taming: bird %d stepped up, flew off when the finger lifted\n", up); }
    {   /* BREEDING: a staged arrival; the pair sits together, goes to the nest box (one in, one on the roof), eggs
         * appear on the straw, and the chick hatches in the box with both parents' uids */
        tank_veg_set(&T, 0, 0.05f); tank_veg_set(&T, 1, 0.05f);           /* (millet trimmed short: the nest box is the nursery) */
        for (int i = 0; i < T.n_fish; i++) { progression_set_age(&T, i, STAGE_ADULT_AGE + 900.0f + i * 50); T.fish[i].trust = 9.5f; T.fish[i].hunger = 2; }
        T.player_feedings = 200; T.hold_approaches = 5; T.night = false;
        progression_stage_arrival(&T);
        const int n0 = T.n_fish;
        int eggs = 0, nested = 0, chick = -1; bool spawned = false;
        for (int n = 0; n < 30 * 180 && chick < 0; n++) {
            for (int i = 0; i < T.n_fish; i++) { T.fish[i].trust = fmaxf(T.fish[i].trust, 9.5f); T.fish[i].hunger = fminf(T.fish[i].hunger, 2); }
            T.night = false;
            tank_tick(&T, dt, advisor_rules); progression_tick(&T, dt); cage_tick(&T, dt);
            while (progression_newborn() >= 0) progression_newborn_done(&T);
            spawned |= T.spawning;
            if (T.spawning && T.court_a >= 0 && T.court_b >= 0 && cage_bird_in_nest(T.court_a) && cage_bird_in_nest(T.court_b)) nested = 1;
            if (cage_nest_eggs() > eggs) eggs = cage_nest_eggs();
            if (eggs == 2 && prefix && T.spawning) { render_tank(&T, g_fb, TANK_W); shot(prefix, "nest"); prefix = NULL; }
            if (T.n_fish > n0) chick = n0;
        }
        prefix = getenv("CAGE_SHOT");
        CCHECK(spawned, "no spawning in three minutes (courting %d, pair %d + %d)", T.courting, T.court_a, T.court_b);
        CCHECK(nested, "the pair never sat in the nest box together");
        CCHECK(eggs == 2, "%d eggs on the straw, want 2", eggs);
        CCHECK(chick >= 0, "no chick in three minutes");
        if (chick >= 0) {
            for (int n = 0; n < 15; n++) { tank_tick(&T, dt, advisor_rules); progression_tick(&T, dt); cage_tick(&T, dt); }
            CCHECK(cage_bird_in_nest(chick), "the chick did not hatch in the nest box");
            CCHECK(T.fish[chick].parent_uid[0] && T.fish[chick].parent_uid[1], "the chick has %08x + %08x for parents", (unsigned)T.fish[chick].parent_uid[0], (unsigned)T.fish[chick].parent_uid[1]);
            render_tank(&T, g_fb, TANK_W);
            if (prefix) shot(prefix, "chick");
            for (int n = 0; n < 30 * 90; n++) { tank_tick(&T, dt, advisor_rules); cage_tick(&T, dt); }
            CCHECK(!cage_bird_in_nest(chick), "the chick never fledged");
        }
        printf("selftest-cage: breeding: %d eggs, a chick (bird %d) in the nest, fledged\n", eggs, chick); }
    {   /* THE SPECIES: the names (a family alone, a kind alone, the two together say the species) and the nine drawn */
        char form[64];
        snprintf(form, sizeof form, "%s %s", SHAPE_NAMES[SHAPE_CLASSIC], FINS_NAMES[FINS_VEIL]);
        CCHECK(strcmp(cage_words(form), "GLOSTER") == 0, "the species: \"%s\" said \"%s\", not GLOSTER", form, cage_words(form));
        snprintf(form, sizeof form, "%s  %s  %s", SHAPE_NAMES[SHAPE_BULBOUS], FINS_NAMES[FINS_SAIL], PATTERN_NAMES[0]);
        CCHECK(strcmp(cage_words(form), "CONURE  BARS") == 0, "the species: \"%s\" said \"%s\", not CONURE  BARS", form, cage_words(form));
        CCHECK(strcmp(SHAPE_NAMES[SHAPE_SLENDER], "PARAKEET") == 0 && strcmp(FINS_NAMES[FINS_CLASSIC], "PLAIN") == 0, "the names: %s, %s", SHAPE_NAMES[SHAPE_SLENDER], FINS_NAMES[FINS_CLASSIC]);
        CCHECK(strcmp(cage_species_name(SHAPE_SLENDER, FINS_VEIL), "COCKATIEL") == 0, "slender + veil is %s", cage_species_name(SHAPE_SLENDER, FINS_VEIL));
        /* THE PHRASES (2026-12-15): the sea said of a cage, the longest first, whole words, the case kept */
        static const char *const PH[][2] = {
            { "NOT ENOUGH SAND DOLLARS", "NOT ENOUGH FEATHERS" }, { "FOUND A SAND DOLLAR!", "FOUND A FEATHER!" },
            { "DOWN IN THE GRASS.", "IN THE NEST BOX." }, { "RESTING ON THE SAND", "RESTING ON THE FLOOR" },
            { "BEHIND THE REEF CLUSTER", "BEHIND THE BIRD BATH" }, { "HIDING IN THE CASTLE", "HIDING BY THE LADDER" },
            { "THE TANKS DRIFTED", "THE CAGES MOVED APART" }, { "Sand dollars", "Feathers" }, { "sand dollars", "feathers" }, { "SANDY", "SANDY" },
            { "THE SCHOOL IS FULL", "THE CAGE IS FULL" }, { "SOMETHING NEW: GILL PLUMES", "SOMETHING NEW: CHEEK PLUMES" },
            { "KELP FOREST", "SKY" }, { "LAGOON", "LAVENDER" }, { "REEF", "SUNSET" }, { "POCKETANK.COM/HELP", "POCKET-CAGE'S GITHUB" },
        };
        for (unsigned k = 0; k < sizeof PH / sizeof *PH; k++)
            CCHECK(strcmp(cage_words(PH[k][0]), PH[k][1]) == 0, "\"%s\" said \"%s\", not \"%s\"", PH[k][0], cage_words(PH[k][0]), PH[k][1]);
        {   const char *const *el = progression_sd_earn_lines(); int n = 0;
            for (; el[n]; n++) CCHECK(!strstr(el[n], "ALGAE") && !strstr(el[n], "SEAHORSE") && !strstr(el[n], "CRAB") && !strstr(el[n], "FISH"),
                                      "the cage's HOW TO EARN says \"%s\"", el[n]);
            CCHECK(n == 5, "the cage's HOW TO EARN has %d lines, not 5", n); }
        {   char home[40]; passport_home_waters(0x1234567u, home, sizeof home);
            CCHECK(!strstr(home, "REEF") && !strstr(home, "BAY") && !strstr(home, "SEA"), "a bird's home is %s", home); }
        cage_set_on(false);
        CCHECK(strcmp(cage_words("NOT ENOUGH SAND DOLLARS"), "NOT ENOUGH SAND DOLLARS") == 0, "the cage off, the tank's money is %s", cage_words("NOT ENOUGH SAND DOLLARS"));
        CCHECK(strcmp(SHAPE_NAMES[SHAPE_SLENDER], "SLENDER") == 0, "the cage off, a slender body is called %s", SHAPE_NAMES[SHAPE_SLENDER]);
        cage_set_on(true);
        if (prefix) {
            for (int i = 0; i < TANK_W * TANK_H; i++) g_fb[i] = 0xdefb;
            static const uint32_t SB[9] = { 0xf2c832, 0xe8b830, 0x58b048, 0x5ab84a, 0xa8a8a8, 0x6ac85a, 0x58c050, 0xf4f4f0, 0xf0b828 },
                                  SA[9] = { 0xe07838, 0xf0e050, 0xd83828, 0xf0e050, 0xf0d848, 0x70c868, 0xf07848, 0xf8e8a0, 0xf07030 },
                                  SF[9] = { 0xc8a020, 0xa88820, 0x3a8a3a, 0x2a5a1e, 0x787878, 0x3a7a2a, 0x2a7a3a, 0xe0e0d8, 0x3a8a3a };
            for (int k = 0; k < 9; k++) {
                fish_t g; memset(&g, 0, sizeof g);
                g.shape = (uint8_t)(k / 3); g.fins = (uint8_t)(k % 3); g.stage = STAGE_ADULT; g.size = g.base_size = 1;
                g.color = SB[k]; g.accent = SA[k]; g.fin = SF[k]; g.pattern = (uint8_t)(k == 3);
                const float cw = TANK_W / 3.0f, ch = TANK_H / 3.0f;
                cage_draw_still(g_fb, TANK_W, 0, 0, TANK_W, TANK_H, cw * (k % 3 + 0.5f), ch * (k / 3 + 0.5f), 2.2f, &g, 0, 0);
                const char *nm = cage_species_name(g.shape, g.fins);
                render_text(g_fb, TANK_W, (int)(cw * (k % 3 + 0.5f)) - (int)strlen(nm) * 3 - PAGE_X, (int)(ch * (k / 3 + 0.5f) + 34) - PAGE_Y, 1, 0x203040, nm);   /* (page coordinates) */
            }
            shot(prefix, "species");
            /* the launcher icon's picture (tools/make_cage_icon.sh crops it): a budgie on its perch before the bars */
            for (int i = 0; i < TANK_W * TANK_H; i++) g_fb[i] = 0xeed7;                       /* the cage's cream */
            for (int y = 0; y < TANK_H; y++)
                for (int x = 7; x < TANK_W; x += 26) { g_fb[y * TANK_W + x] = 0xbc89; g_fb[y * TANK_W + x + 1] = 0xbc89; }   /* gold bars */
            {   fish_t g; memset(&g, 0, sizeof g);
                g.shape = 1; g.fins = 0; g.stage = STAGE_ADULT; g.size = g.base_size = 1;
                g.color = SB[3]; g.accent = SA[3]; g.fin = SF[3]; g.pattern = 1;
                cage_draw_still(g_fb, TANK_W, 0, 0, TANK_W, TANK_H, TANK_W / 2.0f, TANK_H / 2.0f, 4.0f, &g, 0, 0); }
            shot(prefix, "icon");
            /* THE SPRITES (tools/gen_cage_art.py cuts the pictures' birds from them): on magenta, a 64 px cell each - rows:
               the budgie, the canary, the lovebird, the cockatiel; columns: the five poses facing right, then sitting facing
               left; one shot a size (sprites_42 ... sprites_100: s 0.42 ... 1.0), the feet at (36, 44) in the cell */
            static const int SPK[4] = { 3, 0, 6, 4 };
            static const float SPS[4] = { 0.42f, 0.62f, 0.8f, 1.0f };
            for (int z = 0; z < 4; z++) {
                for (int i = 0; i < TANK_W * TANK_H; i++) g_fb[i] = 0xf81f;
                for (int r = 0; r < 4; r++)
                    for (int col = 0; col < 6; col++) {
                        fish_t g; memset(&g, 0, sizeof g);
                        const int k = SPK[r];
                        g.shape = (uint8_t)(k / 3); g.fins = (uint8_t)(k % 3); g.stage = STAGE_ADULT; g.size = g.base_size = 1;
                        g.color = SB[k]; g.accent = SA[k]; g.fin = SF[k]; g.pattern = (uint8_t)(k == 3);
                        const int pose = col < 5 ? col : 0, face = col < 5 ? 1 : -1;
                        cage_draw_sprite(g_fb, TANK_W, TANK_W, TANK_H, 64 * col + 36.0f, 64 * r + 44.0f, SPS[z], &g, face, pose);
                    }
                char tag[16]; snprintf(tag, sizeof tag, "sprites_%d", (int)lroundf(SPS[z] * 100));
                shot(prefix, tag);
            }
        }
        printf("selftest-cage: the species: nine, named (GLOSTER, CONURE, COCKATIEL ...)\n"); }
    {   /* THE SHOP: the cage's catalogue - its names, nothing hidden for sale, the toys drawn; the bath and the ball used */
        int area, page, row;
        CCHECK(strcmp(cage_item(2)->name, "LADDER") == 0 && cage_item(5) == NULL, "the castle is %s, the shrimp %s", cage_item(2)->name, cage_item(5) ? "sold" : "not sold");
        CCHECK(!render_shop_find(&T, 5, &area, &page, &row) && !render_shop_find(&T, 10, &area, &page, &row), "the shop lists a shrimp or a crab");
        CCHECK(render_shop_find(&T, 9, &area, &page, &row) && render_shop_find(&T, 4, &area, &page, &row), "the shop has no ball or no bath");
        const uint32_t keep = T.sd_unlocks;
        for (int i = 0; i < SD_ITEM_COUNT; i++) if (cage_item(i)) T.sd_unlocks |= SD_ITEMS[i].bit;
        tank_veg_set(&T, 3, 0.5f);
        int bathed = 0, rolled = 0;
        for (int n = 0; n < 30 * 600 && !(bathed && rolled); n++) {
            const float ball0 = 0; (void)ball0;
            tank_tick(&T, dt, wants_water); cage_tick(&T, dt);                    /* (bird 0 wants the water; the rest, the rules) */
            for (int i = 0; i < N_FISH_SLOTS; i++) if (tank_swims(&T, i)) { bathed |= cage_bird_bathing(i); }
            rolled |= cage_ball_rolling();
        }
        CCHECK(bathed, "a bird that wants the water never bathed in ten minutes with a bath");
        CCHECK(rolled, "the ball never rolled in ten minutes");
        render_tank(&T, g_fb, TANK_W);
        if (prefix) shot(prefix, "toys");
        {   int fx, fy; render_shop_foot_box(SHF_BG, &fx, &fy);                /* THE WALLS: the backgrounds' page, then a wall in use */
            render_shop(&T, g_fb, TANK_W); render_shop_tap(&T, PAGE_X + fx + 10, PAGE_Y + fy + 10); render_shop(&T, g_fb, TANK_W);
            if (prefix) shot(prefix, "walls");
            render_shop_leave();
            CCHECK(strcmp(bg_name(2), "SKY") == 0, "background 2 is %s in the cage", bg_name(2));
            T.bg_now = 2; render_tank(&T, g_fb, TANK_W);
            if (prefix) shot(prefix, "sky");
            T.bg_now = 0; }
        T.sd_unlocks = keep; }
    {   /* THE MILLET: the scissors' sideways stroke across a spray cuts it at that height, a trim; a bare finger does not */
        tank_veg_set(&T, 0, 0.6f);
        float mx, mtop, mlen; cage_millet_spot(&T, 0, &mx, &mtop, &mlen);
        const float cut_y = mtop + mlen * 0.5f; const int trims0 = T.trims;
        T.drag_active = T.drag_has_prev = false; for (float x = mx - 30; x <= mx + 12; x += 3) tank_touch_drag(&T, x, cut_y);
        T.drag_active = T.drag_has_prev = false;                                 /* (the finger lifted) */
        CCHECK(T.veg_growth[0] > 0.59f, "a bare finger cut the millet to %.2f", T.veg_growth[0]);
        tank_set_tool(&T, TOOL_SCISSORS);
        for (float x = mx - 30; x <= mx + 12; x += 3) tank_touch_drag(&T, x, cut_y);
        T.drag_active = T.drag_has_prev = false; tank_set_tool(&T, TOOL_HAND);
        float mx2, mtop2, mlen2; cage_millet_spot(&T, 0, &mx2, &mtop2, &mlen2);
        CCHECK(T.veg_growth[0] < 0.4f && fabsf(mtop2 + mlen2 - cut_y) < 4, "the scissors left the spray at %.2f (its tip %.0f, the cut at %.0f)",
               T.veg_growth[0], mtop2 + mlen2, cut_y);
        CCHECK(T.trims == trims0 + 1, "the cut counted %d trims", T.trims - trims0);
        printf("selftest-cage: the millet: cut from 0.60 to %.2f\n", T.veg_growth[0]); }
    {   /* THE COVER BY HAND: a tap on the folded cloth puts the light out; a tap on the cover brings it back */
        float rx, ry; cage_cover_spot(&rx, &ry);
        const bool was_dark = tank_light_off_kept(&T);
        CCHECK(!was_dark, "the light is out before the cover's test");
        tank_touch_tap(&T, rx, ry);
        CCHECK(tank_light_off_kept(&T), "a tap on the folded cover left the light on");
        for (int n = 0; n < 30 * 3; n++) { tank_tick(&T, dt, advisor_rules); cage_tick(&T, dt); }
        CCHECK(cage_cover() == 1 && T.night, "the cover is at %.2f (night %d) after its tap", cage_cover(), T.night);
        float sx, sy; cage_seed_spot(&sx, &sy); tank_touch_tap(&T, sx, sy);
        CCHECK(!tank_light_off_kept(&T), "a tap on the cover left it down");
        for (int n = 0; n < 30 * 3; n++) { tank_tick(&T, dt, advisor_rules); cage_tick(&T, dt); }
        CCHECK(cage_cover() == 0 && !T.night, "the cover is at %.2f (night %d) after it was lifted", cage_cover(), T.night); }
    T.night = true;
    for (int n = 0; n < 15; n++) cage_tick(&T, dt);
    CCHECK(cage_cover() > 0 && cage_cover() < 1, "the cover is not on its way down half a second in (%.2f)", cage_cover());
    render_tank(&T, g_fb, TANK_W);
    if (prefix) shot(prefix, "covering");
    for (int n = 0; n < 30 * 3; n++) cage_tick(&T, dt);
    CCHECK(cage_cover() == 1, "the cover is not down at night (%.2f)", cage_cover());
    render_tank(&T, g_fb, TANK_W);
    if (prefix) shot(prefix, "night");
    T.night = false;
    for (int n = 0; n < 30 * 3; n++) cage_tick(&T, dt);
    CCHECK(cage_cover() == 0, "the cover is still on by day (%.2f)", cage_cover());
    cage_set_on(false);
    printf("selftest-cage: %s (feet inside always, perched %ld%%, meals %d -> %d, hunger of the hungry one %.1f -> %.1f; seed left %.2f, %d droppings, "
           "the cup, the dish and the floor's stroke, the state's round trip)\n",
           fails ? "FAIL" : "PASS", samples ? perched * 100 / samples : 0, eaten0, eaten1, hunger0, T.fish[0].hunger, seed_used, drops);
    return fails ? 1 : 0;
}
#endif
