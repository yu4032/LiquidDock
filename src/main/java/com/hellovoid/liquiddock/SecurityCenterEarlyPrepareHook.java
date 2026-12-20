package com.hellovoid.liquiddock;

import android.view.View;
import android.view.ViewTreeObserver;

import java.lang.ref.WeakReference;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.Map;
import java.util.WeakHashMap;

/** Defers Security Center material binding until the configured panel views are actually ready. */
final class SecurityCenterEarlyPrepareHook {
    private static final Object LOCK = new Object();
    private static final Map<View, PendingPrepare> PENDING = new WeakHashMap<>();
    private static final int ASSISTANT_GAME = 1;
    private static final int ASSISTANT_VIDEO = 3;
    private static final int ASSISTANT_GLOBAL_DOCK = 4;

    private SecurityCenterEarlyPrepareHook() {}

    static void install(
            Api102HookDomain domain,
            SecurityCenterSemanticContractResolver.ResolvedContract contract,
            int videoMainContentResId) {
        if (contract == null || videoMainContentResId == 0) {
            throw new IllegalArgumentException("missing Security Center prepare contract");
        }
        Method configure = contract.configure();
        domain.hook(configure, chain -> {
            Object result = chain.proceed(chain.getArgs().toArray(new Object[0]));
            if (!SecurityCenterGlassHook.isCommitted(contract)) return result;
            Object turboObject = chain.getThisObject();
            Object typeArg = chain.getArgs().size() > 4 ? chain.getArgs().get(4) : null;
            if (!(turboObject instanceof View) || typeArg == null) return result;
            try {
                int type = assistantType(typeArg, contract);
                if (type == 0) {
                    PendingPrepare old;
                    synchronized (LOCK) { old = PENDING.remove((View) turboObject); }
                    if (old != null) old.dispose();
                    return result;
                }
                armPendingPrepare(
                        (View) turboObject, type, contract, videoMainContentResId);
            } catch (Throwable error) {
                log("deferred prepare setup failed closed", error);
            }
            return result;
        });
    }

    private static void armPendingPrepare(
            View turbo,
            int type,
            SecurityCenterSemanticContractResolver.ResolvedContract contract,
            int videoMainContentResId) {
        PendingPrepare next = new PendingPrepare(turbo, type, contract, videoMainContentResId);
        PendingPrepare previous;
        synchronized (LOCK) {
            previous = PENDING.put(turbo, next);
        }
        if (previous != null) previous.dispose();
        turbo.addOnAttachStateChangeListener(next);
        next.refresh();
    }

    /** Called on the UI thread after the effective preferences change. */
    static void refreshPending() {
        final ArrayList<PendingPrepare> candidates;
        synchronized (LOCK) { candidates = new ArrayList<>(PENDING.values()); }
        for (PendingPrepare candidate : candidates) {
            // The runtime may have released the coordinator's current carriers while this
            // tree stayed attached (e.g. extra-panels off). Rebind from the live getters.
            candidate.markBound(null, null, null);
            candidate.refresh();
        }
    }

    private static boolean tryBindWhenReady(PendingPrepare pending) {
        View turbo = pending.turboRef.get();
        if (turbo == null || !SecurityCenterGlassRuntimeState.isEnabled()
                || !turbo.isAttachedToWindow()) return false;
        if (pending.type != ASSISTANT_GLOBAL_DOCK
                && !SecurityCenterGlassRuntimeState.isExtraPanelsEnabled()) {
            return false;
        }
        try {
            Object dockObject = invoke(pending.contract.dockGetter(), turbo);
            if (!(dockObject instanceof View)) return false;
            View dock = (View) dockObject;
            if (!isLiveCarrier(turbo, dock)) return false;

            View abstractDock = null;
            if (pending.type == ASSISTANT_GLOBAL_DOCK) {
                Object abstractObject = invoke(pending.contract.abstractDockGetter(), turbo);
                if (!(abstractObject instanceof View)) return false;
                abstractDock = (View) abstractObject;
                if (!isLiveCarrier(turbo, abstractDock)) return false;
            }

            View boxMaterial = resolveBoxMaterial(
                    turbo,
                    pending.type,
                    pending.contract,
                    pending.videoMainContentResId);
            if ((pending.type == ASSISTANT_GAME || pending.type == ASSISTANT_VIDEO)
                    && !isLiveCarrier(turbo, boxMaterial)) {
                return false;
            }
            if (pending.shouldRebind(dock, abstractDock, boxMaterial)) {
                SecurityCenterGlassRuntimeState.bindAssistant(
                        turbo, dock, abstractDock, boxMaterial, pending.type);
                pending.markBound(dock, abstractDock, boxMaterial);
                log("deferred prepare bound type=" + pending.type
                        + " turbo@" + identity(turbo)
                        + " dock@" + identity(dock)
                        + " abstract@" + identity(abstractDock)
                        + " box@" + identity(boxMaterial), null);
            }
            return true;
        } catch (Throwable error) {
            log("deferred prepare not ready", error);
            return false;
        }
    }

