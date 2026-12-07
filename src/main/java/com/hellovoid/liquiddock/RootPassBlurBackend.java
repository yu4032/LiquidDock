package com.hellovoid.liquiddock;

import android.graphics.Bitmap;
import android.graphics.ColorSpace;
import android.graphics.SurfaceTexture;
import android.hardware.HardwareBuffer;
import android.opengl.EGL14;
import android.opengl.EGLConfig;
import android.opengl.EGLContext;
import android.opengl.EGLDisplay;
import android.opengl.EGLSurface;
import android.opengl.GLES11Ext;
import android.opengl.GLES20;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.Trace;
import android.view.Surface;
import android.view.View;

import androidx.opengl.EGLExt;
import androidx.opengl.EGLImageKHR;

import java.lang.ref.WeakReference;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.atomic.AtomicLong;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * Root-bound zero-copy PassBlur source backend shared by Launcher and Security Center domains.
 *
 * <p>The backend owns native producer Surface, SurfaceTexture/OES input, source drain,
 * normalization FBO, source freshness generation, producer rollover, render thread and EGL
 * lifecycle. System-private ViewRoot/SurfaceControl access is isolated in
 * {@link RootPassBlurEndpointBridge}; domain scene semantics and output ownership stay in callers.</p>
 */
final class RootPassBlurBackend {
    interface Consumer {
        /** Called on the backend render thread with the backend EGL context current. */
        void onFreshFrame(RootPassBlurBackend backend, RootPassBlurFrame frame);
        void onTerminalFailure(long generation, Throwable error);
    }

    private static final String TAG = "[DC][RootPassBlur]";
    private static final int MAX_BIND_RETRY_FRAMES = 24;
    private static final float[] QUAD = new float[]{
            -1f, -1f, 0f, 0f,
             1f, -1f, 1f, 0f,
            -1f,  1f, 0f, 1f,
             1f,  1f, 1f, 1f
    };

    private final WeakReference<View> rootRef;
    private final PassBlurBindRequest bindRequest;
    private final Consumer consumer;
    private final HandlerThread renderThread;
    private final Handler renderHandler;
    private final Handler mainHandler;
    private final FloatBuffer quadBuffer;
    private final RootPassBlurBackendState state = new RootPassBlurBackendState();
    private final AtomicLong bindEpoch = new AtomicLong();
    private final float[] textureMatrix = new float[16];

    private volatile boolean shuttingDown;
    private volatile int physicalScalePercent;
    private volatile int renderFps;
    private volatile PassBlurSourceFrameGate sourceFrameGate;
    private volatile long sourceGeneration = -1L;
    private volatile long renderedGeneration = -1L;
    private volatile int logicalWidth;
    private volatile int logicalHeight;
    private volatile int bufferWidth;
    private volatile int bufferHeight;
    private volatile int rotation;
    private volatile RootPassBlurContentRect contentRect = RootPassBlurContentRect.full();
    private volatile Miuix307PassBlurBridge.Binding binding;
    private volatile SurfaceTexture inputSurfaceTexture;
    private volatile Surface inputProducerSurface;
    private volatile int maxTextureSize;
    // Source windows must remain attached until native detach AND GPU teardown complete.
    // A callback is intentionally not dispatched on an unconfirmed detach.
    private final ArrayList<Runnable> shutdownCompletionCallbacks = new ArrayList<>();
    private boolean shutdownGlCompleted;
    private volatile boolean shutdownSourceDetached;
    private final AtomicBoolean shutdownGlScheduled = new AtomicBoolean();
    private Miuix307PassBlurBridge.Binding lastLoggedMismatchBinding;
    private int lastLoggedMismatchLayer = -1;
    private int lastLoggedMismatchSequence = -1;
    private boolean pendingRejectionLogged;

    private EGLDisplay eglDisplay = EGL14.EGL_NO_DISPLAY;
    private EGLConfig eglConfig;
    private EGLContext eglContext = EGL14.EGL_NO_CONTEXT;
    private EGLSurface eglPbufferSurface = EGL14.EGL_NO_SURFACE;
    private EGLSurface currentEglSurface = EGL14.EGL_NO_SURFACE;
    private int normalizeProgram;
    private int normalizePositionLocation = -1;
    private int normalizeUvLocation = -1;
    private int normalizeTextureLocation = -1;
    private int normalizeTexMatrixLocation = -1;
    private int normalizeConfigRotLocation = -1;
    private int normalizeValidDockRectLocation = -1;
    private int normalizeBackdropRectLocation = -1;
    private int oesTexture;
    private int normalizedTexture;
    private int normalizedFramebuffer;
    private int normalizedWidth;
    private int normalizedHeight;

    RootPassBlurBackend(
            View authoritativeRoot,
            PassBlurBindRequest bindRequest,
            int physicalScalePercent,
            int renderFps,
            Consumer consumer,
            String renderThreadName) {
        if (authoritativeRoot == null) {
            throw new IllegalArgumentException("authoritativeRoot == null");
        }
        if (bindRequest == null || bindRequest.host() != authoritativeRoot) {
            throw new IllegalArgumentException("bind request must target authoritative root");
        }
        rootRef = new WeakReference<>(authoritativeRoot);
        this.bindRequest = bindRequest;
        this.consumer = consumer;
        logicalWidth = Math.max(0, authoritativeRoot.getWidth());
        logicalHeight = Math.max(0, authoritativeRoot.getHeight());
        this.physicalScalePercent = physicalScalePercent;
        this.renderFps = DisplayRefreshRatePolicy.clampRequestedFps(
                authoritativeRoot.getContext(), renderFps);
        sourceFrameGate = new PassBlurSourceFrameGate(this.renderFps);
        quadBuffer = ByteBuffer.allocateDirect(QUAD.length * Float.BYTES)
                .order(ByteOrder.nativeOrder()).asFloatBuffer();
        quadBuffer.put(QUAD).position(0);
        String threadName = renderThreadName != null && !renderThreadName.isEmpty()
                ? renderThreadName : "LiquidDock-RootPassBlur-EGL";
        renderThread = new HandlerThread(threadName);
        renderThread.start();
        renderHandler = new Handler(renderThread.getLooper());
        mainHandler = new Handler(authoritativeRoot.getContext().getMainLooper());

        postToRenderThread(() -> mainHandler.post(() -> {
            if (shuttingDown || rootRef.get() != authoritativeRoot) return;
            reconcileRoot();
            bindProducerWhenReady(0);
        }));
    }

