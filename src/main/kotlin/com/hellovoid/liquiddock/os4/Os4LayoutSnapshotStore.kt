package com.hellovoid.liquiddock.os4

import android.content.Context
import android.content.SharedPreferences
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.net.Uri
import android.util.Log
import androidx.preference.PreferenceManager
import com.hellovoid.liquiddock.config.ConfigSchema
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.FileInputStream
import java.io.FileOutputStream
import java.io.IOException
import kotlin.math.max
import kotlin.math.roundToInt

/**
 * Local store and retention manager for scheduled, manual, and pre-update OS4 desktop
 * layout snapshots saved under app-private filesDir/layout_snapshots/.
 */
object Os4LayoutSnapshotStore {
    private const val TAG = "LiquidDock-LayoutSnap"
    private const val DIR_NAME = "layout_snapshots"

    const val KEY_AUTO_ENABLED = "layout_snapshot_auto_enabled"
    const val KEY_INTERVAL_HOURS = "layout_snapshot_interval_hours"
    const val KEY_MAX_COUNT = "layout_snapshot_max_count"
    const val KEY_LAST_HASH = "layout_snapshot_last_hash"
    const val KEY_LAST_MODULE_VERSION = "layout_snapshot_last_module_version"

    const val DEFAULT_INTERVAL_HOURS = 12
    const val MIN_INTERVAL_HOURS = 1
    const val MAX_INTERVAL_HOURS = 168

    const val DEFAULT_MAX_COUNT = 10
    const val MIN_MAX_COUNT = 1
    const val MAX_MAX_COUNT = 50

    const val REASON_AUTO = "auto"
    const val REASON_MANUAL = "manual"
    const val REASON_PRE_UPDATE = "pre_update"

    private const val PREVIEW_MAX_LONG_SIDE_PX = 480
    private const val PREVIEW_JPEG_QUALITY = 75
    private const val MAX_RAW_SCREENCAP_BYTES = 24 * 1024 * 1024
    private const val HOME_WINDOW_COMPONENT = "com.miui.home/com.miui.home.launcher.Launcher"

    private val SNAPSHOT_NAME_REGEX = Regex("^snapshot_([0-9]+)_(auto|manual|pre_update)\\.zip$")
    private val CAPTURE_LOCK = Any()

    data class SnapshotInfo(
        val file: File,
        val timestampMs: Long,
        val reason: String,
        val sizeBytes: Long,
        val fileCount: Int,
        val gridSummary: String,
        val hasPreview: Boolean = false,
    )

    sealed class CaptureResult {
        data class Saved(val info: SnapshotInfo) : CaptureResult()
        object SkippedUnchanged : CaptureResult()
        data class Failed(val message: String) : CaptureResult()
    }

    @JvmStatic
    fun isAutoEnabled(prefs: SharedPreferences): Boolean =
        prefs.getBoolean(KEY_AUTO_ENABLED, false)

    @JvmStatic
    fun setAutoEnabled(context: Context, prefs: SharedPreferences, enabled: Boolean) {
        prefs.edit().putBoolean(KEY_AUTO_ENABLED, enabled).apply()
        if (enabled && prefs.getLong(KEY_LAST_MODULE_VERSION, 0L) <= 0L) {
            val currentVer = currentModuleVersionCode(context)
            if (currentVer > 0L) {
                prefs.edit().putLong(KEY_LAST_MODULE_VERSION, currentVer).apply()
            }
        }
        Os4LayoutSnapshotJobService.syncSchedule(context)
    }

    @JvmStatic
    fun intervalHours(prefs: SharedPreferences): Int =
        clampIntervalHours(prefs.getInt(KEY_INTERVAL_HOURS, DEFAULT_INTERVAL_HOURS))

    @JvmStatic
    fun setIntervalHours(context: Context, prefs: SharedPreferences, hours: Int) {
        prefs.edit().putInt(KEY_INTERVAL_HOURS, clampIntervalHours(hours)).apply()
        Os4LayoutSnapshotJobService.syncSchedule(context)
    }

