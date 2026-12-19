/* cage.h - THE BIRD CAGE (pocket-cage, 2026-12-13; docs/CAGE_PLAN.md phase 1).
 *
 * Under PT_CAGE the tank is drawn and lived in as a bird cage. The tank's own
 * game goes on underneath unchanged - the model's goals, hunger, growth,
 * trust, the saves, the pages - and this layer only decides where each bird
 * is and draws it:
 *
 *  cage_tick   after tank_tick, every frame: each swimming fish is a bird that
 *              acts on its goal (seed cup, water dish, a toy, a friend's perch,
 *              the swing, the top perch to roost), flies there in an arc and
 *              sits. The fish's x / y follow the bird, so a tap, food and a
 *              friend's distance all find it where it is drawn. A bird at the
 *              seed cup drops seed into its own beak: tank.c's eating takes it
 *              as a meal (hunger, growth, the meal counts).
 *  cage_render the whole frame: the wall, the cage, the perches and toys, the
 *              seed, the birds. render_tank hands its frame over when the cage
 *              is on.
 *
 * Off by default: a PT_CAGE build's self-tests draw and run the tank as
 * upstream's (the sim turns the cage on for its window). */
#ifndef POCKET_CAGE_CAGE_H
#define POCKET_CAGE_CAGE_H

#include <stdbool.h>
#include <stdint.h>
#include "tank.h"
#include "progression.h"

void cage_set_on(bool on);
bool cage_on(void);
void cage_tick(struct tank *t, float dt);
void cage_render(const struct tank *t, uint16_t *fb, int stride);

/* THE CHORES (phase 1). The seed cup and the water dish empty as the birds eat and drink, and droppings gather on
 * the floor. tank.c hands its glass touches over first (PT_CAGE): a tap on the cup or the dish fills it (cage_tap,
 * true: the tap was the cage's), a stroke along the floor cleans it (cage_wipe). */
bool  cage_tap(struct tank *t, float x, float y);
void  cage_wipe(struct tank *t, float x, float y);
float cage_seed_level(void);                 /* 0..1 */
float cage_water_level(void);                /* 0..1 */
int   cage_droppings(void);
void  cage_seed_spot(float *x, float *y);    /* (the self-test) a point on the cup, on the dish */
void  cage_water_spot(float *x, float *y);
/* a bird as a picture where render.c draws a fish's (draw_still: the cards, the rows, the setup): into the buffer fb
 * whose (0, 0) is frame pixel (ox, oy), w x h of it, round frame point (x, y), at the picture's size, inside `room` times a
 * grown classic fish's length (render.h's FISH_ROOM_*) */
void  cage_draw_still(uint16_t *fb, int stride, int ox, int oy, int w, int h, float x, float y, float size, const fish_t *f, float room, double clock);

/* THE WORDS: the tank's text said of a cage - FISH a BIRD, FRY a CHICK, TANK the CAGE, SWIM FLY, PELLET SEED, the
 * GLASS the CAGE, FIN WING - whole words, the case kept. render.c's font asks this of every line it draws or measures,
 * so a line's width is always the width of what is drawn. The text itself while the cage is off (the tank's tests) */
const char *cage_words(const char *s);

/* THE MILLET (the grass): the scissors' stroke across a spray (tank_touch_drag, before the drag's own bookkeeping); and
 * spray m's x, top and length (tests) */
void  cage_cut(tank_t *t, float x, float y);
void  cage_millet_spot(const tank_t *t, int m, float *x, float *top, float *len);

/* THE SHOP: the tank's catalogue said of a cage (SD_ITEMS's rows: the sword plant a fourth millet spray, the snail a
 * cuttlebone, the castle a ladder, the coral a rope perch, the reef cluster a bath, the seahorse a hand perch, the volcano a
 * rattle ball). cage_item: the row as the cage says it (SD_ITEMS's own with the cage off; NULL: not sold in the cage),
 * cage_item_hidden: left out of the cage's shop. The backgrounds are the wall's colours. The pictures: a 32 px box at
 * (x, y) times sc, into fb as cage_draw_still's */
