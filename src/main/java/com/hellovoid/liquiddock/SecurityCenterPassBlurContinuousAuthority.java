package com.hellovoid.liquiddock;

import android.view.Surface;
import android.view.SurfaceControl;

/** Keeps the LiquidDock-owned Security Center PassBlur producer authoritative. */
final class SecurityCenterPassBlurContinuousAuthority {
    private static final PassBlurContinuousAuthority DELEGATE = new PassBlurContinuousAuthority(
            "[DC][SecurityCenterGlass]",
            SecurityCenterGlassRuntimeState::isMaterialEnabled,
            true);

    private SecurityCenterPassBlurContinuousAuthority() {}

    static boolean install() {
        return DELEGATE.install();
    }

    static void claim(SurfaceControl root, Surface surface, float scale) {
        DELEGATE.claim(root, surface, scale);
    }

    static void release(SurfaceControl root, Surface surface) {
        DELEGATE.release(root, surface);
    }
}
