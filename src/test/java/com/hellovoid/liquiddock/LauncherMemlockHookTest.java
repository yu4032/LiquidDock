package com.hellovoid.liquiddock;

import org.junit.Test;

import java.util.ArrayList;
import java.util.Arrays;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertTrue;

public final class LauncherMemlockHookTest {
    @Test
    public void injectsMemlockBeforeEntryClassForLauncher() {
        ArrayList<String> args = new ArrayList<>(Arrays.asList(
                "--runtime-args",
                "--setuid=10138",
                "--nice-name=com.miui.home",
                "--package-name=com.miui.home",
                "android.app.ActivityThread",
                "seq=42"));

        assertTrue(LauncherMemlockHook.injectLauncherMemlockArg(args));
        assertEquals(LauncherMemlockHook.LAUNCHER_RLIMIT_ARG, args.get(4));
        assertEquals("android.app.ActivityThread", args.get(5));
        assertFalse("second call must be idempotent",
                LauncherMemlockHook.injectLauncherMemlockArg(args));
    }

    @Test
    public void ignoresOtherProcessesAndSubprocesses() {
        ArrayList<String> otherApp = new ArrayList<>(Arrays.asList(
                "--runtime-args",
                "--nice-name=com.android.settings",
                "android.app.ActivityThread"));
        assertFalse(LauncherMemlockHook.injectLauncherMemlockArg(otherApp));

        ArrayList<String> subProcess = new ArrayList<>(Arrays.asList(
                "--runtime-args",
                "--nice-name=com.miui.home:remote",
                "android.app.ActivityThread"));
        assertFalse(LauncherMemlockHook.injectLauncherMemlockArg(subProcess));
    }

    @Test
    public void preservesExistingMemlockRlimit() {
        ArrayList<String> args = new ArrayList<>(Arrays.asList(
                "--runtime-args",
                "--nice-name=com.miui.home",
                "--rlimit=8,8388608,8388608",
                "android.app.ActivityThread"));
        assertFalse(LauncherMemlockHook.injectLauncherMemlockArg(args));
        assertEquals(4, args.size());
    }
}
