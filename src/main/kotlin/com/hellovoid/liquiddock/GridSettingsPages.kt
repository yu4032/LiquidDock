package com.hellovoid.liquiddock

import android.content.SharedPreferences
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.setValue
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.hellovoid.liquiddock.config.ConfigSchema
import kotlin.math.roundToInt
import top.yukonga.miuix.kmp.basic.Text
import top.yukonga.miuix.kmp.basic.SmallTitle

// Grid basics uses the shared semantic Cell layout. The original widget 4×2
// preflight, in-flight cancellation and stale reply protection stay in this page.
@Composable
internal fun GridPage(
    padding: PaddingValues,
    prefs: SharedPreferences,
    masterEnabled: Boolean,
    open: (Page) -> Unit,
) {
    val customGridRevision = LocalSettingsPreferenceRevisions.current[ConfigSchema.Grid.ENABLED.name()] ?: 0
    var customGrid by remember(customGridRevision) {
        mutableStateOf(
            prefs.getBoolean(
                ConfigSchema.Grid.ENABLED.name(),
                ConfigSchema.Grid.ENABLED.uiDefault(),
            ),
        )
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
                stringResource(R.string.page_grid),
                "设置桌面网格与不同屏幕方向下的布局。",
            )
        }
        item {
            SettingsCard {
                BooleanSetting(
                    prefs,
                    ConfigSchema.Grid.ENABLED,
                    "自由主界面网格",
                    "允许 2×2 到 10×10 的自定义工作区行列布局（横竖屏自动交换）；重启桌面生效",
                    masterEnabled,
                ) { customGrid = it }
            }
        }
        gridEntries.forEach { entry ->
            item {
                ModernFeatureCard(
                    title = stringResource(entry.titleRes),
                    summary = entry.summary,
                    onClick = { open(entry.page) },
                    modifier = Modifier.padding(horizontal = 14.dp),
                )
            }
        }
        if (!customGrid) {
            item {
                ModernSurface(modifier = Modifier.padding(horizontal = 14.dp)) {
                    Text(
                        "开启自由主界面网格后应用下方布局参数。",
                        fontSize = 12.sp,
                    )
                }
            }
        }
    }
}

@Composable
internal fun IconSizePage(
    padding: PaddingValues,
    prefs: SharedPreferences,
    masterEnabled: Boolean,
    searchFocus: SettingsFocusRequest? = null,
) {
    val enabledRevision = LocalSettingsPreferenceRevisions.current[ConfigSchema.Grid.ICON_SIZE_ENABLED.name()] ?: 0
    var iconSizeEnabled by remember(enabledRevision) {
        mutableStateOf(
            prefs.getBoolean(
                ConfigSchema.Grid.ICON_SIZE_ENABLED.name(),
                ConfigSchema.Grid.ICON_SIZE_ENABLED.uiDefault(),
            ),
        )
    }
    DenseSettingsList(
        padding,
        stringResource(R.string.page_icon_size),
        "统一调节工作区与所有应用页图标大小，独立调节普通/工作台 Dock 及各类型大文件夹图标大小；重启桌面后生效。",
        focusItemIndex = searchFocus?.let { customDenseFocusIndex(Page.IconSize, it.key) },
        focusSequence = searchFocus?.sequence,
    ) {
        item(key = "icon-size-master-heading") { SmallTitle("总开关") }
        item(key = "icon-size-enabled") {
            SettingsCard {
                BooleanSetting(
                    prefs,
                    ConfigSchema.Grid.ICON_SIZE_ENABLED,
                    "自定义图标大小",
                    "开启后按下方分类生效；关闭则恢复系统默认尺寸；重启桌面后生效",
                    masterEnabled,
                ) { iconSizeEnabled = it }
            }
        }
        item(key = "icon-size-workspace-dock-heading") { SmallTitle("工作区与 Dock") }
        item(key = "icon-size-workspace") {
            SettingsCard {
                IntSetting(prefs, launcher450IconSizeSpec, masterEnabled && iconSizeEnabled)
            }
        }
        item(key = "icon-size-normal-dock") {
            SettingsCard {
                IntSetting(prefs, dockIconSizeSpec, masterEnabled && iconSizeEnabled)
            }
        }
        item(key = "icon-size-ws-dock") {
            SettingsCard {
                IntSetting(prefs, wsDockIconSizeSpec, masterEnabled && iconSizeEnabled)
            }
        }
        item(key = "icon-size-folder-heading") { SmallTitle("大文件夹图标（分类型）") }
        items(folderIconSizeSpecs, key = { it.key }) { spec ->
            SettingsCard {
                IntSetting(prefs, spec, masterEnabled && iconSizeEnabled)
            }
        }
    }
}

