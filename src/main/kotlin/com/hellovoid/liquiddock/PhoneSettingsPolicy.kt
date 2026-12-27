package com.hellovoid.liquiddock

import com.hellovoid.liquiddock.config.ConfigSchema

/** Phone edition routes only; native hook eligibility remains independent. */
internal object PhoneSettingsPolicy {
    private val supportedPages = setOf(
        Page.Home, Page.LayoutHub, Page.GlassHub, Page.MoreHub,
        Page.ThemePalette, Page.Data, Page.Logs, Page.About,
        Page.Liquid, Page.LiquidMaterial, Page.LiquidRefraction, Page.LiquidColor,
        Page.LiquidLighting, Page.LiquidShadow, Page.LiquidSampling, Page.GlassEdge,
        Page.GlassComponents, Page.SidebarEdge, Page.ThirdPartyApps, Page.Gboard,
        Page.GboardAll, Page.GboardEdge, Page.SearchboxEdge, Page.SecurityCenterEdge,
        Page.AnimationSystem, Page.Dock, Page.DockGeometry, Page.SoftGlass,
        Page.SoftGlassMaterial, Page.SoftGlassColor, Page.SoftGlassLighting, Page.SoftGlassComponents,
        Page.SoftGlassDock, Page.SoftGlassIcons, Page.SoftGlassWidgets, Page.SoftGlassLargeFolder,
        Page.WidgetComponents, Page.GlassIcons, Page.GlassWidgets, Page.GlassFolders,
        Page.DockGlassAll, Page.IconGlassAll, Page.WidgetGlassAll, Page.LargeFolderGlassAll,
        Page.PopupGlassAll, Page.DockEdge, Page.IconEdge, Page.WidgetEdge,
        Page.FolderEdge, Page.PopupEdge, Page.Recents,
    )

    fun allows(page: Page) = page in supportedPages

    // These preferences are not exposed by the phone edition.
    private val hiddenSearchKeys = setOf(
        wsAllAppsBlurSpec.key,
        ConfigSchema.Dock.HIDE_MIRROR_SHORTCUT.name(),
    )

    fun allowsSearch(item: SettingsSearchItem) =
        allows(item.page) && (item.key == null || item.key !in hiddenSearchKeys)

    fun visibleMeta(meta: SettingsMeta) = meta.copy(blocks = meta.blocks.filter {
        it !is SettingsBlock.Link || allows(it.destination)
    })
}
