package com.hellovoid.liquiddock.os4

import android.content.Context
import android.util.Log
import org.tukaani.xz.XZInputStream
import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.zip.ZipFile

/**
 * Decode Dart AOT .gnu_debugdata only in the LiquidDock app's background
 * config worker. Native hook safety checks validate targets at install time.
 */
internal object Os4GlassSymbols {
    private const val TAG = "LiquidDock-OS4Glass"
    private const val LIB = "lib/arm64-v8a/libapp.so"
    private const val MAX_XZ = 8 * 1024 * 1024
    private const val MAX_ELF = 16 * 1024 * 1024
    private val names = listOf(
        "BlurUtilities.isGlassMaterialSupported",
        "BlurUtilities.isHyperMaterialSupported",
        "BlurUtilities.isMaterialDisabled",
    )
    private val pipelineNames = listOf(
        "_DockGlassWidgetState._buildLightGlassFilter",
        "_DockGlassWidgetState._buildDarkGlassFilter",
        "ImageFilterCompat.glass",
        "GlassLightConfig.applyTo",
    )
    private val renderGateNames = listOf(
        "BlurUtilities.isBlurSupported",
        "BlurUtilities.isMamlBlurSupported",
        "BlurUtilities.isAnyMaterialActive",
        "BlurUtilities.isWidgetMaterialActive",
        "BlurUtilities.isThreeLayerBlurSupported",
        "BlurUtilities.isFolderBlurSupported",
        "WidgetMaterialUtils.isGlassOs4SupportedSync",
        "GlassPressHighlightWidget.isSupported",
        "_HyperMaterialWidgetState._computeEffective",
    )
    private const val PASS_BLUR_SUPPORTED = "PassBlurBackgroundLight.supported"
    private const val RECENTS_BLUR_RADIUS = "BlurLayerParams._getRecentBlurRadius"
    private const val RECENTS_HOME_HOLD_PARAMS = "BlurLayerParams.getHomeHoldParams"
    private val layoutSymbolNames = listOf(
        "LauncherModel.deleteItemDatabase",
        "LauncherModel.updateItemDatabase",
    )
    private const val HOME_MARGIN_CURRENT_CONFIG = "GridController.currentConfig"
    private const val FOLDER_CORNER_DRAG_TARGET = "FolderHelper.supportCornerDrag"
    private const val GETSTREAM_ADD_TARGET = "GetStream.add"
    private const val BEGIN_FRAME_TARGET = "PlatformDispatcher._beginFrame"
    private const val DRAW_FRAME_TARGET = "PlatformDispatcher._drawFrame"
    private const val GETX_FIND_TARGET = "GetInstance.find"
    private const val WS_DOCK_SCALE_TARGET = "HotseatLaptopModeHelper.wrapWithRunningFlag"
    private val folderPadBypassNamedTargets = listOf(
        "FolderSheetGetXController.onInit",
        "_FolderSheetState._buildPreviewAndSelector",
        "FolderSheetGetXController._scrollToSelectedFolderType",
        "FolderIconConvertSizeUtil.getFolderSpanYFromType",
        "FolderIconConvertSizeUtil.getFolderSpanXFromType",
        "FolderLayoutStrategy.calItemSize",
        "BigFolderCommonStrategy.calItemSize",
        "FolderIconWidget._buildPreviewContainer",
        "FolderPreviewContainer._buildOriginalPreview",
        "CellLayoutGetxController._isPadSwapMode",
    )
    private val folderPadTitleClosureCallees = listOf(
        "GridController.currentConfig",
        "FolderIconGetxController.putIfAbsent",
        "Utilities.isNoWordModel",
        "GridConfig.getTitleMarginTop",
    )
    private val folderPadAnimClosureCallees = listOf(
        "FolderIconGetxController.previewIconInfo",
        "FolderIconGetxController.largeIconNum",
        "FolderInfoModel.count",
        "FolderIconGetxController.getLayoutThresholdScale",
    )
    private val folderTitleVisClosureCallees = listOf(
        "FolderIconGetxController.getFolderPrefixColor",
        "FolderIconWidget._folderTitleTextStyle",
        "MediaQueryData.copyWith",
    )
    private val hotseatPadBuildClosureCallees = listOf(
        "HotSeatsConstants2._dockGridConfig",
        "HotseatLayoutCalculator.calculate",
        "_HotseatWidgetPadState._defaultIconSize",
    )
    private val wsDockScaleClosureCallees = listOf(
        "HotSeatsConstants2._dockGridConfig",
        "HotSeatsConstants2._isLaptopMode",
        "HotSeatsConstants2.calcScaledIconSize",
    )
    private val anchoredClosureCalleeNames = listOf(
        "Theme.of",
        "ShortCutCommonWidgetMixin.buildBackground",
        "HotSeatsConstants2.calcScaledIconSize",
        "AppLocalizations.of",
        "MiuiWidgetGetxController.buildAppWidgetView",
        "MiuiWidgetContainer._wrapPadHostViewWithFullSizeScale",
        "MamlWidgetGetxController.computeRoundedCornersRadius",
        "AppWidgetHostViewController.updateBlurState",
        "MiuiWidgetContainer._buildGlassLightWrapper",
    )
    private val folderPadBypassEndAnchors = mapOf(
        "FolderIconWidget._buildPreviewContainer" to
            "FolderIconGetxController.updateMeasuredDockFittedScale",
        "FolderPreviewContainer._buildOriginalPreview" to
            "FolderIconGetxController.getLayoutThresholdScale",
    )
    private val previewOwnerSymbolNames = listOf(
        "BackdropFilter.updateRenderObject",
        "BackdropFilter._getBackdropGroupKey",
        "_FolderGlassLightWidget.createState",
        "FolderBlurUtils.buildFolderGlass",
        "_GlassImageFilter._toNativeImageFilter",
        "_GlassImageFilter.nativeFilter",
    )
    private val dockRecentsSymbolNames = listOf(
        "HotSeatsConstants2.recommendMaxCount",
        "HotSeatsRecentsProvider._buildRecommendCellItems",
        "PendingUninstallManager.hasPending",
        "HotSeatsRecentsProvider._allAppsPendingUninstall",
    )
    private val dockInAppGestureSymbolNames = listOf(
        "GlobalHotseatWindowManager.isDockGestureEnabled",
        "AppState.handleEvent",
        "AppState._handleScroll",
        "AppState._handleRelease",
    )
    private val widgetResizeSymbolNames = listOf(
        "ValidSizeAdaptShortcutMenu.isValid",
        "ValidSizeAdaptShortcutMenu.supportSizeAdapt",
        "ShortcutMenuUtils._resolveWidgetMenuTitle",
        "WorkspaceGetxController.checkAppWidgetResizeFrameWhenDropOnOriginScreen",
        "CellLayoutGetxController.isLegalXY",
        "CellLayoutGetxController.isCellOccupiedExceptItem",
        "CellLayoutGetxController.showNoSpaceToast",
        "WidgetResizeFrameManager.addResizeFrame",
        "WidgetResizeFrameManager.commitWidgetResize",
        "ResizeFrameController.resizeWidgetIfNeeded",
        "allocateTwoByteString",
        "ValidSizeAdaptShortcutMenu.onItemClick",
        "IShortcutMenu.onItemClick",
        "_IconTitleWidgetShortcutMenuItemState.build",
        "CellLayoutGetxController.updateCellOccupiedMarks",
        "MamlWidgetInfoModel.copy",
        "WorkspaceGetxController.isMoveOverShortcutMenuMoveThreshold",
        "WorkspaceGetxController.getCellLayoutById",
        "CellLayoutGetxController.requestUpdateGridCells",
        "LauncherModelManager.updateItemDatabase",
    )
    private val widgetScaleSymbolNames = listOf(
        "MiuiWidgetContainer._wrapPadHostViewWithFullSizeScale",
        "MiuiWidgetContainer._buildPhoneWidgetContainer",
        "MiuiWidgetContainer._buildPadWidgetContainer",
        "MamlWidgetContainer._mamlWidget",
        "WidgetContainerWidget.wrapWithStackBackground",
        "MiuiWidgetManager.getDefaultOptionsForWidget",
        "MamlWidgetGetxController.getResizeScale",
        "MamlWidgetGetxController.pushUpdateScale",
        "WidgetContainerWidget.widgetContainerWidth",
        "WidgetContainerWidget.widgetContainerHeight",
        "WidgetContainerWidget.widgetTopPadding",
        "GridController.miuiWidgetPaddingTop",
        "WidgetContainerWidget.padSplitScaleContainer",
    )
    private val remoteViewsSymbolNames = listOf(
        "FlutterView.applyViewProperties",
        "FlutterView.background",
    )
    // [LEGACY-COMPAT] 旧版桌面（如 8.01.02.9261）getter 为 FlutterView.viewId / FlutterView.uniqueId，
    // 新版桌面 Dart AOT 合并为 FlutterView.<method>:get:viewId / :get:uniqueId；解析时同时兼容两种命名。
    private val remoteViewsExtraSymbolNames = listOf(
        "_FlutterTextViewState.build",
        "_FlutterTextClockState.build",
        "_ImageViewState.build",
        "FlutterView.visibility",
        "FlutterTextView.textColor",
        "FlutterTextViewController.setTextColor",
        "FlutterImageView.color",
        "FlutterView.viewId|FlutterView.*:get:viewId",
        "FlutterView.uniqueId|FlutterView.*:get:uniqueId",
        "FlutterView.parent",
        "FlutterView.layoutParams",
        "FlutterView.elevation",
        "FlutterView.appWidgetId|FlutterView.*:get:appWidgetId",
    )
    private val folderGridSymbolNames = listOf(
        "GridController.folderGridViewCol",
        "FolderGridViewGetxController.calGridWidth",
        "FolderGridViewGetxController.calGridHeight",
        "FolderGridView._buildScrollableGrid",
        "FolderGridViewGetxController.calGridViewportHeight",
    )
    private val folderSizeSymbolNames = listOf(
        "BigFolderCommonStrategy.calItemSize",
        "GridController.getMiuiWidgetSizeSpec",
        "FolderIconWidget._buildTitle",
    )
    private val folderCornerHandleSymbolNames = listOf(
        "_CornerDraggableWrapperState._cornerStartFromBody",
        "_CornerDraggableWrapperState._cornerTopLocal",
    )
    private val folderTitleAnimSymbolNames = listOf(
        "FolderClingGetxController.open",
        "FolderClingGetxController.startAnim",
        "FolderClingGetxController.bindFolderInfo",
        "FolderIconGetxController.setIsHideTitle",
        "FolderIconGetxController.get",
    )
    private val glassScopeSymbolSpecs = listOf(
        "_RecentsGlassWidgetState.build" to 16L,
        "_FolderGlassLightWidgetState.build" to 16L,
        "_GlassWidgetState._buildGlassFilter" to 16L,
        "_GlassWidgetState.build" to 1024L,
        "_ImageFilter.__initGlassV7\$Method\$FfiNative" to 16L,
    )
    private val widgetGlassSymbolNames = listOf(
        "MiuiAppWidgetInfoModel.initMiuiAttribute",
        "MiuiWidgetContainer._buildPadWidgetContainer",
        "MiuiWidgetContainer._buildPhoneWidgetContainer",
    )
    private val iconGlassSymbolNames = listOf(
        "ShortcutIconWidget.buildDesktopIcon",
        "ShortcutIconWidget.wrapWithFolderCreateAnim",
        "ShortcutIconWidget._addFolderBgAnim",
        "ProgressWaveWidget.snapSizeToPhysicalPixels",
        "HotseatLayerGetxControllerPadNew.loadDataCompleteVersion",
        "SfAnimConfig._checkSystemSupport",
    )
    private val dividerSymbolNames = listOf(
        "DividerItemFactory.build",
        "_BoxDecorationPainter._paintBackgroundColor",
    )
    private val homeOptSymbolNames = listOf(
        "PadRowColHandler.handle",
        "ComputePipeline.compute",
        "WidgetContainerWidget.widgetContainerWidth",
        "HotSeatsConstants2.calcScaledIconSize",
        "HotseatLayoutCalculator.calculate",
        "GridController.hotSeatsMarginBottom",
        "GlobalHotseatWindowManager.dockWindowHeight",
        "_HotseatWidgetPadState._recomputeDockBgParams",
        "_HotseatWidgetPadState._applyDiffWithAnimation",
        "_HotseatWidgetPadState._defaultIconSize",
        "GridController.gridHeight",
        "GridController.hotSeatsHeight",
        "_HotseatWidgetPadState.build",
        "WidgetResizeFrameManager.checkIfCanShowResizeFrame",
        "ResizeFrameController.canResizeVertically",
        "ResizeFrameController.canResizeHorizontally",
    )
    private val layoutExtraSymbolNames = listOf(
        "GridController._filterActiveGridConfig",
        "RustLibApiImpl.sse_encode_list_item_info",
        "ItemDataProcessor.processItems",
        "LayoutDropRuleForSwapPlaces.isLegalXY",
        "CellLayoutGetxController._usesNoVacantMode",
        "GridOccupancyController._processScreenList",
        "GridOccupancyController.onOrientationChanged",
    )
    private const val WIDGET_RESIZE_CLEAR_TARGET =
        "WorkspaceGetxController.clearWorkspaceGridCellState"
    private val workstationSymbolNames = listOf(
        "HotSeatsConstants2._isLaptopMode",
        "GridController.hotSeatsMarginBottom",
        "GridController.dockIconPaddingTop",
        "LaptopCellScreen.build",
        "LaptopWorkspaceGetxController.calIndicatorCenterPosition",
        "_DockLightContentState._buildContent",
        "_DockBackgroundViewState._buildStrategy",
        "_DockBackgroundViewState._syncSpringToTarget",
        "GlobalHotseatWindowManager._buildDockLayout",
    )
    private val workstationAllAppsIndSpecs = listOf(
        "LauncherIndicatorState._buildAllAppsIndicator" to 0x98L,
    )
    private val workstationPageFieldSymbolNames = listOf(
        "GridOccupancyController._processScreenList",
        "DataClassifier.addSingleItemsInScreenRegionCellItems",
        "LaptopWorkspaceGetxController.isQuickCallScreenShowing",
        "RxList.value",
    )
    private val widgetGeometrySymbolNames = listOf(
        "WidgetContainerWidget.widgetContainerHeight",
        "MiuiWidgetGetxController.initWidgetSize",
        "GridController.getMiuiWidgetSizeSpec",
    )
    private val offsetProbeSymbolNames = listOf(
        "ItemInfoModel.copy",
        "FolderLayout1x1.calItemSize",
        "FolderClingBlurController.inLaptopAllApps",
    )
    private val folderLayoutSyncSymbolNames = listOf(
        "FolderLayoutStrategy.calItemSize",
        "FolderIconGetxController.putIfAbsent",
        "FolderIconGetxController.newPaddingHorizontal",
        "FolderIconGetxController.newPaddingVertical",
        "FolderLayoutStrategy.getPreviewItemInfo",
    )
    private val folderOpenFixSymbolSpecs = listOf(
        "FolderGridViewGetxController.folderCellWidth" to 64L,
        "FolderGridViewGetxController.folderCellHeight" to 64L,
        "FolderGridViewGetxController._calibrateItemCellHeight" to 512L,
        "FolderClingGetxController.calGridItemPosition" to 512L,
        "FolderClingGetxController.calcPositionForCellX" to 512L,
        "FolderAnimController._refreshCachedGridParams" to 512L,
    )
    private val folderPreviewDimSymbolSpecs = listOf(
        "BigFolderCommonStrategy.previewItemWidth" to 8L,
        "BigFolderCommonStrategy.previewItemHeight" to 8L,
    )
    private val folderSwipePageSymbolSpecs = listOf(
        "FolderIconGetxController.runLoadAction" to 64L,
        "FolderIconGetxController.createView" to 64L,
        "FolderIconGetxController.loadItemIcons" to 64L,
        "FolderInfoModel.getRealContentCount" to 16L,
        "ShortcutsAdapter.getItem" to 32L,
        "GestureBinding._handlePointerEventImmediately" to 256L,
        "GestureBinding.cancelPointer" to 64L,
        // [VERSION-COMPAT] 8.01.03.1032+ / 1036: Dart AOT instruction dedup merges
        // PointerEvent.dyn:get:position into PointerEvent.<otherGetter>:get:position
        // (same 40B getter body, field offset 0x2f). Clean up if Dart stops renaming.
        "PointerEvent.position|PointerEvent.dyn:get:position|PointerEvent.*:get:position" to 8L,
        "_TransformedPointerEvent.pointer" to 16L,
        "WorkspaceGetxController.getCurrentScreenId" to 64L,
        "LaptopWorkspaceGetxController.getCurrentScreenId" to 64L,
        "FolderLayoutStrategy.updateFolderItemsCount" to 64L,
        "FolderIconGetxController.find" to 32L,
        "FolderIconGetxController._animToNormalState" to 64L,
        "FolderIconGetxController.animReset" to 32L,
        "FolderPreviewIconAnimController.refreshIconProperties" to 256L,
        "FolderIconGetxController._resetLayoutThresholdScale" to 32L,
        "Value.to" to 64L,
        "Value.set" to 32L,
        "RenderStack.paint" to 64L,
        "EditModeGetxController.isInEditing|EditModeGetxController.isInNormalEditing" to 16L,
        "EditModeGetxController.inQuickEditing|EditModeGetxController.inPinchingState" to 16L,
        "EditModeGetxController.inShortcutMenu" to 16L,
    )
    private val widgetDarkModeSymbolSpecs = listOf(
        "resolveAppWidgetHostApplyBrightness" to 32L,
        "_RemoteComposeViewState._applyHostTheme" to 64L,
        "_CarouselWidgetState._wrapServiceDeliveryAppWidgetMaterial" to 64L,
    )
    private val shortcutBlurSymbolNames = listOf(
        "BlurLayerParams.getShortcutShowParams",
        "BlurUtilities.getShortcutMenuBlurRadiusPx",
        "_ImageFilter.__initBlurV2\$Method\$FfiNative",
        "ShortcutMenuUtils.isDark",
        "ShortcutMenuHelper._showOverlay",
        "ShortcutMenuHelper.hideOverlay",
        "ShortcutMenuStackedWidget._buildDivider",
        "ShortcutMenuMirror._buildDivider",
    )
    private val wsAllAppsBlurSymbolNames = listOf(
        "LaptopAllAppsBlurBackground.build",
        "BlurUtilities.fastBlurWhenEnterOrExitAllApps",
        "BlurUtilities.fastBlur",
    )
    private val singleExtraSymbolNames = listOf(
        "HotSeatsConstants2.hotSeatsMarginBottom",
        "HotseatLayerGetxController.calHotseatOffsetY",
        "AllAppsTransitionController.isShowAllApps=",
        "AnimatorPlaybackController.updateShowAllAppsState",
        "LaptopWorkspaceGetxController.pageChanged",
        "LaptopWorkspaceGetxController.jumpToPage",
        "DrawerViewBlurController.updateProgress",
        "_DockBackgroundViewState._scheduleBlurDegrade",
        "enablePassBlurBetterDownForView",
        "RoundedCornerEnforcementUtils.computeEnforcedRadius",
        "FolderClingBlurController._setFolderClingBlur",
        "MirrorIconManager.onDockVisible",
        "MamlWidgetGetxController.computeRoundedCornersRadius",
        "HotSeatsConstants2.mHotSeatsScale",
        "HotseatLayerGetxControllerPadNew.getItemActualWidth",
        "HotseatLayerGetxControllerPadNew._getItemActualWidth",
        "HotseatLayerGetxControllerPadNew.getItemActualHeight",
        "HotseatLayerGetxControllerPadNew._getItemActualHeight",
        "ShortCutCommonMixin.launcherIconWidth",
        "ShortCutCommonMixin.launcherIconHeight",
        "HotSeatsConstants2.calcScaledIconSize",
        "ShortCutCommonMixin.updateSizeOfNextVsync",
        "DockViewManager.executeTransaction",
    )

