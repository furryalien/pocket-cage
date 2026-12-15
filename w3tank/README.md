# w3tank: pocket-tank full screen on a Linux touch tablet

The PC simulator (`sim/`) built for the **Acer Iconia W3-810**: an 8.1" Windows 8 tablet from 2013 with an
Atom Z2760 (32-bit x86, 1.8 GHz, 2 GB), running Debian 12 i386 and Xfce on X11
([acer-iconia-w3-linux](https://github.com/furryalien/acer-iconia-w3-linux)). It uses the same code as
apktank: `sim/` and `common/` unchanged, the 14M model as the brain from the start, and the phone's touch layer
(`apktank/platform/android_ui.inc`).

Tested on the tablet: it runs full screen with the model on, and touch, the menu and saves work.

## The build

`make W3TANK=1` in `sim/` builds `./fishsim-w3tank` with:

| | |
|---|---|
| `-DTANK_P4 -DTANK_TAB5 -DTANK_W=1152` | the home tank's 720-row world as wide as a 16:10 screen: 1152 x 720 fills 1280 x 800 exactly. `W3TANK_W=...` sets another width (a multiple of 32) |
| `-DPT_TABLET` | turns on `PT_TOUCH_UI`, the switch the Android build now uses too: the model on at start, the glass filling the screen (PIXELART scaling, which SDL's software renderer does as nearest), quick taps kept, the MENU button and HOW TO PLAY |
| `-malign-double` (32-bit x86 only) | i386 puts `int64_t` and `double` at 4 inside structs; the saves have them at 8, as on the boards. Without it the SAVE / SHELF LAYOUT LOCK asserts fail. The SDL event fields and libc structs the sim shares keep their offsets |
| `-D_DEFAULT_SOURCE` | glibc's `CLOCK_MONOTONIC` under `-std=c11` (`vicon_bench.c`) |

Under `PT_TABLET` the menu also has **Quit** (saves and closes, as Q does), and a battery Linux cannot read
shows as plugged in instead of the sim's draining pretend cell.

## Building for the tablet

The W3-810's own scripts do it on an x86-64 Linux PC
([update-w3-pocket-tank.sh](https://github.com/furryalien/acer-iconia-w3-linux/blob/main/scripts/update-w3-pocket-tank.sh)):

1. a Debian 12 i386 chroot (debootstrap), with the X11, PulseAudio and ALSA headers;
2. SDL3 3.4.22 from `apktank/scripts/fetch_sdl3.sh`, built static with X11, PulseAudio and ALSA;
3. `make W3TANK=1 ARCH="-march=bonnell -mtune=bonnell -mfpmath=sse"` (the Atom Z2760 is a Saltwell core,
   Bonnell's instruction set) with `SDL_LIBS="$(pkg-config --static --libs sdl3)"`. The program needs only
   libc and libm; SDL loads X11 and the sound libraries itself;
4. `--selftest-llm`, `--selftest-touch`, `--selftest-home` and `--selftest-ten` in the chroot;
5. `/opt/pocket-tank/{sim/pocket-tank, model/out, assets/sounds}` on the tablet, a launcher
   (`SDL_RENDER_DRIVER=software`, `--fullscreen`) and a menu entry under Games.

The saves are in `~/.cache/pocket-cage/` (pocket-tank's were in `~/.cache/pocket-tank/`), as on the PC.

## pocket-cage

`make CAGE=1 W3TANK=1` builds `./cagesim-w3tank`: the tall cage (410 x 656, the
800 x 1280 screen upright) in place of the wide tank. Full screen on the
tablet's landscape screen it turns itself a quarter clockwise (`--turn 3` the
other way, `--turn 0` not at all) and turns the touches with it. Its saves are
in `~/.cache/pocket-cage/`, the chores' state in `cage.dat` beside them.

To install it on the tablet (beside a pocket-tank, if there is one):

```bash
cd sim && make CAGE=1 W3TANK=1 && cd ..
sudo w3tank/install-cage.sh
```

That puts it in `/opt/pocket-cage` (`sim/pocket-cage.sh` starts it full screen
with SDL's software renderer) with the model and the sounds, and adds Pocket
Cage to the Games menu. Run it without sudo, with a second argument, to put it
somewhere of your own (`w3tank/install-cage.sh sim/cagesim-w3tank ~/pocket-cage`).
The auto-keeper fills the seed cup and the water dish and cleans the floor.
