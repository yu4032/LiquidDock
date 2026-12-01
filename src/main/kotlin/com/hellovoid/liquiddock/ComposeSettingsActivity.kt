package com.hellovoid.liquiddock

import android.content.Context
import android.content.SharedPreferences
import android.os.Bundle
import android.widget.Toast
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.ui.Alignment
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import com.hellovoid.liquiddock.os4.Os4RootConfWriter
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.animation.AnimatedContent
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.animation.slideInHorizontally
import androidx.compose.animation.slideInVertically
import androidx.compose.animation.slideOutHorizontally
import androidx.compose.animation.slideOutVertically
import androidx.compose.animation.togetherWith
import androidx.compose.animation.core.tween
import androidx.compose.animation.core.Spring
import androidx.compose.animation.core.spring
import androidx.compose.animation.core.updateTransition
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.calculateEndPadding
import androidx.compose.foundation.layout.calculateStartPadding
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.setValue
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.input.nestedscroll.nestedScroll
import androidx.compose.ui.platform.LocalLayoutDirection
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.preference.PreferenceManager
import com.hellovoid.liquiddock.config.ConfigSchema
import top.yukonga.miuix.kmp.basic.Text
import top.yukonga.miuix.kmp.icon.MiuixIcons
import top.yukonga.miuix.kmp.icon.extended.GridView
import top.yukonga.miuix.kmp.icon.extended.Home
import top.yukonga.miuix.kmp.icon.extended.Image
import top.yukonga.miuix.kmp.icon.extended.Settings

// Shared controls and their keyed preference revisions live in SettingsControls.kt.

class ComposeSettingsActivity : SettingsActivity() {

    override fun onResume() {
        super.onResume()
        com.hellovoid.liquiddock.os4.Os4ConfigSync.syncIfLauncherChanged(this)
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        if (!isTaskRoot &&
            intent?.action == android.content.Intent.ACTION_MAIN &&
            intent.hasCategory(android.content.Intent.CATEGORY_LAUNCHER)
        ) {
            finish()
            return
        }
        enableEdgeToEdge()
        setContent {
            val themePrefs = remember { getSharedPreferences(SETTINGS_UI_PREFS, Context.MODE_PRIVATE) }
            val paletteState = rememberSettingsUiPalette(themePrefs)
            val palette = paletteState.value
            val controller = rememberSettingsUiThemeController(palette)
            val preferences = remember { PreferenceManager.getDefaultSharedPreferences(this) }
            val revisions = remember(preferences) { mutableStateMapOf<String, Int>() }
            DisposableEffect(preferences) {
                val listener = SharedPreferences.OnSharedPreferenceChangeListener { _, changed ->
                    if (changed != null) {
                        val key = changed.removeSuffix("_tenths")
                        revisions[key] = (revisions[key] ?: 0) + 1
                    }
                }
                preferences.registerOnSharedPreferenceChangeListener(listener)
                onDispose { preferences.unregisterOnSharedPreferenceChangeListener(listener) }
            }
            val availability = remember { SettingsAvailability.detect(this) }
            CompositionLocalProvider(
                LocalSettingsPreferenceRevisions provides revisions,
                LocalSettingsAvailability provides availability,
            ) {
                SettingsUiColorTheme(controller = controller, palette = palette) {
                    LiquidDockSettings(
                        activity = this,
                        selectedPalette = palette,
                        onPaletteSelected = { chosen ->
                            paletteState.value = chosen
                            themePrefs.edit()
                                .putString(SETTINGS_UI_THEME_PALETTE, chosen.persistedValue)
                                .apply()
                        },
                    )
                }
            }
        }
    }
}

// Route model and menu catalogs live in SettingsNavigationModel.kt.