    private val queryIndexSchema by lazy {
        val exact = HashSet<String>(256)
        val wildcards = ArrayList<Pair<String, String>>(4)
        fun registerSpec(spec: String) {
            if ('|' !in spec && '*' !in spec) {
                exact.add(spec)
                return
            }
            for (alt in spec.split('|')) {
                if ('*' !in alt) {
                    exact.add(alt)
                } else {
                    val star = alt.indexOf('*')
                    wildcards.add(alt.substring(0, star) to alt.substring(star + 1))
                }
            }
        }
        names.forEach(::registerSpec)
        pipelineNames.forEach(::registerSpec)
        renderGateNames.forEach(::registerSpec)
        exact.add(PASS_BLUR_SUPPORTED)
        exact.add(RECENTS_BLUR_RADIUS)
        exact.add(RECENTS_HOME_HOLD_PARAMS)
        layoutSymbolNames.forEach(::registerSpec)
        exact.add(HOME_MARGIN_CURRENT_CONFIG)
        exact.add(FOLDER_CORNER_DRAG_TARGET)
        exact.add(GETSTREAM_ADD_TARGET)
        exact.add(BEGIN_FRAME_TARGET)
        exact.add(DRAW_FRAME_TARGET)
        exact.add(GETX_FIND_TARGET)
        exact.add(WS_DOCK_SCALE_TARGET)
        exact.add(WIDGET_RESIZE_CLEAR_TARGET)
        folderPadBypassNamedTargets.forEach(::registerSpec)
        folderPadTitleClosureCallees.forEach(::registerSpec)
        folderPadAnimClosureCallees.forEach(::registerSpec)
        folderTitleVisClosureCallees.forEach(::registerSpec)
        hotseatPadBuildClosureCallees.forEach(::registerSpec)
        wsDockScaleClosureCallees.forEach(::registerSpec)
        anchoredClosureCalleeNames.forEach(::registerSpec)
        folderPadBypassEndAnchors.values.forEach(::registerSpec)
        previewOwnerSymbolNames.forEach(::registerSpec)
        dockRecentsSymbolNames.forEach(::registerSpec)
        dockInAppGestureSymbolNames.forEach(::registerSpec)
        widgetResizeSymbolNames.forEach(::registerSpec)
        exact.add("LauncherAppWidgetInfoModel.copy")
        widgetScaleSymbolNames.forEach(::registerSpec)
        exact.add("MamlWidgetGetxController.computeRoundedCornersRadius")
        exact.add("GadgetWidgetContainer._wrapEditModeAbsorbPointer")
        exact.add("GadgetGetxController.getResizeScale")
        remoteViewsSymbolNames.forEach(::registerSpec)
        remoteViewsExtraSymbolNames.forEach(::registerSpec)
        folderGridSymbolNames.forEach(::registerSpec)
        folderSizeSymbolNames.forEach(::registerSpec)
        folderCornerHandleSymbolNames.forEach(::registerSpec)
        folderTitleAnimSymbolNames.forEach(::registerSpec)
        glassScopeSymbolSpecs.forEach { (n, _) -> registerSpec(n) }
        widgetGlassSymbolNames.forEach(::registerSpec)
        iconGlassSymbolNames.forEach(::registerSpec)
        dividerSymbolNames.forEach(::registerSpec)
        homeOptSymbolNames.forEach(::registerSpec)
        layoutExtraSymbolNames.forEach(::registerSpec)
        workstationSymbolNames.forEach(::registerSpec)
        workstationAllAppsIndSpecs.forEach { (n, _) -> registerSpec(n) }
        workstationPageFieldSymbolNames.forEach(::registerSpec)
        widgetGeometrySymbolNames.forEach(::registerSpec)
        offsetProbeSymbolNames.forEach(::registerSpec)
        folderLayoutSyncSymbolNames.forEach(::registerSpec)
        folderOpenFixSymbolSpecs.forEach { (n, _) -> registerSpec(n) }
        folderPreviewDimSymbolSpecs.forEach { (n, _) -> registerSpec(n) }
        folderSwipePageSymbolSpecs.forEach { (n, _) -> registerSpec(n) }
        widgetDarkModeSymbolSpecs.forEach { (n, _) -> registerSpec(n) }
        shortcutBlurSymbolNames.forEach(::registerSpec)
        wsAllAppsBlurSymbolNames.forEach(::registerSpec)
        singleExtraSymbolNames.forEach(::registerSpec)
        val hashes = HashSet<Int>(exact.size * 2)
        var minLen = Int.MAX_VALUE
        var maxLen = 0
        for (s in exact) {
            hashes.add(s.hashCode())
            if (s.length < minLen) minLen = s.length
            if (s.length > maxLen) maxLen = s.length
        }
        val wcDistinct = wildcards.distinct()
        val wcPrefixes = wcDistinct.map { it.first }.distinct()
        QuerySchema(exact, hashes, minLen, maxLen, wcDistinct, wcPrefixes)
    }

