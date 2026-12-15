/* apktank: the pocket-tank PC simulator (sim/) as an Android app.
 *
 * SDL3 calls SDL_main() here. The simulator's own main() is compiled as
 * pt_sim_main() (-Dmain=pt_sim_main on sim/main.c alone) and runs unchanged:
 * it reads the model from ../model/out/, the sound bank from
 * ../assets/sounds/sounds.bin and keeps its saves under $HOME/.cache/pocket-tank/.
 * This file lays the app's private storage out that way before it starts:
 *
 *   <files>/model/out/model_q4.bin, tokenizer.bin   (copied out of the APK)
 *   <files>/assets/sounds/sounds.bin                 (copied out of the APK)
 *   <files>/sim/                                     (the working directory)
 *   <files>/.cache/pocket-tank/                      (HOME = <files>: the saves)
 *   <files>/pocket-tank.log                          (the sim's stdout)
 */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <android/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "version.h"   /* PT_APP_NAME, PT_APP_DIR */

#define TAG PT_APP_NAME

extern int pt_sim_main(int argc, char **argv);

/* an APK asset out to a file, unless the file is already the same size */
static bool stage_asset(const char *asset, const char *dst)
{
    size_t n = 0;
    void *data = SDL_LoadFile(asset, &n);           /* (Android: a relative path reads the APK's assets) */
    if (!data) {
        __android_log_print(ANDROID_LOG_ERROR, TAG, "asset %s: %s", asset, SDL_GetError());
        return false;
    }
    SDL_PathInfo info;
    bool ok = true;
    if (!SDL_GetPathInfo(dst, &info) || info.size != (Uint64)n) {
        ok = SDL_SaveFile(dst, data, n);
        __android_log_print(ok ? ANDROID_LOG_INFO : ANDROID_LOG_ERROR, TAG, "staged %s -> %s (%zu bytes)%s%s",
                            asset, dst, n, ok ? "" : ": ", ok ? "" : SDL_GetError());
    }
    SDL_free(data);
    return ok;
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    const char *files = SDL_GetAndroidInternalStoragePath();
    if (!files) {
        __android_log_print(ANDROID_LOG_ERROR, TAG, "no internal storage: %s", SDL_GetError());
        return 1;
    }
    char p[1024];

    snprintf(p, sizeof p, "%s/" PT_APP_NAME ".log", files);
    if (!freopen(p, "w", stdout)) __android_log_print(ANDROID_LOG_WARN, TAG, "no log file %s", p);
    setvbuf(stdout, NULL, _IOLBF, 0);

    snprintf(p, sizeof p, "%s/model/out", files);           SDL_CreateDirectory(p);
    snprintf(p, sizeof p, "%s/assets/sounds", files);       SDL_CreateDirectory(p);
    snprintf(p, sizeof p, "%s/sim", files);                 SDL_CreateDirectory(p);
    snprintf(p, sizeof p, "%s/.cache/" PT_APP_DIR, files);  SDL_CreateDirectory(p);

    snprintf(p, sizeof p, "%s/model/out/model_q4.bin", files);     stage_asset("model_q4.bin", p);
    snprintf(p, sizeof p, "%s/model/out/tokenizer.bin", files);    stage_asset("tokenizer.bin", p);
    snprintf(p, sizeof p, "%s/assets/sounds/sounds.bin", files);   stage_asset("sounds.bin", p);

    setenv("HOME", files, 1);
    snprintf(p, sizeof p, "%s/sim", files);
    if (chdir(p) != 0) __android_log_print(ANDROID_LOG_ERROR, TAG, "chdir %s failed", p);

    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");          /* a finger is the mouse, as in the sim */
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");    /* Back opens the sim's menu (android_ui.inc), never quits it */

    __android_log_print(ANDROID_LOG_INFO, TAG, "starting the tank in %s", files);
    /* --fullscreen: SDL hides the status and navigation bars only for a fullscreen window */
    char *args[] = { PT_APP_NAME, "--fullscreen", NULL };
    int r = pt_sim_main(2, args);
    __android_log_print(ANDROID_LOG_INFO, TAG, "the tank stopped (%d)", r);
    fflush(stdout);
    return r;
}
