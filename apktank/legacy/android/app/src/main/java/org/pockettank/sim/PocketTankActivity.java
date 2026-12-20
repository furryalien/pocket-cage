package org.pockettank.sim;

import android.app.AlertDialog;
import android.content.DialogInterface;
import android.graphics.Color;
import android.graphics.PixelFormat;
import android.os.Build;
import android.os.Bundle;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import org.libsdl.app.SDLActivity;

/* apktank/legacy: the pocket-tank simulator (sim/) in SDL2 2.26's activity, for Android 4.1+:
 * libSDL2.so, then libmain_<h>.so (the cage's height: pickMain) or the tank's libmain.so
 * (apktank/platform/android_main.c + the sim, through
 * legacy/compat's SDL3-on-SDL2 header). apktank/android's activity, less what API 16 lacks
 * (the display cutout, the insets controller: SDL2 hides the bars itself).
 *
 * Before Android 4.4 (API 19) no app can hide a tablet's system bar (Back, Home and the clock
 * across the bottom: no immersive mode, and HIDE_NAVIGATION leaves the tablet bar alone). There
 * the game goes in a window of its own above the bar (TYPE_SYSTEM_ERROR, laid out over the whole
 * screen, SYSTEM_ALERT_WINDOW), shown while the activity has focus and taken away on pause, so
 * the lock screen and other apps are never covered. The window takes no focus, so the activity
 * keeps it and SDL runs as before; touches go to the game. With Back and Home under it, the
 * sim's menu has Quit (PT_MENU_QUIT, CMakeLists.txt). */
public class PocketTankActivity extends SDLActivity {
    /* pocket-cage: one library a screen shape (libmain_<height>.so, the cage 410 wide): the one whose
     * cage covers the most of the whole panel, stood up (the game covers the system bar, so the bar's
     * strip counts): 800 x 1280 656, 600 x 1024 700, 16:9 720. The tank's build has the one libmain.so. */
    private static String sMain;

    private String pickMain() {
        String hs = BuildConfig.CAGE_HEIGHTS;
        if (hs == null || hs.isEmpty()) return "main";
        int[] screen = rawScreenSize();
        float sw = Math.min(screen[0], screen[1]), sh = Math.max(screen[0], screen[1]);
        String best = null; float bestCover = -1;
        for (String h : hs.split(",")) {
            float cw = 410f, ch = Float.parseFloat(h.trim());
            float sc = Math.min(sw / cw, sh / ch);                  /* fit inside, as the sim's scaler */
            float cover = (cw * sc * ch * sc) / (sw * sh);
            if (cover > bestCover + 1e-4f) { bestCover = cover; best = h.trim(); }
        }
        android.util.Log.i("pocket-cage", "screen " + (int) sw + "x" + (int) sh + ": the cage 410x" + best
                           + " (covers " + Math.round(bestCover * 100) + "%)");
        return "main_" + best;
    }

    @Override
    protected String[] getLibraries() {
        if (sMain == null) sMain = pickMain();
        return new String[] { "SDL2", sMain };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (Build.VERSION.SDK_INT < 19 && mLayout != null) {
            ViewGroup parent = (ViewGroup) mLayout.getParent();
            if (parent != null) parent.removeView(mLayout);
            View black = new View(this);
            black.setBackgroundColor(Color.BLACK);
            setContentView(black);
            int[] screen = rawScreenSize();
            barLp = new WindowManager.LayoutParams(
                screen[0], screen[1],               /* (MATCH_PARENT stops at the bar; NO_LIMITS lets a size pass it) */
                WindowManager.LayoutParams.TYPE_SYSTEM_ERROR,
                WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                    | WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN
                    | WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS
                    | WindowManager.LayoutParams.FLAG_FULLSCREEN
                    | WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON,
                PixelFormat.OPAQUE);
            barLp.gravity = Gravity.LEFT | Gravity.TOP;
            barLp.setTitle("pocket-cage");
        }
    }

    /* the whole panel, the bar's strip too: Display.getRawWidth/Height (API 14 - 16, hidden), else getRealSize (17+) */
    private int[] rawScreenSize() {
        android.view.Display d = getWindowManager().getDefaultDisplay();
        try {
            int w = (Integer) android.view.Display.class.getMethod("getRawWidth").invoke(d);
            int h = (Integer) android.view.Display.class.getMethod("getRawHeight").invoke(d);
            boolean upright = getResources().getConfiguration().orientation
                              == android.content.res.Configuration.ORIENTATION_PORTRAIT;
            if (upright != (h > w)) { int t = w; w = h; h = t; }   /* (as the screen is turned now) */
            return new int[] { w, h };
        } catch (Exception e) {
            android.graphics.Point p = new android.graphics.Point();
            if (Build.VERSION.SDK_INT >= 17) d.getRealSize(p); else d.getSize(p);
            return new int[] { p.x, p.y };
        }
    }

    /* (API < 19) the game's window above the system bar: null when the bar can be hidden */
    private WindowManager.LayoutParams barLp;
    private boolean overBar;

