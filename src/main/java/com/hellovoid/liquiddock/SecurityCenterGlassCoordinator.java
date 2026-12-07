package com.hellovoid.liquiddock;

import android.graphics.Outline;
import android.graphics.Rect;
import android.os.Handler;
import android.os.Looper;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewOutlineProvider;
import android.view.ViewTreeObserver;

import java.lang.ref.WeakReference;

/** Coordinates one root-wide Security Center session from live vendor material carriers. */
final class SecurityCenterGlassCoordinator
        implements SecurityCenterGlassRuntimeState.Owner, SecurityCenterGlassSession.Listener {
    static final class BindDecision {
        final boolean createSession;
        final boolean reuseSession;
        final Object sessionToShutdown;

        BindDecision(boolean createSession, boolean reuseSession, Object sessionToShutdown) {
            this.createSession = createSession;
            this.reuseSession = reuseSession;
            this.sessionToShutdown = sessionToShutdown;
        }
    }

    static final class ReleaseDecision {
        final Object sessionToShutdown;

        ReleaseDecision(Object sessionToShutdown) {
            this.sessionToShutdown = sessionToShutdown;
        }
    }

    /** Root identity owns the capture session; material identity is tracked independently. */
    static final class Policy {
        private Object currentRoot;
        private Object currentSession;

        synchronized BindDecision bindRoot(Object root) {
            if (root == null) return new BindDecision(false, false, null);
            if (root == currentRoot) {
                return currentSession != null
                        ? new BindDecision(false, true, null)
                        : new BindDecision(true, false, null);
            }
            Object old = currentSession;
            currentRoot = root;
            currentSession = null;
            return new BindDecision(true, false, old);
        }

        synchronized boolean onSessionCreated(Object root, Object session) {
            if (root == null || session == null || root != currentRoot || currentSession != null) {
                return false;
            }
            currentSession = session;
            return true;
        }

        synchronized boolean acceptsCallback(
                Object root,
                Object session,
                long renderedGeneration,
                long currentGeneration,
                boolean runtimeEnabled) {
            return runtimeEnabled
                    && root != null
                    && session != null
                    && root == currentRoot
                    && session == currentSession
                    && renderedGeneration >= 0L
                    && renderedGeneration == currentGeneration;
        }

        synchronized boolean acceptsOutputReady(
                Object root,
                Object session,
                Object sink,
                Object dockSink,
                Object previewSink,
                Object boxSink,
                Object appsSink,
                boolean runtimeEnabled) {
            return runtimeEnabled
                    && root != null
                    && session != null
                    && sink != null
                    && root == currentRoot
                    && session == currentSession
                    && (sink == dockSink || sink == previewSink
                            || sink == boxSink || sink == appsSink);
        }

        synchronized ReleaseDecision releaseAll() {
            Object old = currentSession;
            currentRoot = null;
            currentSession = null;
            return new ReleaseDecision(old);
        }

        synchronized Object currentRoot() { return currentRoot; }
        synchronized Object currentSession() { return currentSession; }
    }

    private static final String TAG = "[DC][SecurityCenterGlass]";
    private static final int ASSISTANT_GAME = 1;
    private static final int ASSISTANT_VIDEO = 3;
    private static final int ASSISTANT_GLOBAL_DOCK = 4;

    private final Policy policy = new Policy();
    private final SecurityCenterMaterialEpochState materialEpoch =
            new SecurityCenterMaterialEpochState();
    private final SecurityCenterMaterialOwnershipState ownership =
            new SecurityCenterMaterialOwnershipState();
    private final Handler mainHandler = new Handler(Looper.getMainLooper());
    private volatile LiquidDockConfig.Glass glassConfig;
    private volatile ThirdPartyGlassAppearance sidebarAppearance;
    private final SecurityCenterVendorMaterialBridge vendorMaterialBridge;
    private final int allAppsCornerRadiusResId;
    private final int gameToolboxCornerRadiusResId;

    private WeakReference<View> turboRef = new WeakReference<>(null);
    private WeakReference<View> dockRef = new WeakReference<>(null);
    private WeakReference<View> abstractDockRef = new WeakReference<>(null);
    private WeakReference<View> boxRef = new WeakReference<>(null);
    private WeakReference<View> appsRef = new WeakReference<>(null);
    private WeakReference<View> rootRef = new WeakReference<>(null);
    private WeakReference<View> customOwnerTurboRef = new WeakReference<>(null);
    private int assistantType = ASSISTANT_GLOBAL_DOCK;
    private SecurityCenterGlassFrameGeometry currentFrame;
    private SecurityCenterGlassSession session;
    private SecurityCenterGlassSinkView dockSink;
    private SecurityCenterGlassSinkView previewSink;
    private SecurityCenterGlassSinkView boxSink;
    private SecurityCenterGlassSinkView appsSink;
    private long generation;
    private long renderedGeneration = -1L;
    private long requestedGeneration = -1L;
    private boolean handoffPending;
    private boolean appsLive;
    private ViewTreeObserver rootObserver;
    private ViewTreeObserver.OnPreDrawListener preDrawListener;
    private View attachObservedTurbo;
    private View attachedRoot;

    private final View.OnAttachStateChangeListener turboAttachListener =
            new View.OnAttachStateChangeListener() {
                @Override public void onViewAttachedToWindow(View v) {
                    if (v == turboRef.get()) bindAttachedRoot(v);
                }

                @Override public void onViewDetachedFromWindow(View v) {
                    mainHandler.post(() -> {
                        if (v == turboRef.get() && !v.isAttachedToWindow()) {
                            releasePanel(v, "panel detached fallback");
                        }
                    });
                }
            };

    private final View.OnAttachStateChangeListener rootAttachListener =
            new View.OnAttachStateChangeListener() {
                @Override public void onViewAttachedToWindow(View v) {}

                @Override public void onViewDetachedFromWindow(View v) {
                    mainHandler.post(() -> {
                        if (policy.currentRoot() == v && rootRef.get() == v
                                && !v.isAttachedToWindow()) {
                            releaseForRootDetach();
                        }
                    });
                }
            };

    SecurityCenterGlassCoordinator(LiquidDockConfig.Glass glassConfig) {
        this(glassConfig, null, 0, 0);
    }

    SecurityCenterGlassCoordinator(
            LiquidDockConfig.Glass glassConfig,
            SecurityCenterVendorMaterialBridge vendorMaterialBridge) {
        this(glassConfig, vendorMaterialBridge, 0, 0);
    }

    SecurityCenterGlassCoordinator(
            LiquidDockConfig.Glass glassConfig,
            SecurityCenterVendorMaterialBridge vendorMaterialBridge,
            int allAppsCornerRadiusResId) {
        this(glassConfig, vendorMaterialBridge, allAppsCornerRadiusResId, 0);
    }

    SecurityCenterGlassCoordinator(
            LiquidDockConfig.Glass glassConfig,
            SecurityCenterVendorMaterialBridge vendorMaterialBridge,
            int allAppsCornerRadiusResId,
            int gameToolboxCornerRadiusResId) {
        this(glassConfig, null, vendorMaterialBridge,
                allAppsCornerRadiusResId, gameToolboxCornerRadiusResId);
    }

    SecurityCenterGlassCoordinator(
            LiquidDockConfig.Glass glassConfig, ThirdPartyGlassAppearance appearance,
            SecurityCenterVendorMaterialBridge vendorMaterialBridge,
            int allAppsCornerRadiusResId,
            int gameToolboxCornerRadiusResId) {
        this.glassConfig = glassConfig;
        this.sidebarAppearance = appearance;
        this.vendorMaterialBridge = vendorMaterialBridge;
        this.allAppsCornerRadiusResId = allAppsCornerRadiusResId;
        this.gameToolboxCornerRadiusResId = gameToolboxCornerRadiusResId;
        SecurityCenterGlassRuntimeState.setOwner(this);
    }

    /** Keep existing source, sinks and ownership, updating only shader parameters. */
    void applyLiveGlassConfig(LiquidDockConfig.Glass config) {
        applyLiveGlassConfig(config, null);
    }

    void applyLiveGlassConfig(
            LiquidDockConfig.Glass config, ThirdPartyGlassAppearance appearance) {
        if (config == null) return;
        glassConfig = config;
        sidebarAppearance = appearance;
        if (appearance != null && !appearance.enabled) {
            if (Looper.myLooper() == Looper.getMainLooper()) {
                releaseAll();
            } else {
                mainHandler.post(() -> {
                    ThirdPartyGlassAppearance current = sidebarAppearance;
                    if (current != null && !current.enabled) releaseAll();
                });
            }
            return;
        }
        SecurityCenterGlassSession live = session;
        if (live != null && !live.isShutdown()) {
            live.applyLiveGlassConfig(config, appearance);
        }
    }

    void bindGlobalDock(View turboLayout, View dockLayout) {
        bindAssistant(turboLayout, dockLayout, null, null, ASSISTANT_GLOBAL_DOCK);
    }

    /**
     * The vendor may reuse TurboLayout/root while rebuilding its material children. Root identity
     * therefore owns the capture session, while carrier identity owns material epochs and sinks.
     */
    void bindAssistant(
            View turboLayout,
            View dockLayout,
            View abstractDockLayout,
            View boxLayout,
            int type) {
        if (turboLayout == null || dockLayout == null || !supportedAssistant(type)) return;
        if (!SecurityCenterMaterialModePolicy.prepareBind(turboLayout)) return;

        View previousTurbo = turboRef.get();
        if (previousTurbo != null && previousTurbo != turboLayout) {
            releasePanel(previousTurbo, "TurboLayout replaced");
        }

        View effectiveBox = SecurityCenterGlassRuntimeState.isExtraPanelsEnabled() ? boxLayout : null;
        boolean materialChanged = materialEpoch.bindAssistant(
                turboLayout, dockLayout, effectiveBox, type);
        turboRef = new WeakReference<>(turboLayout);
        dockRef = new WeakReference<>(dockLayout);
        abstractDockRef = new WeakReference<>(
                type == ASSISTANT_GLOBAL_DOCK ? abstractDockLayout : null);
        boxRef = new WeakReference<>(effectiveBox);
        appsRef = new WeakReference<>(null);
        assistantType = type;
        appsLive = false;
        observeTurboAttach(turboLayout);

        if (!SecurityCenterGlassRuntimeState.isEnabled()) {
            releaseAll();
            return;
        }

        if (materialChanged) {
            advancePresentationGeneration("assistant material epoch");
        }
        if (turboLayout.isAttachedToWindow()) bindAttachedRoot(turboLayout);
        log("assistant bound type=" + type
                + " materialEpoch=" + materialEpoch.generation()
                + " generation=" + generation
                + " turbo@" + identity(turboLayout)
                + " dock@" + identity(dockLayout)
                + " box@" + identity(boxLayout), null);
    }

    void updateAllAppsLayout(View turboLayout, View appsLayout) {
        if (!SecurityCenterGlassRuntimeState.isExtraPanelsEnabled()) return;
        if (!isCurrentTurbo(turboLayout) || appsLayout == null || !appsLayout.isAttachedToWindow()) {
            return;
        }
        appsRef = new WeakReference<>(appsLayout);
        boolean materialChanged = materialEpoch.attachAllApps(turboLayout, appsLayout);
        appsLive = true;
        if (materialChanged) {
            advancePresentationGeneration("All Apps attached");
        }
        reconcileSinks();
        syncSinksFromMaterials();
        refreshCurrentFrame(true);
        log("All Apps carrier attached materialEpoch=" + materialEpoch.generation()
                + " generation=" + generation
                + " apps@" + identity(appsLayout), null);
    }

    // Compatibility surface for semantic motion hooks. Real carrier attach/remove is authoritative.
    long onAllAppsToggleStarted(View turboLayout) {
        return isCurrentTurbo(turboLayout) ? generation : -1L;
    }

    void onAllAppsToggleTargetResolved(
            View turboLayout, boolean allAppsPresent, long transitionGeneration) {
        if (isCurrentTurbo(turboLayout)) refreshCurrentFrame(true);
    }

    void refreshTransitionFrame(View turboLayout) {
        if (isCurrentTurbo(turboLayout)) refreshCurrentFrame(true);
    }

    void onAllAppsToggleSettled(
            View turboLayout, boolean allAppsPresent, long transitionGeneration) {
        if (isCurrentTurbo(turboLayout)) refreshCurrentFrame(true);
    }

    void fadePanelOnVendorExit(View turboLayout) {
        if (!isCurrentTurbo(turboLayout)) return;
        if (dockSink != null) dockSink.startExitFade();
        if (previewSink != null) previewSink.startExitFade();
        if (boxSink != null) boxSink.startExitFade();
        if (appsSink != null) appsSink.startExitFade();
    }

    void cancelPanelExitFade() {
        if (dockSink != null) dockSink.cancelExitFade(true);
        if (previewSink != null) previewSink.cancelExitFade(true);
        if (boxSink != null) boxSink.cancelExitFade(true);
        if (appsSink != null) appsSink.cancelExitFade(true);
    }

    void fadeAllAppsOnExit(View turboLayout) {
        if (!isCurrentTurbo(turboLayout)) return;
        if (appsSink != null) appsSink.startExitFade();
    }

    void onVendorPanelClosing(View turboLayout) {
        if (!isCurrentTurbo(turboLayout)) return;
        ownership.onVendorClosing();
        handoffPending = false;
    }

    void onVendorPanelTerminal(View turboLayout) {
        if (isCurrentTurbo(turboLayout)) releasePanel(turboLayout, "vendor terminal cleanup");
    }

    /** Native handle show path: refresh existing sinks without replacing root ownership. */
    void onExternalVendorShow() {
        if (!SecurityCenterGlassRuntimeState.isEnabled()) return;
        cancelPanelExitFade();
        SecurityCenterGlassSession live = session;
        if (live != null && !live.isShutdown()) {
            live.invalidateCachedSourceOnShow();
            live.applyDeferredQualityOnShow();
        }
        // refreshCurrentFrame already reconciles sinks and synchronizes their transforms.
        refreshCurrentFrame(true);
    }

    // AIDL show/hide is not a material lifetime boundary. Carrier/root lifecycle owns teardown.
    void onSidebarShowRequested() {
        // This vendor callback can originate on Binder. Do not mutate the root or
        // its consumer policy until the Security Center UI looper owns the turn.
        SecurityCenterGlassSession expectedSession = session;
        mainHandler.post(() -> {
            if (expectedSession == null || expectedSession != session
                    || expectedSession.isShutdown()) return;
            cancelPanelExitFade();
            expectedSession.invalidateCachedSourceOnShow();
            expectedSession.applyDeferredQualityOnShow();
        });
    }
    void onSidebarHideRequested(boolean animated) {}

    @Override
    public void releaseAll() {
        SecurityCenterVendorMaterialBridge.releaseClaim();
        View turbo = turboRef.get();
        if (turbo != null) {
            releasePanel(turbo, "runtime release");
            return;
        }
        ReleaseDecision release = policy.releaseAll();
        hideAndRestoreVendor();
        cleanupViewObservers(true);
        SecurityCenterGlassSession old = release.sessionToShutdown instanceof SecurityCenterGlassSession
                ? (SecurityCenterGlassSession) release.sessionToShutdown : session;
        session = null;
        if (old != null) old.shutdown();
        clearFrameState();
    }

    /** Source rollover invalidates presentation freshness without inventing a material epoch. */
    boolean onSourceAuthorityChanged(Object previousAuthority, Object currentAuthority) {
        if (!SecurityCenterGlassRuntimeState.isEnabled()
                || previousAuthority == null || currentAuthority == null
                || previousAuthority.equals(currentAuthority)
                || turboRef.get() == null || session == null || session.isShutdown()) return false;
        if (!hideAndRestoreVendor()) {
            log("source authority rollover deferred; vendor material restore incomplete", null);
            return false;
        }
        advancePresentationGeneration("source authority");
        prepareCustomOwnershipForPresentation();
        boolean accepted = session.requestSourceRebind("security-center-source-authority");
        refreshCurrentFrame(true);
        log("source authority rollover generation=" + generation
                + " previous=" + previousAuthority + " current=" + currentAuthority
                + " rebindAccepted=" + accepted, null);
        return true;
    }

    @Override
    public void onOutputReady(
            SecurityCenterGlassSession callbackSession, SecurityCenterGlassSinkView sink) {
        View root = rootRef.get();
        if (!policy.acceptsOutputReady(
                root, callbackSession, sink, dockSink, previewSink, boxSink, appsSink,
                SecurityCenterGlassRuntimeState.isEnabled())) return;
        if (callbackSession != session || callbackSession.isShutdown()
                || sink.isDisposed() || !sink.isPresentationReady()
                || root == null || !root.isAttachedToWindow()) return;

        // The logical scene may never have been captured while this TextureView had no EGL output.
        // Force the current generation to be offered again now that the physical sink is renderable.
        requestedGeneration = -1L;
        refreshCurrentFrame(true);
        log("output ready; recaptured current scene generation=" + generation
                + " role=" + sink.materialRole(), null);
    }

    @Override
    public void onMaterialTransformMutated(
            SecurityCenterGlassSession callbackSession, SecurityCenterGlassSinkView sink) {
        View root = rootRef.get();
        if (!policy.acceptsOutputReady(
                root, callbackSession, sink, dockSink, previewSink, boxSink, appsSink,
                SecurityCenterGlassRuntimeState.isEnabled())) return;
        if (callbackSession != session || callbackSession.isShutdown()
                || root == null || !root.isAttachedToWindow()) return;
        // This callback runs in the same View setter call stack that Folme uses. The first
        // Dock contraction after a stable expanded frame is the real exit-animation start edge.
        // Fade every custom sink there; do not wait for terminal cleanup callbacks.
        if (sink == dockSink && sink.consumeExitContractionStart()) {
            View turbo = turboRef.get();
            if (turbo != null) fadePanelOnVendorExit(turbo);
        }

        // Re-sample the carrier geometry immediately instead of waiting for root pre-draw, which
        // otherwise makes root-space glass visibly trail the native Sidebar.
        refreshCurrentFrame(true);
    }

    @Override
    public void onWindowVisibilityRestored(
            SecurityCenterGlassSession callbackSession, SecurityCenterGlassSinkView sink) {
        View root = rootRef.get();
        if (!SecurityCenterGlassRuntimeState.isEnabled()
                || callbackSession == null || callbackSession != session
                || callbackSession.isShutdown() || sink == null || sink != dockSink
                || root == null || !root.isAttachedToWindow()
                || policy.currentRoot() != root
                || policy.currentSession() != callbackSession) return;

        advancePresentationGeneration("window visibility restored");
        hideAndRestoreVendor();
        prepareCustomOwnershipForPresentation();
        boolean recoveryAccepted = callbackSession.recoverSourceAfterWindowVisibilityRestored();
        refreshCurrentFrame(true);
        log("window visibility restored; refreshing source generation=" + generation
                + " recoveryAccepted=" + recoveryAccepted, null);
    }

    @Override
    public void onFrameRendered(SecurityCenterGlassSession callbackSession, long rendered) {
        View root = rootRef.get();
        if (!policy.acceptsCallback(
                root, callbackSession, rendered, generation,
                SecurityCenterGlassRuntimeState.isEnabled())) return;
        if (callbackSession != session || callbackSession.isShutdown()
                || root == null || !root.isAttachedToWindow()) return;

        SecurityCenterMaterialOwnershipState.Owner owner = ownership.owner();
        if (owner == SecurityCenterMaterialOwnershipState.Owner.VENDOR) return;
        if (owner == SecurityCenterMaterialOwnershipState.Owner.CUSTOM_CLOSING
                && !ownership.hasSuppressedVendor()) {
            hideCustomOnly();
            return;
        }

        setAuthorizedSinksForFrame(currentFrame);
        if (owner == SecurityCenterMaterialOwnershipState.Owner.CUSTOM_PREPARING || handoffPending) {
            if (!completePresentationHandoff(rendered, "material")) return;
        }
        renderedGeneration = rendered;
        log("current-generation frame presented generation=" + rendered
                + " materialEpoch=" + materialEpoch.generation()
                + " owner=" + ownership.owner()
                + " nodes=" + (currentFrame != null ? currentFrame.nodeCount() : 0), null);
    }

    @Override
    public void onTerminalFailure(
            SecurityCenterGlassSession callbackSession, long failedGeneration, Throwable error) {
        View root = rootRef.get();
        if (!policy.acceptsCallback(
                root, callbackSession, failedGeneration, generation,
                SecurityCenterGlassRuntimeState.isEnabled())) return;
        if (callbackSession != session || callbackSession.isShutdown()
                || root == null || !root.isAttachedToWindow()) return;
        View turbo = turboRef.get();
        if (turbo != null) releasePanel(turbo, "terminal failure");
        else releaseAll();
        log("failed closed generation=" + failedGeneration, error);
    }

    private void bindAttachedRoot(View turboLayout) {
        if (!SecurityCenterGlassRuntimeState.isEnabled() || !isCurrentTurbo(turboLayout)
                || !turboLayout.isAttachedToWindow()
                || !(turboLayout.getParent() instanceof ViewGroup)) return;
        View root = turboLayout.getRootView();
        if (root == null || !root.isAttachedToWindow()) return;

        BindDecision bind = policy.bindRoot(root);
        if (bind.reuseSession) {
            rootRef = new WeakReference<>(root);
            attachRootListener(root);
            reconcileSinks();
            installRootObserver(root);
            if (ownership.owner() == SecurityCenterMaterialOwnershipState.Owner.VENDOR) {
                prepareCustomOwnershipForPresentation();
            } else if (ownership.owner() != SecurityCenterMaterialOwnershipState.Owner.CUSTOM_CLOSING) {
                handoffPending = true;
            }
            refreshCurrentFrame(true);
            return;
        }
        if (!bind.createSession) return;

        SecurityCenterGlassSession old = bind.sessionToShutdown instanceof SecurityCenterGlassSession
                ? (SecurityCenterGlassSession) bind.sessionToShutdown : session;
        hideAndRestoreVendor();
        disposeSinks();
        if (old != null) old.shutdown();
        cleanupRootObserverOnly();

        session = new SecurityCenterGlassSession(
                root, glassConfig, sidebarAppearance, this);
        if (!policy.onSessionCreated(root, session)) {
            session.shutdown();
            session = null;
            return;
        }
        rootRef = new WeakReference<>(root);
        attachRootListener(root);
        reconcileSinks();
        installRootObserver(root);
        prepareCustomOwnershipForPresentation();
        refreshCurrentFrame(true);
    }

    private void advancePresentationGeneration(String reason) {
        generation++;
        currentFrame = null;
        renderedGeneration = -1L;
        requestedGeneration = -1L;
        if (ownership.owner() != SecurityCenterMaterialOwnershipState.Owner.VENDOR
                && ownership.owner() != SecurityCenterMaterialOwnershipState.Owner.CUSTOM_CLOSING) {
            handoffPending = true;
        }
        log("presentation generation advanced generation=" + generation
                + " materialEpoch=" + materialEpoch.generation()
                + " reason=" + reason, null);
    }

    private void reconcileSinks() {
        SecurityCenterGlassSession live = session;
        if (live == null || live.isShutdown()) return;
        dockSink = reconcileSink(
                dockSink, dockRef.get(), live,
                SecurityCenterSinkOutputPolicy.MaterialRole.DOCK);
        previewSink = reconcileSink(
                previewSink,
                assistantType == ASSISTANT_GLOBAL_DOCK ? abstractDockRef.get() : null,
                live,
                SecurityCenterSinkOutputPolicy.MaterialRole.DOCK_PREVIEW);
        boxSink = reconcileSink(
                boxSink, boxRef.get(), live,
                SecurityCenterSinkOutputPolicy.MaterialRole.TOOLBOX);
        appsSink = reconcileSink(
                appsSink, liveAppsView(), live,
                SecurityCenterSinkOutputPolicy.MaterialRole.ALL_APPS);
    }

    private SecurityCenterGlassSinkView reconcileSink(
            SecurityCenterGlassSinkView current,
            View material,
            SecurityCenterGlassSession live,
            SecurityCenterSinkOutputPolicy.MaterialRole role) {
        if (material == null || !material.isAttachedToWindow()) {
            if (current != null) current.dispose();
            return null;
        }
        if (current != null && current.ownsMaterial(material) && current.materialRole() == role) {
            current.syncFromMaterial();
            return current;
        }
        if (current != null) current.dispose();
        SecurityCenterGlassSinkView next =
                SecurityCenterGlassSinkView.attachBefore(material, live, role);
        if (next != null) {
            log("sink bound role=" + role
                    + " material=" + material.getClass().getSimpleName()
                    + "@" + identity(material), null);
        }
        return next;
    }

    private View liveAppsView() {
        View apps = appsRef.get();
        return apps != null && apps.isAttachedToWindow() ? apps : null;
    }

    private float resolveLiveCornerRadius(View target) {
        if (target == null || target.getWidth() <= 0 || target.getHeight() <= 0
                || !target.getClipToOutline()) return Float.NaN;
        ViewOutlineProvider provider = target.getOutlineProvider();
        if (provider == null) return Float.NaN;
        try {
            Outline outline = new Outline();
            provider.getOutline(target, outline);
            Rect bounds = new Rect();
            if (!outline.getRect(bounds)) return Float.NaN;
            float radius = outline.getRadius();
            if (!Float.isFinite(radius) || radius <= 0f
                    || bounds.left != 0 || bounds.top != 0
                    || bounds.right != target.getWidth() || bounds.bottom != target.getHeight()) {
                return Float.NaN;
            }
            return radius;
        } catch (Throwable error) {
            log("live material outline unavailable", error);
            return Float.NaN;
        }
    }

    private float resolveStaticCornerRadius(View target, int exactRadiusResId) {
        if (target == null || exactRadiusResId == 0) return Float.NaN;
        float radius = target.getResources().getDimension(exactRadiusResId);
        return Float.isFinite(radius) && radius > 0f ? radius : Float.NaN;
    }

    private boolean syncSinksFromMaterials() {
        boolean changed = false;
        if (dockSink != null) changed |= dockSink.syncFromMaterial();
        if (previewSink != null) changed |= previewSink.syncFromMaterial();
        if (boxSink != null) changed |= boxSink.syncFromMaterial();
        if (appsSink != null) changed |= appsSink.syncFromMaterial();
        return changed;
    }

    private void setAuthorizedSinksForFrame(SecurityCenterGlassFrameGeometry frame) {
        boolean hasFrame = frame != null;
        if (dockSink != null) dockSink.setAuthorizedVisible(hasFrame);
        if (previewSink != null) {
            previewSink.setAuthorizedVisible(
                    hasFrame && frame.previewGeometry() != null);
        }
        if (boxSink != null) {
            boxSink.setAuthorizedVisible(hasFrame && frame.boxGeometry() != null);
        }
        if (appsSink != null) {
            appsSink.setAuthorizedVisible(hasFrame && frame.appsGeometry() != null);
        }
    }

    private void prepareCustomOwnershipForPresentation() {
        if (ownership.owner() != SecurityCenterMaterialOwnershipState.Owner.VENDOR) return;
        View turbo = turboRef.get();
        View dock = dockRef.get();
        SecurityCenterVendorMaterialBridge bridge = vendorMaterialBridge;
        if (turbo == null || dock == null || bridge == null) {
            log("custom presentation preparation missing vendor fallback authority", null);
            return;
        }
        try {
            bridge.protectVendorFallback(
                    turbo, dock, abstractDockRef.get(), boxRef.get(), liveAppsView());
        } catch (Throwable error) {
            log("vendor fallback latch failed closed", error);
            return;
        }
        hideCustomOnly();
        ownership.onCustomPreparing();
        handoffPending = true;
        customOwnerTurboRef = new WeakReference<>(turbo);
        renderedGeneration = -1L;
        requestedGeneration = -1L;
        log("custom presentation preparing generation=" + generation
                + " materialEpoch=" + materialEpoch.generation(), null);
    }

    private boolean completePresentationHandoff(long rendered, String reason) {
        if (rendered != generation
                || ownership.owner() == SecurityCenterMaterialOwnershipState.Owner.CUSTOM_CLOSING) {
            handoffPending = false;
            return false;
        }
        View turbo = turboRef.get();
        View dock = dockRef.get();
        SecurityCenterVendorMaterialBridge bridge = vendorMaterialBridge;
        SecurityCenterGlassFrameGeometry frame = currentFrame;
        if (turbo == null || dock == null || bridge == null || frame == null) {
            hideCustomOnly();
            return false;
        }
        View box = frame.boxGeometry() != null ? boxRef.get() : null;
        View apps = frame.appsGeometry() != null ? liveAppsView() : null;
        boolean firstHandoff = !ownership.hasSuppressedVendor();
        renderedGeneration = rendered;
        try {
            if (firstHandoff) ownership.onCustomPresented();
            bridge.claimCustom(
                    turbo, dock, abstractDockRef.get(), box, apps);
            if (firstHandoff && session != null
                    && !session.requestSourceRebind("security-center-material-handoff")) {
                log("PassBlur source rebind deferred after material handoff", null);
            }
            customOwnerTurboRef = new WeakReference<>(turbo);
            handoffPending = false;
            log("current-generation presentation handed off generation=" + rendered
                    + " " + reason + " nodes=" + frame.nodeCount(), null);
            return true;
        } catch (Throwable error) {
            hideCustomOnly();
            try { bridge.restoreVendor(turbo); }
            catch (Throwable restoreError) { log("handoff rollback restore failed", restoreError); }
            ownership.releaseToVendor();
            renderedGeneration = -1L;
            customOwnerTurboRef = new WeakReference<>(null);
            handoffPending = false;
            releasePanel(turbo, "custom handoff failed");
            log("presentation handoff failed closed", error);
            return false;
        }
    }

    private void requestCurrentGeneration(SecurityCenterGlassFrameGeometry frame) {
        SecurityCenterGlassSession live = session;
        View root = rootRef.get();
        if (live == null || live.isShutdown() || root == null
                || policy.currentSession() != live || policy.currentRoot() != root
                || frame == null || dockSink == null || !dockSink.isPresentationReady()) return;

        int count = frame.nodeCount();
        SecurityCenterGlassSinkView[] sinks = new SecurityCenterGlassSinkView[count];
        int cursor = 0;
        sinks[cursor++] = dockSink;
        if (frame.previewGeometry() != null) {
            if (previewSink == null || !previewSink.isPresentationReady()) return;
            sinks[cursor++] = previewSink;
        }
        if (frame.boxGeometry() != null) {
            if (boxSink == null || !boxSink.isPresentationReady()) return;
            sinks[cursor++] = boxSink;
        }
        if (frame.appsGeometry() != null) {
            if (appsSink == null || !appsSink.isPresentationReady()) return;
            sinks[cursor++] = appsSink;
        }
        if (cursor != count) return;
        live.requestFresh(generation, frame, sinks);
        requestedGeneration = generation;
    }

    private void refreshCurrentFrame(boolean requestIfChanged) {
        if (!SecurityCenterGlassRuntimeState.isEnabled() || session == null || session.isShutdown()) {
            return;
        }

        View trackedApps = appsRef.get();
        boolean nextAppsLive = trackedApps != null
                && trackedApps.isAttachedToWindow()
                && trackedApps.getVisibility() == View.VISIBLE;
        if (nextAppsLive != appsLive) {
            View turbo = turboRef.get();
            boolean materialChanged = nextAppsLive
                    ? materialEpoch.attachAllApps(turbo, trackedApps)
                    : materialEpoch.detachAllApps(turbo, trackedApps);
            appsLive = nextAppsLive;
            if (trackedApps == null || !trackedApps.isAttachedToWindow()) {
                appsRef = new WeakReference<>(null);
            }
            if (materialChanged) {
                advancePresentationGeneration(
                        nextAppsLive ? "All Apps became visible" : "All Apps removed");
            }
        }

        reconcileSinks();
        boolean transformChanged = syncSinksFromMaterials();
        SecurityCenterGlassFrameGeometry observed = captureFrame();
        if (observed == null) return;
        boolean changed = transformChanged || currentFrame == null || !currentFrame.sameAs(observed);
        currentFrame = observed;
        if (requestIfChanged && (changed || requestedGeneration != generation)) {
            requestCurrentGeneration(observed);
        }
    }

    private SecurityCenterGlassFrameGeometry captureFrame() {
        View root = rootRef.get();
        if (dockSink == null || !dockSink.isPresentationReady()) return null;
        float dockRadius = resolveLiveCornerRadius(dockRef.get());
        if (!Float.isFinite(dockRadius) || dockRadius <= 0f) return null;
        SecurityCenterGlassGeometry dock = dockSink.captureGeometry(root, dockRadius);
        if (dock == null) return null;

        SecurityCenterGlassGeometry preview = null;
        View abstractDock = abstractDockRef.get();
        if (assistantType == ASSISTANT_GLOBAL_DOCK
                && abstractDock != null
                && abstractDock.isAttachedToWindow()
                && abstractDock.getVisibility() == View.VISIBLE) {
            if (previewSink == null || !previewSink.isPresentationReady()) return null;
            float previewRadius = resolveLiveCornerRadius(abstractDock);
            if (!Float.isFinite(previewRadius) || previewRadius <= 0f) return null;
            preview = previewSink.captureGeometry(root, previewRadius);
            if (preview == null) return null;
        }

        View appsView = liveAppsView();
        if (appsView != null && appsView.getVisibility() == View.VISIBLE) {
            if (appsSink == null || !appsSink.isPresentationReady()) return null;
            float appsRadius = resolveStaticCornerRadius(appsView, allAppsCornerRadiusResId);
            if (!Float.isFinite(appsRadius) || appsRadius <= 0f) return null;
            SecurityCenterGlassGeometry apps = appsSink.captureGeometry(root, appsRadius);
            if (apps == null) return null;
            try {
                return SecurityCenterGlassFrameGeometry.compose(dock, preview, null, apps);
            } catch (IllegalArgumentException error) {
                log("All Apps frame composition rejected", error);
                return null;
            }
        }

        SecurityCenterGlassGeometry box = null;
        View boxView = boxRef.get();
        if (boxView != null && boxView.isAttachedToWindow()
                && boxView.getVisibility() == View.VISIBLE) {
            if (boxSink == null || !boxSink.isPresentationReady()) return null;
            int boxRadiusResId = assistantType == ASSISTANT_GAME
                    ? gameToolboxCornerRadiusResId
                    : assistantType == ASSISTANT_VIDEO ? allAppsCornerRadiusResId : 0;
            float boxRadius = resolveStaticCornerRadius(boxView, boxRadiusResId);
            if (!Float.isFinite(boxRadius) || boxRadius <= 0f) return null;
            box = boxSink.captureGeometry(root, boxRadius);
            if (box == null) return null;
        }
        try {
            return SecurityCenterGlassFrameGeometry.compose(dock, preview, box, null);
        } catch (IllegalArgumentException error) {
            log("frame composition rejected", error);
            return null;
        }
    }

    private void installRootObserver(View root) {
        if (root == null) return;
        ViewTreeObserver observer = root.getViewTreeObserver();
        if (observer == rootObserver && preDrawListener != null && observer.isAlive()) return;
        cleanupRootObserverOnly();
        if (!observer.isAlive()) return;
        ViewTreeObserver.OnPreDrawListener listener = () -> {
            View liveRoot = rootRef.get();
            SecurityCenterGlassSession liveSession = session;
            if (SecurityCenterGlassRuntimeState.isEnabled()
                    && liveRoot == root
                    && policy.currentRoot() == root
                    && policy.currentSession() == liveSession
                    && liveSession != null && !liveSession.isShutdown()) {
                refreshCurrentFrame(true);
            }
            return true;
        };
        observer.addOnPreDrawListener(listener);
        rootObserver = observer;
        preDrawListener = listener;
    }

    private void attachRootListener(View root) {
        if (attachedRoot == root) return;
        if (attachedRoot != null) {
            try { attachedRoot.removeOnAttachStateChangeListener(rootAttachListener); }
            catch (Throwable ignored) {}
        }
        attachedRoot = root;
        root.addOnAttachStateChangeListener(rootAttachListener);
    }

    private void observeTurboAttach(View turboLayout) {
        if (attachObservedTurbo == turboLayout) return;
        if (attachObservedTurbo != null) {
            try { attachObservedTurbo.removeOnAttachStateChangeListener(turboAttachListener); }
            catch (Throwable ignored) {}
        }
        attachObservedTurbo = turboLayout;
        turboLayout.addOnAttachStateChangeListener(turboAttachListener);
    }

    private boolean isCurrentTurbo(View turboLayout) {
        return turboLayout != null && turboLayout == turboRef.get();
    }

    private static boolean supportedAssistant(int type) {
        if (type == ASSISTANT_GLOBAL_DOCK) return true;
        return SecurityCenterGlassRuntimeState.isExtraPanelsEnabled()
                && (type == ASSISTANT_GAME || type == ASSISTANT_VIDEO);
    }

    private void hideCustomOnly() {
        if (dockSink != null && !dockSink.isDisposed()) dockSink.setAuthorizedVisible(false);
        if (previewSink != null && !previewSink.isDisposed()) previewSink.setAuthorizedVisible(false);
        if (boxSink != null && !boxSink.isDisposed()) boxSink.setAuthorizedVisible(false);
        if (appsSink != null && !appsSink.isDisposed()) appsSink.setAuthorizedVisible(false);
    }

    private boolean hideAndRestoreVendor() {
        boolean wasCustom = ownership.owner() != SecurityCenterMaterialOwnershipState.Owner.VENDOR;
        View ownedTurbo = customOwnerTurboRef.get();
        // Preserve the currently presented custom glass if restoring the OEM
        // background fails. Hiding it first makes the app page completely blank.
        if (wasCustom && ownedTurbo != null && vendorMaterialBridge != null) {
            try {
                vendorMaterialBridge.restoreVendor(ownedTurbo);
            } catch (Throwable error) {
                log("vendor material restore failed; keeping custom presentation", error);
                return false;
            }
        }
        hideCustomOnly();
        ownership.releaseToVendor();
        handoffPending = false;
        renderedGeneration = -1L;
        customOwnerTurboRef = new WeakReference<>(null);
        return true;
    }

    private void releasePanel(View turboLayout, String reason) {
        if (turboLayout == null || turboLayout != turboRef.get()) return;
        ReleaseDecision release = policy.releaseAll();
        hideAndRestoreVendor();
        cleanupViewObservers(true);
        SecurityCenterGlassSession old = release.sessionToShutdown instanceof SecurityCenterGlassSession
                ? (SecurityCenterGlassSession) release.sessionToShutdown : session;
        session = null;
        if (old != null) old.shutdown();
        clearFrameState();
        log(reason + "; custom glass released", null);
    }

    private void releaseForRootDetach() {
        ReleaseDecision release = policy.releaseAll();
        hideAndRestoreVendor();
        cleanupViewObservers(true);
        SecurityCenterGlassSession old = release.sessionToShutdown instanceof SecurityCenterGlassSession
                ? (SecurityCenterGlassSession) release.sessionToShutdown : session;
        session = null;
        if (old != null) old.shutdown();
        clearFrameState();
        log("root detached; custom glass released", null);
    }

    private void clearFrameState() {
        materialEpoch.reset();
        rootRef = new WeakReference<>(null);
        currentFrame = null;
        assistantType = ASSISTANT_GLOBAL_DOCK;
        handoffPending = false;
        appsLive = false;
        generation = 0L;
        renderedGeneration = -1L;
        requestedGeneration = -1L;
    }

    private void disposeSinks() {
        SecurityCenterGlassSinkView oldDock = dockSink;
        SecurityCenterGlassSinkView oldPreview = previewSink;
        SecurityCenterGlassSinkView oldBox = boxSink;
        SecurityCenterGlassSinkView oldApps = appsSink;
        dockSink = null;
        previewSink = null;
        boxSink = null;
        appsSink = null;
        if (oldDock != null) oldDock.dispose();
        if (oldPreview != null) oldPreview.dispose();
        if (oldBox != null) oldBox.dispose();
        if (oldApps != null) oldApps.dispose();
    }

    private void cleanupViewObservers(boolean removeTurboListener) {
        cleanupRootObserverOnly();
        if (attachedRoot != null) {
            try { attachedRoot.removeOnAttachStateChangeListener(rootAttachListener); }
            catch (Throwable ignored) {}
            attachedRoot = null;
        }
        disposeSinks();
        if (removeTurboListener && attachObservedTurbo != null) {
            try { attachObservedTurbo.removeOnAttachStateChangeListener(turboAttachListener); }
            catch (Throwable ignored) {}
            attachObservedTurbo = null;
            turboRef = new WeakReference<>(null);
            dockRef = new WeakReference<>(null);
            abstractDockRef = new WeakReference<>(null);
            boxRef = new WeakReference<>(null);
            appsRef = new WeakReference<>(null);
        }
    }

    private void cleanupRootObserverOnly() {
        ViewTreeObserver observer = rootObserver;
        ViewTreeObserver.OnPreDrawListener listener = preDrawListener;
        rootObserver = null;
        preDrawListener = null;
        if (observer != null && listener != null) {
            try { if (observer.isAlive()) observer.removeOnPreDrawListener(listener); }
            catch (Throwable ignored) {}
        }
    }

    private static String identity(View view) {
        return view == null ? "none" : Integer.toHexString(System.identityHashCode(view));
    }

    private static void log(String message, Throwable error) {
        try {
            if (error != null) Api101Bridge.log(TAG + " " + message + ": " + error);
            else Api101Bridge.log(TAG + " " + message);
        } catch (Throwable ignored) {}
    }
}