    private class QuerySchema(
        val exactNames: Set<String>,
        val exactHashes: Set<Int>,
        val minLen: Int,
        val maxLen: Int,
        val wildcards: List<Pair<String, String>>,
        val wildcardPrefixes: List<String>,
    )

    data class ResolvedTargets(
        val glass: String,
        val layoutTargets: String = "",
        val homeMarginTarget: String = "",
        val rvTargets: String = "",
        val folderTarget: String = "",
        val folderPadTargets: String = "",
        val folderSizeTargets: String = "",
        val widgetResizeTargets: String = "",
        val folderGridTargets: String = "",
        val getStreamAddTarget: String = "",
        val glassScopeTargets: String = "",
        val widgetGlassTargets: String = "",
        val iconGlassTargets: String = "",
        val dividerTargets: String = "",
        val homeOptTargets: String = "",
        val layoutExtraTargets: String = "",
        val widgetResizeClearTarget: String = "",
        val workstationTargets: String = "",
        val workstationAllAppsIndTarget: String = "",
        val workstationHotseatBottomTarget: String = "",
        val workstationCalOffsetTarget: String = "",
        val allAppsBlurTarget: String = "",
        val widgetGeometryTargets: String = "",
        val blurDegradeTarget: String = "",
        val blurBetterDownTarget: String = "",
        val workstationAllAppsStateTarget: String = "",
        val workstationAllAppsUpdateStateTarget: String = "",
        val workstationPageChangedTarget: String = "",
        val workstationJumpToPageTarget: String = "",
        val workstationPageFieldTargets: String = "",
        val folderLayoutSyncTargets: String = "",
        val folderOpenFixTargets: String = "",
        val dockIconSizeTarget: String = "",
        val folderPreviewDimTargets: String = "",
        val widgetCornerTarget: String = "",
        val folderBlurTarget: String = "",
        val shortcutBlurTargets: String = "",
        val wsAllAppsBlurTarget: String = "",
        val folderTitleAnimTargets: String = "",
        val mirrorDockVisibleTarget: String = "",
        val rvExtraTargets: String = "",
        val widgetScaleTargets: String = "",
        val dockExecuteTxTarget: String = "",
        val folderSwipePageTargets: String = "",
        val widgetDarkModeTargets: String = "",
        val beginFrameTarget: String = "",
        val drawFrameTarget: String = "",
        val getxFindTarget: String = "",
        val wsDockScaleTarget: String = "",
        val offsetProbeTargets: String = "",
        val previewOwnerTargets: String = "",
        val dockRecentsTargets: String = "",
        val dockInAppGestureTarget: String = "",
    )
    private data class CacheKey(
        val source: String,
        val lastUpdateTime: Long,
        val versionCode: Long,
        val fileLastModified: Long,
        val fileLength: Long,
    )
    @Volatile private var cached: Pair<CacheKey, ResolvedTargets>? = null

