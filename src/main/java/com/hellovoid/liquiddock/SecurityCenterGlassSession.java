package com.hellovoid.liquiddock;

import android.opengl.EGL14;
import android.opengl.EGLSurface;
import android.opengl.GLES20;
import android.os.Handler;
import android.view.Surface;
import android.view.View;

import com.hellovoid.prismal.PrismalHighlightProfile;
import com.hellovoid.prismal.PrismalParams;
import com.hellovoid.prismal.PrismalRenderer;

import java.lang.ref.WeakReference;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Map;
import java.util.WeakHashMap;

/** One root-wide Security Center consumer of the generic PassBlur/OES backend. */
final class SecurityCenterGlassSession implements RootPassBlurBackend.Consumer {
    interface Listener {
        void onFrameRendered(SecurityCenterGlassSession session, long generation);
        void onOutputReady(
                SecurityCenterGlassSession session, SecurityCenterGlassSinkView sink);
        void onWindowVisibilityRestored(
                SecurityCenterGlassSession session, SecurityCenterGlassSinkView sink);
        void onMaterialTransformMutated(
                SecurityCenterGlassSession session, SecurityCenterGlassSinkView sink);
        void onTerminalFailure(
                SecurityCenterGlassSession session, long generation, Throwable error);
    }

    private static final String TAG = "[DC][SecurityCenterGlass]";
    private static final float[] QUAD = new float[]{
            -1f, -1f, 0f, 0f,
             1f, -1f, 1f, 0f,
            -1f,  1f, 0f, 1f,
             1f,  1f, 1f, 1f
    };

    private static final class FrameRequest {
        final long serial;
        final long generation;
        final SecurityCenterGlassFrameGeometry frameGeometry;
        final SecurityCenterGlassSinkView[] sinks;

        FrameRequest(
                long serial,
                long generation,
                SecurityCenterGlassFrameGeometry frameGeometry,
                SecurityCenterGlassSinkView[] sinks) {
            this.serial = serial;
            this.generation = generation;
            this.frameGeometry = frameGeometry;
            this.sinks = sinks;
        }
    }

    private static final class OutputState {
        final Surface surface;
        EGLSurface eglSurface = EGL14.EGL_NO_SURFACE;
        int width;
        int height;

        OutputState(Surface surface, int width, int height) {
            this.surface = surface;
            this.width = width;
            this.height = height;
        }
    }

    private final WeakReference<View> rootRef;
    private final Listener listener;
    private final Handler mainHandler;
    private final FloatBuffer quadBuffer;
    private final RootPassBlurBackend sourceBackend;
    private volatile PrismalParams prismalParams;
    private volatile PrismalParams inheritedPrismalParams;
    private volatile PrismalHighlightProfile highlightProfile;
    private volatile PrismalHighlightProfile inheritedHighlightProfile;
    private volatile float cornerRadiusOverrideDp = -1f;
    private volatile int stagedCaptureScalePercent;
    private volatile int stagedRenderFps;
    private int appliedCaptureScalePercent;
    private int appliedRenderFps;

    private volatile boolean shuttingDown;
    private final Object pipelineLock = new Object();
    private final SecurityCenterCachedReplayQueueState cachedReplayQueue =
            new SecurityCenterCachedReplayQueueState();
    private volatile FrameRequest frameRequest;
    /** Only an unconfirmed handoff/output epoch occupies the physical presentation slot. */
    private volatile FrameRequest inFlight;
    private volatile OutputState[] inFlightOutputs;
    private volatile RootPassBlurFrame cachedSourceFrame;
    private long nextFrameSerial;
    private final SecurityCenterFramePipelineState framePipeline =
            new SecurityCenterFramePipelineState();
    private final SecurityCenterPresentationBarrier presentationBarrier =
            new SecurityCenterPresentationBarrier();

    private PrismalRenderer prismalRenderer;
    private int compositeProgram;
    private int compositePositionLocation = -1;
    private int compositeUvLocation = -1;
    private int compositeTextureLocation = -1;
    private int compositeCropRectLocation = -1;
    private final Map<SecurityCenterGlassSinkView, OutputState> outputs =
            Collections.synchronizedMap(new WeakHashMap<>());

    SecurityCenterGlassSession(
            View root, LiquidDockConfig.Glass glassConfig, Listener listener) {
        this(root, glassConfig, null, listener);
    }

