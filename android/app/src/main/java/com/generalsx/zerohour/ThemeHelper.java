package com.generalsx.zerohour;

import android.app.Activity;
import android.content.Context;
import android.util.SparseIntArray;
import android.view.Window;
import androidx.core.view.WindowCompat;
import androidx.core.view.WindowInsetsControllerCompat;

/**
 * GeneralsX @feature Flux Build 26/10/2026
 * The launcher's default is the true-dark palette: #000000 ground, charcoal surfaces,
 * #6FB3BD muted cyan and #C7A45C muted gold.
 *
 * GeneralsX @feature Flux Build 05/11/2026 Launcher themes. The player picks one of five
 * (Interface tab). Every launcher colour goes through mapColor() (UiKit.color/tint), which swaps a
 * gzh_<role> resource for the theme's gzh_<theme>_<role> (colors_flux_themes.xml, generated from a
 * few base colours per theme), and apply() selects the matching XML theme (themes_flux.xml) so
 * dialogs, switches and the window background follow too. The game itself is not affected.
 */
final class ThemeHelper {
    static final int TACTICAL = 0;
    static final int GDI = 1;
    static final int NOD = 2;
    static final int GLA = 3;
    static final int DESERT = 4;
    static final int GRAY = 5;
    static final int AMOLED = 6;
    static final int CAMO = 7;
    static final int CYBER = 8;
    static final int GREEN = 9;
    // GeneralsX @feature Flux Build 06/12/2026 v1.5 (owner) "Custom": the player's own main, background and text colours;
    // every other launcher colour is worked out from them (customRole). Material's own widgets take the XML theme of the
    // built-in palette nearest to them (customBase: Desert for a light background, else the dark palette whose main
    // colour is nearest in hue). Written new; the launcher only, the game never changes.
    static final int CUSTOM = 10;
    static final int COUNT = 11;
    private static final String KEY_C_ACCENT = "custom_accent";
    private static final String KEY_C_BACKGROUND = "custom_background";
    private static final String KEY_C_TEXT = "custom_text";
    static final int DEFAULT_C_ACCENT = 0xFF6FB3BD, DEFAULT_C_BACKGROUND = 0xFF0B0F10, DEFAULT_C_TEXT = 0xFFE7ECEC;
    // GeneralsX @feature Flux Build 05/11/2026 Five more (Gray, AMOLED Black -- pure #000000 for OLED
    // screens --, Desert Camo, Cyberpunk, Classic Green); the order here is the order in the list.

    private static final String PREFS = "flux_launcher_theme";
    private static final String KEY_THEME = "theme";
    private static final String[] RESOURCE_KEYS = { null, "gdi", "nod", "gla", "desert", "gray", "amoled", "camo", "cyber", "green" };
    private static final int[] STYLES = {
        R.style.Theme_GeneralsZHSettings, R.style.Theme_GeneralsZHSettingsGdi, R.style.Theme_GeneralsZHSettingsNod,
        R.style.Theme_GeneralsZHSettingsGla, R.style.Theme_GeneralsZHSettingsDesert,
        R.style.Theme_GeneralsZHSettingsGray, R.style.Theme_GeneralsZHSettingsAmoled, R.style.Theme_GeneralsZHSettingsCamo,
        R.style.Theme_GeneralsZHSettingsCyber, R.style.Theme_GeneralsZHSettingsGreen,
    };

    // Resolved colours of the current theme, by gzh_* resource id. Cleared when the theme changes.
    private static final SparseIntArray sCache = new SparseIntArray();
    private static int sCacheMode = -1;

    private ThemeHelper() {}

