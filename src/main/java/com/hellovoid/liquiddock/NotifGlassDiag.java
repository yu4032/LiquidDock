package com.hellovoid.liquiddock;

import java.io.File;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

/** 诊断落盘：logcat 被其他模块刷爆，SystemUI 私有 cache 里的文件才是可靠证据。 */
final class NotifGlassDiag {
    private static final File FILE = new File(
            "/data/user_de/0/com.android.systemui/cache/liquiddock_notifglass.log");
    private static final SimpleDateFormat TIME =
            new SimpleDateFormat("HH:mm:ss.SSS", Locale.US);

    private NotifGlassDiag() {}

    static void log(String message, Throwable error) {
        log(message + " " + (error == null ? "" : error.getClass().getSimpleName()
                + ": " + error.getMessage()));
    }

    static synchronized void log(String message) {
        android.util.Log.i("LiquidDockDiag", message);
        try (FileOutputStream out = new FileOutputStream(FILE, true)) {
            out.write((TIME.format(new Date()) + " " + message + "\n")
                    .getBytes(StandardCharsets.UTF_8));
        } catch (Throwable ignored) { }
    }
}
