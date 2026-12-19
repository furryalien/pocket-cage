/* apktank/legacy: <SDL3/SDL.h> for the Android 4.1 build, on SDL2 2.26.
 *
 * SDL3 needs Android 5.0 (API 21); SDL2 2.26 is the last SDL that runs on
 * Android 4.1 (API 16). Rather than fork the sim, the legacy build puts this
 * directory first on the include path: sim/main.c, sim/jelly_sim.c and
 * apktank/platform/ compile unchanged, and every SDL3 call they make lands
 * here, on its SDL2 equivalent. Only what those files use is covered.
 *
 * The order matters: SDL2's header first, then the helpers (written with
 * SDL2's own names), then the #defines that point the SDL3 names at them.
 */
#ifndef PT_SDL3_ON_SDL2_H
#define PT_SDL3_ON_SDL2_H

#define SDL_MAIN_HANDLED            /* main() stays main(): sim/main.c is -Dmain=pt_sim_main; SDL_main.h (ours) names SDL_main */
#include <SDL.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/types.h>

#if !SDL_VERSION_ATLEAST(2, 0, 18)
#error "apktank/legacy needs SDL2 2.0.18 or newer (SDL_GetTicks64, SDL_RenderWindowToLogical)"
#endif

/* ------------------------------------------------------------------ events
 * SDL3's event, as far as the sim reads it: ev.type, ev.key.scancode /
 * .repeat, ev.button.button / .x / .y (floats). SDL2's is translated into it. */
typedef SDL_Event ptc2_Event;

typedef union ptc_Event {
    Uint32 type;
    struct { Uint32 type; Uint64 timestamp; SDL_Scancode scancode; bool down; bool repeat; } key;
    struct { Uint32 type; Uint64 timestamp; Uint8 button; bool down; Uint8 clicks; float x, y; } button;
    Uint8 padding[128];
} ptc_Event;

static inline bool ptc_PollEvent(ptc_Event *e)
{
    SDL_Event s;
    if (!SDL_PollEvent(&s)) return false;
    memset(e, 0, sizeof *e);
    e->type = s.type;
    switch (s.type) {
    case SDL_KEYDOWN: case SDL_KEYUP:
        e->key.timestamp = s.key.timestamp;
        e->key.scancode = s.key.keysym.scancode;
        e->key.down = s.type == SDL_KEYDOWN;
        e->key.repeat = s.key.repeat != 0;
        break;
    case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP:
        e->button.timestamp = s.button.timestamp;
        e->button.button = s.button.button;
        e->button.down = s.type == SDL_MOUSEBUTTONDOWN;
        e->button.clicks = s.button.clicks;
        e->button.x = (float)s.button.x;
        e->button.y = (float)s.button.y;
        break;
    default: break;
    }
    return true;
}

static inline bool ptc_PushEvent(ptc_Event *e)        /* (the sim pushes only a QUIT) */
{
    SDL_Event s;
    SDL_zero(s);
    s.type = e->type;
    return SDL_PushEvent(&s) >= 0;
}

/* ------------------------------------------------------------------ audio
 * SDL3's audio stream with a callback, on an SDL2 device callback: the sim's
 * callback is called from SDL2's, and SDL_PutAudioStreamData inside it fills
 * SDL2's buffer directly. One stream at a time, which is what the sim opens. */
typedef struct ptc_AudioSpec { SDL_AudioFormat format; int channels; int freq; } ptc_AudioSpec;
typedef struct ptc_AudioStream ptc_AudioStream;
typedef void (SDLCALL *ptc_AudioStreamCallback)(void *userdata, ptc_AudioStream *stream, int additional_amount, int total_amount);
struct ptc_AudioStream {
    SDL_AudioDeviceID dev;
    ptc_AudioStreamCallback cb;
    void *ud;
    Uint8 *out;                 /* SDL2's buffer, while its callback runs */
    int need, got;
};

static void SDLCALL ptc_audio_cb2(void *ud, Uint8 *stream, int len)
{
    ptc_AudioStream *st = (ptc_AudioStream *)ud;
    st->out = stream; st->need = len; st->got = 0;
    if (st->cb) st->cb(st->ud, st, len, len);
    if (st->got < len) memset(stream + st->got, 0, (size_t)(len - st->got));   /* short: silence, never stale samples */
    st->out = NULL;
}

