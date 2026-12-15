/* autokeep.h - THE AUTO-KEEPER (apktank, w3tank): the touch apps keep the tank by themselves.
 *
 * On a phone or a tablet left on a shelf, nobody is there to scissor the grass or sponge the glass. The touch builds
 * (sim/main.c's PT_TOUCH_UI) run autokeep_tick once a frame, and it does the chores a keeper would:
 *
 *   - GRASS: a frond past AK_TRIM_AT of the tallest it can grow (its own ceiling, tank_veg_cap) is cut back to a random
 *     height in AK_CUT_LO .. AK_CUT_HI of that ceiling, never under the nursery height (a fry needs a bed to be born
 *     in): each frond its own height, so the bed comes back ragged, not as a hedge
 *   - GLASS: film on more than ALGAE_DIRTY of the glass (the fry checklist's dirty tank) is wiped clean
 *   - FOOD: a fish past AK_FEED_HUNGER with no food in the water gets a meal (AK_MEAL pellets), at most every
 *     AK_FEED_GAP_S, by day. Settings' AUTO FEED = OFF ("every meal is yours to give") turns this off too
 *   - LIGHTS: on at AK_LIGHTS_ON_MIN, out at AK_LIGHTS_OFF_MIN (local time), as a keeper would at the switch. Only at
 *     those two moments: a double-tap in between still has the light until the next one
 *
 * Like the snail's grazing and the urchin's, none of it is the keeper's work: no sand dollars, no badges, no trims or
 * colonies counted, and the pellets are the tank's own (from_player false). Nothing here runs during the first-run
 * setup, with a tool in the keeper's hand, or while a page has the glass (the caller's `busy`).
 */
#ifndef AUTOKEEP_H
#define AUTOKEEP_H

#include <stdbool.h>
#include "tank.h"

#define AK_LOOK_S          2.0f    /* how often the keeper looks the tank over */
#define AK_TRIM_AT         (2.0f / 3.0f)
#define AK_CUT_LO          0.25f
#define AK_CUT_HI          0.50f
#define AK_FEED_HUNGER     6.0f    /* (the tank's own trickle waits for 7.5, one pellet at a time) */
#define AK_MEAL            3
#define AK_FEED_GAP_S      90.0f
#define AK_LIGHTS_ON_MIN   (7 * 60)        /* 07:00 */
#define AK_LIGHTS_OFF_MIN  (21 * 60 + 30)  /* 21:30 */

typedef struct {
    int trimmed;       /* fronds cut */
    int wiped;         /* algae cells wiped */
    int fed;           /* pellets dropped */
    int lights;        /* +1 turned on, -1 turned off, 0 neither */
    int cage;          /* pocket-cage (PT_CAGE): cage_autokeep's 1 the seed, 2 the water, 4 the floor */
} autokeep_did_t;

/* once a frame. minute_of_day: local time, 0..1439, or -1 if the clock is not known (no lights then).
 * busy: setup, a page or a tool has the glass - nothing is done. Returns what was done this call. */
autokeep_did_t autokeep_tick(tank_t *t, float dt, int minute_of_day, bool busy);

/* the chores on their own, now (the selftest, the director) */
int  autokeep_trim(tank_t *t);
int  autokeep_wipe(tank_t *t);
int  autokeep_feed(tank_t *t);
void autokeep_reset(void);         /* forget the timers (a new tank; the selftest) */

#endif
