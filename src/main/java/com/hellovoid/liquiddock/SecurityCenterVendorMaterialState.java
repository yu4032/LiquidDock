package com.hellovoid.liquiddock;

import android.graphics.Point;
import android.graphics.drawable.Drawable;
import android.os.Handler;
import android.os.Looper;
import android.view.View;

import java.lang.ref.WeakReference;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.WeakHashMap;

/**
 * Mirrors vendor material intent at stable View APIs while LiquidDock temporarily owns carriers.
 *
 * <p>The tracker is installed before Security Center creates the sidebar. Vendor writes are
 * remembered. Once a carrier is claimed, later vendor writes update the remembered state but are
 * suppressed on-screen; LiquidDock writes run under an explicit guard. Releasing an owner replays
 * the latest remembered vendor state without calling any private Security Center restore method.
 */
final class SecurityCenterVendorMaterialState {
    private static final Object LOCK = new Object();
    private static final ThreadLocal<Integer> MODULE_MUTATION_DEPTH =
            ThreadLocal.withInitial(() -> 0);
    private static final Map<View, Snapshot> OBSERVED = new WeakHashMap<>();
    private static final Map<View, WeakReference<Object>> OWNER_BY_VIEW = new WeakHashMap<>();
    private static final Map<Object, List<WeakReference<View>>> VIEWS_BY_OWNER = new WeakHashMap<>();

    private static Method setBackground;
    private static Method setPassWindowBlurEnabled;
    private static Method setMiViewBlurMode;
    private static Method setMiBackgroundBlurMode;
    private static Method setMiBackgroundBlurRadius;
    private static Method setMiBackgroundBlendColors;
    private static Method clearMiBackgroundBlendColor;
    private static Method setMiBloomStroke;
    private static Method setMiShadow;
    // HyperOS 4 Bionic / Liquid Glass View APIs (rq.g / rq.m in Security Center).
    private static Method setMiViewMaterialType;
    private static Method setMiGlass;
    private static Method setMiGlassBlurRadius;
    private static Method setMiBackgroundBlurType;
    private static Method setMiBackgroundLightBlendMode;
    private static Method setMiBlurWinType;
    private static Method setMiColorAdjust;
    private static final Api102HookDomain TRACKING_HOOKS =
            Api102HookDomain.forProcess("securityCenter.materialTracking");

    private SecurityCenterVendorMaterialState() {}

