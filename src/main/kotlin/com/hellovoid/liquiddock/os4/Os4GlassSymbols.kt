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
    private val folderPadBypassTargets = listOf(
        "FolderSheetGetXController.onInit" to 512L,
        "_FolderSheetState._buildPreviewAndSelector" to 512L,
        "FolderSheetGetXController._scrollToSelectedFolderType" to 472L,
        "FolderIconConvertSizeUtil.getFolderSpanYFromType" to 192L,
        "FolderIconConvertSizeUtil.getFolderSpanXFromType" to 208L,
        "FolderLayoutStrategy.calItemSize" to 560L,
        "BigFolderCommonStrategy.calItemSize" to 952L,
        "FolderIconWidget._buildPreviewContainer" to 0x1200L,
        "FolderPreviewContainer._buildOriginalPreview" to 0xb00L,
        "CellLayoutGetxController._isPadSwapMode" to 512L,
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
    )
    private data class CacheKey(
        val source: String,
        val lastUpdateTime: Long,
        val versionCode: Long,
    )
    @Volatile private var cached: Pair<CacheKey, ResolvedTargets>? = null

    fun fromInstalledLauncherResolved(context: Context): ResolvedTargets? = runCatching {
        val pkg = context.packageManager.getPackageInfo("com.miui.home", 0)
        val source = pkg.applicationInfo?.sourceDir
            ?: context.packageManager.getApplicationInfo("com.miui.home", 0).sourceDir
        val cacheKey = CacheKey(source, pkg.lastUpdateTime, pkg.longVersionCode)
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
        val glass = fromMiniElf(mini).orEmpty()
        val (layoutTargets, homeMarginTarget, rvTargets) = fromMiniElfExtras(mini)
        val folderTarget = fromMiniElfSingle(mini, FOLDER_CORNER_DRAG_TARGET)
        val folderPadTargets = fromMiniElfPadBypass(mini)
        val folderSizeTargets = fromMiniElfSymbolList(mini, folderSizeSymbolNames)
        val folderTitleAnimTargets = fromMiniElfSymbolList(mini, folderTitleAnimSymbolNames)
        val widgetResizeTargets = fromMiniElfSymbolList(mini, widgetResizeSymbolNames)
        val folderGridTargets = fromMiniElfSymbolList(mini, folderGridSymbolNames)
        val getStreamAddTarget = fromMiniElfSingle(mini, GETSTREAM_ADD_TARGET)
        val glassScopeTargets = fromMiniElfSymbolSpecs(mini, glassScopeSymbolSpecs)
        val widgetGlassTargets = fromMiniElfSymbolList(mini, widgetGlassSymbolNames)
        val iconGlassTargets = fromMiniElfSymbolList(mini, iconGlassSymbolNames)
        val dividerTargets = fromMiniElfSymbolList(mini, dividerSymbolNames)
        val homeOptTargets = fromMiniElfSymbolList(mini, homeOptSymbolNames)
        val layoutExtraTargets = fromMiniElfSymbolList(mini, layoutExtraSymbolNames)
        val widgetResizeClearTarget = fromMiniElfSingle(mini, WIDGET_RESIZE_CLEAR_TARGET)
        val workstationTargets = fromMiniElfSymbolList(mini, workstationSymbolNames)
        val workstationAllAppsIndTarget = fromMiniElfSymbolSpecs(
            mini,
            listOf("LauncherIndicatorState._buildAllAppsIndicator" to 0x98L),
        )
        val workstationHotseatBottomTarget = fromMiniElfSingle(
            mini,
            "HotSeatsConstants2.hotSeatsMarginBottom",
        )
        val workstationCalOffsetTarget = fromMiniElfSingle(
            mini,
            "HotseatLayerGetxController.calHotseatOffsetY",
        )
        val workstationAllAppsStateTarget = fromMiniElfSingle(
            mini,
            "AllAppsTransitionController.isShowAllApps=",
        )
        val workstationAllAppsUpdateStateTarget = fromMiniElfSingle(
            mini,
            "AnimatorPlaybackController.updateShowAllAppsState",
        )
        val workstationPageChangedTarget = fromMiniElfSingle(
            mini,
            "LaptopWorkspaceGetxController.pageChanged",
        )
        val workstationJumpToPageTarget = fromMiniElfSingle(
            mini,
            "LaptopWorkspaceGetxController.jumpToPage",
        )
        val workstationPageFieldTargets = fromMiniElfSymbolList(
            mini,
            listOf(
                "GridOccupancyController._processScreenList",
                "DataClassifier.addSingleItemsInScreenRegionCellItems",
                "LaptopWorkspaceGetxController.isQuickCallScreenShowing",
                "RxList.value",
            ),
        )
        val allAppsBlurTarget = fromMiniElfSingle(
            mini,
            "DrawerViewBlurController.updateProgress",
        )
        val widgetGeometryTargets = fromMiniElfSymbolList(
            mini,
            listOf(
                "WidgetContainerWidget.widgetContainerHeight",
                "MiuiWidgetGetxController.initWidgetSize",
                "GridController.getMiuiWidgetSizeSpec",
            ),
        )
        val blurDegradeTarget = fromMiniElfSingle(
            mini,
            "_DockBackgroundViewState._scheduleBlurDegrade",
        )
        val blurBetterDownTarget = fromMiniElfSingle(
            mini,
            "enablePassBlurBetterDownForView",
        )
        val folderLayoutSyncTargets = fromMiniElfSymbolList(
            mini,
            listOf(
                "FolderLayoutStrategy.calItemSize",
                "FolderIconGetxController.putIfAbsent",
                "FolderIconGetxController.newPaddingHorizontal",
                "FolderIconGetxController.newPaddingVertical",
                "FolderLayoutStrategy.getPreviewItemInfo",
            ),
        )
        val folderOpenFixTargets = fromMiniElfSymbolSpecs(
            mini,
            listOf(
                "FolderGridViewGetxController.folderCellWidth" to 64L,
                "FolderGridViewGetxController.folderCellHeight" to 64L,
                "FolderGridViewGetxController._calibrateItemCellHeight" to 512L,
                "FolderClingGetxController.calGridItemPosition" to 512L,
                "FolderClingGetxController.calcPositionForCellX" to 512L,
                "FolderAnimController._refreshCachedGridParams" to 512L,
            ),
        )
        val dockIconSizeTarget = fromMiniElfDockIconTargets(mini)
        val folderPreviewDimTargets = fromMiniElfSymbolSpecs(
            mini,
            listOf(
                "BigFolderCommonStrategy.previewItemWidth" to 8L,
                "BigFolderCommonStrategy.previewItemHeight" to 8L,
            ),
        )
        val widgetCornerTarget = fromMiniElfSingle(
            mini,
            "RoundedCornerEnforcementUtils.computeEnforcedRadius",
        )
        val folderBlurTarget = fromMiniElfSingle(
            mini,
            "FolderClingBlurController._setFolderClingBlur",
        )
        val shortcutBlurTargets = fromMiniElfSymbolList(
            mini,
            listOf(
                "BlurLayerParams.getShortcutShowParams",
                "BlurUtilities.getShortcutMenuBlurRadiusPx",
            ),
        )
        val wsAllAppsBlurTarget = fromMiniElfSymbolList(
            mini,
            listOf(
                "LaptopAllAppsBlurBackground.build",
                "BlurUtilities.fastBlurWhenEnterOrExitAllApps",
                "BlurUtilities.fastBlur",
            ),
        )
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
            fromMiniElfSingle(mini, "MirrorIconManager.onDockVisible"),
            fromMiniElfSymbolList(mini, remoteViewsExtraSymbolNames),
            run {
                val base = fromMiniElfSymbolList(mini, widgetScaleSymbolNames)
                if (base.isEmpty()) "" else {
                    val mamlRad = fromMiniElfSingle(mini, "MamlWidgetGetxController.computeRoundedCornersRadius")
                    if (mamlRad.isNotEmpty()) "$base,$mamlRad" else base
                }
            },
        )
    }

    private fun fromMiniElfSymbolSpecs(data: ByteArray, specs: List<Pair<String, Long>>): String {
        val elf = Elf64(data)
        val sections = elf.sections()
        val pairs = specs.mapNotNull { (name, minSize) ->
            findSingleSymbol(elf, sections, name, minSize = minSize, maxSize = 65536L)
        }
        return if (pairs.size == specs.size && pairs.map { it.first }.distinct().size == specs.size) {
            pairs.joinToString(",") { "0x" + it.first.toString(16) + ":" + it.second }
        } else ""
    }

    private fun fromMiniElfSymbolList(data: ByteArray, names: List<String>): String {
        val elf = Elf64(data)
        val sections = elf.sections()
        val pairs = names.mapNotNull { spec -> findSymbolSpec(elf, sections, spec, maxSize = 65536L) }
        return if (pairs.size == names.size && pairs.map { it.first }.distinct().size == names.size) {
            pairs.joinToString(",") { "0x" + it.first.toString(16) + ":" + it.second }
        } else ""
    }

    private fun findSymbolSpec(
        elf: Elf64,
        sections: List<Elf64.Section>,
        spec: String,
        maxSize: Long = 65536L,
    ): Pair<Long, Long>? {
        if ('|' !in spec && '*' !in spec) {
            return findSingleSymbol(elf, sections, spec, maxSize = maxSize)
        }
        for (alt in spec.split('|')) {
            if ('*' !in alt) {
                findSingleSymbol(elf, sections, alt, maxSize = maxSize)?.let { return it }
            } else {
                val star = alt.indexOf('*')
                val prefix = alt.substring(0, star)
                val suffix = alt.substring(star + 1)
                findFirstPrefixSuffixSymbol(elf, sections, prefix, suffix, maxSize = maxSize)?.let { return it }
            }
        }
        return null
    }

    private fun findFirstPrefixSuffixSymbol(
        elf: Elf64,
        sections: List<Elf64.Section>,
        prefix: String,
        suffix: String,
        minSize: Long = 16L,
        maxSize: Long = 65536L,
    ): Pair<Long, Long>? {
        for (table in sections) {
            if (table.type != 2L || table.link !in sections.indices ||
                table.entrySize != 24L) continue
            val strings = sections[table.link]
            if (strings.type != 3L || table.size / 24L > 200_000L) continue
            val entries = (table.size / 24L).toInt()
            for (i in 0 until entries) {
                val pos = table.offset + i * 24L
                val strOff = elf.u32(pos)
                val type = elf.u8(pos + 4) and 15
                val shndx = elf.u16(pos + 6)
                val vaddr = elf.u64(pos + 8)
                val size = elf.u64(pos + 16)
                if (strOff == 0L || (type != 0 && type != 2) ||
                    shndx == 0 || vaddr < 0x4000L || vaddr % 4L != 0L ||
                    size !in minSize..maxSize) continue
                if (elf.matchesPrefixSuffix(strings, strOff, prefix, suffix)) {
                    return vaddr to size
                }
            }
        }
        return null
    }

    private fun fromMiniElfPadBypass(data: ByteArray): String {
        val elf = Elf64(data)
        val sections = elf.sections()
        val entries = folderPadBypassTargets.mapNotNull { (name, minScan) ->
            val pair = findSingleSymbol(elf, sections, name, maxSize = 65536L) ?: return@mapNotNull null
            val scanSize = maxOf(pair.second, minScan).coerceAtMost(65536L)
            "0x" + pair.first.toString(16) + ":" + scanSize
        }
        return entries.joinToString(",")
    }

    private fun findAllSymbols(
        elf: Elf64,
        sections: List<Elf64.Section>,
        requested: String,
        minSize: Long = 16L,
        maxSize: Long = 2048L,
    ): List<Pair<Long, Long>> {
        val hits = mutableSetOf<Pair<Long, Long>>()
        for (table in sections) {
            if (table.type != 2L || table.link !in sections.indices ||
                table.entrySize != 24L) continue
            val strings = sections[table.link]
            if (strings.type != 3L || table.size / 24L > 200_000L) continue
            for (i in 0 until (table.size / 24L).toInt()) {
                val pos = table.offset + i * 24L
                val strOff = elf.u32(pos)
                val type = elf.u8(pos + 4) and 15
                val shndx = elf.u16(pos + 6)
                val vaddr = elf.u64(pos + 8)
                val size = elf.u64(pos + 16)
                if (strOff == 0L || (type != 0 && type != 2) ||
                    shndx == 0 || vaddr < 0x4000L || vaddr % 4L != 0L ||
                    size !in minSize..maxSize) continue
                if (elf.equalsString(strings, strOff, requested)) hits.add(vaddr to size)
            }
        }
        return hits.sortedBy { it.first }
    }

    private fun fromMiniElfDockIconTargets(data: ByteArray): String {
        val elf = Elf64(data)
        val sections = elf.sections()
        val scale = findSingleSymbol(elf, sections, "HotSeatsConstants2.mHotSeatsScale", minSize = 32L)
            ?: return ""
        val actW = findSingleSymbol(elf, sections, "HotseatLayerGetxControllerPadNew.getItemActualWidth", minSize = 64L)
            ?: findSingleSymbol(elf, sections, "HotseatLayerGetxControllerPadNew._getItemActualWidth", minSize = 64L)
        val actH = findSingleSymbol(elf, sections, "HotseatLayerGetxControllerPadNew.getItemActualHeight", minSize = 64L)
            ?: findSingleSymbol(elf, sections, "HotseatLayerGetxControllerPadNew._getItemActualHeight", minSize = 64L)
        val iconWs = findAllSymbols(elf, sections, "ShortCutCommonMixin.launcherIconWidth", minSize = 128L).take(2)
        val iconHs = findAllSymbols(elf, sections, "ShortCutCommonMixin.launcherIconHeight", minSize = 128L).take(2)
        val out = buildList {
            add(scale)
            if (actW != null) add(actW)
            if (actH != null) add(actH)
            addAll(iconWs)
            addAll(iconHs)
        }
        return out.joinToString(",") { "0x" + it.first.toString(16) + ":" + it.second }
    }

    private fun findSingleSymbol(
        elf: Elf64,
        sections: List<Elf64.Section>,
        requested: String,
        minSize: Long = 16L,
        maxSize: Long = 2048L,
    ): Pair<Long, Long>? {
        val hits = mutableSetOf<Pair<Long, Long>>()
        for (table in sections) {
            if (table.type != 2L || table.link !in sections.indices ||
                table.entrySize != 24L) continue
            val strings = sections[table.link]
            if (strings.type != 3L || table.size / 24L > 200_000L) continue
            for (i in 0 until (table.size / 24L).toInt()) {
                val pos = table.offset + i * 24L
                val strOff = elf.u32(pos)
                val type = elf.u8(pos + 4) and 15
                val shndx = elf.u16(pos + 6)
                val vaddr = elf.u64(pos + 8)
                val size = elf.u64(pos + 16)
                if (strOff == 0L || (type != 0 && type != 2) ||
                    shndx == 0 || vaddr < 0x4000L || vaddr % 4L != 0L ||
                    size !in minSize..maxSize) continue
                if (elf.equalsString(strings, strOff, requested)) hits.add(vaddr to size)
            }
        }
        return hits.singleOrNull()
    }

    private fun fromMiniElfExtras(data: ByteArray): Triple<String, String, String> {
        val elf = Elf64(data)
        val sections = elf.sections()
        val layoutPairs = layoutSymbolNames.mapNotNull { name -> findSingleSymbol(elf, sections, name) }
        val layoutStr = if (layoutPairs.size == layoutSymbolNames.size &&
            layoutPairs.map { it.first }.distinct().size == layoutSymbolNames.size) {
            layoutPairs.joinToString(",") { pair -> "0x" + pair.first.toString(16) + ":" + pair.second }
        } else ""
        val marginPair = findSingleSymbol(elf, sections, HOME_MARGIN_CURRENT_CONFIG)
        val marginStr = marginPair?.let { pair -> "0x" + pair.first.toString(16) + ":" + pair.second } ?: ""
        val rvPairs = remoteViewsSymbolNames.mapNotNull { name ->
            findSingleSymbol(elf, sections, name, maxSize = 65536L)
        }
        val rvStr = if (rvPairs.size == remoteViewsSymbolNames.size &&
            rvPairs.map { it.first }.distinct().size == remoteViewsSymbolNames.size) {
            rvPairs.joinToString(",") { pair -> "0x" + pair.first.toString(16) + ":" + pair.second }
        } else ""
        return Triple(layoutStr, marginStr, rvStr)
    }

    private fun fromMiniElfSingle(data: ByteArray, symbolName: String): String {
        val elf = Elf64(data)
        val sections = elf.sections()
        val pair = findSingleSymbol(elf, sections, symbolName) ?: return ""
        return "0x" + pair.first.toString(16) + ":" + pair.second
    }

    /** Isolated parser can be exercised against synthetic ELF in unit tests. */
    fun fromMiniElf(data: ByteArray): String? {
        val elf = Elf64(data)
        val sections = elf.sections()
        val found = names.map { requested ->
            val hits = mutableSetOf<Pair<Long, Long>>()
            for (table in sections) {
                if (table.type != 2L || table.link !in sections.indices ||
                    table.entrySize != 24L) continue
                val strings = sections[table.link]
                if (strings.type != 3L || table.size / 24L > 200_000L) continue
                for (i in 0 until (table.size / 24L).toInt()) {
                    val pos = table.offset + i * 24L
                    val strOff = elf.u32(pos)
                    val type = elf.u8(pos + 4) and 15
                    val shndx = elf.u16(pos + 6)
                    val vaddr = elf.u64(pos + 8)
                    val size = elf.u64(pos + 16)
                    if (strOff == 0L || (type != 0 && type != 2) ||
                        shndx == 0 || vaddr < 0x4000L || vaddr % 4L != 0L ||
                        size !in 16L..2048L) continue
                    if (elf.equalsString(strings, strOff, requested))
                        hits.add(vaddr to size)
                }
            }
            hits.singleOrNull() ?: return null
        }
        if (found.map { pair -> pair.first }.distinct().size != 3) return null
        fun format(pairs: List<Pair<Long, Long>>) = pairs.joinToString(",") { pair ->
            "0x" + pair.first.toString(16) + ":" + pair.second
        }
        val gate = format(found)
        val probes = mutableListOf<Pair<Long, Long>>()
        var pipelineComplete = true
        for (requested in pipelineNames) {
            val hits = mutableSetOf<Pair<Long, Long>>()
            for (table in sections) {
                if (table.type != 2L || table.link !in sections.indices ||
                    table.entrySize != 24L) continue
                val strings = sections[table.link]
                if (strings.type != 3L || table.size / 24L > 200_000L) continue
                for (i in 0 until (table.size / 24L).toInt()) {
                    val pos = table.offset + i * 24L
                    val strOff = elf.u32(pos)
                    val kind = elf.u8(pos + 4) and 15
                    val section = elf.u16(pos + 6)
                    val value = elf.u64(pos + 8)
                    val size = elf.u64(pos + 16)
                    if (strOff == 0L || (kind != 0 && kind != 2) || section == 0 ||
                        value < 0x4000 || value % 4 != 0L || size !in 16L..2048L) continue
                    if (elf.equalsString(strings,strOff,requested)) hits.add(value to size)
                }
            }
            val hit = hits.singleOrNull()
            if (hit == null) {
                pipelineComplete = false
                break
            }
            probes.add(hit)
        }
        val pipelineTargets = pipelineComplete &&
            (found + probes).map { pair -> pair.first }.distinct().size == 7
        val pipeline = if (pipelineTargets) format(probes) else ""
        val passBlurHits = mutableSetOf<Pair<Long, Long>>()
        val recentsBlurHits = mutableSetOf<Pair<Long, Long>>()
        val recentsHoldHits = mutableSetOf<Pair<Long, Long>>()
        for (table in sections) {
            if (table.type != 2L || table.link !in sections.indices ||
                table.entrySize != 24L) continue
            val strings = sections[table.link]
            if (strings.type != 3L || table.size / 24L > 200_000L) continue
            for (i in 0 until (table.size / 24L).toInt()) {
                val pos = table.offset + i * 24L
                val strOff = elf.u32(pos)
                val type = elf.u8(pos + 4) and 15
                val shndx = elf.u16(pos + 6)
                val vaddr = elf.u64(pos + 8)
                val size = elf.u64(pos + 16)
                if (strOff == 0L || (type != 0 && type != 2) || shndx == 0 ||
                    vaddr < 0x4000L || vaddr % 4L != 0L || size !in 16L..2048L) continue
                if (elf.equalsString(strings, strOff, PASS_BLUR_SUPPORTED))
                    passBlurHits.add(vaddr to size)
                else if (elf.equalsString(strings, strOff, RECENTS_BLUR_RADIUS))
                    recentsBlurHits.add(vaddr to size)
                else if (elf.equalsString(strings, strOff, RECENTS_HOME_HOLD_PARAMS))
                    recentsHoldHits.add(vaddr to size)
            }
        }
        val passBlur = passBlurHits.singleOrNull()
        val passBlurTarget = passBlur?.takeIf { target ->
            found.none { pair -> pair.first == target.first } &&
                probes.none { pair -> pair.first == target.first }
        }?.let { target -> format(listOf(target)) } ?: ""
        val recentsBlur = recentsBlurHits.singleOrNull()?.takeIf { target ->
            found.none { pair -> pair.first == target.first } &&
                probes.none { pair -> pair.first == target.first } &&
                passBlur?.first != target.first
        }
        val recentsHold = recentsHoldHits.singleOrNull()?.takeIf { target ->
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
            val hits = mutableSetOf<Pair<Long, Long>>()
            for (table in sections) {
                if (table.type != 2L || table.link !in sections.indices ||
                    table.entrySize != 24L) continue
                val strings = sections[table.link]
                if (strings.type != 3L || table.size / 24L > 200_000L) continue
                for (i in 0 until (table.size / 24L).toInt()) {
                    val pos = table.offset + i * 24L
                    val strOff = elf.u32(pos)
                    val type = elf.u8(pos + 4) and 15
                    val shndx = elf.u16(pos + 6)
                    val vaddr = elf.u64(pos + 8)
                    val size = elf.u64(pos + 16)
                    if (strOff == 0L || (type != 0 && type != 2) || shndx == 0 ||
                        vaddr < 0x4000L || vaddr % 4L != 0L || size !in 16L..2048L) continue
                    if (elf.equalsString(strings, strOff, requested)) hits.add(vaddr to size)
                }
            }
            val hit = hits.singleOrNull()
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
        fun equalsString(s: Section, offset: Long, target: String): Boolean {
            if (offset < 0 || offset >= s.size || s.offset < 0 ||
                s.offset > data.size || s.size > data.size - s.offset ||
                target.length.toLong() >= s.size - offset) return false
            val start = s.offset + offset
            for (i in target.indices)
                if (data[(start+i).toInt()].toInt() != target[i].code) return false
            return data[(start+target.length).toInt()] == 0.toByte()
        }
        fun matchesPrefixSuffix(s: Section, offset: Long, prefix: String, suffix: String): Boolean {
            if (offset < 0 || offset >= s.size || s.offset < 0 ||
                s.offset > data.size || s.size > data.size - s.offset) return false
            val start = s.offset + offset
            val limit = minOf(s.offset + s.size, data.size.toLong())
            if (start + prefix.length.toLong() + suffix.length.toLong() >= limit) return false
            for (i in prefix.indices)
                if (data[(start + i).toInt()].toInt() != prefix[i].code) return false
            var end = start + prefix.length.toLong()
            while (end < limit && end - start < 256L && data[end.toInt()] != 0.toByte()) end++
            if (end >= limit || data[end.toInt()] != 0.toByte()) return false
            val len = (end - start).toInt()
            if (len < prefix.length + suffix.length) return false
            val sufStart = (end - suffix.length.toLong()).toInt()
            for (i in suffix.indices)
                if (data[sufStart + i].toInt() != suffix[i].code) return false
            return true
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
