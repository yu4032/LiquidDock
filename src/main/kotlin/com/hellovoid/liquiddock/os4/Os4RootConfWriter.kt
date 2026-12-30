package com.hellovoid.liquiddock.os4

import android.content.Context
import android.util.Log

/**
 * Replace complete CE and DE snapshots through the Launcher mount namespace.
 * Each destination is renamed atomically from a private staging file; CE
 * remains authoritative when accessible (the renames aren't transactional).
 */
internal object Os4RootConfWriter {
    private const val TAG = "LiquidDock-OS4Conf"
    const val PRIMARY = "/data/user/0/com.miui.home/files/liquiddock-native.conf"
    private const val TARGET_MEMLOCK_BYTES = 4 * 1024 * 1024

    // Raise RLIMIT_MEMLOCK on com.miui.home and its hyos_spawner parent so all native
    // inline hook pages can be mlock()'d and future restarts inherit the raised limit.
    private val RAISE_MEMLOCK_SNIPPET = """
        PP="${'$'}(awk '{print ${'$'}4}' "/proc/${'$'}P/stat" 2>/dev/null || true)"
        if [ -n "${'$'}PP" ] && [ "${'$'}(readlink "/proc/${'$'}PP/exe" 2>/dev/null || true)" = "/system_ext/bin/hyos_spawner" ]; then
            toybox ulimit -P "${'$'}PP" -Hl $TARGET_MEMLOCK_BYTES 2>/dev/null && toybox ulimit -P "${'$'}PP" -Sl $TARGET_MEMLOCK_BYTES 2>/dev/null || true
        fi
        toybox ulimit -P "${'$'}P" -Hl $TARGET_MEMLOCK_BYTES 2>/dev/null && toybox ulimit -P "${'$'}P" -Sl $TARGET_MEMLOCK_BYTES 2>/dev/null || true
    """.trimIndent()

    fun ensureLauncherMemlock(): Boolean {
        return try {
            val command = """
                set -eu
                P="${'$'}(pidof -s com.miui.home || true)"
                case "${'$'}P" in ""|*[!0-9]*) exit 20 ;; esac
                $RAISE_MEMLOCK_SNIPPET
                nsenter -t "${'$'}P" -m -- sh -c '
                    [ -f "$PRIMARY" ] && : >> "$PRIMARY" || true
                ' 2>/dev/null || true
                echo RESULT_OK
            """.trimIndent()
            val process = ProcessBuilder("su", "-c", command)
                .redirectErrorStream(true)
                .start()
            val output = process.inputStream.bufferedReader().readText().trim()
            process.waitFor() == 0 && output.lineSequence().any { it.trim() == "RESULT_OK" }
        } catch (error: Throwable) {
            Log.w(TAG, "Raise launcher memlock failed", error)
            false
        }
    }

    fun restartLauncherForBootRecovery(): Boolean {
        return try {
            val command = """
                set -eu
                P="${'$'}(pidof -s com.miui.home || true)"
                case "${'$'}P" in ""|*[!0-9]*) ;; *)
                    $RAISE_MEMLOCK_SNIPPET
                ;; esac
                am force-stop com.miui.home
                echo RESULT_OK
            """.trimIndent()
            val process = ProcessBuilder("su", "-c", command)
                .redirectErrorStream(true)
                .start()
            val output = process.inputStream.bufferedReader().readText().trim()
            process.waitFor() == 0 && output.lineSequence().any { it.trim() == "RESULT_OK" }
        } catch (error: Throwable) {
            Log.w(TAG, "Boot recovery launcher restart failed", error)
            false
        }
    }

    fun write(@Suppress("UNUSED_PARAMETER") context: Context, conf: String): Boolean {
        return try {
            // No preference value is shell-interpolated; config arrives on stdin.
            val command = """
                set -eu
                P="${'$'}(pidof -s com.miui.home || true)"
                case "${'$'}P" in ""|*[!0-9]*) exit 20 ;; esac
                $RAISE_MEMLOCK_SNIPPET
                nsenter -t "${'$'}P" -m -- sh -eu -c '
                    CE=/data/user/0/com.miui.home/files
                    DE=/data/user_de/0/com.miui.home/files
                    [ -d "${'$'}CE" ] && [ -d "${'$'}DE" ] || exit 21
                    umask 077
                    TDE="${'$'}(mktemp "${'$'}DE/.liquiddock-early.XXXXXX")"
                    TCE="${'$'}(mktemp "${'$'}CE/.liquiddock-main.XXXXXX")"
                    trap "rm -f ${'$'}TDE ${'$'}TCE" EXIT
                    cat > "${'$'}TDE"
                    cp "${'$'}TDE" "${'$'}TCE"
                    U="${'$'}(stat -c %u "${'$'}CE")"
                    chown "${'$'}U:${'$'}U" "${'$'}TDE" "${'$'}TCE"
                    chmod 600 "${'$'}TDE" "${'$'}TCE"
                    mv -f "${'$'}TDE" "${'$'}DE/liquiddock-native-early.conf"
                    mv -f "${'$'}TCE" "${'$'}CE/liquiddock-native.conf"
                    echo RESULT_OK
                '
            """.trimIndent()
            val process = ProcessBuilder("su", "-c", command)
                .redirectErrorStream(true)
                .start()
            process.outputStream.use { it.write(conf.toByteArray(Charsets.UTF_8)) }
            val output = process.inputStream.bufferedReader().readText().trim()
            val exit = process.waitFor()
            val success = exit == 0 &&
                output.lineSequence().any { it.trim() == "RESULT_OK" }
            if (!success) Log.e(TAG, "Native snapshot publish failed: exit=$exit $output")
            success
        } catch (error: Throwable) {
            Log.e(TAG, "Native snapshot publish failed", error)
            false
        }
    }

    fun clearWorkstationAllAppsDb(): Boolean {
        return try {
            val command = """
                set -eu
                am force-stop com.miui.home
                sleep 0.5
                rm -f \
                    /data/user_de/0/com.miui.home/files/liquiddock-ws-layout.bin \
                    /data/user_de/0/com.miui.home/files/liquiddock-ws-layout-v3.bin \
                    /data/user_de/0/com.miui.home/databases/laptop/launcher_rotatable*.db \
                    /data/user_de/0/com.miui.home/databases/laptop/launcher_rotatable*.db-shm \
                    /data/user_de/0/com.miui.home/databases/laptop/launcher_rotatable*.db-wal
                echo RESULT_OK
            """.trimIndent()
            val process = ProcessBuilder("su", "-c", "nsenter -t 1 -m -- sh -eu")
                .redirectErrorStream(true)
                .start()
            process.outputStream.use { it.write((command + "\n").toByteArray(Charsets.UTF_8)) }
            val output = process.inputStream.bufferedReader().readText().trim()
            val success = process.waitFor() == 0 &&
                output.lineSequence().any { it.trim() == "RESULT_OK" }
            if (!success) Log.e(TAG, "Clear workstation AllApps DB failed: $output")
            success
        } catch (error: Throwable) {
            Log.e(TAG, "Clear workstation AllApps DB failed", error)
            false
        }
    }
}