    SecurityCenterGlassSession(
            View root, LiquidDockConfig.Glass glassConfig,
            ThirdPartyGlassAppearance appearance, Listener listener) {
        if (root == null) throw new IllegalArgumentException("root == null");
        rootRef = new WeakReference<>(root);
        this.listener = listener;
        mainHandler = new Handler(root.getContext().getMainLooper());
        quadBuffer = ByteBuffer.allocateDirect(QUAD.length * Float.BYTES)
                .order(ByteOrder.nativeOrder()).asFloatBuffer();
        quadBuffer.put(QUAD).position(0);

        float density = root.getResources().getDisplayMetrics().density;
        Miuix307PrismalMaterial.Params optical = glassConfig != null
                ? Miuix307PrismalMaterial.fromConfig(glassConfig, density)
                : Miuix307PrismalMaterial.defaults(density);
        inheritedPrismalParams = Miuix307PrismalAdapter.toPortable(
                optical, SecurityCenterMaterialModePolicy.useShaderBlur());
        inheritedHighlightProfile = glassConfig != null
                ? glassConfig.largeSurfaceHighlightProfile
                : PrismalHighlightProfile.ALL_ENABLED;
        applyAppearance(appearance, density);
        int scalePercent = appearance != null
                ? appearance.captureScalePercent
                : glassConfig != null ? glassConfig.passBlurCaptureScalePercent
                        : PassBlurQualityPolicy.DEFAULT_CAPTURE_SCALE_PERCENT;
        int renderFps = appearance != null
                ? appearance.renderFps
                : glassConfig != null ? glassConfig.passBlurRenderFps
                        : PassBlurQualityPolicy.DEFAULT_RENDER_FPS;
        stagedCaptureScalePercent = appliedCaptureScalePercent = scalePercent;
        stagedRenderFps = appliedRenderFps = renderFps;
        sourceBackend = new RootPassBlurBackend(
                root,
                PassBlurBindRequest.securityCenter(root),
                scalePercent,
                renderFps,
                this,
                "LiquidDock-SecurityCenterGlass-EGL");
        log("session created root=" + root.getClass().getSimpleName()
                + "@" + Integer.toHexString(System.identityHashCode(root)));
    }

    /** Updates the installed Prismal renderer; the existing source generation stays owned by
     * the Security Center presentation state machine. */
    void applyLiveGlassConfig(LiquidDockConfig.Glass config) {
        applyLiveGlassConfig(config, null);
    }

    void applyLiveGlassConfig(
            LiquidDockConfig.Glass config, ThirdPartyGlassAppearance appearance) {
        if (shuttingDown || config == null) return;
        View root = rootRef.get();
        float density = root != null ? root.getResources().getDisplayMetrics().density : 1f;
        inheritedPrismalParams = Miuix307PrismalAdapter.toPortable(
                Miuix307PrismalMaterial.fromConfig(config, density),
                SecurityCenterMaterialModePolicy.useShaderBlur());
        inheritedHighlightProfile = config.largeSurfaceHighlightProfile;
        applyAppearance(appearance, density);
        stagedCaptureScalePercent = appearance != null
                ? appearance.captureScalePercent : config.passBlurCaptureScalePercent;
        stagedRenderFps = appearance != null
                ? appearance.renderFps : config.passBlurRenderFps;
        FrameRequest request = frameRequest;
        View activeRoot = rootRef.get();
        if (request != null && activeRoot != null && activeRoot.isShown()) {
            // Merely replaying the identical cached serial is intentionally deduped by
            // SecurityCenterFramePipelineState. Offer a NEW serial for this material
            // revision so a live Prismal/tint/edge change is visibly presented.
            requestFresh(request.generation, request.frameGeometry, request.sinks);
        }
        // Capture scale/FPS are staged until the next vendor Sidebar show.
        // Hidden panels do not request fresh frames just because a setting was edited.
    }

    private void applyAppearance(ThirdPartyGlassAppearance appearance, float density) {
        PrismalParams base = (appearance != null && appearance.scopedGlass != null)
                ? Miuix307PrismalAdapter.toPortable(
                        Miuix307PrismalMaterial.fromConfig(appearance.scopedGlass, density),
                        SecurityCenterMaterialModePolicy.useShaderBlur())
                : inheritedPrismalParams;
        prismalParams = appearance != null
                ? ThirdPartyPrismalParams.apply(base, appearance)
                : base;
        highlightProfile = appearance != null
                ? appearance.highlightProfile : inheritedHighlightProfile;
        cornerRadiusOverrideDp = appearance != null
                ? appearance.cornerRadiusOverrideDp : -1f;
    }

