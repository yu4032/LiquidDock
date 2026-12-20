package com.hellovoid.liquiddock;

import static org.junit.Assert.*;
import java.util.Set;
import java.nio.file.*;
import org.junit.Test;

public class RestartAndSidebarGateTest {
    @Test public void failedPublicationSkipsOnlyHome() {
        Set<String> requested = Set.of(HookScopeRestartShell.HOME, HookScopeRestartShell.GBOARD);
        assertEquals(Set.of(HookScopeRestartShell.GBOARD),
                HookScopeRestartShell.afterHomePublication(requested, false));
        assertEquals(requested, HookScopeRestartShell.afterHomePublication(requested, true));
        assertTrue(HookScopeRestartShell.afterHomePublication(Set.of(HookScopeRestartShell.HOME), false).isEmpty());
    }

    @Test public void sharedLauncherIdentityCanActOnlyInAnOpenSession() {
        assertTrue(SidebarCommandContract.allowsCommand(true, "com.miui.home"));
        assertFalse(SidebarCommandContract.allowsCommand(false, "com.miui.home"));
    }

    // These Android wiring checks complement the JVM-only policy cases.
    @Test public void receiverAndServiceBelongToTheSameClosableSession() throws Exception {
        String bridge = source("SecurityCenterSidebarCommandBridge");
        assertTrue(bridge.contains("getSentFromPackage()"));
        assertTrue(bridge.contains("unregisterReceiver("));
        assertTrue(bridge.contains("unbindService("));
    }

    @Test public void publishOwnerOnlyAfterCommittingTheSemanticHooks() throws Exception {
        String hook = source("SecurityCenterGlassHook");
        assertFalse(source("SecurityCenterGlassCoordinator").contains("setOwner(this)"));
        assertFalse(source("SecurityCenterVendorMaterialBridge").contains("activeBridge = this"));
        int commit = hook.indexOf("SEMANTIC_HOOKS.commit()");
        assertTrue(commit >= 0 && hook.indexOf("setOwner(nextCoordinator)") > commit);
        assertTrue(hook.contains("SEMANTIC_HOOKS.abort()"));
    }

    @Test public void parkedEarlyPrepareIsRevisitedOnPreferenceChanges() throws Exception {
        assertTrue(source("SecurityCenterGlassRuntimeState").contains("SecurityCenterEarlyPrepareHook::refreshPending"));
        assertTrue(source("SecurityCenterEarlyPrepareHook").contains("SecurityCenterGlassHook.isCommitted"));
    }

    @Test public void sidebarShowsOnlyAfterPreparationOfTheCurrentSession() {
        assertFalse(SidebarCommandContract.allowsShow(false, true));
        assertFalse(SidebarCommandContract.allowsShow(true, false));
        assertTrue(SidebarCommandContract.allowsShow(true, true));
    }

    @Test public void publicationExceptionCannotReuseEarlierSuccess() throws Exception {
        String activity = source("SettingsActivity");
        assertTrue(activity.contains("catch (RuntimeException error) {\n                published = false;"));
    }

    @Test public void monitorUsesSameCheckedRestartEntryPoint() throws Exception {
        Path kotlin = Path.of("src/main/kotlin/com/hellovoid/liquiddock");
        assertFalse(Files.readString(kotlin.resolve("HookMonitor.kt"))
                .contains("LiquidDockRestart.request()"));
        assertTrue(Files.readString(kotlin.resolve("ComposeSettingsActivity.kt"))
                .contains("onRestartLauncher = { activity.restartLauncher() }"));
    }

    private static String source(String cls) throws Exception {
        return Files.readString(Path.of("src/main/java/com/hellovoid/liquiddock/" + cls + ".java"));
    }
}
