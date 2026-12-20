# pocket-cage: the plan

pocket-cage is pocket-tank turned into a **bird cage**, drawn **portrait** (tall)
on full-screen tablets, phones and Linux devices. The same 14M model makes the
birds' decisions; the reflex layer, the art and the chores change from water to
air.

The repo was copied from
[furryalien/pocket-tank](https://github.com/furryalien/pocket-tank) with its full
history (`upstream` remote), so fixes there can still be merged here. It keeps
pocket-tank's [PolyForm Noncommercial](../LICENSE) license.

## Decisions so far (2026-12-13)

| | |
|---|---|
| Repo | `furryalien/pocket-cage`, public, pocket-tank's history, `upstream` = pocket-tank |
| Targets | Linux desktop sim, the W3-810 Linux tablet, Android phones/tablets, and the ESP32 boards later |
| Orientation | Portrait. On landscape screens (the W3-810, a PC monitor) **the app turns its own picture 90°** and maps touch to match; the OS is not rotated |
| Brain | **Remap now, retrain later**: the shipped fish model, its goals read as bird actions; a bird model is phase 4 |
| Birds | **Mixed species**, chosen and bred like the fish's varieties |
| Movement | **Perch, hop and short flights**: sit on perches, hop along them and the floor, climb the bars, fly perch to perch |
| Chores | Clean the cage floor, refill water and seed, cover the cage at night, trim a hanging plant (millet spray) |
| Shop | Toys, treats and baths, cage companions (no cage styles for now) |
| Carried over | Breeding and genetics, birdsong, cage-to-cage visits, trust and hand-taming |

## Ground rules

- **Keep the C identifiers.** `tank_t`, `tank.c`, `TANK_W` and friends stay named
  as they are, at least through phase 2, so merges from pocket-tank stay
  possible. Only what a keeper sees, and what would collide with an installed
  pocket-tank, gets renamed.
- **One source of truth**, as upstream: `common/` is compiled unchanged into the
  sim, the tablet, Android and the firmware.
- **The model owns its decisions**, as upstream: no heuristics second-guessing a goal.
- New code is behind a `PT_CAGE` build switch at first, so the tank keeps
  building and its self-tests keep passing while the cage grows.

## What collides with pocket-tank (phase 0, before anything else)

So a pocket-tank and a pocket-cage can live on the same machine:

- save directory `~/.cache/pocket-tank/` → `~/.cache/pocket-cage/`
- binary names (`fishsim`, `fishsim-w3tank`, `/opt/pocket-tank`) → `cagesim`,
  `cagesim-w3`, `/opt/pocket-cage`
- the Android application id and app name (`PocketTankActivity`)
- window title, README, icons
- **the firmware's OTA channel and signing key**: a cage must never pull a tank
  release from pocketank.com. OTA is switched off until the cage has its own channel
- the radio link's identity, so a cage and a tank don't try to swap fish and birds

## The goal remap (the fish model, read as a bird)

The model's output stays `<goal> urgency <0-9>`; the reflex layer resolves the
target. The state line it is given keeps its tokens, with the cage's things
standing in for the tank's (the encoder reports a bath as `bubble`, a toy or
favourite perch as `reef`, the bars as `wall`).

| Model goal | Bird action |
|---|---|
| `seek_food` | go to the seed cup, a treat or the millet spray |
| `follow_friend` | fly to a friend's perch and sit beside it (allopreening at high trust) |
| `inspect_reef` | visit a toy or perch: the mirror, the bell, the ladder |
| `visit_bubbles` | the water dish or the bath: drink, splash |
| `explore` | hop and climb the bars, try a new perch |
| `rest` | roost on the highest perch, fluff up, head tucked at night |
| `dart_play` | the swing, flutter between perches, a quick song |
| `flee_shadow` | (never emitted, as upstream) |

Hunger, energy, stress, curiosity, boredom, the traits and trust carry over as
they are.

## Portrait sizes

The world is built tall; the scaler fills the screen (or the 90° turn does, on a
landscape panel).

| Target | Screen | Cage world (to confirm against `RENDER_TILE`) |
|---|---|---|
| W3-810 | 1280 × 800 landscape, shown turned | ~720 × 1152, scaled 1.11× to 800 × 1280 |
| Linux desktop | a window | the W3-810 world, in a tall window |
| Android | e.g. 1080 × 2220 portrait | ~720 × 1472, height set by a new `-PptTankH` (the tall twin of `-PptTankW`) |
| ESP32 1.8 | 368 × 448 glass | its native portrait way up |
| ESP32 watch | 410 × 502 | already portrait (`TANK_WATCH`) |
| square / round | 480 × 480 / 466 | unchanged shape |

