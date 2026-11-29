package com.hellovoid.liquiddock;

import android.content.Context;
import android.content.SharedPreferences;
import android.os.Handler;
import android.os.Looper;

/**
 * 通知玻璃的崩溃守卫。
 *
 * <p>SystemUI 崩溃循环会把设备拖进安全模式，所以这里在最外层拦一道：每次 SystemUI 启动只登记
 * 一次「尚未证明健康」的启动，60 秒后清零；连续两次启动都没活到清零（即连续两次崩溃），下一次
 * 直接不装 hook —— 失败关闭，宁可没有玻璃也不赌。
 *
 * <p>记账放在 SystemUI 自己的 SharedPreferences 里（模块进程与它不同 uid），同步 commit，
 * 崩溃前必须落盘。
 */
final class SystemUiNotificationGlassGuard {
    private static final String TAG = "[DC][NotifGlass]";
    private static final String PREFS = "liquid_notif_glass_guard";
    private static final String KEY_UNHEALTHY = "unhealthy_starts";
    private static final String KEY_PID = "last_pid";
    private static final String KEY_ALLOWED = "last_allowed";
    private static final String KEY_BOOT = "boot_id";
    private static final long HEALTHY_UPTIME_MS = 60_000L;

    private static Context appContext;
    private static boolean resetScheduled;

    private SystemUiNotificationGlassGuard() {}

    /** true = 允许安装；false = 已经连续两次没活下来，保持不接管。 */
    static synchronized boolean allow(Context context, Handler mainHandler) {
        if (context == null) {
            Api101Bridge.log(TAG + " crash guard: no Application context, staying inert");
            return false;
        }
        appContext = context.getApplicationContext() != null
                ? context.getApplicationContext() : context;
        try {
            SharedPreferences prefs = appContext.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
            // LSPosed 会把同一个模块注入同一进程两次（SystemUI + 插件），按 pid 去重，
            // 否则一次启动会被记成两次「未证明健康」。
            int pid = android.os.Process.myPid();
            if (prefs.getInt(KEY_PID, 0) == pid) {
                return prefs.getBoolean(KEY_ALLOWED, true);
            }
            String bootId = bootId();
            if (bootId != null && !bootId.equals(prefs.getString(KEY_BOOT, ""))) {
                // 换了一次开机：上一轮的崩溃记录不再算数，重新给机会
                prefs.edit().putInt(KEY_UNHEALTHY, 0).putString(KEY_BOOT, bootId).commit();
            }
            int unhealthy = prefs.getInt(KEY_UNHEALTHY, 0);
            if (unhealthy >= 2) {
                prefs.edit().putInt(KEY_PID, pid).putBoolean(KEY_ALLOWED, false).commit();
                Api101Bridge.log(TAG + " crash guard tripped after " + unhealthy
                        + " unhealthy starts; not installing hooks");
                NotifGlassDiag.log(
                        "notif glass crash guard tripped unhealthy=" + unhealthy);
                return false;
            }
            prefs.edit()
                    .putInt(KEY_UNHEALTHY, unhealthy + 1)
                    .putInt(KEY_PID, pid)
                    .putBoolean(KEY_ALLOWED, true)
                    .commit();
            scheduleHealthyReset(mainHandler != null
                    ? mainHandler : new Handler(Looper.getMainLooper()));
            return true;
        } catch (Throwable error) {
            Api101Bridge.log(TAG + " crash guard unavailable; staying inert", error);
            return false;
        }
    }

    /** /proc/sys/kernel/random/boot_id：换开机就换 id，用于跨重启清零。 */
    private static String bootId() {
        try (java.io.BufferedReader reader = new java.io.BufferedReader(
                new java.io.FileReader("/proc/sys/kernel/random/boot_id"))) {
            String line = reader.readLine();
            return line != null ? line.trim() : null;
        } catch (Throwable error) {
            return null;
        }
    }

    /** SystemUI 活过 60 秒即视为这一代健康，清账。 */
    private static void scheduleHealthyReset(Handler mainHandler) {
        if (resetScheduled) return;
        resetScheduled = true;
        try {
            mainHandler.postDelayed(() -> {
                try {
                    if (appContext != null) {
                        appContext.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
                                .edit().putInt(KEY_UNHEALTHY, 0).commit();
                        Api101Bridge.log(TAG + " crash guard cleared (healthy 60s)");
                    }
                } catch (Throwable ignored) { }
            }, HEALTHY_UPTIME_MS);
        } catch (Throwable error) {
            Api101Bridge.log(TAG + " crash guard reset scheduling failed", error);
        }
    }
}