    void requestFresh(long generation) {
        if (!state.requestFresh(generation) || shuttingDown) return;
        postToRenderThread(() -> {
            if (shuttingDown || state.requestedGeneration() != generation) return;
            // Render-queue barrier: source callbacks already queued before this request still carry
            // the previous generation and cannot authorize the new consumer generation.
            sourceGeneration = generation;
            mainHandler.post(() -> ensureBoundAndRefresh(generation));
        });
    }

    void setUpdatesEnabled(boolean enabled, String reason) {
        if (shuttingDown || state.isCapturedSourceRetired()) return;
        Miuix307PassBlurBridge.Binding current = binding;
        if (current == null || current.updatesEnabled == enabled) {
            return;
        }
        if (enabled) Miuix307PassBlurBridge.resumeUpdates(current);
        else Miuix307PassBlurBridge.pauseUpdates(current);
        MainHook.log(TAG + " updates=" + enabled + " reason=" + reason
                + " domain=" + bindRequest.domain());
    }

    boolean requestRebind(String reason) {
        if (shuttingDown || state.isShutdown()
                || state.isCapturedSourceRetired() || !renderThread.isAlive()) {
            MainHook.log(TAG + " producer rebind rejected reason=" + reason
                    + " cause=shutdown domain=" + bindRequest.domain());
            return false;
        }
        ZeroCopyProducerRecoveryState.Decision decision = state.requestRebind();
        if (!decision.accepted) {
            if (!pendingRejectionLogged) {
                pendingRejectionLogged = true;
                MainHook.log(TAG + " producer rebind pending reason=" + reason
                        + " domain=" + bindRequest.domain()
                        + " (duplicate requests suppressed)");
            }
            return false;
        }
        pendingRejectionLogged = false;
        long epoch = bindEpoch.incrementAndGet();
        state.onRebindScheduled(epoch);
        Miuix307PassBlurBridge.Binding old = binding;
        PassBlurDetachCoordinator.retire(old, () -> {
            if (binding == old) binding = null;
            if (shuttingDown || epoch != bindEpoch.get()) {
                state.onRebindAborted(epoch);
                return;
            }
            boolean queued = postToRenderThread(() -> {
                try {
                    if (shuttingDown || epoch != bindEpoch.get()) {
                        state.onRebindAborted(epoch);
                        return;
                    }
                    releaseInputProducerEndpointOnRenderThread(false);
                    if (shuttingDown || epoch != bindEpoch.get()) {
                        state.onRebindAborted(epoch);
                        return;
                    }
                    createInputProducer();
                    ZeroCopyProducerRecoveryState.Decision recreated = state.onProducerRecreated();
                    if (recreated.requestBind) mainHandler.post(() -> bindProducerWhenReady(0));
                    MainHook.log(TAG + " producer recreated after detach commit reason=" + reason
                            + " domain=" + bindRequest.domain());
                } catch (Throwable error) {
                    state.onRecreateFailed();
                    notifyTerminalFailure(error);
                }
            });
            if (!queued) {
                state.onRecreateFailed();
                notifyTerminalFailure(
                        new IllegalStateException("render queue rejected rebind after detach"));
            }
        });
        return true;
    }

    /** Shutdown must also await the compositor-bound producers from older generations. */
    private void scheduleShutdownGlCleanup() {
        if (!shutdownSourceDetached || !renderThread.isAlive()
                || !shutdownGlScheduled.compareAndSet(false, true)) return;
        boolean posted;
        try {
            posted = renderHandler.post(() -> {
                releaseGl();
                completeShutdownAfterGlRelease();
                renderThread.quitSafely();
            });
        } catch (Throwable error) {
            posted = false;
            MainHook.log(TAG + " render shutdown enqueue failed: " + error);
        }
        if (!posted) {
            shutdownGlScheduled.set(false);
            MainHook.log(TAG + " render shutdown enqueue rejected; resources retained");
        }
    }

    void setQuality(int physicalScalePercent, int renderFps) {
        if (shuttingDown || state.isCapturedSourceRetired()) return;
        View root = rootRef.get();
        int effectiveRenderFps = root != null
                ? DisplayRefreshRatePolicy.clampRequestedFps(root.getContext(), renderFps)
                : PassBlurQualityPolicy.renderFps(renderFps);
        boolean scaleChanged = this.physicalScalePercent != physicalScalePercent;
        boolean fpsChanged = this.renderFps != effectiveRenderFps;
        this.physicalScalePercent = physicalScalePercent;
        this.renderFps = effectiveRenderFps;
        if (fpsChanged) sourceFrameGate = new PassBlurSourceFrameGate(effectiveRenderFps);
        if (scaleChanged) {
            state.onQualityChanged();
            postToRenderThread(this::releaseNormalizedTarget);
        }
    }

    boolean hasFreshFrame(long generation) {
        return state.hasFreshFrame(generation);
    }

    boolean isRebindPending() {
        return state.isRebindPending();
    }

    boolean isActivationExhausted() {
        return state.isActivationExhausted();
    }

    boolean hasBinding() {
        return !shuttingDown && RootPassBlurEndpointBridge.isBindingValid(binding);
    }

    boolean postToRenderThread(Runnable runnable) {
        return postRenderTask(runnable, false);
    }

    boolean postUrgentToRenderThread(Runnable runnable) {
        return postRenderTask(runnable, true);
    }

