package com.hellovoid.liquiddock

import android.content.Context
import android.content.SharedPreferences
import com.hellovoid.liquiddock.config.ConfigKey
import com.hellovoid.liquiddock.config.ConfigSchema
import com.hellovoid.liquiddock.config.PresetManager

// Declarative settings option and optical catalogs. Rendering and navigation remain
// in ComposeSettingsActivity; changing these specs must preserve persisted keys/defaults.
internal enum class IntSection { General, StrokeBackground, StrokeGeometry }

internal data class IntSpec(
    val config: ConfigKey<Int>,
    val title: String,
    val unit: String = "dp",
    val dependency: String? = null,
    val section: IntSection = IntSection.General,
    val summary: String = optionSummary(config.name()),
    val dynamicMax: ((Context) -> Int)? = null,
    /** 值为 dp×10 整数但 UI 需要按 0.1dp 显示（不改存储契约）。 */
    val displayTenths: Boolean = false,
) {
    val key: String get() = config.name()
    val default: Int get() = config.uiDefault()
    val min: Int get() = requireNotNull(config.minInt())
    fun max(context: Context): Int =
        (dynamicMax?.invoke(context) ?: requireNotNull(config.maxInt())).coerceAtLeast(min)
    val isDecimal: Boolean get() = config.storageMode() == ConfigKey.StorageMode.DP_TENTHS
    val showsTenths: Boolean get() = isDecimal || displayTenths
    fun resetValue(): Float {
        if (!key.startsWith("liquid_")) return default.toFloat()
        val preset = PresetManager.defaultValues()
        val raw = if (isDecimal) preset["${key}_tenths"] else preset[key]
        return if (raw is Number) raw.toFloat() / if (isDecimal) 10f else 1f else if (isDecimal) config.uiDefaultDp() else default.toFloat()
    }
}

internal const val stationarySamplingOverrideTitle = "自定义桌面玻璃静止采样倍率"
internal const val stationarySamplingOverrideSummary = "原取消下采样开关。开启后按下方倍率采样，关闭则沿用系统默认。"
internal val stationarySamplingScaleSpec = IntSpec(
    ConfigSchema.Glass.STATIONARY_SAMPLING_SCALE, "静止下采样倍率", "%",
    summary = "控制玻璃合成目标的采样倍率：100% 全尺寸合成，25% 为原厂常用倍率，不改变原始壁纸纹理分辨率。「图标共享背景优化」开启时，已识别的 1×1 图标不跟随此倍率。新采集时生效；若仍显示旧清晰度，可重启桌面。",
)
internal const val scrollSamplingCapTitle = "滑动桌面时降低背景采样倍率"
internal const val scrollSamplingCapSummary = "仅在桌面水平翻页滑动期间临时限制背景合成倍率上限，使用独立隔离缓存并在停稳后自动清理，不影响静止时的清晰度；若静止倍率已低于上限则自动跳过。"
internal val scrollSamplingScaleSpec = IntSpec(
    ConfigSchema.Glass.SCROLL_MOTION_SAMPLING_SCALE, "滑动采样倍率上限", "%",
    summary = "滑动期间背景合成倍率的上限（默认 50%，对应面积降至 1/4）；仅在静止采样倍率高于此值时生效，实时生效。",
)

internal data class HighlightToggleSpec(
    val compactConfig: ConfigKey<Boolean>,
    val largeConfig: ConfigKey<Boolean>,
    val titleRes: Int,
    val summaryRes: Int,
)

internal fun optionSummary(key: String): String = when (key) {
    "grid_landscape_horizontal_distance" -> "同时调整横屏布局左右两侧的水平距离"
    "grid_landscape_top_distance" -> "相对扣除 Dock 后的可用区域调整横屏顶部距离"
    "grid_landscape_bottom_distance" -> "相对扣除 Dock 后的可用区域调整横屏底部距离"
    "grid_portrait_horizontal_distance" -> "同时调整竖屏布局左右两侧的水平距离"
    "grid_portrait_top_distance" -> "相对扣除 Dock 后的可用区域调整竖屏顶部距离"
    "grid_portrait_bottom_distance" -> "相对扣除 Dock 后的可用区域调整竖屏底部距离"
    "indicator_landscape_y" -> "调整横屏页面指示器的垂直位置"
    "indicator_portrait_y" -> "调整竖屏页面指示器的垂直位置"
    "blur_radius" -> "仅用于原生模糊模式；液态玻璃使用独立模糊参数"
    "height_offset" -> "相对默认高度增减 Dock 背景高度"
    "width_offset" -> "相对默认宽度增减 Dock 背景长度"
    "corner_offset" -> "相对默认值调整外部描边圆角"
    "blur_corner_offset" -> "单独调整内部模糊背景圆角"
    "dock_spacing" -> "增减相邻 Dock 图标之间的距离"
    "dock_bottom_offset" -> "调整 Dock 与屏幕底部的距离"
    "dock_divider_width_dp" -> "调整图标分隔竖线的宽度"
    "dock_divider_height_scale" -> "调整分隔竖线占图标高度的百分比"
    "dock_divider_y_offset" -> "上下偏移分隔竖线，正值下移负值上移"
    "dock_divider_color_r" -> "分隔竖线颜色 · 红"
    "dock_divider_color_g" -> "分隔竖线颜色 · 绿"
    "dock_divider_color_b" -> "分隔竖线颜色 · 蓝"
    "dock_divider_alpha" -> "分隔竖线不透明度"
    "workstation_all_apps_landscape_horizontal_offset" -> "在系统默认位置基础上叠加工作台所有应用横屏图标区水平偏移"
    "workstation_all_apps_landscape_top_spacing" -> "在系统默认位置基础上叠加工作台所有应用横屏图标区顶部偏移"
    "workstation_all_apps_landscape_bottom_spacing" -> "在系统默认位置基础上叠加工作台所有应用横屏图标区底部偏移"
    "workstation_all_apps_portrait_horizontal_offset" -> "在系统默认位置基础上叠加工作台所有应用竖屏图标区水平偏移"
    "workstation_all_apps_portrait_top_spacing" -> "在系统默认位置基础上叠加工作台所有应用竖屏图标区顶部偏移"
    "workstation_all_apps_portrait_bottom_spacing" -> "在系统默认位置基础上叠加工作台所有应用竖屏图标区底部偏移"
    "workstation_all_apps_landscape_indicator_y" -> "工作台所有应用横屏页面指示器的垂直偏移；正值下移，负值上移，不影响普通桌面"
    "workstation_all_apps_portrait_indicator_y" -> "工作台所有应用竖屏页面指示器的垂直偏移；正值下移，负值上移，不影响普通桌面"
    "workstation_dock_height_offset" -> "增加任务栏型 Dock 背景高度（相对原生高度增加 dp，以底部为底线并保持图标垂直居中）；仅任务栏模式生效"
    "workstation_dock_vertical_offset" -> "同时移动工作台 Dock 背景和全部图标（任务栏模式与普通悬浮 Dock 均适用），正值向下、负值向上；横竖屏共用"
    "workstation_dock_icon_landscape_vertical_offset" -> "仅在横屏调整图标垂直偏移，正值向下、负值向上"
    "workstation_dock_icon_top_offset" -> "工作台任务栏模式直接平移整行图标（正值向下、负值向上）；普通工作台模式仍调整图标顶部间距"
    "liquid_blur" -> "控制玻璃背景的模糊程度"
    "liquid_thickness" -> "控制虚拟玻璃厚度对折射效果的影响"
    "liquid_ior" -> "折射率 IOR（155 表示 1.55）；控制边缘透镜弯曲与反射，1.00 关闭透镜折射、1.55 保持默认视觉"
    "liquid_normal_strength" -> "控制表面起伏对折射与光照的影响"
    "liquid_dome" -> "控制玻璃表面的凸起程度"
    "liquid_lens_refraction" -> "边缘透镜折射位移增益；实际强度同时受 IOR 影响，0 关闭透镜位移，其他光学效果仍保留"
    "liquid_chromatic" -> "控制红、绿、蓝通道分离形成的色散强度"
    "liquid_tint_alpha" -> "改变背景色调，通常保留原有纹理"
    "liquid_tint_r" -> "调整染色的红色分量"
    "liquid_tint_g" -> "调整染色的绿色分量"
    "liquid_tint_b" -> "调整染色的蓝色分量"
    "liquid_base_color_r" -> "设置纯色底色的红色分量"
    "liquid_base_color_g" -> "设置纯色底色的绿色分量"
    "liquid_base_color_b" -> "设置纯色底色的蓝色分量"
    "liquid_base_color_alpha" -> "纯色覆盖背景：0 不覆盖，255 完全覆盖"
    "liquid_highlight_width" -> "控制边缘反射与高光带宽度"
    "liquid_depth_effect" -> "控制圆角处折射方向向中心偏转；直边不变，0 为关闭"
    "liquid_brightness" -> "整体输出亮度"
    "liquid_caustics" -> "焦散强度"
    "liquid_prismal_refraction_inset" -> "调整玻璃可见遮罩的内缩；20 为原轮廓，保留抗锯齿"
    "liquid_prismal_displacement_scale" -> "折射与视差位移总倍率"
    "liquid_prismal_height_transition_width" -> "控制玻璃表面从边缘到中心的高度过渡范围"
    "liquid_prismal_smin_smoothing" -> "控制原轮廓的圆角平滑；开启连续圆角后调整表面法线采样范围"
    "liquid_prismal_edge_refraction_falloff" -> "控制边缘折射向内部的衰减；越高越集中在边缘"
    "liquid_prismal_fresnel_reflect" -> "控制随观察角度增强的边缘反射强度"
    "liquid_prismal_dispersion_r" -> "红色通道相对色散倍率"
    "liquid_prismal_dispersion_b" -> "蓝色通道相对色散倍率"
    "liquid_prismal_vibrancy" -> "玻璃内背景的饱和度；100% 为原色，低于 100% 去饱和"
    "liquid_os4_edge_width_px" -> "边缘带宽度（逻辑像素）"
    "liquid_os4_reflect_offset_px" -> "沿边缘法线采样背景的偏移；0 为自动"
    "liquid_os4_reflection_strength" -> "背景反射与当前玻璃颜色的混合强度"
    "liquid_os4_reflection_lighten" -> "方向光在暗色背景上的补光强度"
    "liquid_os4_directional_angle_range" -> "方向光角度软衰减范围，相对 π 的百分比"
    "liquid_os4_directional_intensity" -> "主方向光强度"
    "liquid_os4_directional_opposite_intensity" -> "反向补光强度"
    "liquid_prismal_light_dir_x" -> "光源水平方向"
    "liquid_prismal_light_dir_y" -> "光源垂直方向"
    "liquid_prismal_shadow_r" -> "内阴影 · 红"
    "liquid_prismal_shadow_g" -> "内阴影 · 绿"
    "liquid_prismal_shadow_b" -> "内阴影 · 蓝"
    "liquid_prismal_shadow_alpha" -> "内阴影透明度"
    "liquid_prismal_shadow_softness" -> "控制内阴影边缘的柔和程度"
    "liquid_prismal_transmittance" -> "控制玻璃的透射与透明程度"
    "liquid_prismal_backdrop_scale_x" -> "背景取样水平缩放"
    "liquid_prismal_backdrop_scale_y" -> "背景取样垂直缩放"
    "liquid_prismal_parallax_scale" -> "表面视差倍率"
    "stroke_base_r" -> "描边基础颜色的红色通道"
    "stroke_base_g" -> "描边基础颜色的绿色通道"
    "stroke_base_b" -> "描边基础颜色的蓝色通道"
    "stroke_base_alpha" -> "描边基础颜色的不透明度"
    "sq_stroke_w" -> "方圆形模式下的描边宽度"
    "sq_stroke_off" -> "方圆形描边相对 Dock 边界的内缩量"
    "sq_outer_cp" -> "控制方圆曲线从直边过渡到圆角的形状"
    "stroke_w" -> "Fill-Diff 外层与挖空层之间的宽度"
    "std_stroke_w" -> "普通路径描边模式使用的线宽"
    "dock_shadow_radius" -> "整个 Dock 阴影边缘的柔和程度"
    "dock_shadow_size" -> "整个 Dock 阴影向外扩散的最大距离"
    "dock_shadow_alpha" -> "整个 Dock 下方阴影的浓度"
    "dock_shadow_y" -> "整个 Dock 阴影的垂直偏移，可为负数"
    "shadow_radius" -> "仅描边阴影的柔化半径"
    "shadow_alpha" -> "仅描边阴影的不透明度"
    else -> "调整此功能的数值"
}

