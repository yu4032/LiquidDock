package com.hellovoid.liquiddock;

import android.os.SystemClock;
import android.os.Handler;
import android.os.Looper;
import android.view.Surface;
import android.view.SurfaceControl;
import android.view.View;

import java.lang.reflect.Method;
import java.util.Arrays;
import java.util.ArrayList;

/**
 * Minimal HyperOS 3.0.307 bridge that asks SurfaceFlinger PassBlur to render into a caller-owned
 * producer Surface. Pixel ownership remains in GPU buffers; this class never captures or maps the
 * backdrop on the CPU.
 *
 * A bind is always continuous. The independent Dock relies on that historical behavior. Workspace
 * sessions may explicitly pulse or pause their own binding after bind; those calls must never be
 * inferred from the material-host hierarchy because Floating Dock window topology is vendor-specific.
 */
final class Miuix307PassBlurBridge {
    private static final String TAG = "[DC][PBGL]";
    private static final String FRAME_SYNC_TAG = "[DC][DockFrameSync]";
    private static final String GBOARD_FRAME_SYNC_TAG = "[DC][GboardFrameSync]";
    private static final String WORKSPACE_FRAME_SYNC_TAG = "[DC][WorkspaceFrameSync]";
    private static final int FORCE_REFRESH_LEASE_MS = 250;
    private static final long FORCE_REFRESH_MIN_INTERVAL_MS = 50L;
    private static final long FORCE_REFRESH_ERROR_LOG_MIN_MS = 5000L;
    private static long lastForceRefreshErrorLogMs;
    private static final long DETACH_COMMIT_WARN_MS = 1_000L;
    private static final Handler MAIN = new Handler(Looper.getMainLooper());
    // Only the module's actual detach may send a null producer for a claimed root.
    private static final ThreadLocal<SurfaceControl> MODULE_DETACH_ROOT = new ThreadLocal<>();

    static boolean isModuleDetach(SurfaceControl root) {
        return root != null && MODULE_DETACH_ROOT.get() == root;
    }

    static final class Binding {
        final SurfaceControl rootSurface;
        final Surface producerSurface;
        final Method setPassBlurSurface;
        final Method setUpdateTextureFlag;
        final Method setMiBlurWinExc;
        final Method setForceRefresh;
        final float scale;
        final String rootName;
        final int viewRootIdentity;
        final int surfaceSequenceId;
        final int rootLayerId;
        final PassBlurDomain domain;
        volatile boolean bound = true;
        volatile boolean updatesEnabled = true;
        boolean detachPending;
        boolean detachApplyReturned;
        boolean detachSubmitFailed;
        long detachSubmittedUptimeMs;
        boolean vendorClaimReleased;
        final ArrayList<Runnable> detachCallbacks = new ArrayList<>();
        volatile boolean workspaceTransitionFrameSync;
        volatile long lastForceRefreshMs;

        Binding(
                SurfaceControl rootSurface,
                Surface producerSurface,
                Method setPassBlurSurface,
                Method setUpdateTextureFlag,
                Method setMiBlurWinExc,
                Method setForceRefresh,
                float scale,
                String rootName,
                int viewRootIdentity,
                int surfaceSequenceId,
                int rootLayerId,
                PassBlurDomain domain) {
            this.rootSurface = rootSurface;
            this.producerSurface = producerSurface;
            this.setPassBlurSurface = setPassBlurSurface;
            this.setUpdateTextureFlag = setUpdateTextureFlag;
            this.setMiBlurWinExc = setMiBlurWinExc;
            this.setForceRefresh = setForceRefresh;
            this.scale = scale;
            this.rootName = rootName;
            this.viewRootIdentity = viewRootIdentity;
            this.surfaceSequenceId = surfaceSequenceId;
            this.rootLayerId = rootLayerId;
            this.domain = domain;
        }
    }

    private Miuix307PassBlurBridge() {}