    /**
     * Render-thread shutdown must never try to (re)allocate an EGL context in its
     * guarded preamble. An earlier EGL_BAD_ALLOC would otherwise swallow the cleanup
     * task itself and leave the native producer bound forever.
     */
    boolean postShutdownToRenderThread(Runnable cleanup) {
        if (cleanup == null || shuttingDown || !renderThread.isAlive()) return false;
        try {
            return renderHandler.post(() -> {
                try {
                    if (eglDisplay != EGL14.EGL_NO_DISPLAY
                            && eglContext != EGL14.EGL_NO_CONTEXT
                            && eglPbufferSurface != EGL14.EGL_NO_SURFACE) {
                        makePbufferCurrentUnchecked();
                    }
                    cleanup.run();
                } catch (Throwable error) {
                    MainHook.log(TAG + " render shutdown cleanup failed; retiring binding: " + error);
                    shutdown();
                }
            });
        } catch (Throwable error) {
            MainHook.log(TAG + " render shutdown enqueue failed: " + error);
            return false;
        }
    }

    private boolean postRenderTask(Runnable runnable, boolean urgent) {
        if (runnable == null || shuttingDown || !renderThread.isAlive()) return false;
        Runnable guarded = () -> {
            if (shuttingDown) return;
            try {
                ensureEglAndSource();
                makePbufferCurrentUnchecked();
            } catch (Throwable sourceError) {
                notifyTerminalFailure(sourceError);
                return;
            }
            try {
                runnable.run();
            } catch (Throwable callerError) {
                MainHook.log(TAG + " render-thread consumer task failed: " + callerError);
            }
        };
        try {
            return urgent
                    ? renderHandler.postAtFrontOfQueue(guarded)
                    : renderHandler.post(guarded);
        } catch (Throwable ignored) {
            return false;
        }
    }

    /**
     * Main-thread endpoint/geometry reconciliation. Returns true only for source geometry or
     * endpoint generation changes; caller-owned logical layout changes remain a domain concern.
     */
    boolean reconcileRoot() {
        if (shuttingDown || state.isCapturedSourceRetired()) return false;
        View root = rootRef.get();
        if (root == null || !root.isAttachedToWindow()) return false;
        RootPassBlurEndpointBridge.Endpoint endpoint = RootPassBlurEndpointBridge.inspect(root);
        if (endpoint == null || !endpoint.isValid()) return false;

        int nextLogicalWidth = root.getWidth();
        int nextLogicalHeight = root.getHeight();
        boolean logicalChanged = nextLogicalWidth > 0 && nextLogicalHeight > 0
                && (nextLogicalWidth != logicalWidth || nextLogicalHeight != logicalHeight);
        Miuix307PassBlurBridge.Binding current = binding;
        boolean endpointChanged = current != null
                && !RootPassBlurEndpointBridge.sameGeneration(current, endpoint);
        RootPassBlurContentRect nextContentRect = contentRect(endpoint);
        boolean sourceGeometryChanged = endpoint.bufferWidth != bufferWidth
                || endpoint.bufferHeight != bufferHeight
                || endpoint.rotation != rotation
                || !nextContentRect.sameAs(contentRect);

        if (nextLogicalWidth > 0) logicalWidth = nextLogicalWidth;
        if (nextLogicalHeight > 0) logicalHeight = nextLogicalHeight;
        bufferWidth = endpoint.bufferWidth;
        bufferHeight = endpoint.bufferHeight;
        rotation = endpoint.rotation;
        contentRect = nextContentRect;

        if (endpointChanged) {
            if (lastLoggedMismatchBinding != current
                    || lastLoggedMismatchLayer != endpoint.rootLayerId
                    || lastLoggedMismatchSequence != endpoint.surfaceSequenceId) {
                lastLoggedMismatchBinding = current;
                lastLoggedMismatchLayer = endpoint.rootLayerId;
                lastLoggedMismatchSequence = endpoint.surfaceSequenceId;
                MainHook.log(TAG + " endpoint generation changed old=" + current.rootName
                        + " oldLayerId=" + current.rootLayerId
                        + " newLayerId=" + endpoint.rootLayerId
                        + " oldSurfaceSeq=" + current.surfaceSequenceId
                        + " newSurfaceSeq=" + endpoint.surfaceSequenceId);
            }
            requestRebind("root-endpoint-changed");
            return true;
        }

        if (logicalChanged || sourceGeometryChanged) {
            state.onGeometryInvalidated();
            SurfaceTexture input = inputSurfaceTexture;
            if (input != null && endpoint.bufferWidth > 0 && endpoint.bufferHeight > 0) {
                postToRenderThread(() -> {
                    if (shuttingDown || input != inputSurfaceTexture) return;
                    input.setDefaultBufferSize(endpoint.bufferWidth, endpoint.bufferHeight);
                    releaseNormalizedTarget();
                });
            }
        }
        return sourceGeometryChanged;
    }

    int currentRotation() {
        return rotation;
    }

    int logicalWidth() {
        return logicalWidth;
    }

    int logicalHeight() {
        return logicalHeight;
    }

    boolean isShutdown() {
        return shuttingDown;
    }

    EGLSurface createWindowSurface(Surface surface) {
        requireRenderThread();
        if (surface == null) return EGL14.EGL_NO_SURFACE;
        ensureEglAndSource();
        EGLSurface result = EGL14.eglCreateWindowSurface(
                eglDisplay, eglConfig, surface, new int[]{EGL14.EGL_NONE}, 0);
        checkEgl("eglCreateWindowSurface", result != EGL14.EGL_NO_SURFACE);
        return result;
    }

    void destroyWindowSurface(EGLSurface surface) {
        requireRenderThread();
        if (surface == null || surface == EGL14.EGL_NO_SURFACE
                || eglDisplay == EGL14.EGL_NO_DISPLAY) return;
        if (currentEglSurface == surface && eglPbufferSurface != EGL14.EGL_NO_SURFACE) {
            makePbufferCurrentUnchecked();
        }
        EGL14.eglDestroySurface(eglDisplay, surface);
    }

