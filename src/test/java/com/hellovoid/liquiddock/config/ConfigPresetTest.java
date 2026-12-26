package com.hellovoid.liquiddock.config;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertTrue;

import android.content.SharedPreferences;

import java.util.LinkedHashMap;
import java.util.Map;
import java.util.Set;

import org.junit.Test;

public class ConfigPresetTest {
    @Test
    public void defaultConfigurationMatchesBundledProfileAndSafetyOverrides() {
        Map<String, Object> defaults = PresetManager.defaultValues();

        assertEquals(Boolean.TRUE, defaults.get(ConfigSchema.Core.ENABLED.name()));
        assertEquals(Boolean.TRUE, defaults.get(ConfigSchema.Grid.ICON_SIZE_ENABLED.name()));
        assertEquals(Integer.valueOf(100), defaults.get(ConfigSchema.Grid.ICON_SIZE_PERCENT.name()));

        assertEquals(Integer.valueOf(0), defaults.get(ConfigSchema.Grid.LANDSCAPE_TOP_DISTANCE.name()));
        assertEquals(Integer.valueOf(0), defaults.get(ConfigSchema.Grid.LANDSCAPE_BOTTOM_DISTANCE.name()));
        assertEquals(Integer.valueOf(0), defaults.get(ConfigSchema.Grid.PORTRAIT_TOP_DISTANCE.name()));
        assertEquals(Integer.valueOf(0), defaults.get(ConfigSchema.Grid.PORTRAIT_ROW_GAP.name()));
        assertEquals(Integer.valueOf(0), defaults.get(ConfigSchema.Grid.LANDSCAPE_INDICATOR_Y.name() + "_tenths"));
        assertEquals(Integer.valueOf(0), defaults.get(ConfigSchema.Grid.PORTRAIT_INDICATOR_Y.name() + "_tenths"));
        assertEquals(Integer.valueOf(0), defaults.get(ConfigSchema.Workstation.ALL_APPS_LANDSCAPE_HORIZONTAL_OFFSET.name() + "_tenths"));
        assertEquals(Integer.valueOf(0), defaults.get(ConfigSchema.Workstation.ALL_APPS_LANDSCAPE_TOP_SPACING.name()));
        assertEquals(Integer.valueOf(0), defaults.get(ConfigSchema.Workstation.ALL_APPS_LANDSCAPE_BOTTOM_SPACING.name()));
        assertEquals(Integer.valueOf(0), defaults.get(ConfigSchema.Workstation.ALL_APPS_PORTRAIT_HORIZONTAL_OFFSET.name() + "_tenths"));
        assertEquals(Integer.valueOf(0), defaults.get(ConfigSchema.Workstation.ALL_APPS_PORTRAIT_TOP_SPACING.name()));
        assertEquals(Integer.valueOf(0), defaults.get(ConfigSchema.Workstation.ALL_APPS_PORTRAIT_BOTTOM_SPACING.name() + "_tenths"));
        assertEquals(Boolean.TRUE, defaults.get(ConfigSchema.Glass.CONTINUOUS_CORNERS.name()));
        assertEquals(Boolean.TRUE, defaults.get(ConfigSchema.Glass.OUTER_SHADOW_ENABLED.name()));
        assertEquals(Boolean.TRUE, defaults.get(ConfigSchema.Glass.BACKLIT_ENABLED.name()));
        assertEquals(Boolean.FALSE, defaults.get(ConfigSchema.Glass.DISABLE_STATIONARY_DOWNSAMPLE.name()));
        assertEquals(Integer.valueOf(100), defaults.get(ConfigSchema.Glass.STATIONARY_SAMPLING_SCALE.name()));
        assertEquals(Boolean.TRUE, defaults.get(ConfigSchema.Glass.SHORTCUT_POPUP_DARK_MODE.name()));
        assertEquals(Integer.valueOf(18), defaults.get(ConfigSchema.Recents.SHORTCUT_BLUR_PERCENT.name()));
        assertEquals(Integer.valueOf(24), defaults.get(ConfigSchema.Glass.WIDGET_CORNER_RADIUS.name()));
        assertEquals(Integer.valueOf(24), defaults.get(ConfigSchema.Glass.LARGE_FOLDER_CORNER_RADIUS.name()));
        assertEquals(Integer.valueOf(70), defaults.get("liquid_scope_handle_menu_thickness_tenths"));

        assertEquals(Boolean.FALSE, defaults.get(ConfigSchema.Dock.ENABLED.name()));
        assertEquals(Boolean.TRUE, defaults.get(ConfigSchema.Divider.ENABLED.name()));

        assertEquals(Boolean.TRUE, defaults.get(ConfigSchema.Glass.ENABLED.name()));
        assertEquals(Integer.valueOf(9), defaults.get(ConfigSchema.Glass.CHROMATIC.name()));
        assertEquals(Integer.valueOf(255), defaults.get(ConfigSchema.Glass.BASE_COLOR_RED.name()));
        assertEquals(Integer.valueOf(255), defaults.get(ConfigSchema.Glass.BASE_COLOR_GREEN.name()));
        assertEquals(Integer.valueOf(255), defaults.get(ConfigSchema.Glass.BASE_COLOR_BLUE.name()));
        assertEquals(Integer.valueOf(0), defaults.get(ConfigSchema.Glass.BASE_COLOR_ALPHA.name()));
        assertEquals(Integer.valueOf(72),
                defaults.get(ConfigSchema.Glass.BLUR.name() + "_tenths"));
        assertEquals(Integer.valueOf(13),
                defaults.get(ConfigSchema.Glass.LENS_REFRACTION.name() + "_tenths"));
        assertEquals(Integer.valueOf(50),
                defaults.get(ConfigSchema.Glass.PASSBLUR_CAPTURE_SCALE.name()));
        assertEquals(Integer.valueOf(0),
                defaults.get(ConfigSchema.Glass.PASSBLUR_RENDER_FPS.name()));
        assertEquals(Integer.valueOf(80),
                defaults.get(ConfigSchema.Animation.SECURITY_CENTER_EXIT_FADE.name()));
        assertEquals(Boolean.TRUE,
                defaults.get(ConfigSchema.Glass.SHORTCUT_POPUP_GLASS.name()));

        // Explicit safety overrides: these integrations and debug logging are never enabled by
        // the default configuration even though the supplied profile enabled the first two.
        assertEquals(Boolean.FALSE,
                defaults.get(ConfigSchema.Glass.SECURITY_CENTER_GLASS.name()));
        assertEquals(Boolean.FALSE,
                defaults.get(ConfigSchema.Glass.SYSTEMUI_HANDLE_MENU_GLASS.name()));
        assertEquals(Boolean.FALSE,
                defaults.get(ConfigSchema.Debug.LOGGING.name()));

        assertEquals(Boolean.FALSE,
                defaults.get(ConfigSchema.LauncherHighlight.LARGE_PRESS_GLOW.name()));
        assertEquals(Boolean.FALSE, defaults.get(ConfigSchema.Gboard.ENABLED.name()));
        assertEquals(Integer.valueOf(10), defaults.get(ConfigSchema.Gboard.TINT_RED.name()));
        assertEquals(Integer.valueOf(126), defaults.get(ConfigSchema.Gboard.TINT_ALPHA.name()));
    }

