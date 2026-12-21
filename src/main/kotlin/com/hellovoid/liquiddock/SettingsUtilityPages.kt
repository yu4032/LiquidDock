package com.hellovoid.liquiddock

import android.content.Context
import android.content.Intent
import android.content.SharedPreferences
import android.net.Uri
import android.widget.Toast
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.produceState
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.layout.ContentScale
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.preference.PreferenceManager
import com.hellovoid.liquiddock.config.ConfigSchema
import com.hellovoid.liquiddock.config.PresetManager
import com.hellovoid.liquiddock.os4.Os4DesktopLayoutBackup
import com.hellovoid.liquiddock.os4.Os4LayoutSnapshotStore
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import top.yukonga.miuix.kmp.basic.BasicComponent
import top.yukonga.miuix.kmp.basic.SmallTitle
import top.yukonga.miuix.kmp.basic.Text
import top.yukonga.miuix.kmp.basic.TextField
import top.yukonga.miuix.kmp.basic.TextFieldDefaults
import top.yukonga.miuix.kmp.theme.MiuixTheme

@Composable
internal fun DataPage(padding: PaddingValues, activity: ComposeSettingsActivity) {
    val prefs = remember(activity) { PreferenceManager.getDefaultSharedPreferences(activity) }
    var confirmDefaultReset by rememberSaveable { mutableStateOf(false) }
    var autoSnapshotEnabled by remember { mutableStateOf(Os4LayoutSnapshotStore.isAutoEnabled(prefs)) }
    var intervalHours by remember { mutableIntStateOf(Os4LayoutSnapshotStore.intervalHours(prefs)) }
    var maxCount by remember { mutableIntStateOf(Os4LayoutSnapshotStore.maxCount(prefs)) }
    var snapshots by remember { mutableStateOf<List<Os4LayoutSnapshotStore.SnapshotInfo>>(emptyList()) }
    var capturing by remember { mutableStateOf(false) }
    var showIntervalDialog by remember { mutableStateOf(false) }
    var intervalInput by remember { mutableStateOf(intervalHours.toString()) }
    var showMaxCountDialog by remember { mutableStateOf(false) }
    var maxCountInput by remember { mutableStateOf(maxCount.toString()) }
    var selectedSnapshot by remember { mutableStateOf<Os4LayoutSnapshotStore.SnapshotInfo?>(null) }

    fun refreshSnapshots() {
        Thread {
            val loaded = Os4LayoutSnapshotStore.listSnapshots(activity)
            activity.runOnUiThread { snapshots = loaded }
        }.start()
    }

    LaunchedEffect(Unit) { refreshSnapshots() }

    val dateFormat = remember { SimpleDateFormat("yyyy-MM-dd HH:mm:ss", Locale.getDefault()) }

    LazyColumn(modifier = Modifier.fillMaxSize(), contentPadding = padding) {
        item { PageHeader("预设", "默认配置、JSON 备份与恢复") }
        item { SmallTitle("预设") }
        item { SettingsCard { ArrowPreference("应用默认配置", summary = "恢复内置默认参数与开关（需确认）", onClick = { confirmDefaultReset = true }) } }
        item { SmallTitle("备份与应用") }
        item {
            SettingsCard {
                ArrowPreference("导出当前参数", summary = "保存为 LiquidDock4 JSON", onClick = activity::launchExport)
                ArrowPreference("导入参数", summary = "校验并恢复参数；完成后自动重启桌面", onClick = activity::launchImport)
            }
        }
        item { SmallTitle("桌面布局") }
        item {
            SettingsCard {
                ArrowPreference(
                    "备份桌面布局",
                    summary = "导出普通桌面与工作台布局数据库，同时记录自定义网格设置（ZIP）",
                    onClick = activity::launchLayoutExport,
                )
                ArrowPreference(
                    "恢复桌面布局",
                    summary = "还原桌面布局数据库并同步恢复自定义网格设置（恢复后请手动重启桌面）",
                    onClick = activity::launchLayoutImport,
                )
            }
        }
        item { SmallTitle("定时布局快照") }
        item {
            SettingsCard {
                SwitchPreference(
                    checked = autoSnapshotEnabled,
                    onCheckedChange = { checked ->
                        autoSnapshotEnabled = checked
                        Os4LayoutSnapshotStore.setAutoEnabled(activity, prefs, checked)
                    },
                    title = "自动定时快照",
                    summary = "定期备份桌面与工作台布局，并在模块更新前自动快照；内容未变化时自动跳过",
                )
                ArrowPreference(
                    "快照周期",
                    summary = "每 $intervalHours 小时（可选预设或自定义小时）",
                    enabled = autoSnapshotEnabled,
                    onClick = {
                        intervalInput = intervalHours.toString()
                        showIntervalDialog = true
                    },
                )
                ArrowPreference(
                    "保留份数",
                    summary = "最多保留 $maxCount 份，超出后自动清理最早快照",
                    enabled = autoSnapshotEnabled,
                    onClick = {
                        maxCountInput = maxCount.toString()
                        showMaxCountDialog = true
                    },
                )
                ArrowPreference(
                    if (capturing) "正在创建快照…" else "立即创建快照",
                    summary = "手动保存当前桌面布局快照到下方列表",
                    enabled = !capturing,
                    onClick = {
                        capturing = true
                        Thread {
                            val result = Os4LayoutSnapshotStore.captureSnapshot(
                                activity,
                                Os4LayoutSnapshotStore.REASON_MANUAL,
                                skipIfUnchanged = false,
                            )
                            val updated = Os4LayoutSnapshotStore.listSnapshots(activity)
                            activity.runOnUiThread {
                                capturing = false
                                snapshots = updated
                                val msg = when (result) {
                                    is Os4LayoutSnapshotStore.CaptureResult.Saved -> "已创建布局快照"
                                    Os4LayoutSnapshotStore.CaptureResult.SkippedUnchanged -> "布局无变化，已跳过"
                                    is Os4LayoutSnapshotStore.CaptureResult.Failed -> "创建快照失败：${result.message}"
                                }
                                Toast.makeText(activity, msg, Toast.LENGTH_SHORT).show()
                            }
                        }.start()
                    },
                )
            }
        }
        item { SmallTitle("已保存的快照 (${snapshots.size}/$maxCount)") }
        item {
            SettingsCard {
                if (snapshots.isEmpty()) {
                    ArrowPreference(
                        "暂无布局快照",
                        summary = "开启自动定时快照或点击上方「立即创建快照」",
                        enabled = false,
                        onClick = {},
                    )
                } else {
                    snapshots.forEach { info ->
                        val title = "${dateFormat.format(Date(info.timestampMs))} · ${Os4LayoutSnapshotStore.reasonLabel(info.reason)}"
                        val summary = "${info.gridSummary} · ${info.fileCount} 个文件 · ${formatSnapshotBytes(info.sizeBytes)}"
                        if (info.hasPreview) {
                            Row(
                                modifier = Modifier
                                    .fillMaxWidth()
                                    .clickable { selectedSnapshot = info }
                                    .padding(horizontal = 16.dp, vertical = 12.dp),
                                verticalAlignment = Alignment.CenterVertically,
                                horizontalArrangement = Arrangement.spacedBy(12.dp),
                            ) {
                                SnapshotThumbnail(
                                    info = info,
                                    contentScale = ContentScale.Crop,
                                    modifier = Modifier
                                        .width(64.dp)
                                        .height(40.dp)
                                        .clip(RoundedCornerShape(8.dp)),
                                )
                                Column(
                                    modifier = Modifier.weight(1f),
                                    verticalArrangement = Arrangement.spacedBy(2.dp),
                                ) {
                                    Text(
                                        title,
                                        fontSize = 15.sp,
                                        fontWeight = FontWeight.Medium,
                                        color = MiuixTheme.colorScheme.onSurface,
                                    )
                                    Text(
                                        summary,
                                        fontSize = 12.sp,
                                        color = MiuixTheme.colorScheme.onSurface.copy(alpha = 0.6f),
                                    )
                                }
                                Text(
                                    "›",
                                    fontSize = 20.sp,
                                    color = MiuixTheme.colorScheme.onSurface.copy(alpha = 0.35f),
                                )
                            }
                        } else {
                            ArrowPreference(
                                title = title,
                                summary = summary,
                                onClick = { selectedSnapshot = info },
                            )
                        }
                    }
                }
            }
        }
    }
    AnimatedSettingsWindowDialog(
        show = showIntervalDialog,
        title = "设置快照周期（小时）",
        onDismissRequest = { showIntervalDialog = false },
    ) {
        val parsed = intervalInput.trim().toIntOrNull()
        val isValid = parsed != null && parsed in Os4LayoutSnapshotStore.MIN_INTERVAL_HOURS..Os4LayoutSnapshotStore.MAX_INTERVAL_HOURS
        val neutralFieldBg = MiuixTheme.colorScheme.onSurface.copy(alpha = 0.06f)
        Column(
            modifier = Modifier.fillMaxWidth(),
            verticalArrangement = Arrangement.spacedBy(12.dp),
        ) {
            Text(
                "选择常用周期或输入自定义小时数（${Os4LayoutSnapshotStore.MIN_INTERVAL_HOURS}–${Os4LayoutSnapshotStore.MAX_INTERVAL_HOURS} 小时）：",
                fontSize = 13.sp,
                color = MiuixTheme.colorScheme.onSurface.copy(alpha = 0.68f),
            )
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(8.dp),
            ) {
                listOf(6, 12, 24, 48).forEach { preset ->
                    DialogPresetChip(
                        label = "${preset}h",
                        selected = parsed == preset,
                        onClick = { intervalInput = preset.toString() },
                        modifier = Modifier.weight(1f),
                    )
                }
            }
            TextField(
                value = intervalInput,
                onValueChange = { intervalInput = it },
                colors = TextFieldDefaults.textFieldColors(backgroundColor = neutralFieldBg),
                singleLine = true,
                modifier = Modifier.fillMaxWidth(),
                keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Number),
            )
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(12.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Button(
                    onClick = { showIntervalDialog = false },
                    modifier = Modifier.weight(1f),
                    minHeight = 42.dp,
                    insideMargin = PaddingValues(horizontal = 20.dp, vertical = 8.dp),
                ) {
                    Text("取消")
                }
                Button(
                    enabled = isValid,
                    onClick = {
                        val next = parsed?.takeIf { it in Os4LayoutSnapshotStore.MIN_INTERVAL_HOURS..Os4LayoutSnapshotStore.MAX_INTERVAL_HOURS }
                        if (next != null) {
                            intervalHours = next
                            Os4LayoutSnapshotStore.setIntervalHours(activity, prefs, next)
                            showIntervalDialog = false
                        }
                    },
                    modifier = Modifier.weight(1f),
                    minHeight = 42.dp,
                    insideMargin = PaddingValues(horizontal = 20.dp, vertical = 8.dp),
                    primary = true,
                ) {
                    Text("确定", color = Color.White, fontWeight = FontWeight.SemiBold)
                }
            }
        }
    }
    AnimatedSettingsWindowDialog(
        show = showMaxCountDialog,
        title = "设置保留份数",
        onDismissRequest = { showMaxCountDialog = false },
    ) {
        val parsed = maxCountInput.trim().toIntOrNull()
        val isValid = parsed != null && parsed in Os4LayoutSnapshotStore.MIN_MAX_COUNT..Os4LayoutSnapshotStore.MAX_MAX_COUNT
        val neutralFieldBg = MiuixTheme.colorScheme.onSurface.copy(alpha = 0.06f)
        Column(
            modifier = Modifier.fillMaxWidth(),
            verticalArrangement = Arrangement.spacedBy(12.dp),
        ) {
            Text(
                "超出数量后会自动清理最早的快照（${Os4LayoutSnapshotStore.MIN_MAX_COUNT}–${Os4LayoutSnapshotStore.MAX_MAX_COUNT} 份）：",
                fontSize = 13.sp,
                color = MiuixTheme.colorScheme.onSurface.copy(alpha = 0.68f),
            )
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(8.dp),
            ) {
                listOf(5, 10, 20).forEach { preset ->
                    DialogPresetChip(
                        label = "$preset 份",
                        selected = parsed == preset,
                        onClick = { maxCountInput = preset.toString() },
                        modifier = Modifier.weight(1f),
                    )
                }
            }
            TextField(
                value = maxCountInput,
                onValueChange = { maxCountInput = it },
                colors = TextFieldDefaults.textFieldColors(backgroundColor = neutralFieldBg),
                singleLine = true,
                modifier = Modifier.fillMaxWidth(),
                keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Number),
            )
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(12.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Button(
                    onClick = { showMaxCountDialog = false },
                    modifier = Modifier.weight(1f),
                    minHeight = 42.dp,
                    insideMargin = PaddingValues(horizontal = 20.dp, vertical = 8.dp),
                ) {
                    Text("取消")
                }
                Button(
                    enabled = isValid,
                    onClick = {
                        val next = parsed?.takeIf { it in Os4LayoutSnapshotStore.MIN_MAX_COUNT..Os4LayoutSnapshotStore.MAX_MAX_COUNT }
                        if (next != null) {
                            maxCount = next
                            Thread {
                                Os4LayoutSnapshotStore.setMaxCount(activity, prefs, next)
                                val updated = Os4LayoutSnapshotStore.listSnapshots(activity)
                                activity.runOnUiThread {
                                    snapshots = updated
                                    showMaxCountDialog = false
                                }
                            }.start()
                        }
                    },
                    modifier = Modifier.weight(1f),
                    minHeight = 42.dp,
                    insideMargin = PaddingValues(horizontal = 20.dp, vertical = 8.dp),
                    primary = true,
                ) {
                    Text("确定", color = Color.White, fontWeight = FontWeight.SemiBold)
                }
            }
        }
    }
    val activeSnapshot = selectedSnapshot
    AnimatedSettingsWindowDialog(
        show = activeSnapshot != null,
        title = "管理布局快照",
        onDismissRequest = { selectedSnapshot = null },
    ) {
        if (activeSnapshot != null) {
            Column(
                modifier = Modifier.fillMaxWidth(),
                verticalArrangement = Arrangement.spacedBy(12.dp),
            ) {
                if (activeSnapshot.hasPreview) {
                    Box(
                        modifier = Modifier
                            .fillMaxWidth()
                            .clip(RoundedCornerShape(12.dp))
                            .background(MiuixTheme.colorScheme.onSurface.copy(alpha = 0.04f)),
                        contentAlignment = Alignment.Center,
                    ) {
                        SnapshotThumbnail(
                            info = activeSnapshot,
                            contentScale = ContentScale.Fit,
                            modifier = Modifier
                                .fillMaxWidth()
                                .heightIn(max = 180.dp)
                                .clip(RoundedCornerShape(12.dp)),
                        )
                    }
                }
                Text(
                    "${dateFormat.format(Date(activeSnapshot.timestampMs))}（${Os4LayoutSnapshotStore.reasonLabel(activeSnapshot.reason)}）\n${activeSnapshot.gridSummary} · ${activeSnapshot.fileCount} 个文件 · ${formatSnapshotBytes(activeSnapshot.sizeBytes)}",
                    fontSize = 13.sp,
                    color = MiuixTheme.colorScheme.onSurface.copy(alpha = 0.68f),
                )
                Column(
                    modifier = Modifier
                        .fillMaxWidth()
                        .clip(RoundedCornerShape(14.dp))
                        .background(MiuixTheme.colorScheme.onSurface.copy(alpha = 0.04f)),
                ) {
                    BasicComponent(
                        title = "恢复此快照",
                        summary = "还原布局数据库与自定义网格设置",
                        onClick = {
                            val target = activeSnapshot
                            selectedSnapshot = null
                            Thread {
                                try {
                                    val summary = Os4DesktopLayoutBackup.importLayoutFromFile(activity, prefs, target.file)
                                    LiquidDockApp.syncToRemote(prefs)
                                    activity.runOnUiThread {
                                        val msg = if (summary.gridRestored) {
                                            "已恢复快照（${summary.fileCount} 个文件）及自定义网格设置，请手动重启桌面生效"
                                        } else {
                                            "已恢复快照（${summary.fileCount} 个文件），请手动重启桌面生效"
                                        }
                                        Toast.makeText(activity, msg, Toast.LENGTH_LONG).show()
                                        activity.recreate()
                                    }
                                } catch (e: Throwable) {
                                    activity.runOnUiThread {
                                        Toast.makeText(activity, "恢复快照失败：${e.message}", Toast.LENGTH_LONG).show()
                                    }
                                }
                            }.start()
                        },
                    )
                    ModernListDivider()
                    BasicComponent(
                        title = "导出为 ZIP",
                        summary = "保存为独立备份文件",
                        onClick = {
                            val target = activeSnapshot
                            selectedSnapshot = null
                            activity.launchSnapshotExport(target.file)
                        },
                    )
                    ModernListDivider()
                    Row(
                        modifier = Modifier
                            .fillMaxWidth()
                            .clickable {
                                val target = activeSnapshot
                                selectedSnapshot = null
                                Thread {
                                    Os4LayoutSnapshotStore.deleteSnapshot(target.file)
                                    val updated = Os4LayoutSnapshotStore.listSnapshots(activity)
                                    activity.runOnUiThread {
                                        snapshots = updated
                                        Toast.makeText(activity, "已删除快照", Toast.LENGTH_SHORT).show()
                                    }
                                }.start()
                            }
                            .padding(horizontal = 16.dp, vertical = 14.dp),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        Text(
                            text = "删除快照",
                            fontSize = 16.sp,
                            fontWeight = FontWeight.Medium,
                            color = Color(0xFFD73333),
                        )
                    }
                }
                Button(
                    onClick = { selectedSnapshot = null },
                    modifier = Modifier.fillMaxWidth(),
                    minHeight = 42.dp,
                ) {
                    Text("取消")
                }
            }
        }
    }
    AnimatedSettingsWindowDialog(
        show = confirmDefaultReset,
        title = "确认恢复默认配置",
        onDismissRequest = { confirmDefaultReset = false },
    ) {
        Column(
            modifier = Modifier.fillMaxWidth(),
            verticalArrangement = Arrangement.spacedBy(14.dp),
        ) {
            Text("将覆盖当前内置配置与开关并重启桌面。该操作不能直接撤销，建议先导出 JSON 备份。")
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(12.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Button(
                    onClick = { confirmDefaultReset = false },
                    modifier = Modifier.weight(1f),
                    minHeight = 42.dp,
                    insideMargin = PaddingValues(horizontal = 20.dp, vertical = 8.dp),
                ) {
                    Text("取消")
                }
                Button(
                    onClick = {
                        confirmDefaultReset = false
                        applyDefaultPreset(activity)
                    },
                    modifier = Modifier.weight(1f),
                    minHeight = 42.dp,
                    insideMargin = PaddingValues(horizontal = 20.dp, vertical = 8.dp),
                    destructive = true,
                ) {
                    Text("恢复默认", color = Color.White, fontWeight = FontWeight.SemiBold)
                }
            }
        }
    }
}