    static Binding bind(PassBlurBindRequest request, Surface producerSurface) {
        if (request == null || request.host() == null || producerSurface == null) return null;
        View materialHost = request.host();
        PassBlurDomain domain = request.domain();
        boolean launcherWorkspace = domain == PassBlurDomain.LAUNCHER_WORKSPACE;
        if (PassBlurBindPolicy.requiresUnlockGate(domain)
                && LauncherGlassHomePresentationHook.isUnlockProducerBlocked()) {
            MainHook.log(TAG + " PassBlur Workspace bind blocked by unlock producer gate");
            return null;
        }
        SurfaceControl rootSurface = null;
        boolean securityCenterClaimed = false;
        boolean gboardClaimed = false;
        boolean searchboxClaimed = false;
        try {
            Method getViewRootImpl = View.class.getDeclaredMethod("getViewRootImpl");
            getViewRootImpl.setAccessible(true);
            Object viewRoot = getViewRootImpl.invoke(materialHost);
            if (viewRoot == null) {
                MainHook.log(TAG + " PassBlur bind unavailable: ViewRootImpl=null");
                return null;
            }

            Method getSurfaceControl = viewRoot.getClass().getDeclaredMethod("getSurfaceControl");
            getSurfaceControl.setAccessible(true);
            Object rootValue = getSurfaceControl.invoke(viewRoot);
            if (!(rootValue instanceof SurfaceControl)) {
                MainHook.log(TAG + " PassBlur bind unavailable: root SurfaceControl missing");
                return null;
            }
            rootSurface = (SurfaceControl) rootValue;
            if (!rootSurface.isValid()) {
                MainHook.log(TAG + " PassBlur bind unavailable: invalid root surface");
                return null;
            }

            Class<?> transactionClass = SurfaceControl.Transaction.class;
            Method setPassBlurSurface = transactionClass.getMethod(
                    "SetPassBlurSurface", SurfaceControl.class, Surface.class);
            Method setUpdateTextureFlag = transactionClass.getMethod(
                    "setUpdateTextureFlag", SurfaceControl.class, Boolean.TYPE, Float.TYPE);
            Method setMiBlurWinExc = transactionClass.getMethod(
                    "setMiBlurWinExc", SurfaceControl.class, String[].class);
            Method setForceRefresh = null;
            if (domain == PassBlurDomain.DOCK
                    || domain == PassBlurDomain.GBOARD_FLOATING
                    || domain == PassBlurDomain.LAUNCHER_WORKSPACE
                    || domain == PassBlurDomain.SECURITY_CENTER) {
                try {
                    setForceRefresh = transactionClass.getMethod(
                            "setForceRefresh", SurfaceControl.class, Integer.TYPE);
                } catch (Throwable error) {
                    String frameSyncTag = domain == PassBlurDomain.GBOARD_FLOATING
                            ? GBOARD_FRAME_SYNC_TAG
                            : domain == PassBlurDomain.LAUNCHER_WORKSPACE
                            ? WORKSPACE_FRAME_SYNC_TAG : FRAME_SYNC_TAG;
                    MainHook.log(frameSyncTag
                            + " force refresh lease unavailable: " + error);
                }
            }

            String rootName = surfaceName(rootSurface);
            int viewRootIdentity = System.identityHashCode(viewRoot);
            int surfaceSequenceId = readSurfaceSequenceId(viewRoot);
            int rootLayerId = surfaceLayerId(rootSurface);
            String[] exclusions = PassBlurBindPolicy.exclusions(rootName, request.extraExclusions());
            float scale = request.nativeScale();

            if (domain == PassBlurDomain.SECURITY_CENTER) {
                SecurityCenterPassBlurContinuousAuthority.claim(rootSurface, producerSurface, scale);
                securityCenterClaimed = true;
            }
            if (domain == PassBlurDomain.GBOARD_FLOATING) {
                GboardPassBlurContinuousAuthority.claim(rootSurface, producerSurface, scale);
                gboardClaimed = true;
            }
            if (domain == PassBlurDomain.MIUI_SEARCHBOX) {
                MiuiSearchboxPassBlurContinuousAuthority.claim(rootSurface, producerSurface, scale);
                searchboxClaimed = true;
            }

            long initialForceRefreshMs = 0L;
            try (SurfaceControl.Transaction transaction = new SurfaceControl.Transaction()) {
                setMiBlurWinExc.invoke(transaction, rootSurface, (Object) exclusions);
                if (!PassBlurProducerSubmissionGate.trySubmit(producerSurface)) {
                    throw new IllegalStateException("PassBlur producer already submitted to native SF");
                }
                setPassBlurSurface.invoke(transaction, rootSurface, producerSurface);
                setUpdateTextureFlag.invoke(
                        transaction, rootSurface, Boolean.TRUE, Float.valueOf(scale));
                if (domain == PassBlurDomain.SECURITY_CENTER && setForceRefresh != null) {
                    setForceRefresh.invoke(
                            transaction, rootSurface, Integer.valueOf(FORCE_REFRESH_LEASE_MS));
                    initialForceRefreshMs = SystemClock.uptimeMillis();
                }
                transaction.apply();
            }

            Binding binding = new Binding(
                    rootSurface,
                    producerSurface,
                    setPassBlurSurface,
                    setUpdateTextureFlag,
                    setMiBlurWinExc,
                    setForceRefresh,
                    scale,
                    rootName,
                    viewRootIdentity,
                    surfaceSequenceId,
                    rootLayerId,
                    domain);
            binding.lastForceRefreshMs = initialForceRefreshMs;

            MainHook.log(TAG + " PassBlur producer bound scale=" + scale
                    + " requestedScale=" + request.requestedScale()
                    + " root=" + rootName
                    + " layerId=" + rootLayerId
                    + " surfaceSeq=" + surfaceSequenceId
                    + " viewRootId=" + viewRootIdentity
                    + " launcherWorkspace=" + launcherWorkspace
                    + " output=TextureView-in-root"
                    + " mode=continuous-on-bind"
                    + " exclusions=" + Arrays.toString(exclusions));
            return binding;
        } catch (Throwable error) {
            if (securityCenterClaimed && rootSurface != null) {
                SecurityCenterPassBlurContinuousAuthority.release(rootSurface, producerSurface);
            }
            if (gboardClaimed && rootSurface != null) {
                GboardPassBlurContinuousAuthority.release(rootSurface, producerSurface);
            }
            if (searchboxClaimed && rootSurface != null) {
                MiuiSearchboxPassBlurContinuousAuthority.release(rootSurface, producerSurface);
            }
            MainHook.log(TAG + " PassBlur bind unavailable: " + error);
            return null;
        }
    }