    fun fromInstalledLauncherResolved(context: Context): ResolvedTargets? = runCatching {
        val pkg = context.packageManager.getPackageInfo("com.miui.home", 0)
        val source = pkg.applicationInfo?.sourceDir
            ?: context.packageManager.getApplicationInfo("com.miui.home", 0).sourceDir
        val apkFile = java.io.File(source)
        val cacheKey = CacheKey(
            source,
            pkg.lastUpdateTime,
            pkg.longVersionCode,
            apkFile.lastModified(),
            apkFile.length(),
        )
        cached?.takeIf { pair -> pair.first == cacheKey }?.second?.let { result -> return result }
        val image = ZipFile(source).use { zip ->
            val entry = zip.getEntry(LIB) ?: error("Launcher has no Dart AOT libapp.so")
            require(entry.size in 1L..64L * 1024L * 1024L) { "Vendor ELF size is invalid" }
            zip.getInputStream(entry).use { input -> input.readBytes() }
        }
        require(image.isNotEmpty())
        val result = extractResolved(image) ?: error("XZ mini-ELF unavailable")
        cached = cacheKey to result
        Log.i(TAG, "Resolved OS4 glass targets: " + result.glass +
            (if (result.layoutTargets.isNotEmpty()) " layout=" + result.layoutTargets else "") +
            (if (result.homeMarginTarget.isNotEmpty()) " margin=" + result.homeMarginTarget else "") +
            (if (result.rvTargets.isNotEmpty()) " rv=" + result.rvTargets else "") +
            (if (result.folderSizeTargets.isNotEmpty()) " folder_size=" + result.folderSizeTargets else ""))
        result
    }.onFailure { err -> Log.e(TAG, "OS4 glass target extraction failed", err) }.getOrNull()

    fun extract(vendor: ByteArray): String? = extractResolved(vendor)?.glass?.takeIf { it.isNotEmpty() }

    fun extractResolved(vendor: ByteArray): ResolvedTargets? {
        val outer = Elf64(vendor)
        val debug = outer.sections().firstOrNull { section ->
            outer.sectionName(section) == ".gnu_debugdata"
        } ?: return null
        if (debug.size !in 1L..MAX_XZ.toLong()) return null
        val compressed = outer.sectionBytes(debug) ?: return null
        val mini = XZInputStream(ByteArrayInputStream(compressed)).use { xz ->
            val out = ByteArrayOutputStream()
            val chunk = ByteArray(8192)
            while (true) {
                val count = xz.read(chunk)
                if (count < 0) break
                require(out.size() <= MAX_ELF - count) { "Mini-ELF too large" }
                out.write(chunk, 0, count)
            }
            out.toByteArray()
        }
        val idx = buildMiniElfIndex(mini)
        val glass = fromIndexedGlass(idx).orEmpty()
        val (layoutTargets, homeMarginTarget, rvTargets) = fromIndexedExtras(idx)
        val folderTarget = fromIndexedSingle(idx, FOLDER_CORNER_DRAG_TARGET)
        val closures = resolveClosures(outer, idx)
        val folderPadTargets = fromIndexedPadBypass(idx, closures)
        val folderSizeTargets = run {
            val pairs = folderSizeSymbolNames.mapIndexedNotNull { i, name ->
                if (i == 2 && closures?.titleVis != null) closures.titleVis
                else idx.findSpec(name, maxSize = 65536L)
            }
            val base = if (pairs.size == folderSizeSymbolNames.size &&
                pairs.map { it.first }.distinct().size == folderSizeSymbolNames.size) {
                pairs.joinToString(",") { "0x" + it.first.toString(16) + ":" + it.second }
            } else ""
            if (base.isEmpty()) "" else {
                val corner = fromIndexedSymbolList(idx, folderCornerHandleSymbolNames)
                if (corner.isNotEmpty()) "$base,$corner" else base
            }
        }
        val folderTitleAnimTargets = fromIndexedSymbolList(idx, folderTitleAnimSymbolNames)
        val widgetResizeTargets = run {
            val base = fromIndexedSymbolList(idx, widgetResizeSymbolNames)
            if (base.isEmpty()) "" else {
                val appCopy = fromIndexedSingle(idx, "LauncherAppWidgetInfoModel.copy")
                if (appCopy.isNotEmpty()) "$base,$appCopy" else base
            }
        }
        val folderGridTargets = fromIndexedSymbolList(idx, folderGridSymbolNames)
        val getStreamAddTarget = fromIndexedSingle(idx, GETSTREAM_ADD_TARGET)
        val glassScopeTargets = fromIndexedSymbolSpecs(idx, glassScopeSymbolSpecs)
        val widgetGlassTargets = fromIndexedSymbolList(idx, widgetGlassSymbolNames)
        val iconGlassTargets = fromIndexedSymbolListWithOverrides(
            idx,
            iconGlassSymbolNames,
            mapOf(
                2 to closures?.iconBody,
                3 to closures?.iconCommon,
                4 to closures?.iconDockScale,
            ),
        )
        val dividerTargets = fromIndexedSymbolListWithOverrides(
            idx,
            dividerSymbolNames,
            mapOf(0 to closures?.dividerInner),
        )
        val homeOptTargets = fromIndexedSymbolListWithOverrides(
            idx,
            homeOptSymbolNames,
            mapOf(12 to closures?.hotseatPadBuild),
        )
        val layoutExtraTargets = fromIndexedSymbolList(idx, layoutExtraSymbolNames)
        val widgetResizeClearTarget = fromIndexedSingle(idx, WIDGET_RESIZE_CLEAR_TARGET)
        val workstationTargets = fromIndexedSymbolList(idx, workstationSymbolNames)
        val workstationAllAppsIndTarget = closures?.wsAllAppsInd
            ?.let { "0x${it.first.toString(16)}:${it.second}" }
            ?: fromIndexedSymbolSpecs(idx, workstationAllAppsIndSpecs)
        val workstationHotseatBottomTarget = fromIndexedSingle(idx, "HotSeatsConstants2.hotSeatsMarginBottom")
        val workstationCalOffsetTarget = fromIndexedSingle(idx, "HotseatLayerGetxController.calHotseatOffsetY")
        val workstationAllAppsStateTarget = fromIndexedSingle(idx, "AllAppsTransitionController.isShowAllApps=")
        val workstationAllAppsUpdateStateTarget = fromIndexedSingle(idx, "AnimatorPlaybackController.updateShowAllAppsState")
        val workstationPageChangedTarget = fromIndexedSingle(idx, "LaptopWorkspaceGetxController.pageChanged")
        val workstationJumpToPageTarget = fromIndexedSingle(idx, "LaptopWorkspaceGetxController.jumpToPage")
        val workstationPageFieldTargets = fromIndexedSymbolList(idx, workstationPageFieldSymbolNames)
        val allAppsBlurTarget = fromIndexedSingle(idx, "DrawerViewBlurController.updateProgress")
        val widgetGeometryTargets = fromIndexedSymbolList(idx, widgetGeometrySymbolNames)
        val blurDegradeTarget = fromIndexedSingle(idx, "_DockBackgroundViewState._scheduleBlurDegrade")
        val blurBetterDownTarget = fromIndexedSingle(idx, "enablePassBlurBetterDownForView")
        val folderLayoutSyncTargets = fromIndexedSymbolList(idx, folderLayoutSyncSymbolNames)
        val folderOpenFixTargets = fromIndexedSymbolSpecs(idx, folderOpenFixSymbolSpecs)
        val dockIconSizeTarget = fromIndexedDockIconTargets(idx)
        val folderPreviewDimTargets = fromIndexedSymbolSpecs(idx, folderPreviewDimSymbolSpecs)
        val widgetCornerTarget = fromIndexedSingle(idx, "RoundedCornerEnforcementUtils.computeEnforcedRadius")
        val folderBlurTarget = fromIndexedSingle(idx, "FolderClingBlurController._setFolderClingBlur")
        val shortcutBlurTargets = fromIndexedSymbolList(idx, shortcutBlurSymbolNames)
        val wsAllAppsBlurTarget = fromIndexedSymbolList(idx, wsAllAppsBlurSymbolNames)
        return ResolvedTargets(
            glass,
            layoutTargets,
            homeMarginTarget,
            rvTargets,
            folderTarget,
            folderPadTargets,
            folderSizeTargets,
            widgetResizeTargets,
            folderGridTargets,
            getStreamAddTarget,
            glassScopeTargets,
            widgetGlassTargets,
            iconGlassTargets,
            dividerTargets,
            homeOptTargets,
            layoutExtraTargets,
            widgetResizeClearTarget,
            workstationTargets,
            workstationAllAppsIndTarget,
            workstationHotseatBottomTarget,
            workstationCalOffsetTarget,
            allAppsBlurTarget,
            widgetGeometryTargets,
            blurDegradeTarget,
            blurBetterDownTarget,
            workstationAllAppsStateTarget,
            workstationAllAppsUpdateStateTarget,
            workstationPageChangedTarget,
            workstationJumpToPageTarget,
            workstationPageFieldTargets,
            folderLayoutSyncTargets,
            folderOpenFixTargets,
            dockIconSizeTarget,
            folderPreviewDimTargets,
            widgetCornerTarget,
            folderBlurTarget,
            shortcutBlurTargets,
            wsAllAppsBlurTarget,
            folderTitleAnimTargets,
            fromIndexedSingle(idx, "MirrorIconManager.onDockVisible"),
            fromIndexedSymbolList(idx, remoteViewsExtraSymbolNames),
            run {
                val parts = ArrayList<String>(widgetScaleSymbolNames.size + 1)
                var ok = true
                for (i in widgetScaleSymbolNames.indices) {
                    val override = when (i) {
                        1 -> closures?.phoneObx
                        2 -> closures?.padObx
                        3 -> closures?.mamlObx
                        else -> null
                    }
                    val hit = override ?: idx.findSpec(widgetScaleSymbolNames[i])
                    if (hit != null) {
                        parts += "0x${hit.first.toString(16)}:${hit.second}"
                    } else if (i == 7) {
                        // MamlWidgetGetxController.pushUpdateScale is absent on older OS4 builds (e.g. 8604)
                        parts += "0x0:0"
                    } else {
                        ok = false
                        break
                    }
                }
                if (!ok) "" else {
                    val mamlRad = fromIndexedSingle(idx, "MamlWidgetGetxController.computeRoundedCornersRadius")
                    val gadgetWrap = fromIndexedSingle(idx, "GadgetWidgetContainer._wrapEditModeAbsorbPointer")
                    val gadgetScale = fromIndexedSingle(idx, "GadgetGetxController.getResizeScale")
                    if (mamlRad.isNotEmpty() || gadgetWrap.isNotEmpty() || gadgetScale.isNotEmpty()) {
                        parts += mamlRad.ifEmpty { "0x0:0" }
                        if (gadgetWrap.isNotEmpty() || gadgetScale.isNotEmpty()) {
                            parts += gadgetWrap.ifEmpty { "0x0:0" }
                            if (gadgetScale.isNotEmpty()) parts += gadgetScale
                        }
                    }
                    parts.joinToString(",")
                }
            },
            fromIndexedSingle(idx, "DockViewManager.executeTransaction"),
            fromIndexedSymbolSpecs(idx, folderSwipePageSymbolSpecs),
            run {
                val base = widgetDarkModeSymbolSpecs.mapIndexedNotNull { i, (name, minSize) ->
                    if (i == 2 && closures?.carouselMat != null) closures.carouselMat
                    else idx.findSpec(name, minSize = minSize, maxSize = 65536L)
                }
                if (base.size == widgetDarkModeSymbolSpecs.size &&
                    base.map { it.first }.distinct().size == widgetDarkModeSymbolSpecs.size
                ) {
                    val all = if (closures?.padMat != null && closures.phoneMat != null) {
                        base + listOf(closures.padMat, closures.phoneMat)
                    } else base
                    all.joinToString(",") { "0x" + it.first.toString(16) + ":" + it.second }
                } else ""
            },
            fromIndexedSingle(idx, BEGIN_FRAME_TARGET),
            fromIndexedSingle(idx, DRAW_FRAME_TARGET),
            fromIndexedSingle(idx, GETX_FIND_TARGET),
            closures?.wsDockScale?.let { "0x${it.first.toString(16)}:${it.second}" }
                ?: fromIndexedSingle(idx, WS_DOCK_SCALE_TARGET),
            fromIndexedSymbolList(idx, offsetProbeSymbolNames),
            fromIndexedSymbolList(idx, previewOwnerSymbolNames),
            run {
                val maxCnt = idx.findSpec(dockRecentsSymbolNames[0], maxSize = 65536L)
                val buildRec = idx.findSpec(dockRecentsSymbolNames[1], maxSize = 65536L)
                if (maxCnt == null) "" else {
                    val hasPend = idx.findSpec(dockRecentsSymbolNames[2], maxSize = 65536L)
                    val allPend = idx.findSpec(dockRecentsSymbolNames[3], maxSize = 65536L)
                    val list = listOf(
                        maxCnt,
                        buildRec ?: (0L to 0L),
                        hasPend ?: (0L to 0L),
                        allPend ?: (0L to 0L),
                    )
                    list.joinToString(",") { "0x${it.first.toString(16)}:${it.second}" }
                }
            },
            fromIndexedSymbolList(idx, dockInAppGestureSymbolNames),
        )
    }

