package com.hellovoid.liquiddock.os4

import android.content.Context
import android.content.SharedPreferences
import android.net.Uri
import android.os.UserManager
import android.util.Log
import androidx.preference.PreferenceManager
import com.hellovoid.liquiddock.config.ConfigSchema
import java.io.File
import java.io.FileInputStream
import java.io.FileOutputStream
import java.io.IOException

/**
 * Local store and retention manager for scheduled, manual, and pre-update OS4 desktop
 * layout snapshots saved under app-private filesDir/layout_snapshots/.
 */
object Os4LayoutSnapshotStore {
    private const val TAG = "LiquidDock-LayoutSnap"
    private const val DIR_NAME = "layout_snapshots"
    private const val PREFS_NAME = "os4_layout_snapshot_prefs"
    private const val KEY_MIGRATED = "layout_snapshot_prefs_migrated"

    const val KEY_AUTO_ENABLED = "layout_snapshot_auto_enabled"
    const val KEY_INTERVAL_HOURS = "layout_snapshot_interval_hours"
    const val KEY_MAX_COUNT = "layout_snapshot_max_count"
    const val KEY_LAST_HASH = "layout_snapshot_last_hash"
    const val KEY_LAST_MODULE_VERSION = "layout_snapshot_last_module_version"
    const val KEY_LAST_CAPTURE_MS = "layout_snapshot_last_capture_ms"

    const val DEFAULT_INTERVAL_HOURS = 12
    const val MIN_INTERVAL_HOURS = 1
    const val MAX_INTERVAL_HOURS = 168

    const val DEFAULT_MAX_COUNT = 10
    const val MIN_MAX_COUNT = 1
    const val MAX_MAX_COUNT = 50

    const val REASON_AUTO = "auto"
    const val REASON_MANUAL = "manual"
    const val REASON_PRE_UPDATE = "pre_update"

    private val SNAPSHOT_NAME_REGEX = Regex("^snapshot_([0-9]+)_(auto|manual|pre_update)\\.zip$")
    private val CAPTURE_LOCK = Any()

    data class SnapshotInfo(
        val file: File,
        val timestampMs: Long,
        val reason: String,
        val sizeBytes: Long,
        val fileCount: Int,
        val gridSummary: String,
    )

    sealed class CaptureResult {
        data class Saved(val info: SnapshotInfo) : CaptureResult()
        object SkippedUnchanged : CaptureResult()
        data class Failed(val message: String) : CaptureResult()
    }

    @JvmStatic
    fun isUserUnlocked(context: Context): Boolean {
        val um = context.getSystemService(UserManager::class.java)
        return um == null || um.isUserUnlocked
    }

