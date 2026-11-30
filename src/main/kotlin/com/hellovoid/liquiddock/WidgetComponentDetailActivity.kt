package com.hellovoid.liquiddock

import android.content.Context
import android.content.SharedPreferences
import android.os.Bundle
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.preference.PreferenceManager
import java.util.HashSet
import java.util.Locale
import top.yukonga.miuix.kmp.basic.SmallTitle
import top.yukonga.miuix.kmp.basic.Text

class WidgetComponentDetailActivity : SettingsActivity() {
    companion object {
        const val EXTRA_WIDGET_KEY = "widget_key"
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val widgetKey = intent.getStringExtra(EXTRA_WIDGET_KEY)
        if (widgetKey.isNullOrEmpty()) {
            finish()
            return
        }
        setContent {
            val uiPrefs = remember { getSharedPreferences(SETTINGS_UI_PREFS, Context.MODE_PRIVATE) }
            val availability = remember { SettingsAvailability.detect(this@WidgetComponentDetailActivity) }
            val palette = rememberSettingsUiPalette(uiPrefs).value
            val controller = rememberSettingsUiThemeController(palette)
            SettingsUiColorTheme(controller = controller, palette = palette) {
                CompositionLocalProvider(LocalSettingsAvailability provides availability) {
                    WidgetComponentDetailScreen(this, widgetKey)
                }
            }
        }
    }
}

@Composable
private fun WidgetComponentDetailScreen(
    activity: WidgetComponentDetailActivity,
    widgetKey: String,
) {
    val prefs = remember(activity) { PreferenceManager.getDefaultSharedPreferences(activity) }
    val uiPrefs = remember(activity) {
        activity.getSharedPreferences(SETTINGS_UI_PREFS, Context.MODE_PRIVATE)
    }
    val glassEnabled = uiPrefs.getBoolean(SETTINGS_UI_GLASS_ENABLED, true)
    val catalogPrefs = remember(activity) {
        activity.getSharedPreferences(WidgetComponentStore.CATALOG_PREFS, Context.MODE_PRIVATE)
    }
    var catalogRevision by remember { mutableIntStateOf(0) }
    var selected by remember {
        mutableStateOf(
            prefs.getStringSet(WidgetComponentStore.SELECTION_KEY, emptySet())?.toSet().orEmpty()
        )
    }
    var whitened by remember {
        mutableStateOf(
            prefs.getStringSet(WidgetComponentStore.WHITE_SELECTION_KEY, emptySet())?.toSet().orEmpty()
        )
    }
    var whiteMode by rememberSaveable { mutableStateOf(false) }
    var showAllMaml by rememberSaveable { mutableStateOf(false) }
    var showAdvancedRemote by rememberSaveable { mutableStateOf(false) }
    var selectedType by rememberSaveable { mutableStateOf<String?>(null) }

    DisposableEffect(catalogPrefs) {
        val listener = SharedPreferences.OnSharedPreferenceChangeListener { _, key ->
            if (key == WidgetComponentStore.CATALOG_KEY) catalogRevision++
        }
        catalogPrefs.registerOnSharedPreferenceChangeListener(listener)
        onDispose { catalogPrefs.unregisterOnSharedPreferenceChangeListener(listener) }
    }

    val components = remember(catalogRevision, widgetKey) {
        loadWidgetCatalog(catalogPrefs).filter { widgetGroupKey(it) == widgetKey }
    }
    val first = components.firstOrNull()
    val owner = first?.displayOwner() ?: "小组件组件"
    val isMaml = first?.isMaml() == true
    val isOs4Maml = LocalSettingsAvailability.current.isOs4Launcher() &&
        isMaml && first?.owner?.startsWith("os4:") == true
    val supportsWhiteMode = !isMaml || isOs4Maml
    val activeWhiteMode = whiteMode && supportsWhiteMode
    val categoryVisible = when {
        activeWhiteMode -> components.filter { WidgetComponentWhiteningPolicy.supports(it) }
        isMaml && !showAllMaml -> components.filter { it.componentType != WidgetComponentStore.TYPE_INTERNAL }
        !isMaml && !showAdvancedRemote -> components.filter {
            it.componentType == WidgetComponentStore.TYPE_BACKGROUND ||
                    it.componentType == WidgetComponentStore.TYPE_IMAGE
        }
        else -> components
    }
    val typeGroups = categoryVisible.groupBy { it.componentType }
    val likelyBackgrounds = WidgetComponentRanking.sorted(
        categoryVisible.filter { WidgetComponentRanking.isLikelyBackground(it) }
    )
    val currentTypeComponents = selectedType?.let { type ->
        WidgetComponentRanking.sorted(categoryVisible.filter { it.componentType == type })
    }.orEmpty()

    BackHandler(enabled = selectedType != null) { selectedType = null }

    ModernSettingsScaffold(
        title = if (selectedType == null) owner else "$owner · ${componentTypeTitle(selectedType!!)}",
        glassEnabled = glassEnabled,
        showBack = true,
        backLabel = "返回",
        onBack = {
            if (selectedType != null) selectedType = null else activity.finish()
        },
        actions = {
            ModernTopActionButton(
                text = "重启桌面",
                onClick = { activity.restartLauncher() },
            )
        },
    ) { padding ->
        if (selectedType == null) {
            WidgetComponentTypePage(
                padding = padding,
                owner = owner,
                isMaml = isMaml,
                hideWhitening = !supportsWhiteMode,
                components = components,
                typeGroups = typeGroups,
                likelyBackgrounds = likelyBackgrounds,
                selected = if (activeWhiteMode) whitened else selected,
                whiteMode = activeWhiteMode,
                onWhiteModeChanged = { if (supportsWhiteMode) whiteMode = it; selectedType = null },
                showAllMaml = showAllMaml,
                onShowAllMaml = { showAllMaml = it },
                showAdvancedRemote = showAdvancedRemote,
                onShowAdvancedRemote = { showAdvancedRemote = it },
                onOpenType = { selectedType = it },
            )
        } else {
            WidgetExactNodePage(
                padding = padding,
                type = selectedType!!,
                components = currentTypeComponents,
                selected = if (activeWhiteMode) whitened else selected,
                whiteMode = activeWhiteMode,
                onSelectionChanged = { descriptor, checked ->
                    val key = descriptor.selectorKey()
                    val changed = (if (activeWhiteMode) whitened else selected).toMutableSet()
                    val other = (if (activeWhiteMode) selected else whitened).toMutableSet()
                    if (checked) {
                        changed.add(key)
                        // An image node may have different selector actions for hiding
                        // and whitening; clear the opposing action on the same exact node.
                        other.removeAll { encoded ->
                            WidgetComponentWhiteningPolicy.sameNode(
                                WidgetComponentStore.parseSelector(encoded), descriptor,
                            )
                        }
                    } else {
                        changed.remove(key)
                    }
                    if (activeWhiteMode) {
                        whitened = changed.toSet()
                        selected = other.toSet()
                    } else {
                        selected = changed.toSet()
                        whitened = other.toSet()
                    }
                    prefs.edit()
                        .putStringSet(WidgetComponentStore.SELECTION_KEY, HashSet(selected))
                        .putStringSet(WidgetComponentStore.WHITE_SELECTION_KEY, HashSet(whitened))
                        .apply()
                },
            )
        }
    }
}