Width is a multiple of 32 upstream (`RENDER_TILE`); whether that rule lands on
the width or the height of a tall world is the first thing to check in phase 1.

The 90° turn: the sim renders the upright portrait picture to a texture and draws
it rotated (`SDL_RenderTextureRotated`); touch goes back through
`tank_quarter_from_upright` / `tank_quarter_to_upright`, which the desk tanks
already use. A `--turn 0|1|3` flag picks the turn, `0` for a screen that is
already tall.

## Phases

### Phase 0: make it its own app

Everything in "What collides with pocket-tank" above, a `PT_CAGE` switch in
`sim/Makefile`, a new README front page. The tank still builds and `make check`
still passes.

Done on `cage/phase-0`:

- `common/version.h`: `PT_APP_DIR` / `PT_APP_NAME` ("pocket-cage"), and the
  firmware board marker `PCBOARD` (pocket-tank's is `PTBOARD`; `tools/pt_boards.py`
  reads it back)
- the saves, Wi-Fi file, board code and `device.cfg` under `~/.cache/pocket-cage/`
  (the sim, the tablet, Android)
- Android: application id `org.pocketcage.sim`, label "Pocket Cage", the log
  `pocket-cage.log`
- firmware: the OTA manifest from pocket-cage's own releases, no Hatchery Crew
  check, the setup page's link to this repo
- the radio link's magic `CG` (pocket-tank's `LK`), its self-test with it
- `make CAGE=1` → `-DPT_CAGE`, `./cagesim*`, `build*-cage/`; the window title

Left alone on purpose (merge-friendly, or for a later phase):

- the C names, the `POCKET_TANK_*` environment variables, the self-tests'
  `/tmp/pocket-tank-*` files, the Java package and `PocketTankActivity`
- the board-facing "POCKETANK.COM" help and reinstall captions
  (`render.c`, `render_big.c`, `update.c`): phase 3, when the cage has its own
  installer and help page
- the GitHub workflows: their release and installer jobs only run in
  `mediacutlet/pocket-tank`, so they are already off here

### Phase 1: a portrait cage in the sim and on the W3-810

- the tall world and the 90° turn, touch mapped through it
- the cage: bars, a floor tray, three or four perches at fixed heights, the seed
  cup and the water dish
- **two species** to start (e.g. budgie and canary), in pixel art, with their
  colour genetics mapped from the fish's
- bird motion: perched, hopping, climbing, short flights; landing on a perch
  replaces swimming to a depth (`swim-depth.md`'s layering becomes perch layers)
- the goal remap above
- chores: refill seed and water (replaces feeding flakes), clean the floor tray
  (replaces wiping algae, with droppings and husks building up)
- the self-tests adapted: `--selftest-llm`, `--selftest-touch`, `--selftest-home`
- `make W3TANK=1` → the cage on the tablet, with its launcher

Done on `cage/phase-1` (2026-12-13):

- `common/cage.c`: the cage drawn whole (a plain wall, a domed brass cage, four
  perches, the swing, the seed cup, the water dish, the mirror, the bell) and
  the birds: each fish is a bird that acts on its goal (the remap above), flies
  there in an arc, sits, hops along, clings to the bars, sleeps fluffed at
  night. The fish's x / y follow the bird, so taps, food and the friend
  distances find it where it is drawn. Species from the body shape (CLASSIC a
  canary / finch, SLENDER a budgie, BULBOUS a lovebird), colours from the
  fish's inherited ones.
- the tall world: `make CAGE=1 TALL=1` (`./cagesim-tall`) and the tablet's
  `make CAGE=1 W3TANK=1` build the watch's portrait world 410 x 656
  (`CAGE_H=` another height). The watch's pages already fit a narrow glass.
- THE TURN: a tall glass full screen on a landscape screen is drawn turned a
  quarter clockwise and the touches turned back (`--turn 0|1|3`).
- chores: the seed cup (50 pecks a fill; tap to fill - a feeding, its first
  pecks meals from you), the water dish (tap to fill; dry worries the birds),
  droppings (a stroke along the floor cleans them; many unsettle the birds).
  Kept in `cage.dat` beside the save.
- `--selftest-cage`; `CAGE_SHOT=<prefix>` writes pictures.

Then, finishing phase 1:

- THE COVER: a plum cloth comes down over the cage when the light goes out and
  lifts when it comes on.
- the auto-keeper (the touch apps): fills the cup and the dish when they run
  low (the cup not with AUTO FEED off) and cleans a floor with 20 droppings;
  no pellets from the top in the cage.
- birds in the pictures: the keeper's rows, the cards, the notices, the setup's
  body and colour pages draw the bird (`cage_draw_still`, from `draw_still`).
- THE WORDS: every line the font draws or measures goes through
  `cage_words`: FISH a BIRD (or BIRDS, after ALL, TWO, a number, before ARE),
  FRY a CHICK, TANK the CAGE, SWIM FLY, PELLET SEED, GLASS the CAGE, FIN WING.
  Measured as drawn, so centred lines stay centred. The setup dims the cage
  behind it (its light words were made for dark water).
- `w3tank/install-cage.sh`: `/opt/pocket-cage` and a Pocket Cage menu entry,
  beside any pocket-tank.

Left for later phases: the shop's goods (still the tank's plants and castles:
phase 2), words the swap does not reach (water themes, grass), and the snail,
shrimp and crab, which still walk the cage's floor unseen.