    /** Drop any stale backdrop captured from a previous pull and wake PassBlur updates. */
    void invalidateCachedSourceOnShow() {
        if (shuttingDown || sourceBackend.isShutdown()) return;
        cachedSourceFrame = null;
        sourceBackend.reconcileRoot();
        sourceBackend.setUpdatesEnabled(true, "sidebar-show");
    }

    /** Apply quality only when the Sidebar is shown, including a reused root/session. */
    void applyDeferredQualityOnShow() {
        if (shuttingDown || sourceBackend.isShutdown()) return;
        int scale = stagedCaptureScalePercent;
        int fps = stagedRenderFps;
        if (scale == appliedCaptureScalePercent && fps == appliedRenderFps) return;
        sourceBackend.setQuality(scale, fps);
        appliedCaptureScalePercent = scale;
        appliedRenderFps = fps;
        cachedSourceFrame = null;
        FrameRequest current = frameRequest;
        View root = rootRef.get();
        if (current != null && root != null && root.isShown()) {
            requestFresh(current.generation, current.frameGeometry, current.sinks);
        }
        log("quality applied on Sidebar show scale=" + scale + " fps=" + fps);
    }

    boolean ownsRoot(View root) {
        return root != null && rootRef.get() == root;
    }

    boolean isShutdown() {
        return shuttingDown;
    }

    boolean requestSourceRebind(String reason) {
        if (shuttingDown || sourceBackend.isShutdown()) return false;
        cachedSourceFrame = null;
        sourceBackend.reconcileRoot();
        if (sourceBackend.isRebindPending()) return true;
        return sourceBackend.requestRebind(reason, null);
    }

    boolean recoverSourceAfterWindowVisibilityRestored() {
        if (shuttingDown || sourceBackend.isShutdown()) return false;
        cachedSourceFrame = null;
        sourceBackend.reconcileRoot();
        if (!sourceBackend.isRebindPending()) {
            sourceBackend.requestRebind("security-center-window-visible");
        }
        return sourceBackend.isRebindPending();
    }

    void onMaterialTransformMutated(SecurityCenterGlassSinkView sink) {
        if (shuttingDown || sink == null || sink.isDisposed()) return;
        Listener currentListener = listener;
        if (currentListener != null) currentListener.onMaterialTransformMutated(this, sink);
    }

    void onOutputWindowVisibilityRestored(SecurityCenterGlassSinkView sink) {
        if (shuttingDown || sink == null || sink.isDisposed()) return;
        Listener currentListener = listener;
        if (currentListener != null) {
            currentListener.onWindowVisibilityRestored(this, sink);
        }
    }

    void requestFresh(
            long generation,
            SecurityCenterGlassFrameGeometry frameGeometry,
            SecurityCenterGlassSinkView[] sinks) {
        if (shuttingDown || generation < 0L || frameGeometry == null || sinks == null
                || sinks.length != frameGeometry.nodeCount() || sinks.length == 0) return;
        View root = rootRef.get();
        SecurityCenterGlassGeometry presentation = frameGeometry.presentationGeometry();
        if (root == null || presentation.rootWidth != root.getWidth()
                || presentation.rootHeight != root.getHeight()) return;
        if (sourceBackend.reconcileRoot()) cachedSourceFrame = null;
        SecurityCenterGlassSinkView[] snapshot = sinks.clone();
        for (SecurityCenterGlassSinkView sink : snapshot) {
            if (sink == null || sink.isDisposed()) return;
        }

        FrameRequest next;
        FrameRequest cancelled = null;
        SecurityCenterFramePipelineState.Offer offer;
        synchronized (pipelineLock) {
            next = new FrameRequest(++nextFrameSerial, generation, frameGeometry, snapshot);
            frameRequest = next;
            offer = framePipeline.offer(next.serial, generation);
            if (offer.cancelPresentation && inFlight != null
                    && inFlight.serial == offer.cancelledSerial) {
                cancelled = inFlight;
                inFlight = null;
                inFlightOutputs = null;
            }
        }
        if (cancelled != null) cancelPresentationArms(cancelled);
        if (offer.requestSource && !shuttingDown) {
            sourceBackend.requestFresh(offer.sourceGeneration);
        }
        requestCachedPresentation(generation);
    }