    /** Workspace-only demand pulse. Dock keeps main's persistent continuous-on-bind mode. */
    static void requestSingleUpdate(Binding binding, View host) {
        if (binding == null || host == null || !binding.bound) return;
        if (binding.domain != PassBlurDomain.LAUNCHER_WORKSPACE) {
            // A non-Workspace consumer (notably active drag glass) owns a live backdrop lease.
            // Treat accidental single-frame requests as continuous capture instead of freezing
            // its already-prepared background.
            resumeUpdates(binding);
            host.postInvalidateOnAnimation();
            return;
        }
        if (PassBlurBindPolicy.requiresUnlockGate(binding.domain)
                && LauncherGlassHomePresentationHook.isUnlockProducerBlocked()) {
            MainHook.log(TAG + " PassBlur Workspace single update blocked by unlock producer gate");
            return;
        }
        setUpdatesEnabled(binding, true, false);
        // The Session pauses ordinary Workspace capture after onFreshFrame has been
        // acknowledged by RootPassBlurBackend, not after a guessed number of UI frames.
        host.postInvalidateOnAnimation();
    }

    /** Persistent resume used by Dock and root-bound live-capture domains. */
    static void resumeUpdates(Binding binding) {
        if (binding == null) return;
        if (PassBlurBindPolicy.requiresUnlockGate(binding.domain)
                && LauncherGlassHomePresentationHook.isUnlockProducerBlocked()) {
            MainHook.log(TAG + " PassBlur Workspace resume blocked by unlock producer gate");
            return;
        }
        boolean force = binding.domain == PassBlurDomain.SECURITY_CENTER
                || binding.domain == PassBlurDomain.GBOARD_FLOATING
                || binding.domain == PassBlurDomain.MIUI_SEARCHBOX
                || binding.domain == PassBlurDomain.RECENTS_CAPSULE;
        setUpdatesEnabled(binding, true, force);
    }

    /** Workspace idle suspension and vendor-snapshot Dock suspension. */
    static void pauseUpdates(Binding binding) {
        if (binding == null) return;
        setUpdatesEnabled(binding, false, false);
    }