internal val launcher450IconSizeSpec = IntSpec(
    ConfigSchema.Grid.ICON_SIZE_PERCENT,
    "工作区图标大小",
    "%",
    summary = "统一调整普通模式、工作台工作区、所有应用页与小文件夹的图标大小；100% 为系统默认；重启桌面生效",
)

internal val dockIconSizeSpec = IntSpec(
    ConfigSchema.Grid.DOCK_ICON_SIZE_PERCENT,
    "普通模式 · Dock 图标大小",
    "%",
    summary = "独立调整普通模式 Dock 栏图标大小（不受工作区缩放影响）；100% 为系统默认；重启桌面生效",
)

internal val wsDockIconSizeSpec = IntSpec(
    ConfigSchema.Grid.WS_DOCK_ICON_SIZE_PERCENT,
    "工作台 · Dock 图标大小",
    "%",
    summary = "独立调整工作台模式 Dock 栏图标大小（不受工作区缩放影响）；100% 为系统默认；重启桌面生效",
)

internal val folderIconSizeSpecs = listOf(
    IntSpec(
        ConfigSchema.Grid.FOLDER_ICON_SIZE_2X2,
        "2×2（四宫格）大文件夹图标大小",
        "%",
        summary = "独立调节四宫格排列的 2×2 大文件夹内预览图标大小；100% 为系统默认；重启桌面生效",
    ),
    IntSpec(
        ConfigSchema.Grid.FOLDER_ICON_SIZE_2X2_9,
        "2×2（九宫格）大文件夹图标大小",
        "%",
        summary = "独立调节九宫格排列的 2×2 大文件夹内预览图标大小；100% 为系统默认；重启桌面生效",
    ),
    IntSpec(
        ConfigSchema.Grid.FOLDER_ICON_SIZE_1X2,
        "1×2 大文件夹图标大小",
        "%",
        summary = "独立调节 1×2 大文件夹内预览图标大小；100% 为系统默认；重启桌面生效",
    ),
    IntSpec(
        ConfigSchema.Grid.FOLDER_ICON_SIZE_2X1,
        "2×1 大文件夹图标大小",
        "%",
        summary = "独立调节 2×1 大文件夹内预览图标大小；100% 为系统默认；重启桌面生效",
    ),
    IntSpec(
        ConfigSchema.Grid.FOLDER_ICON_SIZE_4X2,
        "4×2（5×2 排列）大文件夹图标大小",
        "%",
        summary = "独立调节 5×2 十宫格排列的 4×2 大文件夹内预览图标大小；100% 为系统默认；重启桌面生效",
    ),
    IntSpec(
        ConfigSchema.Grid.FOLDER_ICON_SIZE_4X2_6X3,
        "4×2（6×3 排列）大文件夹图标大小",
        "%",
        summary = "独立调节 6×3 十八宫格排列的 4×2 大文件夹内预览图标大小；100% 为系统默认；重启桌面生效",
    ),
)

internal val os4FolderPreviewInsetSpec = IntSpec(
    ConfigSchema.Grid.FOLDER_PREVIEW_INSET,
    "4×2 十宫格大文件夹图标边距",
    "dp",
    summary = "仅作用于 4×2（5×2 十宫格）大文件夹，不影响 6×3；正值向内缩进，负值向外扩展（保持图标原尺寸不放大），四周等间距；修改后即刻生效",
)

internal val gridDimensionSpecs = listOf(
    IntSpec(ConfigSchema.Grid.COLUMNS, "横屏列数", "列", summary = "2–10 列；竖屏自动交换为行数；重启桌面生效"),
    IntSpec(ConfigSchema.Grid.ROWS, "横屏行数", "行", summary = "2–10 行；竖屏自动交换为列数；重启桌面生效"),
)

internal val folderGridDimensionSpecs = listOf(
    IntSpec(ConfigSchema.Grid.FOLDER_GRID_COLUMNS, "文件夹展开列数", "列", summary = "2–8 列；重启桌面生效"),
    IntSpec(ConfigSchema.Grid.FOLDER_GRID_ROWS, "文件夹最大展开行数", "行", summary = "2–8 行；重启桌面生效"),
)

internal val gridSpecs = listOf(
    IntSpec(ConfigSchema.Grid.LANDSCAPE_HORIZONTAL_DISTANCE, "横屏水平距离偏移"),
    IntSpec(ConfigSchema.Grid.LANDSCAPE_TOP_DISTANCE, "横屏顶部距离偏移"),
    IntSpec(ConfigSchema.Grid.LANDSCAPE_BOTTOM_DISTANCE, "横屏底部距离偏移"),
    IntSpec(ConfigSchema.Grid.PORTRAIT_HORIZONTAL_DISTANCE, "竖屏水平距离偏移"),
    IntSpec(ConfigSchema.Grid.PORTRAIT_TOP_DISTANCE, "竖屏顶部距离偏移"),
    IntSpec(ConfigSchema.Grid.PORTRAIT_BOTTOM_DISTANCE, "竖屏底部距离偏移"),
    IntSpec(ConfigSchema.Grid.LANDSCAPE_INDICATOR_Y, "横屏指示器 Y"),
    IntSpec(ConfigSchema.Grid.PORTRAIT_INDICATOR_Y, "竖屏指示器 Y"),
)
internal val splitGridSpecs = listOf(
    IntSpec(
        ConfigSchema.Grid.SPLIT_HORIZONTAL_OFFSET,
        "分屏水平偏移",
        summary = "0 保留系统分屏对齐；正值向右、负值向左；重启桌面后生效",
    ),
)
internal val dockSpecs = listOf(
    IntSpec(ConfigSchema.Dock.HEIGHT_OFFSET, "高度偏移", summary = "重启桌面生效"),
    IntSpec(ConfigSchema.Dock.WIDTH_OFFSET, "宽度偏移", summary = "重启桌面生效"),
    IntSpec(ConfigSchema.Dock.BLUR_CORNER_OFFSET, "内部模糊圆角偏移", summary = "重启桌面生效"),
    IntSpec(ConfigSchema.Dock.SPACING, "Dock 图标间距", summary = "重启桌面生效"),
    IntSpec(ConfigSchema.Dock.BOTTOM_OFFSET, "Dock 底部偏移", summary = "重启桌面生效"),
)
internal fun workstationSpecsFor(vararg configs: ConfigKey<Int>): List<IntSpec> {
    val keys = configs.mapTo(hashSetOf()) { it.name() }
    return workstationSpecs.filter { it.key in keys }
}

