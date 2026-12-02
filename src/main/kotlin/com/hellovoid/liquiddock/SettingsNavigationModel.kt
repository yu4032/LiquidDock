package com.hellovoid.liquiddock

// One source of truth for settings routes and the stable hub menu catalogs.
// The Activity retains navigation history, back actions and page dispatch.
internal enum class Page(val titleRes: Int) {
    Home(R.string.app_name),
    LayoutHub(R.string.page_layout_hub),
    GlassHub(R.string.page_glass_hub),
    MoreHub(R.string.page_more_hub),
    ThemePalette(R.string.page_theme_palette),
    Logs(R.string.page_logs),

    Grid(R.string.page_grid),
    IconSize(R.string.page_icon_size),
    GridBasics(R.string.page_grid_basics),
    GridLandscape(R.string.page_grid_landscape),
    GridPortrait(R.string.page_grid_portrait),

    Dock(R.string.page_dock),
    DockBehavior(R.string.page_dock_behavior),
    DockGeometry(R.string.page_dock_geometry),
    DockRecentBlacklist(R.string.page_dock_recent_blacklist),
    Divider(R.string.page_divider),
    Workstation(R.string.page_workstation),
    WorkstationDock(R.string.page_workstation_dock),
    WorkstationDesktop(R.string.page_workstation_desktop),
    WorkstationAppsLandscape(R.string.page_workstation_apps_landscape),
    WorkstationAppsPortrait(R.string.page_workstation_apps_portrait),
    Recents(R.string.page_recents),

    SoftGlass(R.string.page_soft_glass),
    SoftGlassMaterial(R.string.page_soft_glass_material),
    SoftGlassColor(R.string.page_soft_glass_color),
    SoftGlassLighting(R.string.page_soft_glass_lighting),
    SoftGlassComponents(R.string.page_soft_glass_components),
    SoftGlassDock(R.string.page_soft_glass_dock),
    SoftGlassIcons(R.string.page_soft_glass_icons),
    SoftGlassWidgets(R.string.page_soft_glass_widgets),
    SoftGlassLargeFolder(R.string.page_soft_glass_large_folder),
    Liquid(R.string.page_liquid),
    LiquidMaterial(R.string.page_liquid_material),
    LiquidRefraction(R.string.page_liquid_refraction),
    LiquidColor(R.string.page_liquid_color),
    LiquidLighting(R.string.page_liquid_lighting),
    LiquidShadow(R.string.page_liquid_shadow),
    GlassEdge(R.string.page_glass_edge),
    DockEdge(R.string.page_glass_edge),
    IconEdge(R.string.page_glass_edge),
    WidgetEdge(R.string.page_glass_edge),
    FolderEdge(R.string.page_glass_edge),
    PopupEdge(R.string.page_glass_edge),
    HandleMenuEdge(R.string.page_glass_edge),
    DialogEdge(R.string.page_glass_edge),
    GboardEdge(R.string.page_glass_edge),
    SearchboxEdge(R.string.page_glass_edge),
    SecurityCenterEdge(R.string.page_glass_edge),
    SidebarEdge(R.string.page_sidebar_glass),
    LiquidSampling(R.string.page_liquid_sampling),

    GlassComponents(R.string.page_glass_components),
    DockGlassAll(R.string.page_dock_glass),
    IconGlassAll(R.string.page_glass_icons),
    WidgetGlassAll(R.string.page_glass_widgets),
    LargeFolderGlassAll(R.string.page_glass_folders),
    GlassIcons(R.string.page_glass_icons),
    GlassWidgets(R.string.page_glass_widgets),
    GlassFolders(R.string.page_glass_folders),
    GlassMenus(R.string.page_glass_menus),
    HandleMenuCustomization(R.string.page_handle_menu),
    HandleMenuAll(R.string.page_handle_menu),
    ShortcutPopupCustomization(R.string.page_shortcut_popup),
    ShortcutPopupAll(R.string.page_shortcut_popup),
    DialogCustomization(R.string.page_dialog_customization),
    ThirdPartyApps(R.string.page_third_party_apps),
    Gboard(R.string.page_gboard),
    GboardAll(R.string.page_gboard),
    DialogAll(R.string.page_dialog_customization),
    WidgetComponents(R.string.page_widget_components),
    LauncherHighlights(R.string.page_launcher_highlights),
    LauncherHighlightsCompact(R.string.page_launcher_highlights_compact),
    LauncherHighlightsLarge(R.string.page_launcher_highlights_large),

