package com.hellovoid.liquiddock.config;

import android.content.SharedPreferences;

import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.Map;

/** Owns persisted preset values and calculations, without UI side effects. */
public final class PresetManager {
    private static final Map<String, Object> DEFAULT_VALUES = createDefaultValues();

    private PresetManager() {}

    public static Map<String, Object> defaultValues() {
        return DEFAULT_VALUES;
    }

    public static void applyDefault(SharedPreferences.Editor editor) {
        for (ConfigKey<?> key : ConfigSchema.all()) {
            editor.remove(key.name());
            if (key.storageMode() == ConfigKey.StorageMode.DP_TENTHS) {
                editor.remove(key.name() + "_tenths");
            }
        }
        // Reset all per-component presentation overrides as well as global effect switches.
        for (String scope : com.hellovoid.liquiddock.GlassEdgeEffects.SCOPES) {
            for (ConfigKey<?> field : com.hellovoid.liquiddock.GlassEdgeEffects.KEYS) {
                String scoped = com.hellovoid.liquiddock.GlassEdgeEffects.key(scope, field);
                editor.remove(scoped).remove(scoped + "_tenths");
            }
        }
        String[] opticsScopes = {
                com.hellovoid.liquiddock.ScopedGlassOptics.GBOARD,
                com.hellovoid.liquiddock.ScopedGlassOptics.SEARCHBOX,
                com.hellovoid.liquiddock.ScopedGlassOptics.DIALOG,
                com.hellovoid.liquiddock.ScopedGlassOptics.POPUP,
                com.hellovoid.liquiddock.ScopedGlassOptics.HANDLE_MENU,
                com.hellovoid.liquiddock.ScopedGlassOptics.DOCK,
                com.hellovoid.liquiddock.ScopedGlassOptics.ICON,
                com.hellovoid.liquiddock.ScopedGlassOptics.WIDGET,
                com.hellovoid.liquiddock.ScopedGlassOptics.LARGE_FOLDER,
                com.hellovoid.liquiddock.ScopedGlassOptics.SIDEBAR
        };
        for (String scope : opticsScopes) {
            for (ConfigKey<Integer> field : com.hellovoid.liquiddock.ScopedGlassOptics.keysForScope(scope)) {
                String scoped = com.hellovoid.liquiddock.ScopedGlassOptics.key(scope, field);
                editor.remove(scoped).remove(scoped + "_tenths");
            }
            if (com.hellovoid.liquiddock.ScopedGlassOptics.isMenuScope(scope)) {
                for (ConfigKey<Boolean> field : com.hellovoid.liquiddock.ScopedGlassOptics.menuHighlightKeys()) {
                    editor.remove(com.hellovoid.liquiddock.ScopedGlassOptics.menuHighlightKey(scope, field));
                }
            }
            editor.remove(com.hellovoid.liquiddock.ScopedGlassOptics.normalsKey(scope));
        }
        for (Map.Entry<String, Object> entry : DEFAULT_VALUES.entrySet()) {
            Object value = entry.getValue();
            if (value instanceof Boolean) {
                editor.putBoolean(entry.getKey(), (Boolean) value);
            } else if (value instanceof String) {
                editor.putString(entry.getKey(), (String) value);
            } else if (value instanceof Integer) {
                editor.putInt(entry.getKey(), (Integer) value);
            } else if (value instanceof Float) {
                editor.putFloat(entry.getKey(), (Float) value);
            }
        }
        editor.commit();
    }