private fun openUrl(context: Context, url: String) {
    context.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(url)))
}

@Composable
internal fun AboutPage(
    padding: PaddingValues,
    activity: ComposeSettingsActivity,
    prefs: SharedPreferences,
) {
    LazyColumn(modifier = Modifier.fillMaxSize(), contentPadding = padding) {
        item { PageHeader("许可", "LiquidDock4 使用的第三方开源项目与许可证") }
        item { SmallTitle("界面与运行框架") }
        item {
            SettingsCard {
                ArrowPreference("Compose Miuix", summary = "MIUIX Compose 界面框架 · Apache-2.0", onClick = { openUrl(activity, "https://github.com/compose-miuix-ui/miuix") })
                ArrowPreference("PrismalAGSL", summary = "设置界面液态玻璃组件 · MIT", onClick = { openUrl(activity, "https://github.com/styropyr0/PrismalAGSL") })
                ArrowPreference("AndroidX / Jetpack", summary = "Activity、Preference、AppCompat · Apache-2.0", onClick = { openUrl(activity, "https://source.android.com/docs/setup/about/licenses") })
                ArrowPreference("LSPosed API", summary = "模块 Hook API · GPL-3.0", onClick = { openUrl(activity, "https://github.com/LSPosed/LSPosed") })
            }
        }
        item { SmallTitle("开源项目") }
        item {
            SettingsCard {
                ArrowPreference("HyperCeiler", summary = "开源模块项目 · GPL-3.0", onClick = { openUrl(activity, "https://github.com/ReChronoRain/HyperCeiler") })
                ArrowPreference("Prismal", summary = "液态玻璃光学模型 · MIT", onClick = { openUrl(activity, "https://github.com/styropyr0/Prismal") })
            }
        }
        item { SmallTitle("许可说明") }
        item {
            SettingsCard {
                ArrowPreference("第三方开源声明", summary = "依赖版本、用途与许可证文本链接", onClick = { openUrl(activity, "https://github.com/yu4032/LiquidDock/blob/main/THIRD_PARTY_NOTICES.md") })
            }
        }
    }
}

