package com.hellovoid.liquiddock;

import android.content.SharedPreferences;
import android.os.Handler;
import android.os.Looper;
import android.view.View;

import com.hellovoid.liquiddock.config.ConfigSchema;

/** Process-local Security Center glass state that releases ownership when it becomes inactive. */
final class SecurityCenterGlassRuntimeState {
    interface Owner {
        void releaseAll();
    }

    private static volatile boolean coreEnabled;
    private static volatile boolean glassEnabled;
    private static volatile boolean securityCenterEnabled;
    private static volatile boolean extraPanelsEnabled;
    private static volatile boolean sourceAuthorityAvailable;
    private static volatile Owner owner;
    private static SharedPreferences preferences;
    private static SharedPreferences.OnSharedPreferenceChangeListener listener;

    private SecurityCenterGlassRuntimeState() {}

    static synchronized void initialize(
            SharedPreferences nextPreferences,
            boolean initialCoreEnabled,
            boolean initialGlassEnabled,
            boolean initialSecurityCenterEnabled) {
        if (preferences != null && listener != null) {
            try {
                preferences.unregisterOnSharedPreferenceChangeListener(listener);
            } catch (Throwable ignored) {
                // Best-effort cleanup for a stale process-local preference listener.
            }
        }

        preferences = nextPreferences;
        listener = null;
        coreEnabled = initialCoreEnabled;
        glassEnabled = initialGlassEnabled;
        securityCenterEnabled = initialSecurityCenterEnabled;
        extraPanelsEnabled = nextPreferences != null
                && nextPreferences.getBoolean(
                        ConfigSchema.Glass.SECURITY_CENTER_EXTRA_PANELS_GLASS.name(),
                        ConfigSchema.Glass.SECURITY_CENTER_EXTRA_PANELS_GLASS.runtimeFallback());
        sourceAuthorityAvailable = false;
        if (nextPreferences == null) return;

        listener = (sharedPreferences, key) -> {
            if (key == null || SideSlideHoldFeatureConfig.KEY.equals(key)
                    || ConfigSchema.Core.ENABLED.name().equals(key)) {
                SecurityCenterSidebarCommandBridge.onSideSlideHoldPreferenceChanged(
                        sharedPreferences.getBoolean(ConfigSchema.Core.ENABLED.name(),
                                ConfigSchema.Core.ENABLED.runtimeFallback()) && sharedPreferences.getBoolean(
                                SideSlideHoldFeatureConfig.KEY,
                                SideSlideHoldFeatureConfig.DEFAULT_ENABLED));
                if (SideSlideHoldFeatureConfig.KEY.equals(key)) return;
            }
            if (key == null || ConfigSchema.Glass.SECURITY_CENTER_EXTRA_PANELS_GLASS.name().equals(key)) {
                boolean nextExtra = sharedPreferences.getBoolean(
                        ConfigSchema.Glass.SECURITY_CENTER_EXTRA_PANELS_GLASS.name(),
                        ConfigSchema.Glass.SECURITY_CENTER_EXTRA_PANELS_GLASS.runtimeFallback());
                if (extraPanelsEnabled != nextExtra) {
                    extraPanelsEnabled = nextExtra;
                    if (!nextExtra) {
                        Owner expectedOwner = owner;
                        if (expectedOwner != null) {
                            runOnMain(() -> {
                                if (!extraPanelsEnabled && owner == expectedOwner) {
                                    expectedOwner.releaseAll();
                                }
                            });
                        }
                    }
                    runOnMain(SecurityCenterEarlyPrepareHook::refreshPending);
                }
                if (key != null) return;
            }
            if (key != null && !ConfigSchema.Core.ENABLED.name().equals(key)
                    && !ConfigSchema.Glass.ENABLED.name().equals(key)
                    && !ConfigSchema.Glass.SECURITY_CENTER_GLASS.name().equals(key)) {
                return;
            }
            apply(
                    sharedPreferences.getBoolean(ConfigSchema.Core.ENABLED.name(),
                            ConfigSchema.Core.ENABLED.runtimeFallback()),
                    sharedPreferences.getBoolean(ConfigSchema.Glass.ENABLED.name(),
                            ConfigSchema.Glass.ENABLED.runtimeFallback()),
                    sharedPreferences.getBoolean(ConfigSchema.Glass.SECURITY_CENTER_GLASS.name(),
                            ConfigSchema.Glass.SECURITY_CENTER_GLASS.runtimeFallback()));
        };
        nextPreferences.registerOnSharedPreferenceChangeListener(listener);
    }