internal val workstationDockSpecs by lazy {
    workstationSpecsFor(
        ConfigSchema.Workstation.DOCK_HEIGHT_OFFSET,
        ConfigSchema.Workstation.DOCK_VERTICAL_OFFSET,
    )
}
internal val workstationAppsLandscapeSpecs by lazy {
    workstationSpecsFor(
        ConfigSchema.Workstation.ALL_APPS_LANDSCAPE_HORIZONTAL_OFFSET,
        ConfigSchema.Workstation.ALL_APPS_LANDSCAPE_TOP_SPACING,
        ConfigSchema.Workstation.ALL_APPS_LANDSCAPE_BOTTOM_SPACING,
        ConfigSchema.Workstation.ALL_APPS_LANDSCAPE_INDICATOR_Y,
    )
}
internal val workstationAppsPortraitSpecs by lazy {
    workstationSpecsFor(
        ConfigSchema.Workstation.ALL_APPS_PORTRAIT_HORIZONTAL_OFFSET,
        ConfigSchema.Workstation.ALL_APPS_PORTRAIT_TOP_SPACING,
        ConfigSchema.Workstation.ALL_APPS_PORTRAIT_BOTTOM_SPACING,
        ConfigSchema.Workstation.ALL_APPS_PORTRAIT_INDICATOR_Y,
    )
}
internal val workstationDesktopLandscapeSpecs by lazy {
    workstationSpecsFor(
        ConfigSchema.Workstation.DESKTOP_LANDSCAPE_HORIZONTAL_OFFSET,
        ConfigSchema.Workstation.DESKTOP_LANDSCAPE_TOP_SPACING,
        ConfigSchema.Workstation.DESKTOP_LANDSCAPE_BOTTOM_SPACING,
        ConfigSchema.Workstation.DESKTOP_LANDSCAPE_INDICATOR_Y,
    )
}
internal val workstationDesktopPortraitSpecs by lazy {
    workstationSpecsFor(
        ConfigSchema.Workstation.DESKTOP_PORTRAIT_HORIZONTAL_OFFSET,
        ConfigSchema.Workstation.DESKTOP_PORTRAIT_TOP_SPACING,
        ConfigSchema.Workstation.DESKTOP_PORTRAIT_BOTTOM_SPACING,
        ConfigSchema.Workstation.DESKTOP_PORTRAIT_INDICATOR_Y,
    )
}

