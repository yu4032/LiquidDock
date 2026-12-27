package com.hellovoid.liquiddock

import android.content.Context
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.platform.LocalContext
import java.io.File
import java.io.RandomAccessFile
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.withContext

/** Latest confirmed native installer result; not a guessed Launcher version. */
internal enum class PrismalSamplingEngineSupport(val description: String) {
    NOT_CHECKED("引擎兼容性：尚未检测。请开启 Prismal 并重启桌面后查看。"),
    UNSUPPORTED("引擎兼容性：未适配，当前引擎的倍率计算路径未通过校验，将保留原生采样策略，不强制全分辨率。"),
    MATCHED_NOT_READY("引擎兼容性：倍率路径已匹配，但渲染 Hook 尚未就绪，请检查模块日志或重启桌面。"),
    SUPPORTED("引擎兼容性：已支持自定义倍率。"),
    PHONE_COMPOSE_ONLY("引擎兼容性：手机原生合成路径已适配；保留原生采集及动画策略。倍率重启桌面生效，动态滑动倍率与图标共享缓存尚未适配。"),
}

internal fun prismalSamplingEngineSupportFromStatus(
    status: Map<String, String>,
    lastBootPid: Int?,
    statusModified: Long,
    minimumModified: Long,
): PrismalSamplingEngineSupport {
    val pid = status["pid"]?.toIntOrNull()?.takeIf { it > 0 }
    if (pid == null || (lastBootPid != null && lastBootPid != pid) ||
        statusModified <= 0 || statusModified < minimumModified) {
        return PrismalSamplingEngineSupport.NOT_CHECKED
    }
    return when (status["prismal_sampling_capability"]) {
        "1" -> PrismalSamplingEngineSupport.UNSUPPORTED
        "2" -> PrismalSamplingEngineSupport.MATCHED_NOT_READY
        "3" -> PrismalSamplingEngineSupport.SUPPORTED
        "4" -> PrismalSamplingEngineSupport.PHONE_COMPOSE_ONLY
        else -> PrismalSamplingEngineSupport.NOT_CHECKED
    }
}

private object PrismalSamplingSupportStore {
    private val dir = File("/sdcard/Android/media/com.hellovoid.liquiddock")
    private val statusFile = File(dir, "hook_status.conf")
    private val bootLog = File(dir, "liquiddock4-boot.log")
    private val bootPid = Regex("""native_init enter pid=(\d+)""")

    // Bound I/O even if the boot log is large; only this settings page polls.
    private fun recentBootPid(): Int? = runCatching {
        RandomAccessFile(bootLog, "r").use { file ->
            val n = minOf(file.length(), 64L * 1024).toInt()
            val buf = ByteArray(n)
            file.seek(file.length() - n)
            file.readFully(buf)
            bootPid.findAll(buf.toString(Charsets.UTF_8)).lastOrNull()
                ?.groupValues?.getOrNull(1)?.toIntOrNull()
        }
    }.getOrNull()

    fun latestPackageUpdate(context: Context): Long = listOf(context.packageName, "com.miui.home")
        .maxOf { name -> runCatching { context.packageManager.getPackageInfo(name, 0).lastUpdateTime }.getOrDefault(0L) }

    fun read(minimumModified: Long): PrismalSamplingEngineSupport = runCatching {
        if (!statusFile.isFile) return PrismalSamplingEngineSupport.NOT_CHECKED
        val status = parseStatusKeyValues(statusFile.readText())
        prismalSamplingEngineSupportFromStatus(status, recentBootPid(), statusFile.lastModified(), minimumModified)
    }.getOrDefault(PrismalSamplingEngineSupport.NOT_CHECKED)
}

@Composable
internal fun rememberPrismalSamplingEngineSupport(enabled: Boolean): PrismalSamplingEngineSupport {
    val context = LocalContext.current.applicationContext
    var support by remember(enabled) { mutableStateOf(PrismalSamplingEngineSupport.NOT_CHECKED) }
    LaunchedEffect(enabled, context) {
        if (!enabled) return@LaunchedEffect
        val minimum = withContext(Dispatchers.IO) { PrismalSamplingSupportStore.latestPackageUpdate(context) }
        while (true) {
            support = withContext(Dispatchers.IO) { PrismalSamplingSupportStore.read(minimum) }
            delay(2000)
        }
    }
    return support
}