    /**
     * A vendor configure call can run before its replacement children are built. Getters may then
     * temporarily expose objects from the detached previous subtree. Only attached descendants of
     * the current TurboLayout are authoritative material carriers.
     */
    private static boolean isLiveCarrier(View turbo, View carrier) {
        return turbo != null
                && carrier != null
                && turbo.isAttachedToWindow()
                && carrier.isAttachedToWindow()
                && carrier.getRootView() == turbo.getRootView()
                && SecurityCenterCarrierLineage.belongsTo(
                        turbo,
                        carrier,
                        node -> node instanceof View ? ((View) node).getParent() : null);
    }

    private static String identity(View view) {
        return view == null ? "none" : Integer.toHexString(System.identityHashCode(view));
    }

    private static int assistantType(
            Object typeArg, SecurityCenterSemanticContractResolver.ResolvedContract contract) {
        Object value = invoke(contract.assistantTypeDiscriminator(), typeArg);
        if (!(value instanceof Number)) return 0;
        int type = ((Number) value).intValue();
        return type == ASSISTANT_GAME || type == ASSISTANT_VIDEO || type == ASSISTANT_GLOBAL_DOCK
                ? type : 0;
    }

    private static View resolveBoxMaterial(
            View turbo,
            int type,
            SecurityCenterSemanticContractResolver.ResolvedContract contract,
            int videoMainContentResId) {
        if (type == ASSISTANT_GLOBAL_DOCK) return null;
        Object boxObject = invoke(contract.boxGetter(), turbo);
        if (!(boxObject instanceof View)) return null;
        View box = (View) boxObject;
        if (type == ASSISTANT_GAME) {
            if (!contract.gameBoxClass().isInstance(box)) return null;
            Object material = invoke(contract.gameMaterialGetter(), box);
            return material instanceof View && contract.gameMaterialClass().isInstance(material)
                    ? (View) material : null;
        }
        View material = box.findViewById(videoMainContentResId);
        return material != null && material.getId() == videoMainContentResId ? material : null;
    }

    private static Object invoke(Method method, Object target, Object... args) {
        try {
            method.setAccessible(true);
            return method.invoke(target, args);
        } catch (InvocationTargetException error) {
            Throwable cause = error.getCause();
            if (cause instanceof RuntimeException) throw (RuntimeException) cause;
            if (cause instanceof Error) throw (Error) cause;
            throw new IllegalStateException("Security Center deferred prepare invocation failed", cause);
        } catch (Throwable error) {
            throw new IllegalStateException("Security Center deferred prepare invocation failed", error);
        }
    }

    private static void log(String message, Throwable error) {
        try {
            if (error != null) {
                Api101Bridge.log("[DC][SecurityCenterGlass] " + message + ": " + error);
            } else {
                Api101Bridge.log("[DC][SecurityCenterGlass] " + message);
            }
        } catch (Throwable ignored) {}
    }