@Composable
private fun LiquidDockSettings(
    activity: ComposeSettingsActivity,
    selectedPalette: SettingsUiPalette,
    onPaletteSelected: (SettingsUiPalette) -> Unit,
) {
    val prefs = remember { PreferenceManager.getDefaultSharedPreferences(activity) }
    val uiPrefs = remember {
        activity.getSharedPreferences(SETTINGS_UI_PREFS, Context.MODE_PRIVATE)
    }
    var uiGlassEnabled by remember {
        mutableStateOf(uiPrefs.getBoolean(SETTINGS_UI_GLASS_ENABLED, true))
    }
    val masterRevision = LocalSettingsPreferenceRevisions.current[ConfigSchema.Core.ENABLED.name()] ?: 0
    var masterEnabled by remember(masterRevision) {
        mutableStateOf(
            prefs.getBoolean(
                ConfigSchema.Core.ENABLED.name(),
                ConfigSchema.Core.ENABLED.uiDefault(),
            ),
        )
    }
    val availability = LocalSettingsAvailability.current
    val hookStatus = rememberOs4HookStatus(availability.isOs4Launcher())
    val layoutDirection = LocalLayoutDirection.current
    var page by rememberSaveable { mutableStateOf(Page.Home) }
    var navigationStack by rememberSaveable { mutableStateOf(ArrayList<String>()) }
    // Saved navigation from another Launcher build must never expose unsupported controls.
    val visiblePage = if (availability.allows(page)) page else Page.Home
    val root = isRootPage(visiblePage)
    var searchOpen by rememberSaveable { mutableStateOf(false) }
    var searchQuery by rememberSaveable { mutableStateOf("") }
    val declaredPages = remember(activity) { declaredSettingsPages(activity::getString) }
    val searchCatalog = remember(activity) { settingsSearchCatalog(activity::getString, declaredPages) }
    var searchFocusKey by rememberSaveable { mutableStateOf<String?>(null) }
    var searchFocusPage by rememberSaveable { mutableStateOf<String?>(null) }
    var searchFocusSequence by rememberSaveable { mutableStateOf(0) }

    fun closeSearch() {
        searchOpen = false
        searchQuery = ""
    }
    fun openSearch() {
        if (!root || searchOpen) return
        searchQuery = ""
        searchOpen = true
    }
    val selectedRootIndex = ROOT_PAGES.indexOf(visiblePage).coerceAtLeast(0)
    val rootIcons = listOf(
        MiuixIcons.Home,
        MiuixIcons.GridView,
        MiuixIcons.Image,
        MiuixIcons.Settings,
    )
    val restartScopeItems = listOf(
        RestartScopeItem("com.miui.home", "桌面", "com.miui.home"),
        RestartScopeItem("com.android.systemui", "系统界面", "com.android.systemui"),
        RestartScopeItem("com.miui.securitycenter", "安全中心", "com.miui.securitycenter"),
        RestartScopeItem("com.google.android.inputmethod.latin", "Gboard", "com.google.android.inputmethod.latin"),
        RestartScopeItem("com.android.quicksearchbox", "系统搜索", "com.android.quicksearchbox"),
    )
    var showRestartScopes by remember { mutableStateOf(false) }
    var selectedRestartScopes by remember {
        mutableStateOf(setOf("com.miui.home", "com.android.systemui"))
    }

    fun navigateTo(target: Page) {
        searchFocusKey = null
        if (!availability.allows(target) || target == visiblePage) return
        navigationStack = ArrayList(navigationStack).apply { add(visiblePage.name) }
        page = target
    }

    fun navigateBack() {
        searchFocusKey = null
        val index = navigationStack.indexOfLast { name ->
            runCatching { availability.allows(Page.valueOf(name)) }.getOrDefault(false)
        }
        val previous = if (index >= 0) Page.valueOf(navigationStack[index]) else Page.Home
        navigationStack = ArrayList(navigationStack.take(index.coerceAtLeast(0)))
        page = previous
    }

    fun selectRoot(target: Page) {
        if (!availability.allows(target)) return
        searchFocusKey = null
        navigationStack = arrayListOf()
        page = target
    }

    BackHandler(enabled = searchOpen || !root) {
        if (searchOpen) closeSearch() else navigateBack()
    }

    // One Transition owns search content AND bottom navigation. Android Compose
    // advances its child animations from the display-synchronized frame clock;
    // do not create separate timers, fixed-FPS loops or independent transitions.
    val searchTransition = updateTransition(searchOpen, label = "settings-search")
    val searchSlideSpec = remember {
        spring<IntOffset>(
            dampingRatio = Spring.DampingRatioNoBouncy,
            stiffness = Spring.StiffnessMediumLow,
        )
    }
    val searchFadeSpec = remember {
        spring<Float>(
            dampingRatio = Spring.DampingRatioNoBouncy,
            stiffness = Spring.StiffnessMediumLow,
        )
    }

    ModernSettingsScaffold(
        title = if (searchOpen) "搜索设置" else declaredPages[visiblePage]?.title
            ?: stringResource(visiblePage.titleRes),
        glassEnabled = uiGlassEnabled,
        showBack = searchOpen || !root,
        backLabel = stringResource(R.string.action_back),
        onBack = { if (searchOpen) closeSearch() else navigateBack() },
        actions = {
            if (!searchOpen) ModernTopActionButton(
                text = stringResource(R.string.action_restart_scopes),
                onClick = {
                    selectedRestartScopes = when (visiblePage) {
                        Page.Gboard -> setOf("com.google.android.inputmethod.latin")
                        Page.SidebarEdge -> setOf(
                            "com.miui.home",
                            "com.miui.securitycenter",
                        )
                        Page.AnimationSystem -> setOf("com.android.systemui")
                        Page.Home -> setOf("com.miui.home", "com.android.systemui")
                        else -> setOf("com.miui.home")
                    }
                    showRestartScopes = true
                },
            )
        },
        bottomBar = {
            if (root) {
                searchTransition.AnimatedVisibility(
                    visible = { !it },
                    enter = slideInVertically(
                        animationSpec = searchSlideSpec,
                        initialOffsetY = { it / 3 },
                    ) + fadeIn(searchFadeSpec),
                    exit = slideOutVertically(
                        animationSpec = searchSlideSpec,
                        targetOffsetY = { it / 3 },
                    ) + fadeOut(searchFadeSpec),
                ) {
                    ModernBottomNavigation(
                        labels = listOf(
                            stringResource(R.string.tab_overview),
                            stringResource(R.string.tab_layout),
                            stringResource(R.string.tab_glass),
                            stringResource(R.string.tab_more),
                        ),
                        icons = rootIcons,
                        selectedIndex = selectedRootIndex,
                        onSelected = { index -> selectRoot(ROOT_PAGES[index]) },
                    )
                }
            }
        },
        overlay = {
            RestartScopesDialog(
                visible = showRestartScopes,
                items = restartScopeItems,
                selected = selectedRestartScopes,
                onToggle = { id, checked ->
                    selectedRestartScopes = if (checked) {
                        selectedRestartScopes + id
                    } else {
                        selectedRestartScopes - id
                    }
                    if (prefs.getBoolean(
                            ConfigSchema.Debug.LOGGING.name(),
                            ConfigSchema.Debug.LOGGING.runtimeFallback(),
                        )
                    ) {
                        (activity.application as LiquidDockApp).logScopedRestart(
                            "UI_TOGGLE|$id|checked=$checked|selected=$selectedRestartScopes",
                        )
                    }
                },
                onDismiss = { showRestartScopes = false },
                onRestart = { confirmedSelection ->
                    showRestartScopes = false
                    // Submit the exact selection visible in the dialog, not a
                    // separately captured parent-page restart snapshot.
                    activity.restartHookScopes(confirmedSelection.toSet())
                },
            )
        },
    ) { padding ->
        searchTransition.AnimatedContent(
            modifier = Modifier.fillMaxSize(),
            transitionSpec = {
                // Both layers use one display-driven Transition and shared spring specs.
                (slideInVertically(
                    animationSpec = searchSlideSpec,
                    initialOffsetY = { if (targetState) -it / 5 else it / 10 },
                ) + fadeIn(searchFadeSpec)) togetherWith
                    (slideOutVertically(
                        animationSpec = searchSlideSpec,
                        targetOffsetY = { if (targetState) it / 10 else -it / 5 },
                    ) + fadeOut(searchFadeSpec))
            },
        ) { showingSearch ->
            if (showingSearch) {
                SettingsSearchScreen(
                    padding = padding,
                    query = searchQuery,
                    onQueryChange = { searchQuery = it },
                    catalog = searchCatalog,
                    // Avoid opening the IME halfway through the page transition.
                    focusOnOpen = searchTransition.currentState && !searchTransition.isRunning,
                    onSelect = { item ->
                        closeSearch()
                        navigateTo(item.page)
                        searchFocusKey = item.key
                        searchFocusPage = item.page.name
                        searchFocusSequence++
                    },
                )
            } else {
                AnimatedContent(
                    targetState = visiblePage,
                    modifier = Modifier.fillMaxSize().then(
                        // Only the four bottom-navigation root pages may reveal search.
                        // Keep nested-scroll entirely off subpages, not merely disabled.
                        if (root && !searchOpen && !showRestartScopes) {
                            Modifier.nestedScroll(rememberSettingsPullDownSearch(::openSearch))
                        } else Modifier,
                    ),
                    transitionSpec = {
                        val duration = prefs.getInt(
                            ConfigSchema.Animation.SETTINGS_PAGE.name(),
                            ConfigSchema.Animation.SETTINGS_PAGE.uiDefault(),
                        ).coerceIn(0, 700)
                        if (targetState.ordinal > initialState.ordinal) {
                            (slideInHorizontally(tween(duration)) { it / 4 } + fadeIn(tween(duration))) togetherWith
                                    (slideOutHorizontally(tween(duration)) { -it / 6 } + fadeOut(tween(duration)))
                        } else {
                            (slideInHorizontally(tween(duration)) { -it / 4 } + fadeIn(tween(duration))) togetherWith
                                    (slideOutHorizontally(tween(duration)) { it / 6 } + fadeOut(tween(duration)))
                        }
                    },
                    label = "settings-page",
                ) { target ->
                val meta = declaredPages[target]
                // 只有柔光玻璃子页承载原生玻璃字段；其他声明式页面保留自己的设置项。
                val liquidNative = liquidNativeSections[target]
                val unhookedMessage = Os4HookHealth.detachedMessage(
                    target,
                    prefs,
                    hookStatus,
                    availability.isOs4Launcher(),
                )
                val renderTargetPage: @Composable (PaddingValues) -> Unit = { padding ->
                if (meta != null) DeclaredSettingsPage(
                    padding, meta, prefs, masterEnabled,
                    searchFocusKey?.takeIf { searchFocusPage == target.name }?.let {
                        SettingsFocusRequest(target, it, searchFocusSequence)
                    }, ::navigateTo,
                    nativeGlass = {
                        if (liquidNative != null) {
                            os4NativeGlassSettings(
                                prefs,
                                masterEnabled && prefs.getBoolean(
                                    ConfigSchema.Glass.ENABLED.name(),
                                    ConfigSchema.Glass.ENABLED.uiDefault(),
                                ),
                                liquidNative,
                            )
                        }
                    },
                    hideRows = liquidNative != null,
                ) else when (target) {
                    Page.Home -> HomePage(
                        padding,
                        prefs,
                        masterEnabled,
                        { masterEnabled = it },
                        ::navigateTo,
                    )
                    Page.LayoutHub -> HubPage(
                        padding,
                        "主屏幕、Dock、工作台与多任务布局",
                        layoutEntries,
                        ::navigateTo,
                    )
                    Page.GlassHub -> HubPage(
                        padding,
                        "玻璃材质、组件样式、动画与第三方应用外观",
                        glassEntries,
                        ::navigateTo,
                    )
                    Page.MoreHub -> MoreHubPage(
                        padding = padding,
                        open = ::navigateTo,
                    )

                    Page.Grid -> GridPage(padding, prefs, masterEnabled, ::navigateTo)
                    Page.IconSize -> IconSizePage(padding, prefs, masterEnabled,
                        searchFocusKey?.takeIf { searchFocusPage == Page.IconSize.name }
                            ?.let { SettingsFocusRequest(Page.IconSize, it, searchFocusSequence) })
                    Page.GridBasics -> GridBasicsPage(padding, prefs, masterEnabled,
                        searchFocusKey?.takeIf { searchFocusPage == Page.GridBasics.name }
                            ?.let { SettingsFocusRequest(Page.GridBasics, it, searchFocusSequence) })

                    Page.Dock -> DockPage(padding, prefs, masterEnabled, ::navigateTo)

                    Page.DockRecentBlacklist -> DockRecentBlacklistPage(padding, activity, prefs, masterEnabled)
                    Page.Divider -> DividerPage(padding, prefs, masterEnabled, searchFocusKey?.takeIf { searchFocusPage == Page.Divider.name }
                            ?.let { SettingsFocusRequest(Page.Divider, it, searchFocusSequence) })
                    Page.Workstation -> WorkstationPage(padding, prefs, masterEnabled, ::navigateTo)

                    Page.SoftGlass -> SoftGlassPage(padding, prefs, masterEnabled, ::navigateTo)
                    Page.SoftGlassDock -> SoftGlassScopedPage(
                        padding, prefs, masterEnabled,
                        title = stringResource(R.string.page_soft_glass_dock),
                        summary = "仅作用于 Dock 栏原生柔光玻璃；可应用全局基准或独立调节。",
                        customKey = ConfigSchema.Glass.OS4_DOCK_GLASS_CUSTOM,
                        overridesKey = ConfigSchema.Glass.OS4_DOCK_GLASS_OVERRIDES,
                    )
                    Page.SoftGlassIcons -> SoftGlassScopedPage(
                        padding, prefs, masterEnabled,
                        title = stringResource(R.string.page_soft_glass_icons),
                        summary = "仅作用于桌面图标原生柔光玻璃；可应用全局基准或独立调节。",
                        customKey = ConfigSchema.Glass.OS4_ICON_GLASS_CUSTOM,
                        overridesKey = ConfigSchema.Glass.OS4_ICON_GLASS_OVERRIDES,
                    )
                    Page.SoftGlassWidgets -> SoftGlassScopedPage(
                        padding, prefs, masterEnabled,
                        title = stringResource(R.string.page_soft_glass_widgets),
                        summary = "仅作用于桌面小组件原生柔光玻璃；可应用全局基准或独立调节。",
                        customKey = ConfigSchema.Glass.OS4_WIDGET_GLASS_CUSTOM,
                        overridesKey = ConfigSchema.Glass.OS4_WIDGET_GLASS_OVERRIDES,
                    )
                    Page.SoftGlassLargeFolder -> SoftGlassScopedPage(
                        padding, prefs, masterEnabled,
                        title = stringResource(R.string.page_soft_glass_large_folder),
                        summary = "仅作用于桌面大文件夹原生柔光玻璃；可应用全局基准或独立调节。",
                        customKey = ConfigSchema.Glass.OS4_LARGE_FOLDER_GLASS_CUSTOM,
                        overridesKey = ConfigSchema.Glass.OS4_LARGE_FOLDER_GLASS_OVERRIDES,
                    )
                    Page.SoftGlassComponents -> SoftGlassComponentsPage(
                        padding, prefs, masterEnabled, ::navigateTo,
                        searchFocusKey?.takeIf { searchFocusPage == Page.SoftGlassComponents.name }
                            ?.let { SettingsFocusRequest(Page.SoftGlassComponents, it, searchFocusSequence) },
                    )
                    Page.Liquid -> LiquidPage(padding, prefs, masterEnabled, ::navigateTo)

                    Page.SidebarEdge -> SidebarGlassSettingsPage(
                        padding, prefs, masterEnabled,
                    )

                    Page.GlassComponents -> GlassComponentsPage(padding, ::navigateTo)
                    Page.DockGlassAll -> ScopedGlassSettingsPage(
                        padding, prefs, masterEnabled, ScopedGlassOptics.DOCK, "Dock 栏",
                        searchFocus = searchFocusKey?.takeIf { searchFocusPage == Page.DockGlassAll.name }
                            ?.let { SettingsFocusRequest(Page.DockGlassAll, it, searchFocusSequence) },
                    )
                    Page.IconGlassAll -> ScopedGlassSettingsPage(
                        padding, prefs, masterEnabled, ScopedGlassOptics.ICON, "桌面图标",
                        searchFocus = searchFocusKey?.takeIf { searchFocusPage == Page.IconGlassAll.name }
                            ?.let { SettingsFocusRequest(Page.IconGlassAll, it, searchFocusSequence) },
                    )
                    Page.WidgetGlassAll -> ScopedGlassSettingsPage(
                        padding, prefs, masterEnabled, ScopedGlassOptics.WIDGET, "小部件",
                        searchFocus = searchFocusKey?.takeIf { searchFocusPage == Page.WidgetGlassAll.name }
                            ?.let { SettingsFocusRequest(Page.WidgetGlassAll, it, searchFocusSequence) },
                    )
                    Page.LargeFolderGlassAll -> ScopedGlassSettingsPage(
                        padding, prefs, masterEnabled, ScopedGlassOptics.LARGE_FOLDER, "大文件夹",
                        searchFocus = searchFocusKey?.takeIf { searchFocusPage == Page.LargeFolderGlassAll.name }
                            ?.let { SettingsFocusRequest(Page.LargeFolderGlassAll, it, searchFocusSequence) },
                    )
                    Page.GlassIcons -> GlassIconsPage(padding, prefs, masterEnabled, ::navigateTo,
                        searchFocusKey?.takeIf { searchFocusPage == Page.GlassIcons.name }
                            ?.let { SettingsFocusRequest(Page.GlassIcons, it, searchFocusSequence) })
                    Page.GlassWidgets -> GlassWidgetsPage(padding, prefs, masterEnabled, ::navigateTo,
                        searchFocusKey?.takeIf { searchFocusPage == Page.GlassWidgets.name }
                            ?.let { SettingsFocusRequest(Page.GlassWidgets, it, searchFocusSequence) })
                    Page.GlassFolders -> GlassFoldersPage(padding, prefs, masterEnabled,
                        ::navigateTo,
                        searchFocusKey?.takeIf { searchFocusPage == Page.GlassFolders.name }
                            ?.let { SettingsFocusRequest(Page.GlassFolders, it, searchFocusSequence) })

                    Page.HandleMenuCustomization -> HandleMenuGlassSettingsPage(
                        padding, prefs, masterEnabled,
                        onOpenAll = { navigateTo(Page.HandleMenuAll) },
                        onOpenEdge = { navigateTo(Page.HandleMenuEdge) },
                        searchFocus = searchFocusKey?.takeIf {
                            searchFocusPage == Page.HandleMenuCustomization.name
                        }?.let { SettingsFocusRequest(Page.HandleMenuCustomization, it, searchFocusSequence) },
                    )
                    Page.HandleMenuAll -> ScopedGlassSettingsPage(
                        padding, prefs, masterEnabled, ScopedGlassOptics.HANDLE_MENU, "应用顶部菜单",
                        searchFocus = searchFocusKey?.takeIf { searchFocusPage == Page.HandleMenuAll.name }
                            ?.let { SettingsFocusRequest(Page.HandleMenuAll, it, searchFocusSequence) },
                    )
                    Page.ShortcutPopupCustomization -> ShortcutPopupGlassSettingsPage(
                        padding, prefs, masterEnabled,
                        onOpenAll = { navigateTo(Page.ShortcutPopupAll) },
                        onOpenEdge = { navigateTo(Page.PopupEdge) },
                        searchFocus = searchFocusKey?.takeIf {
                            searchFocusPage == Page.ShortcutPopupCustomization.name
                        }?.let { SettingsFocusRequest(Page.ShortcutPopupCustomization, it, searchFocusSequence) },
                    )
                    Page.ShortcutPopupAll -> ScopedGlassSettingsPage(
                        padding, prefs, masterEnabled, ScopedGlassOptics.POPUP, "桌面快捷菜单",
                        searchFocus = searchFocusKey?.takeIf { searchFocusPage == Page.ShortcutPopupAll.name }
                            ?.let { SettingsFocusRequest(Page.ShortcutPopupAll, it, searchFocusSequence) },
                    )
                    Page.DialogCustomization -> DialogGlassSettingsPage(
                    padding, prefs, masterEnabled,
                    onOpenAll = { navigateTo(Page.DialogAll) },
                    onOpenEdge = { navigateTo(Page.DialogEdge) },
                    searchFocus = searchFocusKey?.takeIf {
                        searchFocusPage == Page.DialogCustomization.name
                    }?.let { SettingsFocusRequest(Page.DialogCustomization, it, searchFocusSequence) },
                )
                Page.DialogAll -> ScopedGlassSettingsPage(
                    padding, prefs, masterEnabled, ScopedGlassOptics.DIALOG, "桌面对话弹窗",
                        searchFocus = searchFocusKey?.takeIf { searchFocusPage == Page.DialogAll.name }
                            ?.let { SettingsFocusRequest(Page.DialogAll, it, searchFocusSequence) },
                )
                    Page.ThirdPartyApps -> ThirdPartyAppsPage(
                        padding = padding,
                        prefs = prefs,
                        masterEnabled = masterEnabled,
                        openGboard = { navigateTo(Page.Gboard) },
                    )
                    Page.Gboard -> GboardSettingsPage(
                    padding, prefs, masterEnabled, onOpenAll = { navigateTo(Page.GboardAll) },
                    searchFocus = searchFocusKey?.takeIf { searchFocusPage == Page.Gboard.name }
                        ?.let { SettingsFocusRequest(Page.Gboard, it, searchFocusSequence) },
                )
                Page.GboardAll -> ScopedGlassSettingsPage(
                    padding, prefs, masterEnabled, ScopedGlassOptics.GBOARD, "Gboard",
                        searchFocus = searchFocusKey?.takeIf { searchFocusPage == Page.GboardAll.name }
                            ?.let { SettingsFocusRequest(Page.GboardAll, it, searchFocusSequence) },
                )
                    Page.WidgetComponents -> WidgetComponentsPage(
                        padding, activity, prefs,
                        searchFocusKey?.takeIf { searchFocusPage == Page.WidgetComponents.name }
                            ?.let { SettingsFocusRequest(Page.WidgetComponents, it, searchFocusSequence) },
                    )
                    Page.LauncherHighlights -> LauncherHighlightsPage(padding, ::navigateTo)
                    Page.LauncherHighlightsCompact -> LauncherHighlightTogglePage(
                        padding, prefs, masterEnabled, compact = true,
                    )
                    Page.LauncherHighlightsLarge -> LauncherHighlightTogglePage(
                        padding, prefs, masterEnabled, compact = false,
                    )

                    Page.ThemePalette -> SettingsUiPalettePage(
                        padding = padding,
                        selected = selectedPalette,
                        onSelect = onPaletteSelected,
                        glassEnabled = uiGlassEnabled,
                        onGlassEnabledChange = { enabled ->
                            uiGlassEnabled = enabled
                            uiPrefs.edit()
                                .putBoolean(SETTINGS_UI_GLASS_ENABLED, enabled)
                                .apply()
                        },
                    )
                    Page.Data -> DataPage(padding, activity)
                    Page.Logs -> ModuleLogsPage(padding, activity, prefs)
                    Page.About -> AboutPage(padding, activity, prefs)
                    else -> error("Missing settings declaration for $target")
                }
                }
                if (unhookedMessage != null) {
                    Column(Modifier.fillMaxSize()) {
                        HookUnhookedBanner(
                            message = unhookedMessage,
                            modifier = Modifier.padding(top = padding.calculateTopPadding()),
                        )
                        renderTargetPage(
                            PaddingValues(
                                start = padding.calculateStartPadding(layoutDirection),
                                top = 0.dp,
                                end = padding.calculateEndPadding(layoutDirection),
                                bottom = padding.calculateBottomPadding(),
                            ),
                        )
                    }
                } else {
                    renderTargetPage(padding)
                }
                }
            }
        }
    }
}