    private static void setUpdatesEnabled(Binding binding, boolean enabled, boolean force) {
        if (binding == null) return;
        synchronized (binding) {
            if (!binding.bound || !binding.rootSurface.isValid()) return;
            if (!force && binding.updatesEnabled == enabled) return;
            if (binding.domain == PassBlurDomain.GBOARD_FLOATING) {
                GboardPassBlurContinuousAuthority.setUpdatesEnabled(
                        binding.rootSurface, enabled);
            }
            if (binding.domain == PassBlurDomain.MIUI_SEARCHBOX) {
                MiuiSearchboxPassBlurContinuousAuthority.setUpdatesEnabled(
                        binding.rootSurface, enabled);
            }
            try (SurfaceControl.Transaction transaction = new SurfaceControl.Transaction()) {
                binding.setUpdateTextureFlag.invoke(
                        transaction,
                        binding.rootSurface,
                        Boolean.valueOf(enabled),
                        Float.valueOf(binding.scale));
                if (enabled
                        && binding.domain == PassBlurDomain.SECURITY_CENTER
                        && binding.setForceRefresh != null) {
                    binding.setForceRefresh.invoke(
                            transaction,
                            binding.rootSurface,
                            Integer.valueOf(FORCE_REFRESH_LEASE_MS));
                    binding.lastForceRefreshMs = SystemClock.uptimeMillis();
                } else if (!enabled
                        && (binding.domain == PassBlurDomain.GBOARD_FLOATING
                                || binding.domain == PassBlurDomain.SECURITY_CENTER)
                        && binding.setForceRefresh != null) {
                    binding.setForceRefresh.invoke(
                            transaction,
                            binding.rootSurface,
                            Integer.valueOf(0));
                    binding.lastForceRefreshMs = 0L;
                }
                transaction.apply();
                binding.updatesEnabled = enabled;
                MainHook.log(TAG + " PassBlur producer updates=" + enabled
                        + " force=" + force
                        + " domain=" + binding.domain
                        + " root=" + binding.rootName);
            } catch (Throwable error) {
                MainHook.log(TAG + " PassBlur update toggle failed: " + error);
            }
        }
    }

    /**
     * Producer-driven force-refresh lease for high-refresh domains. Dock honors its GUI switch;
     * floating Gboard uses the lease only while its PassBlur producer updates remain enabled.
     * Once arrivals stop, no more transactions are sent and vendor pacing resumes when the
     * existing lease expires.
     */
    static void setWorkspaceTransitionFrameSync(Binding binding, boolean enabled) {
        if (binding == null) return;
        synchronized (binding) {
            if (!binding.bound || binding.domain != PassBlurDomain.LAUNCHER_WORKSPACE) return;
            binding.workspaceTransitionFrameSync = enabled;
            if (enabled) {
                renewForceRefresh(binding);
                return;
            }
            if (binding.setForceRefresh == null || !binding.rootSurface.isValid()) {
                binding.lastForceRefreshMs = 0L;
                return;
            }
            try (SurfaceControl.Transaction transaction = new SurfaceControl.Transaction()) {
                binding.setForceRefresh.invoke(
                        transaction,
                        binding.rootSurface,
                        Integer.valueOf(0));
                transaction.apply();
            } catch (Throwable error) {
                long now = SystemClock.uptimeMillis();
                if (now - lastForceRefreshErrorLogMs >= FORCE_REFRESH_ERROR_LOG_MIN_MS) {
                    lastForceRefreshErrorLogMs = now;
                    MainHook.log(WORKSPACE_FRAME_SYNC_TAG
                            + " force refresh release failed: " + error);
                }
            } finally {
                binding.lastForceRefreshMs = 0L;
            }
        }
    }

    static void renewForceRefresh(Binding binding) {
        if (binding == null) return;
        synchronized (binding) {
            if (!binding.bound || !binding.updatesEnabled) return;
            boolean dock = binding.domain == PassBlurDomain.DOCK;
            boolean gboard = binding.domain == PassBlurDomain.GBOARD_FLOATING;
            boolean securityCenter = binding.domain == PassBlurDomain.SECURITY_CENTER;
            boolean workspace = binding.domain == PassBlurDomain.LAUNCHER_WORKSPACE
                    && binding.workspaceTransitionFrameSync;
            if (!dock && !gboard && !securityCenter && !workspace) return;
            if (dock && !VisualRuntimeState.isDockFrameSyncEnabled()) return;
            if (binding.setForceRefresh == null || !binding.rootSurface.isValid()) return;
            long now = SystemClock.uptimeMillis();
            if (now - binding.lastForceRefreshMs < FORCE_REFRESH_MIN_INTERVAL_MS) return;
            binding.lastForceRefreshMs = now;
            try (SurfaceControl.Transaction transaction = new SurfaceControl.Transaction()) {
                binding.setForceRefresh.invoke(
                        transaction,
                        binding.rootSurface,
                        Integer.valueOf(FORCE_REFRESH_LEASE_MS));
                transaction.apply();
            } catch (Throwable error) {
                long errorNow = SystemClock.uptimeMillis();
                if (errorNow - lastForceRefreshErrorLogMs >= FORCE_REFRESH_ERROR_LOG_MIN_MS) {
                    lastForceRefreshErrorLogMs = errorNow;
                    String frameSyncTag = gboard ? GBOARD_FRAME_SYNC_TAG
                            : workspace ? WORKSPACE_FRAME_SYNC_TAG : FRAME_SYNC_TAG;
                    MainHook.log(frameSyncTag
                            + " force refresh renew failed: " + error);
                }
            }
        }
    }

