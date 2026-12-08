package com.hellovoid.liquiddock;

import android.view.Surface;
import android.view.SurfaceControl;

/** Keeps the LiquidDock-owned Gboard floating PassBlur producer authoritative. */
final class GboardPassBlurContinuousAuthority {
    private static final PassBlurContinuousAuthority DELEGATE = new PassBlurContinuousAuthority(
            "[DC][GboardFloatingGlass]", null, false);

    private GboardPassBlurContinuousAuthority() {}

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