    static synchronized boolean install() {
        if (TRACKING_HOOKS.isActive()) return true;
        if (TRACKING_HOOKS.state() != Api102HookDomain.State.IDLE) return false;
        TRACKING_HOOKS.begin();
        try {
            setBackground = requireTrackable(
                    "setBackground", new Class<?>[]{Drawable.class});
            setPassWindowBlurEnabled = requireTrackable(
                    "setPassWindowBlurEnabled", new Class<?>[]{boolean.class});
            setMiViewBlurMode = requireTrackable(
                    "setMiViewBlurMode", new Class<?>[]{int.class});
            setMiBackgroundBlurMode = requireTrackable(
                    "setMiBackgroundBlurMode", new Class<?>[]{int.class});
            setMiBackgroundBlurRadius = requireTrackable(
                    "setMiBackgroundBlurRadius", new Class<?>[]{int.class});
            setMiBackgroundBlendColors = requireTrackable(
                    "setMiBackgroundBlendColors", new Class<?>[]{ArrayList.class});
            clearMiBackgroundBlendColor = requireTrackable(
                    "clearMiBackgroundBlendColor", new Class<?>[0]);
            setMiBloomStroke = findOptionalTrackable(
                    "setMiBloomStroke", new Class<?>[]{float[].class});
            setMiShadow = requireTrackable(
                    "setMiShadow",
                    new Class<?>[]{int.class, float.class, float.class, float.class, float.class});
            setMiViewMaterialType = findOptionalTrackable(
                    "setMiViewMaterialType", new Class<?>[]{int.class});
            setMiGlass = findOptionalTrackable(
                    "setMiGlass", new Class<?>[]{float[].class});
            setMiGlassBlurRadius = findOptionalTrackable(
                    "setMiGlassBlurRadius", new Class<?>[]{int.class, int.class});
            setMiBackgroundBlurType = findOptionalTrackable(
                    "setMiBackgroundBlurType", new Class<?>[]{int.class});
            setMiBackgroundLightBlendMode = findOptionalTrackable(
                    "setMiBackgroundLightBlendMode", new Class<?>[]{int.class});
            setMiBlurWinType = findOptionalTrackable(
                    "setMiBlurWinType", new Class<?>[]{int.class});
            setMiColorAdjust = findOptionalTrackable(
                    "setMiColorAdjust", new Class<?>[]{ArrayList.class});

            hook(setBackground, (target, args) -> {
                Snapshot snapshot = snapshot(target);
                snapshot.backgroundKnown = true;
                snapshot.background = args.isEmpty() ? null : (Drawable) args.get(0);
            });
            hook(setPassWindowBlurEnabled, (target, args) -> {
                Snapshot snapshot = snapshot(target);
                snapshot.passEnabledKnown = true;
                snapshot.passEnabled = Boolean.TRUE.equals(args.get(0));
            });
            hook(setMiViewBlurMode, (target, args) -> {
                Snapshot snapshot = snapshot(target);
                snapshot.viewBlurModeKnown = true;
                snapshot.viewBlurMode = ((Number) args.get(0)).intValue();
            });
            hook(setMiBackgroundBlurMode, (target, args) -> {
                Snapshot snapshot = snapshot(target);
                snapshot.backgroundBlurModeKnown = true;
                snapshot.backgroundBlurMode = ((Number) args.get(0)).intValue();
            });
            hook(setMiBackgroundBlurRadius, (target, args) -> {
                Snapshot snapshot = snapshot(target);
                snapshot.backgroundBlurRadiusKnown = true;
                snapshot.backgroundBlurRadius = ((Number) args.get(0)).intValue();
            });
            hook(setMiBackgroundBlendColors, (target, args) -> {
                Snapshot snapshot = snapshot(target);
                snapshot.blendColorsKnown = true;
                snapshot.blendColors = copyBlendColors(args.isEmpty() ? null : args.get(0));
            });
            hook(clearMiBackgroundBlendColor, (target, args) -> {
                Snapshot snapshot = snapshot(target);
                snapshot.blendColorsKnown = true;
                snapshot.blendColors = null;
            });
            if (setMiBloomStroke != null) {
                hook(setMiBloomStroke, (target, args) -> {
                    Snapshot snapshot = snapshot(target);
                    snapshot.bloomKnown = true;
                    Object raw = args.isEmpty() ? null : args.get(0);
                    snapshot.bloom = raw instanceof float[] ? ((float[]) raw).clone() : null;
                });
            }
            hook(setMiShadow, (target, args) -> {
                Snapshot snapshot = snapshot(target);
                snapshot.shadowKnown = true;
                snapshot.shadowColor = ((Number) args.get(0)).intValue();
                snapshot.shadowX = ((Number) args.get(1)).floatValue();
                snapshot.shadowY = ((Number) args.get(2)).floatValue();
                snapshot.shadowRadius = ((Number) args.get(3)).floatValue();
                snapshot.shadowAlpha = ((Number) args.get(4)).floatValue();
            });
            if (setMiViewMaterialType != null) {
                hook(setMiViewMaterialType, (target, args) -> {
                    Snapshot snapshot = snapshot(target);
                    snapshot.viewMaterialTypeKnown = true;
                    snapshot.viewMaterialType = ((Number) args.get(0)).intValue();
                });
            }
            if (setMiGlass != null) {
                hook(setMiGlass, (target, args) -> {
                    Snapshot snapshot = snapshot(target);
                    snapshot.miGlassKnown = true;
                    Object raw = args.isEmpty() ? null : args.get(0);
                    snapshot.miGlass = raw instanceof float[] ? ((float[]) raw).clone() : null;
                });
            }
            if (setMiGlassBlurRadius != null) {
                hook(setMiGlassBlurRadius, (target, args) -> {
                    Snapshot snapshot = snapshot(target);
                    snapshot.miGlassBlurRadiusKnown = true;
                    snapshot.miGlassBlurRadius0 = ((Number) args.get(0)).intValue();
                    snapshot.miGlassBlurRadius1 = ((Number) args.get(1)).intValue();
                });
            }
            if (setMiBackgroundBlurType != null) {
                hook(setMiBackgroundBlurType, (target, args) -> {
                    Snapshot snapshot = snapshot(target);
                    snapshot.backgroundBlurTypeKnown = true;
                    snapshot.backgroundBlurType = ((Number) args.get(0)).intValue();
                });
            }
            if (setMiBackgroundLightBlendMode != null) {
                hook(setMiBackgroundLightBlendMode, (target, args) -> {
                    Snapshot snapshot = snapshot(target);
                    snapshot.backgroundLightBlendModeKnown = true;
                    snapshot.backgroundLightBlendMode = ((Number) args.get(0)).intValue();
                });
            }
            if (setMiBlurWinType != null) {
                hook(setMiBlurWinType, (target, args) -> {
                    Snapshot snapshot = snapshot(target);
                    snapshot.blurWinTypeKnown = true;
                    snapshot.blurWinType = ((Number) args.get(0)).intValue();
                });
            }
            if (setMiColorAdjust != null) {
                hook(setMiColorAdjust, (target, args) -> {
                    Snapshot snapshot = snapshot(target);
                    snapshot.colorAdjustKnown = true;
                    snapshot.colorAdjust = copyBlendColors(args.isEmpty() ? null : args.get(0));
                });
            }
            TRACKING_HOOKS.commit();
            return true;
        } catch (Throwable error) {
            TRACKING_HOOKS.abort();
            log("stable vendor material interception unavailable", error);
            return false;
        }
    }

