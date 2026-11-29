package com.hellovoid.liquiddock;

import com.hellovoid.liquiddock.config.ConfigSchema;
import com.hellovoid.prismal.PrismalHighlightProfile;

/** Sidebar-only IF_PRESENT appearance; existing Security Center enable key remains authoritative. */
final class SecurityCenterGlassPreferences {
    static final String PROFILE_ID = "sidebar";
    static final String[] BACKGROUND_FIELDS = {
            "blur", "tint_r", "tint_g", "tint_b", "tint_alpha",
            "corner_radius_dp", "capture_scale_percent", "render_fps"
    };
    static final String[] HIGHLIGHT_FIELDS = {
            "highlight_sky_haze", "highlight_caustics", "highlight_press_glow"
    };

    private SecurityCenterGlassPreferences() {}

    static ThirdPartyGlassAppearance resolve(ConfigReader reader, LiquidDockConfig.Glass base) {
        ConfigReader settings = reader != null ? reader : ConfigReader.load();
        boolean enabled = base != null && base.enabled && base.securityCenterEnabled
                && settings.b(ConfigSchema.Core.ENABLED.name(),
                        ConfigSchema.Core.ENABLED.runtimeFallback());
        LiquidDockConfig.Glass scopedGlass =
                ScopedGlassOptics.resolve(settings, base, ScopedGlassOptics.SIDEBAR);
        ThirdPartyGlassAppearance shared = ThirdPartyGlassProfiles.resolve(
                settings, PROFILE_ID, scopedGlass,
                new ThirdPartyGlassProfiles.Defaults(enabled, false, -1f));
        PrismalHighlightProfile h = scopedGlass != null
                ? scopedGlass.largeSurfaceHighlightProfile : PrismalHighlightProfile.ALL_ENABLED;
        // Preserve every globally configured highlight family, not just the three
        // exposed sidebar switches. ThirdPartyGlassProfiles intentionally restricts
        // generic adapter highlights; Security Center needs the full Prismal family.
        boolean skyHaze = settings.b(
                ThirdPartyGlassProfiles.key(PROFILE_ID, "highlight_sky_haze"), false);
        boolean caustics = settings.b(
                ThirdPartyGlassProfiles.key(PROFILE_ID, "highlight_caustics"), false);
        boolean pressGlow = settings.b(
                ThirdPartyGlassProfiles.key(PROFILE_ID, "highlight_press_glow"), true);
        PrismalHighlightProfile highlights = new PrismalHighlightProfile(
                skyHaze, h.specular, h.litRim, h.oppositeRim,
                h.cornerRim, h.faceSheen, h.plainHighlight,
                caustics, pressGlow);
        if (h.os4Edge) highlights = highlights.withOs4EdgeReplacingLegacyEdge();
        return new ThirdPartyGlassAppearance(
                enabled, shared.hasAppearanceOverride || hasScopedOverride(settings), shared.blur,
                shared.tintR, shared.tintG, shared.tintB, shared.tintAlpha,
                shared.captureScalePercent, shared.renderFps,
                shared.cornerRadiusOverrideDp, highlights, false, scopedGlass);
    }

    private static boolean hasScopedOverride(ConfigReader settings) {
        if (settings == null) return false;
        for (com.hellovoid.liquiddock.config.ConfigKey<Integer> key
                : ScopedGlassOptics.keysForScope(ScopedGlassOptics.SIDEBAR)) {
            String k = ScopedGlassOptics.key(ScopedGlassOptics.SIDEBAR, key);
            if (settings.has(k) || settings.has(k + "_tenths")) return true;
        }
        return settings.has(ScopedGlassOptics.normalsKey(ScopedGlassOptics.SIDEBAR));
    }
}