    AnimationSystem(R.string.page_animation_system),
    Data(R.string.page_data),
    About(R.string.page_about),
}

internal val ROOT_PAGES = listOf(Page.Home, Page.LayoutHub, Page.GlassHub, Page.MoreHub)

internal fun isRootPage(page: Page): Boolean = page in ROOT_PAGES

// Ordinary UI writes are mirrored to API101 Remote Preferences by LiquidDockApp's
// SharedPreferences listener. No per-control JSON/file/root synchronization exists.

// Settings option catalogs live in SettingsOptionSpecs.kt; navigation and rendering stay here.

internal data class HubEntry(
    val page: Page,
    val titleRes: Int,
    val summary: String,
)

internal val overviewEntries = listOf(
    HubEntry(Page.Dock, R.string.page_dock, "手机 Dock 玻璃背景、尺寸、位置与圆角"),
    HubEntry(Page.Liquid, R.string.page_liquid, "材质、折射、色彩、光照与采样性能"),
    HubEntry(Page.Grid, R.string.page_grid, "网格尺寸与横竖屏布局"),
)

internal val layoutEntries = listOf(
    HubEntry(Page.Grid, R.string.page_grid, "网格尺寸、大文件夹、小组件缩放与横竖屏间距"),
    HubEntry(Page.IconSize, R.string.page_icon_size, "统一调节工作区与所有应用页，独立调节普通/工作台 Dock 及大文件夹图标大小"),
    HubEntry(Page.Dock, R.string.page_dock, "手机 Dock 玻璃背景、尺寸、位置与圆角"),
    HubEntry(Page.Workstation, R.string.page_workstation, "工作台 Dock、所有应用布局与多分屏"),
)

internal val glassEntries = listOf(
    HubEntry(Page.Liquid, R.string.page_liquid, "液态玻璃材质与光学参数"),
    HubEntry(Page.GlassComponents, R.string.page_glass_components, "图标、小组件、文件夹与菜单外观"),
    HubEntry(Page.SoftGlass, R.string.page_soft_glass, "系统桌面原生柔光玻璃参数"),
    HubEntry(Page.SoftGlassComponents, R.string.page_soft_glass_components, "桌面图标与小组件柔光玻璃"),
    HubEntry(Page.Recents, R.string.page_recents, "多任务、文件夹、所有应用与菜单背景模糊"),
    HubEntry(Page.AnimationSystem, R.string.page_animation_system, "通知与控制中心顶部模糊、系统手势手柄联动"),
    HubEntry(Page.ThirdPartyApps, R.string.page_third_party_apps, "Gboard 等第三方应用适配"),
)

internal val moreEntries = listOf(
    HubEntry(Page.ThemePalette, R.string.page_theme_palette, "设置页面的动态色与固定主题配色"),
    HubEntry(Page.Data, R.string.page_data, "默认配置、导入与导出"),
    HubEntry(Page.Logs, R.string.page_logs, "诊断开关、实时日志查看、复制与导出"),
    HubEntry(Page.About, R.string.page_about, "第三方开源项目与许可"),
)

internal val gridEntries = listOf(
    HubEntry(Page.GridBasics, R.string.page_grid_basics, "大文件夹、小组件缩放、网格与文件夹行列"),
    HubEntry(Page.GridLandscape, R.string.page_grid_landscape, "横屏距离与页面指示器"),
    HubEntry(Page.GridPortrait, R.string.page_grid_portrait, "竖屏距离与页面指示器"),
)

internal val dockEntries = listOf(
    HubEntry(Page.DockBehavior, R.string.page_dock_behavior, "功能开关、尺寸动画与系统入口"),
    HubEntry(Page.DockGeometry, R.string.page_dock_geometry, "高度、宽度、圆角、间距与底部位置"),
    HubEntry(Page.DockRecentBlacklist, R.string.page_dock_recent_blacklist, "过滤最近程序，同时由后续候选补位"),
    HubEntry(Page.Divider, R.string.page_divider, "分隔线尺寸、位置、颜色与透明度"),
)