@Composable
private fun DialogPresetChip(
    label: String,
    selected: Boolean,
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
) {
    val shape = RoundedCornerShape(10.dp)
    val bgColor = if (selected) {
        MiuixTheme.colorScheme.primary.copy(alpha = 0.14f)
    } else {
        MiuixTheme.colorScheme.onSurface.copy(alpha = 0.06f)
    }
    val textColor = if (selected) {
        MiuixTheme.colorScheme.primary
    } else {
        MiuixTheme.colorScheme.onSurface.copy(alpha = 0.80f)
    }
    Box(
        modifier = modifier
            .height(36.dp)
            .clip(shape)
            .background(bgColor, shape)
            .then(
                if (selected) Modifier.border(1.dp, MiuixTheme.colorScheme.primary, shape)
                else Modifier
            )
            .clickable(onClick = onClick),
        contentAlignment = Alignment.Center,
    ) {
        Text(
            text = label,
            fontSize = 13.sp,
            fontWeight = if (selected) FontWeight.SemiBold else FontWeight.Normal,
            color = textColor,
        )
    }
}

@Composable
private fun SnapshotThumbnail(
    info: Os4LayoutSnapshotStore.SnapshotInfo,
    contentScale: ContentScale,
    modifier: Modifier = Modifier,
) {
    val bitmap by produceState<ImageBitmap?>(
        initialValue = null,
        key1 = info.file.absolutePath,
        key2 = info.sizeBytes,
    ) {
        value = withContext(Dispatchers.IO) {
            Os4LayoutSnapshotStore.loadSnapshotPreview(info.file)?.asImageBitmap()
        }
    }
    val image = bitmap
    if (image != null) {
        Image(
            bitmap = image,
            contentDescription = null,
            contentScale = contentScale,
            modifier = modifier,
        )
    } else {
        Box(
            modifier = modifier.background(MiuixTheme.colorScheme.onSurface.copy(alpha = 0.08f)),
        )
    }
}

private fun formatSnapshotBytes(bytes: Long): String = when {
    bytes >= 1024L * 1024L -> String.format(Locale.getDefault(), "%.2f MB", bytes / (1024.0 * 1024.0))
    bytes >= 1024L -> String.format(Locale.getDefault(), "%.1f KB", bytes / 1024.0)
    else -> "$bytes B"
}

private fun applyDefaultPreset(activity: ComposeSettingsActivity) {
    val prefs = PreferenceManager.getDefaultSharedPreferences(activity)
    PresetManager.applyDefault(prefs.edit())
    Toast.makeText(activity, "默认配置已应用", Toast.LENGTH_LONG).show()
    activity.restartLauncher()
    // Destroy remembered page/slider state after applying a new full preset.
    activity.recreate()
}
