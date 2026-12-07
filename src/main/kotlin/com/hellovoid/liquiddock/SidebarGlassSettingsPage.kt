package com.hellovoid.liquiddock

import android.content.SharedPreferences
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import com.hellovoid.liquiddock.config.ConfigKey
import com.hellovoid.liquiddock.config.ConfigSchema
import kotlin.math.roundToInt
import top.yukonga.miuix.kmp.basic.SmallTitle

/** Sidebar appearance only. Other Security Center pages keep their vendor material. */
@Composable
internal fun SidebarGlassSettingsPage(
    padding: PaddingValues,
    prefs: SharedPreferences,
    masterEnabled: Boolean,
) {
    val coreEnabled = masterEnabled && prefs.getBoolean(
        ConfigSchema.Glass.ENABLED.name(), ConfigSchema.Glass.ENABLED.uiDefault())
    val enableKey = ConfigSchema.Glass.SECURITY_CENTER_GLASS.name()
    var featureEnabled by remember { mutableStateOf(prefs.getBoolean(
        enableKey, ConfigSchema.Glass.SECURITY_CENTER_GLASS.uiDefault())) }
    val extraPanelsKey = ConfigSchema.Glass.SECURITY_CENTER_EXTRA_PANELS_GLASS.name()
    var extraPanelsEnabled by remember { mutableStateOf(prefs.getBoolean(
        extraPanelsKey, ConfigSchema.Glass.SECURITY_CENTER_EXTRA_PANELS_GLASS.uiDefault())) }
    var revision by remember { mutableIntStateOf(0) }
    val backgroundKeys = remember {
        SecurityCenterGlassPreferences.BACKGROUND_FIELDS.map {
            ThirdPartyGlassProfiles.key(SecurityCenterGlassPreferences.PROFILE_ID, it)
        }
    }
    val highlightKeys = remember {
        SecurityCenterGlassPreferences.HIGHLIGHT_FIELDS.map {
            ThirdPartyGlassProfiles.key(SecurityCenterGlassPreferences.PROFILE_ID, it)
        }
    }
    val basics = remember { basicScopeSpecs(ScopedGlassOptics.SIDEBAR) }
    val optics = scopedOpticalDescriptors
    val scopedKeys = remember {
        basics.map { it.key } + optics.map { ScopedGlassOptics.key(ScopedGlassOptics.SIDEBAR, it.config) }
    }
    val hasBackground = revision.let {
        backgroundKeys.any(prefs::contains) || scopedKeys.any {
            prefs.contains(it) || prefs.contains("${it}_tenths")
        }
    }
    var inheritBackground by remember { mutableStateOf(!hasBackground) }
    val enabled = coreEnabled && featureEnabled

    fun clearScopedBackground(e: SharedPreferences.Editor) {
        backgroundKeys.forEach { e.remove(it).remove("${it}_tenths") }
        scopedKeys.forEach { e.remove(it).remove("${it}_tenths") }
        e.remove(ScopedGlassOptics.normalsKey(ScopedGlassOptics.SIDEBAR))
    }

    fun resetBackground() {
        val e = prefs.edit()
        clearScopedBackground(e)
        e.apply()
        inheritBackground = true
        revision++
    }

    fun resetLighting() {
        val e = prefs.edit()
        highlightKeys.forEach { e.remove(it) }
        e.apply()
        revision++
    }

    fun resetAll() {
        val e = prefs.edit()
        clearScopedBackground(e)
        highlightKeys.forEach { e.remove(it) }
        e.apply()
        inheritBackground = true
        revision++
    }

    @Composable
    fun backgroundValue(
        field: String,
        title: String,
        fallback: ConfigKey<Int>,
        min: Float,
        max: Float,
        suffix: String = "",
        decimal: Boolean = false,
    ) {
        val key = ThirdPartyGlassProfiles.key(SecurityCenterGlassPreferences.PROFILE_ID, field)
        val inherited = prefs.all[fallback.name()]
        val base = when {
            fallback.name() == ConfigSchema.Glass.BLUR.name()
                    && prefs.contains("${fallback.name()}_tenths") ->
                (prefs.all["${fallback.name()}_tenths"] as? Number)?.toFloat()?.div(10f)
                    ?: fallback.uiDefault().toFloat()
            inherited is Number -> inherited.toFloat()
            else -> fallback.uiDefault().toFloat()
        }
        var value by remember(key, revision) {
            mutableFloatStateOf((prefs.all[key] as? Number)?.toFloat() ?: base)
        }
        SliderPreference(
            value = value.coerceIn(min, max),
            onValueChange = {
                val next = it.coerceIn(min, max)
                value = next
                if (decimal) prefs.edit().putFloat(key, next).apply()
                else prefs.edit().putInt(key, next.roundToInt()).apply()
            },
            title = title,
            summary = if (prefs.contains(key)) "侧边栏独立设置" else "继承全局",
            valueText = if (decimal) "${value} $suffix" else "${value.roundToInt()} $suffix",
            valueTextForPreview = { "${it.roundToInt()} $suffix" },
            enabled = enabled && !inheritBackground,
            valueRange = min..max,
            snapIncrement = if (decimal) 0.5f else 1f,
        )
    }

    @Composable
    fun profileHighlight(field: String, title: String, defaultValue: Boolean) {
        val key = ThirdPartyGlassProfiles.key(SecurityCenterGlassPreferences.PROFILE_ID, field)
        var checked by remember(key, revision) {
            mutableStateOf(prefs.getBoolean(key, defaultValue))
        }
        SwitchPreference(
            title = title,
            checked = checked,
            onCheckedChange = {
                checked = it
                prefs.edit().putBoolean(key, it).apply()
            },
            summary = if (prefs.contains(key)) "独立高光" else "侧边栏默认高光",
            enabled = enabled,
        )
    }

    LazyColumn(
        modifier = Modifier.fillMaxSize(),
        contentPadding = PaddingValues(
            top = padding.calculateTopPadding() + 8.dp,
            bottom = padding.calculateBottomPadding() + 24.dp,
        ),
        verticalArrangement = Arrangement.spacedBy(8.dp),
    ) {
        item { PageHeader(
            "侧边栏玻璃",
            "默认仅替换侧边栏本体 Dock 材质；如需同时替换展开的全部应用页与游戏/视频工具箱，可在下方单独开启。",
        ) }
        item { SmallTitle("功能") }
        item {
            SettingsCard {
                SwitchPreference(
                    title = "侧边栏玻璃",
                    summary = "关闭后使用安全中心原生材质",
                    checked = featureEnabled,
                    onCheckedChange = {
                        featureEnabled = it
                        prefs.edit().putBoolean(enableKey, it).apply()
                    },
                    enabled = coreEnabled,
                )
                SwitchPreference(
                    title = "替换全部应用与工具箱材质",
                    summary = "默认仅替换侧边栏本体 Dock；开启后同时接管展开的全部应用页与游戏/视频工具箱",
                    checked = extraPanelsEnabled,
                    onCheckedChange = {
                        extraPanelsEnabled = it
                        prefs.edit().putBoolean(extraPanelsKey, it).apply()
                    },
                    enabled = enabled,
                )
            }
        }
        item { SmallTitle("背景") }
        item {
            SettingsCard {
                SwitchPreference(
                    title = "继承全局背景",
                    summary = "关闭后可以单独调整；打开后清除全部侧边栏背景覆盖",
                    checked = inheritBackground,
                    onCheckedChange = {
                        inheritBackground = it
                        if (it) resetBackground()
                    },
                    enabled = enabled,
                )
            }
        }
        val scopedEnabled = enabled && !inheritBackground
        basics.take(1).forEach { b ->
            item(key = b.key) {
                SettingsCard {
                    ScopedGlassSlider(
                        prefs = prefs,
                        key = b.key,
                        fallback = b.fallback,
                        title = b.title,
                        unit = b.unit,
                        enabled = scopedEnabled,
                        generation = revision,
                        decimal = b.fallback.storageMode() == ConfigKey.StorageMode.DP_TENTHS,
                    )
                }
            }
        }
        item { SmallTitle("玻璃染色（保留纹理）") }
        basics.drop(1).forEach { b ->
            item(key = b.key) {
                SettingsCard {
                    ScopedGlassSlider(
                        prefs = prefs,
                        key = b.key,
                        fallback = b.fallback,
                        title = b.title,
                        unit = b.unit,
                        enabled = scopedEnabled,
                        generation = revision,
                        decimal = false,
                    )
                }
            }
        }
        liquidAllGroups.forEach { group ->
            val section = group.specs.mapNotNull { spec ->
                optics.firstOrNull { it.config == spec.config }
            }
            if (section.isNotEmpty()) {
                item(key = "optical-heading:${group.title}") { SmallTitle(group.title) }
                section.forEach { d ->
                    item(key = ScopedGlassOptics.key(ScopedGlassOptics.SIDEBAR, d.config)) {
                        SettingsCard {
                            val key = ScopedGlassOptics.key(ScopedGlassOptics.SIDEBAR, d.config)
                            val sidebarDefault = when (d.config) {
                                ConfigSchema.Glass.CHROMATIC -> 0f
                                ConfigSchema.Glass.HIGHLIGHT_WIDTH -> 194f
                                ConfigSchema.Glass.OS4_EDGE_WIDTH_PX -> 3f
                                else -> null
                            }
                            ScopedGlassSlider(
                                prefs = prefs,
                                key = key,
                                fallback = d.config,
                                title = d.title,
                                unit = d.unit,
                                enabled = scopedEnabled,
                                generation = revision,
                                decimal = d.config.storageMode() == ConfigKey.StorageMode.DP_TENTHS,
                                defaultOverride = sidebarDefault,
                            )
                        }
                    }
                }
            }
        }
        item {
            SettingsCard {
                val key = ThirdPartyGlassProfiles.key(
                    SecurityCenterGlassPreferences.PROFILE_ID, "corner_radius_dp")
                var radius by remember(key, revision) {
                    mutableFloatStateOf((prefs.all[key] as? Number)?.toFloat() ?: -1f)
                }
                SliderPreference(
                    value = radius,
                    onValueChange = {
                        radius = it.roundToInt().toFloat()
                        prefs.edit().putFloat(key, radius).apply()
                    },
                    title = "独立圆角",
                    summary = "−1 表示自动匹配原生圆角",
                    valueText = "${radius.roundToInt()} dp",
                    valueTextForPreview = { "${it.roundToInt()} dp" },
                    enabled = enabled && !inheritBackground,
                    valueRange = -1f..160f,
                    snapIncrement = 1f,
                )
            }
        }
        item { SmallTitle("背景采样（下次打开侧边栏生效）") }
        item { SettingsCard { backgroundValue("capture_scale_percent", "采样比例",
            ConfigSchema.Glass.PASSBLUR_CAPTURE_SCALE, 50f, 100f, "%") } }
        item { SettingsCard { backgroundValue("render_fps", "渲染帧率上限",
            ConfigSchema.Glass.PASSBLUR_RENDER_FPS, 0f, 60f, "Hz") } }
        item {
            SettingsCard {
                ArrowPreference(
                    title = "恢复默认（背景）",
                    summary = "清除模糊、色调、圆角与采样覆盖，重新跟随全局配置",
                    enabled = enabled && hasBackground,
                    onClick = ::resetBackground,
                )
            }
        }

        item { SmallTitle("Prismal 高光") }
        item { SettingsCard { profileHighlight("highlight_sky_haze",
            "Sky haze · 天空雾光", false) } }
        item { SettingsCard { profileHighlight("highlight_caustics",
            "Caustics · 焦散", false) } }
        item { SettingsCard { profileHighlight("highlight_press_glow",
            "Press glow · 按压辉光", true) } }

        item {
            SettingsCard {
                ArrowPreference(
                    title = "恢复默认（高光）",
                    summary = "只清除侧边栏高光覆盖；阴影和描边配置保持不变",
                    enabled = enabled,
                    onClick = ::resetLighting,
                )
            }
        }
        item {
            SettingsCard {
                ArrowPreference(
                    title = "恢复默认（全部）",
                    summary = "重置侧边栏背景与高光；不修改总开关、阴影和描边",
                    enabled = enabled,
                    onClick = ::resetAll,
                )
            }
        }
    }
}
