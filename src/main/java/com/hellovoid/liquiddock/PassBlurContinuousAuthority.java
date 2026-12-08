package com.hellovoid.liquiddock;

import android.view.Surface;
import android.view.SurfaceControl;

import java.lang.reflect.Method;
import java.util.Map;
import java.util.WeakHashMap;
import java.util.function.BooleanSupplier;

/**
 * Shared authority keeping LiquidDock-owned PassBlur producers authoritative on a target
 * process's root SurfaceControl while preventing vendor blur pipelines from stealing the target.
 */
final class PassBlurContinuousAuthority {
    private static final class Claim {
        final Surface surface;
        final float scale;
        boolean updatesEnabled = true;
        final PassBlurClaimSubmissionGuard submission = new PassBlurClaimSubmissionGuard();

        Claim(Surface surface, float scale) {
            this.surface = surface;
            this.scale = scale;
        }
    }

    private final String tag;
    private final BooleanSupplier activeGate;
    private final boolean logLifecycle;
    private final Object lock = new Object();
    private final Map<SurfaceControl, Claim> activeRoots = new WeakHashMap<>();
    private volatile boolean hasActiveRoots;
    private boolean installed;

    PassBlurContinuousAuthority(String tag, BooleanSupplier activeGate, boolean logLifecycle) {
        this.tag = tag;
        this.activeGate = activeGate;
        this.logLifecycle = logLifecycle;
    }

    boolean install() {
        synchronized (lock) {
            if (installed) return true;
            try {
                Class<?> transactionClass = SurfaceControl.Transaction.class;
                Method setPassBlurSurface = transactionClass.getMethod(
                        "SetPassBlurSurface", SurfaceControl.class, Surface.class);
                Method setUpdateTextureFlag = transactionClass.getMethod(
                        "setUpdateTextureFlag", SurfaceControl.class, Boolean.TYPE, Float.TYPE);

                HookUtil.hook(setPassBlurSurface, chain -> {
                    Object[] args = chain.getArgs().toArray(new Object[0]);
                    if (!hasActiveRoots) return chain.proceed(args);
                    SurfaceControl root = args.length > 0 && args[0] instanceof SurfaceControl
                            ? (SurfaceControl) args[0] : null;
                    Claim claim = root != null ? claimFor(root) : null;
                    if (claim != null && isGateActive()) {
                        boolean detaching = Miuix307PassBlurBridge.isModuleDetach(root);
                        Surface requested = args.length > 1 && args[1] instanceof Surface
                                ? (Surface) args[1] : null;
                        if (claim.submission.shouldSuppress(
                                detaching, requested == claim.surface)) {
                            return suppressSurfaceWrite(setPassBlurSurface, chain.getThisObject());
                        }
                    }
                    return chain.proceed(args);
                });

                HookUtil.hook(setUpdateTextureFlag, chain -> {
                    Object[] args = chain.getArgs().toArray(new Object[0]);
                    if (!hasActiveRoots) return chain.proceed(args);
                    SurfaceControl root = args.length > 0 && args[0] instanceof SurfaceControl
                            ? (SurfaceControl) args[0] : null;
                    Claim claim = root != null ? claimFor(root) : null;
                    if (claim != null && isGateActive()
                            && !Miuix307PassBlurBridge.isModuleDetach(root)) {
                        if (logLifecycle) {
                            boolean requestedEnabled = args.length > 1
                                    && args[1] instanceof Boolean && (Boolean) args[1];
                            float requestedScale = args.length > 2 && args[2] instanceof Float
                                    ? (Float) args[2] : Float.NaN;
                            boolean changed = requestedEnabled != claim.updatesEnabled
                                    || !Float.isFinite(requestedScale)
                                    || Float.compare(requestedScale, claim.scale) != 0;
                            if (changed) {
                                log("preserved LiquidDock PassBlur update contract layerId="
                                        + Miuix307PassBlurBridge.surfaceLayerId(root)
                                        + " requestedEnabled=" + requestedEnabled
                                        + " requestedScale=" + requestedScale
                                        + " replacementScale=" + claim.scale);
                            }
                        }
                        args[1] = Boolean.valueOf(claim.updatesEnabled);
                        args[2] = Float.valueOf(claim.scale);
                    }
                    return chain.proceed(args);
                });

                installed = true;
                if (logLifecycle) log("continuous PassBlur output authority installed");
                return true;
            } catch (Throwable error) {
                log("continuous PassBlur output authority unavailable cause="
                        + failureSummary(error));
                return false;
            }
        }
    }

    void claim(SurfaceControl root, Surface surface, float scale) {
        if (root == null || surface == null || !Float.isFinite(scale) || scale <= 0f) return;
        synchronized (lock) {
            activeRoots.put(root, new Claim(surface, scale));
            hasActiveRoots = true;
        }
        if (logLifecycle) {
            log("claimed LiquidDock PassBlur output layerId="
                    + Miuix307PassBlurBridge.surfaceLayerId(root) + " scale=" + scale);
        }
    }

    void setUpdatesEnabled(SurfaceControl root, boolean enabled) {
        if (root == null) return;
        synchronized (lock) {
            Claim current = activeRoots.get(root);
            if (current != null) current.updatesEnabled = enabled;
        }
    }

    void release(SurfaceControl root, Surface surface) {
        if (root == null) return;
        synchronized (lock) {
            Claim current = activeRoots.get(root);
            if (current != null && (surface == null || current.surface == surface)) {
                activeRoots.remove(root);
            }
            hasActiveRoots = !activeRoots.isEmpty();
        }
        if (logLifecycle) {
            log("released LiquidDock PassBlur output layerId="
                    + Miuix307PassBlurBridge.surfaceLayerId(root));
        }
    }

    private boolean isGateActive() {
        return activeGate == null || activeGate.getAsBoolean();
    }

    private Claim claimFor(SurfaceControl root) {
        synchronized (lock) {
            Claim claim = activeRoots.get(root);
            if (activeRoots.isEmpty()) hasActiveRoots = false;
            return claim;
        }
    }

    private static Object suppressSurfaceWrite(Method method, Object receiver) {
        Class<?> result = method.getReturnType();
        if (result == void.class) return null;
        return receiver != null && result.isInstance(receiver) ? receiver : null;
    }

    private static String failureSummary(Throwable error) {
        if (error == null) return "unknown";
        String message = error.getMessage();
        return error.getClass().getName()
                + (message == null || message.isEmpty() ? "" : ": " + message);
    }

    private void log(String message) {
        try { Api101Bridge.log(tag + " " + message); }
        catch (Throwable ignored) {}
    }
}