@Composable
private fun WidgetComponentTypePage(
    padding: androidx.compose.foundation.layout.PaddingValues,
    owner: String,
    isMaml: Boolean,
    hideWhitening: Boolean,
    components: List<WidgetComponentStore.Descriptor>,
    typeGroups: Map<String, List<WidgetComponentStore.Descriptor>>,
    likelyBackgrounds: List<WidgetComponentStore.Descriptor>,
    selected: Set<String>,
    whiteMode: Boolean,
    onWhiteModeChanged: (Boolean) -> Unit,
    showAllMaml: Boolean,
    onShowAllMaml: (Boolean) -> Unit,
    showAdvancedRemote: Boolean,
    onShowAdvancedRemote: (Boolean) -> Unit,
    onOpenType: (String) -> Unit,
) {
    LazyColumn(modifier = Modifier.fillMaxSize(), contentPadding = padding) {
        if (!hideWhitening) item {
            ModernSurface(
                modifier = Modifier.padding(horizontal = 14.dp, vertical = 6.dp),
                contentPadding = androidx.compose.foundation.layout.PaddingValues(vertical = 4.dp),
            ) {
                SwitchPreference(
                    checked = whiteMode,
                    onCheckedChange = onWhiteModeChanged,
                    title = "切换部件白化页面",
                    summary = if (isMaml) {
                        "选中精确文字或图片部件后重启桌面生效；不会修改小组件背景。"
                    } else {
                        "勾选后进入白化部件选择页面；取消勾选返回隐藏部件选择页面，不会清除已保存的规则"
                    },
                    enabled = !hideWhitening,
                )
            }
        }
        item {
            Text(
                "组件类型 · ${components.size} 个可发现操作",
                fontSize = 13.sp,
                modifier = Modifier.padding(horizontal = 20.dp, vertical = 12.dp),
            )
        }

        if (isMaml && !whiteMode) {
            item {
                ModernSurface(
                    modifier = Modifier.padding(horizontal = 14.dp, vertical = 6.dp),
                    contentPadding = androidx.compose.foundation.layout.PaddingValues(vertical = 4.dp),
                ) {
                    SwitchPreference(
                        checked = showAllMaml,
                        onCheckedChange = onShowAllMaml,
                        title = "显示全部内部元素",
                        summary = "默认不显示 VariableElement 等内部状态",
                    )
                }
            }
        } else if (!whiteMode) {
            item {
                ModernSurface(
                    modifier = Modifier.padding(horizontal = 14.dp, vertical = 6.dp),
                    contentPadding = androidx.compose.foundation.layout.PaddingValues(vertical = 4.dp),
                ) {
                    SwitchPreference(
                        checked = showAdvancedRemote,
                        onCheckedChange = onShowAdvancedRemote,
                        title = "高级整节点隐藏",
                        summary = "显示文本、容器、交互与其他节点；隐藏容器会连同其子内容一起隐藏",
                    )
                }
            }
        }

        if (!whiteMode && likelyBackgrounds.isNotEmpty()) {
            item { SmallTitle("疑似底层背景") }
            item {
                ModernSurface(
                    modifier = Modifier.padding(horizontal = 14.dp, vertical = 6.dp),
                    contentPadding = androidx.compose.foundation.layout.PaddingValues(vertical = 4.dp),
                ) {
                    Column {
                        likelyBackgrounds.forEachIndexed { index, descriptor ->
                            ArrowPreference(
                                title = exactNodeTitle(descriptor),
                                summary = buildString {
                                    append(exactNodeSummary(descriptor))
                                    if (descriptor.selectorKey() in selected) append(" · 已选择")
                                },
                                onClick = { onOpenType(descriptor.componentType) },
                            )
                            if (index != likelyBackgrounds.lastIndex) {
                                ModernListDivider()
                            }
                        }
                    }
                }
            }
        }

        if (components.isEmpty()) {
            item {
                ModernSurface(
                    modifier = Modifier.padding(horizontal = 14.dp, vertical = 6.dp),
                    contentPadding = androidx.compose.foundation.layout.PaddingValues(vertical = 4.dp),
                ) {
                    Column(modifier = Modifier.padding(16.dp)) {
                        Text("该小组件已不在当前载入目录中")
                        Text("返回上一页并重新载入当前小组件。", fontSize = 13.sp)
                    }
                }
            }
        } else if (typeGroups.isEmpty()) {
            item {
                ModernSurface(
                    modifier = Modifier.padding(horizontal = 14.dp, vertical = 6.dp),
                    contentPadding = androidx.compose.foundation.layout.PaddingValues(vertical = 4.dp),
                ) {
                    Column(modifier = Modifier.padding(16.dp)) {
                        Text(if (whiteMode) "没有支持精确白化的文本或图片部件"
                            else "当前没有可安全直接操作的背景或图像层")
                        if (!isMaml) {
                            Text("可开启“高级整节点隐藏”查看文本、容器和其他节点。", fontSize = 13.sp)
                        }
                    }
                }
            }
        } else {
            item { SmallTitle("组件类型") }
            item {
                ModernSurface(
                    modifier = Modifier.padding(horizontal = 14.dp, vertical = 6.dp),
                    contentPadding = androidx.compose.foundation.layout.PaddingValues(vertical = 4.dp),
                ) {
                    Column {
                        val visibleTypes = componentTypeOrder
                            .mapNotNull { type ->
                                val group = WidgetComponentRanking.sorted(typeGroups[type].orEmpty())
                                group.takeIf { it.isNotEmpty() }?.let { type to it }
                            }
                        visibleTypes.forEachIndexed { index, (type, group) ->
                            val selectedCount = group.count { it.selectorKey() in selected }
                            val likelyCount = group.count(WidgetComponentRanking::isLikelyBackground)
                            ArrowPreference(
                                title = componentTypeTitle(type),
                                summary = buildString {
                                    append("${if (whiteMode) "已白化" else "已选择"} $selectedCount / ${group.size}")
                                    if (likelyCount > 0) append(" · 疑似背景 $likelyCount")
                                },
                                onClick = { onOpenType(type) },
                            )
                            if (index != visibleTypes.lastIndex) {
                                ModernListDivider()
                            }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun WidgetExactNodePage(
    padding: androidx.compose.foundation.layout.PaddingValues,
    type: String,
    components: List<WidgetComponentStore.Descriptor>,
    selected: Set<String>,
    whiteMode: Boolean,
    onSelectionChanged: (WidgetComponentStore.Descriptor, Boolean) -> Unit,
) {
    val isMaml = components.firstOrNull()?.isMaml() == true
    val rankedComponents = WidgetComponentRanking.sorted(components)
    LazyColumn(modifier = Modifier.fillMaxSize(), contentPadding = padding) {
        item {
            Text(
                when {
                    whiteMode -> "白化只改变当前精确路径文字或图片的前景色；不改变背景与其他节点。"
                    isMaml -> "MAML 元素按名称或精确渲染路径隐藏；路径或类型变化时不会回退误命中。"
                    type == WidgetComponentStore.TYPE_BACKGROUND ->
                        "仅移除 View.background，不隐藏 View 与子内容。"
                    type == WidgetComponentStore.TYPE_IMAGE ->
                        "仅移除 ImageView 图像 Drawable，不隐藏其他内容。"
                    else ->
                        "高级整节点隐藏：只命中当前精确路径；容器节点会同时隐藏其子内容。"
                },
                fontSize = 13.sp,
                modifier = Modifier.padding(horizontal = 20.dp, vertical = 12.dp),
            )
        }
        rankedComponents.chunked(10).forEach { group ->
            item(key = "node-group:${group.first().selectorKey()}") {
                ModernSurface(
                    modifier = Modifier.padding(horizontal = 14.dp, vertical = 6.dp),
                    contentPadding = androidx.compose.foundation.layout.PaddingValues(vertical = 4.dp),
                ) {
                    Column {
                        group.forEachIndexed { index, descriptor ->
                            val key = descriptor.selectorKey()
                            SwitchPreference(
                                checked = key in selected,
                                onCheckedChange = { checked -> onSelectionChanged(descriptor, checked) },
                                title = if (whiteMode) "白化 · ${descriptor.elementTitle()}"
                                    else exactNodeTitle(descriptor),
                                summary = exactNodeSummary(descriptor),
                            )
                            if (index != group.lastIndex) {
                                ModernListDivider()
                            }
                        }
                    }
                }
            }
        }
    }
}

private val componentTypeOrder = listOf(
    WidgetComponentStore.TYPE_BACKGROUND,
    WidgetComponentStore.TYPE_IMAGE,
    WidgetComponentStore.TYPE_TEXT,
    WidgetComponentStore.TYPE_CONTAINER,
    WidgetComponentStore.TYPE_INTERACTIVE,
    WidgetComponentStore.TYPE_OTHER,
    WidgetComponentStore.TYPE_INTERNAL,
)

private fun componentTypeTitle(type: String): String = when (type) {
    WidgetComponentStore.TYPE_BACKGROUND -> "背景层"
    WidgetComponentStore.TYPE_IMAGE -> "图像层"
    WidgetComponentStore.TYPE_TEXT -> "文本"
    WidgetComponentStore.TYPE_CONTAINER -> "容器"
    WidgetComponentStore.TYPE_INTERACTIVE -> "交互"
    WidgetComponentStore.TYPE_INTERNAL -> "内部状态"
    else -> "其他"
}

private fun WidgetComponentStore.Descriptor.elementTitle(): String {
    if (name.isNotEmpty()) return name
    val type = componentTypeTitle(componentType)
    val ordinal = if (renderOrdinal >= 0) " #$renderOrdinal" else ""
    return "$type$ordinal"
}

private fun exactNodeTitle(descriptor: WidgetComponentStore.Descriptor): String {
    val name = descriptor.elementTitle()
    val actionTitle = when (descriptor.action) {
        WidgetComponentStore.ACTION_CLEAR_BACKGROUND -> "移除背景 · $name"
        WidgetComponentStore.ACTION_CLEAR_IMAGE -> "移除图像 · $name"
        else -> "隐藏节点 · $name"
    }
    return if (WidgetComponentRanking.isLikelyBackground(descriptor)) {
        "疑似背景 · $actionTitle"
    } else {
        actionTitle
    }
}

private fun exactNodeSummary(descriptor: WidgetComponentStore.Descriptor): String {
    val type = descriptor.className.substringAfterLast('.')
    val source = if (descriptor.isRemoteViews()) {
        "$type · 精确路径 ${descriptor.hierarchyPath}"
    } else {
        "MAML · $type · ${descriptor.hierarchyPath}"
    }
    return "$source · ${renderMetadataSummary(descriptor)}"
}

private fun renderMetadataSummary(descriptor: WidgetComponentStore.Descriptor): String {
    val render = if (descriptor.renderOrdinal >= 0) "Render #${descriptor.renderOrdinal}" else "Render —"
    val depth = if (descriptor.depth >= 0) "Depth ${descriptor.depth}" else "Depth —"
    val area = if (descriptor.areaRatio.isNaN()) {
        "Area —"
    } else {
        "Area ${String.format(Locale.ROOT, "%.0f%%", descriptor.areaRatio * 100f)}"
    }
    val z = if (descriptor.effectiveZ.isNaN()) {
        "Z —"
    } else {
        "Z ${String.format(Locale.ROOT, "%.1f", descriptor.effectiveZ)}"
    }
    return "$render · $depth · $area · $z"
}