@Composable
internal fun GridBasicsPage(
    padding: PaddingValues,
    prefs: SharedPreferences,
    masterEnabled: Boolean,
    searchFocus: SettingsFocusRequest? = null,
) {
    val context = LocalContext.current
    var gridCheckPending by remember { mutableStateOf(false) }
    var gridWarning by remember { mutableStateOf<String?>(null) }
    // Cancel an in-flight request when the user leaves the page: late Launcher
    // replies must never write a grid value behind the user's back.
    val gridCheck = remember { arrayOfNulls<GridWidget4x2PreflightClient.Request>(1) }
    DisposableEffect(prefs) {
        onDispose {
            gridCheck[0]?.cancel()
            gridCheck[0] = null
        }
    }
    val customGridRevision = LocalSettingsPreferenceRevisions.current[ConfigSchema.Grid.ENABLED.name()] ?: 0
    var customGrid by remember(customGridRevision) {
        mutableStateOf(
            prefs.getBoolean(
                ConfigSchema.Grid.ENABLED.name(),
                ConfigSchema.Grid.ENABLED.uiDefault(),
            ),
        )
    }
    var folderGridEnabled by remember {
        mutableStateOf(
            prefs.getBoolean(
                ConfigSchema.Grid.FOLDER_GRID_ENABLED.name(),
                ConfigSchema.Grid.FOLDER_GRID_ENABLED.uiDefault(),
            ),
        )
    }
    var bigFolderEnabled by remember {
        mutableStateOf(
            prefs.getBoolean(
                ConfigSchema.Grid.BIG_FOLDER_ENABLED.name(),
                ConfigSchema.Grid.BIG_FOLDER_ENABLED.uiDefault(),
            ),
        )
    }
    var bigFolderAlignIconEnabled by remember {
        mutableStateOf(
            prefs.getBoolean(
                ConfigSchema.Grid.BIG_FOLDER_ALIGN_ICON_ENABLED.name(),
                ConfigSchema.Grid.BIG_FOLDER_ALIGN_ICON_ENABLED.uiDefault(),
            ),
        )
    }
    DenseSettingsList(
        padding,
        stringResource(R.string.page_grid_basics),
        "调整大文件夹、小组件尺寸、工作区网格与文件夹展开行列。",
        focusItemIndex = searchFocus?.let { customDenseFocusIndex(Page.GridBasics, it.key) },
        focusSequence = searchFocus?.sequence,
    ) {
        item(key = "grid-big-folder-heading") { SmallTitle("大文件夹") }
        item(key = "grid-big-folder-enabled") {
            SettingsCard {
                BooleanSetting(
                    prefs,
                    ConfigSchema.Grid.BIG_FOLDER_ENABLED,
                    "启用桌面大文件夹",
                    "解锁平板桌面文件夹角标拖拽与 2×2 / 4×2 大文件夹样式；重启桌面后生效",
                    masterEnabled,
                ) { bigFolderEnabled = it }
            }
        }
        item(key = "grid-big-folder-align-icon-enabled") {
            SettingsCard {
                BooleanSetting(
                    prefs,
                    ConfigSchema.Grid.BIG_FOLDER_ALIGN_ICON_ENABLED,
                    "大文件夹对齐图标尺寸",
                    "将 2×2 / 4×2 大文件夹收缩对齐到图标外缘，下方留出标题空间；启用桌面大文件夹后可用，重启桌面生效",
                    masterEnabled && bigFolderEnabled,
                ) { bigFolderAlignIconEnabled = it }
            }
        }
        item(key = "grid-big-folder-title-enabled") {
            SettingsCard {
                BooleanSetting(
                    prefs,
                    ConfigSchema.Grid.BIG_FOLDER_TITLE_ENABLED,
                    "显示大文件夹标题",
                    "在桌面大文件夹下方显示名称。开启“大文件夹对齐图标尺寸”后可用，重启桌面生效。",
                    masterEnabled && bigFolderEnabled && bigFolderAlignIconEnabled,
                )
            }
        }
        item(key = "grid-folder-swipe-page-enabled") {
            SettingsCard {
                BooleanSetting(
                    prefs,
                    ConfigSchema.Grid.FOLDER_SWIPE_PAGE_ENABLED,
                    "大文件夹滑动翻页",
                    "在 2×2 及以上的多页大文件夹上左右滑动翻页，单页文件夹不受影响；重启桌面生效",
                    masterEnabled,
                )
            }
        }
        item(key = "grid-folder-preview-inset") {
            SettingsCard {
                IntSetting(
                    prefs,
                    os4FolderPreviewInsetSpec,
                    masterEnabled,
                )
            }
        }
        item(key = "grid-widget-resize-heading") { SmallTitle("小组件尺寸") }
        item(key = "grid-widget-1x1-to-2x2-enabled") {
            SettingsCard {
                BooleanSetting(
                    prefs,
                    ConfigSchema.Grid.WIDGET_1X1_TO_2X2_ENABLED,
                    "小组件放大",
                    "解锁小组件尺寸限制，长按小组件通过弹出菜单切换 1×1 ↔ 2×2、2×1 ↔ 4×2 与 2×2 ↔ 4×4（仅不支持原生缩放的 2×2）；重启桌面后生效",
                    masterEnabled,
                )
            }
        }
        item(key = "grid-widget-prevent-stretch-enabled") {
            SettingsCard {
                BooleanSetting(
                    prefs,
                    ConfigSchema.Grid.PREVENT_WIDGET_STRETCH,
                    "防止小组件拉伸",
                    "开启后保持小组件宽高比例；关闭时沿用桌面默认行为；重启桌面后生效",
                    masterEnabled,
                )
            }
        }
        item(key = "grid-dimensions-heading") { SmallTitle("自由主界面网格") }
        item(key = "grid-dimensions-enabled") {
            SettingsCard {
                BooleanSetting(
                    prefs,
                    ConfigSchema.Grid.ENABLED,
                    "自由主界面网格",
                    "控制自定义行列数是否参与布局；重启桌面后生效",
                    masterEnabled,
                ) { customGrid = it }
            }
        }
        items(gridDimensionSpecs, key = { it.key }) { spec ->
            SettingsCard {
                IntSetting(
                    prefs,
                    spec,
                    masterEnabled && customGrid && !gridCheckPending,
                    steps = DiscreteSliderSteps.forIntegerRange(spec.min, spec.max(context)),
                    // Safe grid stops persist as their label changes. A transition
                    // below 4 must still wait for Launcher widget preflight on release.
                    previewWriteAllowed = { proposed ->
                        !GridWidget4x2PreflightPolicy.needsCheck(
                            prefs.getInt(spec.key, spec.default), proposed.roundToInt(),
                        )
                    },
                    beforeSave = { proposed, commit ->
                        val current = prefs.getInt(spec.key, spec.default)
                        val target = proposed.roundToInt()
                        if (!GridWidget4x2PreflightPolicy.needsCheck(current, target)) {
                            commit()
                        } else if (!gridCheckPending) {
                            gridCheckPending = true
                            val token = prefs.getString(
                                WidgetComponentStore.DISCOVERY_TOKEN_KEY, "",
                            ).orEmpty()
                            gridCheck[0] = GridWidget4x2PreflightClient.start(
                                context, token,
                            ) { status ->
                                gridCheckPending = false
                                gridCheck[0] = null
                                when (status) {
                                    GridWidget4x2PreflightClient.CLEAR -> {
                                        // A concurrent config change invalidates this check.
                                        if (prefs.getInt(spec.key, spec.default) == current &&
                                            prefs.getBoolean(
                                                ConfigSchema.Core.ENABLED.name(),
                                                ConfigSchema.Core.ENABLED.uiDefault(),
                                            ) && prefs.getBoolean(
                                                ConfigSchema.Grid.ENABLED.name(),
                                                ConfigSchema.Grid.ENABLED.uiDefault(),
                                            )
                                        ) {
                                            commit()
                                        }
                                    }
                                    GridWidget4x2PreflightClient.BLOCKED ->
                                        gridWarning = "检测到桌面存在 4×2 小组件。行数或列数不能降低到 4 以下，请先调整或移除对应小组件。本次修改未保存。"
                                    else ->
                                        gridWarning = "无法确认桌面是否存在 4×2 小组件。请保持桌面进程运行，确认 LSPosed 服务可用后重试。本次修改未保存。"
                                }
                            }
                        }
                    },
                )
            }
        }
        if (gridCheckPending) {
            item(key = "grid-preflight") {
                SettingsCard {
                    Text(
                        "正在检查桌面 4×2 小组件，确认安全前不会保存行列数……",
                        modifier = Modifier.padding(horizontal = 18.dp, vertical = 10.dp),
                        fontSize = 13.sp,
                    )
                }
            }
        }
        item(key = "folder-grid-heading") { SmallTitle("文件夹展开网格") }
        item(key = "folder-grid-enabled") {
            SettingsCard {
                BooleanSetting(
                    prefs,
                    ConfigSchema.Grid.FOLDER_GRID_ENABLED,
                    "自定义文件夹展开行列",
                    "修复文件夹打开后仅显示 2 行的限制，自定义展开列数与最大行数；重启桌面后生效",
                    masterEnabled,
                ) { folderGridEnabled = it }
            }
        }
        items(folderGridDimensionSpecs, key = { it.key }) { spec ->
            SettingsCard {
                IntSetting(
                    prefs,
                    spec,
                    masterEnabled && folderGridEnabled,
                    steps = DiscreteSliderSteps.forIntegerRange(spec.min, spec.max(context)),
                )
            }
        }
    }
    AnimatedSettingsWindowDialog(
        show = gridWarning != null,
        title = "网格尺寸无法修改",
        onDismissRequest = { gridWarning = null },
    ) {
        Column(
            modifier = Modifier.fillMaxWidth(),
            verticalArrangement = Arrangement.spacedBy(18.dp),
        ) {
            Text(gridWarning.orEmpty(), fontSize = 15.sp)
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.Center,
            ) {
                Button(
                    onClick = { gridWarning = null },
                    minWidth = 140.dp,
                    minHeight = 42.dp,
                    insideMargin = PaddingValues(horizontal = 26.dp, vertical = 8.dp),
                    primary = true,
                ) {
                    Text(
                        "知道了",
                        color = androidx.compose.ui.graphics.Color.White,
                        fontWeight = androidx.compose.ui.text.font.FontWeight.SemiBold,
                    )
                }
            }
        }
    }
}