    static String detachState(Binding binding) {
        if (binding == null) return "NO_BINDING";
        synchronized (binding) {
            if (!binding.bound) return "DETACHED";
            if (!binding.rootSurface.isValid()) return "ROOT_INVALID";
            if (binding.detachPending) {
                return "WAITING_COMMIT(applyReturned=" + binding.detachApplyReturned
                        + ",elapsedMs=" + (SystemClock.uptimeMillis() - binding.detachSubmittedUptimeMs)
                        + ",layerId=" + binding.rootLayerId + ")";
            }
            return binding.detachSubmitFailed ? "SUBMIT_FAILED" : "BOUND";
        }
    }

    /**
     * Only a committed native detach permits producer destruction. A dead root permits
     * dropping its vendor override claim, NOT freeing a possibly in-flight BufferQueue.
     * A one-second missing-commit warning is diagnostic only; no timeout frees the GPU.
     */
    static boolean tryUnbind(Binding binding, Runnable onCommitted) {
        if (binding == null) return true;
        synchronized (binding) {
            if (!binding.bound) return true;
            if (onCommitted != null && !binding.detachCallbacks.contains(onCommitted)) {
                binding.detachCallbacks.add(onCommitted);
            }
            try {
                if (!binding.rootSurface.isValid()) {
                    boolean firstInvalidation = !binding.vendorClaimReleased;
                    releaseVendorClaim(binding);
                    if (firstInvalidation) {
                        MainHook.log(TAG + " PassBlur root invalid; claim released, producer retained root="
                                + binding.rootName);
                    }
                    return false;
                }
                if (binding.detachPending) return false;
                binding.detachSubmitFailed = false;
                try (SurfaceControl.Transaction transaction = new SurfaceControl.Transaction()) {
                    MODULE_DETACH_ROOT.set(binding.rootSurface);
                    try {
                        binding.setPassBlurSurface.invoke(transaction, binding.rootSurface, null);
                        binding.setUpdateTextureFlag.invoke(
                                transaction, binding.rootSurface, Boolean.FALSE,
                                Float.valueOf(binding.scale));
                        binding.setMiBlurWinExc.invoke(
                                transaction, binding.rootSurface, (Object) new String[0]);
                    } finally {
                        MODULE_DETACH_ROOT.remove();
                    }
                    transaction.addTransactionCommittedListener(
                            Runnable::run, () -> onDetachCommitted(binding));
                    binding.detachPending = true;
                    binding.detachSubmittedUptimeMs = SystemClock.uptimeMillis();
                    transaction.apply();
                    binding.detachApplyReturned = true;
                }
                if (binding.domain == PassBlurDomain.SYSTEMUI_HANDLE_MENU) {
                    MainHook.log(TAG + " PassBlur detach apply returned root=" + binding.rootName
                            + " layerId=" + binding.rootLayerId + " state=" + detachState(binding));
                }
                // Dispatch errors after apply() must not clear detachPending. Native
                // confirmation may still arrive even if the diagnostic Handler fails.
                if (binding.detachPending) {
                    try {
                        boolean posted = MAIN.postDelayed(() -> {
                            synchronized (binding) {
                                if (binding.bound && binding.detachPending) {
                                    MainHook.log(TAG + " PassBlur detach commit unconfirmed after 1s;"
                                            + " producer retained root=" + binding.rootName);
                                }
                            }
                        }, DETACH_COMMIT_WARN_MS);
                        if (!posted) MainHook.log(TAG + " detach watchdog enqueue unavailable");
                        else if (binding.domain == PassBlurDomain.SYSTEMUI_HANDLE_MENU) {
                            MainHook.log(TAG + " PassBlur detach watchdog scheduled layerId="
                                    + binding.rootLayerId);
                        }
                    } catch (Throwable diagnosticError) {
                        try { MainHook.log(TAG + " detach watchdog failed: " + diagnosticError); }
                        catch (Throwable ignored) {}
                    }
                }
                return !binding.bound;
            } catch (Throwable error) {
                binding.detachPending = false;
                binding.detachSubmitFailed = true;
                try { MainHook.log(TAG + " PassBlur detach submit failed; binding retained: " + error); }
                catch (Throwable ignored) {}
                return false;
            }
        }
    }

