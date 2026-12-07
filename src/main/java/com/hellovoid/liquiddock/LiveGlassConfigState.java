package com.hellovoid.liquiddock;

import android.content.SharedPreferences;
import android.os.Handler;
import android.os.Looper;
import android.view.Choreographer;

import com.hellovoid.liquiddock.config.ConfigSchema;

import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * API101 Remote Preferences -> frame-coalesced, process-local material configuration.
 * Never reinstalls a Hook, rebinds an EGL context or recreates a PassBlur producer.
 * Only an already-installed renderer is updated; newly acquired sessions read currentGlass().
 */
final class LiveGlassConfigState {
    private static final String TAG = "[DC][LiveConfig]";
    private static Handler mainHandler;
    private static final AtomicBoolean FRAME_PENDING = new AtomicBoolean();
    private static final Set<String> GLASS_KEYS = glassKeys();

    private static Set<String> glassKeys() {
        Set<String> keys = new HashSet<>(Arrays.asList(
                    ConfigSchema.Glass.ENABLED.name(),
                    ConfigSchema.Glass.SOFT_GLASS_ENABLED.name(),
                    ConfigSchema.Glass.SECURITY_CENTER_GLASS.name(),
                    ConfigSchema.Glass.SECURITY_CENTER_EXTRA_PANELS_GLASS.name(),
                    ConfigSchema.Glass.SYSTEMUI_HANDLE_MENU_GLASS.name(),
                    ConfigSchema.Glass.ICON_GLASS.name(),
                    ConfigSchema.Glass.FUNCTIONAL_DOCK_ICON_GLASS.name(),
                    ConfigSchema.Glass.RECENTS_CAPSULE_GLASS.name(),
                    ConfigSchema.Glass.WIDGET_GLASS.name(),
                    ConfigSchema.Glass.WIDGET_DARK_CONTENT.name(),
                    ConfigSchema.Glass.SMALL_FOLDER_GLASS.name(),
                    ConfigSchema.Glass.LARGE_FOLDER_GLASS.name(),
                    ConfigSchema.Glass.OPEN_FOLDER_BLUR.name(),
                    ConfigSchema.Glass.OPEN_FOLDER_NATIVE_BLUR_PERCENT.name(),
                    ConfigSchema.Glass.OPEN_FOLDER_IOR.name(),
                    ConfigSchema.Glass.OPEN_FOLDER_THICKNESS.name(),
                    ConfigSchema.Glass.OPEN_FOLDER_TINT_ALPHA.name(),
                    ConfigSchema.Glass.OPEN_FOLDER_BASE_COLOR_RED.name(),
                    ConfigSchema.Glass.OPEN_FOLDER_BASE_COLOR_GREEN.name(),
                    ConfigSchema.Glass.OPEN_FOLDER_BASE_COLOR_BLUE.name(),
                    ConfigSchema.Glass.OPEN_FOLDER_BASE_COLOR_ALPHA.name(),
                    ConfigSchema.Glass.SMALL_FOLDER_CORNER_RADIUS.name(),
                    ConfigSchema.Glass.LARGE_FOLDER_CORNER_RADIUS.name(),
                    ConfigSchema.Glass.ICON_SIZE_OFFSET.name(),
                    ConfigSchema.Glass.ICON_CORNER_RADIUS.name(),
                    ConfigSchema.Glass.WIDGET_SIZE_OFFSET.name(),
                    ConfigSchema.Glass.WIDGET_CORNER_RADIUS.name(),
                    ConfigSchema.Glass.SMALL_FOLDER_SIZE_OFFSET.name(),
                    ConfigSchema.Glass.LARGE_FOLDER_SIZE_OFFSET.name(),
                    ConfigSchema.Glass.BLUR.name(),
                    ConfigSchema.Glass.PASSBLUR_CAPTURE_SCALE.name(),
                    ConfigSchema.Glass.PASSBLUR_RENDER_FPS.name(),
                    ConfigSchema.Glass.CHROMATIC.name(),
                    ConfigSchema.Glass.TINT_ALPHA.name(),
                    ConfigSchema.Glass.THICKNESS.name(),
                    ConfigSchema.Glass.IOR.name(),
                    ConfigSchema.Glass.NORMAL_STRENGTH.name(),
                    ConfigSchema.Glass.DOME.name(),
                    ConfigSchema.Glass.LENS_REFRACTION.name(),
                    ConfigSchema.Glass.DEPTH_EFFECT.name(),
                    ConfigSchema.Glass.HIGHLIGHT_WIDTH.name(),
                    ConfigSchema.Glass.TINT_RED.name(),
                    ConfigSchema.Glass.TINT_GREEN.name(),
                    ConfigSchema.Glass.TINT_BLUE.name(),
                    ConfigSchema.Glass.BASE_COLOR_RED.name(),
                    ConfigSchema.Glass.BASE_COLOR_GREEN.name(),
                    ConfigSchema.Glass.BASE_COLOR_BLUE.name(),
                    ConfigSchema.Glass.BASE_COLOR_ALPHA.name(),
                    ConfigSchema.Glass.BRIGHTNESS.name(),
                    ConfigSchema.Glass.CAUSTICS.name(),
                    ConfigSchema.Glass.PRISMAL_REFRACTION_INSET.name(),
                    ConfigSchema.Glass.PRISMAL_DISPLACEMENT_SCALE.name(),
                    ConfigSchema.Glass.PRISMAL_HEIGHT_TRANSITION_WIDTH.name(),
                    ConfigSchema.Glass.PRISMAL_SMIN_SMOOTHING.name(),
                    ConfigSchema.Glass.PRISMAL_EDGE_REFRACTION_FALLOFF.name(),
                    ConfigSchema.Glass.PRISMAL_FRESNEL_REFLECT.name(),
                    ConfigSchema.Glass.PRISMAL_DISPERSION_R.name(),
                    ConfigSchema.Glass.PRISMAL_DISPERSION_B.name(),
                    ConfigSchema.Glass.PRISMAL_VIBRANCY.name(),
                    ConfigSchema.Glass.OS4_EDGE_WIDTH_PX.name(),
                    ConfigSchema.Glass.OS4_REFLECT_OFFSET_PX.name(),
                    ConfigSchema.Glass.OS4_REFLECTION_STRENGTH.name(),
                    ConfigSchema.Glass.OS4_REFLECTION_LIGHTEN.name(),
                    ConfigSchema.Glass.OS4_DIRECTIONAL_ANGLE_RANGE.name(),
                    ConfigSchema.Glass.OS4_DIRECTIONAL_INTENSITY.name(),
                    ConfigSchema.Glass.OS4_DIRECTIONAL_OPPOSITE_INTENSITY.name(),
                    ConfigSchema.Glass.PRISMAL_LIGHT_DIR_X.name(),
                    ConfigSchema.Glass.PRISMAL_LIGHT_DIR_Y.name(),
                    ConfigSchema.Glass.PRISMAL_SHADOW_RED.name(),
                    ConfigSchema.Glass.PRISMAL_SHADOW_GREEN.name(),
                    ConfigSchema.Glass.PRISMAL_SHADOW_BLUE.name(),
                    ConfigSchema.Glass.PRISMAL_SHADOW_ALPHA.name(),
                    ConfigSchema.Glass.PRISMAL_SHADOW_SOFTNESS.name(),
                    ConfigSchema.Glass.PRISMAL_TRANSMITTANCE.name(),
                    ConfigSchema.Glass.PRISMAL_BACKDROP_SCALE_X.name(),
                    ConfigSchema.Glass.PRISMAL_BACKDROP_SCALE_Y.name(),
                    ConfigSchema.Glass.PRISMAL_PARALLAX_SCALE.name(),
                    ConfigSchema.Glass.PRISMAL_SHOW_NORMALS.name(),
                    ConfigSchema.LauncherHighlight.SKY_HAZE.name(),
                    ConfigSchema.LauncherHighlight.CAUSTICS.name(),
                    ConfigSchema.LauncherHighlight.PRESS_GLOW.name(),
                    ConfigSchema.LauncherHighlight.LARGE_SKY_HAZE.name(),
                    ConfigSchema.LauncherHighlight.LARGE_CAUSTICS.name(),
                    ConfigSchema.LauncherHighlight.LARGE_PRESS_GLOW.name()));
        for (com.hellovoid.liquiddock.config.ConfigKey<Integer> key
                : ConfigSchema.SoftGlass.MATERIAL_KEYS) {
            keys.add(key.name());
        }
        return Collections.unmodifiableSet(keys);
    }

