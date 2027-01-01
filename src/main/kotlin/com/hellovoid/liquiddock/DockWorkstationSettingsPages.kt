package com.hellovoid.liquiddock

import android.content.Intent
import android.content.SharedPreferences
import android.content.pm.ApplicationInfo
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.drawable.Drawable
import android.widget.Toast
import androidx.compose.foundation.Image
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.setValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.hellovoid.liquiddock.config.ConfigSchema
import kotlin.math.roundToInt
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import top.yukonga.miuix.kmp.basic.BasicComponent
import top.yukonga.miuix.kmp.basic.Slider
import top.yukonga.miuix.kmp.basic.Switch
import top.yukonga.miuix.kmp.basic.Text
import top.yukonga.miuix.kmp.basic.TextField
import top.yukonga.miuix.kmp.theme.MiuixTheme

// Dock, Divider, Workstation and Recents settings leaf pages only.
// Navigation, scoped restarts and Prismal controls remain owned by the existing UI shell.
@Composable
internal fun DockPage(
    padding: PaddingValues,
    prefs: SharedPreferences,
    masterEnabled: Boolean,
    open: (Page) -> Unit,
) {
    var dockEnabled by remember {
        mutableStateOf(
            prefs.getBoolean(
                ConfigSchema.Dock.ENABLED.name(),
                ConfigSchema.Dock.ENABLED.uiDefault(),
            ),
        )
    }
    var hideRecentTasks by remember {
        mutableStateOf(
            prefs.getBoolean(
                ConfigSchema.Dock.HIDE_RECENT_TASKS.name(),
                ConfigSchema.Dock.HIDE_RECENT_TASKS.uiDefault(),
            ),
        )
    }
    val blacklistCount = remember(prefs.getString(ConfigSchema.Dock.RECENT_TASK_BLACKLIST.name(), "")) {
        parseRecentBlacklist(prefs).size
    }
    LazyColumn(
        modifier = Modifier.fillMaxSize(),
        contentPadding = PaddingValues(
            top = padding.calculateTopPadding() + 8.dp,
            bottom = padding.calculateBottomPadding() + 28.dp,
        ),
        verticalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        item {
            PageHeader(
                stringResource(R.string.page_dock),
                "调整 Dock 行为、尺寸、位置与外观。",
            )
        }
        item {
            SettingsCard {
                BooleanSetting(
                    prefs,
                    ConfigSchema.Dock.ENABLED,
                    stringResource(R.string.dock_customization),
                    stringResource(R.string.dock_customization_summary),
                    masterEnabled,
                ) { dockEnabled = it }
            }
        }
        item {
            SettingsCard {
                BooleanSetting(
                    prefs, ConfigSchema.Dock.HIDE_MIRROR_SHORTCUT,
                    "隐藏手机互联图标",
                    "仅限制 Dock 的设备互联入口；重启桌面生效",
                    masterEnabled,
                )
            }
        }
        item {
            SettingsCard {
                BooleanSetting(
                    prefs, ConfigSchema.Dock.DISABLE_IN_APP_GESTURE,
                    "应用内上滑不呼出 Dock",
                    "应用内底部上滑直接进入多任务/返回桌面，不再先呼出悬浮 Dock；实时生效",
                    masterEnabled,
                )
            }
        }
        item {
            SettingsCard {
                BooleanSetting(
                    prefs, ConfigSchema.Dock.HIDE_RECENT_TASKS,
                    "隐藏所有最近任务图标",
                    "隐藏 Dock 右侧的最近使用应用图标（同时自动隐藏分隔线）；重启桌面生效",
                    masterEnabled,
                ) { hideRecentTasks = it }
            }
        }
        item {
            ModernFeatureCard(
                title = stringResource(R.string.page_dock_recent_blacklist),
                summary = when {
                    hideRecentTasks -> "已开启隐藏全部最近任务图标，黑名单暂不单独生效"
                    blacklistCount > 0 -> "已屏蔽 $blacklistCount 个应用，黑名单内应用不会显示在dock最近任务图标里"
                    else -> "黑名单内应用不会显示在dock最近任务图标里"
                },
                onClick = { open(Page.DockRecentBlacklist) },
                modifier = Modifier.padding(horizontal = 14.dp),
                page = Page.DockRecentBlacklist,
            )
        }
        dockEntries.forEach { entry ->
            item {
                ModernFeatureCard(
                    title = stringResource(entry.titleRes),
                    summary = entry.summary,
                    onClick = { open(entry.page) },
                    modifier = Modifier.padding(horizontal = 14.dp),
                    page = entry.page,
                )
            }
        }
        if (!dockEnabled) {
            item {
                ModernSurface(modifier = Modifier.padding(horizontal = 14.dp)) {
                    Text("开启 Dock 自定义后应用下方设置。", fontSize = 12.sp)
                }
            }
        }
    }
}