    static boolean tryUnbind(Binding binding) {
        return tryUnbind(binding, null);
    }

    private static void releaseVendorClaim(Binding binding) {
        // Caller holds binding monitor. release(root, producer) is identity-checked,
        // so a stale retire cannot erase a newer generation's root claim.
        if (binding.vendorClaimReleased) return;
        if (binding.domain == PassBlurDomain.SECURITY_CENTER) {
            SecurityCenterPassBlurContinuousAuthority.release(
                    binding.rootSurface, binding.producerSurface);
        } else if (binding.domain == PassBlurDomain.GBOARD_FLOATING) {
            GboardPassBlurContinuousAuthority.release(
                    binding.rootSurface, binding.producerSurface);
        } else if (binding.domain == PassBlurDomain.MIUI_SEARCHBOX) {
            MiuiSearchboxPassBlurContinuousAuthority.release(
                    binding.rootSurface, binding.producerSurface);
        }
        binding.vendorClaimReleased = true;
    }

    private static void onDetachCommitted(Binding binding) {
        ArrayList<Runnable> callbacks;
        synchronized (binding) {
            if (!binding.detachPending || !binding.bound) return;
            try {
                releaseVendorClaim(binding);
            } catch (Throwable error) {
                binding.detachPending = false;
                try { MainHook.log(TAG + " PassBlur authority release failed; retained: " + error); }
                catch (Throwable ignored) {}
                return;
            }
            binding.bound = false;
            binding.updatesEnabled = false;
            binding.detachPending = false;
            callbacks = new ArrayList<>(binding.detachCallbacks);
            binding.detachCallbacks.clear();
        }
        try { MainHook.log(TAG + " PassBlur compositor detach committed root=" + binding.rootName); }
        catch (Throwable ignored) {}
        PassBlurDetachCallbacks.dispatch(callbacks, error ->
                MainHook.log(TAG + " PassBlur detach callback failed: " + error));
    }

    static int surfaceLayerId(SurfaceControl surface) {
        if (surface == null) return -1;
        try {
            Method method = SurfaceControl.class.getDeclaredMethod("getLayerId");
            method.setAccessible(true);
            Object value = method.invoke(surface);
            return value instanceof Number ? ((Number) value).intValue() : -1;
        } catch (Throwable ignored) {
            return -1;
        }
    }

    static int readSurfaceSequenceId(Object viewRoot) {
        if (viewRoot == null) return -1;
        Class<?> type = viewRoot.getClass();
        while (type != null) {
            try {
                Method method = type.getDeclaredMethod("getSurfaceSequenceId");
                method.setAccessible(true);
                Object value = method.invoke(viewRoot);
                if (value instanceof Number) return ((Number) value).intValue();
            } catch (NoSuchMethodException ignored) {
                type = type.getSuperclass();
                continue;
            } catch (Throwable ignored) {
                break;
            }
        }
        type = viewRoot.getClass();
        while (type != null) {
            try {
                java.lang.reflect.Field field = type.getDeclaredField("mSurfaceSequenceId");
                field.setAccessible(true);
                Object value = field.get(viewRoot);
                return value instanceof Number ? ((Number) value).intValue() : -1;
            } catch (NoSuchFieldException ignored) {
                type = type.getSuperclass();
            } catch (Throwable ignored) {
                return -1;
            }
        }
        return -1;
    }

    static String surfaceName(SurfaceControl surface) {
        if (surface == null) return "";
        try {
            Method getName = SurfaceControl.class.getDeclaredMethod("getName");
            getName.setAccessible(true);
            Object value = getName.invoke(surface);
            if (value instanceof String) return (String) value;
        } catch (Throwable ignored) {}
        return surface.toString();
    }
}
