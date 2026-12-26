package com.hellovoid.liquiddock;

import android.graphics.Point;
import android.view.View;

import java.lang.reflect.Method;
import java.util.ArrayList;

/** Cached bridge to HyperOS realtime pass-window/background blur entry points. */
final class MiBlurBridge {
    private static final Method SET_PASS_WINDOW_BLUR_ENABLED;
    private static final Method SET_MI_VIEW_BLUR_MODE;
    private static final Method SET_MI_BACKGROUND_BLUR_MODE;
    private static final Method SET_MI_BACKGROUND_BLUR_RADIUS;
    private static final Method SET_MI_BACKGROUND_BLEND_COLORS;
    private static final Method CLEAR_MI_BACKGROUND_BLEND_COLOR;
    private static final boolean PASS_BLUR_AVAILABLE;

    static {
        Method passEnabled = null;
        Method viewBlurMode = null;
        Method backgroundMode = null;
        Method backgroundRadius = null;
        Method backgroundBlendColors = null;
        Method clearBackgroundBlendColor = null;
        boolean passAvailable = false;
        try {
            passEnabled = View.class.getMethod("setPassWindowBlurEnabled", boolean.class);
            viewBlurMode = View.class.getMethod("setMiViewBlurMode", int.class);
            backgroundMode = View.class.getMethod("setMiBackgroundBlurMode", int.class);
            backgroundRadius = View.class.getMethod("setMiBackgroundBlurRadius", int.class);
            backgroundBlendColors = View.class.getMethod(
                    "setMiBackgroundBlendColors", ArrayList.class);
            clearBackgroundBlendColor = View.class.getMethod("clearMiBackgroundBlendColor");
            passAvailable = true;
        } catch (Throwable ignored) {
            // Fail closed when compositor pass-window blur APIs are absent.
        }
        SET_PASS_WINDOW_BLUR_ENABLED = passEnabled;
        SET_MI_VIEW_BLUR_MODE = viewBlurMode;
        SET_MI_BACKGROUND_BLUR_MODE = backgroundMode;
        SET_MI_BACKGROUND_BLUR_RADIUS = backgroundRadius;
        SET_MI_BACKGROUND_BLEND_COLORS = backgroundBlendColors;
        CLEAR_MI_BACKGROUND_BLEND_COLOR = clearBackgroundBlendColor;
        PASS_BLUR_AVAILABLE = passAvailable;
    }

    private MiBlurBridge() {}

    /**
     * Restore only the compositor backdrop radius without replaying the vendor blur mode or
     * pass-window enable state. HyperOS 307 rewrites this radius during HOME/RECENTS transitions.
     */
    static boolean setPassWindowBlurRadius(View view, int radiusPx) {
        if (!PASS_BLUR_AVAILABLE || view == null) return false;
        int safeRadius = Math.max(0, Math.min(400, radiusPx));
        try {
            Object result = SET_MI_BACKGROUND_BLUR_RADIUS.invoke(view, safeRadius);
            return !(result instanceof Boolean) || (Boolean) result;
        } catch (Throwable e) {
            // Radius repair is deliberately non-destructive: do not disable the vendor material
            // when one repair attempt fails.
            MainHook.log("[DC] pass window blur radius repair failed: " + e);
            return false;
        }
    }

    /** Enable only window pass-through on a parent/root material owner. */
    static boolean setPassWindowBlurEnabled(View view, boolean enabled) {
        if (!PASS_BLUR_AVAILABLE || view == null) return false;
        try {
            Object result = SET_PASS_WINDOW_BLUR_ENABLED.invoke(view, enabled);
            return !(result instanceof Boolean) || (Boolean) result;
        } catch (Throwable e) {
            MainHook.log("[DC] pass window blur enable failed: " + e);
            return false;
        }
    }

    /** Apply realtime blur to content behind {@code view}; this is not self/content blur. */
    static boolean applyPassWindowBlur(View view, int radiusPx) {
        return applyPassWindowBlur(view, radiusPx, null);
    }

    /** Exact HyperOS background-material path with optional compositor blend colors. */
    static boolean applyPassWindowBlur(
            View view, int radiusPx, ArrayList<Point> blendColors) {
        if (!PASS_BLUR_AVAILABLE || view == null) return false;
        int safeRadius = Math.max(0, Math.min(400, radiusPx));
        try {
            SET_PASS_WINDOW_BLUR_ENABLED.invoke(view, true);
            SET_MI_BACKGROUND_BLUR_MODE.invoke(view, 1);
            Object result = SET_MI_BACKGROUND_BLUR_RADIUS.invoke(view, safeRadius);
            SET_MI_VIEW_BLUR_MODE.invoke(view, 1);
            if (blendColors != null) {
                SET_MI_BACKGROUND_BLEND_COLORS.invoke(view, new ArrayList<>(blendColors));
            } else {
                CLEAR_MI_BACKGROUND_BLEND_COLOR.invoke(view);
            }
            if (result instanceof Boolean && !((Boolean) result)) {
                clearPassWindowBlur(view);
                return false;
            }
            return true;
        } catch (Throwable e) {
            clearPassWindowBlur(view);
            MainHook.log("[DC] pass window blur failed: " + e);
            return false;
        }
    }

    static void clearPassWindowBlur(View view) {
        if (!PASS_BLUR_AVAILABLE || view == null) return;
        try {
            SET_PASS_WINDOW_BLUR_ENABLED.invoke(view, false);
        } catch (Throwable ignored) {}
        try {
            SET_MI_VIEW_BLUR_MODE.invoke(view, 0);
        } catch (Throwable ignored) {}
        try {
            SET_MI_BACKGROUND_BLUR_MODE.invoke(view, 0);
        } catch (Throwable ignored) {}
        try {
            SET_MI_BACKGROUND_BLUR_RADIUS.invoke(view, 0);
        } catch (Throwable ignored) {}
        try {
            CLEAR_MI_BACKGROUND_BLEND_COLOR.invoke(view);
        } catch (Throwable ignored) {}
    }
}