static inline bool ptc_PutAudioStreamData(ptc_AudioStream *st, const void *buf, int len)
{
    if (!st || !st->out) return (SDL_SetError("SDL_PutAudioStreamData: only from the stream's callback (apktank/legacy)"), false);
    const int room = st->need - st->got;
    if (len > room) len = room;
    if (len > 0) { memcpy(st->out + st->got, buf, (size_t)len); st->got += len; }
    return true;
}

#define PTC_HINT_SAMPLE_FRAMES "PTC_AUDIO_DEVICE_SAMPLE_FRAMES"

static inline ptc_AudioStream *ptc_OpenAudioDeviceStream(SDL_AudioDeviceID devid, const ptc_AudioSpec *spec,
                                                         ptc_AudioStreamCallback cb, void *ud)
{
    static ptc_AudioStream st;
    (void)devid;                                         /* the default playback device */
    if (st.dev) { SDL_SetError("one audio stream at a time (apktank/legacy)"); return NULL; }
    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = spec->freq;
    want.format = spec->format;
    want.channels = (Uint8)spec->channels;
    const char *fr = SDL_GetHint(PTC_HINT_SAMPLE_FRAMES);
    want.samples = (Uint16)(fr && SDL_atoi(fr) > 0 ? SDL_atoi(fr) : 1024);
    want.callback = ptc_audio_cb2;
    want.userdata = &st;
    st.cb = cb; st.ud = ud;
    st.dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);   /* (no changes allowed: SDL2 converts to the device) */
    if (!st.dev) return NULL;
    return &st;
}
static inline bool ptc_ResumeAudioStreamDevice(ptc_AudioStream *st) { SDL_PauseAudioDevice(st->dev, 0); return true; }
static inline bool ptc_LockAudioStream(ptc_AudioStream *st)   { SDL_LockAudioDevice(st->dev); return true; }
static inline bool ptc_UnlockAudioStream(ptc_AudioStream *st) { SDL_UnlockAudioDevice(st->dev); return true; }

/* ------------------------------------------------------------------ video */
static inline bool ptc_CreateWindowAndRenderer(const char *title, int w, int h, Uint32 flags,
                                               SDL_Window **win, SDL_Renderer **ren)
{
    *win = SDL_CreateWindow(title, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, w, h, flags);
    if (!*win) return false;
    *ren = SDL_CreateRenderer(*win, -1, SDL_RENDERER_ACCELERATED);   /* (no vsync, as SDL3's default: the sim paces itself) */
    if (!*ren) *ren = SDL_CreateRenderer(*win, -1, 0);
    if (!*ren) { SDL_DestroyWindow(*win); *win = NULL; return false; }
    return true;
}
static inline bool ptc_SetWindowFullscreen(SDL_Window *w, bool on)
{
    return SDL_SetWindowFullscreen(w, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0) == 0;
}
static inline bool ptc_GetCurrentRenderOutputSize(SDL_Renderer *r, int *w, int *h)
{
    return SDL_GetRendererOutputSize(r, w, h) == 0;
}
static inline bool ptc_RenderTexture(SDL_Renderer *r, SDL_Texture *t, const SDL_FRect *src, const SDL_FRect *dst)
{
    SDL_Rect s;
    if (src) { s.x = (int)src->x; s.y = (int)src->y; s.w = (int)src->w; s.h = (int)src->h; }
    return SDL_RenderCopyF(r, t, src ? &s : NULL, dst) == 0;
}
static inline bool ptc_RenderTextureRotated(SDL_Renderer *r, SDL_Texture *t, const SDL_FRect *src, const SDL_FRect *dst,
                                            double angle, const SDL_FPoint *center, SDL_RendererFlip flip)
{
    SDL_Rect s;
    if (src) { s.x = (int)src->x; s.y = (int)src->y; s.w = (int)src->w; s.h = (int)src->h; }
    return SDL_RenderCopyExF(r, t, src ? &s : NULL, dst, angle, center, flip) == 0;
}
static inline bool ptc_RenderFillRect(SDL_Renderer *r, const SDL_FRect *rc) { return SDL_RenderFillRectF(r, rc) == 0; }
static inline bool ptc_RenderRect(SDL_Renderer *r, const SDL_FRect *rc)     { return SDL_RenderDrawRectF(r, rc) == 0; }
static inline bool ptc_RenderCoordinatesFromWindow(SDL_Renderer *r, float wx, float wy, float *x, float *y)
{
    SDL_RenderWindowToLogical(r, (int)wx, (int)wy, x, y);    /* (no logical size: the window's pixels as they are) */
    return true;
}
static inline bool ptc_SetRenderLogicalPresentation(SDL_Renderer *r, int w, int h, int mode)
{
    (void)mode;                                          /* SDL2's logical size letterboxes */
#ifdef PTC_LOGICAL_OVERSCAN                              /* or fills the window, the overhang cropped (no bars) */
    SDL_SetHint(SDL_HINT_RENDER_LOGICAL_SIZE_MODE, "overscan");
#endif
    return SDL_RenderSetLogicalSize(r, w, h) == 0;
}
static inline float ptc_GetWindowPixelDensity(SDL_Window *w)
{
    int ww = 0, wh = 0, pw = 0, ph = 0;
    SDL_GetWindowSize(w, &ww, &wh);
    SDL_GL_GetDrawableSize(w, &pw, &ph);
    return ww > 0 && pw > 0 ? (float)pw / (float)ww : 1.0f;
}
static inline Uint32 ptc_GetMouseState(float *x, float *y)
{
    int ix = 0, iy = 0;
    const Uint32 b = SDL_GetMouseState(&ix, &iy);
    if (x) *x = (float)ix;
    if (y) *y = (float)iy;
    return b;
}

