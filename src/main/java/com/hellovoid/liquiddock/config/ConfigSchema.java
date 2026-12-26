package com.hellovoid.liquiddock.config;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

/**
 * The current persisted configuration contract. UI, runtime, and JSON export defaults
 * may differ intentionally; no legacy key migrations are performed.
 */
public final class ConfigSchema {
    private ConfigSchema() {}

    static final class RegistrationAuthority {
        private RegistrationAuthority() {}
    }

    private static final RegistrationAuthority REGISTRATION_AUTHORITY =
            new RegistrationAuthority();

    public static final class Core {
        public static final ConfigKey<Boolean> ENABLED = bool(
                "liquiddock_enabled", true, true, true, ConfigKey.ExportMode.ALWAYS);

        private Core() {}
    }

    public static final class Animation {
        /** Hide background Workspace glass during app animations; animated icon is exempt. */
        public static final ConfigKey<Boolean> HIDE_WORKSPACE_GLASS_DURING_APP = bool(
                "animation_hide_workspace_glass_during_app", true, true, true,
                ConfigKey.ExportMode.ALWAYS);
        /** Hide non-target Dock icon glass during app animations, not the Dock body. */
        public static final ConfigKey<Boolean> HIDE_DOCK_ICONS_DURING_APP = bool(
                "animation_hide_dock_icons_during_app", true, true, true,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> WORKSPACE_VISIBILITY = integer(
                "animation_workspace_visibility_ms", 450, 450, 450, 0, 2000,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> APP_RETURN_GLASS_FADE_START_BEFORE_END = integer(
                "animation_app_return_glass_fade_ms", 600, 600, 600, 0, 2000,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> APP_RETURN_GLASS_FADE_DURATION = integer(
                "animation_app_return_glass_fade_duration_ms", 450, 450, 450, 0, 2000,
                ConfigKey.ExportMode.ALWAYS);
        // Unlock fly-in uses its own motion fade. The ordinary Workspace
        // visibility preset is intentionally 0ms and must not disable unlock.
        public static final ConfigKey<Integer> UNLOCK_GLASS_FADE = integer(
                "animation_unlock_glass_fade_ms", 450, 450, 450, 0, 2000,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> FOLDER_OPEN_GLASS_FADE = integer(
                "animation_folder_open_glass_fade_ms", 180, 180, 180, 0, 2000,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRESS_IN = integer(
                "animation_press_in_ms", 90, 90, 90, 0, 2000,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRESS_OUT = integer(
                "animation_press_out_ms", 160, 160, 160, 0, 2000,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DOCK_RESIZE = integer(
                "animation_dock_resize_ms", 180, 180, 180, 0, 2000,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> SHORTCUT_POPUP_DISMISS_FADE = integer(
                "animation_shortcut_popup_dismiss_fade_ms", 90, 90, 90, 0, 2000,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> SECURITY_CENTER_EXIT_FADE = integer(
                "animation_security_center_exit_fade_ms", 80, 80, 80, 0, 2000,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> SETTINGS_PAGE = integer(
                "animation_settings_page_ms", 300, 300, 300, 0, 2000,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> HIDE_GESTURE_HANDLE_HOME_RECENTS = bool(
                "animation_hide_gesture_handle_home_recents",
                false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> SYSTEM_UI_HEADER_GRADIENT_BLUR = bool(
                "systemui_header_gradient_blur", false, false, false,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> DISABLE_WALLPAPER_ZOOM = bool(
                "animation_disable_wallpaper_zoom",
                false, false, false, ConfigKey.ExportMode.ALWAYS);

        private Animation() {}
    }

    public static final class Grid {
        public static final ConfigKey<Boolean> ENABLED = bool(
                "grid_enabled", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> NATIVE_HOOK_SAFETY = bool(
                "os4_native_hook_safety", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> COLUMNS = integer(
                "grid_columns", 8, 8, 8, 2, 10, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> ROWS = integer(
                "grid_rows", 4, 4, 4, 2, 10, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> ICON_SIZE_ENABLED = bool(
                "launcher450_icon_size_enabled", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> BIG_FOLDER_ENABLED = bool(
                "os4_big_folder_enabled", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> BIG_FOLDER_ALIGN_ICON_ENABLED = bool(
                "os4_big_folder_align_icon_enabled", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> BIG_FOLDER_TITLE_ENABLED = bool(
                "os4_big_folder_title_enabled", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> FOLDER_SWIPE_PAGE_ENABLED = bool(
                "os4_folder_swipe_page_enabled", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> FOLDER_PREVIEW_INSET = integer(
                "os4_folder_preview_inset", 0, 0, 0, -24, 32, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> FOLDER_GRID_ENABLED = bool(
                "os4_folder_grid_enabled", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> FOLDER_GRID_COLUMNS = integer(
                "os4_folder_grid_columns", 4, 4, 4, 2, 8, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> FOLDER_GRID_ROWS = integer(
                "os4_folder_grid_rows", 3, 3, 3, 2, 8, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> WIDGET_1X1_TO_2X2_ENABLED = bool(
                "os4_widget_1x1_to_2x2_enabled", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> PREVENT_WIDGET_STRETCH = bool(
                "os4_widget_prevent_stretch_enabled", false, false, false,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> ICON_SIZE_PERCENT = integer(
                "launcher450_icon_size_percent", 100, 100, 100, 80, 120,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DOCK_ICON_SIZE_PERCENT = integer(
                "launcher450_dock_icon_size_percent", 100, 100, 100, 70, 130,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> WS_ICON_SIZE_PERCENT = integer(
                "launcher450_ws_icon_size_percent", 100, 100, 100, 70, 130,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> WS_DOCK_ICON_SIZE_PERCENT = integer(
                "launcher450_ws_dock_icon_size_percent", 100, 100, 100, 70, 130,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> FOLDER_ICON_SIZE_2X2 = integer(
                "launcher450_folder_icon_size_2x2", 100, 100, 100, 70, 130,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> FOLDER_ICON_SIZE_2X2_9 = integer(
                "launcher450_folder_icon_size_2x2_9", 100, 100, 100, 70, 130,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> FOLDER_ICON_SIZE_1X2 = integer(
                "launcher450_folder_icon_size_1x2", 100, 100, 100, 70, 130,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> FOLDER_ICON_SIZE_2X1 = integer(
                "launcher450_folder_icon_size_2x1", 100, 100, 100, 70, 130,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> FOLDER_ICON_SIZE_4X2 = integer(
                "launcher450_folder_icon_size_4x2", 100, 100, 100, 70, 130,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> FOLDER_ICON_SIZE_4X2_6X3 = integer(
                "launcher450_folder_icon_size_4x2_6x3", 100, 100, 100, 70, 130,
                ConfigKey.ExportMode.ALWAYS);

        public static final ConfigKey<Integer> LANDSCAPE_HORIZONTAL_DISTANCE = dp(
                "grid_landscape_horizontal_distance", 0, 0, 0, -600, 600,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> LANDSCAPE_TOP_DISTANCE = dp(
                "grid_landscape_top_distance", 0, 0, 0, -600, 600,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> LANDSCAPE_BOTTOM_DISTANCE = dp(
                "grid_landscape_bottom_distance", 0, 0, 0, -600, 600,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PORTRAIT_HORIZONTAL_DISTANCE = dp(
                "grid_portrait_horizontal_distance", 0, 0, 0, -600, 600,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PORTRAIT_TOP_DISTANCE = dp(
                "grid_portrait_top_distance", 0, 0, 0, -600, 600,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PORTRAIT_BOTTOM_DISTANCE = dp(
                "grid_portrait_bottom_distance", 0, 0, 0, -600, 600,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> SPLIT_HORIZONTAL_OFFSET = dp(
                "grid_split_horizontal_offset", 0, 0, 0, -600, 600,
                ConfigKey.ExportMode.ALWAYS);

        // Current grid geometry uses axis distances and independent row gaps.
        public static final ConfigKey<Integer> LANDSCAPE_ROW_GAP = dp(
                "grid_landscape_row_gap", 0, null, 0, -200, 400,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PORTRAIT_ROW_GAP = dp(
                "grid_portrait_row_gap", 0, null, 0, -200, 400,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> LANDSCAPE_INDICATOR_Y = dp(
                "indicator_landscape_y", 0, 0, 0, -160, 160,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PORTRAIT_INDICATOR_Y = dp(
                "indicator_portrait_y", 0, 0, 0, -160, 160,
                ConfigKey.ExportMode.ALWAYS);

        private Grid() {}
    }

    public static final class Dock {
        public static final ConfigKey<Boolean> ENABLED = bool(
                "dock_customization", true, true, true, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> HIDE_MIRROR_SHORTCUT = bool(
                "dock_hide_mirror_shortcut", false, false, false,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> HIDE_RECENT_TASK_ICONS = bool(
                "dock_hide_recent_task_icons", false, false, false,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> FRAME_SYNC = bool(
                "dock_frame_sync", true, true, true, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> RESIZE_ANIMATION = bool(
                "dock_resize_animation", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> SMOOTH_RESIZE_ANIMATION = bool(
                "dock_smooth_resize_animation", true, true, true, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> WIDTH_OFFSET = dp(
                "width_offset", 0, 0, 0, -80, 80, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> HEIGHT_OFFSET = dp(
                "height_offset", 0, 0, 0, -80, 80, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> SPACING = dp(
                "dock_spacing", 0, 0, 0, -8, 12, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> BOTTOM_OFFSET = dp(
                "dock_bottom_offset", 0, 0, 0, -30, 40, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> BLUR_RADIUS = integer(
                "blur_radius", 100, 100, 100, 0, 400, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> CORNER_OFFSET = dp(
                "corner_offset", -1, -1, -1, -50, 100, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> BLUR_CORNER_OFFSET = dp(
                "blur_corner_offset", 0, 0, 0, -50, 100, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> SQUIRCLE = bool(
                "squircle", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> FILL_DIFF = bool(
                "fill_diff", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> STROKE_ENABLED = bool(
                "dock_stroke", true, true, true, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> SQUIRCLE_CONTROL_POINT = integer(
                "sq_outer_cp", 58, 58, 58, 40, 80, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> SQUIRCLE_STROKE_WIDTH = dp(
                "sq_stroke_w", 1, 4, 4, 0, 10, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> SQUIRCLE_STROKE_OFFSET = dp(
                "sq_stroke_off", 3, 8, 8, 0, 16, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> FILL_DIFF_STROKE_WIDTH = dp(
                "stroke_w", 1, 2, 2, 0, 6, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> STANDARD_STROKE_WIDTH = dp(
                "std_stroke_w", 1, 4, 4, 0, 10, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> STROKE_RED = integer(
                "stroke_base_r", 255, 255, 255, 0, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> STROKE_GREEN = integer(
                "stroke_base_g", 255, 255, 255, 0, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> STROKE_BLUE = integer(
                "stroke_base_b", 255, 255, 255, 0, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> STROKE_ALPHA = integer(
                "stroke_base_alpha", 255, 255, 255, 0, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> STROKE_SHADOW = bool(
                "stroke_shadow", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> STROKE_SHADOW_RADIUS = dp(
                "shadow_radius", 3, 8, 8, 1, 24, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> STROKE_SHADOW_ALPHA = integer(
                "shadow_alpha", 70, 70, 70, 0, 200, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> SHADOW_ENABLED = bool(
                "dock_shadow", true, true, true, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> SHADOW_RADIUS = dp(
                "dock_shadow_radius", 15, 42, 42, 1, 40, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> SHADOW_SIZE = dp(
                "dock_shadow_size", 18, 52, 52, 1, 60, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> SHADOW_ALPHA = integer(
                "dock_shadow_alpha", 140, 140, 140, 0, 200, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> SHADOW_Y = dp(
                "dock_shadow_y", 4, 12, 12, -24, 24, ConfigKey.ExportMode.ALWAYS);
        private Dock() {}
    }

    public static final class Divider {
        // Divider width/Y are current raw tenths-of-dp integers in JSON and preferences.
        // DIRECT preserves the storage contract without a DP_TENTHS sidecar.
        public static final ConfigKey<Boolean> ENABLED = bool(
                "dock_divider_enabled", false, null, false, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> WIDTH_DP = integer(
                "dock_divider_width_dp", 10, null, 0, 0, 160, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> HEIGHT_SCALE = integer(
                "dock_divider_height_scale", 60, null, 0, 0, 200, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> Y_OFFSET_DP = integer(
                "dock_divider_y_offset", 0, null, 0, -80, 80, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> COLOR_RED = integer(
                "dock_divider_color_r", 255, null, 0, 0, 255, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> COLOR_GREEN = integer(
                "dock_divider_color_g", 255, null, 0, 0, 255, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> COLOR_BLUE = integer(
                "dock_divider_color_b", 255, null, 0, 0, 255, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> ALPHA = integer(
                "dock_divider_alpha", 128, null, 0, 0, 255, ConfigKey.ExportMode.IF_PRESENT);

        private Divider() {}
    }

    public static final class Glass {
        public static final ConfigKey<Boolean> CONTINUOUS_CORNERS = bool(
                "liquid_continuous_corners", true, true, true, ConfigKey.ExportMode.ALWAYS);
        // Whole-silhouette cast shadow and optically lit SDF contour are distinct
        // from Prismal's interior optical shading and OS4 light-facing highlights.
        // Both are opt-in to preserve rendering with older presets and OEM native shadows.
        public static final ConfigKey<Boolean> OUTER_SHADOW_ENABLED = bool(
                "liquid_outer_shadow_enabled", true, true, true, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> OUTER_SHADOW_RADIUS = dp(
                "liquid_outer_shadow_radius", 5, 5, 5, 0, 24, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> OUTER_SHADOW_OFFSET_Y = dp(
                "liquid_outer_shadow_offset_y", 0, 0, 0, -16, 16, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> OUTER_SHADOW_RED = integer(
                "liquid_outer_shadow_r", 0, 0, 0, 0, 255, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> OUTER_SHADOW_GREEN = integer(
                "liquid_outer_shadow_g", 0, 0, 0, 0, 255, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> OUTER_SHADOW_BLUE = integer(
                "liquid_outer_shadow_b", 0, 0, 0, 0, 255, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> OUTER_SHADOW_ALPHA = integer(
                "liquid_outer_shadow_alpha", 8, 8, 8, 0, 255, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> OUTER_SHADOW_LIGHT_FOLLOW = integer(
                "liquid_outer_shadow_light_follow", 65, 65, 65, 0, 100, ConfigKey.ExportMode.IF_PRESENT);
        // Light-derived high-contrast narrow contour; independent of whole shadow.
        // Defaults off and preserves the existing Prismal OS4 light-facing rim.
        public static final ConfigKey<Boolean> BACKLIT_ENABLED = bool(
                "liquid_backlit_enabled", true, true, true, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> BACKLIT_WIDTH = dp(
                "liquid_backlit_width", 0, 0, 0, 0, 5, ConfigKey.ExportMode.IF_PRESENT)
                .withDefaultDpTenths(4);
        public static final ConfigKey<Integer> BACKLIT_STRENGTH = integer(
                "liquid_backlit_strength", 20, 20, 20, 0, 100, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> BACKLIT_SOFTNESS = integer(
                "liquid_backlit_softness", 68, 68, 68, 5, 200, ConfigKey.ExportMode.IF_PRESENT);
        /** Angular reach of visible dark contour, not its width or opacity. */
        public static final ConfigKey<Integer> BACKLIT_EXTENT = integer(
                "liquid_backlit_extent", 100, 100, 100, 0, 100, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Boolean> ENABLED = bool(
                "liquid_glass", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> SOFT_GLASS_ENABLED = bool(
                "liquid_soft_glass_enabled", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> PHONE_DOCK_GLASS = bool(
                "phone_dock_glass", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> WALLPAPER_FLICKER_FIX = bool(
                "liquid_wallpaper_flicker_fix", false, false, false,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> SECURITY_CENTER_GLASS = bool(
                "liquid_security_center_glass", false, false, false,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> SECURITY_CENTER_EXTRA_PANELS_GLASS = bool(
                "liquid_security_center_extra_panels_glass", false, false, false,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> SYSTEMUI_HANDLE_MENU_GLASS = bool(
                "liquid_systemui_handle_menu_glass", false, false, false,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> SHORTCUT_POPUP_GLASS = bool(
                "liquid_shortcut_popup_glass", true, true, true,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> SHORTCUT_POPUP_DARK_MODE = bool(
                "liquid_shortcut_popup_dark_mode", true, true, true,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> SHORTCUT_POPUP_DARK_TEXT = bool(
                "liquid_shortcut_popup_dark_text", true, true, true,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> UNINSTALL_DIALOG_GLASS = bool(
                "liquid_uninstall_dialog_glass", true, true, true,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DIALOG_CORNER_RADIUS = dp(
                "liquid_dialog_corner_radius", -1, -1, -1, -1, 160, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> SHORTCUT_POPUP_CORNER_RADIUS = dp(
                "liquid_shortcut_popup_corner_radius", -1, -1, -1, -1, 160, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> HANDLE_MENU_CORNER_RADIUS = dp(
                "liquid_handle_menu_corner_radius", -1, -1, -1, -1, 160, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Boolean> DIALOG_DISABLE_DIMMING = bool(
                "liquid_dialog_disable_dimming", false, false, false,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> DIALOG_DARK_MODE = bool(
                "liquid_dialog_dark_mode", false, false, false,
                ConfigKey.ExportMode.ALWAYS);
        // Appearance overrides are IF_PRESENT so an untouched dialog profile follows the
        // current global Prismal material instead of freezing a copied default.
        public static final ConfigKey<Integer> DIALOG_BLUR = integer(
                "liquid_dialog_blur", 0, null, 0, 0, 60,
                ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> DIALOG_TINT_RED = integer(
                "liquid_dialog_tint_r", 0, null, 0, 0, 255,
                ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> DIALOG_TINT_GREEN = integer(
                "liquid_dialog_tint_g", 0, null, 0, 0, 255,
                ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> DIALOG_TINT_BLUE = integer(
                "liquid_dialog_tint_b", 255, null, 255, 0, 255,
                ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> DIALOG_TINT_ALPHA = integer(
                "liquid_dialog_tint_alpha", 35, null, 35, 0, 255,
                ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Boolean> WIDGET_GLASS = bool(
                "liquid_widget_glass", true, true, true, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> USE_DRAG_MATERIAL = bool(
                "glass_use_drag_material", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> DISABLE_STATIONARY_DOWNSAMPLE = bool(
                "liquid_disable_stationary_downsample", false, false, false, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> STATIONARY_SAMPLING_SCALE = integer(
                "liquid_stationary_sampling_scale", 100, 100, 100, 25, 100, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Boolean> SCROLL_MOTION_SAMPLING_CAP = bool(
                "liquid_scroll_sampling_cap", true, true, true, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> SCROLL_MOTION_SAMPLING_SCALE = integer(
                "liquid_scroll_sampling_scale", 50, 50, 50, 25, 100, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Boolean> MOTION_DOWNSAMPLE = bool(
                "liquid_motion_downsample", true, true, true, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Boolean> WIDGET_DARK_CONTENT = bool(
                "liquid_widget_dark_content", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> WIDGET_FORCE_DARK_MODE = bool(
                "liquid_widget_force_dark_mode", false, false, false, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Boolean> ICON_GLASS = bool(
                "liquid_icon_glass", true, true, true, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> OS4_ICON_GLASS_DOWNSAMPLE = bool(
                "liquid_os4_icon_glass_downsample", true, true, true, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Boolean> OS4_WS_ALLAPPS_PAUSE_GLASS = bool(
                "liquid_os4_ws_allapps_pause_glass", true, true, true, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Boolean> OS4_ICON_RETURN_FADE = bool(
                "liquid_os4_icon_return_fade", false, false, false, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Boolean> OS4_ICON_GLASS_FIXED_WALLPAPER = bool(
                "liquid_os4_icon_glass_fixed_wallpaper", false, false, false, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Boolean> FUNCTIONAL_DOCK_ICON_GLASS = bool(
                "liquid_functional_dock_icon_glass", false, false, false,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> RECENTS_CAPSULE_GLASS = bool(
                "liquid_recents_capsule_glass", true, true, true,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> ICON_SIZE_OFFSET = dp(
                "liquid_icon_size_offset", 0, 0, 0, -40, 40, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> ICON_CORNER_RADIUS = dp(
                "liquid_icon_corner_radius", 0, 0, 0, 0, 128, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> WIDGET_SIZE_OFFSET = dp(
                "liquid_widget_size_offset", 0, 0, 0, -40, 40, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> WIDGET_2X2_BG_OFFSET_X = dp(
                "liquid_widget_2x2_bg_offset_x", 0, 0, 0, -40, 40, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> WIDGET_2X2_BG_OFFSET_Y = dp(
                "liquid_widget_2x2_bg_offset_y", 0, 0, 0, -40, 40, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> WIDGET_4X2_BG_OFFSET_X = dp(
                "liquid_widget_4x2_bg_offset_x", 0, 0, 0, -40, 40, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> WIDGET_4X2_BG_OFFSET_Y = dp(
                "liquid_widget_4x2_bg_offset_y", 0, 0, 0, -40, 40, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> WIDGET_4X4_BG_OFFSET_X = dp(
                "liquid_widget_4x4_bg_offset_x", 0, 0, 0, -40, 40, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> WIDGET_4X4_BG_OFFSET_Y = dp(
                "liquid_widget_4x4_bg_offset_y", 0, 0, 0, -40, 40, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> WIDGET_CORNER_RADIUS = dp(
                "liquid_widget_corner_radius", 0, 0, 0, 0, 128, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> SMALL_FOLDER_GLASS = bool(
                "liquid_small_folder_glass", true, true, true, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> SMALL_FOLDER_SIZE_OFFSET = dp(
                "liquid_small_folder_size_offset", 0, 0, 0, -40, 40, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> SMALL_FOLDER_CORNER_RADIUS = dp(
                "liquid_small_folder_corner_radius", 0, 0, 0, 0, 128, ConfigKey.ExportMode.ALWAYS);
        // Controls the independent expanded-folder wallpaper source, its
        // native animation hooks, rendering and material replacement.
        // Read at Launcher hook-install time: changing requires Launcher restart.
        public static final ConfigKey<Boolean> OPEN_FOLDER_GLASS = bool(
                "open_folder_glass_enabled", true, true, true, ConfigKey.ExportMode.ALWAYS);
        // Dedicated optics for the frozen desktop image inside an opened folder.
        public static final ConfigKey<Integer> OPEN_FOLDER_BLUR = integer(
                "open_folder_glass_blur", 6, 6, 6, 0, 60, ConfigKey.ExportMode.ALWAYS);
        // Launcher BlurUtils.fastBlur receives a normalized strength (0..1).
        // This is intentionally independent of the frozen Prismal image's px radius.
        public static final ConfigKey<Integer> OPEN_FOLDER_NATIVE_BLUR_PERCENT = integer(
                "open_folder_native_blur_percent", 22, 22, 22, 0, 100, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OPEN_FOLDER_IOR = integer(
                "open_folder_glass_ior", 155, 155, 155, 100, 200, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OPEN_FOLDER_THICKNESS = integer(
                "open_folder_glass_thickness", 18, 18, 18, 1, 60, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OPEN_FOLDER_TINT_ALPHA = integer(
                "open_folder_glass_tint_alpha", 35, 35, 35, 0, 255, ConfigKey.ExportMode.ALWAYS);
        // -1 inherits the current global solid fill; 0..255 independently overrides it.
        public static final ConfigKey<Integer> OPEN_FOLDER_BASE_COLOR_RED = integer(
                "open_folder_base_color_r", -1, -1, -1, -1, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OPEN_FOLDER_BASE_COLOR_GREEN = integer(
                "open_folder_base_color_g", -1, -1, -1, -1, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OPEN_FOLDER_BASE_COLOR_BLUE = integer(
                "open_folder_base_color_b", -1, -1, -1, -1, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OPEN_FOLDER_BASE_COLOR_ALPHA = integer(
                "open_folder_base_color_alpha", -1, -1, -1, -1, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> LARGE_FOLDER_NATIVE_OUTLINE = bool(
                "large_folder_native_outline", true, true, true, ConfigKey.ExportMode.ALWAYS);
        // Opt-in only: repair marked, database-backed 2x2 folders on custom
        // Launchers that overwrite spans when FolderInfo.load() runs.
        public static final ConfigKey<Boolean> MINGOU_LARGE_FOLDER_COMPAT = bool(
                "mingou_large_folder_compat", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> LARGE_FOLDER_PREVIEW_ICON_PERCENT = integer(
                "large_folder_preview_icon_percent", 100, 100, 100, 60, 110,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> LARGE_FOLDER_GLASS = bool(
                "liquid_large_folder_glass", true, true, true, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> LARGE_FOLDER_SIZE_OFFSET = dp(
                "liquid_large_folder_size_offset", 0, 0, 0, -40, 40, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> LARGE_FOLDER_2X1_BG_OFFSET_X = dp(
                "liquid_large_folder_2x1_bg_offset_x", 0, 0, 0, -40, 40, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> LARGE_FOLDER_2X1_BG_OFFSET_Y = dp(
                "liquid_large_folder_2x1_bg_offset_y", 0, 0, 0, -40, 40, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> LARGE_FOLDER_2X2_BG_OFFSET_X = dp(
                "liquid_large_folder_2x2_bg_offset_x", 0, 0, 0, -40, 40, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> LARGE_FOLDER_2X2_BG_OFFSET_Y = dp(
                "liquid_large_folder_2x2_bg_offset_y", 0, 0, 0, -40, 40, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> LARGE_FOLDER_1X2_BG_OFFSET_X = dp(
                "liquid_large_folder_1x2_bg_offset_x", 0, 0, 0, -40, 40, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> LARGE_FOLDER_1X2_BG_OFFSET_Y = dp(
                "liquid_large_folder_1x2_bg_offset_y", 0, 0, 0, -40, 40, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> LARGE_FOLDER_4X2_BG_OFFSET_X = dp(
                "liquid_large_folder_4x2_bg_offset_x", 0, 0, 0, -40, 40, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> LARGE_FOLDER_4X2_BG_OFFSET_Y = dp(
                "liquid_large_folder_4x2_bg_offset_y", 0, 0, 0, -40, 40, ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> LARGE_FOLDER_CORNER_RADIUS = dp(
                "liquid_large_folder_corner_radius", 0, 0, 0, 0, 128, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> LARGE_FOLDER_2X1_CORNER_RADIUS = dp(
                "liquid_large_folder_2x1_corner_radius", 0, 0, 0, 0, 128, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<String> BLUR_MODE = string(
                "liquid_blur_mode", "advanced_material", "advanced_material", "advanced_material",
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> BLUR = dp(
                "liquid_blur", 7, 7, 7, 0, 60, ConfigKey.ExportMode.ALWAYS)
                .withDefaultDpTenths(72);
        public static final ConfigKey<Integer> CHROMATIC = integer(
                "liquid_chromatic", 9, 9, 9, 0, 40, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> TINT_ALPHA = integer(
                "liquid_tint_alpha", 0, 0, 0, 0, 255, ConfigKey.ExportMode.ALWAYS);
        // Independent opaque fill. Default alpha=0 preserves every existing glass appearance.
        public static final ConfigKey<Integer> BASE_COLOR_RED = integer(
                "liquid_base_color_r", 255, 255, 255, 0, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> BASE_COLOR_GREEN = integer(
                "liquid_base_color_g", 255, 255, 255, 0, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> BASE_COLOR_BLUE = integer(
                "liquid_base_color_b", 255, 255, 255, 0, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> BASE_COLOR_ALPHA = integer(
                "liquid_base_color_alpha", 0, 0, 0, 0, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> CAPTURE_FPS = integer(
                "liquid_capture_power_limit_fps", 20, 20, 20, 5, 60, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> CAPTURE_STOP_DELAY = integer(
                "liquid_capture_stop_delay", 150, 150, 150, 0, 10000, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> THICKNESS = dp(
                "liquid_thickness", 18, 18, 18, 1, 60, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> IOR = integer(
                "liquid_ior", 155, 155, 155, 100, 200, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> NORMAL_STRENGTH = integer(
                "liquid_normal_strength", 115, 115, 115, 0, 300, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DOME = integer(
                "liquid_dome", 130, 130, 130, 0, 200, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> LENS_REFRACTION = dp(
                "liquid_lens_refraction", 1, 1, 1, 0, 8, ConfigKey.ExportMode.ALWAYS)
                .withDefaultDpTenths(13);
        public static final ConfigKey<Integer> CAPTURE_SCALE = integer(
                "liquid_capture_scale", 50, 50, 50, 10, 100, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PASSBLUR_CAPTURE_SCALE = integer(
                PassBlurQualityKeys.CAPTURE_SCALE,
                PassBlurQualityKeys.CAPTURE_SCALE_DEFAULT,
                PassBlurQualityKeys.CAPTURE_SCALE_DEFAULT,
                PassBlurQualityKeys.CAPTURE_SCALE_DEFAULT,
                PassBlurQualityKeys.CAPTURE_SCALE_MIN, PassBlurQualityKeys.CAPTURE_SCALE_MAX,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PASSBLUR_RENDER_FPS = integer(
                PassBlurQualityKeys.RENDER_FPS,
                PassBlurQualityKeys.RENDER_FPS_DEFAULT,
                PassBlurQualityKeys.RENDER_FPS_DEFAULT,
                PassBlurQualityKeys.RENDER_FPS_DEFAULT,
                PassBlurQualityKeys.RENDER_FPS_MIN, PassBlurQualityKeys.RENDER_FPS_MAX,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> DYNAMIC_APP_CAPTURE = bool(
                "liquid_dynamic_app_capture", true, true, true, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> FULLSCREEN_CAPTURE = bool(
                "liquid_capture_fullscreen", true, true, true, ConfigKey.ExportMode.NEVER);
        public static final ConfigKey<Integer> DYNAMIC_APP_PROBE_FPS = integer(
                "liquid_dynamic_app_probe_fps", 3, 3, 3, 1, 10, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DYNAMIC_MOTION_THRESHOLD = integer(
                "liquid_dynamic_motion_threshold", 12, 12, 12, 1, 240, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DYNAMIC_BIT_THRESHOLD = integer(
                "liquid_dynamic_bit_threshold", 18, 18, 18, 1, 64, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DYNAMIC_HOLD_MS = integer(
                "liquid_dynamic_hold_ms", 900, 900, 900, 0, 5000, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> BLACK_THRESHOLD = integer(
                "liquid_black_threshold", 10, 10, 10, 0, 64, ConfigKey.ExportMode.ALWAYS);
        // Historical JSON export/import included this key in the _tenths round-trip list even
        // though the current UI presents whole milliseconds. Preserve that storage contract.
        public static final ConfigKey<Integer> HOME_SETTLE_DELAY_MS = dp(
                "liquid_home_settle_delay", 1200, 1200, 1200, 200, 3000, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> HIGHLIGHT_WIDTH = integer(
                "liquid_highlight_width", 100, 100, 100, 50, 300, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> TINT_RED = integer(
                "liquid_tint_r", 0, 0, 0, 0, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> TINT_GREEN = integer(
                "liquid_tint_g", 0, 0, 0, 0, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> TINT_BLUE = integer(
                "liquid_tint_b", 0, 0, 0, 0, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DEPTH_EFFECT = integer(
                "liquid_depth_effect", 0, 0, 0, 0, 100, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> BRIGHTNESS = integer(
                "liquid_brightness", 108, 108, 108, 50, 200, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> CAUSTICS = integer(
                "liquid_caustics", 0, 0, 0, 0, 100, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> RECENTS_PREARM_DISTANCE = dp(
                "liquid_recents_prearm_distance", 8, 8, 0, 1, 48, ConfigKey.ExportMode.ALWAYS);

        // Current Prismal upstream controls. Percent-like values use x100 storage;
        // distance-valued controls use the existing DP_TENTHS representation.
        public static final ConfigKey<Integer> PRISMAL_REFRACTION_INSET = dp(
                "liquid_prismal_refraction_inset", 20, 20, 20, 0, 80, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_DISPLACEMENT_SCALE = integer(
                "liquid_prismal_displacement_scale", 115, 115, 115, 0, 400, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_HEIGHT_TRANSITION_WIDTH = dp(
                "liquid_prismal_height_transition_width", 8, 8, 8, 1, 120, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_SMIN_SMOOTHING = dp(
                "liquid_prismal_smin_smoothing", 2, 2, 2, 0, 24, ConfigKey.ExportMode.ALWAYS)
                .withDefaultDpTenths(18);
        public static final ConfigKey<Integer> PRISMAL_EDGE_REFRACTION_FALLOFF = integer(
                "liquid_prismal_edge_refraction_falloff", 400, 400, 400, 0, 2000, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_FRESNEL_REFLECT = integer(
                "liquid_prismal_fresnel_reflect", 198, 198, 198, 0, 500, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_DISPERSION_R = integer(
                "liquid_prismal_dispersion_r", 100, 100, 100, 0, 400, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_DISPERSION_B = integer(
                "liquid_prismal_dispersion_b", 100, 100, 100, 0, 400, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_VIBRANCY = integer(
                "liquid_prismal_vibrancy", 128, 128, 128, 0, 300, ConfigKey.ExportMode.ALWAYS);
        // Dedicated OS4 controls use logical output pixels, independent from backdrop downsampling.
        // Keep the historical keys so existing user values become active again.
        public static final ConfigKey<Integer> OS4_EDGE_WIDTH_PX = integer(
                "liquid_os4_edge_width_px", 6, 6, 6, 3, 64, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_REFLECT_OFFSET_PX = integer(
                "liquid_os4_reflect_offset_px", 0, 0, 0, 0, 40, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_REFLECTION_STRENGTH = integer(
                "liquid_os4_reflection_strength", 28, 28, 28, 0, 200, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_REFLECTION_LIGHTEN = integer(
                "liquid_os4_reflection_lighten", 16, 16, 16, 0, 100, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_DIRECTIONAL_ANGLE_RANGE = integer(
                "liquid_os4_directional_angle_range", 52, 52, 52, 5, 150, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_DIRECTIONAL_INTENSITY = integer(
                "liquid_os4_directional_intensity", 36, 36, 36, 0, 200, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_DIRECTIONAL_OPPOSITE_INTENSITY = integer(
                "liquid_os4_directional_opposite_intensity", 23, 23, 23, 0, 200,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<String> OS4_NATIVE_OVERRIDES = string(
                "liquid_os4_native_overrides", "", "", "", ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> OS4_DOCK_GLASS_CUSTOM = bool(
                "liquid_os4_dock_glass_custom", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<String> OS4_DOCK_GLASS_OVERRIDES = string(
                "liquid_os4_dock_glass_overrides", "", "", "", ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> OS4_ICON_GLASS_CUSTOM = bool(
                "liquid_os4_icon_glass_custom", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<String> OS4_ICON_GLASS_OVERRIDES = string(
                "liquid_os4_icon_glass_overrides", "", "", "", ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> OS4_WIDGET_GLASS_CUSTOM = bool(
                "liquid_os4_widget_glass_custom", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<String> OS4_WIDGET_GLASS_OVERRIDES = string(
                "liquid_os4_widget_glass_overrides", "", "", "", ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> OS4_LARGE_FOLDER_GLASS_CUSTOM = bool(
                "liquid_os4_large_folder_glass_custom", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<String> OS4_LARGE_FOLDER_GLASS_OVERRIDES = string(
                "liquid_os4_large_folder_glass_overrides", "", "", "", ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_LIGHT_DIR_X = integer(
                "liquid_prismal_light_dir_x", 0, 0, 0, -200, 200, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_LIGHT_DIR_Y = integer(
                "liquid_prismal_light_dir_y", -80, -80, -80, -200, 200, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_SHADOW_RED = integer(
                "liquid_prismal_shadow_r", 0, 0, 0, 0, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_SHADOW_GREEN = integer(
                "liquid_prismal_shadow_g", 0, 0, 0, 0, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_SHADOW_BLUE = integer(
                "liquid_prismal_shadow_b", 0, 0, 0, 0, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_SHADOW_ALPHA = integer(
                "liquid_prismal_shadow_alpha", 35, 35, 35, 0, 255, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_SHADOW_SOFTNESS = integer(
                "liquid_prismal_shadow_softness", 1000, 1000, 1000, 0, 2000, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_TRANSMITTANCE = integer(
                "liquid_prismal_transmittance", 100, 100, 100, 0, 100, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_BACKDROP_SCALE_X = integer(
                "liquid_prismal_backdrop_scale_x", 100, 100, 100, 25, 400, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_BACKDROP_SCALE_Y = integer(
                "liquid_prismal_backdrop_scale_y", 100, 100, 100, 25, 400, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_PARALLAX_SCALE = integer(
                "liquid_prismal_parallax_scale", 100, 100, 100, 0, 400, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> PRISMAL_SHOW_NORMALS = bool(
                "liquid_prismal_show_normals", false, false, false, ConfigKey.ExportMode.ALWAYS);

        private Glass() {}
    }

    /** Independent optical preferences for the optional HyperOS 4 soft-glass appearance. */
    public static final class SoftGlass {
        public static final String KEY_PREFIX = "soft_glass_";
        // Seed the independent profile from the values observed in the OS4 native material.
        // These are defaults only; a saved soft_glass_* value always wins.
        public static final ConfigKey<Integer> BLUR = soft(Glass.BLUR, 36);
        // HyperOS 4 separates the 36px edge profile from its 100px refractive thickness.
        public static final ConfigKey<Integer> THICKNESS = ConfigKey.register(
                REGISTRATION_AUTHORITY, KEY_PREFIX + Glass.THICKNESS.name(),
                ConfigKey.Type.INT, 100, 100, 100, 0, 480,
                ConfigKey.StorageMode.DIRECT, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_TRANSMITTANCE = soft(Glass.PRISMAL_TRANSMITTANCE);
        // OS4's uBrightness is an additive channel offset in [0, 3], not Prismal's multiplier.
        // Start neutral on OS3: the captured launcher texture is opaque, so a native value of
        // 1.0 adds a full channel value and clips the entire material to white.
        public static final ConfigKey<Integer> BRIGHTNESS = ConfigKey.register(
                REGISTRATION_AUTHORITY, KEY_PREFIX + Glass.BRIGHTNESS.name(),
                ConfigKey.Type.INT, 0, 0, 0, 0, 300,
                ConfigKey.StorageMode.DIRECT, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> IOR = soft(Glass.IOR, 200);
        public static final ConfigKey<Integer> DOME = soft(Glass.DOME, 0);
        public static final ConfigKey<Integer> LENS_REFRACTION = soft(Glass.LENS_REFRACTION, 0);
        public static final ConfigKey<Integer> NORMAL_STRENGTH = soft(Glass.NORMAL_STRENGTH, 100);
        public static final ConfigKey<Integer> DEPTH_EFFECT = soft(Glass.DEPTH_EFFECT, 0);
        public static final ConfigKey<Integer> PRISMAL_DISPLACEMENT_SCALE = soft(Glass.PRISMAL_DISPLACEMENT_SCALE, 100);
        public static final ConfigKey<Integer> PRISMAL_REFRACTION_INSET = soft(Glass.PRISMAL_REFRACTION_INSET);
        public static final ConfigKey<Integer> PRISMAL_EDGE_REFRACTION_FALLOFF = soft(Glass.PRISMAL_EDGE_REFRACTION_FALLOFF, 220);
        public static final ConfigKey<Integer> PRISMAL_HEIGHT_TRANSITION_WIDTH = soft(Glass.PRISMAL_HEIGHT_TRANSITION_WIDTH, 13);
        public static final ConfigKey<Integer> PRISMAL_SMIN_SMOOTHING = soft(Glass.PRISMAL_SMIN_SMOOTHING);
        public static final ConfigKey<Integer> TINT_RED = soft(Glass.TINT_RED, 255);
        public static final ConfigKey<Integer> TINT_GREEN = soft(Glass.TINT_GREEN, 255);
        public static final ConfigKey<Integer> TINT_BLUE = soft(Glass.TINT_BLUE, 255);
        public static final ConfigKey<Integer> TINT_ALPHA = soft(Glass.TINT_ALPHA, 0);
        public static final ConfigKey<Integer> PRISMAL_VIBRANCY = soft(Glass.PRISMAL_VIBRANCY, 100);
        public static final ConfigKey<Integer> CHROMATIC = soft(Glass.CHROMATIC, 0);
        public static final ConfigKey<Integer> PRISMAL_DISPERSION_R = soft(Glass.PRISMAL_DISPERSION_R);
        public static final ConfigKey<Integer> PRISMAL_DISPERSION_B = soft(Glass.PRISMAL_DISPERSION_B);
        public static final ConfigKey<Integer> HIGHLIGHT_WIDTH = soft(Glass.HIGHLIGHT_WIDTH);
        public static final ConfigKey<Integer> CAUSTICS = soft(Glass.CAUSTICS, 0);
        public static final ConfigKey<Integer> PRISMAL_FRESNEL_REFLECT = soft(Glass.PRISMAL_FRESNEL_REFLECT, 100);
        public static final ConfigKey<Integer> PRISMAL_LIGHT_DIR_X = soft(Glass.PRISMAL_LIGHT_DIR_X, 0);
        public static final ConfigKey<Integer> PRISMAL_LIGHT_DIR_Y = soft(Glass.PRISMAL_LIGHT_DIR_Y, 0);
        public static final ConfigKey<Integer> OS4_EDGE_WIDTH_PX = soft(Glass.OS4_EDGE_WIDTH_PX, 36);
        public static final ConfigKey<Integer> OS4_REFLECT_OFFSET_PX = soft(
                Glass.OS4_REFLECT_OFFSET_PX, 200, 0, 400);
        public static final ConfigKey<Integer> OS4_REFLECTION_STRENGTH = soft(Glass.OS4_REFLECTION_STRENGTH, 60);
        public static final ConfigKey<Integer> OS4_REFLECTION_LIGHTEN = soft(Glass.OS4_REFLECTION_LIGHTEN, 100);
        public static final ConfigKey<Integer> OS4_DIRECTIONAL_ANGLE_RANGE = soft(Glass.OS4_DIRECTIONAL_ANGLE_RANGE, 140);
        public static final ConfigKey<Integer> OS4_DIRECTIONAL_INTENSITY = soft(Glass.OS4_DIRECTIONAL_INTENSITY, 150);
        public static final ConfigKey<Integer> OS4_DIRECTIONAL_OPPOSITE_INTENSITY = soft(Glass.OS4_DIRECTIONAL_OPPOSITE_INTENSITY, 100);
        public static final ConfigKey<Integer> OS4_DARKER = integer(
                KEY_PREFIX + "os4_darker", 12, 12, 12, 0, 100, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_EDGE_POWER = integer(
                KEY_PREFIX + "os4_edge_power", 220, 220, 220, 10, 800,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_LIGHT_Z = integer(
                KEY_PREFIX + "os4_light_z", 100, 100, 100, -200, 200,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_EDGE_AMBIENT = integer(
                KEY_PREFIX + "os4_edge_ambient", 0, 0, 0, 0, 100,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_EDGE_LIGHT_LENGTH = integer(
                KEY_PREFIX + "os4_edge_light_length", 100, 100, 100, 10, 800,
                ConfigKey.ExportMode.ALWAYS);
        /** OS4's uBgColorTex has its own blur scale, separate from the refractive sample. */
        public static final ConfigKey<Integer> OS4_BACKGROUND_BLUR_RADIUS = integer(
                KEY_PREFIX + "os4_background_blur_radius", 500, 500, 500, 0, 1000,
                ConfigKey.ExportMode.ALWAYS);
        /** Blend control for adapting the independent OS4 background source on OS3. */
        public static final ConfigKey<Integer> OS4_BACKGROUND_BLUR_MIX = integer(
                KEY_PREFIX + "os4_background_blur_mix", 500, 500, 500, 0, 1000,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_DARKER_LOW = integer(
                KEY_PREFIX + "os4_darker_low", 0, 0, 0, 0, 100,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_DARKER_HIGH = integer(
                KEY_PREFIX + "os4_darker_high", 100, 100, 100, 0, 100,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_BACKGROUND_SATURATION = integer(
                KEY_PREFIX + "os4_background_saturation", 100, 100, 100, 0, 300,
                ConfigKey.ExportMode.ALWAYS);
        // Native uBgColorBrightness is additive and multiplied by source alpha. OS3's
        // captured launcher image is opaque, so a value of 1.0 clips the soft material white.
        public static final ConfigKey<Integer> OS4_BACKGROUND_BRIGHTNESS = integer(
                KEY_PREFIX + "os4_background_brightness", 0, 0, 0, 0, 300,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_INNER_BOTTOM = integer(
                KEY_PREFIX + "os4_inner_bottom", 0, 0, 0, 0, 200,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_INNER_WHITE = integer(
                KEY_PREFIX + "os4_inner_white", 0, 0, 0, 0, 100,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_INNER_MIX = integer(
                KEY_PREFIX + "os4_inner_mix", 0, 0, 0, 0, 100,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_LUMINANCE_AMOUNT = integer(
                KEY_PREFIX + "os4_luminance_amount", 0, 0, 0, 0, 100,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_LUMINANCE_C0 = integer(
                KEY_PREFIX + "os4_luminance_c0", 0, 0, 0, -800, 800,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_LUMINANCE_C1 = integer(
                KEY_PREFIX + "os4_luminance_c1", 0, 0, 0, -800, 800,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_LUMINANCE_C2 = integer(
                KEY_PREFIX + "os4_luminance_c2", 100, 100, 100, -800, 800,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_LUMINANCE_C3 = integer(
                KEY_PREFIX + "os4_luminance_c3", 0, 0, 0, -800, 800,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_COLOR_POWER = integer(
                KEY_PREFIX + "os4_color_power", 100, 100, 100, 10, 400,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_UNSHADE = integer(
                KEY_PREFIX + "os4_unshade", 0, 0, 0, 0, 100,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> OS4_BURN = integer(
                KEY_PREFIX + "os4_burn", 100, 100, 100, 10, 800,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> PRISMAL_SHADOW_RED = soft(Glass.PRISMAL_SHADOW_RED);
        public static final ConfigKey<Integer> PRISMAL_SHADOW_GREEN = soft(Glass.PRISMAL_SHADOW_GREEN);
        public static final ConfigKey<Integer> PRISMAL_SHADOW_BLUE = soft(Glass.PRISMAL_SHADOW_BLUE);
        public static final ConfigKey<Integer> PRISMAL_SHADOW_ALPHA = soft(Glass.PRISMAL_SHADOW_ALPHA, 0);
        public static final ConfigKey<Integer> PRISMAL_SHADOW_SOFTNESS = soft(Glass.PRISMAL_SHADOW_SOFTNESS);
        public static final ConfigKey<Integer> PRISMAL_BACKDROP_SCALE_X = soft(Glass.PRISMAL_BACKDROP_SCALE_X);
        public static final ConfigKey<Integer> PRISMAL_BACKDROP_SCALE_Y = soft(Glass.PRISMAL_BACKDROP_SCALE_Y);
        public static final ConfigKey<Integer> PRISMAL_PARALLAX_SCALE = soft(Glass.PRISMAL_PARALLAX_SCALE);

        public static final List<ConfigKey<Integer>> MATERIAL_KEYS = Collections.unmodifiableList(
                new ArrayList<>(Arrays.asList(
                        BLUR, THICKNESS, PRISMAL_TRANSMITTANCE, BRIGHTNESS, IOR, DOME,
                        LENS_REFRACTION, NORMAL_STRENGTH, DEPTH_EFFECT,
                        PRISMAL_DISPLACEMENT_SCALE, PRISMAL_REFRACTION_INSET,
                        PRISMAL_EDGE_REFRACTION_FALLOFF, PRISMAL_HEIGHT_TRANSITION_WIDTH,
                        PRISMAL_SMIN_SMOOTHING, TINT_RED, TINT_GREEN, TINT_BLUE, TINT_ALPHA,
                        PRISMAL_VIBRANCY, CHROMATIC, PRISMAL_DISPERSION_R,
                        PRISMAL_DISPERSION_B, HIGHLIGHT_WIDTH, CAUSTICS,
                        PRISMAL_FRESNEL_REFLECT, PRISMAL_LIGHT_DIR_X, PRISMAL_LIGHT_DIR_Y,
                        OS4_EDGE_WIDTH_PX, OS4_REFLECT_OFFSET_PX, OS4_REFLECTION_STRENGTH,
                        OS4_REFLECTION_LIGHTEN, OS4_DIRECTIONAL_ANGLE_RANGE,
                        OS4_DIRECTIONAL_INTENSITY, OS4_DIRECTIONAL_OPPOSITE_INTENSITY,
                        OS4_DARKER, OS4_EDGE_POWER, OS4_LIGHT_Z,
                        OS4_EDGE_AMBIENT, OS4_EDGE_LIGHT_LENGTH,
                        OS4_BACKGROUND_BLUR_RADIUS, OS4_BACKGROUND_BLUR_MIX,
                        OS4_DARKER_LOW, OS4_DARKER_HIGH, OS4_BACKGROUND_SATURATION,
                        OS4_BACKGROUND_BRIGHTNESS, OS4_INNER_BOTTOM, OS4_INNER_WHITE,
                        OS4_INNER_MIX, OS4_LUMINANCE_AMOUNT, OS4_LUMINANCE_C0,
                        OS4_LUMINANCE_C1, OS4_LUMINANCE_C2, OS4_LUMINANCE_C3,
                        OS4_COLOR_POWER, OS4_UNSHADE, OS4_BURN,
                        PRISMAL_SHADOW_RED, PRISMAL_SHADOW_GREEN, PRISMAL_SHADOW_BLUE,
                        PRISMAL_SHADOW_ALPHA, PRISMAL_SHADOW_SOFTNESS,
                        PRISMAL_BACKDROP_SCALE_X, PRISMAL_BACKDROP_SCALE_Y,
                        PRISMAL_PARALLAX_SCALE)));

        public static ConfigKey<Integer> forBaseKey(String baseKeyName) {
            if (baseKeyName == null) return null;
            for (ConfigKey<Integer> key : MATERIAL_KEYS) {
                if (key.name().substring(KEY_PREFIX.length()).equals(baseKeyName)) return key;
            }
            return null;
        }

        private static ConfigKey<Integer> soft(ConfigKey<Integer> base) {
            return base.withName(KEY_PREFIX + base.name());
        }

        private static ConfigKey<Integer> soft(ConfigKey<Integer> base, int defaultValue) {
            return soft(base, defaultValue, base.minInt(), base.maxInt());
        }

        private static ConfigKey<Integer> soft(
                ConfigKey<Integer> base, int defaultValue, int min, int max) {
            if (defaultValue < min || defaultValue > max) {
                throw new IllegalArgumentException("Soft-glass default is outside its range: " + base.name());
            }
            return ConfigKey.register(REGISTRATION_AUTHORITY, KEY_PREFIX + base.name(),
                    ConfigKey.Type.INT, defaultValue, defaultValue, defaultValue, min, max,
                    base.storageMode(), base.exportMode());
        }

        private SoftGlass() {}
    }

    public static final class Gboard {
        public static final ConfigKey<Boolean> ENABLED = bool(
                "liquid_gboard_floating_glass", true, true, true,
                ConfigKey.ExportMode.ALWAYS);
        // Appearance overrides are intentionally IF_PRESENT. Their absence means that Gboard
        // inherits the current global Prismal material rather than freezing a copied default.
        public static final ConfigKey<Integer> BLUR = integer(
                "liquid_gboard_blur", 0, null, 0, 0, 60,
                ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> TINT_RED = integer(
                "liquid_gboard_tint_r", 0, null, 0, 0, 255,
                ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> TINT_GREEN = integer(
                "liquid_gboard_tint_g", 0, null, 0, 0, 255,
                ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> TINT_BLUE = integer(
                "liquid_gboard_tint_b", 255, null, 255, 0, 255,
                ConfigKey.ExportMode.IF_PRESENT);
        public static final ConfigKey<Integer> TINT_ALPHA = integer(
                "liquid_gboard_tint_alpha", 35, null, 35, 0, 255,
                ConfigKey.ExportMode.IF_PRESENT);

        private Gboard() {}
    }

    public static final class LauncherHighlight {
        public static final ConfigKey<Boolean> SKY_HAZE = highlight("sky_haze");
        public static final ConfigKey<Boolean> CAUSTICS = highlight("caustics");
        public static final ConfigKey<Boolean> PRESS_GLOW = highlight("press_glow");

        public static final ConfigKey<Boolean> LARGE_SKY_HAZE = largeHighlight("sky_haze");
        public static final ConfigKey<Boolean> LARGE_CAUSTICS = largeHighlight("caustics");
        public static final ConfigKey<Boolean> LARGE_PRESS_GLOW = largeHighlight("press_glow");

        private LauncherHighlight() {}
    }

    public static final class Workstation {
        public static final ConfigKey<Boolean> DOCK_CUSTOMIZATION = bool(
                "workstation_dock_customization", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> TASKBAR_MODE = bool(
                "workstation_taskbar_mode", false, false, false, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DOCK_ICON_GLASS_CORNER_RADIUS = dp(
                "workstation_dock_icon_glass_corner_radius", 0, 0, 0, 0, 100,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> ALL_APPS_LANDSCAPE_HORIZONTAL_OFFSET = dp(
                "workstation_all_apps_landscape_horizontal_offset", 0, 0, 0, -240, 240,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> ALL_APPS_LANDSCAPE_TOP_SPACING = dp(
                "workstation_all_apps_landscape_top_spacing", 0, 0, 0, -240, 240,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> ALL_APPS_LANDSCAPE_BOTTOM_SPACING = dp(
                "workstation_all_apps_landscape_bottom_spacing", 0, 0, 0, -240, 240,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> ALL_APPS_PORTRAIT_HORIZONTAL_OFFSET = dp(
                "workstation_all_apps_portrait_horizontal_offset", 0, 0, 0, -240, 240,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> ALL_APPS_PORTRAIT_TOP_SPACING = dp(
                "workstation_all_apps_portrait_top_spacing", 0, 0, 0, -240, 240,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> ALL_APPS_PORTRAIT_BOTTOM_SPACING = dp(
                "workstation_all_apps_portrait_bottom_spacing", 0, 0, 0, -240, 240,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> ALL_APPS_LANDSCAPE_INDICATOR_Y = dp(
                "workstation_all_apps_landscape_indicator_y", 0, 0, 0, -160, 160,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> ALL_APPS_PORTRAIT_INDICATOR_Y = dp(
                "workstation_all_apps_portrait_indicator_y", 0, 0, 0, -160, 160,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DOCK_HEIGHT_OFFSET = dp(
                "workstation_dock_height_offset", 0, 0, 0, 0, 80,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DOCK_VERTICAL_OFFSET = dp(
                "workstation_dock_vertical_offset", 0, 0, 0, -120, 120,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DOCK_ICON_LANDSCAPE_VERTICAL_OFFSET = dp(
                "workstation_dock_icon_landscape_vertical_offset", 0, 0, 0, -48, 48,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DOCK_ICON_TOP_OFFSET = dp(
                "workstation_dock_icon_top_offset", 0, 0, 0, -48, 48,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DOCK_ICON_BOTTOM_OFFSET = dp(
                "workstation_dock_icon_bottom_offset", 0, 0, 0, -48, 48,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> ALL_APPS_BLUR_PERCENT = integer(
                "workstation_all_apps_blur_percent", 100, 100, 100, 0, 100,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> WS_ALL_APPS_BLUR_PERCENT = integer(
                "workstation_laptop_all_apps_blur_percent", 100, 100, 100, 0, 100,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> DESKTOP_SYNC_NORMAL = bool(
                "workstation_desktop_sync_normal", true, true, true, ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DESKTOP_LANDSCAPE_HORIZONTAL_OFFSET = dp(
                "workstation_desktop_landscape_horizontal_offset", 0, 0, 0, -240, 240,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DESKTOP_LANDSCAPE_TOP_SPACING = dp(
                "workstation_desktop_landscape_top_spacing", 0, 0, 0, -240, 240,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DESKTOP_LANDSCAPE_BOTTOM_SPACING = dp(
                "workstation_desktop_landscape_bottom_spacing", 0, 0, 0, -240, 240,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DESKTOP_LANDSCAPE_INDICATOR_Y = dp(
                "workstation_desktop_landscape_indicator_y", 0, 0, 0, -160, 160,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DESKTOP_PORTRAIT_HORIZONTAL_OFFSET = dp(
                "workstation_desktop_portrait_horizontal_offset", 0, 0, 0, -240, 240,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DESKTOP_PORTRAIT_TOP_SPACING = dp(
                "workstation_desktop_portrait_top_spacing", 0, 0, 0, -240, 240,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DESKTOP_PORTRAIT_BOTTOM_SPACING = dp(
                "workstation_desktop_portrait_bottom_spacing", 0, 0, 0, -240, 240,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> DESKTOP_PORTRAIT_INDICATOR_Y = dp(
                "workstation_desktop_portrait_indicator_y", 0, 0, 0, -160, 160,
                ConfigKey.ExportMode.ALWAYS);
        private Workstation() {}
    }

    public static final class Recents {
        public static final ConfigKey<Integer> BACKGROUND_BLUR_PERCENT = integer(
                "recents_background_blur_percent", 100, 100, 100, 0, 100,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> FOLDER_BLUR_PERCENT = integer(
                "os4_folder_blur_percent", 100, 100, 100, 0, 100,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Integer> SHORTCUT_BLUR_PERCENT = integer(
                "os4_shortcut_blur_percent", 100, 100, 100, 0, 100,
                ConfigKey.ExportMode.ALWAYS);
        public static final ConfigKey<Boolean> DISABLE_WALLPAPER_DIMMING = bool(
                "recents_disable_wallpaper_dimming", false, false, false,
                ConfigKey.ExportMode.ALWAYS);

        private Recents() {}
    }

    public static final class Debug {
        public static final ConfigKey<Boolean> LOGGING = bool(
                "liquiddock_debug_log", false, false, false, ConfigKey.ExportMode.NEVER);

        private Debug() {}
    }

    public static List<ConfigKey<?>> all() { return AllHolder.KEYS; }

    private static final class AllHolder {
        private static final List<ConfigKey<?>> KEYS = createAll();

        private AllHolder() {}
    }

    private static List<ConfigKey<?>> createAll() {
        List<ConfigKey<?>> keys = new ArrayList<>();
        add(keys, Core.ENABLED);
        add(keys, Animation.WORKSPACE_VISIBILITY,
                Animation.HIDE_WORKSPACE_GLASS_DURING_APP,
                Animation.HIDE_DOCK_ICONS_DURING_APP,
                Animation.APP_RETURN_GLASS_FADE_START_BEFORE_END,
                Animation.APP_RETURN_GLASS_FADE_DURATION,
                Animation.UNLOCK_GLASS_FADE,
                Animation.FOLDER_OPEN_GLASS_FADE,
                Animation.PRESS_IN, Animation.PRESS_OUT, Animation.DOCK_RESIZE,
                Animation.SHORTCUT_POPUP_DISMISS_FADE, Animation.SECURITY_CENTER_EXIT_FADE,
                Animation.SETTINGS_PAGE, Animation.HIDE_GESTURE_HANDLE_HOME_RECENTS,
                Animation.SYSTEM_UI_HEADER_GRADIENT_BLUR,
                Animation.DISABLE_WALLPAPER_ZOOM);
        add(keys, Grid.ENABLED, Grid.NATIVE_HOOK_SAFETY, Grid.COLUMNS, Grid.ROWS,
                Grid.ICON_SIZE_ENABLED, Grid.BIG_FOLDER_ENABLED, Grid.BIG_FOLDER_ALIGN_ICON_ENABLED,
                Grid.BIG_FOLDER_TITLE_ENABLED, Grid.FOLDER_SWIPE_PAGE_ENABLED, Grid.FOLDER_PREVIEW_INSET,
                Grid.FOLDER_GRID_ENABLED, Grid.FOLDER_GRID_COLUMNS, Grid.FOLDER_GRID_ROWS,
                Grid.WIDGET_1X1_TO_2X2_ENABLED, Grid.PREVENT_WIDGET_STRETCH,
                Grid.ICON_SIZE_PERCENT, Grid.DOCK_ICON_SIZE_PERCENT,
                Grid.WS_ICON_SIZE_PERCENT, Grid.WS_DOCK_ICON_SIZE_PERCENT,
                Grid.FOLDER_ICON_SIZE_2X2, Grid.FOLDER_ICON_SIZE_2X2_9, Grid.FOLDER_ICON_SIZE_1X2,
                Grid.FOLDER_ICON_SIZE_2X1, Grid.FOLDER_ICON_SIZE_4X2,
                Grid.FOLDER_ICON_SIZE_4X2_6X3,
                Grid.LANDSCAPE_HORIZONTAL_DISTANCE, Grid.LANDSCAPE_TOP_DISTANCE,
                Grid.LANDSCAPE_BOTTOM_DISTANCE, Grid.PORTRAIT_HORIZONTAL_DISTANCE,
                Grid.PORTRAIT_TOP_DISTANCE, Grid.PORTRAIT_BOTTOM_DISTANCE,
                Grid.SPLIT_HORIZONTAL_OFFSET ,
                Grid.LANDSCAPE_ROW_GAP, Grid.PORTRAIT_ROW_GAP,
                Grid.LANDSCAPE_INDICATOR_Y, Grid.PORTRAIT_INDICATOR_Y);
        add(keys, Dock.ENABLED, Dock.HIDE_MIRROR_SHORTCUT,
                Dock.HIDE_RECENT_TASK_ICONS, Dock.FRAME_SYNC,
                Dock.RESIZE_ANIMATION, Dock.SMOOTH_RESIZE_ANIMATION,
                Dock.WIDTH_OFFSET, Dock.HEIGHT_OFFSET, Dock.SPACING,
                Dock.BOTTOM_OFFSET, Dock.BLUR_RADIUS, Dock.CORNER_OFFSET,
                Dock.BLUR_CORNER_OFFSET, Dock.SQUIRCLE, Dock.FILL_DIFF, Dock.STROKE_ENABLED,
                Dock.SQUIRCLE_CONTROL_POINT, Dock.SQUIRCLE_STROKE_WIDTH,
                Dock.SQUIRCLE_STROKE_OFFSET, Dock.FILL_DIFF_STROKE_WIDTH,
                Dock.STANDARD_STROKE_WIDTH, Dock.STROKE_RED, Dock.STROKE_GREEN,
                Dock.STROKE_BLUE, Dock.STROKE_ALPHA, Dock.STROKE_SHADOW,
                Dock.STROKE_SHADOW_RADIUS, Dock.STROKE_SHADOW_ALPHA, Dock.SHADOW_ENABLED,
                Dock.SHADOW_RADIUS, Dock.SHADOW_SIZE, Dock.SHADOW_ALPHA, Dock.SHADOW_Y);
        add(keys, Divider.ENABLED, Divider.WIDTH_DP, Divider.HEIGHT_SCALE, Divider.Y_OFFSET_DP,
                Divider.COLOR_RED, Divider.COLOR_GREEN, Divider.COLOR_BLUE, Divider.ALPHA);
        add(keys, Glass.OUTER_SHADOW_ENABLED, Glass.OUTER_SHADOW_RADIUS,
                Glass.OUTER_SHADOW_OFFSET_Y, Glass.OUTER_SHADOW_RED, Glass.OUTER_SHADOW_GREEN,
                Glass.OUTER_SHADOW_BLUE, Glass.OUTER_SHADOW_ALPHA, Glass.OUTER_SHADOW_LIGHT_FOLLOW,
                Glass.BACKLIT_ENABLED, Glass.BACKLIT_WIDTH,
                Glass.BACKLIT_STRENGTH, Glass.BACKLIT_SOFTNESS,
                Glass.BACKLIT_EXTENT);
        add(keys, Glass.ENABLED, Glass.CONTINUOUS_CORNERS, Glass.SOFT_GLASS_ENABLED,
                Glass.PHONE_DOCK_GLASS,
                Glass.WALLPAPER_FLICKER_FIX,
                Glass.SECURITY_CENTER_GLASS, Glass.SECURITY_CENTER_EXTRA_PANELS_GLASS,
                Glass.SYSTEMUI_HANDLE_MENU_GLASS,
                Glass.SHORTCUT_POPUP_GLASS, Glass.SHORTCUT_POPUP_DARK_MODE, Glass.SHORTCUT_POPUP_DARK_TEXT,
                Glass.UNINSTALL_DIALOG_GLASS, Glass.DIALOG_CORNER_RADIUS,
                Glass.SHORTCUT_POPUP_CORNER_RADIUS, Glass.HANDLE_MENU_CORNER_RADIUS,
                Glass.DIALOG_DISABLE_DIMMING,
                Glass.DIALOG_DARK_MODE, Glass.DIALOG_BLUR, Glass.DIALOG_TINT_RED, Glass.DIALOG_TINT_GREEN,
                Glass.DIALOG_TINT_BLUE, Glass.DIALOG_TINT_ALPHA,
                Glass.WIDGET_GLASS,
                Glass.USE_DRAG_MATERIAL,
                Glass.DISABLE_STATIONARY_DOWNSAMPLE, Glass.STATIONARY_SAMPLING_SCALE,
                Glass.SCROLL_MOTION_SAMPLING_CAP, Glass.SCROLL_MOTION_SAMPLING_SCALE,
                Glass.MOTION_DOWNSAMPLE,
                Glass.WIDGET_DARK_CONTENT, Glass.WIDGET_FORCE_DARK_MODE, Glass.ICON_GLASS, Glass.OS4_ICON_GLASS_DOWNSAMPLE,
                Glass.OS4_WS_ALLAPPS_PAUSE_GLASS, Glass.OS4_ICON_RETURN_FADE, Glass.OS4_ICON_GLASS_FIXED_WALLPAPER,
                Glass.FUNCTIONAL_DOCK_ICON_GLASS, Glass.RECENTS_CAPSULE_GLASS,
                Glass.ICON_SIZE_OFFSET, Glass.ICON_CORNER_RADIUS,
                Glass.WIDGET_SIZE_OFFSET,
                Glass.WIDGET_2X2_BG_OFFSET_X, Glass.WIDGET_2X2_BG_OFFSET_Y,
                Glass.WIDGET_4X2_BG_OFFSET_X, Glass.WIDGET_4X2_BG_OFFSET_Y,
                Glass.WIDGET_4X4_BG_OFFSET_X, Glass.WIDGET_4X4_BG_OFFSET_Y,
                Glass.WIDGET_CORNER_RADIUS,
                Glass.SMALL_FOLDER_GLASS, Glass.SMALL_FOLDER_SIZE_OFFSET,
                Glass.SMALL_FOLDER_CORNER_RADIUS, Glass.LARGE_FOLDER_GLASS,
                Glass.LARGE_FOLDER_NATIVE_OUTLINE,
                Glass.MINGOU_LARGE_FOLDER_COMPAT,
                Glass.LARGE_FOLDER_PREVIEW_ICON_PERCENT,
                Glass.OPEN_FOLDER_GLASS, Glass.OPEN_FOLDER_BLUR, Glass.OPEN_FOLDER_NATIVE_BLUR_PERCENT,
                Glass.OPEN_FOLDER_IOR, Glass.OPEN_FOLDER_THICKNESS, Glass.OPEN_FOLDER_TINT_ALPHA,
                Glass.OPEN_FOLDER_BASE_COLOR_RED, Glass.OPEN_FOLDER_BASE_COLOR_GREEN,
                Glass.OPEN_FOLDER_BASE_COLOR_BLUE, Glass.OPEN_FOLDER_BASE_COLOR_ALPHA,
                Glass.LARGE_FOLDER_SIZE_OFFSET,
                Glass.LARGE_FOLDER_2X1_BG_OFFSET_X, Glass.LARGE_FOLDER_2X1_BG_OFFSET_Y,
                Glass.LARGE_FOLDER_2X2_BG_OFFSET_X, Glass.LARGE_FOLDER_2X2_BG_OFFSET_Y,
                Glass.LARGE_FOLDER_1X2_BG_OFFSET_X, Glass.LARGE_FOLDER_1X2_BG_OFFSET_Y,
                Glass.LARGE_FOLDER_4X2_BG_OFFSET_X, Glass.LARGE_FOLDER_4X2_BG_OFFSET_Y,
                Glass.LARGE_FOLDER_CORNER_RADIUS,
                Glass.LARGE_FOLDER_2X1_CORNER_RADIUS,
                Glass.BLUR_MODE,
                Glass.BLUR, Glass.CHROMATIC,
                Glass.TINT_ALPHA, Glass.BASE_COLOR_RED, Glass.BASE_COLOR_GREEN,
                Glass.BASE_COLOR_BLUE, Glass.BASE_COLOR_ALPHA,
                Glass.CAPTURE_FPS, Glass.CAPTURE_STOP_DELAY,
                Glass.THICKNESS,
                Glass.IOR, Glass.NORMAL_STRENGTH, Glass.DOME, Glass.LENS_REFRACTION,
                Glass.CAPTURE_SCALE, Glass.PASSBLUR_CAPTURE_SCALE,
                Glass.PASSBLUR_RENDER_FPS, Glass.DYNAMIC_APP_CAPTURE, Glass.FULLSCREEN_CAPTURE,
                Glass.DYNAMIC_APP_PROBE_FPS, Glass.DYNAMIC_MOTION_THRESHOLD,
                Glass.DYNAMIC_BIT_THRESHOLD, Glass.DYNAMIC_HOLD_MS, Glass.BLACK_THRESHOLD,
                Glass.HOME_SETTLE_DELAY_MS, Glass.HIGHLIGHT_WIDTH, Glass.TINT_RED,
                Glass.TINT_GREEN, Glass.TINT_BLUE, Glass.DEPTH_EFFECT, Glass.BRIGHTNESS,
                Glass.CAUSTICS, Glass.RECENTS_PREARM_DISTANCE,
                Glass.PRISMAL_REFRACTION_INSET, Glass.PRISMAL_DISPLACEMENT_SCALE,
                Glass.PRISMAL_HEIGHT_TRANSITION_WIDTH, Glass.PRISMAL_SMIN_SMOOTHING,
                Glass.PRISMAL_EDGE_REFRACTION_FALLOFF, Glass.PRISMAL_FRESNEL_REFLECT,
                Glass.PRISMAL_DISPERSION_R, Glass.PRISMAL_DISPERSION_B,
                Glass.PRISMAL_VIBRANCY, Glass.OS4_EDGE_WIDTH_PX, Glass.OS4_REFLECT_OFFSET_PX,
                Glass.OS4_REFLECTION_STRENGTH, Glass.OS4_REFLECTION_LIGHTEN,
                Glass.OS4_DIRECTIONAL_ANGLE_RANGE, Glass.OS4_DIRECTIONAL_INTENSITY,
                Glass.OS4_DIRECTIONAL_OPPOSITE_INTENSITY,
                Glass.OS4_NATIVE_OVERRIDES,
                Glass.OS4_DOCK_GLASS_CUSTOM, Glass.OS4_DOCK_GLASS_OVERRIDES,
                Glass.OS4_ICON_GLASS_CUSTOM, Glass.OS4_ICON_GLASS_OVERRIDES,
                Glass.OS4_WIDGET_GLASS_CUSTOM, Glass.OS4_WIDGET_GLASS_OVERRIDES,
                Glass.OS4_LARGE_FOLDER_GLASS_CUSTOM, Glass.OS4_LARGE_FOLDER_GLASS_OVERRIDES,
                Glass.PRISMAL_LIGHT_DIR_X, Glass.PRISMAL_LIGHT_DIR_Y,
                Glass.PRISMAL_SHADOW_RED, Glass.PRISMAL_SHADOW_GREEN,
                Glass.PRISMAL_SHADOW_BLUE, Glass.PRISMAL_SHADOW_ALPHA,
                Glass.PRISMAL_SHADOW_SOFTNESS, Glass.PRISMAL_TRANSMITTANCE,
                Glass.PRISMAL_BACKDROP_SCALE_X, Glass.PRISMAL_BACKDROP_SCALE_Y,
                Glass.PRISMAL_PARALLAX_SCALE, Glass.PRISMAL_SHOW_NORMALS);
        keys.addAll(SoftGlass.MATERIAL_KEYS);
        add(keys, Gboard.ENABLED, Gboard.BLUR, Gboard.TINT_RED, Gboard.TINT_GREEN,
                Gboard.TINT_BLUE, Gboard.TINT_ALPHA);
        add(keys, LauncherHighlight.SKY_HAZE, LauncherHighlight.CAUSTICS,
                LauncherHighlight.PRESS_GLOW, LauncherHighlight.LARGE_SKY_HAZE,
                LauncherHighlight.LARGE_CAUSTICS, LauncherHighlight.LARGE_PRESS_GLOW);
        add(keys, Workstation.DOCK_CUSTOMIZATION, Workstation.TASKBAR_MODE,
                Workstation.DOCK_ICON_GLASS_CORNER_RADIUS,
                Workstation.ALL_APPS_LANDSCAPE_HORIZONTAL_OFFSET,
                Workstation.ALL_APPS_LANDSCAPE_TOP_SPACING,
                Workstation.ALL_APPS_LANDSCAPE_BOTTOM_SPACING,
                Workstation.ALL_APPS_PORTRAIT_HORIZONTAL_OFFSET,
                Workstation.ALL_APPS_PORTRAIT_TOP_SPACING,
                Workstation.ALL_APPS_PORTRAIT_BOTTOM_SPACING,
                Workstation.ALL_APPS_LANDSCAPE_INDICATOR_Y,
                Workstation.ALL_APPS_PORTRAIT_INDICATOR_Y,
                Workstation.DOCK_HEIGHT_OFFSET,
                Workstation.DOCK_VERTICAL_OFFSET,
                Workstation.DOCK_ICON_LANDSCAPE_VERTICAL_OFFSET,
                Workstation.DOCK_ICON_TOP_OFFSET, Workstation.DOCK_ICON_BOTTOM_OFFSET,
                Workstation.ALL_APPS_BLUR_PERCENT,
                Workstation.WS_ALL_APPS_BLUR_PERCENT,
                Workstation.DESKTOP_SYNC_NORMAL,
                Workstation.DESKTOP_LANDSCAPE_HORIZONTAL_OFFSET,
                Workstation.DESKTOP_LANDSCAPE_TOP_SPACING,
                Workstation.DESKTOP_LANDSCAPE_BOTTOM_SPACING,
                Workstation.DESKTOP_LANDSCAPE_INDICATOR_Y,
                Workstation.DESKTOP_PORTRAIT_HORIZONTAL_OFFSET,
                Workstation.DESKTOP_PORTRAIT_TOP_SPACING,
                Workstation.DESKTOP_PORTRAIT_BOTTOM_SPACING,
                Workstation.DESKTOP_PORTRAIT_INDICATOR_Y);
        add(keys, Recents.BACKGROUND_BLUR_PERCENT, Recents.FOLDER_BLUR_PERCENT,
                Recents.SHORTCUT_BLUR_PERCENT, Recents.DISABLE_WALLPAPER_DIMMING);
        add(keys, Debug.LOGGING);
        return Collections.unmodifiableList(keys);
    }

    private static void add(List<ConfigKey<?>> keys, ConfigKey<?>... added) {
        Collections.addAll(keys, added);
    }

    private static ConfigKey<Boolean> highlight(String suffix) {
        return bool("launcher_surface_component_" + suffix,
                true, true, true, ConfigKey.ExportMode.ALWAYS);
    }

    private static ConfigKey<Boolean> largeHighlight(String suffix) {
        return bool("launcher_large_surface_component_" + suffix,
                true, true, true, ConfigKey.ExportMode.ALWAYS);
    }

    private static ConfigKey<Boolean> bool(String name, Boolean uiDefault, Boolean runtimeFallback,
                                           Boolean exportDefault, ConfigKey.ExportMode exportMode) {
        return ConfigKey.register(REGISTRATION_AUTHORITY, name, ConfigKey.Type.BOOLEAN,
                uiDefault, runtimeFallback, exportDefault, null, null,
                ConfigKey.StorageMode.DIRECT, exportMode);
    }

    private static ConfigKey<String> string(String name, String uiDefault,
                                             String runtimeFallback, String exportDefault,
                                             ConfigKey.ExportMode exportMode) {
        return ConfigKey.register(REGISTRATION_AUTHORITY, name, ConfigKey.Type.STRING,
                uiDefault, runtimeFallback, exportDefault, null, null,
                ConfigKey.StorageMode.DIRECT, exportMode);
    }

    private static ConfigKey<Integer> integer(String name, Integer uiDefault,
                                               Integer runtimeFallback, Integer exportDefault,
                                               Integer min, Integer max,
                                               ConfigKey.ExportMode exportMode) {
        return ConfigKey.register(REGISTRATION_AUTHORITY, name, ConfigKey.Type.INT,
                uiDefault, runtimeFallback, exportDefault, min, max,
                ConfigKey.StorageMode.DIRECT, exportMode);
    }

    private static ConfigKey<Integer> dp(String name, Integer uiDefault, Integer runtimeFallback,
                                          Integer exportDefault, Integer min, Integer max,
                                          ConfigKey.ExportMode exportMode) {
        return ConfigKey.register(REGISTRATION_AUTHORITY, name, ConfigKey.Type.INT,
                uiDefault, runtimeFallback, exportDefault, min, max,
                ConfigKey.StorageMode.DP_TENTHS, exportMode);
    }
}
