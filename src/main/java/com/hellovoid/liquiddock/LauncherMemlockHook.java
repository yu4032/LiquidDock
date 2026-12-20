package com.hellovoid.liquiddock;

import android.content.SharedPreferences;

import com.hellovoid.liquiddock.config.ConfigSchema;

import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.List;

/**
 * Raises RLIMIT_MEMLOCK for com.miui.home at Zygote fork time via --rlimit so all native inline
 * hook pages can be mlock()'d without hitting the default 64 KiB Android app limit.
 *
 * <p>Because system_server lacks CAP_SYS_RESOURCE, it cannot call prlimit64 on com.miui.home
 * directly. Injecting --rlimit into ZygoteProcess.zygoteSendArgsAndGetResult lets zygote64
 * (uid 0, full CAP_SYS_RESOURCE) apply the limit before dropping privileges.</p>
 */
final class LauncherMemlockHook {
    private static final String TAG = "[DC][LauncherMemlock]";
    private static final String LAUNCHER_NICE_NAME_ARG = "--nice-name=com.miui.home";
    // Linux RLIMIT_MEMLOCK = 8 on arm64/x86_64; 4 MiB covers all hook code pages with headroom.
    static final int RLIMIT_MEMLOCK = 8;
    static final int TARGET_MEMLOCK_BYTES = 4 * 1024 * 1024;
    private static final String RLIMIT_MEMLOCK_PREFIX = "--rlimit=" + RLIMIT_MEMLOCK + ",";
    static final String LAUNCHER_RLIMIT_ARG =
            RLIMIT_MEMLOCK_PREFIX + TARGET_MEMLOCK_BYTES + "," + TARGET_MEMLOCK_BYTES;

    private static boolean attempted;
    private static boolean installed;
    private static volatile boolean liveEnabled;
    private static ClassLoader targetClassLoader;
    private static SharedPreferences preferences;
    private static SharedPreferences.OnSharedPreferenceChangeListener listener;

    private LauncherMemlockHook() {}

    static synchronized void initialize(
            ClassLoader classLoader, SharedPreferences next, boolean initialEnabled) {
        if (preferences != null && listener != null) {
            preferences.unregisterOnSharedPreferenceChangeListener(listener);
        }
        targetClassLoader = classLoader;
        preferences = next;
        liveEnabled = initialEnabled;
        if (initialEnabled) install();
        listener = (prefs, key) -> {
            if (key != null && !ConfigSchema.Core.ENABLED.name().equals(key)) return;
            boolean enabled = prefs.getBoolean(ConfigSchema.Core.ENABLED.name(),
                    ConfigSchema.Core.ENABLED.runtimeFallback());
            liveEnabled = enabled;
            if (enabled) install();
        };
        if (next != null) next.registerOnSharedPreferenceChangeListener(listener);
    }

    static synchronized boolean install() {
        if (attempted) return installed;
        attempted = true;
        try {
            ClassLoader cl = targetClassLoader != null
                    ? targetClassLoader : ClassLoader.getSystemClassLoader();
            Class<?> zygoteProcess = Class.forName("android.os.ZygoteProcess", false, cl);
            Class<?> zygoteState = Class.forName(
                    "android.os.ZygoteProcess$ZygoteState", false, zygoteProcess.getClassLoader());
            Method sendArgs = zygoteProcess.getDeclaredMethod(
                    "zygoteSendArgsAndGetResult",
                    zygoteState,
                    int.class,
                    ArrayList.class);

            HookUtil.hook(sendArgs, chain -> {
                Object[] callArgs = chain.getArgs().toArray(new Object[0]);
                if (liveEnabled && callArgs.length == 3 && callArgs[2] instanceof List) {
                    try {
                        @SuppressWarnings("unchecked")
                        List<String> zygoteArgs = (List<String>) callArgs[2];
                        if (injectLauncherMemlockArg(zygoteArgs)) {
                            Api101Bridge.log(TAG + " applied " + LAUNCHER_RLIMIT_ARG
                                    + " for com.miui.home");
                        }
                    } catch (Throwable error) {
                        Api101Bridge.log(TAG + " arg injection skipped", error);
                    }
                }
                return chain.proceed(callArgs);
            });

            installed = true;
            Api101Bridge.log(TAG + " installed");
        } catch (Throwable error) {
            installed = false;
            Api101Bridge.log(TAG + " unavailable", error);
        }
        return installed;
    }

    /**
     * Inserts {@link #LAUNCHER_RLIMIT_ARG} into the Zygote flag prefix when spawning the main
     * {@code com.miui.home} process. Returns {@code true} if the list was modified.
     */
    static boolean injectLauncherMemlockArg(List<String> args) {
        if (args == null || args.isEmpty()) return false;
        boolean isLauncher = false;
        boolean hasMemlockLimit = false;
        int insertIndex = args.size();
        for (int i = 0; i < args.size(); i++) {
            String arg = args.get(i);
            if (arg == null || !arg.startsWith("--")) {
                insertIndex = i;
                break;
            }
            if (LAUNCHER_NICE_NAME_ARG.equals(arg)) {
                isLauncher = true;
            } else if (arg.startsWith(RLIMIT_MEMLOCK_PREFIX)) {
                hasMemlockLimit = true;
            }
        }
        if (!isLauncher || hasMemlockLimit) return false;
        args.add(insertIndex, LAUNCHER_RLIMIT_ARG);
        return true;
    }
}
