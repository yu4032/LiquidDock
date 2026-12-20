package com.hellovoid.liquiddock.os4;

/** AOT process eligibility, independent of Launcher release and Android SDK version. */
public final class Os4LauncherIdentityPolicy {
    public static final String TARGET_PACKAGE = "com.miui.home";

    public enum Publication { REQUIRED, NOT_APPLICABLE, BLOCKED }

    private Os4LauncherIdentityPolicy() {}

    /** Java launchers have no native snapshot, but an unknown target is not a Java launcher. */
    public static Publication publication(
            String packageName, boolean hasCode, boolean systemUser, String[] supportedAbis) {
        if (!TARGET_PACKAGE.equals(packageName) || !systemUser || supportedAbis == null) {
            return Publication.BLOCKED;
        }
        boolean knownAbi = false;
        boolean arm64 = false;
        for (String abi : supportedAbis) {
            if ("arm64-v8a".equals(abi)) {
                arm64 = true;
                knownAbi = true;
            } else if ("armeabi-v7a".equals(abi) || "armeabi".equals(abi)
                    || "x86_64".equals(abi) || "x86".equals(abi) || "riscv64".equals(abi)) {
                knownAbi = true;
            }
        }
        if (hasCode && knownAbi) return Publication.NOT_APPLICABLE;
        return matchesAotPublisher(packageName, hasCode, arm64)
                ? Publication.REQUIRED : Publication.BLOCKED;
    }

    public static boolean matchesAotPublisher(String packageName, boolean hasCode, boolean arm64) {
        return TARGET_PACKAGE.equals(packageName)
                && !hasCode
                && arm64;
    }
}