    @Test
    public void defaultPresetWritesEveryDerivedValueAndCommits() {
        RecordingEditor editor = new RecordingEditor();

        PresetManager.applyDefault(editor);

        assertEquals(PresetManager.defaultValues(), editor.values);
        assertTrue(editor.committed);
    }

    private static final class RecordingEditor implements SharedPreferences.Editor {
        final Map<String, Object> values = new LinkedHashMap<>();
        boolean committed;

        @Override public SharedPreferences.Editor putString(String key, String value) { values.put(key, value); return this; }
        @Override public SharedPreferences.Editor putStringSet(String key, Set<String> values) { this.values.put(key, values); return this; }
        @Override public SharedPreferences.Editor putInt(String key, int value) { values.put(key, value); return this; }
        @Override public SharedPreferences.Editor putLong(String key, long value) { values.put(key, value); return this; }
        @Override public SharedPreferences.Editor putFloat(String key, float value) { values.put(key, value); return this; }
        @Override public SharedPreferences.Editor putBoolean(String key, boolean value) { values.put(key, value); return this; }
        @Override public SharedPreferences.Editor remove(String key) { values.remove(key); return this; }
        @Override public SharedPreferences.Editor clear() { values.clear(); return this; }
        @Override public boolean commit() { committed = true; return true; }
        @Override public void apply() {}
    }
}
