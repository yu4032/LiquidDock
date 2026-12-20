package com.hellovoid.liquiddock.os4;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertTrue;

import org.junit.Test;

public final class Os4LauncherIdentityPolicyTest {
    private static boolean matches(String pkg, boolean hasCode, boolean arm64) {
        return Os4LauncherIdentityPolicy.matchesAotPublisher(pkg, hasCode, arm64);
    }

    @Test public void anyAotLauncherReleaseIsEligibleForPublishing() {
        assertTrue(matches("com.miui.home", false, true));
    }

    @Test public void packageAotAndArchitectureStillDefinePublisherEligibility() {
        assertFalse(matches("com.android.launcher3", false, true));
        assertFalse(matches("com.miui.home", true, true));
        assertFalse(matches("com.miui.home", false, false));
        assertFalse(matches(null, false, true));
    }

    @Test public void confirmedJavaLauncherCanRestartWithoutNativePublisher() {
        assertEquals(Os4LauncherIdentityPolicy.Publication.NOT_APPLICABLE,
                Os4LauncherIdentityPolicy.publication("com.miui.home", true, true, new String[]{"arm64-v8a"}));
    }

    @Test public void aotLauncherRequiresAnArm64Publisher() {
        assertEquals(Os4LauncherIdentityPolicy.Publication.REQUIRED,
                Os4LauncherIdentityPolicy.publication("com.miui.home", false, true, new String[]{"arm64-v8a"}));
        assertEquals(Os4LauncherIdentityPolicy.Publication.BLOCKED,
                Os4LauncherIdentityPolicy.publication("com.miui.home", false, true, new String[]{"x86_64"}));
    }

    @Test public void unconfirmedTargetDoesNotBypassNativePublication() {
        assertEquals(Os4LauncherIdentityPolicy.Publication.BLOCKED,
                Os4LauncherIdentityPolicy.publication(null, true, true, new String[]{"arm64-v8a"}));
        assertEquals(Os4LauncherIdentityPolicy.Publication.BLOCKED,
                Os4LauncherIdentityPolicy.publication("com.miui.home", true, false, new String[]{"arm64-v8a"}));
        assertEquals(Os4LauncherIdentityPolicy.Publication.BLOCKED,
                Os4LauncherIdentityPolicy.publication("com.miui.home", true, true, new String[0]));
    }
}