    private static final Set<String> EFFECT_KEYS = effectKeys();

    private static Set<String> effectKeys() {
        Set<String> keys = new HashSet<>();
        for (com.hellovoid.liquiddock.config.ConfigKey<?> field : GlassEdgeEffects.KEYS) {
            keys.add(field.name());
            for (String scope : GlassEdgeEffects.SCOPES) {
                keys.add(GlassEdgeEffects.key(scope, field));
            }
        }
        return Collections.unmodifiableSet(keys);
    }

    private static final Set<String> WORKSTATION_KEYS = Collections.unmodifiableSet(new HashSet<>(
            Arrays.asList(ConfigSchema.Workstation.DOCK_CUSTOMIZATION.name(),
                    ConfigSchema.Workstation.TASKBAR_MODE.name(),
                    ConfigSchema.Workstation.DOCK_HEIGHT_OFFSET.name(),
                    ConfigSchema.Workstation.DOCK_VERTICAL_OFFSET.name(),
                    ConfigSchema.Workstation.DOCK_ICON_LANDSCAPE_VERTICAL_OFFSET.name(),
                    ConfigSchema.Workstation.DOCK_ICON_TOP_OFFSET.name(),
                    ConfigSchema.Workstation.DOCK_ICON_BOTTOM_OFFSET.name())));
    private static final Set<String> POPUP_POLICY_KEYS = Collections.unmodifiableSet(
            new HashSet<>(Arrays.asList(
                    ConfigSchema.Glass.SHORTCUT_POPUP_GLASS.name(),
                    ConfigSchema.Glass.SHORTCUT_POPUP_DARK_TEXT.name())));
    private static final Set<String> POPUP_KEYS = popupKeys();