    void attachOutput(
            SecurityCenterGlassSinkView sink, Surface surface, int width, int height) {
        if (sink == null || surface == null) return;
        if (shuttingDown || !sourceBackend.postToRenderThread(() -> {
            if (shuttingDown) {
                surface.release();
                return;
            }
            try {
                ensureGl();
                cancelInFlightIfUses(sink);
                OutputState previous = outputs.remove(sink);
                releaseOutput(previous);
                OutputState next = new OutputState(surface, width, height);
                next.eglSurface = sourceBackend.createWindowSurface(surface);
                outputs.put(sink, next);
                synchronized (pipelineLock) {
                    framePipeline.invalidatePresentationConfirmation();
                }
                notifyOutputReady(sink, next);
            } catch (Throwable error) {
                surface.release();
                throw error;
            }
        })) {
            surface.release();
        }
    }

    void resizeOutput(SecurityCenterGlassSinkView sink, int width, int height) {
        if (sink == null || shuttingDown) return;
        sourceBackend.postToRenderThread(() -> {
            OutputState current = outputs.get(sink);
            if (current == null) return;
            cancelInFlightIfUses(sink);
            current.width = Math.max(1, width);
            current.height = Math.max(1, height);
            notifyOutputReady(sink, current);
        });
    }

    void detachOutput(SecurityCenterGlassSinkView sink, Surface surface) {
        if (surface == null) return;
        if (sink == null || shuttingDown || !sourceBackend.postToRenderThread(() -> {
            OutputState current = outputs.get(sink);
            if (current != null && current.surface == surface) {
                cancelInFlightIfUses(sink);
                outputs.remove(sink);
                releaseOutput(current);
            } else {
                surface.release();
            }
        })) {
            surface.release();
        }
    }

    /**
     * A TextureView only becomes a valid presentation target after its EGL window surface exists.
     * Notify the coordinator on the main thread at that physical readiness edge so it can recapture
     * the current material scene even when no logical frame request existed while the sink was
     * still being created. A late callback is ignored if the output was replaced before delivery.
     */
    private void notifyOutputReady(SecurityCenterGlassSinkView sink, OutputState expected) {
        mainHandler.post(() -> {
            if (shuttingDown || sink == null || sink.isDisposed() || outputs.get(sink) != expected) {
                return;
            }
            Listener currentListener = listener;
            if (currentListener != null) {
                currentListener.onOutputReady(this, sink);
            } else {
                requestLatestFrameAfterOutputMutation();
            }
            retryPendingSourceAfterOutputReady();
        });
    }

    /**
     * Output resize is exceptional. Re-offer the latest logical frame through the same
     * back-pressure state instead of bypassing it with a raw RootPassBlurBackend request.
     */
    private void requestLatestFrameAfterOutputMutation() {
        if (frameRequest == null) return;
        mainHandler.post(() -> {
            FrameRequest latest = frameRequest;
            if (shuttingDown || latest == null) return;
            requestFresh(latest.generation, latest.frameGeometry, latest.sinks);
            retryPendingSourceAfterOutputReady();
        });
    }

    private void retryPendingSourceAfterOutputReady() {
        final long generation;
        synchronized (pipelineLock) {
            generation = framePipeline.sourceGenerationToRetry();
        }
        if (generation >= 0L && !shuttingDown) {
            sourceBackend.requestFresh(generation);
        }
    }

    @Override
    public void onFreshFrame(RootPassBlurBackend backend, RootPassBlurFrame frame) {
        if (shuttingDown || backend != sourceBackend || frame == null) return;

        FrameRequest request;
        SecurityCenterFramePipelineState.Submission submission;
        synchronized (pipelineLock) {
            request = frameRequest;
            if (request == null || request.generation != frame.generation) return;
            submission = framePipeline.onFreshSource(frame.generation);
            if (submission.backdropUpdated) cachedSourceFrame = frame;
            if (!submission.accepted) return;
            if (submission.serial != request.serial
                    || submission.generation != request.generation) return;
            if (submission.awaitPresentationAck) inFlight = request;
        }
        renderAcceptedFrame(frame, request, submission);
    }