@Composable
private fun HomePage(
    padding: PaddingValues,
    prefs: SharedPreferences,
    masterEnabled: Boolean,
    onMasterChanged: (Boolean) -> Unit,
    open: (Page) -> Unit,
) {
    LazyColumn(
        modifier = Modifier.fillMaxSize(),
        contentPadding = PaddingValues(
            top = padding.calculateTopPadding() + 8.dp,
            bottom = padding.calculateBottomPadding() + 28.dp,
        ),
        verticalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        item {
            ModernSectionLabel("状态")
            SettingsCard {
                BooleanSetting(
                    prefs,
                    ConfigSchema.Core.ENABLED,
                    stringResource(R.string.enable_liquiddock),
                    stringResource(R.string.enable_liquiddock_summary),
                ) { onMasterChanged(it) }
            }
        }
        item {
            ModernSectionLabel("监控台")
            HookMonitorCard(
                prefs = prefs,
                masterEnabled = masterEnabled,
                onOpenLogs = { open(Page.Logs) },
                modifier = Modifier.padding(horizontal = 14.dp),
            )
        }
        item { ModernSectionLabel("快捷入口") }
        overviewEntries.forEach { entry ->
            item {
                ModernFeatureCard(
                    title = stringResource(entry.titleRes),
                    summary = entry.summary,
                    onClick = { open(entry.page) },
                    modifier = Modifier.padding(horizontal = 14.dp),
                    page = entry.page,
                )
            }
        }
        item {
            ModernSurface(
                modifier = Modifier.padding(start = 14.dp, top = 4.dp, end = 14.dp),
            ) {
                Text(
                    text = if (masterEnabled) "LiquidDock4 正在运行" else "LiquidDock4 已暂停",
                    fontSize = 17.sp,
                    fontWeight = FontWeight.SemiBold,
                )
                Text(
                    text = if (masterEnabled) {
                        "可即时生效的外观设置会立即更新；需要重启的项目会在说明中明确标注。"
                    } else {
                        "LiquidDock4 已暂停，已保存的设置不会丢失。"
                    },
                    modifier = Modifier.padding(top = 6.dp),
                    fontSize = 12.sp,
                )
            }
        }
    }
}