    static void setOwner(Owner nextOwner) {
        owner = nextOwner;
    }

    static synchronized void onSourceAuthorityAvailable() {
        sourceAuthorityAvailable = true;
    }

    /** Config gate for the Security Center material feature. */
    static boolean isMaterialEnabled() {
        return coreEnabled && glassEnabled && securityCenterEnabled;
    }

    /**
     * Material-carrier/root lifecycle is the presentation authority. Activity/source authority is
     * only an optional producer-rollover hint and must not gate replacement output creation.
     */
    static boolean isEnabled() {
        return isMaterialEnabled();
    }

    /** Opt-in gate for replacing All Apps and Game/Video toolbox panels beyond the main Dock. */
    static boolean isExtraPanelsEnabled() {
        return isEnabled() && extraPanelsEnabled;
    }

    static void bindAssistant(View turbo, View dock, View abstractDock, View box, int type) {
        Owner currentOwner = owner;
        if (currentOwner instanceof SecurityCenterGlassCoordinator) {
            ((SecurityCenterGlassCoordinator) currentOwner)
                    .bindAssistant(turbo, dock, abstractDock, box, type);
        }
    }

    /** A real vendor handle show does not carry a Launcher-supplied generation. */
    static void onExternalVendorShow() {
        if (!isEnabled()) return;
        Owner expected = owner;
        if (!(expected instanceof SecurityCenterGlassCoordinator)) return;
        runOnMain(() -> {
            if (!isEnabled() || owner != expected) return;
            ((SecurityCenterGlassCoordinator) expected).onExternalVendorShow();
        });
    }

    static void onSourceAuthorityChanged(Object previousAuthority, Object currentAuthority) {
        if (!isEnabled() || previousAuthority == null || currentAuthority == null
                || previousAuthority.equals(currentAuthority)) return;
        // IActivityChangeListener is dispatched by Binder, not the UI looper.
        // Capture ownership now and revalidate after dispatch: a newer panel/session
        // must not receive an outdated source rollover from the previous owner.
        Owner expectedOwner = owner;
        if (!(expectedOwner instanceof SecurityCenterGlassCoordinator)) return;
        runOnMain(() -> {
            if (!isEnabled() || owner != expectedOwner) return;
            ((SecurityCenterGlassCoordinator) expectedOwner)
                    .onSourceAuthorityChanged(previousAuthority, currentAuthority);
        });
    }

    private static synchronized void apply(
            boolean nextCoreEnabled,
            boolean nextGlassEnabled,
            boolean nextSecurityCenterEnabled) {
        SecurityCenterGlassRuntimeTransitionPolicy.Snapshot before = snapshot();
        SecurityCenterGlassRuntimeTransitionPolicy.Snapshot after =
                new SecurityCenterGlassRuntimeTransitionPolicy.Snapshot(
                        nextCoreEnabled, nextGlassEnabled, nextSecurityCenterEnabled);

        coreEnabled = nextCoreEnabled;
        glassEnabled = nextGlassEnabled;
        securityCenterEnabled = nextSecurityCenterEnabled;

        if (SecurityCenterGlassRuntimeTransitionPolicy.plan(before, after).releaseAll) {
            runOnMain(() -> {
                Owner currentOwner = owner;
                if (currentOwner != null && !isMaterialEnabled()) currentOwner.releaseAll();
            });
        }
        if (before.effective() != after.effective()) {
            runOnMain(SecurityCenterEarlyPrepareHook::refreshPending);
        }
    }

    private static SecurityCenterGlassRuntimeTransitionPolicy.Snapshot snapshot() {
        return new SecurityCenterGlassRuntimeTransitionPolicy.Snapshot(
                coreEnabled, glassEnabled, securityCenterEnabled);
    }

    private static void runOnMain(Runnable action) {
        Looper main = Looper.getMainLooper();
        if (Looper.myLooper() == main) action.run();
        else new Handler(main).post(action);
    }
}