    private static Set<String> popupKeys() {
        Set<String> keys = new HashSet<>(POPUP_POLICY_KEYS);
        keys.add(ConfigSchema.Glass.SHORTCUT_POPUP_CORNER_RADIUS.name());
        for (com.hellovoid.liquiddock.config.ConfigKey<Integer> config
                : ScopedGlassOptics.keysForScope(ScopedGlassOptics.POPUP)) {
            keys.add(ScopedGlassOptics.key(ScopedGlassOptics.POPUP, config));
        }
        for (com.hellovoid.liquiddock.config.ConfigKey<Boolean> config
                : ScopedGlassOptics.popupHighlightKeys()) {
            keys.add(ScopedGlassOptics.popupHighlightKey(config));
        }
        keys.add(ScopedGlassOptics.normalsKey(ScopedGlassOptics.POPUP));
        return Collections.unmodifiableSet(keys);
    }
    private static final Set<String> RECENTS_KEYS = Collections.unmodifiableSet(new HashSet<>(
            Arrays.asList(ConfigSchema.Recents.BACKGROUND_BLUR_PERCENT.name(),
                    ConfigSchema.Recents.DISABLE_WALLPAPER_DIMMING.name())));

    // AnimationRuntimeState already exposes process-local volatile timings. Keep those
    // timings current without touching hooks or the render backend.
    private static final Set<String> ANIMATION_KEYS = Collections.unmodifiableSet(new HashSet<>(
            Arrays.asList(
                    ConfigSchema.Animation.WORKSPACE_VISIBILITY.name(),
                    ConfigSchema.Animation.HIDE_WORKSPACE_GLASS_DURING_APP.name(),
                    ConfigSchema.Animation.HIDE_DOCK_ICONS_DURING_APP.name(),
                    ConfigSchema.Animation.APP_RETURN_GLASS_FADE_START_BEFORE_END.name(),
                    ConfigSchema.Animation.APP_RETURN_GLASS_FADE_DURATION.name(),
                    ConfigSchema.Animation.UNLOCK_GLASS_FADE.name(),
                    ConfigSchema.Animation.PRESS_IN.name(),
                    ConfigSchema.Animation.PRESS_OUT.name(),
                    ConfigSchema.Animation.SHORTCUT_POPUP_DISMISS_FADE.name(),
                    ConfigSchema.Animation.DISABLE_WALLPAPER_ZOOM.name(),
                    ConfigSchema.Core.ENABLED.name())));
    private static SharedPreferences preferences;
    private static SharedPreferences.OnSharedPreferenceChangeListener listener;
    private static Map<String, ?> lastGlass = Collections.emptyMap();
    private static Map<String, ?> lastEffects = Collections.emptyMap();
    private static Map<String, ?> lastRecents = Collections.emptyMap();
    private static Map<String, ?> lastPopup = Collections.emptyMap();
    private static Map<String, ?> lastWorkstation = Collections.emptyMap();
    private static Map<String, ?> lastAnimation = Collections.emptyMap();
    private static volatile LiquidDockConfig.Glass currentGlass;
    private static volatile LiquidDockConfig.Glass currentPopupGlass;
    private static volatile long generation;

