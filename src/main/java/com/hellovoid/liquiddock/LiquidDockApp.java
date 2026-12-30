package com.hellovoid.liquiddock;

import android.app.Application;
import android.content.SharedPreferences;
import android.util.Log;

import androidx.preference.PreferenceManager;

import com.hellovoid.liquiddock.config.PresetManager;
import com.hellovoid.liquiddock.config.ConfigSchema;

import java.util.Map;
import java.util.UUID;

import io.github.libxposed.service.XposedService;
import io.github.libxposed.service.XposedServiceHelper;

/** Module-process service bridge used by the settings UI for API101 Remote Preferences. */
public final class LiquidDockApp extends Application
        implements XposedServiceHelper.OnServiceListener,
        SharedPreferences.OnSharedPreferenceChangeListener {
    private static volatile XposedService service;
    private SharedPreferences localPreferences;
    private boolean reconciling;

    private volatile boolean unlockedInitialized;

    @Override
    public void onCreate() {
        super.onCreate();
        ensureUnlockedInit();
    }

    public synchronized void ensureUnlockedInit() {
        if (unlockedInitialized) return;
        if (!com.hellovoid.liquiddock.os4.Os4LayoutSnapshotStore.isUserUnlocked(this)) {
            Log.i("LiquidDock", "Direct Boot: deferring CE preferences and snapshot init until unlock");
            return;
        }
        unlockedInitialized = true;
        localPreferences = PreferenceManager.getDefaultSharedPreferences(this);
        ensureWidgetDiscoveryToken();
        localPreferences.registerOnSharedPreferenceChangeListener(this);
        com.hellovoid.liquiddock.os4.Os4ConfigSync.install(this);
        new Thread(() -> {
            try {
                com.hellovoid.liquiddock.os4.Os4LayoutSnapshotStore.capturePreUpdateIfNeeded(this, true);
                com.hellovoid.liquiddock.os4.Os4LayoutSnapshotStore.captureIfOverdue(this);
                com.hellovoid.liquiddock.os4.Os4LayoutSnapshotJobService.syncSchedule(this);
            } catch (Throwable error) {
                Log.w("LiquidDock", "layout snapshot init failed", error);
            }
        }, "ld-snapshot-init").start();
        XposedServiceHelper.registerListener(this);
    }

    private void ensureWidgetDiscoveryToken() {
        if (localPreferences.contains(WidgetComponentStore.DISCOVERY_TOKEN_KEY)) return;
        localPreferences.edit().putString(
                WidgetComponentStore.DISCOVERY_TOKEN_KEY,
                UUID.randomUUID().toString()).commit();
    }

    @Override
    public void onServiceBind(XposedService value) {
        service = value;
        try {
            reconcileOnBind();
        } catch (Throwable error) {
            Log.w("LiquidDock", "initial Remote Preferences reconciliation failed", error);
        }
    }

    @Override
    public void onServiceDied(XposedService value) {
        if (service == value) service = null;
    }

    @Override
    public void onSharedPreferenceChanged(SharedPreferences sharedPreferences, String key) {
        if (reconciling) return;
        try {
            syncKeyToRemote(key, sharedPreferences);
        } catch (Throwable error) {
            Log.w("LiquidDock", "Remote Preferences sync failed for " + key, error);
        }
        try {
            com.hellovoid.liquiddock.os4.Os4ConfigSync.onPreferenceChanged(this, key);
        } catch (Throwable error) {
            Log.w("LiquidDock", "OS4 grid config sync failed for " + key, error);
        }
    }

    private void reconcileOnBind() {
        SharedPreferences remote = remotePreferences(ConfigReader.REMOTE_GROUP);
        if (remote == null || localPreferences == null) return;
        Map<String, ?> localAll = localPreferences.getAll();
        Map<String, ?> remoteAll = remote.getAll();
        boolean hasLocalConfig = false;
        if (localAll != null) {
            for (String key : localAll.keySet()) {
                if (!WidgetComponentStore.DISCOVERY_TOKEN_KEY.equals(key)
                        && !WidgetComponentStore.DISCOVERY_REQUEST_KEY.equals(key)) {
                    hasLocalConfig = true;
                    break;
                }
            }
        }

        // Discovery token/request are transport metadata, not user config. Ignore them when
        // deciding whether an otherwise-empty local store should pull current remote config.
        if (!hasLocalConfig && remoteAll != null && !remoteAll.isEmpty()) {
            String token = localPreferences.getString(WidgetComponentStore.DISCOVERY_TOKEN_KEY, null);
            String request = localPreferences.getString(WidgetComponentStore.DISCOVERY_REQUEST_KEY, null);
            reconciling = true;
            try {
                copyAll(remote, localPreferences);
                SharedPreferences.Editor metadata = localPreferences.edit();
                if (token != null && !token.isEmpty()) {
                    metadata.putString(WidgetComponentStore.DISCOVERY_TOKEN_KEY, token);
                }
                if (request != null && !request.isEmpty()) {
                    metadata.putString(WidgetComponentStore.DISCOVERY_REQUEST_KEY, request);
                }
                metadata.commit();
                ensureWidgetDiscoveryToken();
                debugLog("seeded local UI prefs from API101 Remote Preferences");
            } finally {
                reconciling = false;
            }
            // Publish retained/generated discovery metadata back down after pulling config.
            syncToRemote(localPreferences);
        } else if (!hasLocalConfig) {
            // Both stores are empty: initialize only the current preset after checking remote.
            // Seeding in onCreate() would overwrite already-saved runtime preferences.
            reconciling = true;
            try {
                PresetManager.applyDefault(localPreferences.edit());
            } finally {
                reconciling = false;
            }
            syncToRemote(localPreferences);
            debugLog("initialized current default profile");
        } else if (localAll != null && !localAll.isEmpty()) {
            syncToRemote(localPreferences);
            debugLog("seeded API101 Remote Preferences from local UI prefs");
        }
    }

    private void debugLog(String message) {
        if (localPreferences == null
                || !localPreferences.getBoolean(
                        ConfigSchema.Debug.LOGGING.name(),
                        ConfigSchema.Debug.LOGGING.runtimeFallback())) {
            return;
        }
        Log.i("LiquidDock", message);
    }

    /** Settings-process diagnostics share the existing opt-in logging gate. */
    void logScopedRestart(String detail) {
        debugLog("LD_SCOPE_RESTART " + detail);
    }

    public static XposedService service() { return service; }

    public static SharedPreferences remotePreferences(String group) {
        XposedService value = service;
        return value != null ? value.getRemotePreferences(group) : null;
    }

    /** Full-seed only — used on initial bind.  Incremental updates use syncKeyToRemote. */
    public static boolean syncToRemote(SharedPreferences local) {
        if (local == null) return false;
        SharedPreferences remote = remotePreferences(ConfigReader.REMOTE_GROUP);
        if (remote == null) return false;
        return copyAll(local, remote);
    }

    /** Incremental: sync a single key change to the Remote Preferences store. */
    private static void syncKeyToRemote(String key, SharedPreferences source) {
        SharedPreferences remote = remotePreferences(ConfigReader.REMOTE_GROUP);
        if (remote == null) return;
        SharedPreferences.Editor editor = remote.edit();
        if (editor == null) return;
        Map<String, ?> all = source.getAll();
        Object value = all.get(key);
        if (value == null) {
            editor.remove(key);
        } else if (value instanceof Boolean) {
            editor.putBoolean(key, (Boolean) value);
        } else if (value instanceof Integer) {
            editor.putInt(key, (Integer) value);
        } else if (value instanceof Long) {
            editor.putLong(key, (Long) value);
        } else if (value instanceof Float) {
            editor.putFloat(key, (Float) value);
        } else if (value instanceof String) {
            editor.putString(key, (String) value);
        } else if (value instanceof java.util.Set) {
            @SuppressWarnings("unchecked")
            java.util.Set<String> strings = (java.util.Set<String>) value;
            editor.putStringSet(key, strings);
        }
        editor.apply();
    }

    private static boolean copyAll(SharedPreferences source, SharedPreferences destination) {
        SharedPreferences.Editor editor = destination.edit();
        if (editor == null) return false;
        editor.clear();
        for (Map.Entry<String, ?> entry : source.getAll().entrySet()) {
            String key = entry.getKey();
            Object value = entry.getValue();
            if (value instanceof Boolean) editor.putBoolean(key, (Boolean) value);
            else if (value instanceof Integer) editor.putInt(key, (Integer) value);
            else if (value instanceof Long) editor.putLong(key, (Long) value);
            else if (value instanceof Float) editor.putFloat(key, (Float) value);
            else if (value instanceof String) editor.putString(key, (String) value);
            else if (value instanceof java.util.Set) {
                @SuppressWarnings("unchecked")
                java.util.Set<String> strings = (java.util.Set<String>) value;
                editor.putStringSet(key, strings);
            }
        }
        return editor.commit();
    }
}