/* ------------------------------------------------------------------ files (apktank/platform/android_main.c) */
typedef struct ptc_PathInfo { int type; Uint64 size; Sint64 create_time, modify_time, access_time; } ptc_PathInfo;

static inline bool ptc_GetPathInfo(const char *path, ptc_PathInfo *info)
{
    struct stat sb;
    if (stat(path, &sb) != 0) return (SDL_SetError("%s: %s", path, strerror(errno)), false);
    if (info) {
        memset(info, 0, sizeof *info);
        info->type = S_ISDIR(sb.st_mode) ? 2 : S_ISREG(sb.st_mode) ? 1 : 3;
        info->size = (Uint64)sb.st_size;
        info->modify_time = (Sint64)sb.st_mtime;
    }
    return true;
}
static inline bool ptc_SaveFile(const char *path, const void *data, size_t n)
{
    FILE *f = fopen(path, "wb");
    if (!f) return (SDL_SetError("%s: %s", path, strerror(errno)), false);
    const bool ok = fwrite(data, 1, n, f) == n;
    if (fclose(f) != 0 || !ok) return (SDL_SetError("%s: write failed", path), false);
    return true;
}
static inline bool ptc_CreateDirectory(const char *path)   /* SDL3's: the parents too, and an existing one is fine */
{
    char p[1024];
    const size_t n = strlen(path);
    if (n == 0 || n >= sizeof p) return (SDL_SetError("bad path"), false);
    memcpy(p, path, n + 1);
    for (char *c = p + 1; ; c++) {
        if (*c == '/' || *c == '\0') {
            const char was = *c;
            *c = '\0';
            if (mkdir(p, 0770) != 0 && errno != EEXIST) return (SDL_SetError("mkdir %s: %s", p, strerror(errno)), false);
            *c = was;
            if (was == '\0') break;
        }
    }
    return true;
}

/* ------------------------------------------------------------------ the SDL3 names */
/* types */
#define SDL_Event                    ptc_Event
#define SDL_AudioSpec                ptc_AudioSpec
#define SDL_AudioStream              ptc_AudioStream
#define SDL_AudioStreamCallback      ptc_AudioStreamCallback
#define SDL_PathInfo                 ptc_PathInfo
typedef Uint32 SDL_DisplayID;
typedef Uint32 SDL_InitFlags;