    static void claimOwner(Object owner, View... targets) {
        if (owner == null) throw new IllegalArgumentException("owner == null");
        synchronized (LOCK) {
            List<WeakReference<View>> owned = VIEWS_BY_OWNER.computeIfAbsent(
                    owner, ignored -> new ArrayList<>());
            if (targets == null) return;
            for (View target : targets) {
                if (target == null) continue;
                WeakReference<Object> ownerRef = OWNER_BY_VIEW.get(target);
                Object existingOwner = ownerRef != null ? ownerRef.get() : null;
                if (existingOwner != null && existingOwner != owner) {
                    throw new IllegalStateException("Security Center material carrier already claimed");
                }
                if (existingOwner == owner) continue;

                Snapshot snapshot = snapshot(target);
                snapshot.backgroundKnown = true;
                snapshot.background = target.getBackground();
                OWNER_BY_VIEW.put(target, new WeakReference<>(owner));
                owned.add(new WeakReference<>(target));
            }
        }
    }

    static void restoreOwner(Object owner) {
        if (owner == null) return;
        // A Binder observer can request restoration off-thread. Keep the claim ledger
        // intact until the UI looper actually replays each View mutation.
        Looper main = Looper.getMainLooper();
        if (Looper.myLooper() != main) {
            boolean queued = new Handler(main).post(() -> {
                try {
                    restoreOwner(owner);
                } catch (Throwable error) {
                    log("vendor material deferred restore failed", error);
                }
            });
            if (!queued) throw new IllegalStateException("vendor material main-thread restore rejected");
            return;
        }
        List<RestoreEntry> restore = new ArrayList<>();
        synchronized (LOCK) {
            List<WeakReference<View>> owned = VIEWS_BY_OWNER.get(owner);
            if (owned == null) return;
            for (WeakReference<View> ref : owned) {
                View target = ref.get();
                if (target == null) continue;
                WeakReference<Object> currentOwnerRef = OWNER_BY_VIEW.get(target);
                Object currentOwner = currentOwnerRef != null ? currentOwnerRef.get() : null;
                if (currentOwner != owner) continue;
                Snapshot snapshot = OBSERVED.get(target);
                if (snapshot != null) restore.add(new RestoreEntry(target, new Snapshot(snapshot)));
            }
        }

        Throwable firstFailure = null;
        for (RestoreEntry entry : restore) {
            try {
                replay(entry.target, entry.snapshot);
                synchronized (LOCK) {
                    WeakReference<Object> currentRef = OWNER_BY_VIEW.get(entry.target);
                    if (currentRef != null && currentRef.get() == owner) {
                        OWNER_BY_VIEW.remove(entry.target);
                    }
                }
            } catch (Throwable error) {
                // Do not forget the owner on a partial replay: a later restore can
                // retry the failed carrier without reapplying successful ones.
                if (firstFailure == null) firstFailure = error;
                log("vendor material replay failed for " + entry.target.getClass().getName(), error);
            }
        }
        if (firstFailure == null) {
            synchronized (LOCK) {
                VIEWS_BY_OWNER.remove(owner);
            }
        } else {
            throw new IllegalStateException("Security Center vendor material replay failed", firstFailure);
        }
    }

