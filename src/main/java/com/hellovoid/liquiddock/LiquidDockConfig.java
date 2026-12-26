package com.hellovoid.liquiddock;

import com.hellovoid.liquiddock.config.ConfigSchema;
import com.hellovoid.liquiddock.config.ConfigKey;
import com.hellovoid.prismal.PrismalHighlightProfile;
import com.hellovoid.prismal.PrismalSoftGlassProfile;

import java.util.HashMap;
import java.util.Map;

/** Immutable, typed runtime configuration. All defaults and unit semantics live here so
 * hooks and renderers do not need to know JSON keys. */
final class LiquidDockConfig {
    final boolean enabled;
    final boolean debugLog;
    final Glass glass;
    final Animation animation;

    static LiquidDockConfig load() { return new LiquidDockConfig(ConfigReader.load()); }

    static LiquidDockConfig from(ConfigReader reader) { return new LiquidDockConfig(reader); }

    private LiquidDockConfig(ConfigReader c) {
        enabled = c.b(ConfigSchema.Core.ENABLED.name(),
                ConfigSchema.Core.ENABLED.runtimeFallback());
        debugLog = c.b(ConfigSchema.Debug.LOGGING.name(),
                ConfigSchema.Debug.LOGGING.runtimeFallback());
        glass = new Glass(c);
        animation = new Animation(c);
    }

    static final class Animation {
        final int securityCenterExitFadeMs;

        Animation(ConfigReader c) {
            securityCenterExitFadeMs =
                    duration(c, ConfigSchema.Animation.SECURITY_CENTER_EXIT_FADE);
        }

        private static int duration(ConfigReader c,
                com.hellovoid.liquiddock.config.ConfigKey<Integer> key) {
            return Math.max(0, Math.min(2000, c.i(key.name(), key.runtimeFallback())));
        }
    }

    static final class Glass {
        final boolean enabled, softGlassMode, securityCenterEnabled, systemUiHandleMenuEnabled;
        final boolean prismalShowNormals, continuousCorners;
        final float handleMenuCornerRadiusDp;
        final PrismalHighlightProfile largeSurfaceHighlightProfile;
        final float blur, chromatic, thickness, ior, normalStrength, dome,
        lensRefraction, depthEffect, highlightWidth, brightness,
        caustics;
        final float prismalRefractionInset, prismalDisplacementScale, prismalHeightTransitionWidth,
                prismalSminSmoothing, prismalEdgeRefractionFalloff, prismalFresnelReflect,
                prismalDispersionR, prismalDispersionB, prismalVibrancy,
                os4EdgeWidthPx, os4ReflectOffsetPx, os4ReflectionStrength, os4ReflectionLighten,
                os4DirectionalAngleRange, os4DirectionalIntensity,
                os4DirectionalOppositeIntensity, os4Darker,
                prismalLightDirX, prismalLightDirY, prismalShadowSoftness, prismalTransmittance,
                prismalBackdropScaleX, prismalBackdropScaleY, prismalParallaxScale;
        final int baseColorR, baseColorG, baseColorB, baseColorAlpha;
        final int tintAlpha, tintR, tintG, tintB,
                prismalShadowR, prismalShadowG, prismalShadowB, prismalShadowAlpha;
        final PrismalSoftGlassProfile softGlassProfile;
        final int passBlurCaptureScalePercent, passBlurRenderFps;