    private static final class PendingPrepare
            implements ViewTreeObserver.OnPreDrawListener,
                    View.OnAttachStateChangeListener,
                    View.OnLayoutChangeListener {
        final WeakReference<View> turboRef;
        final int type;
        final SecurityCenterSemanticContractResolver.ResolvedContract contract;
        final int videoMainContentResId;
        private ViewTreeObserver observedTree;
        private WeakReference<View> boundDockRef = new WeakReference<>(null);
        private WeakReference<View> boundAbstractDockRef = new WeakReference<>(null);
        private WeakReference<View> boundBoxRef = new WeakReference<>(null);
        private boolean layoutWatchRegistered;
        private boolean disposed;

        PendingPrepare(
                View turbo,
                int type,
                SecurityCenterSemanticContractResolver.ResolvedContract contract,
                int videoMainContentResId) {
            this.turboRef = new WeakReference<>(turbo);
            this.type = type;
            this.contract = contract;
            this.videoMainContentResId = videoMainContentResId;
        }

        void refresh() {
            View turbo = turboRef.get();
            if (turbo == null || disposed) {
                dispose();
                return;
            }
            if (!eligible()) {
                disarmPreDraw();
                if (layoutWatchRegistered) {
                    turbo.removeOnLayoutChangeListener(this);
                    layoutWatchRegistered = false;
                }
                markBound(null, null, null);
                return;
            }
            if (tryBindWhenReady(this)) {
                onBound(turbo);
                return;
            }
            armPreDrawIfAttached(turbo);
        }

        @Override
        public boolean onPreDraw() {
            if (disposed) return true;
            if (!eligible()) {
                refresh();
                return true;
            }
            View turbo = turboRef.get();
            if (turbo == null) {
                dispose();
                return true;
            }
            if (tryBindWhenReady(this)) {
                onBound(turbo);
            } else {
                armPreDrawIfAttached(turbo);
            }
            return true;
        }

        @Override
        public void onLayoutChange(
                View v, int left, int top, int right, int bottom,
                int oldLeft, int oldTop, int oldRight, int oldBottom) {
            if (disposed) return;
            View turbo = turboRef.get();
            if (turbo == null) {
                dispose();
                return;
            }
            tryBindWhenReady(this);
        }

        @Override
        public void onViewAttachedToWindow(View view) {
            if (disposed || view != turboRef.get()) return;
            refresh();
        }

        @Override
        public void onViewDetachedFromWindow(View view) {
            if (view == turboRef.get()) dispose();
        }

        private void onBound(View turbo) {
            if (!keepsWatchingCarrierIdentity()) {
                disarmPreDraw();
                return;
            }
            // Stop per-frame OnPreDraw polling once Video Toolbox is bound; switch to layout-only
            // observation so adapter view rebuilds rebind on demand with zero idle-frame overhead.
            disarmPreDraw();
            if (!layoutWatchRegistered && turbo != null) {
                turbo.addOnLayoutChangeListener(this);
                layoutWatchRegistered = true;
            }
        }

        private void disarmPreDraw() {
            ViewTreeObserver tree = observedTree;
            observedTree = null;
            if (tree != null && tree.isAlive()) {
                tree.removeOnPreDrawListener(this);
            }
        }

        private boolean eligible() {
            return SecurityCenterGlassHook.isCommitted(contract)
                    && SecurityCenterGlassRuntimeState.isEnabled()
                    && (type == ASSISTANT_GLOBAL_DOCK || SecurityCenterGlassRuntimeState.isExtraPanelsEnabled());
        }

        private boolean keepsWatchingCarrierIdentity() {
            // Video Toolbox can rebuild its adapter-created View tree while TurboLayout/root may
            // be reused. A one-shot bind leaves LiquidDock attached to a stale main_content View.
            return type == ASSISTANT_VIDEO;
        }

        boolean shouldRebind(View dock, View abstractDock, View box) {
            return boundDockRef.get() != dock
                    || boundAbstractDockRef.get() != abstractDock
                    || boundBoxRef.get() != box;
        }

        void markBound(View dock, View abstractDock, View box) {
            boundDockRef = new WeakReference<>(dock);
            boundAbstractDockRef = new WeakReference<>(abstractDock);
            boundBoxRef = new WeakReference<>(box);
        }

        private void armPreDrawIfAttached(View turbo) {
            if (disposed || !turbo.isAttachedToWindow()) return;
            ViewTreeObserver nextTree = turbo.getViewTreeObserver();
            if (nextTree == null || !nextTree.isAlive() || nextTree == observedTree) return;
            ViewTreeObserver previousTree = observedTree;
            observedTree = nextTree;
            if (previousTree != null && previousTree.isAlive()) {
                previousTree.removeOnPreDrawListener(this);
            }
            nextTree.addOnPreDrawListener(this);
        }

        void dispose() {
            if (disposed) return;
            disposed = true;
            View turbo = turboRef.get();
            if (turbo != null) {
                turbo.removeOnAttachStateChangeListener(this);
                if (layoutWatchRegistered) {
                    turbo.removeOnLayoutChangeListener(this);
                    layoutWatchRegistered = false;
                }
            }
            disarmPreDraw();
            synchronized (LOCK) {
                if (turbo != null && PENDING.get(turbo) == this) PENDING.remove(turbo);
            }
        }
    }
}