    private void requestCachedPresentation(long generation) {
        RootPassBlurFrame cached = cachedSourceFrame;
        if (!hasCachedFrameForGeneration(cached, generation)) return;
        if (!sourceBackend.hasBinding() || sourceBackend.isRebindPending()) {
            cachedSourceFrame = null;
            return;
        }
        if (!cachedReplayQueue.request()) return;
        if (!postCachedReplayTurn()) cachedReplayQueue.cancelQueued();
    }

    /**
     * Posts exactly one cached replay turn. Continuous animation may reserve one tail repost, but
     * never drains inline, so output detach/resize/release tasks get a queue turn between frames.
     */
    private boolean postCachedReplayTurn() {
        return sourceBackend.postToRenderThread(() -> {
            try {
                drainCachedPresentation();
            } finally {
                boolean repost = cachedReplayQueue.complete();
                if (repost && (shuttingDown || !postCachedReplayTurn())) {
                    cachedReplayQueue.cancelQueued();
                }
            }
        });
    }

    /** One render-thread turn consumes at most one cached presentation. */
    private boolean drainCachedPresentation() {
        RootPassBlurFrame currentFrame = cachedSourceFrame;
        FrameRequest observed = frameRequest;
        if (observed == null
                || !hasCachedFrameForGeneration(currentFrame, observed.generation)
                || !sourceBackend.hasBinding()
                || sourceBackend.isRebindPending()
                || currentFrame.normalizedTextureId == 0
                || !GLES20.glIsTexture(currentFrame.normalizedTextureId)) return false;

        View root = rootRef.get();
        if (root == null || !root.isAttachedToWindow()
                || currentFrame.logicalWidth != root.getWidth()
                || currentFrame.logicalHeight != root.getHeight()
                || currentFrame.logicalWidth != sourceBackend.logicalWidth()
                || currentFrame.logicalHeight != sourceBackend.logicalHeight()
                || currentFrame.rotation != sourceBackend.currentRotation()) return false;

        FrameRequest request;
        SecurityCenterFramePipelineState.Submission submission;
        synchronized (pipelineLock) {
            request = frameRequest;
            if (request == null || request.generation != currentFrame.generation) return false;
            submission = framePipeline.onCachedSource(request.generation);
            if (!submission.accepted
                    || submission.serial != request.serial
                    || submission.generation != request.generation) return false;
            if (submission.awaitPresentationAck) inFlight = request;
        }
        renderAcceptedFrame(currentFrame, request, submission);
        return !submission.awaitPresentationAck;
    }

    private static boolean hasCachedFrameForGeneration(RootPassBlurFrame frame, long generation) {
        return frame != null && frame.generation == generation;
    }