    private class MiniElfIndex(
        val exactHits: Map<String, Set<Pair<Long, Long>>>,
        val wildcardEntries: List<Triple<String, Long, Long>>,
        val namedVaddrs: LongArray,
    ) {
        fun isNamed(vaddr: Long): Boolean = namedVaddrs.binarySearch(vaddr) >= 0
        fun findSingle(
            requested: String,
            minSize: Long = 16L,
            maxSize: Long = 2048L,
        ): Pair<Long, Long>? {
            val hits = exactHits[requested] ?: return null
            var match: Pair<Long, Long>? = null
            for (pair in hits) {
                if (pair.second in minSize..maxSize) {
                    if (match != null) return null
                    match = pair
                }
            }
            return match
        }

        fun findAll(
            requested: String,
            minSize: Long = 16L,
            maxSize: Long = 2048L,
        ): List<Pair<Long, Long>> {
            val hits = exactHits[requested] ?: return emptyList()
            return hits.filter { it.second in minSize..maxSize }.sortedBy { it.first }
        }

        fun findFirstPrefixSuffix(
            prefix: String,
            suffix: String,
            minSize: Long = 16L,
            maxSize: Long = 65536L,
        ): Pair<Long, Long>? {
            for ((name, vaddr, size) in wildcardEntries) {
                if (size in minSize..maxSize && name.length < 256 &&
                    name.startsWith(prefix) && name.endsWith(suffix)
                ) {
                    return vaddr to size
                }
            }
            return null
        }

        fun findSpec(spec: String, minSize: Long = 16L, maxSize: Long = 65536L): Pair<Long, Long>? {
            if ('|' !in spec && '*' !in spec) {
                return findSingle(spec, minSize = minSize, maxSize = maxSize)
            }
            for (alt in spec.split('|')) {
                if ('*' !in alt) {
                    findSingle(alt, minSize = minSize, maxSize = maxSize)?.let { return it }
                } else {
                    val star = alt.indexOf('*')
                    val prefix = alt.substring(0, star)
                    val suffix = alt.substring(star + 1)
                    findFirstPrefixSuffix(prefix, suffix, minSize = minSize, maxSize = maxSize)?.let { return it }
                }
            }
            return null
        }
    }