    private LiveGlassConfigState() {}

    static synchronized void initialize(SharedPreferences remote, LiquidDockConfig initial) {
        if (preferences != null && listener != null) {
            preferences.unregisterOnSharedPreferenceChangeListener(listener);
        }
        preferences = remote;
        mainHandler = new Handler(Looper.getMainLooper());
        currentGlass = initial.glass;
        generation = 0L;
        FRAME_PENDING.set(false);
        Map<String, ?> all = snapshot(remote);
        GlassEdgeEffects.refresh(new ConfigReader(all));
        lastEffects = project(all, EFFECT_KEYS);
        currentPopupGlass = ScopedGlassOptics.resolve(
                new ConfigReader(all), initial.glass, ScopedGlassOptics.POPUP);
        lastGlass = project(all, GLASS_KEYS);
        lastRecents = project(all, RECENTS_KEYS);
        lastPopup = project(all, POPUP_KEYS);
        lastWorkstation = project(all, WORKSTATION_KEYS);
        lastAnimation = project(all, ANIMATION_KEYS);
        listener = (prefs, key) -> {
            if (!isLiveKey(key)) return;
            // Listener callbacks may be on a Binder thread; Choreographer must run on main.
            Handler handler = mainHandler;
            if (handler != null) handler.post(LiveGlassConfigState::scheduleFrame);
        };
        if (remote != null) {
            remote.registerOnSharedPreferenceChangeListener(listener);
        }
    }

    static LiquidDockConfig.Glass currentGlass() {
        return currentGlass;
    }

    static LiquidDockConfig.Glass currentPopupGlass() {
        return currentPopupGlass;
    }

    static long generation() {
        return generation;
    }

    static boolean isLiveKey(String key) {
        if (key == null) return true; // bulk preference change
        if (EFFECT_KEYS.contains(key) || GLASS_KEYS.contains(key) || RECENTS_KEYS.contains(key)
                || POPUP_KEYS.contains(key) || WORKSTATION_KEYS.contains(key)
                || ANIMATION_KEYS.contains(key)) return true;
        if (!key.endsWith("_tenths")) return false;
        String stem = key.substring(0, key.length() - "_tenths".length());
        return EFFECT_KEYS.contains(stem) || GLASS_KEYS.contains(stem) || POPUP_KEYS.contains(stem)
                || WORKSTATION_KEYS.contains(stem);
    }

    private static void scheduleFrame() {
        if (!FRAME_PENDING.compareAndSet(false, true)) return;
        Choreographer.getInstance().postFrameCallback(ignored -> flushOnMain());
    }