    private void renderAcceptedFrame(
            RootPassBlurFrame frame,
            FrameRequest request,
            SecurityCenterFramePipelineState.Submission submission) {
        View root = rootRef.get();
        SecurityCenterGlassGeometry presentation = request.frameGeometry.presentationGeometry();
        if (presentation == null
                || root == null || !root.isAttachedToWindow()
                || presentation.rootWidth != frame.logicalWidth
                || presentation.rootHeight != frame.logicalHeight
                || request.sinks.length != request.frameGeometry.nodeCount()) {
            cancelAcceptedSubmission(request);
            return;
        }

        OutputState[] requiredOutputs = new OutputState[request.sinks.length];
        for (int i = 0; i < request.sinks.length; i++) {
            SecurityCenterGlassSinkView sink = request.sinks[i];
            OutputState current = outputs.get(sink);
            if (sink == null || sink.isDisposed() || current == null
                    || current.eglSurface == EGL14.EGL_NO_SURFACE) {
                cancelAcceptedSubmission(request);
                return;
            }
            requiredOutputs[i] = current;
        }
        if (submission.awaitPresentationAck) {
            synchronized (pipelineLock) {
                if (inFlight != request) return;
                inFlightOutputs = requiredOutputs;
            }
            presentationBarrier.begin(request.serial, request.sinks);
        }

        try {
            ensureGl();
            sourceBackend.makePbufferCurrent();
            PrismalParams sidebarParams = prismalParams;
            PrismalParams vendorParams = inheritedPrismalParams;
            PrismalHighlightProfile sidebarHighlights = highlightProfile;
            PrismalHighlightProfile vendorHighlights = inheritedHighlightProfile;
            float sidebarRadius = cornerRadiusOverrideDp;
            prismalRenderer.prepareBackdrop(
                    frame.normalizedTextureId,
                    frame.physicalWidth,
                    frame.physicalHeight,
                    frame.logicalWidth,
                    frame.logicalHeight,
                    sidebarParams);

            for (int i = 0; i < request.frameGeometry.nodeCount(); i++) {
                SecurityCenterGlassGeometry geometry = request.frameGeometry.nodeAt(i);
                boolean isVendorApps = request.sinks[i].materialRole()
                        == SecurityCenterSinkOutputPolicy.MaterialRole.ALL_APPS;
                PrismalParams nodeParams = isVendorApps ? vendorParams : sidebarParams;
                PrismalHighlightProfile nodeHighlights = isVendorApps
                        ? vendorHighlights : sidebarHighlights;
                sourceBackend.makePbufferCurrent();
                // The same prepared source serves every sink. Select the current node's
                // actual kernel; the renderer reuses an identical blur without another pass.
                // This also restores sidebar blur when an All Apps sink precedes it.
                prismalRenderer.reblurPreparedBackdrop(nodeParams);
                prismalRenderer.beginGlassFrame();
                prismalRenderer.setEdgeDecoration(
                        GlassEdgeEffects.current(GlassEdgeEffects.SECURITY_CENTER), 1f);
                prismalRenderer.drawGlass(
                        geometry.toPrismalGeometry(isVendorApps ? -1f : sidebarRadius,
                                root.getResources().getDisplayMetrics().density),
                        nodeParams, nodeHighlights);
                if (submission.awaitPresentationAck) {
                    request.sinks[i].armPresentation(request.serial, request.generation);
                }
                presentTarget(prismalRenderer.outputTexture(), geometry, requiredOutputs[i]);
                request.sinks[i].requestPresentationDraw();
            }
            sourceBackend.makePbufferCurrent();
            if (!submission.awaitPresentationAck) {
                final long nextSourceGeneration;
                synchronized (pipelineLock) {
                    nextSourceGeneration = framePipeline.onSteadySubmitted(
                            submission.serial, submission.generation, submission.revision);
                }
                if (nextSourceGeneration >= 0L && !shuttingDown) {
                    sourceBackend.requestFresh(nextSourceGeneration);
                }
                FrameRequest latest = frameRequest;
                if (!shuttingDown && latest != null
                        && (latest.serial != request.serial
                                || latest.generation != request.generation)) {
                    requestCachedPresentation(latest.generation);
                }
            }
        } catch (Throwable error) {
            if (submission.awaitPresentationAck) cancelPresentationArms(request);
            synchronized (pipelineLock) {
                if (submission.awaitPresentationAck) {
                    framePipeline.cancelPresentation(request.serial);
                    if (inFlight == request) {
                        inFlight = null;
                        inFlightOutputs = null;
                    }
                }
            }
            log("Prismal render failed generation=" + request.generation + ": " + error);
            throw error;
        }
    }

    private void cancelAcceptedSubmission(FrameRequest request) {
        if (request == null) return;
        synchronized (pipelineLock) {
            if (inFlight != request) return;
            framePipeline.cancelPresentation(request.serial);
            inFlight = null;
            inFlightOutputs = null;
        }
    }

    void onOutputPresented(SecurityCenterGlassSinkView sink, long serial, long generation) {
        if (shuttingDown || sink == null || serial < 0L || generation < 0L) return;
        FrameRequest active;
        synchronized (pipelineLock) {
            active = inFlight;
        }
        if (active == null || active.serial != serial || active.generation != generation
                || !presentationBarrier.isCurrent(serial)) return;
        if (!presentationBarrier.acknowledge(serial, sink)) return;

        presentationBarrier.cancel(serial);
        OutputState[] expectedOutputs;
        SecurityCenterFramePipelineState.Presentation presented;
        synchronized (pipelineLock) {
            if (inFlight != active) return;
            expectedOutputs = inFlightOutputs;
            presented = framePipeline.onPresented(serial, generation);
            inFlight = null;
            inFlightOutputs = null;
        }

        boolean outputsCurrent = outputsStillCurrent(active, expectedOutputs);
        if (presented.acceptedCurrentGeneration && outputsCurrent) {
            Listener currentListener = listener;
            if (currentListener != null) currentListener.onFrameRendered(this, generation);
            log("presented serial=" + serial + " generation=" + generation);
        } else {
            log("presentation rejected serial=" + serial + " generation=" + generation
                    + " outputsCurrent=" + outputsCurrent);
        }
        if (presented.requestSource && !shuttingDown) {
            sourceBackend.requestFresh(presented.nextGeneration);
            log("source requested after presentation generation=" + presented.nextGeneration);
        }
        FrameRequest latest = frameRequest;
        if (!shuttingDown && latest != null) {
            requestCachedPresentation(latest.generation);
        }
    }

