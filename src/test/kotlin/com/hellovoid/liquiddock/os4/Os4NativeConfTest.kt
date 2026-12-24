package com.hellovoid.liquiddock.os4

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import com.hellovoid.liquiddock.config.ConfigSchema

class Os4NativeConfTest {
    @Test
    fun `stationary scale publishes only with Prismal material`() {
        val overrideKey = ConfigSchema.Glass.DISABLE_STATIONARY_DOWNSAMPLE.name()
        val scaleKey = ConfigSchema.Glass.STATIONARY_SAMPLING_SCALE.name()
        assertTrue(Os4MainScreenOptions.watchedKeys.contains(scaleKey))
        assertTrue(Os4MainScreenOptions.watchedKeys.contains(overrideKey))
        for (liquid in listOf(true, false)) {
            val base = mapOf<String, Any>(
                ConfigSchema.Core.ENABLED.name() to true,
                ConfigSchema.Glass.ENABLED.name() to liquid,
                ConfigSchema.Glass.SOFT_GLASS_ENABLED.name() to !liquid,
                overrideKey to true,
            )
            val legacy = Os4MainScreenOptions.fromPreferences(base)!!
            if (!liquid) {
                val soft = Os4MainScreenOptions.fromPreferences(base + (scaleKey to 65))!!
                assertTrue(soft.contains("soft_glass_enabled=1\n"))
                assertFalse(soft.contains("prismal_stationary_sampling_scale="))
                assertFalse(soft.contains("prismal_disable_stationary_downsample="))
                continue
            }
            assertTrue(legacy.contains("prismal_disable_stationary_downsample=1\n"))
            assertFalse(legacy.contains("prismal_stationary_sampling_scale="))
            for (percent in listOf(25, 65, 100)) {
                val conf = Os4MainScreenOptions.fromPreferences(base + (scaleKey to percent))!!
                assertTrue(conf.contains("prismal_disable_stationary_downsample=1\n"))
                assertTrue(conf.contains("prismal_stationary_sampling_scale=${percent / 100.0}\n"))
                assertFalse(conf.contains("prismal_scope_icon_stationary_sampling_scale="))
            }
            val disabled = Os4MainScreenOptions.fromPreferences(base + mapOf(overrideKey to false, scaleKey to 65))!!
            assertTrue(disabled.contains("prismal_disable_stationary_downsample=0\n"))
            assertTrue(disabled.contains("prismal_stationary_sampling_scale=0.65\n"))
            assertNull(Os4MainScreenOptions.fromPreferences(base + (scaleKey to 24)))
            assertNull(Os4MainScreenOptions.fromPreferences(base + (scaleKey to 101)))
        }
    }

    @Test
    fun `7x4 snapshot is LF terminated and fail closed`() {
        assertEquals(
            "grid_cols=7\ngrid_rows=4\nend=1\n",
            Os4NativeConfPublisher.buildConf(7, 4),
        )
    }

    @Test
    fun `invalid ranges publish nothing`() {
        assertNull(Os4NativeConfPublisher.buildConf(1, 4))
        assertNull(Os4NativeConfPublisher.buildConf(11, 4))
        assertNull(Os4NativeConfPublisher.buildConf(7, 1))
        assertNull(Os4NativeConfPublisher.buildConf(7, 11))
    }

    @Test
    fun `10x10 snapshot is supported`() {
        assertEquals(
            "grid_cols=10\ngrid_rows=10\nend=1\n",
            Os4NativeConfPublisher.buildConf(10, 10),
        )
    }

    @Test
    fun `workstation desktop mode and margins trigger snapshot publication`() {
        val watched = Os4MainScreenOptions.watchedKeys
        assertTrue(watched.contains(ConfigSchema.Workstation.DESKTOP_SYNC_NORMAL.name()))
        listOf(
            ConfigSchema.Workstation.DESKTOP_LANDSCAPE_HORIZONTAL_OFFSET,
            ConfigSchema.Workstation.DESKTOP_LANDSCAPE_TOP_SPACING,
            ConfigSchema.Workstation.DESKTOP_LANDSCAPE_BOTTOM_SPACING,
            ConfigSchema.Workstation.DESKTOP_LANDSCAPE_INDICATOR_Y,
            ConfigSchema.Workstation.DESKTOP_PORTRAIT_HORIZONTAL_OFFSET,
            ConfigSchema.Workstation.DESKTOP_PORTRAIT_TOP_SPACING,
            ConfigSchema.Workstation.DESKTOP_PORTRAIT_BOTTOM_SPACING,
            ConfigSchema.Workstation.DESKTOP_PORTRAIT_INDICATOR_Y,
        ).forEach { key ->
            assertTrue(key.name(), watched.contains(key.name()))
            assertTrue("${key.name()}_tenths", watched.contains("${key.name()}_tenths"))
        }
    }

    @Test
    fun `prevent stretch preference is watched and published to native config`() {
        val key = ConfigSchema.Grid.PREVENT_WIDGET_STRETCH.name()
        assertTrue(Os4MainScreenOptions.watchedKeys.contains(key))

        val conf = Os4MainScreenOptions.fromPreferences(
            mapOf(ConfigSchema.Core.ENABLED.name() to true, key to true),
        )

        assertTrue(conf?.contains("widget_prevent_stretch=1\n") == true)
        val disabled = Os4MainScreenOptions.fromPreferences(
            mapOf(ConfigSchema.Core.ENABLED.name() to true, key to false),
        )
        assertFalse(disabled?.contains("widget_prevent_stretch=") == true)
    }
}
