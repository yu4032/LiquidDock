package com.hellovoid.liquiddock;

/** Process-wide immutable-at-launch animation timing used by injected visual owners. */
final class AnimationRuntimeState {
    private static volatile int securityCenterExitFadeMs = 80;

    static void configure(LiquidDockConfig.Animation animation) {
        if (animation == null) return;
        securityCenterExitFadeMs = animation.securityCenterExitFadeMs;
    }

    static int securityCenterExitFadeDurationMs() { return securityCenterExitFadeMs; }

    private AnimationRuntimeState() {}
}