/* SDL3 returns true on success where SDL2 returns 0 */
#define SDL_Init(f)                         ((SDL_Init)(f) == 0)
#define SDL_InitSubSystem(f)                ((SDL_InitSubSystem)(f) == 0)
#define SDL_ShowMessageBox(d, id)           ((SDL_ShowMessageBox)((d), (id)) == 0)
#define SDL_GetDisplayUsableBounds(d, r)    ((SDL_GetDisplayUsableBounds)((int)(d), (r)) == 0)
#define SDL_GetPrimaryDisplay()             ((SDL_DisplayID)0)

/* events */
#define SDL_PollEvent                ptc_PollEvent
#define SDL_PushEvent                ptc_PushEvent
#define SDL_EVENT_QUIT               SDL_QUIT
#define SDL_EVENT_KEY_DOWN           SDL_KEYDOWN
#define SDL_EVENT_KEY_UP             SDL_KEYUP
#define SDL_EVENT_MOUSE_BUTTON_DOWN  SDL_MOUSEBUTTONDOWN
#define SDL_EVENT_MOUSE_BUTTON_UP    SDL_MOUSEBUTTONUP
#define SDL_EVENT_WILL_ENTER_BACKGROUND SDL_APP_WILLENTERBACKGROUND
#define SDL_EVENT_DID_ENTER_FOREGROUND  SDL_APP_DIDENTERFOREGROUND
#define SDL_EVENT_TERMINATING        SDL_APP_TERMINATING
#define SDL_SCANCODE_COUNT           SDL_NUM_SCANCODES

/* input */
#define SDL_GetKeyboardState(n)      ((const bool *)(SDL_GetKeyboardState)(n))
#define SDL_GetMouseState            ptc_GetMouseState

/* time */
#define SDL_GetTicks                 SDL_GetTicks64

/* audio */
#define SDL_AUDIO_S16                AUDIO_S16SYS
#define SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK ((SDL_AudioDeviceID)0xFFFFFFFFu)
#define SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES PTC_HINT_SAMPLE_FRAMES
#define SDL_OpenAudioDeviceStream    ptc_OpenAudioDeviceStream
#define SDL_ResumeAudioStreamDevice  ptc_ResumeAudioStreamDevice
#define SDL_LockAudioStream          ptc_LockAudioStream
#define SDL_UnlockAudioStream        ptc_UnlockAudioStream
#define SDL_PutAudioStreamData       ptc_PutAudioStreamData

/* video */
#define SDL_WINDOW_HIGH_PIXEL_DENSITY SDL_WINDOW_ALLOW_HIGHDPI
#define SDL_CreateWindowAndRenderer  ptc_CreateWindowAndRenderer
#define SDL_SetWindowFullscreen      ptc_SetWindowFullscreen
#define SDL_SyncWindow(w)            ((void)(w), true)
#define SDL_GetWindowPixelDensity    ptc_GetWindowPixelDensity
#define SDL_GetCurrentRenderOutputSize ptc_GetCurrentRenderOutputSize
#define SDL_RenderTexture            ptc_RenderTexture
#define SDL_RenderTextureRotated     ptc_RenderTextureRotated
#define SDL_RenderFillRect           ptc_RenderFillRect
#define SDL_RenderRect               ptc_RenderRect
#define SDL_RenderCoordinatesFromWindow ptc_RenderCoordinatesFromWindow
#define SDL_SetRenderLogicalPresentation ptc_SetRenderLogicalPresentation
#define SDL_LOGICAL_PRESENTATION_LETTERBOX 1
#define SDL_SCALEMODE_NEAREST        SDL_ScaleModeNearest
#define SDL_SCALEMODE_LINEAR         SDL_ScaleModeLinear
/* SDL3.4's PIXELART (crisp at a scale that is not whole) has no SDL2 match: on the
 * legacy tablets the glass is shrunk to the screen, where linear reads best */
#define SDL_SCALEMODE_PIXELART       SDL_ScaleModeLinear

/* files */
#define SDL_GetPathInfo              ptc_GetPathInfo
#define SDL_SaveFile                 ptc_SaveFile
#define SDL_CreateDirectory          ptc_CreateDirectory
#define SDL_GetAndroidInternalStoragePath SDL_AndroidGetInternalStoragePath

#endif /* PT_SDL3_ON_SDL2_H */