    void makeCurrent(EGLSurface surface) {
        requireRenderThread();
        if (eglDisplay == EGL14.EGL_NO_DISPLAY || eglContext == EGL14.EGL_NO_CONTEXT
                || surface == null || surface == EGL14.EGL_NO_SURFACE) {
            throw new IllegalStateException("EGL surface unavailable");
        }
        if (currentEglSurface == surface) return;
        checkEgl("eglMakeCurrent", EGL14.eglMakeCurrent(
                eglDisplay, surface, surface, eglContext));
        currentEglSurface = surface;
    }

    void makePbufferCurrent() {
        requireRenderThread();
        makePbufferCurrentUnchecked();
    }

    /**
     * One-shot immutable export for an HWUI glass output. The GL texture is copied into an
     * AHardwareBuffer and completed before Bitmap/HWUI can observe it; this buffer is never
     * written again, so the producer/consumer pair has no reuse race.
     */
    Bitmap copyNormalizedFrameToHardwareBitmap(RootPassBlurFrame frame) {
        requireRenderThread();
        if (frame == null || frame.normalizedTextureId == 0
                || frame.normalizedTextureId != normalizedTexture
                || normalizedFramebuffer == 0
                || frame.physicalWidth != normalizedWidth
                || frame.physicalHeight != normalizedHeight) {
            throw new IllegalStateException("normalized frame is no longer current");
        }
        return copyTextureToHardwareBitmap(
                frame.normalizedTextureId, frame.physicalWidth, frame.physicalHeight);
    }

