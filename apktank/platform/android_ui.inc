/* android_ui.inc - the phone's own bits of the sim's window (apktank).
 * The W3-810 tablet build (w3tank, -DPT_TABLET) uses it too: a touch screen and no keyboard.
 *
 * Included by sim/main.c under PT_TOUCH_UI (__ANDROID__ or PT_TABLET) only, after the sim's page flags,
 * the battery and the SDL window are declared:
 *   - the battery pill reads the phone's battery (SDL_GetPowerInfo) instead
 *     of the sim's pretend cell;
 *   - a MENU button in the top-left corner of the bare tank, and the phone's
 *     Back, open a menu (Feed / Lights / Keeper / Shop / Sponge / Scissors /
 *     Help) - the sim's keyboard shortcuts and the toolbox, for a phone that
 *     has no keyboard;
 *   - HOW TO PLAY: the touch gestures, shown once at the first start and
 *     from the menu's Help;
 *   - THE AUTO-KEEPER (common/autokeep.h): the grass trimmed, the glass wiped,
 *     a meal for a hungry fish, the light on at 07:00 and out at 21:30.
 * The menu and the help are SDL message boxes (Android dialogs). */
#include "autokeep.h"

/* ---- the auto-keeper: once a frame, never while setup, a page or a tool has the glass ---- */
static void android_autokeep(float dt) {
    int minute = -1;
    const time_t now = (time_t)clock_port_now_unix();
    struct tm lt;
    /* a clock before 2024 was never set (an old tablet wakes in 1999): no lights then, rather than at the wrong hours */
    if (now >= (time_t)1704067200 && localtime_r(&now, &lt)) minute = lt.tm_hour * 60 + lt.tm_min;
    const bool busy = setup_active() || update_mode || confirm_view || milestones_view || settings_view || shop_view ||
                      updates_view || battery_view || adv_up() || tank.tool != TOOL_HAND;
    const autokeep_did_t d = autokeep_tick(&tank, dt, minute, busy);
    if (d.trimmed || d.wiped || d.fed || d.lights || d.cage)
        printf("autokeep: %d fronds trimmed, %d algae cells wiped, %d pellets%s%s%s%s\n", d.trimmed, d.wiped, d.fed,
               d.lights > 0 ? ", lights on" : d.lights < 0 ? ", lights out" : "",
               d.cage & 1 ? ", the seed cup filled" : "", d.cage & 2 ? ", the water dish filled" : "", d.cage & 4 ? ", the floor cleaned" : "");
}

#ifdef PT_TABLET
/* ---- the battery (w3tank): read from /sys on a thread of its own, every 10 s ----
 * Never SDL_GetPowerInfo on the frame loop here: on Linux it asks UPower to Refresh the battery and waits,
 * and the W3-810's battery read fails in ACPI (GenericSerialBus over I2C), slowly - the tank stood still
 * for a moment every few seconds. The thread only reads files; the loop only reads two numbers.
 * No battery found or readable (the W3-810 today): plugged in at 100%, never the sim's draining pretend cell. */
#include <pthread.h>
#include <dirent.h>
#include <stdatomic.h>
enum { W3BAT_NONE, W3BAT_DISCHARGING, W3BAT_CHARGING, W3BAT_FULL, W3BAT_PLUGGED };
static atomic_int s_w3bat_state = W3BAT_NONE, s_w3bat_pct = -1;

static bool w3bat_read(const char *dir, const char *name, char *out, size_t n) {
    char p[512]; snprintf(p, sizeof p, "/sys/class/power_supply/%s/%s", dir, name);
    FILE *f = fopen(p, "r"); if (!f) return false;
    bool ok = fgets(out, (int)n, f) != NULL; fclose(f);
    if (ok) out[strcspn(out, "\r\n")] = 0;
    return ok;
}

