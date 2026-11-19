package com.generalsx.zerohour;

import android.app.Activity;
import android.content.Context;
import android.content.SharedPreferences;
import android.view.Window;
import androidx.core.view.WindowCompat;
import androidx.core.view.WindowInsetsControllerCompat;

public final class ThemeHelper {
    public static final int PALETTE_DEFAULT_CYAN = 0;
    public static final int PALETTE_TACTICAL_GOLD = 1;
    public static final int PALETTE_TACTICAL_GREEN = 2;
    public static final int PALETTE_DESERT_SAND = 3;
    public static final int PALETTE_RED_ALERT = 4;

    public static final String PREF_PALETTE = "launcher_theme_palette";

    private ThemeHelper() {}

    public static int getPalette(Context context) {
        if (context == null) return PALETTE_DEFAULT_CYAN;
        return context.getSharedPreferences(SetupActivity.PREFS_NAME, Context.MODE_PRIVATE)
            .getInt(PREF_PALETTE, PALETTE_DEFAULT_CYAN);
    }

    public static void setPalette(Context context, int paletteId) {
        if (context == null) return;
        context.getSharedPreferences(SetupActivity.PREFS_NAME, Context.MODE_PRIVATE)
            .edit().putInt(PREF_PALETTE, paletteId).apply();
    }

    public static int getPrimaryColor(Context context) {
        switch (getPalette(context)) {
            case PALETTE_TACTICAL_GOLD:
                return 0xFFFFB300; // Gold
            case PALETTE_TACTICAL_GREEN:
                return 0xFF7CB342; // Olive Green
            case PALETTE_DESERT_SAND:
                return 0xFFD4A373; // Desert Sand
            case PALETTE_RED_ALERT:
                return 0xFFFF5252; // Red Alert
            case PALETTE_DEFAULT_CYAN:
            default:
                return 0xFF00E5FF; // Electric Cyan
        }
    }

    public static int getPrimaryContainerColor(Context context) {
        switch (getPalette(context)) {
            case PALETTE_TACTICAL_GOLD:
                return 0xFF4A3500;
            case PALETTE_TACTICAL_GREEN:
                return 0xFF253D0A;
            case PALETTE_DESERT_SAND:
                return 0xFF4A3420;
            case PALETTE_RED_ALERT:
                return 0xFF4A1212;
            case PALETTE_DEFAULT_CYAN:
            default:
                return 0xFF003E47;
        }
    }

    public static void apply(Activity activity) {
        if (activity == null) return;
        switch (getPalette(activity)) {
            case PALETTE_TACTICAL_GOLD:
                activity.setTheme(R.style.Theme_GeneralsZHSettingsGold);
                break;
            case PALETTE_TACTICAL_GREEN:
                activity.setTheme(R.style.Theme_GeneralsZHSettingsGreen);
                break;
            case PALETTE_DESERT_SAND:
                activity.setTheme(R.style.Theme_GeneralsZHSettingsDesert);
                break;
            case PALETTE_RED_ALERT:
                activity.setTheme(R.style.Theme_GeneralsZHSettingsCrimson);
                break;
            case PALETTE_DEFAULT_CYAN:
            default:
                activity.setTheme(R.style.Theme_GeneralsZHSettings);
                break;
        }
    }

    public static void applyBars(Activity activity) {
        Window window = activity.getWindow();
        WindowInsetsControllerCompat controller =
            WindowCompat.getInsetsController(window, window.getDecorView());
        if (controller != null) {
            controller.setAppearanceLightStatusBars(false);
            controller.setAppearanceLightNavigationBars(false);
        }
    }

    public static int accentColor(Context ctx) {
        return getPrimaryColor(ctx);
    }

    public static int mapColor(Context context, int colorRes) {
        if (context == null) return 0xFF000000;
        if (colorRes == R.color.gzh_primary || colorRes == R.color.gzh_accent || colorRes == R.color.gzh_gold) {
            return getPrimaryColor(context);
        }
        return context.getColor(colorRes);
    }
}
