package com.hellovoid.liquiddock

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

/** Typed route/Cell contracts. Never scan production source to infer runtime behavior. */
class SettingsGuiOrganizationContractTest {
    private val declared get() = declaredSettingsPages { "resource:$it" }

    private val declaredRoutes = setOf(
        Page.SoftGlassMaterial, Page.SoftGlassColor, Page.SoftGlassLighting,
        Page.LiquidMaterial, Page.LiquidRefraction, Page.LiquidColor,
        Page.LiquidLighting, Page.LiquidShadow, Page.LiquidSampling,
        Page.DockGeometry,
        Page.GridLandscape, Page.GridPortrait,
        Page.WorkstationDock, Page.WorkstationDesktop, Page.WorkstationAppsLandscape, Page.WorkstationAppsPortrait,
        Page.Recents, Page.AnimationSystem, Page.GlassMenus,
    ) + glassEdgePageScopes.keys

    private val customRoutes = setOf(
        Page.Home, Page.LayoutHub, Page.GlassHub, Page.MoreHub, Page.ThemePalette,
        Page.Grid, Page.IconSize, Page.GridBasics, Page.Dock,
        Page.Divider, Page.Workstation, Page.SoftGlass, Page.SoftGlassComponents,
        Page.SoftGlassDock, Page.SoftGlassIcons, Page.SoftGlassWidgets, Page.SoftGlassLargeFolder,
        Page.Liquid, Page.SidebarEdge,
        Page.GlassComponents, Page.GlassIcons, Page.GlassWidgets, Page.GlassFolders,
        Page.DockGlassAll, Page.IconGlassAll, Page.WidgetGlassAll, Page.LargeFolderGlassAll, Page.PopupGlassAll,
        Page.HandleMenuCustomization, Page.HandleMenuAll,
        Page.ThirdPartyApps, Page.Gboard, Page.GboardAll, Page.WidgetComponents,
        Page.Data, Page.Logs, Page.About,
    )

    @Test fun componentEdgesExposeAllIndependentFieldsAndAreNavigable() {
        val os4 = SettingsAvailability(true)
        val globalLinks = declared.getValue(Page.GlassEdge).blocks.filterIsInstance<SettingsBlock.Link>()
        for ((page, scope) in mapOf(
            Page.DockEdge to GlassEdgeEffects.DOCK,
            Page.IconEdge to GlassEdgeEffects.ICON,
            Page.WidgetEdge to GlassEdgeEffects.WIDGET,
            Page.FolderEdge to GlassEdgeEffects.FOLDER,
            Page.PopupEdge to GlassEdgeEffects.POPUP,
        )) {
            val rows = declared.getValue(page).blocks.filterIsInstance<SettingsBlock.Row>()
            assertEquals(GlassEdgeEffects.KEYS.map { GlassEdgeEffects.key(scope, it) }.toSet(),
                rows.map { it.key }.toSet())
            assertTrue(rows.all { !it.os4Unavailable && it.scope == scope })
            assertTrue(os4.allows(page))
            assertTrue(globalLinks.any { it.destination == page })
        }
    }

    @Test fun everyPageHasExactlyOneDeclaredOrCustomGuiOwner() {
        assertEquals(declaredRoutes, declared.keys)
        assertTrue(declaredRoutes.intersect(customRoutes).isEmpty())
        assertEquals(Page.entries.toSet(), declaredRoutes + customRoutes)
        Page.entries.forEach { page ->
            val path = settingsPagePath(page)
            assertEquals(page, path.last())
            assertEquals(path.size, path.toSet().size)
        }
    }

    @Test fun allStaticCustomGlassRowsAreIndexedWithoutPhantomPreferences() {
        val customSearchPages = setOf(
            Page.GlassIcons, Page.GlassWidgets, Page.GlassFolders,
            Page.DockGlassAll, Page.IconGlassAll, Page.WidgetGlassAll, Page.LargeFolderGlassAll, Page.PopupGlassAll,
            Page.HandleMenuAll, Page.GboardAll,
            Page.HandleMenuCustomization, Page.Gboard, Page.IconSize, Page.GridBasics,
            Page.Divider,
        )
        val catalog = settingsSearchCatalog({ "resource:$it" }, declared)
        customSearchPages.forEach { page ->
            val rows = customGlassSearchRows(page)
            assertFalse("Missing custom catalog on $page", rows.isEmpty())
            assertEquals(rows.size, rows.map { it.key }.toSet().size)
            assertEquals(rows.map { it.key }.toSet(),
                catalog.filter { it.page == page && it.key != null }.map { it.key }.toSet())
            rows.forEach { row ->
                val ownerExists = when (page) {
                    Page.GlassFolders -> folderGlassFocusCell.containsKey(row.key)
                    Page.DockGlassAll, Page.IconGlassAll, Page.WidgetGlassAll, Page.LargeFolderGlassAll, Page.PopupGlassAll,
                    Page.HandleMenuAll, Page.GboardAll ->
                        row.key in customGlassSearchRows(page).map { it.key }
                    else -> customDenseFocusIndex(page, row.key) != null
                }
                assertTrue("Indexed setting without a navigable Cell: $page/${row.key}", ownerExists)
            }
        }
        // Dynamic widget entries use page-level navigation rather than inventing
        // stable keys for a changing set of runtime entries; WidgetComponents only
        // indexes its static action rows.
        assertEquals(setOf("widget_scan", "widget_export", "widget_import"),
            customGlassSearchRows(Page.WidgetComponents).map { it.key }.toSet())
    }

    @Test fun semanticGlassCellsHaveBoundedSizeAndExactlyOneOwner() {
        val groups = liquidAllGroups
        assertTrue(groups.all { it.specs.isNotEmpty() && it.specs.size <= 3 })
        val allKeys = groups.flatMap { it.specs.map(IntSpec::key) }
        assertEquals(allKeys.size, allKeys.toSet().size)
        assertEquals(liquidSpecs.map(IntSpec::key).toSet(), allKeys.toSet())
        assertEquals(FolderGlassCell.entries.map { it.id }, folderGlassCellOrder)
        assertEquals(folderGlassCellOrder.size, folderGlassCellOrder.toSet().size)
    }

    @Test fun os4ExposedPagesAreAllowedByAvailability() {
        val os4 = SettingsAvailability(os4Launcher = true)
        val exposed = buildList {
            softGlassEntries.forEach { add(it.page) }
            add(Page.SoftGlass)
            add(Page.SoftGlassComponents)
            add(Page.WidgetComponents)
            add(Page.Grid)
            add(Page.IconSize)
            add(Page.GridBasics)
            add(Page.GridLandscape)
            add(Page.GridPortrait)
            add(Page.Dock)
            add(Page.DockGeometry)
            add(Page.Divider)
            add(Page.Recents)
        }
        exposed.forEach { page ->
            assertTrue("OS4 exposed page $page must be allowed by SettingsAvailability", os4.allows(page))
        }
    }
}