    private fun buildMiniElfIndex(data: ByteArray): MiniElfIndex {
        val schema = queryIndexSchema
        val elf = Elf64(data)
        val sections = elf.sections()
        val buf = elf.rawBuffer()
        val exactHits = HashMap<String, MutableSet<Pair<Long, Long>>>(schema.exactNames.size * 2)
        val wildcardEntries = ArrayList<Triple<String, Long, Long>>()
        var namedBuf = LongArray(65536)
        var namedCount = 0
        val minWPrefixLen = schema.wildcardPrefixes.minOfOrNull { it.length } ?: Int.MAX_VALUE

        for (table in sections) {
            if (table.type != 2L || table.link !in sections.indices ||
                table.entrySize != 24L) continue
            val strings = sections[table.link]
            if (strings.type != 3L || table.size / 24L > 200_000L) continue
            val entries = (table.size / 24L).toInt()
            if (table.offset < 0L || entries.toLong() * 24L > data.size.toLong() - table.offset) continue
            if (strings.offset < 0L || strings.size < 0L ||
                strings.offset > data.size.toLong() || strings.size > data.size.toLong() - strings.offset) continue

            val strBase = strings.offset.toInt()
            val strLimit = (strings.offset + strings.size).toInt()
            val tblBase = table.offset.toInt()
            for (i in 0 until entries) {
                val pos = tblBase + i * 24
                val strOff = buf.getInt(pos).toLong() and 0xffffffffL
                val type = buf.get(pos + 4).toInt() and 15
                val shndx = buf.getShort(pos + 6).toInt() and 0xffff
                val vaddr = buf.getLong(pos + 8)
                val size = buf.getLong(pos + 16)
                if (strOff == 0L || (type != 0 && type != 2) ||
                    shndx == 0 || vaddr < 0x4000L || vaddr % 4L != 0L ||
                    size !in 8L..65536L) continue
                if (strOff >= strings.size) continue
                if (namedCount == namedBuf.size) {
                    namedBuf = namedBuf.copyOf(namedBuf.size * 2)
                }
                namedBuf[namedCount++] = vaddr

                val s = strBase + strOff.toInt()
                var p = s
                var hash = 0
                var ascii = true
                while (p < strLimit) {
                    val b = data[p].toInt() and 0xff
                    if (b == 0) break
                    if (b > 0x7f) ascii = false
                    hash = 31 * hash + b
                    p++
                }
                if (!ascii || p >= strLimit) continue
                val len = p - s

                var matchedName: String? = null
                if (len in schema.minLen..schema.maxLen && schema.exactHashes.contains(hash)) {
                    val candidate = String(data, s, len, Charsets.US_ASCII)
                    if (schema.exactNames.contains(candidate)) {
                        exactHits.getOrPut(candidate) { LinkedHashSet() }.add(vaddr to size)
                        matchedName = candidate
                    }
                }
                if (len in minWPrefixLen until 256) {
                    for (prefix in schema.wildcardPrefixes) {
                        if (len >= prefix.length && asciiStartsWith(data, s, prefix)) {
                            val sym = matchedName ?: String(data, s, len, Charsets.US_ASCII)
                            wildcardEntries.add(Triple(sym, vaddr, size))
                            break
                        }
                    }
                }
            }
        }
        val namedVaddrs = namedBuf.copyOf(namedCount)
        namedVaddrs.sort()
        return MiniElfIndex(exactHits, wildcardEntries, namedVaddrs)
    }

    private fun asciiStartsWith(data: ByteArray, start: Int, prefix: String): Boolean {
        for (i in prefix.indices) {
            if ((data[start + i].toInt() and 0xff) != prefix[i].code) return false
        }
        return true
    }

    private fun fromIndexedSymbolSpecs(idx: MiniElfIndex, specs: List<Pair<String, Long>>): String {
        val pairs = specs.mapNotNull { (name, minSize) ->
            idx.findSpec(name, minSize = minSize, maxSize = 65536L)
        }
        return if (pairs.size == specs.size && pairs.map { it.first }.distinct().size == specs.size) {
            pairs.joinToString(",") { "0x" + it.first.toString(16) + ":" + it.second }
        } else ""
    }

    private fun fromIndexedSymbolList(idx: MiniElfIndex, names: List<String>): String {
        val pairs = names.mapNotNull { spec -> idx.findSpec(spec, maxSize = 65536L) }
        return if (pairs.size == names.size && pairs.map { it.first }.distinct().size == names.size) {
            pairs.joinToString(",") { "0x" + it.first.toString(16) + ":" + it.second }
        } else ""
    }

    private fun fromIndexedSymbolListWithOverrides(
        idx: MiniElfIndex,
        names: List<String>,
        overrides: Map<Int, Pair<Long, Long>?>,
    ): String {
        val pairs = names.mapIndexedNotNull { i, spec ->
            overrides[i] ?: idx.findSpec(spec, maxSize = 65536L)
        }
        return if (pairs.size == names.size && pairs.map { it.first }.distinct().size == names.size) {
            pairs.joinToString(",") { "0x" + it.first.toString(16) + ":" + it.second }
        } else ""
    }

    private data class ResolvedClosures(
        val padTitle: Pair<Long, Long>?,
        val padAnim: Pair<Long, Long>?,
        val titleVis: Pair<Long, Long>?,
        val hotseatPadBuild: Pair<Long, Long>?,
        val wsDockScale: Pair<Long, Long>?,
        val dividerInner: Pair<Long, Long>?,
        val iconBody: Pair<Long, Long>?,
        val iconCommon: Pair<Long, Long>?,
        val iconDockScale: Pair<Long, Long>?,
        val wsAllAppsInd: Pair<Long, Long>?,
        val phoneObx: Pair<Long, Long>?,
        val padObx: Pair<Long, Long>?,
        val mamlObx: Pair<Long, Long>?,
        val carouselMat: Pair<Long, Long>?,
        val padMat: Pair<Long, Long>?,
        val phoneMat: Pair<Long, Long>?,
    )