    /** One-shot immutable export for a prepared Prismal texture consumed by HWUI. */
    Bitmap copyTextureToHardwareBitmap(int sourceTextureId, int width, int height) {
        requireRenderThread();
        if (sourceTextureId <= 0 || width <= 0 || height <= 0) {
            throw new IllegalArgumentException("invalid probe texture dimensions");
        }
        makePbufferCurrentUnchecked();
        HardwareBuffer buffer = null;
        EGLImageKHR image = null;
        int texture = 0;
        int sourceFramebuffer = 0;
        int destinationFramebuffer = 0;
        int[] previousFramebuffer = new int[1];
        int[] previousViewport = new int[4];
        GLES20.glGetIntegerv(GLES20.GL_FRAMEBUFFER_BINDING, previousFramebuffer, 0);
        GLES20.glGetIntegerv(GLES20.GL_VIEWPORT, previousViewport, 0);
        try {
            buffer = HardwareBuffer.create(
                    width,
                    height,
                    HardwareBuffer.RGBA_8888,
                    1,
                    HardwareBuffer.USAGE_GPU_COLOR_OUTPUT
                            | HardwareBuffer.USAGE_GPU_SAMPLED_IMAGE);
            if (buffer == null) throw new IllegalStateException("HardwareBuffer allocation returned null");
            image = EGLExt.eglCreateImageFromHardwareBuffer(eglDisplay, buffer);
            if (image == null) throw new IllegalStateException("EGLImage import returned null");

            int[] handles = new int[1];
            GLES20.glGenTextures(1, handles, 0);
            texture = handles[0];
            GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, texture);
            EGLExt.glEGLImageTargetTexture2DOES(GLES20.GL_TEXTURE_2D, image);
            GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,
                    GLES20.GL_TEXTURE_MIN_FILTER, GLES20.GL_LINEAR);
            GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,
                    GLES20.GL_TEXTURE_MAG_FILTER, GLES20.GL_LINEAR);
            GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,
                    GLES20.GL_TEXTURE_WRAP_S, GLES20.GL_CLAMP_TO_EDGE);
            GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,
                    GLES20.GL_TEXTURE_WRAP_T, GLES20.GL_CLAMP_TO_EDGE);

            GLES20.glGenFramebuffers(1, handles, 0);
            destinationFramebuffer = handles[0];
            GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, destinationFramebuffer);
            GLES20.glFramebufferTexture2D(
                    GLES20.GL_FRAMEBUFFER,
                    GLES20.GL_COLOR_ATTACHMENT0,
                    GLES20.GL_TEXTURE_2D,
                    texture,
                    0);
            int status = GLES20.glCheckFramebufferStatus(GLES20.GL_FRAMEBUFFER);
            if (status != GLES20.GL_FRAMEBUFFER_COMPLETE) {
                throw new IllegalStateException("HardwareBuffer FBO status=0x"
                        + Integer.toHexString(status));
            }

            GLES20.glGenFramebuffers(1, handles, 0);
            sourceFramebuffer = handles[0];
            GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, sourceFramebuffer);
            GLES20.glFramebufferTexture2D(
                    GLES20.GL_FRAMEBUFFER,
                    GLES20.GL_COLOR_ATTACHMENT0,
                    GLES20.GL_TEXTURE_2D,
                    sourceTextureId,
                    0);
            status = GLES20.glCheckFramebufferStatus(GLES20.GL_FRAMEBUFFER);
            if (status != GLES20.GL_FRAMEBUFFER_COMPLETE) {
                throw new IllegalStateException("source texture FBO status=0x"
                        + Integer.toHexString(status));
            }

            GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, texture);
            GLES20.glCopyTexSubImage2D(
                    GLES20.GL_TEXTURE_2D, 0, 0, 0, 0, 0, width, height);
            GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, 0);
            GLES20.glFinish();
            int error = GLES20.glGetError();
            if (error != GLES20.GL_NO_ERROR) {
                throw new IllegalStateException("HardwareBuffer copy GL error=0x"
                        + Integer.toHexString(error));
            }

            Bitmap result = Bitmap.wrapHardwareBuffer(
                    buffer, ColorSpace.get(ColorSpace.Named.SRGB));
            if (result == null) throw new IllegalStateException("Bitmap.wrapHardwareBuffer returned null");
            return result;
        } finally {
            GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, previousFramebuffer[0]);
            GLES20.glViewport(previousViewport[0], previousViewport[1],
                    previousViewport[2], previousViewport[3]);
            GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, 0);
            if (sourceFramebuffer != 0) {
                GLES20.glDeleteFramebuffers(1, new int[]{sourceFramebuffer}, 0);
            }
            if (destinationFramebuffer != 0) {
                GLES20.glDeleteFramebuffers(1, new int[]{destinationFramebuffer}, 0);
            }
            if (texture != 0) GLES20.glDeleteTextures(1, new int[]{texture}, 0);
            if (image != null) EGLExt.eglDestroyImageKHR(eglDisplay, image);
            if (buffer != null) buffer.close();
        }
    }

    void swapBuffers(EGLSurface surface) {
        requireRenderThread();
        if (!EGL14.eglSwapBuffers(eglDisplay, surface)) {
            throw new IllegalStateException("eglSwapBuffers error=0x"
                    + Integer.toHexString(EGL14.eglGetError()));
        }
    }

    int maxTextureSize() {
        return maxTextureSize;
    }

    /**
     * The owner can defer destroying its independent WindowManager capture root until the
     * compositor has committed native detach and the render thread has released EGL.
     * Never invoke the callback on an unconfirmed detach: SF may still sample its producer.
     */
    void onShutdownComplete(Runnable callback) {
        if (callback == null) return;
        boolean alreadyComplete;
        synchronized (shutdownCompletionCallbacks) {
            alreadyComplete = shutdownGlCompleted;
            if (!alreadyComplete) shutdownCompletionCallbacks.add(callback);
        }
        if (alreadyComplete) dispatchShutdownCompletion(callback);
    }

    private void completeShutdownAfterGlRelease() {
        ArrayList<Runnable> completed;
        synchronized (shutdownCompletionCallbacks) {
            shutdownGlCompleted = true;
            completed = new ArrayList<>(shutdownCompletionCallbacks);
            shutdownCompletionCallbacks.clear();
        }
        for (Runnable callback : completed) dispatchShutdownCompletion(callback);
    }

    private void dispatchShutdownCompletion(Runnable callback) {
        try {
            if (!mainHandler.post(() -> {
                try { callback.run(); }
                catch (Throwable error) {
                    MainHook.log(TAG + " source window release after shutdown failed: " + error);
                }
            })) {
                MainHook.log(TAG + " source window release dispatch rejected after GL shutdown");
            }
        } catch (Throwable error) {
            MainHook.log(TAG + " source window release dispatch failed: " + error);
        }
    }

    void shutdown() {
        if (shuttingDown) return;
        shuttingDown = true;
        bindEpoch.incrementAndGet();
        state.onShutdown();
        Miuix307PassBlurBridge.Binding old = binding;
        PassBlurDetachCoordinator.retire(old, () -> {
            if (binding == old) binding = null;
            shutdownSourceDetached = true;
            scheduleShutdownGlCleanup();
        });
    }

    private void ensureBoundAndRefresh(long generation) {
        if (shuttingDown || state.isCapturedSourceRetired()
                || generation != state.requestedGeneration()) return;
        View root = rootRef.get();
        if (root == null || !root.isAttachedToWindow()) return;
        reconcileRoot();
        if (shuttingDown || generation != state.requestedGeneration()) return;
        Miuix307PassBlurBridge.Binding current = binding;
        if (current == null) {
            bindProducerWhenReady(0);
            return;
        }
        if (!RootPassBlurEndpointBridge.isBindingValid(current)) {
            requestRebind("fresh-request-invalid-binding");
            return;
        }
        Miuix307PassBlurBridge.resumeUpdates(current);
        root.postInvalidateOnAnimation();
    }

    private void ensureEglAndSource() {
        ensureEgl();
        makePbufferCurrentUnchecked();
        // Rendering frozen folder glass still queues work on this handler.
        // Do not recreate its SurfaceTexture/SurfaceControl producer after
        // the independent one-shot capture window has been destroyed.
        if (state.isCapturedSourceRetired()) return;
        if (normalizeProgram == 0) {
            normalizeProgram = createProgram(
                    Miuix307PassBlurShaders.QUAD_VERTEX,
                    Miuix307PassBlurShaders.OES_NORMALIZE_FRAGMENT);
            normalizePositionLocation = requireAttrib(normalizeProgram, "aPosition");
            normalizeUvLocation = requireAttrib(normalizeProgram, "aUv");
            normalizeTextureLocation = requireUniform(normalizeProgram, "uTexture");
            normalizeTexMatrixLocation = requireUniform(normalizeProgram, "uTexMatrix");
            normalizeConfigRotLocation = requireUniform(normalizeProgram, "uConfigRot");
            normalizeValidDockRectLocation = requireUniform(normalizeProgram, "uValidDockRect");
            normalizeBackdropRectLocation = requireUniform(normalizeProgram, "uBackdropRect");
            GLES20.glUseProgram(normalizeProgram);
            GLES20.glUniform1i(normalizeTextureLocation, 0);
        }
        if (oesTexture == 0 || inputSurfaceTexture == null || inputProducerSurface == null) {
            createInputProducer();
        }
        if (maxTextureSize <= 0) {
            int[] size = new int[1];
            GLES20.glGetIntegerv(GLES20.GL_MAX_TEXTURE_SIZE, size, 0);
            maxTextureSize = Math.max(1, size[0]);
        }
    }

    private void ensureEgl() {
        if (eglDisplay != EGL14.EGL_NO_DISPLAY && eglContext != EGL14.EGL_NO_CONTEXT
                && eglConfig != null && eglPbufferSurface != EGL14.EGL_NO_SURFACE) return;
        EGLDisplay display = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY);
        checkEgl("eglGetDisplay", display != EGL14.EGL_NO_DISPLAY);
        int[] version = new int[2];
        checkEgl("eglInitialize", EGL14.eglInitialize(display, version, 0, version, 1));
        int[] attrs = new int[]{
                EGL14.EGL_RED_SIZE, 8,
                EGL14.EGL_GREEN_SIZE, 8,
                EGL14.EGL_BLUE_SIZE, 8,
                EGL14.EGL_ALPHA_SIZE, 8,
                EGL14.EGL_RENDERABLE_TYPE, EGL14.EGL_OPENGL_ES2_BIT,
                EGL14.EGL_SURFACE_TYPE, EGL14.EGL_WINDOW_BIT | EGL14.EGL_PBUFFER_BIT,
                EGL14.EGL_NONE
        };
        EGLConfig[] configs = new EGLConfig[1];
        int[] count = new int[1];
        checkEgl("eglChooseConfig", EGL14.eglChooseConfig(
                display, attrs, 0, configs, 0, 1, count, 0) && count[0] > 0);
        EGLContext context = EGL14.eglCreateContext(
                display, configs[0], EGL14.EGL_NO_CONTEXT,
                new int[]{EGL14.EGL_CONTEXT_CLIENT_VERSION, 2, EGL14.EGL_NONE}, 0);
        checkEgl("eglCreateContext", context != EGL14.EGL_NO_CONTEXT);
        EGLSurface pbuffer = EGL14.eglCreatePbufferSurface(
                display, configs[0],
                new int[]{EGL14.EGL_WIDTH, 1, EGL14.EGL_HEIGHT, 1, EGL14.EGL_NONE}, 0);
        checkEgl("eglCreatePbufferSurface", pbuffer != EGL14.EGL_NO_SURFACE);
        eglDisplay = display;
        eglConfig = configs[0];
        eglContext = context;
        eglPbufferSurface = pbuffer;
    }

    private void createInputProducer() {
        requireRenderThread();
        makePbufferCurrentUnchecked();
        int[] textures = new int[1];
        GLES20.glGenTextures(1, textures, 0);
        oesTexture = textures[0];
        if (oesTexture == 0) throw new IllegalStateException("OES texture=0");
        GLES20.glBindTexture(GLES11Ext.GL_TEXTURE_EXTERNAL_OES, oesTexture);
        GLES20.glTexParameteri(GLES11Ext.GL_TEXTURE_EXTERNAL_OES,
                GLES20.GL_TEXTURE_MIN_FILTER, GLES20.GL_LINEAR);
        GLES20.glTexParameteri(GLES11Ext.GL_TEXTURE_EXTERNAL_OES,
                GLES20.GL_TEXTURE_MAG_FILTER, GLES20.GL_LINEAR);
        GLES20.glTexParameteri(GLES11Ext.GL_TEXTURE_EXTERNAL_OES,
                GLES20.GL_TEXTURE_WRAP_S, GLES20.GL_CLAMP_TO_EDGE);
        GLES20.glTexParameteri(GLES11Ext.GL_TEXTURE_EXTERNAL_OES,
                GLES20.GL_TEXTURE_WRAP_T, GLES20.GL_CLAMP_TO_EDGE);
        SurfaceTexture input = new SurfaceTexture(oesTexture);
        if (bufferWidth > 0 && bufferHeight > 0) input.setDefaultBufferSize(bufferWidth, bufferHeight);
        Surface producer = new Surface(input);
        inputSurfaceTexture = input;
        inputProducerSurface = producer;
        input.setOnFrameAvailableListener(this::onFrameAvailable, renderHandler);
        mainHandler.post(() -> bindProducerWhenReady(0));
    }

    private void onFrameAvailable(SurfaceTexture input) {
        if (shuttingDown || input == null || input != inputSurfaceTexture) return;
        Miuix307PassBlurBridge.renewForceRefresh(binding);
        long generation = sourceGeneration;
        PassBlurSourceFrameGate gate = sourceFrameGate;
        boolean shouldRender = generation >= 0L && (gate == null || gate.shouldSchedule(
                System.nanoTime(), renderedGeneration, generation));
        if (!shouldRender) {
            drainSourceFrameWithoutRender(input);
            return;
        }
        drainFreshFrame(input, generation);
    }

    private void drainSourceFrameWithoutRender(SurfaceTexture input) {
        if (shuttingDown || input == null || input != inputSurfaceTexture) return;
        try {
            makePbufferCurrentUnchecked();
            latchSourceFrame(input);
        } catch (Throwable error) {
            notifyTerminalFailure(error);
        }
    }

    private void drainFreshFrame(SurfaceTexture input, long generation) {
        if (shuttingDown || input == null || input != inputSurfaceTexture) return;
        try {
            makePbufferCurrentUnchecked();
            latchSourceFrame(input);
            if (generation < 0L || generation != sourceGeneration
                    || generation != state.requestedGeneration()) return;
            RootPassBlurFrame frame = normalizeFrame(generation);
            if (consumer != null) consumer.onFreshFrame(this, frame);
            if (generation == sourceGeneration && state.onFreshFrame(generation)) {
                renderedGeneration = generation;
            }
        } catch (Throwable error) {
            notifyTerminalFailure(error);
        }
    }

    private void latchSourceFrame(SurfaceTexture input) {
        input.updateTexImage();
        input.getTransformMatrix(textureMatrix);
    }

    private RootPassBlurFrame normalizeFrame(long generation) {
        PassBlurRenderDomain domain = PassBlurRenderDomain.resolve(
                Math.max(1, logicalWidth), Math.max(1, logicalHeight), physicalScalePercent);
        ensureNormalizedTarget(domain.renderWidth, domain.renderHeight);

        GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, normalizedFramebuffer);
        GLES20.glDisable(GLES20.GL_BLEND);
        GLES20.glDisable(GLES20.GL_SCISSOR_TEST);
        GLES20.glViewport(0, 0, normalizedWidth, normalizedHeight);
        // Full-screen normalization overwrites the complete target.
        GLES20.glUseProgram(normalizeProgram);
        bindQuad(normalizePositionLocation, normalizeUvLocation);
        GLES20.glActiveTexture(GLES20.GL_TEXTURE0);
        GLES20.glBindTexture(GLES11Ext.GL_TEXTURE_EXTERNAL_OES, oesTexture);
        GLES20.glUniformMatrix4fv(normalizeTexMatrixLocation,
                1, false, textureMatrix, 0);
        GLES20.glUniform1i(normalizeConfigRotLocation, rotation);
        GLES20.glUniform4f(normalizeValidDockRectLocation,
                0f, 0f, 1f, 1f);
        RootPassBlurContentRect rect = contentRect;
        GLES20.glUniform4f(normalizeBackdropRectLocation,
                rect.left, rect.bottom, rect.width, rect.height);
        GLES20.glDrawArrays(GLES20.GL_TRIANGLE_STRIP, 0, 4);
        unbindQuad(normalizePositionLocation, normalizeUvLocation);
        GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, 0);

        return new RootPassBlurFrame(
                generation,
                normalizedTexture,
                domain.logicalWidth,
                domain.logicalHeight,
                domain.renderWidth,
                domain.renderHeight,
                rotation,
                rect, inputSurfaceTexture.getTimestamp());
    }

    private void bindProducerWhenReady(int attempt) {
        if (shuttingDown || state.isCapturedSourceRetired() || binding != null) return;
        View root = rootRef.get();
        Surface producer = inputProducerSurface;
        SurfaceTexture input = inputSurfaceTexture;
        if (root == null || !root.isAttachedToWindow() || producer == null || input == null) {
            retryBind(attempt, true);
            return;
        }
        RootPassBlurEndpointBridge.Endpoint endpoint = RootPassBlurEndpointBridge.inspect(root);
        if (endpoint == null || !endpoint.isValid()) {
            retryBind(attempt, true);
            return;
        }
        logicalWidth = Math.max(1, root.getWidth());
        logicalHeight = Math.max(1, root.getHeight());
        bufferWidth = endpoint.bufferWidth;
        bufferHeight = endpoint.bufferHeight;
        rotation = endpoint.rotation;
        contentRect = contentRect(endpoint);
        long epoch = bindEpoch.get();
        postToRenderThread(() -> {
            if (shuttingDown || input != inputSurfaceTexture || epoch != bindEpoch.get()) return;
            input.setDefaultBufferSize(endpoint.bufferWidth, endpoint.bufferHeight);
            mainHandler.post(() -> finishBind(root, producer, endpoint, attempt, epoch));
        });
    }

    private void finishBind(
            View root,
            Surface producer,
            RootPassBlurEndpointBridge.Endpoint endpoint,
            int attempt,
            long epoch) {
        if (shuttingDown || state.isCapturedSourceRetired() || binding != null
                || producer != inputProducerSurface || epoch != bindEpoch.get()
                || rootRef.get() != root) return;
        Miuix307PassBlurBridge.Binding next = Miuix307PassBlurBridge.bind(bindRequest, producer);
        if (next == null) {
            if (PassBlurProducerSubmissionGate.wasSubmitted(producer)) {
                state.onBindExhausted();
                notifyTerminalFailure(new IllegalStateException(
                        "PassBlur bind failed after native producer submission; refusing reuse"));
                return;
            }
            RootPassBlurEndpointBridge.Endpoint currentEndpoint =
                    RootPassBlurEndpointBridge.inspect(root);
            boolean unavailable = currentEndpoint == null || !currentEndpoint.isValid();
            retryBind(attempt, unavailable);
            return;
        }
        if (!RootPassBlurEndpointBridge.sameGeneration(next, endpoint)) {
            // Keep the only reference to a generation-mismatched binding until confirmed
            // detach; a pending transaction must not race a new native bind on this producer.
            binding = next;
            PassBlurDetachCoordinator.retire(next, () -> {
                if (binding == next) binding = null;
                if (!shuttingDown && epoch == bindEpoch.get()) retryBind(attempt, true);
            });
            return;
        }
        binding = next;
        state.onBindSucceeded();
        MainHook.log(TAG + " bound root=" + next.rootName
                + " domain=" + bindRequest.domain()
                + " buffer=" + endpoint.bufferWidth + "x" + endpoint.bufferHeight
                + " rotation=" + endpoint.rotation);
        long generation = state.requestedGeneration();
        if (generation >= 0L) ensureBoundAndRefresh(generation);
    }

    private void retryBind(int attempt, boolean endpointUnavailable) {
        if (shuttingDown || state.isCapturedSourceRetired() || binding != null) return;
        if (attempt >= MAX_BIND_RETRY_FRAMES) {
            state.onBindExhausted();
            notifyTerminalFailure(new IllegalStateException("PassBlur bind exhausted"));
            return;
        }
        View root = rootRef.get();
        if (root != null) {
            long retryEpoch = bindEpoch.get();
            root.postOnAnimation(() -> {
                if (!shuttingDown && binding == null && retryEpoch == bindEpoch.get()) {
                    bindProducerWhenReady(attempt + 1);
                }
            });
        }
    }

    private RootPassBlurContentRect contentRect(RootPassBlurEndpointBridge.Endpoint endpoint) {
        return RootPassBlurContentRect.resolve(
                endpoint.surfaceWidth,
                endpoint.surfaceHeight,
                endpoint.insetLeft,
                endpoint.insetTop,
                endpoint.insetRight,
                endpoint.insetBottom);
    }

    private void ensureNormalizedTarget(int width, int height) {
        if (width <= 0 || height <= 0 || (maxTextureSize > 0
                && (width > maxTextureSize || height > maxTextureSize))) {
            throw new IllegalStateException("root PassBlur FBO size invalid " + width + "x" + height);
        }
        if (normalizedFramebuffer != 0 && normalizedWidth == width && normalizedHeight == height) return;
        releaseNormalizedTarget();
        normalizedTexture = createTexture2D(width, height);
        normalizedFramebuffer = createFramebuffer(normalizedTexture);
        normalizedWidth = width;
        normalizedHeight = height;
    }

    private void releaseNormalizedTarget() {
        requireRenderThread();
        if (normalizedFramebuffer != 0) {
            GLES20.glDeleteFramebuffers(1, new int[]{normalizedFramebuffer}, 0);
        }
        if (normalizedTexture != 0) {
            GLES20.glDeleteTextures(1, new int[]{normalizedTexture}, 0);
        }
        normalizedFramebuffer = 0;
        normalizedTexture = 0;
        normalizedWidth = 0;
        normalizedHeight = 0;
    }

    private void releaseInputProducerEndpointOnRenderThread(boolean keepNormalizedSnapshot) {
        requireRenderThread();
        Surface producer = inputProducerSurface;
        inputProducerSurface = null;
        SurfaceTexture input = inputSurfaceTexture;
        inputSurfaceTexture = null;
        if (input != null) {
            try { input.setOnFrameAvailableListener(null); } catch (Throwable ignored) {}
        }
        if (producer != null) {
            try { producer.release(); } catch (Throwable ignored) {}
        }
        if (input != null) {
            try { input.release(); } catch (Throwable ignored) {}
        }
        if (oesTexture != 0) {
            GLES20.glDeleteTextures(1, new int[]{oesTexture}, 0);
            oesTexture = 0;
        }
        if (!keepNormalizedSnapshot) releaseNormalizedTarget();
    }

    private void releaseGl() {
        try {
            if (eglDisplay != EGL14.EGL_NO_DISPLAY && eglPbufferSurface != EGL14.EGL_NO_SURFACE
                    && eglContext != EGL14.EGL_NO_CONTEXT) makePbufferCurrentUnchecked();
        } catch (Throwable ignored) {}
        try { releaseInputProducerEndpointOnRenderThread(false); } catch (Throwable ignored) {}
        if (normalizeProgram != 0) GLES20.glDeleteProgram(normalizeProgram);
        normalizeProgram = 0;
        normalizePositionLocation = normalizeUvLocation = normalizeTextureLocation = -1;
        normalizeTexMatrixLocation = normalizeConfigRotLocation = -1;
        normalizeValidDockRectLocation = normalizeBackdropRectLocation = -1;
        if (eglDisplay != EGL14.EGL_NO_DISPLAY) {
            try {
                EGL14.eglMakeCurrent(
                        eglDisplay, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_SURFACE,
                        EGL14.EGL_NO_CONTEXT);
            } catch (Throwable ignored) {}
        }
        currentEglSurface = EGL14.EGL_NO_SURFACE;
        if (eglDisplay != EGL14.EGL_NO_DISPLAY && eglPbufferSurface != EGL14.EGL_NO_SURFACE) {
            try { EGL14.eglDestroySurface(eglDisplay, eglPbufferSurface); } catch (Throwable ignored) {}
        }
        if (eglDisplay != EGL14.EGL_NO_DISPLAY && eglContext != EGL14.EGL_NO_CONTEXT) {
            try { EGL14.eglDestroyContext(eglDisplay, eglContext); } catch (Throwable ignored) {}
        }
        if (eglDisplay != EGL14.EGL_NO_DISPLAY) {
            try { EGL14.eglTerminate(eglDisplay); } catch (Throwable ignored) {}
        }
        eglPbufferSurface = EGL14.EGL_NO_SURFACE;
        eglContext = EGL14.EGL_NO_CONTEXT;
        eglDisplay = EGL14.EGL_NO_DISPLAY;
        eglConfig = null;
    }

    private void notifyTerminalFailure(Throwable error) {
        if (shuttingDown) return;
        state.onTerminalFailure();
        long generation = state.requestedGeneration();
        MainHook.log(TAG + " terminal source failure generation=" + generation
                + " domain=" + bindRequest.domain() + ": " + error);
        if (consumer != null) {
            mainHandler.post(() -> {
                if (shuttingDown) return;
                try { consumer.onTerminalFailure(generation, error); }
                catch (Throwable ignored) {}
            });
        }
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

    private static int createTexture2D(int width, int height) {
        int[] ids = new int[1];
        GLES20.glGenTextures(1, ids, 0);
        int texture = ids[0];
        if (texture == 0) throw new IllegalStateException("texture=0");
        GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, texture);
        GLES20.glTexImage2D(GLES20.GL_TEXTURE_2D, 0, GLES20.GL_RGBA,
                width, height, 0, GLES20.GL_RGBA, GLES20.GL_UNSIGNED_BYTE, null);
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,
                GLES20.GL_TEXTURE_MIN_FILTER, GLES20.GL_LINEAR);
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,
                GLES20.GL_TEXTURE_MAG_FILTER, GLES20.GL_LINEAR);
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,
                GLES20.GL_TEXTURE_WRAP_S, GLES20.GL_CLAMP_TO_EDGE);
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,
                GLES20.GL_TEXTURE_WRAP_T, GLES20.GL_CLAMP_TO_EDGE);
        return texture;
    }

    private static int createFramebuffer(int texture) {
        int[] ids = new int[1];
        GLES20.glGenFramebuffers(1, ids, 0);
        GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, ids[0]);
        GLES20.glFramebufferTexture2D(GLES20.GL_FRAMEBUFFER, GLES20.GL_COLOR_ATTACHMENT0,
                GLES20.GL_TEXTURE_2D, texture, 0);
        int status = GLES20.glCheckFramebufferStatus(GLES20.GL_FRAMEBUFFER);
        GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, 0);
        if (status != GLES20.GL_FRAMEBUFFER_COMPLETE) {
            throw new IllegalStateException("framebuffer incomplete=0x"
                    + Integer.toHexString(status));
        }
        return ids[0];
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

    private static int requireAttrib(int program, String name) {
        int location = GLES20.glGetAttribLocation(program, name);
        if (location < 0) throw new IllegalStateException("missing attribute " + name);
        return location;
    }

    private void requireRenderThread() {
        if (Thread.currentThread() != renderThread) {
            throw new IllegalStateException("root PassBlur GL access outside render thread");
        }
    }

    private void makePbufferCurrentUnchecked() {
        if (eglDisplay == EGL14.EGL_NO_DISPLAY || eglContext == EGL14.EGL_NO_CONTEXT
                || eglPbufferSurface == EGL14.EGL_NO_SURFACE) {
            throw new IllegalStateException("EGL pbuffer unavailable");
        }
        if (currentEglSurface == eglPbufferSurface) return;
        checkEgl("eglMakeCurrent", EGL14.eglMakeCurrent(
                eglDisplay, eglPbufferSurface, eglPbufferSurface, eglContext));
        currentEglSurface = eglPbufferSurface;
    }

    private static void checkEgl(String stage, boolean ok) {
        if (!ok) throw new IllegalStateException(stage + " error=0x"
                + Integer.toHexString(EGL14.eglGetError()));
    }
}