internal val dividerSpecs = listOf(
    IntSpec(ConfigSchema.Divider.WIDTH_DP, "分隔线宽度", "dp", displayTenths = true, summary = "重启桌面生效"),
    IntSpec(ConfigSchema.Divider.HEIGHT_SCALE, "分隔线高度比例", "%", summary = "重启桌面生效"),
    IntSpec(ConfigSchema.Divider.Y_OFFSET_DP, "分隔线垂直偏移", "dp", displayTenths = true, summary = "重启桌面生效"),
    IntSpec(ConfigSchema.Divider.COLOR_RED, "分隔线颜色 · 红", "", summary = "重启桌面生效"),
    IntSpec(ConfigSchema.Divider.COLOR_GREEN, "分隔线颜色 · 绿", "", summary = "重启桌面生效"),
    IntSpec(ConfigSchema.Divider.COLOR_BLUE, "分隔线颜色 · 蓝", "", summary = "重启桌面生效"),
    IntSpec(ConfigSchema.Divider.ALPHA, "分隔线不透明度", "", summary = "重启桌面生效"),
)
internal val dividerKeys = dividerSpecs.map { it.key }
internal fun hasLegacyDividerConfig(prefs: SharedPreferences): Boolean = dividerKeys.any(prefs::contains)
internal fun ensureDividerDefaults(prefs: SharedPreferences) {
    val e = prefs.edit()
    dividerSpecs.forEach { if (!prefs.contains(it.key)) e.putInt(it.key, it.default) }
    e.apply()
}
internal val workstationSpecs = listOf(
    IntSpec(ConfigSchema.Workstation.DOCK_ICON_GLASS_CORNER_RADIUS, "工作台 Dock 图标玻璃圆角", "dp"),
    IntSpec(ConfigSchema.Workstation.ALL_APPS_LANDSCAPE_HORIZONTAL_OFFSET, "所有应用 · 横屏水平偏移"),
    IntSpec(ConfigSchema.Workstation.ALL_APPS_LANDSCAPE_TOP_SPACING, "所有应用 · 横屏顶部偏移"),
    IntSpec(ConfigSchema.Workstation.ALL_APPS_LANDSCAPE_BOTTOM_SPACING, "所有应用 · 横屏底部偏移"),
    IntSpec(ConfigSchema.Workstation.ALL_APPS_PORTRAIT_HORIZONTAL_OFFSET, "所有应用 · 竖屏水平偏移"),
    IntSpec(ConfigSchema.Workstation.ALL_APPS_PORTRAIT_TOP_SPACING, "所有应用 · 竖屏顶部偏移"),
    IntSpec(ConfigSchema.Workstation.ALL_APPS_PORTRAIT_BOTTOM_SPACING, "所有应用 · 竖屏底部偏移"),
    IntSpec(ConfigSchema.Workstation.ALL_APPS_LANDSCAPE_INDICATOR_Y, "所有应用 · 横屏指示器高度"),
    IntSpec(ConfigSchema.Workstation.ALL_APPS_PORTRAIT_INDICATOR_Y, "所有应用 · 竖屏指示器高度"),
    IntSpec(ConfigSchema.Workstation.DOCK_HEIGHT_OFFSET, "工作台 Dock 高度调整"),
    IntSpec(ConfigSchema.Workstation.DOCK_VERTICAL_OFFSET, "整个 Dock 垂直平移"),
    IntSpec(ConfigSchema.Workstation.DOCK_ICON_LANDSCAPE_VERTICAL_OFFSET, "横屏 · Dock 图标垂直偏移"),
    IntSpec(ConfigSchema.Workstation.DOCK_ICON_TOP_OFFSET, "竖屏 · Dock 图标垂直偏移"),
    IntSpec(ConfigSchema.Workstation.DESKTOP_LANDSCAPE_HORIZONTAL_OFFSET, "工作台桌面 · 横屏水平偏移"),
    IntSpec(ConfigSchema.Workstation.DESKTOP_LANDSCAPE_TOP_SPACING, "工作台桌面 · 横屏顶部偏移"),
    IntSpec(ConfigSchema.Workstation.DESKTOP_LANDSCAPE_BOTTOM_SPACING, "工作台桌面 · 横屏底部偏移"),
    IntSpec(ConfigSchema.Workstation.DESKTOP_LANDSCAPE_INDICATOR_Y, "工作台桌面 · 横屏指示器 Y"),
    IntSpec(ConfigSchema.Workstation.DESKTOP_PORTRAIT_HORIZONTAL_OFFSET, "工作台桌面 · 竖屏水平偏移"),
    IntSpec(ConfigSchema.Workstation.DESKTOP_PORTRAIT_TOP_SPACING, "工作台桌面 · 竖屏顶部偏移"),
    IntSpec(ConfigSchema.Workstation.DESKTOP_PORTRAIT_BOTTOM_SPACING, "工作台桌面 · 竖屏底部偏移"),
    IntSpec(ConfigSchema.Workstation.DESKTOP_PORTRAIT_INDICATOR_Y, "工作台桌面 · 竖屏指示器 Y"),
)
internal val recentsBlurSpec = IntSpec(
    ConfigSchema.Recents.BACKGROUND_BLUR_PERCENT,
    "多任务背景模糊程度",
    "%",
    summary = "控制进入多任务界面后壁纸背景的系统模糊；保留系统过渡动画",
)
internal val folderBlurSpec = IntSpec(
    ConfigSchema.Recents.FOLDER_BLUR_PERCENT,
    "展开文件夹背景模糊程度",
    "%",
    summary = "控制展开文件夹后的全屏背景系统模糊；0% 完全清晰，100% 保持原生",
)
internal val allAppsBlurSpec = IntSpec(
    ConfigSchema.Workstation.ALL_APPS_BLUR_PERCENT,
    "抽屉模式所有应用背景模糊",
    "%",
    summary = "控制抽屉模式所有应用页面的背景系统模糊；0% 完全清晰，100% 保持原生",
)
internal val wsAllAppsBlurSpec = IntSpec(
    ConfigSchema.Workstation.WS_ALL_APPS_BLUR_PERCENT,
    "工作台所有应用背景模糊",
    "%",
    summary = "控制工作台模式所有应用页面的背景系统模糊；0% 完全清晰，100% 保持原生",
)
internal val shortcutBlurSpec = IntSpec(
    ConfigSchema.Recents.SHORTCUT_BLUR_PERCENT,
    "长按快捷菜单背景模糊程度",
    "%",
    summary = "控制桌面长按图标弹出菜单时的背景系统模糊；0% 完全清晰，100% 保持原生",
)
internal val iconSizeOffsetSpec = IntSpec(ConfigSchema.Glass.ICON_SIZE_OFFSET, "图标尺寸偏移", "dp/边", summary = "重启桌面生效")
internal val os4IconSizeOffsetSpec = iconSizeOffsetSpec.copy(
    summary = "仅调整图标玻璃背景；正值以图标中心向四边扩展，负值收缩。不适用于未通过桌面渲染校验的版本或图标场景，设置仍保留；重启桌面生效。",
)
internal val iconCornerRadiusSpec = IntSpec(ConfigSchema.Glass.ICON_CORNER_RADIUS, "图标圆角", "dp", summary = "重启桌面生效")
internal val widgetSizeOffsetSpec = IntSpec(ConfigSchema.Glass.WIDGET_SIZE_OFFSET, "小部件尺寸偏移", "dp/边")
internal val widget2x2BgOffsetXSpec = IntSpec(ConfigSchema.Glass.WIDGET_2X2_BG_OFFSET_X, "1×1 小组件背景水平偏移", "dp/边", summary = "正值向左右扩展玻璃背景，负值向内收缩")
internal val widget2x2BgOffsetYSpec = IntSpec(ConfigSchema.Glass.WIDGET_2X2_BG_OFFSET_Y, "1×1 小组件背景垂直偏移", "dp/边", summary = "正值向上下扩展玻璃背景，负值向内收缩")
internal val widget4x2BgOffsetXSpec = IntSpec(ConfigSchema.Glass.WIDGET_4X2_BG_OFFSET_X, "2×1 小组件背景水平偏移", "dp/边", summary = "正值向左右扩展玻璃背景，负值向内收缩")
internal val widget4x2BgOffsetYSpec = IntSpec(ConfigSchema.Glass.WIDGET_4X2_BG_OFFSET_Y, "2×1 小组件背景垂直偏移", "dp/边", summary = "正值向上下扩展玻璃背景，负值向内收缩")
internal val widget4x4BgOffsetXSpec = IntSpec(ConfigSchema.Glass.WIDGET_4X4_BG_OFFSET_X, "2×2 小组件背景水平偏移", "dp/边", summary = "正值向左右扩展玻璃背景，负值向内收缩")
internal val widget4x4BgOffsetYSpec = IntSpec(ConfigSchema.Glass.WIDGET_4X4_BG_OFFSET_Y, "2×2 小组件背景垂直偏移", "dp/边", summary = "正值向上下扩展玻璃背景，负值向内收缩")
internal val widgetCornerRadiusSpec = IntSpec(ConfigSchema.Glass.WIDGET_CORNER_RADIUS, "小部件圆角", "dp")
internal val smallFolderSizeOffsetSpec = IntSpec(ConfigSchema.Glass.SMALL_FOLDER_SIZE_OFFSET, "小文件夹尺寸偏移", "dp/边")
internal val smallFolderCornerRadiusSpec = IntSpec(ConfigSchema.Glass.SMALL_FOLDER_CORNER_RADIUS, "小文件夹圆角", "dp")
internal val largeFolderSizeOffsetSpec = IntSpec(ConfigSchema.Glass.LARGE_FOLDER_SIZE_OFFSET, "大文件夹尺寸偏移", "dp/边")
internal val largeFolder2x1BgOffsetXSpec = IntSpec(ConfigSchema.Glass.LARGE_FOLDER_2X1_BG_OFFSET_X, "2×1 大文件夹背景水平偏移", "dp/边", summary = "仅在开启「大文件夹对齐图标尺寸」时生效；正值向左右扩展，负值向内收缩")
internal val largeFolder2x1BgOffsetYSpec = IntSpec(ConfigSchema.Glass.LARGE_FOLDER_2X1_BG_OFFSET_Y, "2×1 大文件夹背景垂直偏移", "dp/边", summary = "仅在开启「大文件夹对齐图标尺寸」时生效；正值向上下扩展，负值向内收缩")
internal val largeFolder2x2BgOffsetXSpec = IntSpec(ConfigSchema.Glass.LARGE_FOLDER_2X2_BG_OFFSET_X, "2×2 大文件夹背景水平偏移", "dp/边", summary = "仅在开启「大文件夹对齐图标尺寸」时生效；正值向左右扩展，负值向内收缩")
internal val largeFolder2x2BgOffsetYSpec = IntSpec(ConfigSchema.Glass.LARGE_FOLDER_2X2_BG_OFFSET_Y, "2×2 大文件夹背景垂直偏移", "dp/边", summary = "仅在开启「大文件夹对齐图标尺寸」时生效；正值向上下扩展，负值向内收缩")
internal val largeFolder1x2BgOffsetXSpec = IntSpec(ConfigSchema.Glass.LARGE_FOLDER_1X2_BG_OFFSET_X, "1×2 大文件夹背景水平偏移", "dp/边", summary = "仅在开启「大文件夹对齐图标尺寸」时生效；正值向左右扩展，负值向内收缩")
internal val largeFolder1x2BgOffsetYSpec = IntSpec(ConfigSchema.Glass.LARGE_FOLDER_1X2_BG_OFFSET_Y, "1×2 大文件夹背景垂直偏移", "dp/边", summary = "仅在开启「大文件夹对齐图标尺寸」时生效；正值向上下扩展，负值向内收缩")
internal val largeFolder4x2BgOffsetXSpec = IntSpec(ConfigSchema.Glass.LARGE_FOLDER_4X2_BG_OFFSET_X, "4×2 大文件夹背景水平偏移", "dp/边", summary = "仅在开启「大文件夹对齐图标尺寸」时生效；正值向左右扩展，负值向内收缩")
internal val largeFolder4x2BgOffsetYSpec = IntSpec(ConfigSchema.Glass.LARGE_FOLDER_4X2_BG_OFFSET_Y, "4×2 大文件夹背景垂直偏移", "dp/边", summary = "仅在开启「大文件夹对齐图标尺寸」时生效；正值向上下扩展，负值向内收缩")
internal val largeFolderCornerRadiusSpec = IntSpec(ConfigSchema.Glass.LARGE_FOLDER_CORNER_RADIUS, "2×2 及以上大文件夹圆角", "dp")
internal val largeFolder2x1CornerRadiusSpec = IntSpec(ConfigSchema.Glass.LARGE_FOLDER_2X1_CORNER_RADIUS, "2×1 / 1×2 大文件夹圆角", "dp", summary = "0 dp 时跟随 2×2 及以上大文件夹圆角")
internal val openFolderBlurSpec = IntSpec(ConfigSchema.Glass.OPEN_FOLDER_BLUR, "展开文件夹 · 模糊", "px", summary = "只影响打开文件夹时冻结画面的模糊")
internal val openFolderNativeBlurSpec = IntSpec(ConfigSchema.Glass.OPEN_FOLDER_NATIVE_BLUR_PERCENT, "展开文件夹 · 外部原生模糊", "%", summary = "调整文件夹外壁纸的系统模糊，独立于玻璃内模糊；下次打开文件夹或多任务返回时生效")
internal val openFolderIorSpec = IntSpec(ConfigSchema.Glass.OPEN_FOLDER_IOR, "展开文件夹 · 折射率", "×100", summary = "100 = 1.00（不折射），155 = 1.55")
internal val openFolderThicknessSpec = IntSpec(ConfigSchema.Glass.OPEN_FOLDER_THICKNESS, "展开文件夹 · 玻璃厚度", "dp")
internal val openFolderTintSpec = IntSpec(ConfigSchema.Glass.OPEN_FOLDER_TINT_ALPHA, "展开文件夹 · 染色强度", "", summary = "改变背景色调，通常保留纹理；颜色继承全局")
internal val openFolderBaseColorRedSpec = IntSpec(ConfigSchema.Glass.OPEN_FOLDER_BASE_COLOR_RED,
    "展开文件夹 · 底色红", "", summary = "−1 继承全局；设置纯色底色的红色分量")