static void *w3bat_thread(void *arg) {
    (void)arg;
    for (;;) {
        int st = W3BAT_NONE, pct = -1;
        DIR *d = opendir("/sys/class/power_supply");
        struct dirent *e;
        while (d && st == W3BAT_NONE && (e = readdir(d))) {
            char v[64];
            if (e->d_name[0] == '.' || !w3bat_read(e->d_name, "type", v, sizeof v) || strcmp(v, "Battery")) continue;
            if (w3bat_read(e->d_name, "present", v, sizeof v) && !strcmp(v, "0")) continue;
            if (!w3bat_read(e->d_name, "capacity", v, sizeof v)) continue;   /* (the W3-810: the read fails) */
            pct = atoi(v); if (pct < 0) pct = 0; if (pct > 100) pct = 100;
            st = W3BAT_PLUGGED;                                               /* "Not charging", "Unknown": on the charger */
            if (w3bat_read(e->d_name, "status", v, sizeof v)) {
                if (!strcmp(v, "Discharging")) st = W3BAT_DISCHARGING;
                else if (!strcmp(v, "Charging")) st = W3BAT_CHARGING;
                else if (!strcmp(v, "Full")) st = W3BAT_FULL;
            }
        }
        if (d) closedir(d);
        atomic_store(&s_w3bat_pct, pct); atomic_store(&s_w3bat_state, st);
        SDL_Delay(10000);
    }
    return NULL;
}

static void android_battery(uint32_t now) {
    (void)now;
    static bool started;
    if (!started) {
        started = true;
        pthread_t th;
        if (pthread_create(&th, NULL, w3bat_thread, NULL) == 0) pthread_detach(th);
    }
    const int pct = atomic_load(&s_w3bat_pct);
    switch (atomic_load(&s_w3bat_state)) {
    case W3BAT_DISCHARGING: sim_bat_state = BAT_ON_BATTERY; sim_bat_pct = (float)pct; break;
    case W3BAT_CHARGING:    sim_bat_state = BAT_CHARGING;   sim_bat_pct = (float)pct; break;
    case W3BAT_FULL:        sim_bat_state = BAT_FULL;       sim_bat_pct = (float)pct; break;
    case W3BAT_PLUGGED:     sim_bat_state = BAT_PLUGGED;    sim_bat_pct = (float)pct; break;
    default:                sim_bat_state = BAT_PLUGGED;    sim_bat_pct = 100;        break;
    }
}
#else
/* ---- the battery: the phone's own, read every 2 s ---- */
static void android_battery(uint32_t now) {
    static uint32_t at;
    if (at && now - at < 2000) return;
    at = now ? now : 1;
    int pct = -1;
    SDL_PowerState ps = SDL_GetPowerInfo(NULL, &pct);
    if (pct >= 0) sim_bat_pct = (float)(pct > 100 ? 100 : pct);
    switch (ps) {
    case SDL_POWERSTATE_ON_BATTERY: sim_bat_state = BAT_ON_BATTERY; break;
    case SDL_POWERSTATE_CHARGING:   sim_bat_state = BAT_CHARGING;   break;
    case SDL_POWERSTATE_CHARGED:    sim_bat_state = BAT_FULL;       break;
    case SDL_POWERSTATE_NO_BATTERY: sim_bat_state = BAT_PLUGGED; sim_bat_pct = 100; break;
    default: break;                 /* unknown: keep what we had */
    }
}
#endif

/* ---- the MENU button: top left, over the bare tank only ---- */
static bool s_and_btn_held, s_and_menu_req, s_and_back_req;

