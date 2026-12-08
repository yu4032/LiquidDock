package com.hellovoid.liquiddock;

import android.view.Surface;
import android.view.SurfaceControl;

/** Keeps the LiquidDock-owned Searchbox PassBlur producer authoritative. */
final class MiuiSearchboxPassBlurContinuousAuthority {
    private static final PassBlurContinuousAuthority DELEGATE = new PassBlurContinuousAuthority(
            "[DC][MiuiSearchboxGlass]", null, false);

    private MiuiSearchboxPassBlurContinuousAuthority() {}

    static boolean install() {
        return DELEGATE.install();
    }

    static void claim(SurfaceControl root, Surface surface, float scale) {
        DELEGATE.claim(root, surface, scale);
    }

    static void setUpdatesEnabled(SurfaceControl root, boolean enabled) {
        DELEGATE.setUpdatesEnabled(root, enabled);
    }

    static void release(SurfaceControl root, Surface surface) {
        DELEGATE.release(root, surface);
    }
}