    private void cancelPresentationArms(FrameRequest request) {
        if (request == null) return;
        for (SecurityCenterGlassSinkView candidate : request.sinks) {
            if (candidate != null) candidate.clearPresentationArm(request.serial);
        }
        presentationBarrier.cancel(request.serial);
    }

    private void cancelInFlightIfUses(SecurityCenterGlassSinkView sink) {
        FrameRequest active;
        synchronized (pipelineLock) {
            active = inFlight;
        }
        if (active == null || sink == null) return;
        boolean uses = false;
        for (SecurityCenterGlassSinkView candidate : active.sinks) {
            if (candidate == sink) { uses = true; break; }
        }
        if (!uses) return;

        cancelPresentationArms(active);
        synchronized (pipelineLock) {
            if (inFlight != active) return;
            framePipeline.cancelPresentation(active.serial);
            inFlight = null;
            inFlightOutputs = null;
        }
    }

    private boolean outputsStillCurrent(FrameRequest request, OutputState[] expected) {
        if (request == null || expected == null || request.sinks.length != expected.length) return false;
        for (int i = 0; i < request.sinks.length; i++) {
            if (outputs.get(request.sinks[i]) != expected[i]) return false;
        }
        return true;
    }

    @Override
    public void onTerminalFailure(long generation, Throwable error) {
        if (shuttingDown) return;
        cachedSourceFrame = null;
        log("source terminal failure generation=" + generation + ": " + error);
        Listener currentListener = listener;
        if (currentListener != null) currentListener.onTerminalFailure(this, generation, error);
    }

    void shutdown() {
        if (shuttingDown) return;
        shuttingDown = true;
        cachedSourceFrame = null;
        FrameRequest active;
        synchronized (pipelineLock) {
            active = inFlight;
            inFlight = null;
            inFlightOutputs = null;
            frameRequest = null;
            framePipeline.reset();
        }
        if (active != null) {
            for (SecurityCenterGlassSinkView sink : active.sinks) {
                if (sink != null) sink.clearPresentationArm(active.serial);
            }
        }
        presentationBarrier.reset();
        cachedReplayQueue.reset();
        log("session shutdown");
        boolean queued = sourceBackend.postToRenderThread(() -> {
            releaseGl();
            sourceBackend.shutdown();
        });
        if (!queued) sourceBackend.shutdown();
    }

    private void ensureGl() {
        sourceBackend.makePbufferCurrent();
        if (compositeProgram == 0) {
            compositeProgram = createProgram(
                    Miuix307PassBlurShaders.QUAD_VERTEX,
                    Miuix307PrismalCompositeShaders.FRAGMENT);
            compositePositionLocation =
                    GLES20.glGetAttribLocation(compositeProgram, "aPosition");
            compositeUvLocation =
                    GLES20.glGetAttribLocation(compositeProgram, "aUv");
            if (compositePositionLocation < 0 || compositeUvLocation < 0) {
                throw new IllegalStateException("composite quad attribute unavailable");
            }
            compositeTextureLocation = requireUniform(compositeProgram, "uTexture");
            compositeCropRectLocation = requireUniform(compositeProgram, "uCropRect");
            GLES20.glUseProgram(compositeProgram);
            GLES20.glUniform1i(compositeTextureLocation, 0);
        }
        if (prismalRenderer == null) prismalRenderer = new PrismalRenderer();
    }