@Composable
internal fun DividerPage(padding: PaddingValues, prefs: SharedPreferences,
                         masterEnabled: Boolean, searchFocus: SettingsFocusRequest? = null) {
    val legacyDefault = remember { hasLegacyDividerConfig(prefs) }
    var enabled by remember { mutableStateOf(prefs.getBoolean(ConfigSchema.Divider.ENABLED.name(), legacyDefault)) }
    DenseSettingsList(padding, stringResource(R.string.page_divider),
        focusItemIndex = searchFocus?.let { customDenseFocusIndex(Page.Divider, it.key) },
        focusSequence = searchFocus?.sequence) {
        item(key = "divider-enabled") {
            SettingsCard {
                BooleanSetting(prefs, ConfigSchema.Divider.ENABLED, "自定义 Dock 分隔线", "独立于 Dock 几何开关；宽度与偏移固定使用 dp；实时生效", masterEnabled, default = legacyDefault) {
                    enabled = it
                    if (it) ensureDividerDefaults(prefs)
                }
            }
        }
        items(dividerSpecs, key = { it.key }) { spec ->
            SettingsCard {
                IntSetting(prefs, spec, masterEnabled && enabled)
            }
        }
    }
}

@Composable
internal fun WorkstationPage(
    padding: PaddingValues,
    prefs: SharedPreferences,
    masterEnabled: Boolean,
    open: (Page) -> Unit,
) {
    var enabled by remember {
        mutableStateOf(
            prefs.getBoolean(
                ConfigSchema.Workstation.DOCK_CUSTOMIZATION.name(),
                ConfigSchema.Workstation.DOCK_CUSTOMIZATION.uiDefault(),
            ),
        )
    }
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    var multiWindowEnabled by remember { mutableStateOf(false) }
    var stageCount by remember { mutableStateOf(SystemMultiWindowProps.DEFAULT_STAGES) }
    var stageDraft by remember { mutableStateOf<Float?>(null) }
    var multiWindowBusy by remember { mutableStateOf(false) }
    LaunchedEffect(Unit) {
        val (enabledState, countState) = withContext(Dispatchers.IO) {
            SystemMultiWindowProps.isEnabled() to SystemMultiWindowProps.currentStageCount()
        }
        multiWindowEnabled = enabledState
        stageCount = countState
    }
    LazyColumn(
        modifier = Modifier.fillMaxSize(),
        contentPadding = PaddingValues(
            top = padding.calculateTopPadding() + 8.dp,
            bottom = padding.calculateBottomPadding() + 28.dp,
        ),
        verticalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        item {
            PageHeader(
                stringResource(R.string.page_workstation),
                "调整工作台 Dock、所有应用布局与多分屏能力。",
            )
        }
        item {
            SettingsCard {
                SwitchPreference(
                    checked = multiWindowEnabled,
                    onCheckedChange = { target ->
                        if (multiWindowBusy) return@SwitchPreference
                        multiWindowBusy = true
                        scope.launch {
                            val ok = withContext(Dispatchers.IO) {
                                SystemMultiWindowProps.setEnabled(prefs, target, stageCount)
                            }
                            if (ok) {
                                multiWindowEnabled = target
                                Toast.makeText(
                                    context,
                                    if (target) "已写入多分屏属性（上限 $stageCount 个），重启设备后生效"
                                    else "已恢复默认属性，重启设备后生效",
                                    Toast.LENGTH_SHORT,
                                ).show()
                            } else {
                                Toast.makeText(context, "写入系统属性失败，请确认已授予 Root 权限", Toast.LENGTH_SHORT).show()
                            }
                            multiWindowBusy = false
                        }
                    },
                    title = "多分屏",
                    summary = "通过 Root 写入多分屏上限（最多 6 个分屏）与算力等级系统属性；开启、关闭或调整数量后需重启设备生效",
                    enabled = !multiWindowBusy,
                )
            }
        }
        item {
            SettingsCard {
                val displayCount = (stageDraft?.roundToInt() ?: stageCount)
                    .coerceIn(SystemMultiWindowProps.MIN_STAGES, SystemMultiWindowProps.MAX_STAGES)
                Column(modifier = Modifier.fillMaxWidth()) {
                    BasicComponent(
                        title = "最大分屏数量",
                        summary = "控制同屏最多可展开的分屏数（3–6 个）；重启设备后生效",
                        enabled = multiWindowEnabled && !multiWindowBusy,
                        endActions = { Text("$displayCount 个", fontSize = 13.sp) },
                    )
                    Slider(
                        value = stageDraft ?: stageCount.toFloat(),
                        onValueChange = { stageDraft = it },
                        valueRange = SystemMultiWindowProps.MIN_STAGES.toFloat()..SystemMultiWindowProps.MAX_STAGES.toFloat(),
                        steps = SystemMultiWindowProps.MAX_STAGES - SystemMultiWindowProps.MIN_STAGES - 1,
                        enabled = multiWindowEnabled && !multiWindowBusy,
                        onValueChangeFinished = {
                            val next = (stageDraft?.roundToInt() ?: stageCount)
                                .coerceIn(SystemMultiWindowProps.MIN_STAGES, SystemMultiWindowProps.MAX_STAGES)
                            stageDraft = null
                            if (next == stageCount || multiWindowBusy) return@Slider
                            val prev = stageCount
                            stageCount = next
                            multiWindowBusy = true
                            scope.launch {
                                val ok = withContext(Dispatchers.IO) {
                                    SystemMultiWindowProps.updateMaxStages(prefs, next)
                                }
                                if (ok) {
                                    Toast.makeText(context, "已写入最多 $next 个分屏，重启设备后生效", Toast.LENGTH_SHORT).show()
                                } else {
                                    stageCount = prev
                                    Toast.makeText(context, "写入系统属性失败，请确认已授予 Root 权限", Toast.LENGTH_SHORT).show()
                                }
                                multiWindowBusy = false
                            }
                        },
                        modifier = Modifier
                            .fillMaxWidth()
                            .padding(start = 24.dp, end = 24.dp, bottom = 14.dp),
                    )
                }
            }
        }
        item {
            SettingsCard {
                BooleanSetting(
                    prefs,
                    ConfigSchema.Workstation.DOCK_CUSTOMIZATION,
                    stringResource(R.string.workstation_customization),
                    stringResource(R.string.workstation_customization_summary),
                    masterEnabled,
                ) { enabled = it }
            }
        }
        workstationEntries.forEach { entry ->
            item {
                ModernFeatureCard(
                    title = stringResource(entry.titleRes),
                    summary = entry.summary,
                    onClick = { open(entry.page) },
                    modifier = Modifier.padding(horizontal = 14.dp),
                )
            }
        }
        if (!enabled) {
            item {
                ModernSurface(modifier = Modifier.padding(horizontal = 14.dp)) {
                    Text("开启工作台自定义后应用下方设置。", fontSize = 12.sp)
                }
            }
        }
    }
}

