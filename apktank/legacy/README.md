# apktank/legacy: pocket-tank on Android 4.1 - 4.4

The phone app (`apktank/`) for the old tablets SDL3 cannot reach. SDL3 and
NDK r27 start at Android 5.0 (API 21); this build starts at Android 4.1
(API 16), on **SDL2 2.26.5** (the last SDL2 for API 16: 2.28 needs 4.4) and
**NDK r23c** (the last NDK that builds for API 16).

Made for, and tested on, a **Hisense Sero 7 LT (E270BSA)**: Android 4.1.1,
a dual Cortex-A9 Rockchip RK30xx, a 1024 x 600 screen. There the tank runs
full screen at about a third of the two cores, with sound, touch, the menu
and the help.

## One source of truth, still

Nothing in `sim/`, `common/` or `apktank/platform/` changes. `compat/` is
first on the include path, so `#include <SDL3/SDL.h>` finds
`compat/SDL3/SDL.h`: SDL2's header, then each SDL3 call the sim makes,
written on its SDL2 equivalent:

| SDL3 | here |
|---|---|
| `bool` results (`SDL_Init`, `SDL_ShowMessageBox`, ...) | SDL2's `0` on success, turned into `true` |
| `SDL_Event` (`ev.key.scancode`, float `ev.button.x`) | SDL2's event translated into SDL3's shape |
| the audio stream and its callback | an SDL2 device callback that calls it; `SDL_PutAudioStreamData` fills SDL2's buffer |
| `SDL_RenderTexture`, `SDL_RenderTextureRotated`, `SDL_RenderFillRect`, `SDL_RenderRect` (float rects) | `SDL_RenderCopyF`, `SDL_RenderCopyExF`, `SDL_RenderFillRectF`, `SDL_RenderDrawRectF` |
| `SDL_RenderCoordinatesFromWindow` | `SDL_RenderWindowToLogical` |
| `SDL_SCALEMODE_PIXELART` | linear (the glass is shrunk on these screens, where linear reads best) |
| `SDL_GetPathInfo`, `SDL_SaveFile`, `SDL_CreateDirectory` | `stat`, `fopen`, `mkdir -p` |

Only what the sim uses is covered. A new SDL3 call in `sim/main.c`,
`sim/jelly_sim.c` or `apktank/platform/` builds for the phone app and fails
here: add it to `compat/SDL3/SDL.h`.

`compat/posix_memalign16.c`: API 16's libc has no `posix_memalign` (API 17);
`memalign` stands in.

## The cage's size

The cage is 410 wide, held upright, over the whole panel (the game covers the
system bar). The APK builds it at three heights, a library each
(`libmain_656.so`, `700`, `720`), and the activity loads the one that covers
most of the screen: 656 for 800 x 1280, 700 for 600 x 1024 (the Sero 7 LT, edge
to edge), 720 for 16:9 (logcat says which). `-PptCageH=700` (or a comma list)
builds only those.

## The tank's size (`-PptTank=1`)

The world is the Tab5's 720-tall home tank, as wide as the screen's shape.
Android 4.x tablets keep a system bar along the bottom that an app cannot
hide (48 px on the Sero 7 LT), so the app has 1024 x 552 there: the default
tank is **1344 x 720**. For another tablet, the width is `720 * w / h` of the
space above its bar, as a multiple of 32: `./gradlew assembleRelease -PptTankW=1280`.

## Layout

| | |
|---|---|
| `compat/SDL3/SDL.h`, `SDL_main.h` | SDL3 on SDL2 (above) |
| `compat/posix_memalign16.c` | `posix_memalign` for API 16 |
| `android/` | the Gradle project (AGP 8.7, Gradle 8.9, NDK r23c, CMake 3.22) |
| `android/app/CMakeLists.txt` | builds SDL2 from source and every file in `sim/Makefile`'s `APP_SRCS`, as `apktank/android/app/CMakeLists.txt` does |
| `android/app/src/main/java/org/libsdl/app/` | SDL2 2.26.5's Java glue (must match the SDL2 source) |
| `android/app/src/main/java/org/pockettank/sim/` | `apktank/android`'s activity, less the API 28+ / 30+ calls (the cutout, the insets controller) |
| `scripts/fetch_sdl2.sh` | fetches the SDL2 source into `apktank/third_party/SDL2` |

Same application id as `apktank/android` (`org.pockettank.sim`): a device
runs one or the other. The version name ends `-legacy`. Only `armeabi-v7a`
is built by default (the API 16 - 20 devices); `-PptAbis=armeabi-v7a,x86`
adds an old emulator's.

## Build

Needs JDK 17 and an Android SDK with NDK 23.2.8568313 and CMake 3.22.1
(`sdkmanager "ndk;23.2.8568313" "cmake;3.22.1" "platforms;android-35"`).

```sh
apktank/legacy/scripts/fetch_sdl2.sh
cd apktank/legacy/android
echo "sdk.dir=/path/to/Android/Sdk" > local.properties
./gradlew assembleRelease
# -> app/build/outputs/apk/release/app-release.apk
adb install -r app/build/outputs/apk/release/app-release.apk
```

Signing is as in `apktank/android`: the debug key, or `android/keystore.properties`.