    private fun resolveClosures(
        outer: Elf64,
        idx: MiniElfIndex,
    ): ResolvedClosures? = runCatching {
        val snapVa = outer.findDynSym("_kDartIsolateSnapshotData") ?: return null
        val instVa = outer.findDynSym("_kDartIsolateSnapshotInstructions") ?: return null
        val snapOff = outer.vaToFileOffset(snapVa) ?: return null
        val instOff = outer.vaToFileOffset(instVa) ?: return null
        val snapLen = outer.u64(snapOff + 4L)
        if (snapLen <= 0L) return null
        val imageVa = (snapVa + 4L + snapLen + 63L) and 63L.inv()
        val imageOff = outer.vaToFileOffset(imageVa) ?: return null
        val count = outer.u32(imageOff + 0x54L).toInt()
        if (count !in 16..500_000) return null
        val entriesOff = imageOff + 0x60L
        val tableBytes = count.toLong() * 8L
        if (entriesOff < 0L || tableBytes > outer.sizeBytes() - entriesOff) return null

        val checkSym = idx.findSingle(folderPadTitleClosureCallees[0], minSize = 8L, maxSize = 65536L)
            ?: return null

        val buf = outer.rawBuffer()
        val pcs = IntArray(count)
        var pos = entriesOff.toInt()
        for (i in 0 until count) {
            pcs[i] = buf.getInt(pos)
            pos += 8
        }

        // Self-check InstructionsTable layout against a known named symbol (fail closed on SDK drift).
        val checkRel = (checkSym.first - instVa).toInt()
        val ci = pcs.binarySearch(checkRel)
        if (ci < 0 || ci + 1 >= count) return null
        val checkEntrySize = (pcs[ci + 1].toLong() and 0xffffffffL) - (pcs[ci].toLong() and 0xffffffffL)
        if (checkEntrySize != checkSym.second) return null

        // Build global callee-intersection specs (5 globally unique anonymous closures).
        val globalGroups = listOf(
            folderPadTitleClosureCallees,
            folderPadAnimClosureCallees,
            folderTitleVisClosureCallees,
            hotseatPadBuildClosureCallees,
            wsDockScaleClosureCallees,
        )
        val distinctNames = globalGroups.flatten().distinct()
        val calleeVaddrs = LongArray(distinctNames.size)
        for (i in distinctNames.indices) {
            calleeVaddrs[i] = idx.findSingle(distinctNames[i], minSize = 8L, maxSize = 65536L)?.first ?: 0L
        }
        val groupReqMasks = IntArray(globalGroups.size)
        val groupReady = BooleanArray(globalGroups.size)
        for (g in globalGroups.indices) {
            var m = 0
            var ok = true
            for (name in globalGroups[g]) {
                val k = distinctNames.indexOf(name)
                if (k < 0 || calleeVaddrs[k] == 0L) {
                    ok = false
                    break
                }
                m = m or (1 shl k)
            }
            groupReqMasks[g] = m
            groupReady[g] = ok
        }

        val fileSize = outer.sizeBytes()
        val globalHits = arrayOfNulls<Pair<Long, Long>>(globalGroups.size)
        val globalCounts = IntArray(globalGroups.size)
        val wdmUpdateBlur = idx.findSingle("AppWidgetHostViewController.updateBlurState", minSize = 8L, maxSize = 65536L)?.first ?: 0L
        val wdmGlassLight = idx.findSingle("MiuiWidgetContainer._buildGlassLightWrapper", minSize = 8L, maxSize = 65536L)?.first ?: 0L
        val wdmReady = wdmUpdateBlur != 0L && wdmGlassLight != 0L
        val wdmHits = ArrayList<Pair<Long, Long>>(4)

        for (i in 0 until count - 1) {
            val startRel = pcs[i].toLong() and 0xffffffffL
            val endRel = pcs[i + 1].toLong() and 0xffffffffL
            val size = endRel - startRel
            if (size < 64L || size > 16384L || (size and 3L) != 0L) continue
            val baseFile = instOff + startRel
            if (baseFile < 0L || baseFile + size > fileSize) continue
            val baseVa = instVa + startRel
            var mask = 0
            var wdmMask = 0
            var off = 0
            val len = size.toInt()
            val fStart = baseFile.toInt()
            while (off < len) {
                val word = buf.getInt(fStart + off)
                if ((word ushr 26) == 0b100101) { // ARM64 BL imm26
                    val delta = ((word shl 6) shr 6).toLong() shl 2
                    val target = baseVa + off.toLong() + delta
                    if (wdmReady) {
                        if (target == wdmUpdateBlur) wdmMask = wdmMask or 1
                        else if (target == wdmGlassLight) wdmMask = wdmMask or 2
                    }
                    for (k in calleeVaddrs.indices) {
                        val cv = calleeVaddrs[k]
                        if (cv != 0L && cv == target) {
                            mask = mask or (1 shl k)
                            break
                        }
                    }
                }
                off += 4
            }
            if (wdmMask == 3 && wdmHits.size < 4) {
                wdmHits.add(baseVa to size)
            }
            for (g in globalGroups.indices) {
                val req = groupReqMasks[g]
                if (groupReady[g] && (mask and req) == req) {
                    globalHits[g] = baseVa to size
                    globalCounts[g]++
                }
            }
        }

        // Pair the 2 MiuiWidgetContainer glass closures (Pad vs Phone) by proximity to their outer builders.
        var padMatHit: Pair<Long, Long>? = null
        var phoneMatHit: Pair<Long, Long>? = null
        if (wdmHits.size == 2) {
            val padBuildVa = idx.findSingle("MiuiWidgetContainer._buildPadWidgetContainer", minSize = 8L, maxSize = 65536L)?.first
            val phoneBuildVa = idx.findSingle("MiuiWidgetContainer._buildPhoneWidgetContainer", minSize = 8L, maxSize = 65536L)?.first
            if (padBuildVa != null && phoneBuildVa != null) {
                val a = wdmHits[0]
                val b = wdmHits[1]
                val aCloserPad = kotlin.math.abs(a.first - padBuildVa) < kotlin.math.abs(b.first - padBuildVa)
                val aCloserPhone = kotlin.math.abs(a.first - phoneBuildVa) < kotlin.math.abs(b.first - phoneBuildVa)
                if (aCloserPad != aCloserPhone) {
                    padMatHit = if (aCloserPad) a else b
                    phoneMatHit = if (aCloserPhone) a else b
                }
            }
        }

        // O(log N) anchored closure lookup: walks only anonymous InstructionsTable entries
        // immediately following a named anchor until the next named symbol, matching BL callees.
        fun findAnchoredClosure(anchorName: String, requiredCallee: String): Pair<Long, Long>? {
            val anchor = idx.findSingle(anchorName, minSize = 8L, maxSize = 65536L) ?: return null
            val calleeTargets = idx.findAll(requiredCallee, minSize = 8L, maxSize = 65536L)
                .map { it.first }
            if (calleeTargets.isEmpty()) return null
            val ai = pcs.binarySearch((anchor.first - instVa).toInt())
            if (ai < 0) return null
            var match: Pair<Long, Long>? = null
            var matchCount = 0
            var j = ai + 1
            while (j < count - 1) {
                val startRel = pcs[j].toLong() and 0xffffffffL
                val endRel = pcs[j + 1].toLong() and 0xffffffffL
                val eva = instVa + startRel
                if (idx.isNamed(eva)) break
                val size = endRel - startRel
                if (size in 32L..16384L && (size and 3L) == 0L) {
                    val baseFile = instOff + startRel
                    if (baseFile >= 0L && baseFile + size <= fileSize) {
                        var hit = false
                        var off = 0
                        val len = size.toInt()
                        val fStart = baseFile.toInt()
                        while (off < len) {
                            val word = buf.getInt(fStart + off)
                            if ((word ushr 26) == 0b100101) {
                                val delta = ((word shl 6) shr 6).toLong() shl 2
                                val target = eva + off.toLong() + delta
                                if (calleeTargets.contains(target)) {
                                    hit = true
                                    break
                                }
                            }
                            off += 4
                        }
                        if (hit) {
                            match = eva to size
                            matchCount++
                        }
                    }
                }
                j++
            }
            return if (matchCount == 1) match else null
        }

        ResolvedClosures(
            padTitle = if (globalCounts[0] == 1) globalHits[0] else null,
            padAnim = if (globalCounts[1] == 1) globalHits[1] else null,
            titleVis = if (globalCounts[2] == 1) globalHits[2] else null,
            hotseatPadBuild = if (globalCounts[3] == 1) globalHits[3] else null,
            wsDockScale = if (globalCounts[4] == 1) globalHits[4] else null,
            dividerInner = findAnchoredClosure("DividerItemFactory.build", "Theme.of"),
            iconBody = findAnchoredClosure("ShortcutIconWidget._addFolderBgAnim", "ShortCutCommonWidgetMixin.buildBackground"),
            iconCommon = findAnchoredClosure("ProgressWaveWidget.snapSizeToPhysicalPixels", "ShortCutCommonWidgetMixin.buildBackground"),
            iconDockScale = findAnchoredClosure("HotseatLayerGetxControllerPadNew.loadDataCompleteVersion", "HotSeatsConstants2.calcScaledIconSize"),
            wsAllAppsInd = findAnchoredClosure("LauncherIndicatorState._buildAllAppsIndicator", "AppLocalizations.of"),
            phoneObx = findAnchoredClosure("MiuiWidgetContainer._buildPhoneWidgetContainer", "MiuiWidgetGetxController.buildAppWidgetView"),
            padObx = findAnchoredClosure("MiuiWidgetContainer._buildPadWidgetContainer", "MiuiWidgetContainer._wrapPadHostViewWithFullSizeScale"),
            mamlObx = findAnchoredClosure("MamlWidgetContainer._mamlWidget", "MamlWidgetGetxController.computeRoundedCornersRadius"),
            carouselMat = findAnchoredClosure("_CarouselWidgetState._wrapServiceDeliveryAppWidgetMaterial", "AppWidgetHostViewController.updateBlurState"),
            padMat = padMatHit,
            phoneMat = phoneMatHit,
        )
    }.getOrNull()

    private fun fromIndexedPadBypass(
        idx: MiniElfIndex,
        closures: ResolvedClosures?,
    ): String {
        val entries = folderPadBypassNamedTargets.mapNotNull { name ->
            when (name) {
                "FolderIconWidget._buildPreviewContainer" -> {
                    val exact = closures?.padTitle
                    if (exact != null) {
                        return@mapNotNull "0x" + exact.first.toString(16) + ":" + exact.second
                    }
                }
                "FolderPreviewContainer._buildOriginalPreview" -> {
                    val exact = closures?.padAnim
                    if (exact != null) {
                        return@mapNotNull "0x" + exact.first.toString(16) + ":" + exact.second
                    }
                }
            }
            val pair = idx.findSingle(name, maxSize = 65536L) ?: return@mapNotNull null
            val anchorName = folderPadBypassEndAnchors[name]
            val anchorEnd = anchorName?.let { idx.findSingle(it, maxSize = 65536L) }?.first
            val scanSize = if (anchorEnd != null && anchorEnd > pair.first) {
                (anchorEnd - pair.first).coerceIn(pair.second, 65536L)
            } else {
                pair.second.coerceAtMost(65536L)
            }
            "0x" + pair.first.toString(16) + ":" + scanSize
        }
        return entries.joinToString(",")
    }

    private fun fromIndexedDockIconTargets(idx: MiniElfIndex): String {
        val scale = idx.findSingle("HotSeatsConstants2.mHotSeatsScale", minSize = 32L) ?: return ""
        val actW = idx.findSingle("HotseatLayerGetxControllerPadNew.getItemActualWidth", minSize = 64L)
            ?: idx.findSingle("HotseatLayerGetxControllerPadNew._getItemActualWidth", minSize = 64L)
        val actH = idx.findSingle("HotseatLayerGetxControllerPadNew.getItemActualHeight", minSize = 64L)
            ?: idx.findSingle("HotseatLayerGetxControllerPadNew._getItemActualHeight", minSize = 64L)
        val iconWs = idx.findAll("ShortCutCommonMixin.launcherIconWidth", minSize = 128L).take(2)
        val iconHs = idx.findAll("ShortCutCommonMixin.launcherIconHeight", minSize = 128L).take(2)
        val calcScaled = idx.findSingle("HotSeatsConstants2.calcScaledIconSize", minSize = 64L)
        val vsyncUpdates = idx.findAll("ShortCutCommonMixin.updateSizeOfNextVsync", minSize = 128L).take(2)
        val out = buildList {
            add(scale)
            if (actW != null) add(actW)
            if (actH != null) add(actH)
            addAll(iconWs)
            addAll(iconHs)
            if (calcScaled != null) add(calcScaled)
            addAll(vsyncUpdates)
        }
        return out.joinToString(",") { "0x" + it.first.toString(16) + ":" + it.second }
    }

