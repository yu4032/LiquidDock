package com.hellovoid.liquiddock;

import android.view.View;

import java.lang.ref.WeakReference;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;

/** Stable View-API boundary for Security Center Dock material ownership. */
final class SecurityCenterVendorMaterialBridge {
    private static volatile SecurityCenterVendorMaterialBridge activeBridge;

    private final Method setMiViewBlurMode;
    private final Method setMiBackgroundBlurMode;
    private final Method setMiBackgroundBlurRadius;
    private final Method clearMiBackgroundBlendColor;
    private final Method setMiBloomStroke;
    private final Method setMiShadow;
    // Optional HyperOS 4 Bionic / Liquid Glass View APIs.
    private final Method setMiViewMaterialType;
    private final Method setMiGlass;
    private final Method setMiGlassBlurRadius;
    private final Method setMiBackgroundBlurType;
    private final Method setMiBackgroundLightBlendMode;
    private final Method setMiBlurWinType;
    private final Method setMiColorAdjust;
    private WeakReference<Object> claimedOwner = new WeakReference<>(null);

    SecurityCenterVendorMaterialBridge(
            SecurityCenterSemanticContractResolver.ResolvedContract contract,
            int videoMainContentResId) {
        if (contract == null) throw new IllegalArgumentException("contract == null");
        if (videoMainContentResId == 0) {
            throw new IllegalArgumentException("videoMainContentResId == 0");
        }
        SecurityCenterEarlyPrepareHook.install(contract, videoMainContentResId);
        try {
            setMiViewBlurMode = HookUtil.findMethodExact(
                    View.class, "setMiViewBlurMode", new Class<?>[]{int.class});
            clearMiBackgroundBlendColor = HookUtil.findMethodExact(
                    View.class, "clearMiBackgroundBlendColor", new Class<?>[0]);
            setMiShadow = HookUtil.findMethodExact(
                    View.class, "setMiShadow",
                    new Class<?>[]{int.class, float.class, float.class, float.class, float.class});
        } catch (Throwable error) {
            throw new IllegalStateException("Security Center vendor material API unavailable", error);
        }
        setMiBackgroundBlurMode = findOptionalViewMethod("setMiBackgroundBlurMode", int.class);
        setMiBackgroundBlurRadius = findOptionalViewMethod("setMiBackgroundBlurRadius", int.class);
        setMiBloomStroke = findOptionalViewMethod("setMiBloomStroke", float[].class);
        setMiViewMaterialType = findOptionalViewMethod("setMiViewMaterialType", int.class);
        setMiGlass = findOptionalViewMethod("setMiGlass", float[].class);
        setMiGlassBlurRadius = findOptionalViewMethod("setMiGlassBlurRadius", int.class, int.class);
        setMiBackgroundBlurType = findOptionalViewMethod("setMiBackgroundBlurType", int.class);
        setMiBackgroundLightBlendMode =
                findOptionalViewMethod("setMiBackgroundLightBlendMode", int.class);
        setMiBlurWinType = findOptionalViewMethod("setMiBlurWinType", int.class);
        setMiColorAdjust = findOptionalViewMethod("setMiColorAdjust", java.util.ArrayList.class);
        activeBridge = this;
    }

    private static Method findOptionalViewMethod(String name, Class<?>... params) {
        try {
            return HookUtil.findMethodExact(View.class, name, params);
        } catch (Throwable ignored) {
            return null;
        }
    }

    /** Full teardown of the temporary vendor-material claim. */
    static void releaseClaim() {
        SecurityCenterVendorMaterialBridge bridge = activeBridge;
        if (bridge != null) bridge.releaseClaimInternal();
    }

    void protectVendorFallback(
            Object turboLayout,
            View dockLayout,
            View abstractDockLayout,
            View boxMaterialView,
            View allAppsLayout) {
        if (!(turboLayout instanceof View) || dockLayout == null) {
            throw new IllegalArgumentException("missing Security Center material owner");
        }
        if (!protectVendorFallbackInternal(
                (View) turboLayout, dockLayout, abstractDockLayout,
                boxMaterialView, allAppsLayout)) {
            throw new IllegalStateException("Security Center vendor fallback unavailable");
        }
    }

    void claimCustom(
            Object turboLayout,
            View dockLayout,
            View abstractDockLayout,
            View boxMaterialView,
            View allAppsLayout) {
        if (!(turboLayout instanceof View) || dockLayout == null) {
            throw new IllegalArgumentException("missing Security Center material owner");
        }
        if (!claimCustomInternal(
                (View) turboLayout, dockLayout, abstractDockLayout,
                boxMaterialView, allAppsLayout)) {
            throw new IllegalStateException("Security Center Dock material unavailable");
        }
    }

    void restoreVendor(Object turboLayout) {
        if (turboLayout == null) throw new IllegalArgumentException("turboLayout == null");
        releaseClaimInternal(turboLayout);
    }