internal val openFolderBaseColorGreenSpec = IntSpec(ConfigSchema.Glass.OPEN_FOLDER_BASE_COLOR_GREEN,
    "展开文件夹 · 底色绿", "", summary = "−1 继承全局；设置纯色底色的绿色分量")
internal val openFolderBaseColorBlueSpec = IntSpec(ConfigSchema.Glass.OPEN_FOLDER_BASE_COLOR_BLUE,
    "展开文件夹 · 底色蓝", "", summary = "−1 继承全局；设置纯色底色的蓝色分量")
internal val openFolderBaseColorAlphaSpec = IntSpec(ConfigSchema.Glass.OPEN_FOLDER_BASE_COLOR_ALPHA,
    "展开文件夹 · 底色透明度", "", summary = "−1 继承全局；0 不覆盖，255 完全覆盖背景")
internal val largeFolderPreviewIconScaleSpec = IntSpec(
    ConfigSchema.Glass.LARGE_FOLDER_PREVIEW_ICON_PERCENT,
    "2×2 文件夹内图标大小",
    "%",
    summary = "调整真实 2×2 四宫格和九宫格的内部图标比例；100% 为原生效果，不改变文件夹占位和背景",
)
internal val passBlurCaptureScaleSpec = IntSpec(
    ConfigSchema.Glass.PASSBLUR_CAPTURE_SCALE,
    "工作区背景采样分辨率",
    "%",
    summary = "降低工作区 PassBlur 背景纹理分辨率以节省采样与模糊开销；边缘折射、轮廓和高光始终以原生分辨率绘制。Dock 不受影响；配置实时生效",
)
internal val passBlurRenderFpsSpec = IntSpec(
    ConfigSchema.Glass.PASSBLUR_RENDER_FPS,
    "玻璃实时渲染刷新率上限（0 = Auto）",
    "fps",
    summary = "限制除 Dock 外实时玻璃的最高刷新率；0 = 自动跟随可用源帧。已加载的工作区、Launcher 玻璃及独立应用玻璃实时生效；首次加载缺失的 Hook 时才需重启对应作用域",
    dynamicMax = DisplayRefreshRatePolicy::maxSupportedRefreshRateHz,
)
internal val liquidSpecs = listOf(
    IntSpec(ConfigSchema.Glass.BLUR, "玻璃模糊", "px"),
    IntSpec(ConfigSchema.Glass.THICKNESS, "玻璃厚度"),
    IntSpec(ConfigSchema.Glass.IOR, "折射率 IOR", "%"),
    IntSpec(ConfigSchema.Glass.NORMAL_STRENGTH, "法线强度", "%"),
    IntSpec(ConfigSchema.Glass.DOME, "穹顶凸起", "%"),
    IntSpec(ConfigSchema.Glass.LENS_REFRACTION, "透镜折射倍率", "×"),
    IntSpec(ConfigSchema.Glass.DEPTH_EFFECT, "透镜中心偏转", "%"),
    IntSpec(ConfigSchema.Glass.CHROMATIC, "色散强度", ""),
    IntSpec(ConfigSchema.Glass.TINT_ALPHA, "染色强度", ""),
    IntSpec(ConfigSchema.Glass.TINT_RED, "染色 · 红", ""),
    IntSpec(ConfigSchema.Glass.TINT_GREEN, "染色 · 绿", ""),
    IntSpec(ConfigSchema.Glass.TINT_BLUE, "染色 · 蓝", ""),
    IntSpec(ConfigSchema.Glass.BASE_COLOR_RED, "底色 · 红", ""),
    IntSpec(ConfigSchema.Glass.BASE_COLOR_GREEN, "底色 · 绿", ""),
    IntSpec(ConfigSchema.Glass.BASE_COLOR_BLUE, "底色 · 蓝", ""),
    IntSpec(ConfigSchema.Glass.BASE_COLOR_ALPHA, "底色透明度", ""),
    IntSpec(ConfigSchema.Glass.HIGHLIGHT_WIDTH, "玻璃边缘厚度", "%"),
    IntSpec(ConfigSchema.Glass.BRIGHTNESS, "亮度", "%"),
    IntSpec(ConfigSchema.Glass.CAUSTICS, "焦散强度", "%"),
    IntSpec(ConfigSchema.Glass.PRISMAL_REFRACTION_INSET, "折射内缩", "px"),
    IntSpec(ConfigSchema.Glass.PRISMAL_DISPLACEMENT_SCALE, "位移倍率", "%"),
    IntSpec(ConfigSchema.Glass.PRISMAL_HEIGHT_TRANSITION_WIDTH, "高度过渡"),
    IntSpec(ConfigSchema.Glass.PRISMAL_SMIN_SMOOTHING, "圆角平滑", "px"),
    IntSpec(ConfigSchema.Glass.PRISMAL_EDGE_REFRACTION_FALLOFF, "边缘折射衰减", "%"),
    IntSpec(ConfigSchema.Glass.PRISMAL_FRESNEL_REFLECT, "菲涅尔反射", "%"),
    IntSpec(ConfigSchema.Glass.PRISMAL_DISPERSION_R, "红色散倍率", "%"),
    IntSpec(ConfigSchema.Glass.PRISMAL_DISPERSION_B, "蓝色散倍率", "%"),
    IntSpec(ConfigSchema.Glass.PRISMAL_VIBRANCY, "色彩饱和度", "%"),
    IntSpec(ConfigSchema.Glass.OS4_EDGE_WIDTH_PX, "边缘带宽度", "px"),
    IntSpec(ConfigSchema.Glass.OS4_REFLECT_OFFSET_PX, "反射偏移", "px"),
    IntSpec(ConfigSchema.Glass.OS4_REFLECTION_STRENGTH, "反射强度", "%"),
    IntSpec(ConfigSchema.Glass.OS4_REFLECTION_LIGHTEN, "暗部补光", "%"),
    IntSpec(ConfigSchema.Glass.OS4_DIRECTIONAL_ANGLE_RANGE, "方向光角度范围", "%π"),
    IntSpec(ConfigSchema.Glass.OS4_DIRECTIONAL_INTENSITY, "主方向光强度", "%"),
    IntSpec(ConfigSchema.Glass.OS4_DIRECTIONAL_OPPOSITE_INTENSITY, "反向补光强度", "%"),
    IntSpec(ConfigSchema.Glass.PRISMAL_LIGHT_DIR_X, "光源 X", "%"),
    IntSpec(ConfigSchema.Glass.PRISMAL_LIGHT_DIR_Y, "光源 Y", "%"),
    IntSpec(ConfigSchema.Glass.PRISMAL_SHADOW_RED, "内阴影红", ""),
    IntSpec(ConfigSchema.Glass.PRISMAL_SHADOW_GREEN, "内阴影绿", ""),
    IntSpec(ConfigSchema.Glass.PRISMAL_SHADOW_BLUE, "内阴影蓝", ""),
    IntSpec(ConfigSchema.Glass.PRISMAL_SHADOW_ALPHA, "内阴影透明度", ""),
    IntSpec(ConfigSchema.Glass.PRISMAL_SHADOW_SOFTNESS, "内阴影柔和度", ""),
    IntSpec(ConfigSchema.Glass.PRISMAL_TRANSMITTANCE, "透射率", "%"),
    IntSpec(ConfigSchema.Glass.PRISMAL_BACKDROP_SCALE_X, "背景缩放 X", "%"),
    IntSpec(ConfigSchema.Glass.PRISMAL_BACKDROP_SCALE_Y, "背景缩放 Y", "%"),
    IntSpec(ConfigSchema.Glass.PRISMAL_PARALLAX_SCALE, "视差倍率", "%"),
)
/** Shared optical descriptors only; each scope keeps its own preferences and page. */
internal data class ScopedOpticalDescriptor(
    val config: ConfigKey<Int>,
    val title: String,
    val unit: String,
    val summary: String,
)

internal val scopedOpticalDescriptors: List<ScopedOpticalDescriptor> by lazy {
    val supported = ScopedGlassOptics.opticalKeys().mapTo(hashSetOf()) { it.name() }
    liquidSpecs.filter { it.key in supported }.map {
        ScopedOpticalDescriptor(it.config, it.title, it.unit, it.summary)
    }
}

internal val launcherHighlightSpecs = listOf(
    HighlightToggleSpec(ConfigSchema.LauncherHighlight.SKY_HAZE, ConfigSchema.LauncherHighlight.LARGE_SKY_HAZE, R.string.highlight_sky_haze, R.string.highlight_sky_haze_summary),
    HighlightToggleSpec(ConfigSchema.LauncherHighlight.CAUSTICS, ConfigSchema.LauncherHighlight.LARGE_CAUSTICS, R.string.highlight_caustics, R.string.highlight_caustics_summary),
    HighlightToggleSpec(ConfigSchema.LauncherHighlight.PRESS_GLOW, ConfigSchema.LauncherHighlight.LARGE_PRESS_GLOW, R.string.highlight_press_glow, R.string.highlight_press_glow_summary),
)
internal fun liquidSpecsFor(vararg configs: ConfigKey<Int>): List<IntSpec> {
    val keys = configs.mapTo(hashSetOf()) { it.name() }
    return liquidSpecs.filter { it.key in keys }
}