    private void coverBar(boolean on) {
        if (barLp == null || mLayout == null || on == overBar) return;
        WindowManager wm = (WindowManager) getSystemService(WINDOW_SERVICE);
        try {
            if (on) {                           /* sized now: the cage turns the screen upright after onCreate */
                int[] screen = rawScreenSize();
                barLp.width = screen[0]; barLp.height = screen[1];
                wm.addView(mLayout, barLp);
            } else wm.removeView(mLayout);
            overBar = on;
        } catch (RuntimeException e) {          /* no SYSTEM_ALERT_WINDOW: the game stays in the activity */
            android.util.Log.w("pocket-tank", "cover the system bar: " + e);
            barLp = null;
            if (mLayout.getParent() == null) setContentView(mLayout);
        }
    }

    /* turned while shown (started upright, under the lock screen or from an upright launcher):
     * the window to the panel's size as it stands now, or SDL's surface keeps the old shape */
    @Override
    public void onConfigurationChanged(android.content.res.Configuration c) {
        super.onConfigurationChanged(c);
        if (!overBar || barLp == null) return;
        int[] screen = rawScreenSize();
        if (barLp.width == screen[0] && barLp.height == screen[1]) return;
        barLp.width = screen[0]; barLp.height = screen[1];
        ((WindowManager) getSystemService(WINDOW_SERVICE)).updateViewLayout(mLayout, barLp);
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        if (hasFocus) coverBar(true);           /* (not onResume: under the lock screen it resumes unfocused) */
        super.onWindowFocusChanged(hasFocus);
    }

    @Override
    protected void onPause() {
        super.onPause();
        coverBar(false);
    }

    /* Menu > Quit: the sim has saved and SDL_main returned; a new process for the next start,
     * as SDL2 leaves the sim's statics as they were */
    @Override
    protected void onDestroy() {
        coverBar(false);
        boolean quit = isFinishing();
        super.onDestroy();
        if (quit) System.exit(0);
    }

    private int dp(float v) {
        return (int) TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v, getResources().getDisplayMetrics());
    }

    /* SDL_ShowMessageBox's dialog (the sim's menu and HOW TO PLAY, android_ui.inc), as in
     * apktank/android: the buttons three to a row, Back or a tap outside answers with the
     * ESCAPE button, a long message reads from the left and scrolls. The answer goes back
     * the way SDL's does: messageboxSelection, then a notify on dismiss. */
    @Override
    protected void messageboxCreateAndShow(Bundle args) {
        final String[] texts = args.getStringArray("buttonTexts");
        final int[] ids = args.getIntArray("buttonIds");
        final int[] flags = args.getIntArray("buttonFlags");
        int esc = -1;
        for (int i = 0; i < ids.length; i++) {
            if ((flags[i] & 0x00000002) != 0) esc = ids[i];   /* SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT */
        }
        final int cancelId = esc;

        final AlertDialog dialog = new AlertDialog.Builder(this, AlertDialog.THEME_DEVICE_DEFAULT_DARK).create();
        dialog.setTitle(args.getString("title"));
        dialog.setCancelable(true);
        dialog.setCanceledOnTouchOutside(true);
        dialog.setOnCancelListener(new DialogInterface.OnCancelListener() {
            @Override
            public void onCancel(DialogInterface d) {
                messageboxSelection[0] = cancelId;
            }
        });
        dialog.setOnDismissListener(new DialogInterface.OnDismissListener() {
            @Override
            public void onDismiss(DialogInterface d) {
                synchronized (messageboxSelection) {
                    messageboxSelection.notify();
                }
            }
        });

        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(dp(20), dp(8), dp(20), dp(12));

        String msg = args.getString("message");
        if (msg != null && msg.length() > 0) {
            TextView message = new TextView(this);
            message.setText(msg);
            message.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
            message.setLineSpacing(0, 1.15f);
            int lines = msg.split("\n").length;
            message.setGravity(lines > 2 ? Gravity.LEFT : Gravity.CENTER_HORIZONTAL);
            message.setPadding(0, 0, 0, dp(12));
            content.addView(message);
        }

        final int perRow = 3;
        LinearLayout row = null;
        for (int i = 0; i < texts.length; i++) {
            if (i % perRow == 0) {
                row = new LinearLayout(this);
                row.setOrientation(LinearLayout.HORIZONTAL);
                row.setGravity(Gravity.CENTER);
                content.addView(row, new LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
            }
            Button b = new Button(this);
            b.setText(texts[i]);
            b.setAllCaps(false);
            final int id = ids[i];
            b.setOnClickListener(new View.OnClickListener() {
                @Override
                public void onClick(View v) {
                    messageboxSelection[0] = id;
                    dialog.dismiss();
                }
            });
            LinearLayout.LayoutParams lp = texts.length == 1
                ? new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT)
                : new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
            lp.setMargins(dp(4), dp(4), dp(4), dp(4));
            row.addView(b, lp);
        }

        ScrollView scroll = new ScrollView(this);
        scroll.addView(content);
        dialog.setView(scroll);
        if (overBar) dialog.getWindow().setType(WindowManager.LayoutParams.TYPE_SYSTEM_ERROR);   /* above the game's window */
        dialog.show();
    }
}