    private synchronized boolean protectVendorFallbackInternal(
            View turboLayout,
            View dockLayout,
            View abstractDockLayout,
            View boxMaterialView,
            View allAppsLayout) {
        if (turboLayout == null || dockLayout == null) return false;
        Object previousOwner = claimedOwner.get();
        if (previousOwner != null && previousOwner != turboLayout) {
            releaseClaimInternal(previousOwner);
        }
        // Vendor hooks already record intent before ownership is claimed. PREPARING intentionally
        // leaves those writes visible until a current-generation custom frame has been presented.
        return SecurityCenterMaterialModePolicy.prepareBind(turboLayout);
    }

    private synchronized boolean claimCustomInternal(
            View turboLayout,
            View dockLayout,
            View abstractDockLayout,
            View boxMaterialView,
            View allAppsLayout) {
        if (!protectVendorFallbackInternal(
                turboLayout, dockLayout, abstractDockLayout,
                boxMaterialView, allAppsLayout)) return false;
        try {
            SecurityCenterVendorMaterialState.claimOwner(
                    turboLayout, dockLayout, abstractDockLayout,
                    boxMaterialView, allAppsLayout);
            claimedOwner = new WeakReference<>(turboLayout);
            SecurityCenterVendorMaterialState.runModuleMutation(() -> {
                clearVendorTarget(dockLayout);
                clearVendorTarget(abstractDockLayout);
                clearVendorTarget(boxMaterialView);
                clearVendorTarget(allAppsLayout);
            });
            return true;
        } catch (Throwable error) {
            try { Api101Bridge.log("[DC][SecurityCenterGlass] claimCustom failed; restoring vendor", error); }
            catch (Throwable ignored) {}
            try { SecurityCenterVendorMaterialState.restoreOwner(turboLayout); }
            catch (Throwable ignored) {}
            claimedOwner = new WeakReference<>(null);
            return false;
        }
    }

    private synchronized void releaseClaimInternal() {
        Object owner = claimedOwner.get();
        if (owner != null) releaseClaimInternal(owner);
        else SecurityCenterMaterialModePolicy.resetLifecycle();
    }

    private synchronized void releaseClaimInternal(Object owner) {
        if (owner == null) return;
        android.os.Looper main = android.os.Looper.getMainLooper();
        if (android.os.Looper.myLooper() != main) {
            new android.os.Handler(main).post(() -> releaseClaimInternal(owner));
            return;
        }
        SecurityCenterVendorMaterialState.restoreOwner(owner);
        Object current = claimedOwner.get();
        if (current == owner) {
            claimedOwner = new WeakReference<>(null);
            SecurityCenterMaterialModePolicy.resetLifecycle();
        } else if (current == null) {
            SecurityCenterMaterialModePolicy.resetLifecycle();
        }
    }

    private void clearVendorTarget(View target) {
        if (target == null) return;
        resetVendorMaterial(target);
        MiBlurBridge.clearPassWindowBlur(target);
        target.setBackground(null);
    }

    private void resetVendorMaterial(View target) {
        invokeOptional(setMiBackgroundBlurMode, target, 0);
        invokeOptional(setMiBackgroundBlurRadius, target, 0);
        invoke(setMiViewBlurMode, target, 0);
        invokeOptional(setMiViewMaterialType, target, 0);
        invokeOptional(setMiGlassBlurRadius, target, 0, 0);
        invokeOptional(setMiBackgroundBlurType, target, 0);
        invokeOptional(setMiBackgroundLightBlendMode, target, 0);
        invokeOptional(setMiBlurWinType, target, 0);
        // RenderNode.setMiColorAdjust calls list.size() without null check on Android 17.
        invokeOptional(setMiColorAdjust, target, new java.util.ArrayList<>());
        invoke(clearMiBackgroundBlendColor, target);
        invokeOptional(setMiBloomStroke, target, (Object) new float[21]);
        invoke(setMiShadow, target, 0, 0f, 0f, 0f, 1f);
    }

    private static void invokeOptional(Method method, Object target, Object... args) {
        if (method == null) return;
        try {
            invoke(method, target, args);
        } catch (Throwable error) {
            try {
                Api101Bridge.log(
                        "[DC][SecurityCenterGlass] optional vendor clear failed: " + method.getName(),
                        error);
            } catch (Throwable ignored) {}
        }
    }

    private static Object invoke(Method method, Object target, Object... args) {
        try {
            method.setAccessible(true);
            return method.invoke(target, args);
        } catch (InvocationTargetException error) {
            Throwable cause = error.getCause();
            if (cause instanceof RuntimeException) throw (RuntimeException) cause;
            if (cause instanceof Error) throw (Error) cause;
            throw new IllegalStateException("vendor material invocation failed", cause);
        } catch (Throwable error) {
            throw new IllegalStateException("vendor material invocation failed", error);
        }
    }
}