const sd_item_t *cage_item(int i);
bool  cage_item_hidden(int i);
const char *cage_bg_name(int bg);
void  cage_bg_words(int bg, const char **l1, const char **l2);
void  cage_item_icon(uint16_t *fb, int stride, int ox, int oy, int w, int h, int x, int y, int sc, int item, bool lit, const tank_t *t);
bool  cage_bird_bathing(int i);              /* (tests) bird i is in the bath */
bool  cage_ball_rolling(void);              /* (tests) the ball is rolling */
bool  cage_bird_on_finger(int i);            /* (tests) bird i stands on the keeper's finger (hand-taming) */
bool  cage_bird_in_nest(int i);              /* (tests) bird i is in the nest box or on its roof */
int   cage_nest_eggs(void);                  /* (tests) eggs on the straw */
/* THE SPECIES: a bird's body gene is its family, its fins gene its kind; the two make one of nine species (inherited
 * as the genes are). The names, while the cage is on (NULL: off, the tank's); a species' name for a shape and fins */
const char *const *cage_shape_names(void);
const char *const *cage_fins_names(void);
const char *cage_species_name(int shape, int fins);
/* THE NEST BOX: where the courting pair dances (tank.c's court_site, in a cage): its middle and reach */
void  cage_nest_site(float *cx, float *cy, float *r);
void  cage_bg_icon(uint16_t *fb, int stride, int ox, int oy, int w, int h, int x, int y, int sc, int bg, bool lit);

/* THE SOUNDS: the next cue the cage asks for (sounds.h's SND_*: a song now and then, wings on take-off, the bell, the
 * bath) and its pitch (256 = as recorded), or -1: none left. The platform plays them; a cage nobody listens to keeps
 * the last few */
int   cage_take_sound(int *pitch_q8);

/* THE AUTO-KEEPER's cage (autokeep.c, the touch apps): the cup filled when nearly empty (not with AUTO FEED off), the
 * dish too, the floor cleaned once AK_CAGE_DIRTY droppings lie there. The keeper's own work it is not: no feeding, no
 * pay. Returns what it did: 1 the seed, 2 the water, 4 the floor */
#define AK_CAGE_LOW   0.15f
#define AK_CAGE_DIRTY 20
int   cage_autokeep(struct tank *t);
/* THE COVER: a cloth over the cage while the light is out, drawn down and lifted over COVER_S */
float cage_cover(void);                      /* 0 off .. 1 down */
void  cage_cover_spot(float *x, float *y);
void  cage_cover_toggle(tank_t *t);         /* the cover down or up, as its tap (a menu's COVER) */   /* the folded cover by day: tap it to cover the cage; tap the cover to lift it */

/* the chores' state, kept beside the save (the sim: cage.dat). get fills buf (cage_state_size bytes); set takes it
 * back (false: not a cage state - left as it was) */
int   cage_state_size(void);
void  cage_state_get(void *buf);
bool  cage_state_set(const void *buf, int n);
/* THE SWING's place (the setup's HANG THE SWING page): its hook to x (kept within its reach of the dome), saved in the state;
 * its box, the wire's top on the dome to below its bar */
void  cage_set_swing_x(float x);
void  cage_swing_box(float *x0, float *y0, float *x1, float *y1);

/* a bird alone at (x, y) (its feet), size s, outlined, no perch, facing +1 right / -1 left; pose 0 sitting, 1 flying wings
 * up, 2 wings down, 3 asleep, 4 pecking (the pictures' sprites: tools/gen_cage_art.py) */
void cage_draw_sprite(uint16_t *fb, int stride, int w, int h, float x, float y, float s, const fish_t *f, int face, int pose);
/* (the self-test) bird i: perched (not in flight), and where its feet are */
bool cage_bird_perched(int i);
void cage_bird_feet(int i, float *x, float *y);
/* (the self-test) the cage's inside: x from x0 to x1, y from top to the floor */
void cage_inside(float *x0, float *x1, float *top, float *floor_y);

#endif