private data class RecentBlacklistApp(
    val packageName: String,
    val label: String,
    val isSystem: Boolean,
    val icon: ImageBitmap?,
)

private fun parseRecentBlacklist(prefs: SharedPreferences): Set<String> =
    (prefs.getString(ConfigSchema.Dock.RECENT_TASK_BLACKLIST.name(), "") ?: "")
        .split(',')
        .map { it.trim() }
        .filter { it.isNotEmpty() }
        .toSet()

private fun saveRecentBlacklist(prefs: SharedPreferences, pkgs: Set<String>) {
    prefs.edit()
        .putString(ConfigSchema.Dock.RECENT_TASK_BLACKLIST.name(), pkgs.sorted().joinToString(","))
        .apply()
}

private fun drawableToImageBitmap(drawable: Drawable?, sizePx: Int = 96): ImageBitmap? {
    if (drawable == null) return null
    return runCatching {
        val bmp = Bitmap.createBitmap(sizePx, sizePx, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bmp)
        drawable.setBounds(0, 0, sizePx, sizePx)
        drawable.draw(canvas)
        bmp.asImageBitmap()
    }.getOrNull()
}

@Composable
internal fun DockRecentBlacklistPage(
    padding: PaddingValues,
    prefs: SharedPreferences,
    masterEnabled: Boolean,
) {
    val context = LocalContext.current
    var query by remember { mutableStateOf("") }
    var showSystem by remember { mutableStateOf(false) }
    var blacklisted by remember { mutableStateOf(parseRecentBlacklist(prefs)) }
    var apps by remember { mutableStateOf<List<RecentBlacklistApp>>(emptyList()) }
    var loading by remember { mutableStateOf(true) }

    LaunchedEffect(Unit) {
        val loaded = withContext(Dispatchers.IO) {
            val pm = context.packageManager
            val intent = Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER)
            val resolved = pm.queryIntentActivities(intent, 0)
            val map = LinkedHashMap<String, RecentBlacklistApp>()
            for (ri in resolved) {
                val ai = ri.activityInfo?.applicationInfo ?: continue
                val pkg = ai.packageName ?: continue
                if (map.containsKey(pkg)) continue
                val label = ri.loadLabel(pm).toString().takeIf { it.isNotBlank() } ?: pkg
                val isSys = (ai.flags and ApplicationInfo.FLAG_SYSTEM) != 0 &&
                    (ai.flags and ApplicationInfo.FLAG_UPDATED_SYSTEM_APP) == 0
                val icon = drawableToImageBitmap(runCatching { ri.loadIcon(pm) }.getOrNull())
                map[pkg] = RecentBlacklistApp(pkg, label, isSys, icon)
            }
            for (pkg in parseRecentBlacklist(prefs)) {
                if (!map.containsKey(pkg)) {
                    val ai = runCatching { pm.getApplicationInfo(pkg, 0) }.getOrNull()
                    val label = ai?.let { runCatching { pm.getApplicationLabel(it).toString() }.getOrNull() } ?: pkg
                    val icon = ai?.let { drawableToImageBitmap(runCatching { pm.getApplicationIcon(it) }.getOrNull()) }
                    map[pkg] = RecentBlacklistApp(pkg, label, false, icon)
                }
            }
            map.values.sortedBy { it.label.lowercase() }
        }
        apps = loaded
        loading = false
    }

    val filtered = remember(apps, query, showSystem, blacklisted) {
        val q = query.trim().lowercase()
        apps.filter { app ->
            (showSystem || !app.isSystem || app.packageName in blacklisted) &&
                (q.isEmpty() || app.label.lowercase().contains(q) || app.packageName.lowercase().contains(q))
        }.sortedWith(
            compareByDescending<RecentBlacklistApp> { it.packageName in blacklisted }
                .thenBy { it.label.lowercase() },
        )
    }

    LazyColumn(
        modifier = Modifier.fillMaxSize(),
        contentPadding = PaddingValues(
            top = padding.calculateTopPadding() + 8.dp,
            bottom = padding.calculateBottomPadding() + 28.dp,
        ),
        verticalArrangement = Arrangement.spacedBy(8.dp),
    ) {
        item(key = "header") {
            PageHeader(
                stringResource(R.string.page_dock_recent_blacklist),
                "勾选的应用不会出现在 Dock 右侧最近任务栏中；已屏蔽 ${blacklisted.size} 个应用。",
            )
        }
        item(key = "search") {
            TextField(
                value = query,
                onValueChange = { query = it },
                label = "搜索应用名称或包名",
                singleLine = true,
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(horizontal = 14.dp),
            )
        }
        item(key = "controls") {
            SettingsCard {
                BasicComponent(
                    title = "显示系统应用",
                    summary = "默认仅显示第三方与已更新系统应用",
                    onClick = { showSystem = !showSystem },
                    endActions = {
                        Switch(checked = showSystem, onCheckedChange = { showSystem = it })
                    },
                )
                if (blacklisted.isNotEmpty()) {
                    BasicComponent(
                        title = "清空黑名单",
                        summary = "取消全部 ${blacklisted.size} 个已屏蔽应用",
                        enabled = masterEnabled,
                        onClick = {
                            blacklisted = emptySet()
                            saveRecentBlacklist(prefs, emptySet())
                        },
                    )
                }
            }
        }
        if (loading) {
            item(key = "loading") {
                ModernSurface(modifier = Modifier.padding(horizontal = 14.dp)) {
                    Text("正在加载应用列表…", fontSize = 13.sp)
                }
            }
        } else if (filtered.isEmpty()) {
            item(key = "empty") {
                ModernSurface(modifier = Modifier.padding(horizontal = 14.dp)) {
                    Text("没有匹配的应用", fontSize = 13.sp)
                }
            }
        } else {
            items(filtered, key = { it.packageName }) { app ->
                val checked = app.packageName in blacklisted
                val toggle = {
                    if (masterEnabled) {
                        val next = if (checked) blacklisted - app.packageName else blacklisted + app.packageName
                        blacklisted = next
                        saveRecentBlacklist(prefs, next)
                    }
                }
                SettingsCard {
                    BasicComponent(
                        title = app.label,
                        summary = app.packageName,
                        enabled = masterEnabled,
                        onClick = toggle,
                        startAction = {
                            if (app.icon != null) {
                                Image(
                                    bitmap = app.icon,
                                    contentDescription = app.label,
                                    modifier = Modifier
                                        .size(36.dp)
                                        .clip(RoundedCornerShape(9.dp)),
                                )
                                Spacer(Modifier.width(10.dp))
                            }
                        },
                        endActions = {
                            Switch(
                                checked = checked,
                                onCheckedChange = { toggle() },
                                enabled = masterEnabled,
                            )
                        },
                    )
                }
            }
        }
    }
}