    private static Map<String, Object> createDefaultValues() {
        Map<String, Object> source = new LinkedHashMap<>();
        source.put("liquiddock_enabled", Boolean.TRUE);
        source.put(ConfigSchema.Grid.NATIVE_HOOK_SAFETY.name(), Boolean.FALSE);
        // Distinct from ordinary Workspace reveal: retain the native unlock fade.
        // Legacy export compatibility; Workspace glass now hides immediately on folder open.
        source.put("animation_security_center_exit_fade_ms", 80);
        source.put("animation_settings_page_ms", 300);
        source.put("animation_hide_gesture_handle_home_recents", Boolean.FALSE);
        source.put("grid_enabled", Boolean.FALSE);
        source.put("grid_columns", 8);
        source.put("grid_rows", 4);
        source.put("launcher450_icon_size_enabled", Boolean.TRUE);
        source.put("launcher450_icon_size_percent", 100);
        source.put("grid_landscape_horizontal_distance", 0);
        source.put("grid_landscape_top_distance", 0);
        source.put("grid_landscape_bottom_distance", 0);
        source.put("grid_portrait_horizontal_distance", 0);
        source.put("grid_portrait_top_distance", 0);
        source.put("grid_portrait_bottom_distance", 0);
        source.put("grid_landscape_row_gap", 0);
        source.put("grid_portrait_row_gap", 0);
        source.put("indicator_landscape_y", 0);
        source.put("indicator_portrait_y", 0);
        source.put("dock_customization", Boolean.FALSE);
        source.put("dock_hide_mirror_shortcut", Boolean.FALSE);
        source.put("dock_hide_recent_tasks", Boolean.FALSE);
        source.put("dock_recent_blacklist", "");
        source.put("dock_disable_in_app_gesture", Boolean.FALSE);
        source.put("width_offset", 0);
        source.put("height_offset", 0);
        source.put("dock_spacing", 0);
        source.put("dock_bottom_offset", 0);
        source.put("blur_corner_offset", 0);
        source.put("dock_divider_enabled", Boolean.TRUE);
        source.put("dock_divider_width_dp", 10);
        source.put("dock_divider_height_scale", 71);
        source.put("dock_divider_y_offset", 0);
        source.put("dock_divider_color_r", 255);
        source.put("dock_divider_color_g", 255);
        source.put("dock_divider_color_b", 255);
        source.put("dock_divider_alpha", 128);
        source.put("liquid_glass", Boolean.TRUE);
        source.put("liquid_wallpaper_flicker_fix", Boolean.FALSE);
        source.put("liquid_continuous_corners", Boolean.TRUE);
        source.put(ConfigSchema.Glass.OUTER_SHADOW_ENABLED.name(), Boolean.TRUE);
        source.put(ConfigSchema.Glass.BACKLIT_ENABLED.name(), Boolean.TRUE);
        source.put(ConfigSchema.Glass.DISABLE_STATIONARY_DOWNSAMPLE.name(), Boolean.FALSE);
        source.put(ConfigSchema.Glass.STATIONARY_SAMPLING_SCALE.name(), 100);
        source.put(ConfigSchema.Glass.SCROLL_MOTION_SAMPLING_CAP.name(), Boolean.TRUE);
        source.put(ConfigSchema.Glass.SCROLL_MOTION_SAMPLING_SCALE.name(), 50);
        source.put("liquid_security_center_glass", Boolean.FALSE);
        source.put("liquid_security_center_extra_panels_glass", Boolean.FALSE);
        source.put("liquid_systemui_handle_menu_glass", Boolean.FALSE);
        source.put("liquid_shortcut_popup_glass", Boolean.TRUE);
        source.put(ConfigSchema.Glass.SHORTCUT_POPUP_DARK_MODE.name(), Boolean.TRUE);
        source.put(ConfigSchema.Recents.SHORTCUT_BLUR_PERCENT.name(), 18);
        source.put(com.hellovoid.liquiddock.ScopedGlassOptics.key(
                com.hellovoid.liquiddock.ScopedGlassOptics.HANDLE_MENU,
                ConfigSchema.Glass.THICKNESS), 7.0d);
        source.put("liquid_dialog_blur", 6);
        source.put("liquid_dialog_tint_b", 0);
        source.put("liquid_dialog_tint_alpha", 0);
        source.put("liquid_widget_glass", Boolean.TRUE);
        source.put("liquid_icon_glass", Boolean.FALSE);
        source.put("liquid_icon_size_offset", 0);
        source.put("liquid_icon_corner_radius", 16.5d);
        source.put("liquid_widget_corner_radius", 24);
        source.put("liquid_small_folder_corner_radius", 0);
        source.put("large_folder_native_outline", Boolean.TRUE);
        source.put("liquid_large_folder_corner_radius", 24);
        source.put("liquid_os4_native_overrides", "");
        source.put("liquid_blur", 7.2d);
        source.put("liquid_chromatic", 9);
        source.put("liquid_tint_alpha", 0);
        source.put(ConfigSchema.Glass.BASE_COLOR_RED.name(), 255);
        source.put(ConfigSchema.Glass.BASE_COLOR_GREEN.name(), 255);
        source.put(ConfigSchema.Glass.BASE_COLOR_BLUE.name(), 255);
        source.put(ConfigSchema.Glass.BASE_COLOR_ALPHA.name(), 0);
        source.put("liquid_thickness", 18);
        source.put("liquid_ior", 155);
        source.put("liquid_normal_strength", 115);
        source.put("liquid_dome", 130);
        source.put("liquid_lens_refraction", 1.3d);
        source.put("liquid_passblur_capture_scale", 50);
        source.put("liquid_passblur_render_fps", 0);
        source.put("liquid_highlight_width", 100);
        source.put("liquid_tint_r", 0);
        source.put("liquid_tint_g", 0);
        source.put("liquid_tint_b", 0);
        source.put("liquid_depth_effect", 0);
        source.put("liquid_brightness", 108);
        source.put("liquid_caustics", 0);
        source.put("liquid_prismal_refraction_inset", 20);
        source.put("liquid_prismal_displacement_scale", 115);
        source.put("liquid_prismal_height_transition_width", 8);
        source.put("liquid_prismal_smin_smoothing", 1.8d);
        source.put("liquid_prismal_edge_refraction_falloff", 400);
        source.put("liquid_prismal_fresnel_reflect", 198);
        source.put("liquid_prismal_dispersion_r", 100);
        source.put("liquid_prismal_dispersion_b", 100);
        source.put("liquid_prismal_vibrancy", 128);
        source.put("liquid_os4_edge_width_px", 6);
        source.put("liquid_os4_reflect_offset_px", 0);
        source.put("liquid_os4_reflection_strength", 28);
        source.put("liquid_os4_reflection_lighten", 16);
        source.put("liquid_os4_directional_angle_range", 52);
        source.put("liquid_os4_directional_intensity", 36);
        source.put("liquid_os4_directional_opposite_intensity", 23);
        source.put("liquid_prismal_light_dir_x", 0);
        source.put("liquid_prismal_light_dir_y", -80);
        source.put("liquid_prismal_shadow_r", 0);
        source.put("liquid_prismal_shadow_g", 0);
        source.put("liquid_prismal_shadow_b", 0);
        source.put("liquid_prismal_shadow_alpha", 35);
        source.put("liquid_prismal_shadow_softness", 1000);
        source.put("liquid_prismal_transmittance", 100);
        source.put("liquid_prismal_backdrop_scale_x", 100);
        source.put("liquid_prismal_backdrop_scale_y", 100);
        source.put("liquid_prismal_parallax_scale", 100);
        source.put("liquid_prismal_show_normals", Boolean.FALSE);
        source.put("liquid_gboard_floating_glass", Boolean.FALSE);
        source.put("liquid_gboard_tint_r", 10);
        source.put("liquid_gboard_tint_g", 15);
        source.put("liquid_gboard_tint_b", 15);
        source.put("liquid_gboard_tint_alpha", 126);
        source.put("launcher_surface_component_sky_haze", Boolean.TRUE);
        source.put("launcher_surface_component_caustics", Boolean.TRUE);
        source.put("launcher_surface_component_press_glow", Boolean.FALSE);
        source.put("launcher_large_surface_component_sky_haze", Boolean.TRUE);
        source.put("launcher_large_surface_component_caustics", Boolean.TRUE);
        source.put("launcher_large_surface_component_press_glow", Boolean.FALSE);
        source.put("workstation_dock_customization", Boolean.FALSE);
        source.put(ConfigSchema.Workstation.TASKBAR_MODE.name(), Boolean.FALSE);
        source.put("workstation_dock_icon_glass_corner_radius", 12);
        source.put("workstation_all_apps_landscape_horizontal_offset", 0);
        source.put("workstation_all_apps_landscape_top_spacing", 0);
        source.put("workstation_all_apps_landscape_bottom_spacing", 0);
        source.put("workstation_all_apps_portrait_horizontal_offset", 0);
        source.put("workstation_all_apps_portrait_top_spacing", 0);
        source.put("workstation_all_apps_portrait_bottom_spacing", 0);
        source.put(ConfigSchema.Workstation.ALL_APPS_LANDSCAPE_INDICATOR_Y.name(), 0);
        source.put(ConfigSchema.Workstation.ALL_APPS_PORTRAIT_INDICATOR_Y.name(), 0);
        source.put("workstation_dock_height_offset", 0);
        source.put("workstation_dock_vertical_offset", 0);
        source.put("workstation_dock_icon_landscape_vertical_offset", 0);
        source.put("workstation_dock_icon_top_offset", 0);
        source.put("recents_background_blur_percent", 36);
        Map<String, Object> values = new LinkedHashMap<>(ConfigCodec.importValues(source));
        values.put(ConfigSchema.Debug.LOGGING.name(), Boolean.FALSE);
        // Every ALWAYS key must have a persisted default, including keys added by
        // newer features; the profile is the export baseline for backup/restore.
        for (ConfigKey<?> key : ConfigSchema.all()) {
            if (key.exportMode() != ConfigKey.ExportMode.ALWAYS) continue;
            if (!values.containsKey(key.name())) values.put(key.name(), key.uiDefault());
        }
        return Collections.unmodifiableMap(values);
    }



}
