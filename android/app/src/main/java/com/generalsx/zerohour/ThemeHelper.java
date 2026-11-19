package com.generalsx.zerohour;

import android.app.Activity;
import android.content.Context;
import android.view.Window;
import androidx.core.view.WindowCompat;
import androidx.core.view.WindowInsetsControllerCompat;

/**
 * GeneralsX @feature Flux Build v1.1.2 23/10/2026
 * Hardcoded to always use the default Flux "Tactical Dark Palette" (#09111A Void Navy, #00E5FF Electric Cyan).
 */
final class ThemeHelper {
    static final int STANDARD = 0;
    static final int NAVY = 1;
    static final int DAY = 2;
    static final int SYSTEM = 3;

    private ThemeHelper() {}

    static int getMode(Context context) {
        return STANDARD;
    }

    static void setMode(Context context, int mode) {}

    static int palette(Context context) {
        return STANDARD;
    }

    static int mapColor(Context context, int colorRes) {
        return context.getColor(colorRes);
    }

    static void apply(Activity activity) {
        activity.setTheme(R.style.Theme_GeneralsZHSettings);
    }

    static void applyBars(Activity activity) {
        Window window = activity.getWindow();
        WindowInsetsControllerCompat controller =
            WindowCompat.getInsetsController(window, window.getDecorView());
        if (controller != null) {
            controller.setAppearanceLightStatusBars(false);
            controller.setAppearanceLightNavigationBars(false);
        }
    }

    static int accentColor(Context ctx) {
        return 0xFF00E5FF; // Default Electric Cyan
    }
}
