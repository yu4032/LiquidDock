package com.hellovoid.liquiddock

import com.hellovoid.liquiddock.config.ConfigSchema
import org.junit.Assert.assertTrue
import org.junit.Assert.assertFalse
import org.junit.Test

class PhoneSettingsPolicyTest {
    @Test fun phoneRoutesStayAvailableAndTabletRoutesStayHidden() {
        (ROOT_PAGES + listOf(Page.Dock, Page.DockGeometry, Page.Recents, Page.SoftGlass,
            Page.SoftGlassComponents, Page.WidgetComponents, Page.GlassFolders)).forEach {
            assertTrue(it.name, PhoneSettingsPolicy.allows(it))
        }
        listOf(Page.Grid, Page.IconSize, Page.GridBasics, Page.GridLandscape, Page.GridPortrait,
            Page.Divider, Page.Workstation, Page.WorkstationDock, Page.WorkstationDesktop,
            Page.WorkstationAppsLandscape, Page.WorkstationAppsPortrait, Page.GlassMenus,
            Page.HandleMenuCustomization, Page.HandleMenuAll, Page.HandleMenuEdge).forEach {
            assertFalse(it.name, PhoneSettingsPolicy.allows(it))
        }
    }
    @Test fun searchAndDeclaredLinksFollowTheSamePolicy() {
        val declared = declaredSettingsPages { "resource:$it" }
        val catalog = settingsSearchCatalog({ "resource:$it" }, declared)
        val visible = catalog.filter(PhoneSettingsPolicy::allowsSearch)
        assertTrue(visible.any { it.page == Page.Dock })
        assertFalse(visible.any { !PhoneSettingsPolicy.allows(it.page) })
        assertFalse(PhoneSettingsPolicy.allowsSearch(SettingsSearchItem(Page.Dock, "mirror", "", ConfigSchema.Dock.HIDE_MIRROR_SHORTCUT.name())))
        assertFalse(PhoneSettingsPolicy.allowsSearch(SettingsSearchItem(Page.Recents, "workstation", "", wsAllAppsBlurSpec.key)))
        declared.values.filter { PhoneSettingsPolicy.allows(it.page) }.forEach { meta ->
            assertTrue(PhoneSettingsPolicy.visibleMeta(meta).blocks.filterIsInstance<SettingsBlock.Link>()
                .all { PhoneSettingsPolicy.allows(it.destination) })
        }
    }
}
