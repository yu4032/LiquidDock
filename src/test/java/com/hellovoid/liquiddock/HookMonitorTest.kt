package com.hellovoid.liquiddock

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class HookMonitorTest {

    private fun allEnabledConfig(masterEnabled: Boolean = true) = HookFeatureConfig(
        masterEnabled = masterEnabled,
        glassEnabled = true,
        iconGlassEnabled = true,
        widgetGlassEnabled = true,
        gridEnabled = true,
        iconSizeEnabled = true,
        bigFolderEnabled = true,
        widget1x1Enabled = true,
        dockEnabled = true,
        dividerEnabled = true,
        recentsBlurEnabled = true,
    )

    @Test
    fun parseStatusKeyValues_extractsPidAndFlags() {
        val parsed = parseStatusKeyValues(
            """
            pid=25282
            glass=1
            glass_icon_radius=0
            """.trimIndent(),
        )
        assertEquals("25282", parsed["pid"])
        assertEquals("1", parsed["glass"])
        assertEquals("0", parsed["glass_icon_radius"])
    }

    @Test
    fun evaluateHookMonitor_allActiveWhenStatusAndLogPresent() {
        val status = parseStatusKeyValues(
            """
            pid=25282
            glass=1
            glass_icons=1
            glass_icon_radius=1
            glass_widgets=1
            grid=1
            dock=1
            divider=1
            recents=1
            """.trimIndent(),
        )
        val bootLog = """
            100.123 home icons applied: scale=1.05
            100.200 OS4 big folder gate installed: 1
            100.210 OS4 big folder Pad bypass installed: patched=11
            100.300 OS4 widget 1x1<->2x2 menu installed=8/8
            100.305 widget resize: 1x1 enlarge enabled at 0x70cdc398ac
            100.310 MAML widget resource hook installed
        """.trimIndent()

        val snapshot = evaluateHookMonitor(allEnabledConfig(), status, bootLog)
        assertEquals(25282, snapshot.pid)
        assertTrue(snapshot.hasStatusFile)
        assertEquals(10, snapshot.enabledCount)
        assertEquals(10, snapshot.activeCount)
        assertEquals(0, snapshot.missingCount)
        assertEquals("Hook 已生效", snapshot.items.first { it.id == "big_folder" }.detail)
        assertEquals("Hook 已生效", snapshot.items.first { it.id == "widget_1x1" }.detail)
        assertEquals("Hook 已生效", snapshot.items.first { it.id == "glass_widgets" }.detail)
    }

    @Test
    fun evaluateHookMonitor_detectsMissingAndDisabledHooks() {
        val config = allEnabledConfig().copy(
            dividerEnabled = false,
            recentsBlurEnabled = false,
        )
        val status = parseStatusKeyValues(
            """
            pid=1234
            glass=1
            glass_icons=0
            glass_widgets=1
            grid=1
            dock=1
            divider=0
            recents=0
            """.trimIndent(),
        )
        val snapshot = evaluateHookMonitor(config, status, "")
        assertEquals(8, snapshot.enabledCount)
        assertEquals(HookProbeState.MISSING, snapshot.items.first { it.id == "glass_icons" }.state)
        assertEquals(HookProbeState.MISSING, snapshot.items.first { it.id == "big_folder" }.state)
        assertEquals(HookProbeState.DISABLED, snapshot.items.first { it.id == "divider" }.state)
        assertEquals(HookProbeState.DISABLED, snapshot.items.first { it.id == "recents" }.state)
    }

    @Test
    fun evaluateHookMonitor_marksAllPausedWhenMasterOff() {
        val snapshot = evaluateHookMonitor(allEnabledConfig(masterEnabled = false), emptyMap(), "")
        assertTrue(snapshot.items.all { it.state == HookProbeState.PAUSED })
        assertEquals(0, snapshot.activeCount)
    }

    @Test
    fun evaluateHookMonitor_statusZeroOverridesStaleBootLog() {
        val status = parseStatusKeyValues(
            """
            pid=25282
            glass=0
            divider=0
            folder_grid=0
            """.trimIndent(),
        )
        val staleBootLog = """
            OS4 glass pipeline installed
            divider: inner installed
            divider: bgPaint installed
            OS4 folder grid setup cols=5 rows=3 ready=1 installed=7
        """.trimIndent()
        val config = allEnabledConfig().copy(folderGridEnabled = true)
        val snapshot = evaluateHookMonitor(config, status, staleBootLog)
        assertEquals(HookProbeState.MISSING, snapshot.items.first { it.id == "glass" }.state)
        assertEquals(HookProbeState.MISSING, snapshot.items.first { it.id == "divider" }.state)
        assertEquals(HookProbeState.MISSING, snapshot.items.first { it.id == "folder_grid" }.state)
    }

    @Test
    fun evaluateHookMonitor_detectsStalePidWhenBootLogHasNewerPid() {
        val status = parseStatusKeyValues(
            """
            pid=1001
            glass=1
            patch_total=10
            patch_intact=10
            """.trimIndent(),
        )
        val bootLog = """
            100.000 native_init enter pid=1001
            200.000 native_init enter pid=2002
            200.100 OS4 glass pipeline installed
        """.trimIndent()
        val snapshot = evaluateHookMonitor(allEnabledConfig(), status, bootLog)
        val glass = snapshot.items.first { it.id == "glass" }
        assertEquals(HookProbeState.MISSING, glass.state)
        assertTrue(glass.detail.contains("状态已过期"))
    }

    @Test
    fun evaluateHookMonitor_detectsPatchDegradedAndMemlockEnomem() {
        val statusEnomem = parseStatusKeyValues(
            """
            pid=25282
            glass=1
            pin_locked=8
            pin_enomem=2
            pin_failed=0
            patch_total=10
            patch_intact=10
            """.trimIndent(),
        )
        val snapshotEnomem = evaluateHookMonitor(allEnabledConfig(), statusEnomem, "100.000 native_init enter pid=25282")
        assertEquals("Hook 已生效", snapshotEnomem.items.first { it.id == "glass" }.detail)

        val statusDegraded = parseStatusKeyValues(
            """
            pid=25282
            glass=1
            pin_locked=8
            pin_enomem=2
            pin_failed=0
            patch_total=10
            patch_intact=9
            """.trimIndent(),
        )
        val snapshotDegraded = evaluateHookMonitor(allEnabledConfig(), statusDegraded, "100.000 native_init enter pid=25282")
        assertTrue(snapshotDegraded.patchDegraded)
        val glassDegraded = snapshotDegraded.items.first { it.id == "glass" }
        assertEquals(HookProbeState.ACTIVE, glassDegraded.state)

        val statusPartialWdm = parseStatusKeyValues(
            """
            pid=25282
            widget_dark_mode=1
            widget_dark_mode_hooks=1
            widget_dark_mode_mask=1
            patch_total=10
            patch_intact=10
            """.trimIndent(),
        )
        val snapshotPartial = evaluateHookMonitor(
            allEnabledConfig().copy(widgetDarkModeEnabled = true),
            statusPartialWdm,
            "100.000 native_init enter pid=25282",
        )
        val wdmItem = snapshotPartial.items.first { it.id == "widget_dark_mode" }
        assertEquals(HookProbeState.DEGRADED, wdmItem.state)
        assertEquals(1, snapshotPartial.degradedCount)
        assertEquals("部分生效 (MAML)", wdmItem.detail)

        val snapshotLogPartial = evaluateHookMonitor(
            allEnabledConfig().copy(widgetDarkModeEnabled = true),
            emptyMap(),
            "100.000 native_init enter pid=25282\n100.100 widget_dark_mode installed: mask=0x1 maml=1 res=0/0 rv=0 rc=0 mat=0/3 pp_off=0x0",
        )
        val wdmLogItem = snapshotLogPartial.items.first { it.id == "widget_dark_mode" }
        assertEquals(HookProbeState.DEGRADED, wdmLogItem.state)
        assertEquals("部分生效 (MAML)", wdmLogItem.detail)
    }

    @Test
    fun evaluateHookMonitor_marksNewlyEnabledFeatureAsPendingRestartNotMissing() {
        val status = parseStatusKeyValues(
            """
            pid=25282
            glass=1
            boot_glass=1
            glass_icons=1
            boot_glass_icons=1
            glass_widgets=1
            boot_glass_widgets=1
            grid=1
            boot_grid=1
            home_icons=0
            boot_home_icons=0
            big_folder=0
            boot_big_folder=1
            widget_1x1=1
            boot_widget_1x1=1
            dock=1
            boot_dock=1
            divider=1
            boot_divider=1
            recents=1
            boot_recents=1
            workstation=1
            workstation_hooks=15
            boot_workstation=1
            """.trimIndent(),
        )
        val config = allEnabledConfig().copy(workstationEnabled = true)
        val snapshot = evaluateHookMonitor(config, status, "100.000 native_init enter pid=25282")

        val homeIcons = snapshot.items.first { it.id == "home_icons" }
        assertEquals(HookProbeState.PENDING_RESTART, homeIcons.state)
        assertEquals("新开启，重启桌面后生效", homeIcons.detail)

        val bigFolder = snapshot.items.first { it.id == "big_folder" }
        assertEquals(HookProbeState.MISSING, bigFolder.state)

        val ws = snapshot.items.first { it.id == "workstation" }
        assertEquals(HookProbeState.ACTIVE, ws.state)
        assertEquals("已生效 (15 个 Hook)", ws.detail)

        assertEquals(1, snapshot.pendingRestartCount)
        assertEquals(1, snapshot.missingCount)
    }
}