    static int getMode(Context context) {
        int mode = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).getInt(KEY_THEME, TACTICAL);
        return mode >= 0 && mode < COUNT ? mode : TACTICAL;
    }

    /** {main, background, text} as chosen (opaque ARGB). */
    static int[] customColors(Context context) {
        android.content.SharedPreferences p = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
        return new int[] { 0xFF000000 | p.getInt(KEY_C_ACCENT, DEFAULT_C_ACCENT), 0xFF000000 | p.getInt(KEY_C_BACKGROUND, DEFAULT_C_BACKGROUND),
            0xFF000000 | p.getInt(KEY_C_TEXT, DEFAULT_C_TEXT) };
    }

    /** Saves the three colours and switches to the custom theme. */
    static void setCustom(Context context, int accent, int background, int text) {
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit().putInt(KEY_C_ACCENT, accent | 0xFF000000)
            .putInt(KEY_C_BACKGROUND, background | 0xFF000000).putInt(KEY_C_TEXT, text | 0xFF000000).apply();
        setMode(context, CUSTOM);
    }

    static double luminance(int c) {
        double[] v = { ((c >> 16) & 0xFF) / 255.0, ((c >> 8) & 0xFF) / 255.0, (c & 0xFF) / 255.0 };
        for (int i = 0; i < 3; i++) v[i] = v[i] <= 0.03928 ? v[i] / 12.92 : Math.pow((v[i] + 0.055) / 1.055, 2.4);
        return 0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2];
    }

    static double contrast(int a, int b) {
        double x = luminance(a) + 0.05, y = luminance(b) + 0.05;
        return x > y ? x / y : y / x;
    }

    static int blend(int from, int to, float f) {
        f = Math.max(0f, Math.min(1f, f));
        int r = Math.round(((from >> 16) & 0xFF) + ((((to >> 16) & 0xFF) - ((from >> 16) & 0xFF)) * f));
        int g = Math.round(((from >> 8) & 0xFF) + ((((to >> 8) & 0xFF) - ((from >> 8) & 0xFF)) * f));
        int b = Math.round((from & 0xFF) + (((to & 0xFF) - (from & 0xFF)) * f));
        return 0xFF000000 | (r << 16) | (g << 8) | b;
    }

    private static int alpha(int c, int a) { return (c & 0x00FFFFFF) | (a << 24); }

    /**
     * The three colours made readable: text at least 4.5:1 on the background (else white or black, whichever reads
     * better) and the main colour at least 3:1 (moved toward the text colour until it is). What the preview shows.
     */
    static int[] readable(int accent, int background, int text) {
        background |= 0xFF000000;
        if (contrast(text, background) < 4.5) {
            text = contrast(0xFFFFFFFF, background) >= contrast(0xFF000000, background) ? 0xFFFFFFFF : 0xFF000000;
        }
        int a = accent | 0xFF000000;
        for (int i = 1; i <= 10 && contrast(a, background) < 3.0; i++) a = blend(accent | 0xFF000000, text, i * 0.1f);
        return new int[] { a, background, text | 0xFF000000 };
    }

    private static float hue(int c) {
        float[] hsv = new float[3];
        android.graphics.Color.colorToHSV(c, hsv);
        return hsv[1] < 0.15f ? -1f : hsv[0];
    }

    /** The built-in palette whose XML theme the custom one stands on (see CUSTOM). */
    static int customBase(Context context) {
        int[] c = readable(customColors(context)[0], customColors(context)[1], customColors(context)[2]);
        if (luminance(c[1]) > 0.4) return DESERT;
        float h = hue(c[0]);
        if (h < 0) return GRAY;
        int[] dark = { TACTICAL, GDI, NOD, GLA, CAMO, CYBER, GREEN };
        int[] prim = { R.color.gzh_primary, R.color.gzh_gdi_primary, R.color.gzh_nod_primary, R.color.gzh_gla_primary,
            R.color.gzh_camo_primary, R.color.gzh_cyber_primary, R.color.gzh_green_primary };
        int best = TACTICAL;
        float bestD = 999f;
        for (int i = 0; i < dark.length; i++) {
            float ph = hue(context.getColor(prim[i]));
            if (ph < 0) continue;
            float d = Math.abs(ph - h);
            d = Math.min(d, 360f - d);
            if (d < bestD) { bestD = d; best = dark[i]; }
        }
        return best;
    }

    /** A gzh_* role ("surface", "primary", ...) worked out from the custom colours, or null to take the base palette's. */
    static Integer customRole(Context context, String role) {
        int[] c = readable(customColors(context)[0], customColors(context)[1], customColors(context)[2]);
        int a = c[0], bg = c[1], t = c[2];
        int onA = contrast(0xFFFFFFFF, a) >= contrast(0xFF000000, a) ? 0xFFFFFFFF : 0xFF000000;
        switch (role) {
            case "background": case "primary_dark": return bg;
            case "surface": return blend(bg, t, 0.03f);
            case "surface_container_low": return blend(bg, t, 0.05f);
            case "surface_container": return blend(bg, t, 0.08f);
            case "surface_container_high": return blend(bg, t, 0.11f);
            case "surface_container_highest": return blend(bg, t, 0.15f);
            case "on_surface": return t;
            case "on_surface_variant": return blend(t, bg, 0.28f);
            case "on_surface_faint": return blend(t, bg, 0.5f);
            case "outline": return blend(bg, t, 0.2f);
            case "outline_variant": return alpha(a, 0x1F);
            case "primary": case "accent": case "status_ok": return a;
            case "on_primary": return onA;
            case "primary_container": return blend(bg, a, 0.3f);
            case "on_primary_container": return contrast(blend(t, a, 0.25f), blend(bg, a, 0.3f)) >= 4.5 ? blend(t, a, 0.25f) : t;
            case "on_surface_disabled": return alpha(t, 0x61);
            case "container_disabled": return alpha(t, 0x1F);
            case "ripple_light": return alpha(a, 0x1F);
            case "ripple_primary": return alpha(a, 0x33);
            default: return null;
        }
    }

    static void setMode(Context context, int mode) {
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit()
            .putInt(KEY_THEME, mode >= 0 && mode < COUNT ? mode : TACTICAL).apply();
        synchronized (sCache) {
            sCache.clear();
            sCacheMode = -1;
            sCustomBase = -1;
        }
    }

    static boolean isLight(Context context) {
        int mode = getMode(context);
        return mode == DESERT || (mode == CUSTOM && customBase(context) == DESERT);
    }

    private static int sCustomBase = -1; // customBase, worked out once per theme change

    static int mapColor(Context context, int colorRes) {
        int mode = getMode(context);
        final boolean custom = mode == CUSTOM;
        if (custom) {
            if (sCustomBase < 0) sCustomBase = customBase(context);
            mode = sCustomBase;
        }
        if (mode == TACTICAL && !custom) {
            return context.getColor(colorRes);
        }
        synchronized (sCache) {
            final int cacheKey = custom ? CUSTOM : mode;
            if (sCacheMode != cacheKey) {
                sCache.clear();
                sCacheMode = cacheKey;
            }
            int index = sCache.indexOfKey(colorRes);
            if (index >= 0) {
                return sCache.valueAt(index);
            }
            int color = context.getColor(colorRes);
            try {
                String name = context.getResources().getResourceEntryName(colorRes);
                Integer own = custom && name.startsWith("gzh_") ? customRole(context, name.substring(4)) : null;
                if (own != null) {
                    color = own;
                } else if (name.startsWith("gzh_") && mode != TACTICAL) {
                    int themed = context.getResources().getIdentifier(
                        "gzh_" + RESOURCE_KEYS[mode] + "_" + name.substring(4), "color", context.getPackageName());
                    if (themed != 0) {
                        color = context.getColor(themed);
                    }
                }
            } catch (android.content.res.Resources.NotFoundException ignored) {
                // Not a named colour resource: keep its own value.
            }
            sCache.put(colorRes, color);
            return color;
        }
    }

    static void apply(Activity activity) {
        int mode = getMode(activity);
        activity.setTheme(STYLES[mode == CUSTOM ? customBase(activity) : mode]);
    }

    static void applyBars(Activity activity) {
        Window window = activity.getWindow();
        WindowInsetsControllerCompat controller =
            WindowCompat.getInsetsController(window, window.getDecorView());
        if (controller != null) {
            boolean light = isLight(activity);
            controller.setAppearanceLightStatusBars(light);
            controller.setAppearanceLightNavigationBars(light);
        }
    }

    static int accentColor(Context ctx) {
        return mapColor(ctx, R.color.gzh_accent);
    }
}