internal val liquidMaterialSpecs = liquidSpecsFor(
    ConfigSchema.Glass.BLUR,
    ConfigSchema.Glass.THICKNESS,
    ConfigSchema.Glass.PRISMAL_TRANSMITTANCE,
    ConfigSchema.Glass.BRIGHTNESS,
)
internal val liquidRefractionSpecs = liquidSpecsFor(
    ConfigSchema.Glass.IOR,
    ConfigSchema.Glass.NORMAL_STRENGTH,
    ConfigSchema.Glass.DOME,
    ConfigSchema.Glass.LENS_REFRACTION,
    ConfigSchema.Glass.DEPTH_EFFECT,
    ConfigSchema.Glass.PRISMAL_REFRACTION_INSET,
    ConfigSchema.Glass.PRISMAL_DISPLACEMENT_SCALE,
    ConfigSchema.Glass.PRISMAL_HEIGHT_TRANSITION_WIDTH,
    ConfigSchema.Glass.PRISMAL_SMIN_SMOOTHING,
    ConfigSchema.Glass.PRISMAL_EDGE_REFRACTION_FALLOFF,
)
internal val liquidColorSpecs = liquidSpecsFor(
    ConfigSchema.Glass.CHROMATIC,
    ConfigSchema.Glass.TINT_ALPHA,
    ConfigSchema.Glass.TINT_RED,
    ConfigSchema.Glass.TINT_GREEN,
    ConfigSchema.Glass.TINT_BLUE,
    ConfigSchema.Glass.BASE_COLOR_RED,
    ConfigSchema.Glass.BASE_COLOR_GREEN,
    ConfigSchema.Glass.BASE_COLOR_BLUE,
    ConfigSchema.Glass.BASE_COLOR_ALPHA,
    ConfigSchema.Glass.PRISMAL_DISPERSION_R,
    ConfigSchema.Glass.PRISMAL_DISPERSION_B,
    ConfigSchema.Glass.PRISMAL_VIBRANCY,
)
internal val liquidLightingSpecs = liquidSpecsFor(
    ConfigSchema.Glass.HIGHLIGHT_WIDTH,
    ConfigSchema.Glass.CAUSTICS,
    ConfigSchema.Glass.PRISMAL_FRESNEL_REFLECT,
    ConfigSchema.Glass.PRISMAL_LIGHT_DIR_X,
    ConfigSchema.Glass.PRISMAL_LIGHT_DIR_Y,
)
internal val liquidShadowSpecs = liquidSpecsFor(
    ConfigSchema.Glass.PRISMAL_SHADOW_RED,
    ConfigSchema.Glass.PRISMAL_SHADOW_GREEN,
    ConfigSchema.Glass.PRISMAL_SHADOW_BLUE,
    ConfigSchema.Glass.PRISMAL_SHADOW_ALPHA,
    ConfigSchema.Glass.PRISMAL_SHADOW_SOFTNESS,
)
internal val liquidSamplingSpecs = liquidSpecsFor(
    ConfigSchema.Glass.PRISMAL_BACKDROP_SCALE_X,
    ConfigSchema.Glass.PRISMAL_BACKDROP_SCALE_Y,
    ConfigSchema.Glass.PRISMAL_PARALLAX_SCALE,
)
internal val liquidOs4Specs = liquidSpecsFor(
    ConfigSchema.Glass.OS4_EDGE_WIDTH_PX,
    ConfigSchema.Glass.OS4_REFLECT_OFFSET_PX,
    ConfigSchema.Glass.OS4_REFLECTION_STRENGTH,
    ConfigSchema.Glass.OS4_REFLECTION_LIGHTEN,
    ConfigSchema.Glass.OS4_DIRECTIONAL_ANGLE_RANGE,
    ConfigSchema.Glass.OS4_DIRECTIONAL_INTENSITY,
    ConfigSchema.Glass.OS4_DIRECTIONAL_OPPOSITE_INTENSITY,
)


/**
 * Explicit semantic groups replace arbitrary chunked(3) boundaries on Prismal
 * pages. Each group contains at most 3 controls, avoiding the old large
 * offscreen glass card while keeping related parameters contiguous.
 */
internal data class LiquidSpecGroup(val title: String, val specs: List<IntSpec>) {
    init { require(specs.isNotEmpty() && specs.size <= 3) }
}

private fun liquidGroup(title: String, vararg configs: ConfigKey<Int>): LiquidSpecGroup =
    LiquidSpecGroup(title, configs.map { config ->
        liquidSpecs.single { it.config == config }
    })

internal val liquidMaterialGroups = listOf(
    liquidGroup("玻璃主体", ConfigSchema.Glass.BLUR,
        ConfigSchema.Glass.THICKNESS, ConfigSchema.Glass.PRISMAL_TRANSMITTANCE),
    liquidGroup("亮度", ConfigSchema.Glass.BRIGHTNESS),
)
internal val liquidRefractionGroups = listOf(
    liquidGroup("透镜几何", ConfigSchema.Glass.IOR,
        ConfigSchema.Glass.DOME, ConfigSchema.Glass.LENS_REFRACTION),
    liquidGroup("法线与位移", ConfigSchema.Glass.NORMAL_STRENGTH,
        ConfigSchema.Glass.DEPTH_EFFECT, ConfigSchema.Glass.PRISMAL_DISPLACEMENT_SCALE),
    liquidGroup("边缘折射", ConfigSchema.Glass.PRISMAL_REFRACTION_INSET,
        ConfigSchema.Glass.PRISMAL_EDGE_REFRACTION_FALLOFF),
    liquidGroup("边缘过渡与圆角", ConfigSchema.Glass.PRISMAL_HEIGHT_TRANSITION_WIDTH,
        ConfigSchema.Glass.PRISMAL_SMIN_SMOOTHING),
)
internal val liquidColorGroups = listOf(
    liquidGroup("玻璃染色（保留纹理）", ConfigSchema.Glass.TINT_RED,
        ConfigSchema.Glass.TINT_GREEN, ConfigSchema.Glass.TINT_BLUE),
    liquidGroup("染色强度与饱和度", ConfigSchema.Glass.TINT_ALPHA,
        ConfigSchema.Glass.PRISMAL_VIBRANCY),
    liquidGroup("玻璃底色（纯色覆盖）", ConfigSchema.Glass.BASE_COLOR_RED,
        ConfigSchema.Glass.BASE_COLOR_GREEN, ConfigSchema.Glass.BASE_COLOR_BLUE),
    liquidGroup("底色透明度", ConfigSchema.Glass.BASE_COLOR_ALPHA),
    liquidGroup("色散", ConfigSchema.Glass.CHROMATIC,
        ConfigSchema.Glass.PRISMAL_DISPERSION_R, ConfigSchema.Glass.PRISMAL_DISPERSION_B),
)
internal val liquidLightingGroups = listOf(
    liquidGroup("高光、焦散与反射", ConfigSchema.Glass.HIGHLIGHT_WIDTH,
        ConfigSchema.Glass.CAUSTICS, ConfigSchema.Glass.PRISMAL_FRESNEL_REFLECT),
    liquidGroup("光源方向", ConfigSchema.Glass.PRISMAL_LIGHT_DIR_X,
        ConfigSchema.Glass.PRISMAL_LIGHT_DIR_Y),
)
internal val liquidOs4Groups = listOf(
    liquidGroup("边缘反射几何", ConfigSchema.Glass.OS4_EDGE_WIDTH_PX,
        ConfigSchema.Glass.OS4_REFLECT_OFFSET_PX),
    liquidGroup("边缘反射亮度", ConfigSchema.Glass.OS4_REFLECTION_STRENGTH,
        ConfigSchema.Glass.OS4_REFLECTION_LIGHTEN),
    liquidGroup("方向光", ConfigSchema.Glass.OS4_DIRECTIONAL_ANGLE_RANGE,
        ConfigSchema.Glass.OS4_DIRECTIONAL_INTENSITY,
        ConfigSchema.Glass.OS4_DIRECTIONAL_OPPOSITE_INTENSITY),
)
internal val liquidShadowGroups = listOf(
    liquidGroup("内阴影颜色", ConfigSchema.Glass.PRISMAL_SHADOW_RED,
        ConfigSchema.Glass.PRISMAL_SHADOW_GREEN, ConfigSchema.Glass.PRISMAL_SHADOW_BLUE),
    liquidGroup("内阴影透明度与柔和度", ConfigSchema.Glass.PRISMAL_SHADOW_ALPHA,
        ConfigSchema.Glass.PRISMAL_SHADOW_SOFTNESS),
)
internal val liquidSamplingGroups = listOf(
    liquidGroup("背景缩放与视差", ConfigSchema.Glass.PRISMAL_BACKDROP_SCALE_X,
        ConfigSchema.Glass.PRISMAL_BACKDROP_SCALE_Y,
        ConfigSchema.Glass.PRISMAL_PARALLAX_SCALE),
)