    @JvmStatic
    fun maxCount(prefs: SharedPreferences): Int =
        clampMaxCount(prefs.getInt(KEY_MAX_COUNT, DEFAULT_MAX_COUNT))

    @JvmStatic
    fun setMaxCount(context: Context, prefs: SharedPreferences, count: Int) {
        val clamped = clampMaxCount(count)
        prefs.edit().putInt(KEY_MAX_COUNT, clamped).apply()
        pruneOldSnapshots(snapshotDir(context), clamped)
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
        val prefs = PreferenceManager.getDefaultSharedPreferences(appContext)
        return try {
            val entries = Os4DesktopLayoutBackup.captureLayoutEntries()
            val hash = Os4DesktopLayoutBackup.computeLayoutHash(prefs, entries)
            val dir = snapshotDir(appContext)
            if (!dir.exists() && !dir.mkdirs()) {
                return CaptureResult.Failed("无法创建快照目录")
            }
            val existingCount = dir.listFiles()?.count {
                it.isFile && parseSnapshotFileName(it.name) != null
            } ?: 0
            if (skipIfUnchanged && existingCount > 0 && hash == prefs.getString(KEY_LAST_HASH, null)) {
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
            val previewJpeg = captureHomePreviewJpeg(allowBriefHomeSwitch = (safeReason == REASON_MANUAL))
            val tmpFile = File(dir, ".${finalFile.name}.tmp")
            try {
                FileOutputStream(tmpFile).use { fos ->
                    Os4DesktopLayoutBackup.writeLayoutArchive(
                        fos,
                        prefs,
                        entries,
                        safeReason,
                        hash,
                        previewJpeg = previewJpeg,
                    )
                }
                if (!tmpFile.renameTo(finalFile)) {
                    throw IOException("保存快照文件失败")
                }
            } finally {
                if (tmpFile.exists()) tmpFile.delete()
            }

            prefs.edit().putString(KEY_LAST_HASH, hash).apply()
            pruneOldSnapshots(dir, maxCount(prefs))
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
    fun capturePreUpdateIfNeeded(context: Context, forceCheckVersion: Boolean) {
        val appContext = context.applicationContext ?: context
        val prefs = PreferenceManager.getDefaultSharedPreferences(appContext)
        val currentVer = currentModuleVersionCode(appContext)
        val previousVer = prefs.getLong(KEY_LAST_MODULE_VERSION, 0L)
        if (!isAutoEnabled(prefs)) {
            if (currentVer > 0L && currentVer != previousVer) {
                prefs.edit().putLong(KEY_LAST_MODULE_VERSION, currentVer).apply()
            }
            return
        }
        val shouldCapture = if (forceCheckVersion) {
            previousVer > 0L && currentVer > 0L && currentVer != previousVer
        } else {
            true
        }
        if (shouldCapture) {
            captureSnapshot(appContext, REASON_PRE_UPDATE, skipIfUnchanged = false)
        }
        if (currentVer > 0L && currentVer != previousVer) {
            prefs.edit().putLong(KEY_LAST_MODULE_VERSION, currentVer).apply()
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

    @JvmStatic
    fun loadSnapshotPreview(file: File): Bitmap? {
        val bytes = Os4DesktopLayoutBackup.readPreviewFromZip(file) ?: return null
        return runCatching {
            BitmapFactory.decodeByteArray(bytes, 0, bytes.size)
        }.getOrNull()
    }

    private fun captureHomePreviewJpeg(allowBriefHomeSwitch: Boolean): ByteArray? {
        return try {
            val switchFlag = if (allowBriefHomeSwitch) "1" else "0"
            val cmd = """
                POLICY="${'$'}(dumpsys window policy 2>/dev/null || true)"
                printf '%s\n' "${'$'}POLICY" | grep -q 'screenState=SCREEN_STATE_ON' || exit 0
                printf '%s\n' "${'$'}POLICY" | grep -q 'showing=false' || exit 0
                FOCUS="${'$'}(dumpsys window displays 2>/dev/null | grep -m1 mCurrentFocus || true)"
                case "${'$'}FOCUS" in
                    *"$HOME_WINDOW_COMPONENT"*)
                        screencap -p 2>/dev/null || true
                        ;;
                    *)
                        if [ "$switchFlag" = "1" ]; then
                            am start -a android.intent.action.MAIN -c android.intent.category.HOME >/dev/null 2>&1 || true
                            sleep 0.65
                            FOCUS2="${'$'}(dumpsys window displays 2>/dev/null | grep -m1 mCurrentFocus || true)"
                            case "${'$'}FOCUS2" in
                                *"$HOME_WINDOW_COMPONENT"*)
                                    screencap -p 2>/dev/null || true
                                    ;;
                            esac
                            am start -n com.hellovoid.liquiddock/.ComposeSettingsActivity -f 0x10020000 >/dev/null 2>&1 || true
                        fi
                        ;;
                esac
            """.trimIndent()
            val process = ProcessBuilder("su", "-c", "sh").start()
            process.outputStream.use { it.write((cmd + "\n").toByteArray(Charsets.UTF_8)) }
            val baos = ByteArrayOutputStream()
            val buf = ByteArray(16384)
            var total = 0
            process.inputStream.use { input ->
                while (true) {
                    val n = input.read(buf)
                    if (n == -1) break
                    total += n
                    if (total > MAX_RAW_SCREENCAP_BYTES) {
                        process.destroyForcibly()
                        return null
                    }
                    baos.write(buf, 0, n)
                }
            }
            process.waitFor()
            val rawPng = baos.toByteArray()
            if (rawPng.size < 64) return null
            downscaleToJpeg(rawPng)
        } catch (error: Throwable) {
            Log.w(TAG, "Failed to capture Home preview thumbnail: ${error.message}")
            null
        }
    }

    private fun downscaleToJpeg(rawImageBytes: ByteArray): ByteArray? {
        val bounds = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        BitmapFactory.decodeByteArray(rawImageBytes, 0, rawImageBytes.size, bounds)
        if (bounds.outWidth <= 0 || bounds.outHeight <= 0) return null

        var sample = 1
        while (max(bounds.outWidth / sample, bounds.outHeight / sample) > PREVIEW_MAX_LONG_SIDE_PX * 2) {
            sample *= 2
        }
        val decodeOpts = BitmapFactory.Options().apply {
            inSampleSize = sample
            inPreferredConfig = Bitmap.Config.RGB_565
        }
        val decoded = BitmapFactory.decodeByteArray(rawImageBytes, 0, rawImageBytes.size, decodeOpts)
            ?: return null
        val longSide = max(decoded.width, decoded.height)
        val scaled = if (longSide > PREVIEW_MAX_LONG_SIDE_PX) {
            val ratio = PREVIEW_MAX_LONG_SIDE_PX.toFloat() / longSide.toFloat()
            val targetW = max(1, (decoded.width * ratio).roundToInt())
            val targetH = max(1, (decoded.height * ratio).roundToInt())
            Bitmap.createScaledBitmap(decoded, targetW, targetH, true).also {
                if (it !== decoded) decoded.recycle()
            }
        } else {
            decoded
        }
        return try {
            ByteArrayOutputStream().use { out ->
                if (!scaled.compress(Bitmap.CompressFormat.JPEG, PREVIEW_JPEG_QUALITY, out)) {
                    null
                } else {
                    out.toByteArray().takeIf { it.isNotEmpty() }
                }
            }
        } finally {
            scaled.recycle()
        }
    }

    private fun readSnapshotInfo(file: File, timestampMs: Long, reason: String): SnapshotInfo {
        val manifest = Os4DesktopLayoutBackup.readManifestFromZip(file)
        val fileCount = manifest?.optJSONArray("files")?.length() ?: 0
        val hasPreview = manifest?.optBoolean("has_preview", false) ?: false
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
            hasPreview = hasPreview,
        )
    }

    private fun currentModuleVersionCode(context: Context): Long {
        return runCatching {
            val info = context.packageManager.getPackageInfo(context.packageName, 0)
            info.longVersionCode
        }.getOrDefault(0L)
    }
}