    private static void flushOnMain() {
        FRAME_PENDING.set(false);
        SharedPreferences prefs = preferences;
        if (prefs == null) return;
        try {
            Map<String, ?> all = snapshot(prefs);
            Map<String, ?> glass = project(all, GLASS_KEYS);
            Map<String, ?> effects = project(all, EFFECT_KEYS);
            Map<String, ?> recents = project(all, RECENTS_KEYS);
            Map<String, ?> popup = project(all, POPUP_KEYS);
            Map<String, ?> workstation = project(all, WORKSTATION_KEYS);
            Map<String, ?> animation = project(all, ANIMATION_KEYS);
            boolean glassChanged = !glass.equals(lastGlass);
            boolean effectsChanged = !effects.equals(lastEffects);
            boolean recentsChanged = !recents.equals(lastRecents);
            boolean popupChanged = !popup.equals(lastPopup);
            boolean workstationChanged = !workstation.equals(lastWorkstation);
            boolean animationChanged = !animation.equals(lastAnimation);
            if (!glassChanged && !effectsChanged && !recentsChanged && !animationChanged
                    && !popupChanged && !workstationChanged) return;

            ConfigReader reader = new ConfigReader(all);
            if (effectsChanged) {
                GlassEdgeEffects.refresh(reader);
                lastEffects = effects;
            }
            LiquidDockConfig next = LiquidDockConfig.from(reader);
            if (glassChanged) {
                currentGlass = next.glass;
                OemFolderBlurStrengthHook.onLiveConfigChanged(next.glass);
                lastGlass = glass;
                generation++;
                if (GlassRuntimeState.isEnabled()) {
                    Miuix307ZeroCopyRenderer.sync(next.glass, Math.round(next.glass.blur));
                    Miuix307ZeroCopyRenderer.requestDockSceneRefresh();
                    LauncherGlassStaticNode.applyLiveGlassConfigToAll(next.glass);
                    LauncherGlassSessionRegistry.applyLiveGlassConfigToAll(next.glass);
                    // Shortcut popup owns a separate resolved optical profile.
                    MiuixLauncherStaticGlassHook.onLiveGlassConfigChanged(next.glass);
                }
                MainHook.log(TAG + " glass generation=" + generation
                        + " blur=" + next.glass.blur);
            }
            if (effectsChanged && !glassChanged && GlassRuntimeState.isEnabled()) {
                // Uniform/geometry-only: do not ask the PassBlur producer for a new frame.
                LauncherGlassSessionRegistry.requestEffectsRedrawToAll();
                // Dock shares the optical material but owns its compositor.
                // Refresh GPU-resident Dock output without a new PassBlur capture.
                Miuix307ZeroCopyRenderer.requestDockSceneRefresh();
            }
            if (workstationChanged) {
                lastWorkstation = workstation;
                MiuixLauncherStaticGlassHook.onWorkstationConfigChanged(next.workstation);
                WorkstationDockCustomizationHook.applyLiveConfig(next.workstation);
                WorkstationDockGeometryHook.applyLiveConfig(next.workstation);
                MainHook.log(TAG + " workstation Dock geometry updated");
            }
            if (glassChanged || popupChanged || effectsChanged) {
                currentPopupGlass = ScopedGlassOptics.resolve(
                        new ConfigReader(all), next.glass, ScopedGlassOptics.POPUP);
                if (GlassRuntimeState.isEnabled()) {
                    ShortcutPopupGlassCoordinator.onLiveGlassConfigChanged(currentPopupGlass);
                }
            }
            if (popupChanged) {
                // Optical sliders must never reapply vendor text/icon tint on every
                // frame; only explicit enable/dark-text changes affect popup policy.
                boolean policyChanged = !project(lastPopup, POPUP_POLICY_KEYS)
                        .equals(project(popup, POPUP_POLICY_KEYS));
                lastPopup = popup;
                if (policyChanged) {
                    MiuixShortcutMenuGlassHook.onLivePreferences(new ConfigReader(all));
                    MainHook.log(TAG + " shortcut popup policy updated");
                }
            }
            if (recentsChanged) {
                lastRecents = recents;
                RecentsBackgroundBlurHook.onLiveConfigChanged(next.recents);
                MainHook.log(TAG + " recents blur=" + next.recents.backgroundBlurPercent);
            }
            if (animationChanged) {
                lastAnimation = animation;
                AnimationRuntimeState.configure(next.animation);
                LauncherGlassStaticLayer.onAnimationVisibilitySettingsChanged();
                Miuix307ZeroCopyRenderer.requestDockProgressRefresh();
                LauncherWallpaperZoomHook.onLiveConfigChanged(next);
                MainHook.log(TAG + " launcher animation/zoom policy updated");
            }
        } catch (Throwable error) {
            MainHook.log(TAG + " configuration refresh failed: " + error);
        }
    }

    private static Map<String, ?> snapshot(SharedPreferences prefs) {
        if (prefs == null) return Collections.emptyMap();
        Map<String, ?> result = prefs.getAll();
        return result == null ? Collections.emptyMap() : new HashMap<>(result);
    }

    private static Map<String, ?> project(Map<String, ?> source, Set<String> keys) {
        Map<String, Object> result = new HashMap<>();
        for (String key : keys) {
            if (source.containsKey(key)) result.put(key, source.get(key));
            String tenths = key + "_tenths";
            if (source.containsKey(tenths)) result.put(tenths, source.get(tenths));
        }
        return result;
    }
}