static bool android_btn_on(void) {
    return !update_mode && !milestones_view && !settings_view && !shop_view && !updates_view && !battery_view &&
           !confirm_view && !setup_active() && !adv_up() && selected_fish < 0 && tank.tool == TOOL_HAND &&
           !render_card_over_tank(&tank);
}
static SDL_FRect android_btn_rect(void) {          /* in the renderer's pixels */
    int ow = 0, oh = 0; SDL_GetCurrentRenderOutputSize(s_ren, &ow, &oh);
    const float s = oh * 0.085f, m = oh * 0.03f;
    return (SDL_FRect){ m, m, s, s };
}
static bool android_btn_hit(float wx, float wy) {  /* window coordinates */
    float x, y; SDL_RenderCoordinatesFromWindow(s_ren, wx, wy, &x, &y);
    const SDL_FRect r = android_btn_rect(), g = { r.x - r.w * 0.4f, r.y - r.h * 0.4f, r.w * 1.8f, r.h * 1.8f };   /* a finger's slack */
    return x >= g.x && x < g.x + g.w && y >= g.y && y < g.y + g.h;
}
static void android_draw_menu_button(void) {        /* after the tank's texture, before the present */
    if (!android_btn_on()) return;
    const SDL_FRect r = android_btn_rect();
    const bool dark = tank.night;
    SDL_SetRenderDrawBlendMode(s_ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(s_ren, 4, 18, 24, s_and_btn_held ? 220 : 150);
    SDL_RenderFillRect(s_ren, &r);
    const Uint8 a = dark ? 90 : (s_and_btn_held ? 255 : 190);
    SDL_SetRenderDrawColor(s_ren, 150, 215, 225, a);
    const float t = SDL_ceilf(r.h * 0.035f);
    for (float i = 0; i < t; i++) { const SDL_FRect b = { r.x + i, r.y + i, r.w - 2 * i, r.h - 2 * i }; SDL_RenderRect(s_ren, &b); }
    const float bw = r.w * 0.52f, bh = SDL_ceilf(r.h * 0.085f), bx = r.x + (r.w - bw) / 2;
    for (int k = 0; k < 3; k++) {
        const SDL_FRect bar = { bx, r.y + r.h * (0.30f + 0.20f * k) - bh / 2, bw, bh };
        SDL_RenderFillRect(s_ren, &bar);
    }
    SDL_SetRenderDrawBlendMode(s_ren, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(s_ren, 0, 0, 0, 255);   /* (the bars sim_present clears with) */
}

/* the poll loop hands every event here first; true = it was the phone's, not the tank's */
static bool android_ui_event(const SDL_Event *ev) {
    if (ev->type == SDL_EVENT_KEY_DOWN && ev->key.scancode == SDL_SCANCODE_AC_BACK) { if (!ev->key.repeat) s_and_back_req = true; return true; }
    if (ev->type == SDL_EVENT_KEY_UP && ev->key.scancode == SDL_SCANCODE_AC_BACK) return true;
    if (ev->type == SDL_EVENT_MOUSE_BUTTON_DOWN && ev->button.button == SDL_BUTTON_LEFT &&
        android_btn_on() && android_btn_hit(ev->button.x, ev->button.y)) { s_and_btn_held = true; return true; }
    if (ev->type == SDL_EVENT_MOUSE_BUTTON_UP && ev->button.button == SDL_BUTTON_LEFT && s_and_btn_held) {
        s_and_btn_held = false;
        if (android_btn_hit(ev->button.x, ev->button.y)) s_and_menu_req = true;
        return true;
    }
    return false;
}
/* a finger that landed on the button is the button's until it lifts: the tank never sees it */
static bool android_ui_holding(void) { return s_and_btn_held; }

/* ---- the dialogs ---- */
static int android_ask(const char *title, const char *msg, const char *const *labels, int n) {
    SDL_MessageBoxButtonData b[10];
    if (n > 10) n = 10;
    for (int i = 0; i < n; i++) b[i] = (SDL_MessageBoxButtonData){ i == n - 1 ? SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT : 0, i, labels[i] };
    const SDL_MessageBoxData d = { SDL_MESSAGEBOX_INFORMATION | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT, s_win, title, msg, n, b, NULL };
    int id = -1;
    if (!SDL_ShowMessageBox(&d, &id)) id = -1;
    last_ms = SDL_GetTicks();                        /* the tank stood still while the dialog was up: no long frame */
    return id;
}

#ifdef PT_CAGE
static const char ANDROID_HELP[] =
    "SEED: tap the seed cup to fill it, or Menu > Seed. WATER: tap the water dish, or Menu > Water.\n"
    "BIRDS: tap a bird for its card. Tap the card for the keeper page: badges, the shop, settings.\n"
    "CALL: rest a finger still in the cage. Birds that trust you come over.\n"
    "CLEAN: stroke along the floor of the cage to sweep the droppings away.\n"
    "MILLET: Menu > Scissors, then drag sideways across a spray to trim it. DONE puts them away.\n"
    "NIGHT: tap the folded cloth on top of the cage to cover it, tap the cover to lift it (or Menu > Cover).\n"
    "The cage also keeps itself: the cup and the dish are filled, a dirty floor swept, "
    "and the cover goes on at 21:30 and off at 7:00.\n"
    "Three quick taps scare the birds.\n"
#if defined(PT_TABLET) || defined(PT_MENU_QUIT)
    "MENU: the button at the top left. Menu > Quit saves and closes the cage.";
#else
    "MENU: the button at the top left, or Back.";
#endif
#else
static const char ANDROID_HELP[] =
    "FEED: tap along the very top edge of the water, or Menu > Feed.\n"
    "FISH: tap a fish for its card. Tap the card for the keeper page: "
    "badges, the shop, settings.\n"
    "CALL: rest a finger still in the water. Fish that trust you swim over.\n"
    "LIGHTS: double-tap the water.\n"
    "CLEAN: Menu > Sponge or Scissors (or tap a fish and pick one beside its card), then drag "
    "to wipe algae or sideways through the grass to trim it. DONE puts the tool away.\n"
    "The tank also keeps itself: tall grass is cut back, a dirty glass wiped, a hungry fish fed, "
    "and the light goes on at 7:00 and out at 21:30.\n"
    "DECOR: hold still on a decoration to move or sell it.\n"
    "Three quick taps scare the fish.\n"
#if defined(PT_TABLET) || defined(PT_MENU_QUIT)
    "MENU: the button at the top left. Menu > Quit saves and closes the tank.";
#else
    "MENU: the button at the top left, or Back.";
#endif
#endif

static void android_help(void) {
    static const char *const ok[] = { "Got it" };
    android_ask("How to play", ANDROID_HELP, ok, 1);
}

/* once, at the first start (a flag file beside the saves) */
static void android_first_help(void) {
    const char *home = getenv("HOME");
    if (!home) return;
    char path[512];
    snprintf(path, sizeof path, "%s/.cache/" PT_APP_DIR "/android-help-seen", home);
    FILE *f = fopen(path, "rb");
    if (f) { fclose(f); return; }
    android_help();
    if ((f = fopen(path, "wb")) != NULL) { fputs("1\n", f); fclose(f); }
}

static void android_close_pages(void) {
    if (milestones_view) { milestones_view = false; progression_ack_milestones(&tank); render_milestones_leave(); }
    if (shop_view) { shop_view = false; render_shop_leave(); }
    settings_view = updates_view = battery_view = false;
}

/* a tool from the box, straight from the menu: no card needed (render_tool_chip draws DONE without one) */
static void android_pick_tool(int tool, const char *name) {
    android_close_pages(); selected_fish = -1;
    tank_set_tool(&tank, tool);
    printf("menu: %s in hand\n", name);
}

static void android_menu(void) {
    enum { M_FEED, M_LIGHTS, M_KEEPER, M_SHOP, M_SPONGE, M_SCISSORS, M_HELP, M_QUIT, M_CLOSE, M_WATER };
#ifdef PT_CAGE   /* pocket-cage: the seed cup, the water dish and the cover in place of the feeding, the light and the sponge */
#if defined(PT_TABLET) || defined(PT_MENU_QUIT)
    static const char *const L[] = { "Seed", "Water", "Cover", "Keeper", "Shop", "Scissors", "Help", "Quit", "Close" };
    static const int ID[] = { M_FEED, M_WATER, M_LIGHTS, M_KEEPER, M_SHOP, M_SCISSORS, M_HELP, M_QUIT, M_CLOSE };
#else
    static const char *const L[] = { "Seed", "Water", "Cover", "Keeper", "Shop", "Scissors", "Help", "Close" };
    static const int ID[] = { M_FEED, M_WATER, M_LIGHTS, M_KEEPER, M_SHOP, M_SCISSORS, M_HELP, M_CLOSE };
#endif
    const char *const title = "Pocket Cage",
                      *const what = "Keeper: your birds, badges and settings. Shop: spend sand dollars.\n"
                                    "Scissors trim the millet: drag sideways across a spray, then DONE.";
#elif defined(PT_TABLET) || defined(PT_MENU_QUIT)   /* (w3tank) a desktop app, (apktank/legacy) Back and Home
                                                        under the game: the menu can also save and close it (the sim's Q) */
    static const char *const L[] = { "Feed", "Lights", "Keeper", "Shop", "Sponge", "Scissors", "Help", "Quit", "Close" };
    static const int ID[] = { M_FEED, M_LIGHTS, M_KEEPER, M_SHOP, M_SPONGE, M_SCISSORS, M_HELP, M_QUIT, M_CLOSE };
#else
    static const char *const L[] = { "Feed", "Lights", "Keeper", "Shop", "Sponge", "Scissors", "Help", "Close" };
    static const int ID[] = { M_FEED, M_LIGHTS, M_KEEPER, M_SHOP, M_SPONGE, M_SCISSORS, M_HELP, M_CLOSE };
#endif
#ifndef PT_CAGE
    const char *const title = "Pocket Tank",
                      *const what = "Keeper: your fish, badges and settings. Shop: spend sand dollars.\n"
                                    "Sponge wipes algae, Scissors trim the grass: drag, then DONE.";
#endif
    const int n = (int)(sizeof L / sizeof L[0]);
    const int at = android_ask(title, what, L, n);
    switch (at >= 0 && at < n ? ID[at] : M_CLOSE) {
#ifdef PT_CAGE
    case M_FEED: case M_WATER: {                     /* a tap on the cup or the dish, as a finger would */
        if (tank.tool != TOOL_HAND) tank_set_tool(&tank, TOOL_HAND);
        float x, y;
        if (ID[at] == M_FEED) cage_seed_spot(&x, &y); else cage_water_spot(&x, &y);
        tank_touch_tap(&tank, x, y);
        printf("menu: the %s filled\n", ID[at] == M_FEED ? "seed cup" : "water dish");
        break; }
    case M_LIGHTS: cage_cover_toggle(&tank); printf("menu: the cover %s\n", tank_light_off_kept(&tank) ? "down" : "up"); break;
#else
    case M_FEED: {                                   /* a pinch at the surface, as a tap on the top edge drops it */
        if (tank.tool != TOOL_HAND) tank_set_tool(&tank, TOOL_HAND);
        const float x = TANK_W * (0.30f + 0.40f * (float)rand() / (float)RAND_MAX);
        tank_touch_tap(&tank, x, tank_glass_top(x) + 4);
        printf("menu: fed at x %.0f\n", x);
        break; }
    case M_LIGHTS: tank_toggle_light(&tank); printf("menu: lights %s\n", tank.night ? "out" : "on"); break;
#endif
    case M_KEEPER: android_close_pages(); selected_fish = -1; milestones_view = true; break;
    case M_SHOP: android_close_pages(); selected_fish = -1; shop_view = true; break;
    case M_SPONGE: android_pick_tool(TOOL_SPONGE, "sponge"); break;
    case M_SCISSORS: android_pick_tool(TOOL_SCISSORS, "scissors"); break;
    case M_HELP: android_help(); break;
    case M_QUIT: { SDL_Event q; SDL_zero(q); q.type = SDL_EVENT_QUIT; SDL_PushEvent(&q); printf("menu: quit\n"); break; }   /* the loop saves, then stops */
    default: break;
    }
}

/* after the poll loop: Back closes what is open (a card, a page), else opens the menu; the button opens the menu */
static void android_ui_after_events(void) {
    static int looks;
    if (looks < 90 && ++looks == 90) android_first_help();   /* (~1.5 s in: the tank drawn behind it first) */
    const bool back = s_and_back_req, menu = s_and_menu_req;
    s_and_back_req = s_and_menu_req = false;
    if (back) {
        if (update_mode || confirm_view || setup_active() || adv_up()) return;   /* those flows have their own BACK / CANCEL */
        if (milestones_view || settings_view || shop_view || updates_view || battery_view) { android_close_pages(); return; }
        if (selected_fish >= 0) { selected_fish = -1; return; }
        if (tank.tool != TOOL_HAND) { tank_set_tool(&tank, TOOL_HAND); return; }
        android_menu();
    } else if (menu) android_menu();
}