    static void runModuleMutation(Runnable mutation) {
        if (mutation == null) return;
        withModuleMutation(() -> {
            mutation.run();
            return null;
        });
    }

    static <T> T withModuleMutation(Mutation<T> mutation) {
        if (mutation == null) return null;
        int depth = MODULE_MUTATION_DEPTH.get();
        MODULE_MUTATION_DEPTH.set(depth + 1);
        try {
            return mutation.run();
        } finally {
            if (depth == 0) MODULE_MUTATION_DEPTH.remove();
            else MODULE_MUTATION_DEPTH.set(depth);
        }
    }

    private static Method requireTrackable(String name, Class<?>[] parameterTypes) throws Exception {
        Method method = HookUtil.findMethodExact(View.class, name, parameterTypes);
        Class<?> result = method.getReturnType();
        if (result != void.class && result != boolean.class && result != Boolean.class) {
            throw new IllegalStateException("unsupported tracked View API return type: " + method);
        }
        return method;
    }

    private static Method findOptionalTrackable(String name, Class<?>[] parameterTypes) {
        try {
            return requireTrackable(name, parameterTypes);
        } catch (Throwable ignored) {
            return null;
        }
    }

    private static void hook(Method method, Recorder recorder) {
        final boolean isSetBackground = method == setBackground;
        TRACKING_HOOKS.hook(method, chain -> {
            if (!TRACKING_HOOKS.isActive() || isModuleMutation()) {
                return chain.proceed(chain.getArgs().toArray(new Object[0]));
            }
            Object receiver = chain.getThisObject();
            if (!(receiver instanceof View)) {
                return chain.proceed(chain.getArgs().toArray(new Object[0]));
            }
            View target = (View) receiver;
            if (isSetBackground && !isPotentialSidebarView(target)) {
                return chain.proceed(chain.getArgs().toArray(new Object[0]));
            }
            synchronized (LOCK) {
                recorder.record(target, chain.getArgs());
                if (isClaimedLocked(target)) return successfulSuppressionResult(method);
            }
            return chain.proceed(chain.getArgs().toArray(new Object[0]));
        });
    }

    private static boolean isPotentialSidebarView(View view) {
        android.view.ViewParent parent = view.getParent();
        if (parent == null) return true;
        View current = view;
        for (int depth = 0; depth < 8 && current != null; depth++) {
            String name = current.getClass().getName();
            if (name.contains("TurboLayout") || name.contains("dock")
                    || name.contains("Dock") || name.contains("GameBox")
                    || name.contains("VideoBox") || name.contains("Sidebar")) {
                return true;
            }
            android.view.ViewParent p = current.getParent();
            current = p instanceof View ? (View) p : null;
        }
        return false;
    }

    private static boolean isModuleMutation() {
        return MODULE_MUTATION_DEPTH.get() > 0;
    }

    private static boolean isClaimedLocked(View target) {
        WeakReference<Object> ref = OWNER_BY_VIEW.get(target);
        Object owner = ref != null ? ref.get() : null;
        if (owner != null) return true;
        if (ref != null) OWNER_BY_VIEW.remove(target);
        return false;
    }

    private static Object successfulSuppressionResult(Method method) {
        Class<?> result = method.getReturnType();
        if (result == boolean.class || result == Boolean.class) return Boolean.TRUE;
        return null;
    }

