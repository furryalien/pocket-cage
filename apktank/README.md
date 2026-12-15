# apktank: pocket-cage on Android

**pocket-cage** builds the bird cage by default: a tall world 410 wide,
portrait, with the cage's menu (Seed, Water, Cover, Keeper, Shop, Scissors,
Help). The APK holds the cage at three heights, a native library each
(`libmain_656.so` for a 16:10 tablet, `720` for 16:9, `880` for a 19.5:9 -
20:9 phone), and the activity loads the one that covers the most of its screen
(logcat says which). `-PptCageH=656` (or a comma list) builds only those, for a
smaller APK. `./gradlew assembleRelease -PptTank=1` builds the
landscape fish tank described below. For an emulator add
`-PptAbis=x86_64`.

What the sim prints goes to logcat as well as its log file:
`adb logcat -s pocket-cage` (the first lines name the renderer). If a device
shows a black screen, `adb shell setprop debug.pocketcage.render software`
(or `opengles2`) picks SDL's renderer at the next start; set it to `""` for
SDL's own choice. On Android 10 and older the app hides the bars itself
before its surface is made: SDL's switch to fullscreen, made later, left a
Fire HD6 (Android 7.1) black. The launcher icon is made by
`sh tools/make_cage_icon.sh`.

The rest of this page is pocket-tank's, and holds for the tank build.

# apktank: pocket-tank on Android

The PC simulator (`sim/`) built as an Android app, the same way
[esp32flight's apkflight](https://github.com/theqkash/esp32flight/tree/main/apkflight)
wraps its firmware: one source of truth, `sim/` and `common/` compiled
unchanged into an SDL app. The 14M model is the brain from the start.

The tank is a home tank (the big screens' build, `TANK_P4` + `TANK_TAB5`: the
Tab5's 720 rows) made as wide as a phone's screen: 1472 x 720 by default, which
fills an 18.5:9 phone such as the Pixel 3a (2220 x 1080, at 1.5x) edge to edge.
A fish is about the size it is on a pocket tank. Within 3% of the screen's shape
the tank covers the screen (a sliver of edge goes); past that it fits inside
with bars. For another shape, set the width (720 tall, a multiple of 32):
`./gradlew assembleRelease -PptTankW=1600` for 20:9, `1280` for 16:9.
A finger is the mouse: tap, hold, drag and wipe as on the sim; a double tap on
the glass puts the lights on and out.

What a phone has that the sim doesn't (`platform/android_ui.inc`, included by
`sim/main.c` on Android only):

- **A menu** for the sim's keyboard shortcuts: the button at the top left of the
  bare tank, or Back. Feed, Lights, Keeper (the keeper page: the fish, badges,
  upgrades, settings), Shop, Sponge and Scissors (the toolbox without a fish's
  card first: drag, then DONE), Help. Back closes an open card or page first.
- **How to play**, the touch gestures, shown once at the first start and from
  the menu's Help.
- **The phone's battery** on the battery pill (charging, full, the level), in
  place of the sim's pretend cell.
- **The auto-keeper** (`common/autokeep.h`): a phone on a shelf keeps its tank.
  Every 2 s it cuts any frond past 2/3 of the tallest it can grow back to a
  random height (a quarter to a half of that, never under the nursery height),
  wipes a glass dirtier than the fry checklist allows, gives a hungry fish a
  meal (hunger 6 of 10, no food in the water, by day, at most every 90 s; off
  with settings' AUTO FEED), and puts the light on at 07:00 and out at 21:30
  (only at those moments, and not on a phone whose clock was never set). Like
  the snail's grazing, none of it earns sand dollars or badges. Nothing is done
  while setup, a page or a tool has the glass. `--selftest-autokeep` tests it.

The menu and the help are `SDL_ShowMessageBox` dialogs; `PocketTankActivity`
draws them itself (buttons three to a row, Back or a tap outside closes).

## Layout

| | |
|---|---|
| `platform/android_main.c` | `SDL_main`: copies the model and sound bank out of the APK, sets `HOME` and the working directory, then runs the sim's `main()` (compiled as `pt_sim_main`) |
| `android/` | the Gradle project (AGP 8.7, Gradle 8.9, NDK r27, CMake 3.31) |
| `android/app/CMakeLists.txt` | builds SDL3 from source and every file in `sim/Makefile`'s `APP_SRCS` |
| `android/app/src/main/java/org/libsdl/app/` | SDL3 3.4.22's Java glue (must match the SDL3 source) |
| `scripts/fetch_sdl3.sh` | fetches the SDL3 source into `third_party/SDL3` |

`sim/main.c` has five small `#ifdef __ANDROID__` changes: the model on at start,
a scale that fills the screen, a save when the app goes to the background, no
long frame after a pause, and quick taps kept (a finger down and up again between
two of the loop's looks at the mouse is held for one look, so the tap still counts).
`android_main.c` starts the sim with `--fullscreen`, which is what makes SDL hide
the status and navigation bars. `common/tank.h` lets a `TANK_P4` build set its own
`TANK_W` (`-DTANK_W=...`); the firmware builds don't, and keep 1280.

For an emulator or a Chromebook, build x86_64 too: `./gradlew assembleRelease -PptAbis=arm64-v8a,armeabi-v7a,x86_64`.
(Tested on an Android 14 x86_64 emulator running the arm64 build through its ARM translation:
setup, taps, drags, feeding, and the save across a background and a force stop;
and on a Pixel 3a, Android 15: the 1472 x 720 tank full screen at about half a core.)

For Android 4.1 - 4.4 (API 16 - 20), which SDL3 cannot reach, see [`legacy/`](legacy/README.md):
the same sim on SDL2 2.26 and NDK r23c, through an SDL3-on-SDL2 header.

On the phone the app keeps everything in its private storage:
`files/.cache/pocket-cage/` holds the saves, and `files/pocket-cage.log` holds
what the sim prints (logcat has it too: `adb logcat -s pocket-cage`).

## Build

Needs JDK 17 and an Android SDK with NDK 27.3.13750724 and CMake 3.31.6.

```sh
apktank/scripts/fetch_sdl3.sh
cd apktank/android
echo "sdk.dir=/path/to/Android/Sdk" > local.properties
./gradlew assembleRelease
# -> app/build/outputs/apk/release/app-release.apk
```

With no `android/keystore.properties` the release APK is signed with the debug
key, so it installs as is. To sign with your own key, add a `keystore.properties` file with
`storeFile`, `storePassword`, `keyAlias` and `keyPassword`.