/**
 * 柔光玻璃模型：材质决定光怎么进出（模糊/厚度/折射/轮廓），色彩决定显色与阴影
 * （亮度/染色/底色/色散/色调曲线/内阴影），光影决定光的来源与边缘（高光/焦散/
 * 反射/光源/外阴影描边），采样决定渲染开销。四个子页按这套模型归并参数。
 */
internal val liquidSoftLightMaterialGroups = liquidMaterialGroups.filter { it.title == "玻璃主体" } + liquidRefractionGroups
internal val liquidSoftLightColorGroups = liquidMaterialGroups.filter { it.title == "亮度" } + liquidColorGroups + liquidShadowGroups
internal val liquidSoftLightLightingGroups = liquidLightingGroups + liquidOs4Groups
internal val liquidSoftLightSamplingGroups = liquidSamplingGroups

/** Shared ordering for the global pages and all per-component "全部参数" pages. */
internal val liquidAllGroups: List<LiquidSpecGroup> by lazy {
    (liquidMaterialGroups + liquidRefractionGroups + liquidColorGroups +
        liquidLightingGroups + liquidOs4Groups + liquidShadowGroups +
        liquidSamplingGroups).also { groups ->
        val keys = groups.flatMap { group -> group.specs.map(IntSpec::key) }
        require(keys.size == keys.toSet().size) { "Duplicate optical settings group entries" }
        require(keys.toSet() == liquidSpecs.map(IntSpec::key).toSet()) {
            "Every global optical setting must belong to exactly one group"
        }
    }
}

/** Prismal controls that the soft-glass path actually consumes, with independent preference keys. */
private val softGlassBaseKeys = setOf(
    ConfigSchema.Glass.BLUR.name(),
    ConfigSchema.Glass.THICKNESS.name(),
    ConfigSchema.Glass.PRISMAL_TRANSMITTANCE.name(),
    ConfigSchema.Glass.BRIGHTNESS.name(),
    ConfigSchema.Glass.IOR.name(),
    ConfigSchema.Glass.PRISMAL_REFRACTION_INSET.name(),
    ConfigSchema.Glass.PRISMAL_SMIN_SMOOTHING.name(),
    ConfigSchema.Glass.TINT_ALPHA.name(),
    ConfigSchema.Glass.TINT_RED.name(),
    ConfigSchema.Glass.TINT_GREEN.name(),
    ConfigSchema.Glass.TINT_BLUE.name(),
    ConfigSchema.Glass.PRISMAL_VIBRANCY.name(),
    ConfigSchema.Glass.OS4_EDGE_WIDTH_PX.name(),
    ConfigSchema.Glass.OS4_REFLECT_OFFSET_PX.name(),
    ConfigSchema.Glass.OS4_REFLECTION_STRENGTH.name(),
    ConfigSchema.Glass.OS4_REFLECTION_LIGHTEN.name(),
    ConfigSchema.Glass.OS4_DIRECTIONAL_ANGLE_RANGE.name(),
    ConfigSchema.Glass.OS4_DIRECTIONAL_INTENSITY.name(),
    ConfigSchema.Glass.OS4_DIRECTIONAL_OPPOSITE_INTENSITY.name(),
    ConfigSchema.Glass.PRISMAL_LIGHT_DIR_X.name(),
    ConfigSchema.Glass.PRISMAL_LIGHT_DIR_Y.name(),
    ConfigSchema.Glass.PRISMAL_BACKDROP_SCALE_X.name(),
    ConfigSchema.Glass.PRISMAL_BACKDROP_SCALE_Y.name(),
)

internal val softGlassSpecs: List<IntSpec> by lazy {
    val inherited = liquidSpecs.filter { it.config.name() in softGlassBaseKeys }.map { spec ->
        val config = requireNotNull(ConfigSchema.SoftGlass.forBaseKey(spec.config.name())) {
            "Missing independent soft-glass key for ${spec.config.name()}"
        }
        spec.copy(
            config = config,
            unit = if (spec.config.name() == ConfigSchema.Glass.THICKNESS.name()) "px" else spec.unit,
            title = when (spec.config.name()) {
                ConfigSchema.Glass.THICKNESS.name() -> "柔光折射厚度"
                ConfigSchema.Glass.BRIGHTNESS.name() -> "柔光亮度增量"
                ConfigSchema.Glass.PRISMAL_REFRACTION_INSET.name() -> "柔光形状边缘内缩"
                ConfigSchema.Glass.PRISMAL_SMIN_SMOOTHING.name() -> "柔光形状圆角平滑"
                else -> "柔光 ${spec.title}"
            },
            summary = when (spec.config.name()) {
                ConfigSchema.Glass.THICKNESS.name() ->
                    "原生折射厚度，直接使用像素，不进行 dp 密度换算"
                ConfigSchema.Glass.BRIGHTNESS.name() ->
                    "向颜色通道增加亮度；100 表示增加 1.0，不继承普通模式亮度"
                ConfigSchema.Glass.PRISMAL_REFRACTION_INSET.name() ->
                    "控制表面轮廓内缩；玻璃尺寸与圆角保持原有几何"
                ConfigSchema.Glass.PRISMAL_SMIN_SMOOTHING.name() ->
                    "控制圆角平滑，并供窄边缘光法线采样使用"
                else -> "仅在柔光玻璃模式生效。${spec.summary}"
            },
        )
    }
    inherited + listOf(
        IntSpec(ConfigSchema.SoftGlass.OS4_DARKER, "暗部压低", "%",
            summary = "按亮度范围将背景颜色压向深色调"),
        IntSpec(ConfigSchema.SoftGlass.OS4_EDGE_POWER, "边缘曲线幂次", "×100",
            summary = "驱动窄边缘光的轮廓曲线"),
        IntSpec(ConfigSchema.SoftGlass.OS4_LIGHT_Z, "光源 Z", "×100"),
        IntSpec(ConfigSchema.SoftGlass.OS4_BACKGROUND_BLUR_RADIUS, "背景模糊尺度", "×1000",
            summary = "独立生成背景模糊源；0–1000 映射到 0–60px 半径，500 对应 30px"),
        IntSpec(ConfigSchema.SoftGlass.OS4_BACKGROUND_BLUR_MIX, "背景层模糊混合", "‰",
            summary = "混合原始背景和独立背景模糊源"),
        IntSpec(ConfigSchema.SoftGlass.OS4_EDGE_AMBIENT, "边缘环境光", "%"),
        IntSpec(ConfigSchema.SoftGlass.OS4_EDGE_LIGHT_LENGTH, "边缘光角度幂次", "×100"),
        IntSpec(ConfigSchema.SoftGlass.OS4_DARKER_LOW, "暗部范围起点", "%"),
        IntSpec(ConfigSchema.SoftGlass.OS4_DARKER_HIGH, "暗部范围终点", "%"),
        IntSpec(ConfigSchema.SoftGlass.OS4_BACKGROUND_SATURATION, "背景饱和度", "%"),
        IntSpec(ConfigSchema.SoftGlass.OS4_BACKGROUND_BRIGHTNESS, "背景亮度偏移", "×100",
            summary = "按背景亮度偏移量调整背景 RGB 亮度"),
        IntSpec(ConfigSchema.SoftGlass.OS4_INNER_BOTTOM, "内层底部提亮", "×100"),
        IntSpec(ConfigSchema.SoftGlass.OS4_INNER_WHITE, "内层提白", "%"),
        IntSpec(ConfigSchema.SoftGlass.OS4_INNER_MIX, "内层混合", "%"),
        IntSpec(ConfigSchema.SoftGlass.OS4_LUMINANCE_AMOUNT, "亮度曲线强度", "%"),
        IntSpec(ConfigSchema.SoftGlass.OS4_LUMINANCE_C0, "亮度曲线系数 C0", "×100"),
        IntSpec(ConfigSchema.SoftGlass.OS4_LUMINANCE_C1, "亮度曲线系数 C1", "×100"),
        IntSpec(ConfigSchema.SoftGlass.OS4_LUMINANCE_C2, "亮度曲线系数 C2", "×100"),
        IntSpec(ConfigSchema.SoftGlass.OS4_LUMINANCE_C3, "亮度曲线系数 C3", "×100"),
        IntSpec(ConfigSchema.SoftGlass.OS4_COLOR_POWER, "颜色幂次", "×100"),
        IntSpec(ConfigSchema.SoftGlass.OS4_UNSHADE, "原色保留", "%"),
        IntSpec(ConfigSchema.SoftGlass.OS4_BURN, "内层曲线幂次", "×100"),
    )
}