    /**
     * Dedicated SharedPreferences isolated from default prefs so LSPosed Remote Preferences
     * reconciliation (`copyAll`/`clear`) or preset resets can never wipe snapshot settings.
     * Performs a one-time migration from legacy default SharedPreferences.
     */
    @JvmStatic
    fun snapshotPrefs(context: Context): SharedPreferences {
        val appContext = context.applicationContext ?: context
        val dedicated = appContext.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)
        if (!dedicated.getBoolean(KEY_MIGRATED, false)) {
            synchronized(CAPTURE_LOCK) {
                if (!dedicated.getBoolean(KEY_MIGRATED, false)) {
                    val legacy = runCatching {
                        PreferenceManager.getDefaultSharedPreferences(appContext)
                    }.getOrNull()
                    val ed = dedicated.edit()
                    if (legacy != null) {
                        if (!dedicated.contains(KEY_AUTO_ENABLED) && legacy.contains(KEY_AUTO_ENABLED)) {
                            ed.putBoolean(KEY_AUTO_ENABLED, legacy.getBoolean(KEY_AUTO_ENABLED, false))
                        }
                        if (!dedicated.contains(KEY_INTERVAL_HOURS) && legacy.contains(KEY_INTERVAL_HOURS)) {
                            ed.putInt(KEY_INTERVAL_HOURS, legacy.getInt(KEY_INTERVAL_HOURS, DEFAULT_INTERVAL_HOURS))
                        }
                        if (!dedicated.contains(KEY_MAX_COUNT) && legacy.contains(KEY_MAX_COUNT)) {
                            ed.putInt(KEY_MAX_COUNT, legacy.getInt(KEY_MAX_COUNT, DEFAULT_MAX_COUNT))
                        }
                        if (!dedicated.contains(KEY_LAST_HASH) && legacy.contains(KEY_LAST_HASH)) {
                            legacy.getString(KEY_LAST_HASH, null)?.let { ed.putString(KEY_LAST_HASH, it) }
                        }
                        if (!dedicated.contains(KEY_LAST_MODULE_VERSION) && legacy.contains(KEY_LAST_MODULE_VERSION)) {
                            ed.putLong(KEY_LAST_MODULE_VERSION, legacy.getLong(KEY_LAST_MODULE_VERSION, 0L))
                        }
                    }
                    ed.putBoolean(KEY_MIGRATED, true)
                    ed.commit()
                }
            }
        }
        return dedicated
    }

    @JvmStatic
    fun isAutoEnabled(prefs: SharedPreferences): Boolean =
        prefs.getBoolean(KEY_AUTO_ENABLED, false)

    @JvmStatic
    fun isAutoEnabled(context: Context): Boolean =
        isAutoEnabled(snapshotPrefs(context))

    @JvmStatic
    fun setAutoEnabled(context: Context, prefs: SharedPreferences, enabled: Boolean) {
        val sp = snapshotPrefs(context)
        val ed = sp.edit().putBoolean(KEY_AUTO_ENABLED, enabled)
        if (enabled && sp.getLong(KEY_LAST_MODULE_VERSION, 0L) <= 0L) {
            val currentVer = currentModuleVersionCode(context)
            if (currentVer > 0L) {
                ed.putLong(KEY_LAST_MODULE_VERSION, currentVer)
            }
        }
        ed.commit()
        if (prefs !== sp) {
            prefs.edit().putBoolean(KEY_AUTO_ENABLED, enabled).commit()
        }
        Os4LayoutSnapshotJobService.syncSchedule(context)
    }

    @JvmStatic
    fun intervalHours(prefs: SharedPreferences): Int =
        clampIntervalHours(prefs.getInt(KEY_INTERVAL_HOURS, DEFAULT_INTERVAL_HOURS))

    @JvmStatic
    fun setIntervalHours(context: Context, prefs: SharedPreferences, hours: Int) {
        val clamped = clampIntervalHours(hours)
        val sp = snapshotPrefs(context)
        sp.edit().putInt(KEY_INTERVAL_HOURS, clamped).commit()
        if (prefs !== sp) {
            prefs.edit().putInt(KEY_INTERVAL_HOURS, clamped).commit()
        }
        Os4LayoutSnapshotJobService.syncSchedule(context)
    }

    @JvmStatic
    fun maxCount(prefs: SharedPreferences): Int =
        clampMaxCount(prefs.getInt(KEY_MAX_COUNT, DEFAULT_MAX_COUNT))

    @JvmStatic
    fun setMaxCount(context: Context, prefs: SharedPreferences, count: Int) {
        val clamped = clampMaxCount(count)
        val sp = snapshotPrefs(context)
        sp.edit().putInt(KEY_MAX_COUNT, clamped).commit()
        if (prefs !== sp) {
            prefs.edit().putInt(KEY_MAX_COUNT, clamped).commit()
        }
        pruneOldSnapshots(snapshotDir(context), clamped)
    }

    internal fun isOverdue(nowMs: Long, lastCaptureMs: Long, intervalHours: Int, existingCount: Int): Boolean {
        if (existingCount <= 0) return true
        if (lastCaptureMs <= 0L) return true
        val periodMs = clampIntervalHours(intervalHours).toLong() * 3_600_000L
        return nowMs - lastCaptureMs >= periodMs
    }

    internal fun clampIntervalHours(hours: Int): Int =
        hours.coerceIn(MIN_INTERVAL_HOURS, MAX_INTERVAL_HOURS)

    internal fun clampMaxCount(count: Int): Int =
        count.coerceIn(MIN_MAX_COUNT, MAX_MAX_COUNT)

    internal fun snapshotDir(context: Context): File = File(context.filesDir, DIR_NAME)

    internal fun parseSnapshotFileName(name: String): Pair<Long, String>? {
        val match = SNAPSHOT_NAME_REGEX.matchEntire(name) ?: return null
        val ts = match.groupValues[1].toLongOrNull() ?: return null
        val reason = match.groupValues[2]
        return ts to reason
    }

    @JvmStatic
    fun reasonLabel(reason: String): String = when (reason) {
        REASON_AUTO -> "定时"
        REASON_MANUAL -> "手动"
        REASON_PRE_UPDATE -> "更新前"
        else -> reason
    }

    @JvmStatic
    fun listSnapshots(context: Context): List<SnapshotInfo> {
        val dir = snapshotDir(context)
        val files = dir.listFiles() ?: return emptyList()
        return files.mapNotNull { file ->
            if (!file.isFile) return@mapNotNull null
            val parsed = parseSnapshotFileName(file.name) ?: return@mapNotNull null
            readSnapshotInfo(file, parsed.first, parsed.second)
        }.sortedByDescending { it.timestampMs }
    }

    @JvmStatic
    fun captureSnapshot(
        context: Context,
        reason: String,
        skipIfUnchanged: Boolean,
    ): CaptureResult = synchronized(CAPTURE_LOCK) {
        val appContext = context.applicationContext ?: context
        if (!isUserUnlocked(appContext)) {
            return CaptureResult.Failed("设备尚未解锁")
        }
        val gridPrefs = PreferenceManager.getDefaultSharedPreferences(appContext)
        val snapPrefs = snapshotPrefs(appContext)
        return try {
            val entries = Os4DesktopLayoutBackup.captureLayoutEntries()
            val hash = Os4DesktopLayoutBackup.computeLayoutHash(gridPrefs, entries)
            val dir = snapshotDir(appContext)
            if (!dir.exists() && !dir.mkdirs()) {
                return CaptureResult.Failed("无法创建快照目录")
            }
            val existingCount = dir.listFiles()?.count {
                it.isFile && parseSnapshotFileName(it.name) != null
            } ?: 0
            if (skipIfUnchanged && existingCount > 0 && hash == snapPrefs.getString(KEY_LAST_HASH, null)) {
                snapPrefs.edit().putLong(KEY_LAST_CAPTURE_MS, System.currentTimeMillis()).commit()
                return CaptureResult.SkippedUnchanged
            }

            val ts = System.currentTimeMillis()
            val safeReason = if (reason == REASON_AUTO || reason == REASON_MANUAL || reason == REASON_PRE_UPDATE) {
                reason
            } else {
                REASON_MANUAL
            }
            var finalFile = File(dir, "snapshot_${ts}_${safeReason}.zip")
            var bump = ts
            while (finalFile.exists()) {
                bump += 1L
                finalFile = File(dir, "snapshot_${bump}_${safeReason}.zip")
            }
            val tmpFile = File(dir, ".${finalFile.name}.tmp")
            try {
                FileOutputStream(tmpFile).use { fos ->
                    Os4DesktopLayoutBackup.writeLayoutArchive(fos, gridPrefs, entries, safeReason, hash)
                }
                if (!tmpFile.renameTo(finalFile)) {
                    throw IOException("保存快照文件失败")
                }
            } finally {
                if (tmpFile.exists()) tmpFile.delete()
            }

            snapPrefs.edit()
                .putString(KEY_LAST_HASH, hash)
                .putLong(KEY_LAST_CAPTURE_MS, bump)
                .commit()
            pruneOldSnapshots(dir, maxCount(snapPrefs))
            val info = readSnapshotInfo(finalFile, bump, safeReason)
            Log.i(TAG, "Captured layout snapshot: ${finalFile.name} (${info.fileCount} files, ${info.sizeBytes} bytes)")
            CaptureResult.Saved(info)
        } catch (error: Throwable) {
            val msg = error.message ?: error.javaClass.simpleName
            Log.w(TAG, "Snapshot capture failed ($reason): $msg", error)
            CaptureResult.Failed(msg)
        }
    }

    @JvmStatic
    fun captureIfOverdue(context: Context): CaptureResult? {
        val appContext = context.applicationContext ?: context
        if (!isUserUnlocked(appContext)) return null
        val snapPrefs = snapshotPrefs(appContext)
        if (!isAutoEnabled(snapPrefs)) return null
        val dir = snapshotDir(appContext)
        val parsed = dir.listFiles()?.mapNotNull { file ->
            if (!file.isFile) null else parseSnapshotFileName(file.name)?.first
        } ?: emptyList()
        val newestTs = parsed.maxOrNull() ?: 0L
        val lastMs = maxOf(snapPrefs.getLong(KEY_LAST_CAPTURE_MS, 0L), newestTs)
        if (!isOverdue(System.currentTimeMillis(), lastMs, intervalHours(snapPrefs), parsed.size)) {
            return null
        }
        return captureSnapshot(appContext, REASON_AUTO, skipIfUnchanged = true)
    }

    @JvmStatic
    fun capturePreUpdateIfNeeded(context: Context, forceCheckVersion: Boolean) {
        val appContext = context.applicationContext ?: context
        if (!isUserUnlocked(appContext)) return
        val snapPrefs = snapshotPrefs(appContext)
        val currentVer = currentModuleVersionCode(appContext)
        val previousVer = snapPrefs.getLong(KEY_LAST_MODULE_VERSION, 0L)
        if (!isAutoEnabled(snapPrefs)) {
            if (currentVer > 0L && currentVer != previousVer) {
                snapPrefs.edit().putLong(KEY_LAST_MODULE_VERSION, currentVer).commit()
            }
            return
        }
        val shouldCapture = if (forceCheckVersion) {
            previousVer > 0L && currentVer > 0L && currentVer != previousVer
        } else {
            true
        }
        var captureOk = true
        if (shouldCapture) {
            val result = captureSnapshot(appContext, REASON_PRE_UPDATE, skipIfUnchanged = false)
            captureOk = result !is CaptureResult.Failed
        }
        if (captureOk && currentVer > 0L && currentVer != previousVer) {
            snapPrefs.edit().putLong(KEY_LAST_MODULE_VERSION, currentVer).commit()
        }
    }

    internal fun pruneOldSnapshots(dir: File, maxCount: Int) {
        val limit = clampMaxCount(maxCount)
        val files = dir.listFiles() ?: return
        val sorted = files.mapNotNull { file ->
            if (!file.isFile) return@mapNotNull null
            val parsed = parseSnapshotFileName(file.name) ?: return@mapNotNull null
            parsed.first to file
        }.sortedByDescending { it.first }
        if (sorted.size <= limit) return
        for (i in limit until sorted.size) {
            sorted[i].second.delete()
        }
    }

    @JvmStatic
    fun deleteSnapshot(file: File): Boolean = synchronized(CAPTURE_LOCK) {
        return file.isFile && file.delete()
    }

    @JvmStatic
    @Throws(IOException::class)
    fun exportSnapshotToUri(context: Context, snapshotFile: File, destUri: Uri) {
        if (!snapshotFile.isFile) throw IOException("快照文件不存在")
        val out = context.contentResolver.openOutputStream(destUri, "wt")
            ?: throw IOException("无法打开目标文件")
        out.use { dst ->
            FileInputStream(snapshotFile).use { src ->
                src.copyTo(dst)
            }
        }
    }

    private fun readSnapshotInfo(file: File, timestampMs: Long, reason: String): SnapshotInfo {
        val manifest = Os4DesktopLayoutBackup.readManifestFromZip(file)
        val fileCount = manifest?.optJSONArray("files")?.length() ?: 0
        val grid = manifest?.optJSONObject("grid")
        val gridSummary = if (grid != null && grid.optBoolean(ConfigSchema.Grid.ENABLED.name(), false)) {
            val cols = grid.optInt(ConfigSchema.Grid.COLUMNS.name(), ConfigSchema.Grid.COLUMNS.uiDefault())
            val rows = grid.optInt(ConfigSchema.Grid.ROWS.name(), ConfigSchema.Grid.ROWS.uiDefault())
            "网格 ${cols}×${rows}"
        } else {
            "默认网格"
        }
        return SnapshotInfo(
            file = file,
            timestampMs = manifest?.optLong("exported_at", timestampMs)?.takeIf { it > 0L } ?: timestampMs,
            reason = reason,
            sizeBytes = file.length(),
            fileCount = fileCount,
            gridSummary = gridSummary,
        )
    }

    private fun currentModuleVersionCode(context: Context): Long {
        return runCatching {
            val info = context.packageManager.getPackageInfo(context.packageName, 0)
            info.longVersionCode
        }.getOrDefault(0L)
    }
}
