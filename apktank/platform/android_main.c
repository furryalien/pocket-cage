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
 *   <files>/pocket-tank.log                          (the sim's stdout; logcat too)
 */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <android/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/system_properties.h>
#include <stdint.h>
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

/* the sim's stdout, line by line, to its log file and to logcat as well: a release build is not debuggable, so
 * `adb logcat -s pocket-cage` is the only way to read it on a device */
static FILE *s_logf;
static void *stdout_pump(void *arg)
{
    FILE *in = fdopen((int)(intptr_t)arg, "r");
    char line[1024];
    while (in && fgets(line, sizeof line, in)) {
        if (s_logf) { fputs(line, s_logf); fflush(s_logf); }
        size_t n = strlen(line);
        if (n && line[n - 1] == '\n') line[n - 1] = 0;
        __android_log_write(ANDROID_LOG_INFO, TAG, line);
    }
    return NULL;
}
static void stdout_to_log(const char *path)
{
    int fd[2];
    pthread_t th;
    s_logf = fopen(path, "w");
    if (!s_logf) __android_log_print(ANDROID_LOG_WARN, TAG, "no log file %s", path);
    if (pipe(fd) != 0 || dup2(fd[1], STDOUT_FILENO) < 0) {
        __android_log_print(ANDROID_LOG_WARN, TAG, "stdout stays where it was");
        return;
    }
    close(fd[1]);
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (pthread_create(&th, NULL, stdout_pump, (void *)(intptr_t)fd[0]) == 0) pthread_detach(th);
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
    stdout_to_log(p);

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
#ifdef PT_CAGE
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "Portrait PortraitUpsideDown");   /* pocket-cage: the tall cage stands up */
#else
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
#endif
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");    /* Back opens the sim's menu (android_ui.inc), never quits it */
    {   /* `adb shell setprop debug.pocketcage.render software` (or opengles2, vulkan): which SDL renderer draws, for a
         * device whose GPU shows nothing. Empty (`setprop debug.pocketcage.render ""`) is SDL's own choice */
        char v[PROP_VALUE_MAX] = "";
        if (__system_property_get("debug.pocketcage.render", v) > 0 && v[0]) {
            SDL_SetHint(SDL_HINT_RENDER_DRIVER, v);
            __android_log_print(ANDROID_LOG_INFO, TAG, "renderer asked for: %s", v);
        }
    }

    __android_log_print(ANDROID_LOG_INFO, TAG, "starting the tank in %s", files);
    /* --fullscreen: SDL hides the status and navigation bars only for a fullscreen window */
    char *args[] = { PT_APP_NAME, "--fullscreen", NULL };
    int r = pt_sim_main(2, args);
    __android_log_print(ANDROID_LOG_INFO, TAG, "the tank stopped (%d)", r);
    fflush(stdout);
    return r;
}