### Phase 2: Android, the night, the shop, the song

- apktank in portrait (activity locked to portrait, the tall world)
- cover the cage at night (replaces lights on/out; the auto-keeper covers it
  at 21:30 and uncovers it at 07:00)
- the millet spray that grows and gets pecked: trim it (replaces grass)
- the shop: toys (swing, mirror, bell, ladder, rope perch, ball), treats and baths
  (millet, cuttlebone, fruit, a bath)
- birdsong: a new sound bank (chirps, songs, wing flaps, the bell)
- trust and hand-taming: a trusted bird steps up onto the finger
- breeding: a nest box, eggs, chicks inheriting from both parents
- more species

Done on `cage/phase-2` (2026-12-14):

- **Android in portrait**: apktank builds the cage by default (`PT_CAGE`, the
  tall world, 880 rows: a 20:9 phone fills its height; `-PptCageH=` another),
  the activity and SDL locked to portrait. `-PptTank=1` builds the landscape
  tank as before. The menu is the cage's: Seed, Water, Cover, Keeper, Shop,
  Scissors, Help.
- **the cover by hand**: a tap on the rolled cloth on the dome draws it down
  (the light out); a tap on the covered cage lifts it. It flips the light as
  the double tap does, so MANUAL, AUTO and the auto-keeper's times all work.
  "LIGHTS OUT" says GOODNIGHT.
- **the millet**: the tank's grass beds are four millet sprays (two on the
  bars, two from the dome). Birds clinging by one peck it shorter and eat; the
  scissors trim it (a sideways stroke).
- **the shop**: the tank's items said of a cage (millet spray, cuttlebone,
  ladder, rope perch, bird bath, hand perch, rattle ball; the sea things
  hidden) and eleven wall colours for the backgrounds. Birds bathe (calmer),
  shove the ball, nibble the cuttlebone.
- **birdsong**: `tools/make_birdsong.py` makes the cage's sounds from numbers:
  song (a canary's roll, a budgie's warble, a lovebird's chatter), flap, bell,
  splash, and the tank's cues said of a cage (seed into the cup, the cover
  drawn, the floor swept, a peck, an alarm, a dawn chorus, a chick). A
  content bird sings more often, its beak moving.
- **hand-taming**: a finger held still in the cage is a perch for up to two
  birds that trust the keeper 6 or more; it lifts, they fly off.
