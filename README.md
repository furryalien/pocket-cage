# pocket-cage 🐦

**A tiny language model keeps a bird cage alive, standing tall on a tablet.**

A 14-million-parameter transformer makes every high-level decision for a
cage of virtual birds: when to eat, drink, bathe, play, sit with a friend or
roost for the night. No network. No cloud. The whole brain is a 7.56 MB file,
and the cage is drawn **portrait**, filling the screen of a phone, a tablet or
a Linux device.

<img src="docs/media/hero-cage.png" width="410" alt="Pocket Cage: a square brass cage filling the screen, five birds on perches, a swing, millet sprays, a nest box, a ladder, a rope perch, a bath and a seed cup">

The birds aren't scripted. Each one describes its situation to the model as a
single line of text (hunger, energy, who's nearby, its own personality) and
the model completes the line with a goal and an urgency. The cage turns that
goal into a flight: to the seed cup, the water dish, a toy, a friend's perch,
the swing, or the top perch to roost. When the model isn't sure, the bird
visibly *hesitates*.

## Contents

- [Get it](#get-it)
- [Keeping the cage](#keeping-the-cage)
- [What the birds do](#what-the-birds-do)
- [How it's put together](#how-its-put-together)
- [Build and test](#build-and-test)
- [Documentation](#documentation)
- [License](#license)

## Get it

| Where | How |
|---|---|
| **Android** (phones and tablets, Android 5 and up) | build the APK in [apktank/](apktank/README.md) and `adb install` it. It picks the cage's height for your screen, so it fills it edge to edge |
| **Linux** (a window, or full screen) | `cd sim && make CAGE=1 TALL=1 && ./cagesim-tall` |
| **The W3-810 tablet** | `w3tank/install-cage.sh` adds a menu entry ([w3tank/README.md](w3tank/README.md)) |
| **ESP32 boards** | not yet: the cage on the boards is the plan's phase 3 ([docs/CAGE_PLAN.md](docs/CAGE_PLAN.md)) |

There are no pocket-cage releases yet: build it from this repo.

## Keeping the cage

A new cage opens with a short setup: hang the swing where you like it, then
name your two chicks and pick their colours. Then:

- **Feed:** tap the seed cup to fill it. **Water:** tap the dish.
- **Clean:** stroke a finger along the floor to sweep the droppings away.
- **Trim:** take the scissors from a bird's card and cut through a millet spray.
- **Say hi:** hold a finger still in the cage. A bird that trusts you flies
  over and steps up onto it.
- **Night:** at lights out a cover comes down over the cage. Tap the rolled
  cloth at the top of the cage to draw it yourself, tap the cover to lift it.

The chicks grow up over days, come to trust your finger and, once grown,
court, lay eggs in the nest box and raise families whose looks are inherited
from both parents: nine species, from canaries and Gloster finches to
budgies, cockatiels, lovebirds and conures. Caring for the cage earns
feathers, and the shop spends them on millet sprays, a cuttlebone, a ladder,
a rope perch, a bird bath, a hand perch, a rattle ball and new wall colours.
Put two cages side by side and the birds visit each other.

None of it is scripted, and all of it is saved.

<img src="docs/media/cage-species.png" width="300" alt="The nine species: canary, Gloster, Gouldian, budgie, cockatiel, ringneck, lovebird, cockatoo, conure"> <img src="docs/media/cage-shop.png" width="300" alt="The shop: millet spray, ladder, rope perch, bird bath">

## What the birds do

Seven goals, the model's own: eat, follow a friend, go to a toy, go to the
water, explore, rest and play, read in the cage as the seed cup, a friend's
perch, the bell and the mirror, the dish and the bath, a flight to the bars
or the floor, the top perch, and the swing or the ball. Each bird has five drives (hunger, energy,
stress, curiosity, boredom), three personality traits (bold, sociable, lazy),
a trust score toward you and a life stage, all in the line the model reads,
so a bold bird and a shy one answer the same moment differently. Boredom
keeps the cage moving: a bird that has been at one thing for about a minute
moves on.

One rule: **the model owns its decisions.** No fallback heuristics
second-guess it. If the model picks a goal, the bird commits.

## How it's put together

pocket-cage is a fork of [pocket-tank](https://github.com/furryalien/pocket-tank),
the fish tank the model was trained for. The game underneath is pocket-tank's
(the model, hunger, growth, trust, breeding, the saves and the pages), and the
cage is a layer over it, compiled behind `PT_CAGE`:

- **The cage** (`common/cage.c`). Where each bird is and what it does with
  its goal: flights in arcs, perching, the seed cup, the water, the droppings,
  the millet, the nest box and the cover, and the drawing of the whole cage.
- **The cage's words and pictures.** The tank's text said of a cage (a fish
  is a bird, a fry a chick, sand dollars are feathers), and its badges, money
  and menus drawn as the cage's own (`assets/cage_icons`, drawn by
  `tools/gen_cage_art.py` with the cage's own birds).
- **The model** (`common/llm/`), unchanged: a 4-bit llama2.c-style engine and
  a 54-token vocabulary.

It installs beside a pocket-tank without the two touching:

| | pocket-tank | pocket-cage |
|---|---|---|
| saves | `~/.cache/pocket-tank/` | `~/.cache/pocket-cage/` |
| sim | `make` → `./fishsim` | `make CAGE=1` → `./cagesim` |
| Android | `org.pockettank.sim` | `org.pocketcage.sim`, "Pocket Cage" |
| side by side | link magic `LK` | link magic `CG`: a cage and a tank never link |

Fixes from pocket-tank are merged in from the `upstream` remote.

## Build and test

Needs SDL3 (`apt install pkg-config libsdl3-dev`, or `brew install sdl3 pkgconf`):

```bash
cd sim
make CAGE=1 TALL=1 && ./cagesim-tall --zoom 2        # the tall cage in a window
make CAGE=1 W3TANK=1 && ./cagesim-w3tank --fullscreen   # turned to stand up on a landscape screen
make CAGE=1 check                                     # every self-test, the cage's included
```

The mouse is your finger. F drops seed, L hands the birds to the model. More
keys and flags are in [sim/README.md](sim/README.md); the Android build is in
[apktank/README.md](apktank/README.md).

## Documentation

- [docs/CAGE_PLAN.md](docs/CAGE_PLAN.md): the plan, the decisions so far and
  the phases
- [apktank/README.md](apktank/README.md): the Android app
- [w3tank/README.md](w3tank/README.md): the W3-810 tablet

From pocket-tank, and still true of the cage underneath:
[docs/stats.md](docs/stats.md) (the model's numbers),
[docs/pipeline.md](docs/pipeline.md) (how it was trained),
[model/schema.md](model/schema.md) (the line the model reads),
[docs/progression.md](docs/progression.md) (growth, hunger, trust, breeding),
[docs/genetics-0.4.md](docs/genetics-0.4.md) (heredity).

## License

Pocket Cage is a fork of Pocket Tank, by StratoBuilds
(https://pocketank.com), and keeps its license: the
[PolyForm Noncommercial License 1.0.0](LICENSE). Use it, change it and share
it for any noncommercial purpose. Selling it, or anything built on it, needs
written permission first: strato@pocketank.com. Versions of Pocket Tank up to
v0.3.9.2 were released under MIT; see [NOTICE](NOTICE). `model/llama2.c/` is
cloned separately and carries its own MIT license.

Want to send a pull request? Read [CONTRIBUTING.md](CONTRIBUTING.md) first.
