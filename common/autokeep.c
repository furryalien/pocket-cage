/* autokeep.c - THE AUTO-KEEPER: see autokeep.h */
#include "autokeep.h"
#include "cage.h"

static float s_look_acc;          /* seconds toward the next look */
static float s_since_meal = AK_FEED_GAP_S;
static int   s_last_min = -1;     /* the minute of day at the last look, -1 = none yet */

void autokeep_reset(void) { s_look_acc = 0; s_since_meal = AK_FEED_GAP_S; s_last_min = -1; }

int autokeep_trim(tank_t *t)
{
    int cut = 0;
    const int beds = tank_veg_beds(t);
    for (int b = 0; b < beds && b < VEG_BEDS_MAX; b++) {
        float x0, x1, top; int n = 0;
        tank_veg_bed(t, b, &x0, &x1, &top, &n);
        for (int i = 0; i < n && i < VEG_FRONDS_MAX; i++) {
            const float cap = tank_veg_cap(b, i);
            if (t->veg_h[b][i] <= AK_TRIM_AT * cap) continue;
            float h = tank_randf(t, AK_CUT_LO * cap, AK_CUT_HI * cap);
            if (h < VEG_NURSERY + 0.01f) h = VEG_NURSERY + 0.01f;   /* a fry is only born in a bed this tall */
            if (h < VEG_NUB) h = VEG_NUB;
            if (h < t->veg_h[b][i]) { t->veg_h[b][i] = h; cut++; }
        }
    }
    if (cut) tank_veg_sync(t);    /* (veg_growth[]: never trims / trim_px - the keeper's counters, the sand dollars') */
    return cut;
}

int autokeep_wipe(tank_t *t)
{
    if (tank_algae_cover(t) <= ALGAE_DIRTY) return 0;
    int n = 0;
    for (int c = 0; c < ALGAE_CELLS; c++)
        if (t->algae[c]) { t->algae[c] = 0; n++; }   /* (as the snail grazes: never cells_cleaned / algae_colonies) */
    return n;
}

int autokeep_feed(tank_t *t)
{
    if (t->autofeed_off || t->night) return 0;
    for (int i = 0; i < MAX_FOOD; i++)
        if (t->food[i].alive) return 0;                 /* there is food in the water: let them find it */
    float hungriest = 0;
    for (int i = 0; i < N_FISH_SLOTS; i++)
        if (tank_swims(t, i) && t->fish[i].hunger > hungriest) hungriest = t->fish[i].hunger;
    if (hungriest < AK_FEED_HUNGER) return 0;
    int before = 0, after = 0;
    for (int i = 0; i < MAX_FOOD; i++) before += t->food[i].alive;
    tank_scatter_food(t, AK_MEAL);                      /* the tank's own pellets (from_player false): no MEAL paid */
    for (int i = 0; i < MAX_FOOD; i++) after += t->food[i].alive;
    return after - before;
}

/* did the clock pass `target` going from `from` to `to` (minutes of day, across midnight too)? */
static bool passed(int from, int to, int target)
{
    if (from == to) return false;
    return from < to ? (target > from && target <= to) : (target > from || target <= to);
}

autokeep_did_t autokeep_tick(tank_t *t, float dt, int minute_of_day, bool busy)
{
    autokeep_did_t did = { 0, 0, 0, 0, 0 };
    s_since_meal += dt;
    if (busy) return did;                               /* (the minute is not taken: a switch time passed under a page still lands) */
    s_look_acc += dt;
    if (s_look_acc < AK_LOOK_S) return did;
    s_look_acc = 0;

    did.trimmed = autokeep_trim(t);
    did.wiped = autokeep_wipe(t);
#ifdef PT_CAGE
    if (cage_on()) did.cage = cage_autokeep(t);           /* pocket-cage: the cup, the dish, the floor - and no pellets from the top */
    else
#endif
    if (s_since_meal >= AK_FEED_GAP_S && (did.fed = autokeep_feed(t)) > 0) s_since_meal = 0;

    if (minute_of_day >= 0) {
        if (s_last_min >= 0) {
            const bool on = passed(s_last_min, minute_of_day, AK_LIGHTS_ON_MIN);
            const bool off = passed(s_last_min, minute_of_day, AK_LIGHTS_OFF_MIN);
            /* both passed (the app away for most of a day): the one passed last stands - the nearer behind `minute_of_day` */
            const int ago_on = (minute_of_day - AK_LIGHTS_ON_MIN + 1440) % 1440;
            const int ago_off = (minute_of_day - AK_LIGHTS_OFF_MIN + 1440) % 1440;
            const bool want_on = on && off ? ago_on < ago_off : on;
            if ((on || off) && want_on == tank_light_off_kept(t)) {
                tank_toggle_light(t);
                did.lights = want_on ? 1 : -1;
            }
        }
        s_last_min = minute_of_day;
    }
    return did;
}