    private static Snapshot snapshot(View target) {
        Snapshot snapshot = OBSERVED.get(target);
        if (snapshot == null) {
            snapshot = new Snapshot();
            OBSERVED.put(target, snapshot);
        }
        return snapshot;
    }

    private static ArrayList<Object> copyBlendColors(Object raw) {
        if (!(raw instanceof ArrayList<?>)) return null;
        ArrayList<Object> copy = new ArrayList<>();
        for (Object value : (ArrayList<?>) raw) {
            if (value instanceof Point) copy.add(new Point((Point) value));
            else copy.add(value);
        }
        return copy;
    }

    private static void replay(View target, Snapshot snapshot) {
        withModuleMutation(() -> {
            if (snapshot.passEnabledKnown) {
                invoke(setPassWindowBlurEnabled, target, snapshot.passEnabled);
            }
            if (snapshot.backgroundBlurTypeKnown && setMiBackgroundBlurType != null) {
                invoke(setMiBackgroundBlurType, target, snapshot.backgroundBlurType);
            }
            if (snapshot.backgroundLightBlendModeKnown && setMiBackgroundLightBlendMode != null) {
                invoke(setMiBackgroundLightBlendMode, target, snapshot.backgroundLightBlendMode);
            }
            if (snapshot.blurWinTypeKnown && setMiBlurWinType != null) {
                invoke(setMiBlurWinType, target, snapshot.blurWinType);
            }
            if (snapshot.colorAdjustKnown && setMiColorAdjust != null) {
                invoke(setMiColorAdjust, target,
                        snapshot.colorAdjust != null
                                ? new ArrayList<>(snapshot.colorAdjust)
                                : new ArrayList<>());
            }
            if (snapshot.backgroundBlurModeKnown) {
                invoke(setMiBackgroundBlurMode, target, snapshot.backgroundBlurMode);
            }
            if (snapshot.backgroundBlurRadiusKnown) {
                invoke(setMiBackgroundBlurRadius, target, snapshot.backgroundBlurRadius);
            }
            if (snapshot.viewBlurModeKnown) {
                invoke(setMiViewBlurMode, target, snapshot.viewBlurMode);
            }
            if (snapshot.blendColorsKnown) {
                if (snapshot.blendColors == null) {
                    invoke(clearMiBackgroundBlendColor, target);
                } else {
                    invoke(setMiBackgroundBlendColors, target,
                            new ArrayList<>(snapshot.blendColors));
                }
            }
            if (snapshot.bloomKnown && setMiBloomStroke != null) {
                invoke(setMiBloomStroke, target,
                        (Object) (snapshot.bloom != null ? snapshot.bloom.clone() : null));
            }
            if (snapshot.viewMaterialTypeKnown && setMiViewMaterialType != null) {
                invoke(setMiViewMaterialType, target, snapshot.viewMaterialType);
            }
            if (snapshot.miGlassBlurRadiusKnown && setMiGlassBlurRadius != null) {
                invoke(setMiGlassBlurRadius, target,
                        snapshot.miGlassBlurRadius0, snapshot.miGlassBlurRadius1);
            }
            if (snapshot.miGlassKnown && setMiGlass != null
                    && snapshot.miGlass != null && snapshot.miGlass.length > 0) {
                invoke(setMiGlass, target, (Object) snapshot.miGlass.clone());
            }
            if (snapshot.shadowKnown) {
                invoke(setMiShadow, target,
                        snapshot.shadowColor,
                        snapshot.shadowX,
                        snapshot.shadowY,
                        snapshot.shadowRadius,
                        snapshot.shadowAlpha);
            }
            if (snapshot.backgroundKnown) {
                invoke(setBackground, target, snapshot.background);
            }
            return null;
        });
    }

    private static Object invoke(Method method, Object target, Object... args) {
        if (method == null) throw new IllegalStateException("tracked View API missing");
        try {
            method.setAccessible(true);
            return method.invoke(target, args);
        } catch (InvocationTargetException error) {
            Throwable cause = error.getCause() != null ? error.getCause() : error;
            if (cause instanceof RuntimeException) throw (RuntimeException) cause;
            if (cause instanceof Error) throw (Error) cause;
            throw new IllegalStateException("tracked View API invocation failed", cause);
        } catch (Throwable error) {
            throw new IllegalStateException("tracked View API invocation failed", error);
        }
    }

