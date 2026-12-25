package com.hellovoid.liquiddock

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class SettingsAvailabilityTest {
    private val os4 = SettingsAvailability(true)
    private val legacy = SettingsAvailability(false)

    @Test fun os4PortPagesAreNavigableForTestingWithoutBeingMarkedReady() {
        val testing = listOf(
            Page.Dock, Page.DockGeometry,
            Page.SoftGlass, Page.SoftGlassMaterial,
            Page.SoftGlassColor, Page.SoftGlassLighting,
            Page.SoftGlassComponents,
            Page.SoftGlassDock, Page.SoftGlassIcons, Page.SoftGlassWidgets, Page.SoftGlassLargeFolder,
            Page.WidgetComponents,
            Page.GlassIcons, Page.GlassWidgets, Page.GlassFolders,
            Page.DockGlassAll, Page.IconGlassAll, Page.WidgetGlassAll, Page.LargeFolderGlassAll, Page.PopupGlassAll,
            Page.DockEdge, Page.IconEdge, Page.WidgetEdge, Page.FolderEdge, Page.PopupEdge,
            Page.Recents,
        )
        testing.forEach {
            assertEquals("OS4 test route ${it.name}", PagePortState.TESTING, os4.status(it))
            assertTrue("Open for testing ${it.name}", os4.allows(it))
        }
    }

    @Test fun independentLauncherComponentEdgesAreOpenForTesting() {
        val edgePages = listOf(Page.DockEdge, Page.IconEdge, Page.WidgetEdge, Page.FolderEdge, Page.PopupEdge)
        edgePages.forEach {
            assertEquals("OS4 scoped edge route ${it.name}", PagePortState.TESTING, os4.status(it))
            assertTrue("Open for testing ${it.name}", os4.allows(it))
        }
    }

    @Test fun phoneOnlyEditionKeepsPadFeaturesUnavailable() {
        val unavailable = listOf(
            Page.Grid, Page.IconSize, Page.GridBasics, Page.GridLandscape, Page.GridPortrait,
            Page.Divider,
            Page.Workstation, Page.WorkstationDock, Page.WorkstationDesktop,
            Page.WorkstationAppsLandscape, Page.WorkstationAppsPortrait,
            Page.GlassMenus, Page.HandleMenuCustomization, Page.HandleMenuAll, Page.HandleMenuEdge,
        )
        unavailable.forEach {
            assertEquals("Unavailable on phone: ${it.name}", PagePortState.UNAVAILABLE, os4.status(it))
            assertFalse(os4.allows(it))
        }
    }

    @Test fun independentScopesAndSettingsChromeRemainReady() {
        val ready = listOf(
            Page.Home, Page.LayoutHub, Page.GlassHub, Page.MoreHub,
            Page.ThemePalette, Page.Data, Page.About,
            Page.Liquid, Page.LiquidMaterial, Page.LiquidRefraction, Page.LiquidColor,
            Page.LiquidLighting, Page.LiquidShadow, Page.LiquidSampling, Page.GlassEdge,
            Page.GlassComponents, Page.SidebarEdge,
            Page.ThirdPartyApps, Page.Gboard, Page.GboardAll, Page.GboardEdge,
            Page.SearchboxEdge, Page.SecurityCenterEdge,
            Page.AnimationSystem,
        )
        ready.forEach {
            assertEquals("OS4 available ${it.name}", PagePortState.READY, os4.status(it))
            assertTrue(os4.allows(it))
        }
    }

    @Test fun olderLauncherRetainsAllOriginalPages() {
        Page.entries.filter { it != Page.PopupEdge }.forEach {
            assertEquals("Launcher 4.50 ${it.name}", PagePortState.READY, legacy.status(it))
        }
        assertEquals(PagePortState.UNAVAILABLE, legacy.status(Page.PopupEdge))
        assertFalse(legacy.allows(Page.PopupEdge))
    }

    @Test fun futureRoutesFailClosedUnlessExplicitlyEnrolled() {
        assertEquals(PagePortState.TESTING, os4.status(Page.WidgetComponents))
        assertTrue(os4.allows(Page.WidgetComponents))
        assertEquals(PagePortState.TESTING, os4.status(Page.GlassFolders))
        assertTrue(os4.allows(Page.GlassFolders))
    }

    @Test fun availablePagesAreTheUnionOfReadyAndTesting() {
        Page.entries.forEach { page ->
            assertEquals(os4.status(page) != PagePortState.UNAVAILABLE, os4.allows(page))
        }
    }
}
