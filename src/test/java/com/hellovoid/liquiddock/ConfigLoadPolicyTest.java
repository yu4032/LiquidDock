package com.hellovoid.liquiddock;

import org.junit.Test;

import java.util.HashMap;
import java.util.Map;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertTrue;

public class ConfigLoadPolicyTest {
    @Test
    public void removedLegacyKeyDoesNotAlterActiveConfig() {
        Map<String, Object> old = new HashMap<>();
        old.put("home_grid_8x4", true);
        old.put("liquiddock_enabled", false);
        LiquidDockConfig config = LiquidDockConfig.from(new ConfigReader(old));
        assertFalse(config.enabled);

        old.put("liquiddock_enabled", true);
        old.put("liquid_glass", true);
        config = LiquidDockConfig.from(new ConfigReader(old));
        assertTrue(config.enabled);
        assertTrue(config.glass.enabled);
    }

    @Test
    public void productionSnapshotLoadingDoesNotOpenRemotePreferencesWriter() {
        Map<String, Object> values = new HashMap<>();
        values.put("liquiddock_enabled", false);
        TestSharedPreferences remote = new TestSharedPreferences(values);

        ConfigReader reader = ConfigReader.load(remote);

        assertEquals(false, reader.b("liquiddock_enabled", true));
        assertEquals(0, remote.editCount());
        assertEquals(0, remote.commitCount());
        assertEquals(values, remote.getAll());
    }
}