    private static void log(String message, Throwable error) {
        try { Api101Bridge.log("[DC][SecurityCenterGlass] " + message, error); }
        catch (Throwable ignored) {}
    }

    private interface Recorder {
        void record(View target, List<?> args);
    }

    interface Mutation<T> {
        T run();
    }

    private static final class RestoreEntry {
        final View target;
        final Snapshot snapshot;

        RestoreEntry(View target, Snapshot snapshot) {
            this.target = target;
            this.snapshot = snapshot;
        }
    }

    private static final class Snapshot {
        boolean backgroundKnown;
        Drawable background;
        boolean passEnabledKnown;
        boolean passEnabled;
        boolean viewBlurModeKnown;
        int viewBlurMode;
        boolean backgroundBlurModeKnown;
        int backgroundBlurMode;
        boolean backgroundBlurRadiusKnown;
        int backgroundBlurRadius;
        boolean blendColorsKnown;
        ArrayList<Object> blendColors;
        boolean bloomKnown;
        float[] bloom;
        boolean shadowKnown;
        int shadowColor;
        float shadowX;
        float shadowY;
        float shadowRadius;
        float shadowAlpha;
        boolean viewMaterialTypeKnown;
        int viewMaterialType;
        boolean miGlassKnown;
        float[] miGlass;
        boolean miGlassBlurRadiusKnown;
        int miGlassBlurRadius0;
        int miGlassBlurRadius1;
        boolean backgroundBlurTypeKnown;
        int backgroundBlurType;
        boolean backgroundLightBlendModeKnown;
        int backgroundLightBlendMode;
        boolean blurWinTypeKnown;
        int blurWinType;
        boolean colorAdjustKnown;
        ArrayList<Object> colorAdjust;

        Snapshot() {}

        Snapshot(Snapshot other) {
            backgroundKnown = other.backgroundKnown;
            background = other.background;
            passEnabledKnown = other.passEnabledKnown;
            passEnabled = other.passEnabled;
            viewBlurModeKnown = other.viewBlurModeKnown;
            viewBlurMode = other.viewBlurMode;
            backgroundBlurModeKnown = other.backgroundBlurModeKnown;
            backgroundBlurMode = other.backgroundBlurMode;
            backgroundBlurRadiusKnown = other.backgroundBlurRadiusKnown;
            backgroundBlurRadius = other.backgroundBlurRadius;
            blendColorsKnown = other.blendColorsKnown;
            blendColors = other.blendColors == null ? null : new ArrayList<>(other.blendColors);
            bloomKnown = other.bloomKnown;
            bloom = other.bloom == null ? null : other.bloom.clone();
            shadowKnown = other.shadowKnown;
            shadowColor = other.shadowColor;
            shadowX = other.shadowX;
            shadowY = other.shadowY;
            shadowRadius = other.shadowRadius;
            shadowAlpha = other.shadowAlpha;
            viewMaterialTypeKnown = other.viewMaterialTypeKnown;
            viewMaterialType = other.viewMaterialType;
            miGlassKnown = other.miGlassKnown;
            miGlass = other.miGlass == null ? null : other.miGlass.clone();
            miGlassBlurRadiusKnown = other.miGlassBlurRadiusKnown;
            miGlassBlurRadius0 = other.miGlassBlurRadius0;
            miGlassBlurRadius1 = other.miGlassBlurRadius1;
            backgroundBlurTypeKnown = other.backgroundBlurTypeKnown;
            backgroundBlurType = other.backgroundBlurType;
            backgroundLightBlendModeKnown = other.backgroundLightBlendModeKnown;
            backgroundLightBlendMode = other.backgroundLightBlendMode;
            blurWinTypeKnown = other.blurWinTypeKnown;
            blurWinType = other.blurWinType;
            colorAdjustKnown = other.colorAdjustKnown;
            colorAdjust = other.colorAdjust == null ? null : new ArrayList<>(other.colorAdjust);
        }
    }
}