internal val softGlassGroups: List<LiquidSpecGroup> by lazy {
    fun option(key: ConfigKey<Int>) = requireNotNull(softGlassSpecs.singleOrNull {
        it.config.name() == key.name()
    })

    fun softOption(base: ConfigKey<Int>) = option(
        requireNotNull(ConfigSchema.SoftGlass.forBaseKey(base.name())))

    val groups = listOf(
        LiquidSpecGroup("柔光 · 主体与模糊", listOf(
            ConfigSchema.Glass.BLUR,
            ConfigSchema.Glass.THICKNESS,
            ConfigSchema.Glass.PRISMAL_TRANSMITTANCE,
        ).map(::softOption)),
        LiquidSpecGroup("柔光 · 折射与形状", listOf(
            ConfigSchema.Glass.IOR,
            ConfigSchema.Glass.PRISMAL_REFRACTION_INSET,
            ConfigSchema.Glass.PRISMAL_SMIN_SMOOTHING,
        ).map(::softOption)),
        LiquidSpecGroup("柔光 · 底色与亮度", listOf(
            ConfigSchema.Glass.TINT_ALPHA,
            ConfigSchema.Glass.PRISMAL_VIBRANCY,
            ConfigSchema.Glass.BRIGHTNESS,
        ).map(::softOption)),
        LiquidSpecGroup("柔光 · 底色通道", listOf(
            ConfigSchema.Glass.TINT_RED,
            ConfigSchema.Glass.TINT_GREEN,
            ConfigSchema.Glass.TINT_BLUE,
        ).map(::softOption)),
        LiquidSpecGroup("柔光 · 折射与反射", listOf(
            ConfigSchema.Glass.OS4_EDGE_WIDTH_PX,
            ConfigSchema.Glass.OS4_REFLECT_OFFSET_PX,
            ConfigSchema.Glass.OS4_REFLECTION_STRENGTH,
        ).map(::softOption)),
        LiquidSpecGroup("柔光 · 反射补光", listOf(
            ConfigSchema.Glass.OS4_REFLECTION_LIGHTEN,
        ).map(::softOption)),
        LiquidSpecGroup("柔光 · 方向光", listOf(
            ConfigSchema.Glass.OS4_DIRECTIONAL_ANGLE_RANGE,
            ConfigSchema.Glass.OS4_DIRECTIONAL_INTENSITY,
            ConfigSchema.Glass.OS4_DIRECTIONAL_OPPOSITE_INTENSITY,
        ).map(::softOption)),
        LiquidSpecGroup("柔光 · 方向光位置", listOf(
            ConfigSchema.Glass.PRISMAL_LIGHT_DIR_X,
            ConfigSchema.Glass.PRISMAL_LIGHT_DIR_Y,
            ConfigSchema.SoftGlass.OS4_LIGHT_Z,
        ).map { key ->
            if (key.name().startsWith(ConfigSchema.SoftGlass.KEY_PREFIX)) option(key)
            else softOption(key)
        }),
        LiquidSpecGroup("柔光 · 背景取样", listOf(
            ConfigSchema.SoftGlass.OS4_BACKGROUND_BLUR_RADIUS,
            ConfigSchema.SoftGlass.OS4_BACKGROUND_BLUR_MIX,
            ConfigSchema.Glass.PRISMAL_BACKDROP_SCALE_X,
            ConfigSchema.Glass.PRISMAL_BACKDROP_SCALE_Y,
        ).map { key ->
            if (key.name().startsWith(ConfigSchema.SoftGlass.KEY_PREFIX)) option(key)
            else softOption(key)
        }),
        LiquidSpecGroup("柔光 · 窄边缘光", listOf(
            ConfigSchema.SoftGlass.OS4_EDGE_POWER,
            ConfigSchema.SoftGlass.OS4_EDGE_AMBIENT,
            ConfigSchema.SoftGlass.OS4_EDGE_LIGHT_LENGTH,
        ).map(::option)),
        LiquidSpecGroup("柔光 · 暗部处理", listOf(
            ConfigSchema.SoftGlass.OS4_DARKER,
            ConfigSchema.SoftGlass.OS4_DARKER_LOW,
            ConfigSchema.SoftGlass.OS4_DARKER_HIGH,
        ).map(::option)),
        LiquidSpecGroup("柔光 · 背景颜色", listOf(
            ConfigSchema.SoftGlass.OS4_BACKGROUND_SATURATION,
            ConfigSchema.SoftGlass.OS4_BACKGROUND_BRIGHTNESS,
        ).map(::option)),
        LiquidSpecGroup("柔光 · 内层混合", listOf(
            ConfigSchema.SoftGlass.OS4_INNER_BOTTOM,
            ConfigSchema.SoftGlass.OS4_INNER_WHITE,
            ConfigSchema.SoftGlass.OS4_INNER_MIX,
        ).map(::option)),
        LiquidSpecGroup("柔光 · 亮度曲线", listOf(
            ConfigSchema.SoftGlass.OS4_LUMINANCE_AMOUNT,
            ConfigSchema.SoftGlass.OS4_LUMINANCE_C0,
            ConfigSchema.SoftGlass.OS4_LUMINANCE_C1,
        ).map(::option)),
        LiquidSpecGroup("柔光 · 亮度曲线系数", listOf(
            ConfigSchema.SoftGlass.OS4_LUMINANCE_C2,
            ConfigSchema.SoftGlass.OS4_LUMINANCE_C3,
            ConfigSchema.SoftGlass.OS4_BURN,
        ).map(::option)),
        LiquidSpecGroup("柔光 · 最终颜色", listOf(
            ConfigSchema.SoftGlass.OS4_COLOR_POWER,
            ConfigSchema.SoftGlass.OS4_UNSHADE,
        ).map(::option)),
    )
    val groupedKeys = groups.flatMap { group -> group.specs.map(IntSpec::key) }
    require(groupedKeys.size == groupedKeys.toSet().size) {
        "Every soft-glass setting must appear in exactly one group"
    }
    require(groupedKeys.toSet() == softGlassSpecs.map(IntSpec::key).toSet()) {
        "Every visible soft-glass setting must belong to exactly one group"
    }
    groups
}


// Animation-page option values, reset summaries and configuration identities.
internal val animationWorkspaceVisibilitySpec = IntSpec(
    ConfigSchema.Animation.WORKSPACE_VISIBILITY,
    "工作区玻璃显隐",
    "ms",
    summary = "工作区玻璃淡入淡出时长；已加载的桌面 Hook 即时生效",
)
internal val animationAppReturnGlassFadeStartSpec = IntSpec(
    ConfigSchema.Animation.APP_RETURN_GLASS_FADE_START_BEFORE_END,
    "退出应用 · 渐显开始提前量",
    "ms",
    summary = "控制原生返回动画结束前多久开始渐显；0 = 动画结束时开始，已加载的桌面 Hook 即时生效",
)
internal val animationAppReturnGlassFadeDurationSpec = IntSpec(
    ConfigSchema.Animation.APP_RETURN_GLASS_FADE_DURATION,
    "退出应用 · 渐显持续时间",
    "ms",
    summary = "控制玻璃从开始渐显到完全显示的时长；0 = 到达开始时机后立即显示，已加载的桌面 Hook 即时生效",
)
internal val animationUnlockGlassFadeSpec = IntSpec(
    ConfigSchema.Animation.UNLOCK_GLASS_FADE,
    "解锁时工作区玻璃渐显",
    "ms",
    summary = "跟随 Launcher 原生解锁飞入动画末尾渐显；0 = 立即显示，修改后下次解锁生效",
)
internal val animationDockResizeSpec = IntSpec(
    ConfigSchema.Animation.DOCK_RESIZE,
    "Dock 尺寸变化",
    "ms",
    summary = "LiquidDock4 顺滑尺寸动画的时长；需关闭系统 Dock 尺寸过渡并开启 LiquidDock4 顺滑尺寸动画；重启桌面后生效",
)
internal val animationPressInSpec = IntSpec(
    ConfigSchema.Animation.PRESS_IN,
    "按压进入",
    "ms",
    summary = "LiquidDock4 玻璃按下反馈速度；已加载的桌面 Hook 即时生效",
)
internal val animationPressOutSpec = IntSpec(
    ConfigSchema.Animation.PRESS_OUT,
    "按压释放",
    "ms",
    summary = "LiquidDock4 玻璃松手恢复速度；已加载的桌面 Hook 即时生效",
)
internal val animationShortcutDismissSpec = IntSpec(
    ConfigSchema.Animation.SHORTCUT_POPUP_DISMISS_FADE,
    "快捷菜单退出渐隐",
    "ms",
    summary = "桌面快捷菜单关闭时 LiquidDock4 玻璃的快速淡出；已加载的桌面 Hook 即时生效",
)
internal val animationSecurityCenterExitSpec = IntSpec(
    ConfigSchema.Animation.SECURITY_CENTER_EXIT_FADE,
    "安全中心退出渐隐",
    "ms",
    summary = "安全中心侧边栏与工具箱玻璃退出时的 LiquidDock4 淡出；已加载的安全中心 Hook 即时生效",
)
internal val animationSettingsPageSpec = IntSpec(
    ConfigSchema.Animation.SETTINGS_PAGE,
    "GUI 页面切换",
    "ms",
    summary = "设置页面滑动与淡入淡出；下一次页面切换立即生效，无需重启",
)