    private void presentTarget(int sceneTexture, SecurityCenterGlassGeometry geometry,
            OutputState current) {
        if (current == null || geometry == null
                || current.eglSurface == EGL14.EGL_NO_SURFACE
                || current.width <= 0 || current.height <= 0) return;
        float[] crop = geometry.toCropUvRect();
        sourceBackend.makeCurrent(current.eglSurface);
        GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, 0);
        GLES20.glViewport(0, 0, current.width, current.height);
        GLES20.glDisable(GLES20.GL_BLEND);
        GLES20.glDisable(GLES20.GL_SCISSOR_TEST);
        GLES20.glClearColor(0f, 0f, 0f, 0f);
        GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT);
        GLES20.glUseProgram(compositeProgram);
        bindQuad(compositePositionLocation, compositeUvLocation);
        GLES20.glActiveTexture(GLES20.GL_TEXTURE0);
        GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, sceneTexture);
                GLES20.glUniform4f(compositeCropRectLocation,
                crop[0], crop[1], crop[2], crop[3]);
        GLES20.glDrawArrays(GLES20.GL_TRIANGLE_STRIP, 0, 4);
        unbindQuad(compositePositionLocation, compositeUvLocation);
        sourceBackend.swapBuffers(current.eglSurface);
    }

    private void releaseOutput(OutputState current) {
        if (current == null) return;
        if (current.eglSurface != EGL14.EGL_NO_SURFACE) {
            try { sourceBackend.destroyWindowSurface(current.eglSurface); }
            catch (Throwable ignored) {}
            current.eglSurface = EGL14.EGL_NO_SURFACE;
        }
        try { current.surface.release(); } catch (Throwable ignored) {}
    }

    private void releaseGl() {
        synchronized (outputs) {
            for (OutputState current : new ArrayList<>(outputs.values())) releaseOutput(current);
            outputs.clear();
        }
        if (prismalRenderer != null) {
            try { prismalRenderer.close(); } catch (Throwable ignored) {}
            prismalRenderer = null;
        }
        if (compositeProgram != 0) GLES20.glDeleteProgram(compositeProgram);
        compositeProgram = 0;
        compositePositionLocation = compositeUvLocation = -1;
        compositeTextureLocation = compositeCropRectLocation = -1;
    }

    private void bindQuad(int position, int uv) {
        if (position < 0 || uv < 0) throw new IllegalStateException("quad attribute unavailable");
        quadBuffer.position(0);
        GLES20.glEnableVertexAttribArray(position);
        GLES20.glVertexAttribPointer(position, 2, GLES20.GL_FLOAT, false,
                4 * Float.BYTES, quadBuffer);
        quadBuffer.position(2);
        GLES20.glEnableVertexAttribArray(uv);
        GLES20.glVertexAttribPointer(uv, 2, GLES20.GL_FLOAT, false,
                4 * Float.BYTES, quadBuffer);
    }

    private void unbindQuad(int position, int uv) {
        if (position >= 0) GLES20.glDisableVertexAttribArray(position);
        if (uv >= 0) GLES20.glDisableVertexAttribArray(uv);
    }

    private static int createProgram(String vertexSource, String fragmentSource) {
        int vertex = compileShader(GLES20.GL_VERTEX_SHADER, vertexSource);
        int fragment = compileShader(GLES20.GL_FRAGMENT_SHADER, fragmentSource);
        int program = GLES20.glCreateProgram();
        GLES20.glAttachShader(program, vertex);
        GLES20.glAttachShader(program, fragment);
        GLES20.glLinkProgram(program);
        int[] linked = new int[1];
        GLES20.glGetProgramiv(program, GLES20.GL_LINK_STATUS, linked, 0);
        GLES20.glDeleteShader(vertex);
        GLES20.glDeleteShader(fragment);
        if (linked[0] == 0) {
            String log = GLES20.glGetProgramInfoLog(program);
            GLES20.glDeleteProgram(program);
            throw new IllegalStateException("program link failed: " + log);
        }
        return program;
    }

    private static int compileShader(int type, String source) {
        int shader = GLES20.glCreateShader(type);
        GLES20.glShaderSource(shader, source);
        GLES20.glCompileShader(shader);
        int[] compiled = new int[1];
        GLES20.glGetShaderiv(shader, GLES20.GL_COMPILE_STATUS, compiled, 0);
        if (compiled[0] == 0) {
            String log = GLES20.glGetShaderInfoLog(shader);
            GLES20.glDeleteShader(shader);
            throw new IllegalStateException("shader compile failed: " + log);
        }
        return shader;
    }

    private static int requireUniform(int program, String name) {
        int location = GLES20.glGetUniformLocation(program, name);
        if (location < 0) throw new IllegalStateException("missing uniform " + name);
        return location;
    }

    private static void log(String message) {
        try { Api101Bridge.log(TAG + " " + message); }
        catch (Throwable ignored) {}
    }
}