        Glass(ConfigReader c) {
            handleMenuCornerRadiusDp = GlassComponentCorners.readDp(c, ConfigSchema.Glass.HANDLE_MENU_CORNER_RADIUS);
            continuousCorners = c.b(ConfigSchema.Glass.CONTINUOUS_CORNERS.name(),
                    ConfigSchema.Glass.CONTINUOUS_CORNERS.runtimeFallback());
            enabled = c.b(ConfigSchema.Glass.ENABLED.name(),
                    ConfigSchema.Glass.ENABLED.runtimeFallback());
            // Soft glass is decoupled from Prismal liquid glass (OS4 native launcher only);
            // never let liquid_soft_glass_enabled hijack Prismal parameters or wipe out
            // ScopedGlassOptics overrides while liquid glass is active.
            softGlassMode = !enabled && c.b(ConfigSchema.Glass.SOFT_GLASS_ENABLED.name(),
                    ConfigSchema.Glass.SOFT_GLASS_ENABLED.runtimeFallback());
            if (softGlassMode) c = withSoftGlassProfile(c);
            os4Darker = softGlassMode
                    ? clamp(c.i(ConfigSchema.SoftGlass.OS4_DARKER.name(),
                            ConfigSchema.SoftGlass.OS4_DARKER.runtimeFallback()),
                            ConfigSchema.SoftGlass.OS4_DARKER.minInt(),
                            ConfigSchema.SoftGlass.OS4_DARKER.maxInt()) / 100f
                    : 0f;
            securityCenterEnabled = c.b(ConfigSchema.Glass.SECURITY_CENTER_GLASS.name(),
                    ConfigSchema.Glass.SECURITY_CENTER_GLASS.runtimeFallback());
            systemUiHandleMenuEnabled = c.b(
                    ConfigSchema.Glass.SYSTEMUI_HANDLE_MENU_GLASS.name(),
                    ConfigSchema.Glass.SYSTEMUI_HANDLE_MENU_GLASS.runtimeFallback());
            largeSurfaceHighlightProfile = LauncherHighlightPreferences.readLargeSurfaces(c);
            blur = c.f(ConfigSchema.Glass.BLUR.name(), ConfigSchema.Glass.BLUR.runtimeFallbackDp());
            passBlurCaptureScalePercent = clamp(c.i(
                    ConfigSchema.Glass.PASSBLUR_CAPTURE_SCALE.name(),
                    ConfigSchema.Glass.PASSBLUR_CAPTURE_SCALE.runtimeFallback()),
                    ConfigSchema.Glass.PASSBLUR_CAPTURE_SCALE.minInt(),
                    ConfigSchema.Glass.PASSBLUR_CAPTURE_SCALE.maxInt());
            passBlurRenderFps = clamp(c.i(
                    ConfigSchema.Glass.PASSBLUR_RENDER_FPS.name(),
                    ConfigSchema.Glass.PASSBLUR_RENDER_FPS.runtimeFallback()),
                    ConfigSchema.Glass.PASSBLUR_RENDER_FPS.minInt(),
                    ConfigSchema.Glass.PASSBLUR_RENDER_FPS.maxInt());
            // Upstream Prismal uses the human-facing chromatic magnitude directly (for example 8).
            chromatic = c.i(ConfigSchema.Glass.CHROMATIC.name(),
                    ConfigSchema.Glass.CHROMATIC.runtimeFallback());
            tintAlpha = channel(c.i(ConfigSchema.Glass.TINT_ALPHA.name(),
                    ConfigSchema.Glass.TINT_ALPHA.runtimeFallback()));
            baseColorR = channel(c.i(ConfigSchema.Glass.BASE_COLOR_RED.name(),
                    ConfigSchema.Glass.BASE_COLOR_RED.runtimeFallback()));
            baseColorG = channel(c.i(ConfigSchema.Glass.BASE_COLOR_GREEN.name(),
                    ConfigSchema.Glass.BASE_COLOR_GREEN.runtimeFallback()));
            baseColorB = channel(c.i(ConfigSchema.Glass.BASE_COLOR_BLUE.name(),
                    ConfigSchema.Glass.BASE_COLOR_BLUE.runtimeFallback()));
            baseColorAlpha = channel(c.i(ConfigSchema.Glass.BASE_COLOR_ALPHA.name(),
                    ConfigSchema.Glass.BASE_COLOR_ALPHA.runtimeFallback()));
            thickness = c.f(ConfigSchema.Glass.THICKNESS.name(),
                    ConfigSchema.Glass.THICKNESS.runtimeFallback());
            ior = c.i(ConfigSchema.Glass.IOR.name(), ConfigSchema.Glass.IOR.runtimeFallback()) / 100f;
            normalStrength = c.i(ConfigSchema.Glass.NORMAL_STRENGTH.name(),
                    ConfigSchema.Glass.NORMAL_STRENGTH.runtimeFallback()) / 100f;
            dome = c.i(ConfigSchema.Glass.DOME.name(), ConfigSchema.Glass.DOME.runtimeFallback()) / 100f;
            lensRefraction = clamp(c.f(ConfigSchema.Glass.LENS_REFRACTION.name(),
                            ConfigSchema.Glass.LENS_REFRACTION.runtimeFallbackDp()),
                    ConfigSchema.Glass.LENS_REFRACTION.minInt(),
                    ConfigSchema.Glass.LENS_REFRACTION.maxInt());
    depthEffect = c.i(ConfigSchema.Glass.DEPTH_EFFECT.name(),
            ConfigSchema.Glass.DEPTH_EFFECT.runtimeFallback()) / 100f;
    highlightWidth = c.i(ConfigSchema.Glass.HIGHLIGHT_WIDTH.name(),
                    ConfigSchema.Glass.HIGHLIGHT_WIDTH.runtimeFallback()) / 100f;
            tintR = channel(c.i(ConfigSchema.Glass.TINT_RED.name(),
                    ConfigSchema.Glass.TINT_RED.runtimeFallback()));
            tintG = channel(c.i(ConfigSchema.Glass.TINT_GREEN.name(),
                    ConfigSchema.Glass.TINT_GREEN.runtimeFallback()));
            tintB = channel(c.i(ConfigSchema.Glass.TINT_BLUE.name(),
                    ConfigSchema.Glass.TINT_BLUE.runtimeFallback()));
            brightness = c.i(ConfigSchema.Glass.BRIGHTNESS.name(),
                    ConfigSchema.Glass.BRIGHTNESS.runtimeFallback()) / 100f;
            caustics = c.i(ConfigSchema.Glass.CAUSTICS.name(),
                    ConfigSchema.Glass.CAUSTICS.runtimeFallback()) / 100f;

            prismalRefractionInset = c.f(ConfigSchema.Glass.PRISMAL_REFRACTION_INSET.name(),
                    ConfigSchema.Glass.PRISMAL_REFRACTION_INSET.runtimeFallback());
            prismalDisplacementScale = c.i(ConfigSchema.Glass.PRISMAL_DISPLACEMENT_SCALE.name(),
                    ConfigSchema.Glass.PRISMAL_DISPLACEMENT_SCALE.runtimeFallback()) / 100f;
            prismalHeightTransitionWidth = c.f(ConfigSchema.Glass.PRISMAL_HEIGHT_TRANSITION_WIDTH.name(),
                    ConfigSchema.Glass.PRISMAL_HEIGHT_TRANSITION_WIDTH.runtimeFallback());
            prismalSminSmoothing = c.f(ConfigSchema.Glass.PRISMAL_SMIN_SMOOTHING.name(),
                    ConfigSchema.Glass.PRISMAL_SMIN_SMOOTHING.runtimeFallbackDp());
            prismalEdgeRefractionFalloff = c.i(ConfigSchema.Glass.PRISMAL_EDGE_REFRACTION_FALLOFF.name(),
                    ConfigSchema.Glass.PRISMAL_EDGE_REFRACTION_FALLOFF.runtimeFallback()) / 100f;
            prismalFresnelReflect = c.i(ConfigSchema.Glass.PRISMAL_FRESNEL_REFLECT.name(),
                    ConfigSchema.Glass.PRISMAL_FRESNEL_REFLECT.runtimeFallback()) / 100f;
            prismalDispersionR = c.i(ConfigSchema.Glass.PRISMAL_DISPERSION_R.name(),
                    ConfigSchema.Glass.PRISMAL_DISPERSION_R.runtimeFallback()) / 100f;
            prismalDispersionB = c.i(ConfigSchema.Glass.PRISMAL_DISPERSION_B.name(),
                    ConfigSchema.Glass.PRISMAL_DISPERSION_B.runtimeFallback()) / 100f;
            prismalVibrancy = c.i(ConfigSchema.Glass.PRISMAL_VIBRANCY.name(),
                    ConfigSchema.Glass.PRISMAL_VIBRANCY.runtimeFallback()) / 100f;
            os4EdgeWidthPx = clamp(c.i(ConfigSchema.Glass.OS4_EDGE_WIDTH_PX.name(),
                    ConfigSchema.Glass.OS4_EDGE_WIDTH_PX.runtimeFallback()),
                    ConfigSchema.Glass.OS4_EDGE_WIDTH_PX.minInt(),
                    ConfigSchema.Glass.OS4_EDGE_WIDTH_PX.maxInt());
            ConfigKey<Integer> reflectOffsetKey = softGlassMode
                    ? ConfigSchema.SoftGlass.OS4_REFLECT_OFFSET_PX
                    : ConfigSchema.Glass.OS4_REFLECT_OFFSET_PX;
            os4ReflectOffsetPx = clamp(c.i(ConfigSchema.Glass.OS4_REFLECT_OFFSET_PX.name(),
                    reflectOffsetKey.runtimeFallback()),
                    reflectOffsetKey.minInt(), reflectOffsetKey.maxInt());
            os4ReflectionStrength = clamp(c.i(ConfigSchema.Glass.OS4_REFLECTION_STRENGTH.name(),
                    ConfigSchema.Glass.OS4_REFLECTION_STRENGTH.runtimeFallback()),
                    ConfigSchema.Glass.OS4_REFLECTION_STRENGTH.minInt(),
                    ConfigSchema.Glass.OS4_REFLECTION_STRENGTH.maxInt()) / 100f;
            os4ReflectionLighten = clamp(c.i(ConfigSchema.Glass.OS4_REFLECTION_LIGHTEN.name(),
                    ConfigSchema.Glass.OS4_REFLECTION_LIGHTEN.runtimeFallback()),
                    ConfigSchema.Glass.OS4_REFLECTION_LIGHTEN.minInt(),
                    ConfigSchema.Glass.OS4_REFLECTION_LIGHTEN.maxInt()) / 100f;
            os4DirectionalAngleRange = clamp(c.i(
                    ConfigSchema.Glass.OS4_DIRECTIONAL_ANGLE_RANGE.name(),
                    ConfigSchema.Glass.OS4_DIRECTIONAL_ANGLE_RANGE.runtimeFallback()),
                    ConfigSchema.Glass.OS4_DIRECTIONAL_ANGLE_RANGE.minInt(),
                    ConfigSchema.Glass.OS4_DIRECTIONAL_ANGLE_RANGE.maxInt()) / 100f;
            os4DirectionalIntensity = clamp(c.i(ConfigSchema.Glass.OS4_DIRECTIONAL_INTENSITY.name(),
                    ConfigSchema.Glass.OS4_DIRECTIONAL_INTENSITY.runtimeFallback()),
                    ConfigSchema.Glass.OS4_DIRECTIONAL_INTENSITY.minInt(),
                    ConfigSchema.Glass.OS4_DIRECTIONAL_INTENSITY.maxInt()) / 100f;
            os4DirectionalOppositeIntensity = clamp(c.i(
                    ConfigSchema.Glass.OS4_DIRECTIONAL_OPPOSITE_INTENSITY.name(),
                    ConfigSchema.Glass.OS4_DIRECTIONAL_OPPOSITE_INTENSITY.runtimeFallback()),
                    ConfigSchema.Glass.OS4_DIRECTIONAL_OPPOSITE_INTENSITY.minInt(),
                    ConfigSchema.Glass.OS4_DIRECTIONAL_OPPOSITE_INTENSITY.maxInt()) / 100f;
            prismalLightDirX = c.i(ConfigSchema.Glass.PRISMAL_LIGHT_DIR_X.name(),
                    ConfigSchema.Glass.PRISMAL_LIGHT_DIR_X.runtimeFallback()) / 100f;
            prismalLightDirY = c.i(ConfigSchema.Glass.PRISMAL_LIGHT_DIR_Y.name(),
                    ConfigSchema.Glass.PRISMAL_LIGHT_DIR_Y.runtimeFallback()) / 100f;
            prismalShadowR = channel(c.i(ConfigSchema.Glass.PRISMAL_SHADOW_RED.name(),
                    ConfigSchema.Glass.PRISMAL_SHADOW_RED.runtimeFallback()));
            prismalShadowG = channel(c.i(ConfigSchema.Glass.PRISMAL_SHADOW_GREEN.name(),
                    ConfigSchema.Glass.PRISMAL_SHADOW_GREEN.runtimeFallback()));
            prismalShadowB = channel(c.i(ConfigSchema.Glass.PRISMAL_SHADOW_BLUE.name(),
                    ConfigSchema.Glass.PRISMAL_SHADOW_BLUE.runtimeFallback()));
            prismalShadowAlpha = channel(c.i(ConfigSchema.Glass.PRISMAL_SHADOW_ALPHA.name(),
                    ConfigSchema.Glass.PRISMAL_SHADOW_ALPHA.runtimeFallback()));
            prismalShadowSoftness = c.i(ConfigSchema.Glass.PRISMAL_SHADOW_SOFTNESS.name(),
                    ConfigSchema.Glass.PRISMAL_SHADOW_SOFTNESS.runtimeFallback()) / 100f;
            prismalTransmittance = c.i(ConfigSchema.Glass.PRISMAL_TRANSMITTANCE.name(),
                    ConfigSchema.Glass.PRISMAL_TRANSMITTANCE.runtimeFallback()) / 100f;
            prismalBackdropScaleX = c.i(ConfigSchema.Glass.PRISMAL_BACKDROP_SCALE_X.name(),
                    ConfigSchema.Glass.PRISMAL_BACKDROP_SCALE_X.runtimeFallback()) / 100f;
            prismalBackdropScaleY = c.i(ConfigSchema.Glass.PRISMAL_BACKDROP_SCALE_Y.name(),
                    ConfigSchema.Glass.PRISMAL_BACKDROP_SCALE_Y.runtimeFallback()) / 100f;
            prismalParallaxScale = c.i(ConfigSchema.Glass.PRISMAL_PARALLAX_SCALE.name(),
                    ConfigSchema.Glass.PRISMAL_PARALLAX_SCALE.runtimeFallback()) / 100f;
            prismalShowNormals = c.b(ConfigSchema.Glass.PRISMAL_SHOW_NORMALS.name(),
                    ConfigSchema.Glass.PRISMAL_SHOW_NORMALS.runtimeFallback());

            PrismalSoftGlassProfile.Builder soft = PrismalSoftGlassProfile.builder();
            soft.edgePower = softValue(c, ConfigSchema.SoftGlass.OS4_EDGE_POWER, 100f);
            soft.lightZ = softValue(c, ConfigSchema.SoftGlass.OS4_LIGHT_Z, 100f);
            soft.edgeAmbient = softValue(c, ConfigSchema.SoftGlass.OS4_EDGE_AMBIENT, 100f);
            soft.edgeLightLength = softValue(c,
                    ConfigSchema.SoftGlass.OS4_EDGE_LIGHT_LENGTH, 100f);
            soft.backgroundBlurRadiusPx = softValue(c,
                    ConfigSchema.SoftGlass.OS4_BACKGROUND_BLUR_RADIUS, 1000f) * 60f;
            soft.backgroundBlurMix = softValue(c,
                    ConfigSchema.SoftGlass.OS4_BACKGROUND_BLUR_MIX, 1000f);
            soft.darkerLow = softValue(c, ConfigSchema.SoftGlass.OS4_DARKER_LOW, 100f);
            soft.darkerHigh = softValue(c, ConfigSchema.SoftGlass.OS4_DARKER_HIGH, 100f);
            soft.backgroundSaturation = softValue(c,
                    ConfigSchema.SoftGlass.OS4_BACKGROUND_SATURATION, 100f);
            soft.backgroundBrightness = softValue(c,
                    ConfigSchema.SoftGlass.OS4_BACKGROUND_BRIGHTNESS, 100f);
            soft.innerBottom = softValue(c, ConfigSchema.SoftGlass.OS4_INNER_BOTTOM, 100f);
            soft.innerWhite = softValue(c, ConfigSchema.SoftGlass.OS4_INNER_WHITE, 100f);
            soft.innerMix = softValue(c, ConfigSchema.SoftGlass.OS4_INNER_MIX, 100f);
            soft.luminanceAmount = softValue(c,
                    ConfigSchema.SoftGlass.OS4_LUMINANCE_AMOUNT, 100f);
            soft.luminanceC0 = softValue(c, ConfigSchema.SoftGlass.OS4_LUMINANCE_C0, 100f);
            soft.luminanceC1 = softValue(c, ConfigSchema.SoftGlass.OS4_LUMINANCE_C1, 100f);
            soft.luminanceC2 = softValue(c, ConfigSchema.SoftGlass.OS4_LUMINANCE_C2, 100f);
            soft.luminanceC3 = softValue(c, ConfigSchema.SoftGlass.OS4_LUMINANCE_C3, 100f);
            soft.colorPower = softValue(c, ConfigSchema.SoftGlass.OS4_COLOR_POWER, 100f);
            soft.unshade = softValue(c, ConfigSchema.SoftGlass.OS4_UNSHADE, 100f);
            soft.burn = softValue(c, ConfigSchema.SoftGlass.OS4_BURN, 100f);
            softGlassProfile = soft.build();
        }

        private static float softValue(ConfigReader c, ConfigKey<Integer> key, float divisor) {
            int raw = clamp(c.i(key.name(), key.runtimeFallback()),
                    key.minInt(), key.maxInt());
            return raw / Math.max(1f, divisor);
        }

        private static ConfigReader withSoftGlassProfile(ConfigReader source) {
            Map<String, Object> aliases = new HashMap<>();
            for (com.hellovoid.liquiddock.config.ConfigKey<Integer> softKey
                    : ConfigSchema.SoftGlass.MATERIAL_KEYS) {
                String baseKey = softKey.name().substring(ConfigSchema.SoftGlass.KEY_PREFIX.length());
                Object value = source.value(softKey.name());
                aliases.put(baseKey, value != null ? value : softKey.runtimeFallback());
                Object tenths = source.value(softKey.name() + "_tenths");
                if (tenths != null) aliases.put(baseKey + "_tenths", tenths);
            }
            return source.withOverrides(aliases);
        }
    }

    private static int channel(int value) { return clamp(value, 0, 255); }
    private static int clamp(int value, int min, int max) {
        return Math.max(min, Math.min(max, value));
    }
    private static float clamp(float value, float min, float max) {
        return Math.max(min, Math.min(max, value));
    }
}