- **breeding**: a nest box on the right bars. The courting pair sits together;
  the spawning sends one into the box and one onto its roof; two eggs; the
  chick (both parents' genes) hatches in the box and fledges after 75 s. The
  cage's nursery is the nest box, so a trimmed millet doesn't stop breeding.
- **nine species**: the body gene is the family (finch, parakeet, parrot) and
  the fins gene the kind (plain, crested, painted): canary, gloster, gouldian;
  budgie, cockatiel, ringneck; lovebird, cockatoo, conure. No new gene and no
  save change. The pages name them.

After phase 2, on the same branch: the Android app is fullscreen from the
start on Android 10 and older (SDL's later switch left a Fire HD6 black), its
log reaches logcat, and its launcher icon is a budgie (`tools/make_cage_icon.sh`).
The setup's PLACE THE BUBBLES page is HANG THE SWING in the cage (the swing's
place is kept in the cage's state), and the bubbles' badge is FIRST SPLASH with
a water dish for its picture (`assets/cage_icons/`, `tools/gen_cage_icons.py`).

The UX pass (2026-12-14: "the bars of the cage and other elements detract from
the birds"): the bars are fewer (one per 19 px of width, not 13), thinner, have
no glint, and are coloured part way from brass to the wall, as is the middle
rail; the frame (the dome's rim, the top rail, the corner posts) stays brass.
Every bird, in the cage and on the cards, has a one-pixel dark outline. The
nest box is lighter wood. Phase 3 below waits: it needs ESP-IDF 5.4.1.

The Android cage fills its screen: the APK builds the cage 656, 720 and 880
tall (a library each) and the activity loads the one that covers most of the
screen, so a 16:10 tablet (the Fire HD6, 800 x 1280) gets 410 x 656 with no
bars down its sides. The APK is 23 MB with the three (13.5 MB with one).
The legacy app (Android 4.1+, apktank/legacy) does the same at 656, 700 and
720 (2026-12-20: "make the cage fill the screen"): its one 720-tall cage left
bars down both sides of a 600 x 1024 tablet, which now gets 410 x 700, edge to
edge. Its APK is 15 MB.

No fish left (2026-12-15: "there are still fish references in the app, and on
the pocket-cage web site"): cage.c's PHRASES say the sea of a cage before the
word swaps (sand dollars are FEATHERS, the grass the millet, the sand the floor,
the castle and the cave the ladder and the nest box, the mutations a bird's);
the cage's HOW TO EARN has its own five ways; a visitor's home is an aviary's
(MAPLE ROOST, not CORAL BAY); every tank picture with a fish, a sand dollar or
the sea is drawn as the cage's own at the blit (render.c's cage_pic: the
badges, a feather coin, the menu's cages, GIVE, BREED, the cuttlebone), the
card's personality poles are birds, and the badges' strips are little birds.
The pictures are drawn by tools/gen_cage_art.py round the cage's own birds
(cage_draw_sprite, the selftest's sprites_* shots). A long press in the cage
no longer opens the tank's placement page. The web page (installer/) is
Pocket Cage's, its board installer hidden until the boards run the cage, and
the README is the cage's.

A square cage (2026-12-20: "change from a rounded top cage to a square cage
that fills the entirety of the screen"): no dome; the corner posts stand on
the screen's sides and the top bar runs along its top edge, so the bars reach
every edge at every height. The rail stays where the dome's foot was (the
perches, the mirror and the bell hang from it); the swing, two millet sprays
and the rolled cover hang from the top bar. Birds on the side bars cling to the
first bar in, not the corner post (a bird there would be half off the screen),
and the hand perch stands inside, in the corner by the floor.

The icons (2026-12-18: "the icon for pocket-tank still seems to be a fish"):
the legacy Android app (apktank/legacy, Android 4.1 and up) still had the
tank's fish launcher icon - it has the budgie now, and tools/make_cage_icon.sh
writes both apps' and the Linux menu's (w3tank/pocket-cage.png, the menu
entry's Icon=). The desktop sim's window carries the budgie too (taskbar, title
bar). A sweep of every line the cage draws over the sim's 172 snapshot pages,
and every sea word in the code run through the cage's words, found the rest:
the tank's background names (said as the walls, should one show), the bath's
looks (REEF, LAGOON: SUNSET, LAVENDER) and the tank's web site in the link and
update notes. Left as they are, because the cage never shows them: the
critters it doesn't sell (the crab, the shrimp, the urchin, the octopus), the
jelly tank, the tank's own pieces' words.

Not yet: "fruit" isn't in the
shop (no tank item maps to it); the wings page's drag still stretches "wings"
(the fins' length) while its choices are the kind.

### Phase 3: the ESP32 boards and the neighbours

- the firmware's boards in portrait where their glass allows
- cage-to-cage visits over the radio link: a bird flies over to a neighbour's cage
- cage companions (the snail and octopus's slot): e.g. a cat outside the bars,
  a mouse after the dropped seed
- the cage's own OTA channel and installer page

### Phase 4: a bird brain

A bird schema and goals (`perch`, `bathe`, `preen`, `sing`, `step_up`, ...),
teacher traces through `model/gen_traces.py` and Ollama, training, the 4-bit
export, and `eval.py` against the teacher, following
[pipeline.md](pipeline.md). Needs a GPU and an overnight run.

## Still open

- Colour mutations per species (the nine take the fish's inherited colours)
- Who draws the art (by hand, generated, or both) and at what pixel scale
- The currency (sand dollars → seeds? feathers?)
- The sound bank: synthesized for now (`tools/make_birdsong.py`); recordings
  or generated clips could replace any cue (`assets/sounds/<cue>.wav`, then
  `tools/make_sounds.py build`)
- Whether pocket-cage saves should ever be loadable from a pocket-tank save
  (probably not: a new save format version)