internal val workstationEntries = listOf(
    HubEntry(Page.WorkstationDock, R.string.page_workstation_dock, "任务栏模式、图标垂直偏移与玻璃圆角"),
    HubEntry(Page.WorkstationAppsLandscape, R.string.page_workstation_apps_landscape, "所有应用横屏水平与上下间距"),
    HubEntry(Page.WorkstationAppsPortrait, R.string.page_workstation_apps_portrait, "所有应用竖屏水平与上下间距"),
    HubEntry(Page.WorkstationDesktop, R.string.page_workstation_desktop, "工作台桌面横竖屏边距与指示器位置（默认同步普通桌面）"),
)

internal val softGlassEntries = listOf(
    HubEntry(Page.SoftGlassMaterial, R.string.page_soft_glass_material, "边缘宽度、厚度、折射率与反射偏移"),
    HubEntry(Page.SoftGlassColor, R.string.page_soft_glass_color, "颜色、透明度、背景模糊与亮度曲线"),
    HubEntry(Page.SoftGlassLighting, R.string.page_soft_glass_lighting, "光源方向、主光强度与环境反射"),
)

internal val softGlassScopeEntries = listOf(
    HubEntry(Page.SoftGlassDock, R.string.page_soft_glass_dock, "跟随全局基准或独立调节 Dock 栏玻璃"),
    HubEntry(Page.SoftGlassIcons, R.string.page_soft_glass_icons, "跟随全局基准或独立调节图标玻璃"),
    HubEntry(Page.SoftGlassWidgets, R.string.page_soft_glass_widgets, "跟随全局基准或独立调节小组件玻璃"),
    HubEntry(Page.SoftGlassLargeFolder, R.string.page_soft_glass_large_folder, "跟随全局基准或独立调节大文件夹玻璃"),
)

internal val liquidEntries = listOf(
    HubEntry(Page.LiquidMaterial, R.string.page_liquid_material, "模糊、厚度、透射率与亮度"),
    HubEntry(Page.LiquidRefraction, R.string.page_liquid_refraction, "折射、法线、穹顶与位移"),
    HubEntry(Page.LiquidColor, R.string.page_liquid_color, "底色、色散与鲜艳度"),
    HubEntry(Page.LiquidLighting, R.string.page_liquid_lighting, "高光、焦散、边缘反射与方向光"),
    HubEntry(Page.GlassEdge, R.string.page_glass_edge, "Prismal 外阴影与光学描边，仅液态玻璃开启时生效"),
    HubEntry(Page.LiquidShadow, R.string.page_liquid_shadow, "玻璃内部阴影颜色与柔和度"),
    HubEntry(Page.LiquidSampling, R.string.page_liquid_sampling, "静止采样分辨率与动画期着色优化"),
)

internal val componentEntries = listOf(
    HubEntry(Page.DockGlassAll, R.string.page_dock_glass, "独立调节 Dock 栏液态玻璃材质；未设置参数继承全局"),
    HubEntry(Page.GlassIcons, R.string.page_glass_icons, "桌面与 Dock 图标玻璃、独立材质、下采样、尺寸与圆角"),
    HubEntry(Page.GlassWidgets, R.string.page_glass_widgets, "小组件玻璃、独立材质、圆角与内部节点隐藏"),
    HubEntry(Page.GlassFolders, R.string.page_glass_folders, "大文件夹玻璃开关、独立材质与圆角"),
    HubEntry(Page.GlassMenus, R.string.page_glass_menus, "系统顶部菜单、快捷菜单与对话弹窗"),
    HubEntry(Page.SidebarEdge, R.string.page_sidebar_glass, "模糊、颜色、透明度、圆角与玻璃高光"),
)

internal val highlightEntries = listOf(
    HubEntry(Page.LauncherHighlightsCompact, R.string.page_launcher_highlights_compact, "天空雾光、焦散与按压辉光"),
    HubEntry(Page.LauncherHighlightsLarge, R.string.page_launcher_highlights_large, "小组件与大文件夹使用独立高光开关"),
)

// Animation option specs live in SettingsOptionSpecs.kt.

