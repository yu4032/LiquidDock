package com.hellovoid.liquiddock.os4

import com.hellovoid.liquiddock.config.ConfigSchema
import com.hellovoid.liquiddock.WidgetComponentStore
import com.hellovoid.liquiddock.GlassEdgeEffects
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class Os4GlassConfigTest {
    @Test fun iconSizeOffsetRemainsSignedFractionalDpPerSide() {
        val key = ConfigSchema.Glass.ICON_SIZE_OFFSET.name()
        val enabled = ConfigSchema.Glass.ICON_GLASS.name()
        val base = mapOf<String, Any>(
            ConfigSchema.Glass.ENABLED.name() to true,
            enabled to true,
        )
        assertTrue(key in Os4MainScreenOptions.watchedKeys)
        assertTrue("${key}_tenths" in Os4MainScreenOptions.watchedKeys)
        for ((raw, tenths, dp) in listOf(
            Triple(40, 400, "40.0"),
            Triple(1, 13, "1.3"),
            Triple(0, 0, "0.0"),
            Triple(-1, -13, "-1.3"),
            Triple(-40, -400, "-40.0"),
        )) {
            val conf = Os4MainScreenOptions.fromPreferences(
                base + mapOf(key to raw, "${key}_tenths" to tenths),
            )!!
            assertTrue(conf.contains("glass_icon_size=$dp\n"))
        }
        assertTrue(Os4MainScreenOptions.fromPreferences(base + (key to -3))!!
            .contains("glass_icon_size=-3.0\n"))
        assertEquals(null, Os4MainScreenOptions.fromPreferences(base + ("${key}_tenths" to 401)))
        assertEquals(null, Os4MainScreenOptions.fromPreferences(base + ("${key}_tenths" to -401)))
        assertFalse(Os4MainScreenOptions.fromPreferences(
            base + mapOf(enabled to false, "${key}_tenths" to 13),
        )!!.contains("glass_icon_size="))
    }

    @Test fun allAppsPauseGlassIsWatchedAndSerializedWithEnabledDefault() {
        val key = ConfigSchema.Glass.OS4_WS_ALLAPPS_PAUSE_GLASS
        val base = mapOf<String, Any>(ConfigSchema.Glass.ENABLED.name() to true)
        assertTrue(key.uiDefault())
        assertTrue(Os4MainScreenOptions.watchedKeys.contains(key.name()))
        // Absent preferences are intentionally omitted; the native default is enabled.
        assertFalse(Os4MainScreenOptions.fromPreferences(base)!!.contains("prismal_ws_allapps_pause_glass="))
        assertTrue(Os4MainScreenOptions.fromPreferences(base + (key.name() to true))!!
            .contains("prismal_ws_allapps_pause_glass=1\n"))
        assertTrue(Os4MainScreenOptions.fromPreferences(base + (key.name() to false))!!
            .contains("prismal_ws_allapps_pause_glass=0\n"))
    }

    @Test fun componentEdgeFieldsPublishOnlyToChosenScopeAndResetInherits() {
        val base = mapOf<String, Any>(
            ConfigSchema.Glass.ENABLED.name() to true,
            ConfigSchema.Dock.ENABLED.name() to false,
            ConfigSchema.Glass.OUTER_SHADOW_RADIUS.name() to 5,
            ConfigSchema.Glass.BACKLIT_STRENGTH.name() to 20,
        )
        val edgeScopes = mapOf(
            GlassEdgeEffects.DOCK to "dock",
            GlassEdgeEffects.ICON to "icon",
            GlassEdgeEffects.WIDGET to "widget",
            GlassEdgeEffects.FOLDER to "large_folder",
            GlassEdgeEffects.POPUP to "popup",
        )
        val expectedSuffixes = setOf(
            "backlit_enabled=1", "backlit_width=1.2",
            "backlit_strength=0.5", "backlit_extent=0.5",
            "backlit_softness=0.5", "outer_shadow_enabled=1",
            "outer_shadow_radius=7.5", "outer_shadow_offset_y=3.0",
            "outer_shadow_r=50.0", "outer_shadow_g=50.0",
            "outer_shadow_b=50.0", "outer_shadow_a=50.0",
            "outer_shadow_light_follow=0.5",
        )
        for ((scope, nativeScope) in edgeScopes) {
            val overrides = buildMap<String, Any> {
                for (key in GlassEdgeEffects.KEYS) {
                    val local = GlassEdgeEffects.key(scope, key)
                    assertTrue(Os4MainScreenOptions.watchedKeys.contains(local))
                    if (key == ConfigSchema.Glass.OUTER_SHADOW_RADIUS) {
                        assertTrue(Os4MainScreenOptions.watchedKeys.contains(local + "_tenths"))
                        put(local + "_tenths", 75)
                    } else if (key == ConfigSchema.Glass.BACKLIT_WIDTH) {
                        put(local + "_tenths", 12)
                    } else if (key == ConfigSchema.Glass.OUTER_SHADOW_OFFSET_Y) {
                        put(local, 3)
                    } else if (key == ConfigSchema.Glass.OUTER_SHADOW_ENABLED ||
                        key == ConfigSchema.Glass.BACKLIT_ENABLED) {
                        put(local, true)
                    } else {
                        put(local, 50)
                    }
                }
            }
            val conf = Os4MainScreenOptions.fromPreferences(base + overrides)!!
            val prefix = "prismal_scope_${nativeScope}_"
            val actual = conf.lineSequence().filter { it.startsWith("prismal_scope_") }.toSet()
            assertEquals(expectedSuffixes.map { prefix + it }.toSet(), actual)
            assertTrue(conf.contains("prismal_outer_shadow_radius=5.0\n"))
            assertTrue(conf.contains("prismal_backlit_strength=0.2\n"))
            assertFalse(conf.contains("prismal_icon_outer_shadow_enabled="))
        }
        val local = GlassEdgeEffects.key(GlassEdgeEffects.FOLDER, ConfigSchema.Glass.OUTER_SHADOW_RADIUS)
        val unrelated = GlassEdgeEffects.key(GlassEdgeEffects.ICON, ConfigSchema.Glass.OUTER_SHADOW_RADIUS)
        val saved = base + mapOf(local to 8, "${local}_tenths" to 75, unrelated to 3)
        val resetKeys = LauncherPrismalScopes.edgeOverrideKeys("large_folder")
        val reset = Os4MainScreenOptions.fromPreferences(saved - resetKeys.toSet())!!
        assertFalse(reset.contains("prismal_scope_large_folder_"))
        assertTrue(reset.contains("prismal_scope_icon_outer_shadow_radius=3.0\n"))
        assertTrue(reset.contains("prismal_outer_shadow_radius=5.0\n"))
    }

    @Test fun glassOnlyUsesExistingGlobalSwitch() {
        val result=Os4MainScreenOptions.fromPreferences(mapOf(
            ConfigSchema.Glass.ENABLED.name() to true,
            ConfigSchema.Dock.ENABLED.name() to false,
            ConfigSchema.Glass.ICON_GLASS.name() to false,
            ConfigSchema.Glass.WIDGET_GLASS.name() to false,
        ))
        assertEquals(
            "hook_safety_enabled=0\nicon_size_enabled=0\nglass_enabled=1\n" +
                "shortcut_popup_glass=1\nshortcut_popup_dark_mode=1\n" +
                "large_folder_glass=1\nlarge_folder_corner=0.0\nlarge_folder_2x1_corner=0.0\nlarge_folder_native_outline=1\n" +
                "icon_size_percent=100\nend=1\n",
            result,
        )
    }
    @Test fun glassWithDefaultComponentFlagsPublishesIconAndWidgetSettings() {
        val result = Os4MainScreenOptions.fromPreferences(mapOf(
            ConfigSchema.Glass.ENABLED.name() to true,
            ConfigSchema.Dock.ENABLED.name() to false,
        ))
        assertEquals(
            "hook_safety_enabled=0\nicon_size_enabled=0\nglass_enabled=1\nglass_icons=1\n" +
                "glass_icon_size=0.0\nglass_icon_corner=0.0\nglass_widgets=1\nshortcut_popup_glass=1\nshortcut_popup_dark_mode=1\n" +
                "large_folder_glass=1\nlarge_folder_corner=0.0\nlarge_folder_2x1_corner=0.0\nlarge_folder_native_outline=1\n" +
                "icon_size_percent=100\nend=1\n",
            result,
        )
    }

    @Test fun popupGlassToggleAndScopedPrismalParamsPublish() {
        val blurKey = com.hellovoid.liquiddock.ScopedGlassOptics.key(
            com.hellovoid.liquiddock.ScopedGlassOptics.POPUP,
            ConfigSchema.Glass.BLUR,
        )
        val on = Os4MainScreenOptions.fromPreferences(mapOf(
            ConfigSchema.Glass.ENABLED.name() to true,
            ConfigSchema.Dock.ENABLED.name() to false,
            ConfigSchema.Glass.SHORTCUT_POPUP_GLASS.name() to true,
            blurKey to 24,
        ))
        assertTrue(on != null && on.contains("shortcut_popup_glass=1\n"))
        assertTrue("conf=$on", on != null && on.contains("prismal_scope_popup_blur=24"))

        val off = Os4MainScreenOptions.fromPreferences(mapOf(
            ConfigSchema.Glass.ENABLED.name() to true,
            ConfigSchema.Dock.ENABLED.name() to false,
            ConfigSchema.Glass.SHORTCUT_POPUP_GLASS.name() to false,
            ConfigSchema.Glass.SHORTCUT_POPUP_DARK_MODE.name() to true,
        ))
        assertTrue(off != null && !off.contains("shortcut_popup_glass=1\n"))
        assertTrue(off != null && off.contains("shortcut_popup_dark_mode=1\n"))
    }

    @Test fun widgetGlassCanTurnOffWithoutDiscardingIndependentHideSelections() {
        val selection = setOf("M2\tos4:demo:widget_2x2\thide")
        val enabled = mapOf<String, Any>(
            ConfigSchema.Dock.ENABLED.name() to false,
            ConfigSchema.Glass.ENABLED.name() to true,
            ConfigSchema.Glass.WIDGET_GLASS.name() to true,
            WidgetComponentStore.SELECTION_KEY to selection,
        )
        val on = Os4MainScreenOptions.fromPreferences(enabled)
        assertTrue(on != null && on.contains("glass_widgets=1\n"))
        assertTrue(on != null && on.contains("widget_overrides=1\n"))

        val off = Os4MainScreenOptions.fromPreferences(
            enabled + (ConfigSchema.Glass.WIDGET_GLASS.name() to false)
        )
        assertTrue(off != null && !off.contains("glass_widgets=1\n"))
        assertTrue(off != null && off.contains("widget_overrides=1\n"))

        val globalOff = Os4MainScreenOptions.fromPreferences(
            enabled + (ConfigSchema.Glass.ENABLED.name() to false)
        )
        assertTrue(globalOff != null && !globalOff.contains("glass_enabled=1\n"))
        assertTrue(globalOff != null && globalOff.contains("widget_overrides=1\n"))
    }

    @Test fun backgroundHidePausesWithGlassButIndependentTextHideRemains() {
        fun catalog(name: String, type: String, order: Int = 0, depth: Int = 0, area: Float = 0.95f) =
            WidgetComponentStore.parseCatalog(
                "M2\tos4:clock:widget_2x2\t$name\t${name}ScreenElement\tos4xml/0\t\t$type\t$order\t$depth\t$area\t0"
            )!!
        val background = catalog("Rectangle", "background")
        val backgroundImage = catalog("Image", "image")
        val text = catalog("Text", "text")
        assertFalse(Os4MamlHidePolicy.shouldApply(background, false))
        assertFalse(Os4MamlHidePolicy.shouldApply(backgroundImage, false))
        assertTrue(Os4MamlHidePolicy.shouldApply(text, false))
        assertTrue(Os4MamlHidePolicy.shouldApply(background, true))
    }

    @Test fun defaultDoesNotForceVendorMaterial() {
        val defaultConf=Os4MainScreenOptions.fromPreferences(emptyMap<String,Any>())
        assertTrue(defaultConf != null && !defaultConf.contains("glass_enabled=1"))
        assertEquals("",Os4MainScreenOptions.fromPreferences(mapOf(
            ConfigSchema.Glass.ENABLED.name() to false,
            ConfigSchema.Dock.ENABLED.name() to false,
            ConfigSchema.Glass.SHORTCUT_POPUP_DARK_MODE.name() to false,
        )))
        assertEquals("",Os4MainScreenOptions.fromPreferences(mapOf(
            ConfigSchema.Core.ENABLED.name() to false,
            ConfigSchema.Glass.ENABLED.name() to true,
        )))
    }
    @Test fun malformedGlassTypeClearsNativeSnapshot() {
        assertEquals(null,Os4MainScreenOptions.fromPreferences(mapOf(
            ConfigSchema.Glass.ENABLED.name() to "yes",
        )))
        assertTrue(Os4MainScreenOptions.watchedKeys.contains(ConfigSchema.Glass.ENABLED.name()))
    }

    @Test fun prismalGuiSettingsExportOnlyWhenPresentAndRejectOutOfRange() {
        val conf = Os4MainScreenOptions.fromPreferences(mapOf(
            ConfigSchema.Dock.ENABLED.name() to false,
            ConfigSchema.Glass.ENABLED.name() to true,
            ConfigSchema.Glass.ICON_GLASS.name() to false,
            ConfigSchema.Glass.WIDGET_GLASS.name() to false,
            ConfigSchema.Glass.CONTINUOUS_CORNERS.name() to true,
            "${ConfigSchema.Glass.BLUR.name()}_tenths" to 35,
            ConfigSchema.Glass.IOR.name() to 160,
            ConfigSchema.Glass.PRISMAL_SHOW_NORMALS.name() to true,
            ConfigSchema.Glass.BACKLIT_ENABLED.name() to true,
        ))
        assertTrue(conf != null)
        assertTrue(conf!!.contains("prismal_continuous_corners=1\n"))
        assertTrue(conf.contains("prismal_blur=3.5\n"))
        assertTrue(conf.contains("prismal_ior=1.6\n"))
        assertTrue(conf.contains("prismal_show_normals=1\n"))
        assertTrue(conf.contains("prismal_backlit_enabled=1\n"))
        assertTrue(!conf.contains("soft_glass_enabled=1\n"))

        val softOn = Os4MainScreenOptions.fromPreferences(mapOf(
            ConfigSchema.Dock.ENABLED.name() to false,
            ConfigSchema.Glass.ENABLED.name() to true,
            ConfigSchema.Glass.SOFT_GLASS_ENABLED.name() to true,
        ))
        assertTrue(softOn != null && softOn.contains("soft_glass_enabled=1\n"))

        val invalidIor = Os4MainScreenOptions.fromPreferences(mapOf(
            ConfigSchema.Glass.ENABLED.name() to true,
            ConfigSchema.Glass.IOR.name() to 999,
        ))
        assertEquals(null, invalidIor)
    }
}