@Composable
internal fun HubPage(
    padding: PaddingValues,
    summary: String,
    entries: List<HubEntry>,
    open: (Page) -> Unit,
) {
    LazyColumn(
        modifier = Modifier.fillMaxSize(),
        contentPadding = PaddingValues(
            top = padding.calculateTopPadding() + 8.dp,
            bottom = padding.calculateBottomPadding() + 28.dp,
        ),
        verticalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        item { PageHeader("", summary) }
        entries.forEach { entry ->
            item {
                ModernFeatureCard(
                    title = stringResource(entry.titleRes),
                    summary = entry.summary,
                    onClick = { open(entry.page) },
                    modifier = Modifier.padding(horizontal = 14.dp),
                    page = entry.page,
                )
            }
        }
    }
}

@Composable
private fun MoreHubPage(
    padding: PaddingValues,
    open: (Page) -> Unit,
) {
    val context = LocalContext.current
    var confirmClearWsAllApps by rememberSaveable { mutableStateOf(false) }
    var clearingWsAllApps by remember { mutableStateOf(false) }
    LazyColumn(
        modifier = Modifier.fillMaxSize(),
        contentPadding = PaddingValues(
            top = padding.calculateTopPadding() + 8.dp,
            bottom = padding.calculateBottomPadding() + 28.dp,
        ),
        verticalArrangement = Arrangement.spacedBy(10.dp),
    ) {
        item { PageHeader("", "设置界面、预设与开源许可") }
        item {
            var safeModeEnabled by remember { mutableStateOf(Os4SafeMode.isActive()) }
            SettingsCard {
                SwitchPreference(
                    checked = safeModeEnabled,
                    onCheckedChange = { enabled ->
                        val ok = if (enabled) Os4SafeMode.enter() else Os4SafeMode.exit()
                        if (ok) safeModeEnabled = enabled
                    },
                    title = "安全模式",
                    summary = "开启后下次重启桌面将跳过全部 Native Hook；关闭并重启桌面恢复正常",
                )
                ArrowPreference(
                    title = "清空工作台全部应用数据库",
                    summary = "清除工作台 AllApps 数据库与布局缓存并重启桌面（不影响普通模式桌面）",
                    enabled = !clearingWsAllApps,
                    onClick = { confirmClearWsAllApps = true },
                )
            }
        }
        moreEntries.forEach { entry ->
            item {
                ModernFeatureCard(
                    title = stringResource(entry.titleRes),
                    summary = entry.summary,
                    onClick = { open(entry.page) },
                    modifier = Modifier.padding(horizontal = 14.dp),
                    page = entry.page,
                )
            }
        }
    }
    AnimatedSettingsWindowDialog(
        show = confirmClearWsAllApps,
        title = "确认清空工作台全部应用数据库",
        onDismissRequest = { confirmClearWsAllApps = false },
    ) {
        Column(
            modifier = Modifier.fillMaxWidth().padding(horizontal = 12.dp, vertical = 8.dp),
            verticalArrangement = Arrangement.spacedBy(14.dp),
        ) {
            Text("将删除工作台 AllApps 数据库与布局缓存并重启桌面，下次进入工作台时自动重建。普通模式桌面布局不受影响。")
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(12.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Button(
                    onClick = { confirmClearWsAllApps = false },
                    modifier = Modifier.weight(1f),
                    minHeight = 42.dp,
                    insideMargin = PaddingValues(horizontal = 26.dp, vertical = 8.dp),
                ) {
                    Text("取消")
                }
                Button(
                    onClick = {
                        confirmClearWsAllApps = false
                        clearingWsAllApps = true
                        val appCtx = context.applicationContext
                        val handler = android.os.Handler(android.os.Looper.getMainLooper())
                        Thread {
                            val ok = Os4RootConfWriter.clearWorkstationAllAppsDb()
                            handler.post {
                                clearingWsAllApps = false
                                Toast.makeText(
                                    appCtx,
                                    if (ok) "已清空工作台全部应用数据库并重启桌面" else "清空失败，请检查 Root 权限",
                                    Toast.LENGTH_SHORT,
                                ).show()
                            }
                        }.start()
                    },
                    modifier = Modifier.weight(1f),
                    minHeight = 42.dp,
                    insideMargin = PaddingValues(horizontal = 26.dp, vertical = 8.dp),
                    destructive = true,
                ) {
                    Text("确认清空", color = Color.White)
                }
            }
        }
    }
}

// Grid settings and 4×2 widget preflight remain together in GridSettingsPages.kt.

// Dock, Workstation, Divider and Recents pages live in DockWorkstationSettingsPages.kt.

// Dock decoration controls live in DockDecorationSettingsPages.kt.
// Security Center sidebar, data management and notices live in SettingsUtilityPages.kt.