    private fun fromIndexedExtras(idx: MiniElfIndex): Triple<String, String, String> {
        val layoutPairs = layoutSymbolNames.mapNotNull { name -> idx.findSingle(name) }
        val layoutStr = if (layoutPairs.size == layoutSymbolNames.size &&
            layoutPairs.map { it.first }.distinct().size == layoutSymbolNames.size) {
            layoutPairs.joinToString(",") { pair -> "0x" + pair.first.toString(16) + ":" + pair.second }
        } else ""
        val marginPair = idx.findSingle(HOME_MARGIN_CURRENT_CONFIG)
        val marginStr = marginPair?.let { pair -> "0x" + pair.first.toString(16) + ":" + pair.second } ?: ""
        val rvPairs = remoteViewsSymbolNames.mapNotNull { name ->
            idx.findSingle(name, maxSize = 65536L)
        }
        val rvStr = if (rvPairs.size == remoteViewsSymbolNames.size &&
            rvPairs.map { it.first }.distinct().size == remoteViewsSymbolNames.size) {
            rvPairs.joinToString(",") { pair -> "0x" + pair.first.toString(16) + ":" + pair.second }
        } else ""
        return Triple(layoutStr, marginStr, rvStr)
    }

    private fun fromIndexedSingle(idx: MiniElfIndex, symbolName: String): String {
        val pair = idx.findSingle(symbolName) ?: return ""
        return "0x" + pair.first.toString(16) + ":" + pair.second
    }

    /** Isolated parser can be exercised against synthetic ELF in unit tests. */
    fun fromMiniElf(data: ByteArray): String? = fromIndexedGlass(buildMiniElfIndex(data))

    private fun fromIndexedGlass(idx: MiniElfIndex): String? {
        val found = names.map { requested ->
            idx.findSingle(requested) ?: return null
        }
        if (found.map { pair -> pair.first }.distinct().size != 3) return null
        fun format(pairs: List<Pair<Long, Long>>) = pairs.joinToString(",") { pair ->
            "0x" + pair.first.toString(16) + ":" + pair.second
        }
        val gate = format(found)
        val probes = mutableListOf<Pair<Long, Long>>()
        var pipelineComplete = true
        for (requested in pipelineNames) {
            val hit = idx.findSingle(requested)
            if (hit == null) {
                pipelineComplete = false
                break
            }
            probes.add(hit)
        }
        val pipelineTargets = pipelineComplete &&
            (found + probes).map { pair -> pair.first }.distinct().size == 7
        val pipeline = if (pipelineTargets) format(probes) else ""
        val passBlur = idx.findSingle(PASS_BLUR_SUPPORTED)
        val passBlurTarget = passBlur?.takeIf { target ->
            found.none { pair -> pair.first == target.first } &&
                probes.none { pair -> pair.first == target.first }
        }?.let { target -> format(listOf(target)) } ?: ""
        val recentsBlur = idx.findSingle(RECENTS_BLUR_RADIUS)?.takeIf { target ->
            found.none { pair -> pair.first == target.first } &&
                probes.none { pair -> pair.first == target.first } &&
                passBlur?.first != target.first
        }
        val recentsHold = idx.findSingle(RECENTS_HOME_HOLD_PARAMS)?.takeIf { target ->
            found.none { pair -> pair.first == target.first } &&
                probes.none { pair -> pair.first == target.first } &&
                passBlur?.first != target.first &&
                recentsBlur?.first != target.first
        }
        val recentsTargets = listOfNotNull(recentsBlur, recentsHold)
        val recentsBlurTarget = if (recentsTargets.isNotEmpty()) format(recentsTargets) else ""
        val result = gate + "|" + pipeline + "|" + passBlurTarget
        val renderGates = mutableListOf<Pair<Long, Long>>()
        var renderGatesComplete = true
        for (requested in renderGateNames) {
            val hit = idx.findSingle(requested)
            if (hit == null) {
                renderGatesComplete = false
                break
            }
            renderGates.add(hit)
        }
        val allTargets = found + probes + listOfNotNull(passBlur, recentsBlur, recentsHold) + renderGates
        if (!renderGatesComplete || renderGates.size != renderGateNames.size ||
            allTargets.map { pair -> pair.first }.distinct().size != allTargets.size)
            return (result + "||" + recentsBlurTarget).trimEnd('|')
        return (result + "|" + format(renderGates) + "|" + recentsBlurTarget).trimEnd('|')
    }

    private class Elf64(private val data: ByteArray) {
        data class Section(
            val name: Long, val type: Long, val offset: Long, val size: Long,
            val link: Int, val entrySize: Long,
        )
        private val b = ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN)
        fun rawBuffer(): ByteBuffer = b
        fun sizeBytes(): Long = data.size.toLong()
        private data class LoadSeg(val vaddr: Long, val filesz: Long, val offset: Long)
        private lateinit var loadSegs: List<LoadSeg>
        fun vaToFileOffset(va: Long): Long? {
            if (!::loadSegs.isInitialized) {
                val phoff = u64(32)
                val phent = u16(54)
                val phnum = u16(56)
                val segs = ArrayList<LoadSeg>()
                if (phnum in 1..128 && phent == 56 && phoff >= 0L &&
                    phnum.toLong() * 56L <= data.size.toLong() - phoff) {
                    for (i in 0 until phnum) {
                        val p = phoff + i.toLong() * 56L
                        if (u32(p) == 1L) { // PT_LOAD
                            segs.add(LoadSeg(u64(p + 16L), u64(p + 32L), u64(p + 8L)))
                        }
                    }
                }
                loadSegs = segs
            }
            for (seg in loadSegs) {
                if (va >= seg.vaddr && va < seg.vaddr + seg.filesz) {
                    return seg.offset + (va - seg.vaddr)
                }
            }
            return null
        }
        fun findDynSym(name: String): Long? {
            val all = sections()
            val target = name.toByteArray(Charsets.UTF_8)
            for (sec in all) {
                if (sec.type != 11L || sec.link !in all.indices || sec.entrySize != 24L) continue
                val str = all[sec.link]
                if (str.type != 3L) continue
                val entries = (sec.size / 24L).toInt()
                if (entries !in 1..50_000) continue
                val strBase = str.offset.toInt()
                val strLimit = (str.offset + str.size).toInt()
                val tblBase = sec.offset.toInt()
                for (i in 0 until entries) {
                    val pos = tblBase + i * 24
                    val nameOff = b.getInt(pos).toLong() and 0xffffffffL
                    val sPos = strBase + nameOff.toInt()
                    if (sPos < strBase || sPos + target.size >= strLimit) continue
                    if (data[sPos + target.size] != 0.toByte()) continue
                    var match = true
                    for (j in target.indices) {
                        if (data[sPos + j] != target[j]) {
                            match = false
                            break
                        }
                    }
                    if (match) return b.getLong(pos + 8)
                }
            }
            return null
        }
        init {
            require(data.size >= 64 && data[0] == 0x7f.toByte()
                && data[1] == 69.toByte() && data[2] == 76.toByte()
                && data[3] == 70.toByte() && data[4] == 2.toByte()
                && data[5] == 1.toByte()) { "Invalid ELF64 header" }
        }
        private fun range(pos: Long, len: Long) {
            require(pos >= 0 && len >= 0 && pos <= data.size.toLong()
                && len <= data.size.toLong() - pos) { "Out-of-bounds ELF field" }
        }
        fun u8(pos: Long): Int { range(pos,1); return data[pos.toInt()].toInt() and 255 }
        fun u16(pos: Long): Int { range(pos,2); return b.getShort(pos.toInt()).toInt() and 65535 }
        fun u32(pos: Long): Long { range(pos,4); return b.getInt(pos.toInt()).toLong() and 0xffffffffL }
        fun u64(pos: Long): Long { range(pos,8); return b.getLong(pos.toInt()) }
        private lateinit var table: List<Section>
        fun sections(): List<Section> {
            if (::table.isInitialized) return table
            val base = u64(40)
            val stride = u16(58)
            val count = u16(60)
            require(count in 1..4096 && stride == 64)
            range(base, count.toLong() * 64L)
            table = (0 until count).map { i ->
                val p = base + i * 64L
                Section(u32(p),u32(p+4),u64(p+24),u64(p+32),
                    u32(p+40).toInt(),u64(p+56))
            }
            return table
        }
        fun sectionBytes(s: Section): ByteArray? {
            if (s.offset < 0 || s.size < 0 || s.offset > data.size.toLong()
                || s.size > data.size.toLong() - s.offset) return null
            return data.copyOfRange(s.offset.toInt(),(s.offset+s.size).toInt())
        }
        fun sectionName(s: Section): String? {
            val strings = sections().getOrNull(u16(62)) ?: return null
            if (strings.type != 3L || s.name >= strings.size ||
                strings.offset < 0 || strings.offset > data.size ||
                strings.size > data.size-strings.offset) return null
            val start = strings.offset + s.name
            var end = start
            val limit = minOf(strings.offset+strings.size,data.size.toLong())
            while(end < limit && end-start < 128L && data[end.toInt()] != 0.toByte()) end++
            if(end >= limit || end-start >= 128) return null
            return String(data,start.toInt(),(end-start).toInt(),Charsets.US_ASCII)
        }
    }
}
