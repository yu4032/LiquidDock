package com.hellovoid.liquiddock;

import android.graphics.SurfaceTexture;
import android.opengl.EGL14;
import android.opengl.EGLConfig;
import android.opengl.EGLContext;
import android.opengl.EGLDisplay;
import android.opengl.EGLSurface;
import android.opengl.GLES11Ext;
import android.opengl.GLES20;
import android.os.Handler;
import android.os.HandlerThread;
import android.view.Surface;
import android.view.View;

import com.hellovoid.prismal.PrismalGeometry;
import com.hellovoid.prismal.PrismalHighlightProfile;
import com.hellovoid.prismal.PrismalInteractionState;
import com.hellovoid.prismal.PrismalParams;
import com.hellovoid.prismal.PrismalRenderer;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;

/**
 * 通知栈 / 控制中心的原生 PassBlur → Prismal 会话（Launcher 同款接管方式）。
 *
 * <p>流程与 {@code LauncherGlassSession} 一致：把通知栈 ViewRoot 的 PassBlur producer 绑到自己的
 * {@link SurfaceTexture}，每帧把 OES 纹理规范化成整窗 RGBA，再由 Prismal 在一个 framebuffer 里
 * 按屏幕坐标画 N 个卡片节点，最后合成到一块透明 TextureView 叠加层。全程 GPU，无回读、无抓屏。
 */
final class SystemUiNotificationGlassSession {
    private static final String TAG = "[DC][NotifGlass]";
    private static final float[] QUAD = new float[]{
            -1f, -1f, 0f, 0f,
             1f, -1f, 1f, 0f,
            -1f,  1f, 0f, 1f,
             1f,  1f, 1f, 1f
    };

    private static volatile SystemUiNotificationGlassSession active;

    static boolean isActive() {
        SystemUiNotificationGlassSession session = active;
        return session != null && !session.shuttingDown && session.firstFramePresented;
    }

    private final View host;
    private final View sourceRoot;
    private final RootPassBlurEndpointBridge.Endpoint endpoint;
    private final RootPassBlurContentRect contentRect;
    private final PrismalParams params;
    private final PrismalHighlightProfile highlights;
    private final PassBlurFrameRateLimiter frameLimiter;
    private final Handler mainHandler;
    private final HandlerThread renderThread;
    private final Handler renderHandler;
    private final FloatBuffer quadBuffer;
    private final float[] textureMatrix = new float[16];

    private EGLDisplay eglDisplay = EGL14.EGL_NO_DISPLAY;
    private EGLContext eglContext = EGL14.EGL_NO_CONTEXT;
    private EGLConfig eglConfig;
    private EGLSurface pbuffer = EGL14.EGL_NO_SURFACE;
    private final java.util.LinkedHashMap<android.view.View, CardOutput> outputs =
            new java.util.LinkedHashMap<>();

    /** 一张卡片自己的输出面：嵌在 NotificationBackgroundView 内部，和原生玻璃同层。 */
    /** 原生 42 参数里没有 Prismal 的 backdrop 缩放语义，映射出来的偏差会把玻璃后的
     *  背景放大/缩小；这里锁成 1:1，玻璃透出的画面才是原尺寸。 */
    private static PrismalParams tune(PrismalParams in) {
        PrismalParams.Builder b = PrismalParams.builder(in);
        b.backdropScaleX = 1f;
        b.backdropScaleY = 1f;
        b.parallaxScale = 0f;
        return b.build();
    }

    private static final class CardOutput {
        Surface surface;
        EGLSurface egl = EGL14.EGL_NO_SURFACE;
        int width;
        int height;
    }
    private SurfaceTexture inputTexture;
    private Surface inputProducerSurface;
    private Miuix307PassBlurBridge.Binding binding;
    private int oesTexture;
    private int normalizedTexture;
    private int normalizedFramebuffer;
    private int normalizedW, normalizedH;
    private PrismalRenderer prismalRenderer;
    private int normalizeProgram;
    private int normalizePosition = -1;
    private int normalizeUv = -1;
    private int normalizeTexLocation = -1;
    private int normalizeMatrixLocation = -1;
    private int normalizeRectLocation = -1;
    private int normalizeRotLocation = -1;
    private int normalizeDockLocation = -1;
    private int compositeProgram;
    private int compositePosition = -1;
    private int compositeUv = -1;
    private int compositeTexture = -1;
    private int compositeCrop = -1;

    private volatile int width, height;
    private volatile int originX, originY;
    private static final long FIRST_FRAME_TIMEOUT_MS = 6000L;
    private volatile boolean shuttingDown;
    private boolean bound;
    private volatile boolean firstFramePresented;
    private int presentedFrames;

    SystemUiNotificationGlassSession(View host, View sourceRoot, LiquidDockConfig.Glass glass) {
        if (host == null || sourceRoot == null) throw new IllegalArgumentException("view == null");
        RootPassBlurEndpointBridge.Endpoint resolved =
                RootPassBlurEndpointBridge.inspect(sourceRoot);
        if (resolved == null || !resolved.isValid()) {
            throw new IllegalStateException("no PassBlur endpoint on notification root");
        }
        this.host = host;
        this.sourceRoot = sourceRoot;
        endpoint = resolved;
        contentRect = RootPassBlurContentRect.resolve(
                endpoint.surfaceWidth, endpoint.surfaceHeight,
                endpoint.insetLeft, endpoint.insetTop, endpoint.insetRight, endpoint.insetBottom);
        float density = host.getResources().getDisplayMetrics().density;
        Miuix307PrismalMaterial.Params optical = glass != null
                ? Miuix307PrismalMaterial.fromConfig(glass, density)
                : Miuix307PrismalMaterial.defaults(density);
        params = tune(Miuix307PrismalAdapter.toPortable(optical));
        highlights = glass != null ? glass.largeSurfaceHighlightProfile
                : PrismalHighlightProfile.ALL_ENABLED;
        frameLimiter = new PassBlurFrameRateLimiter(DisplayRefreshRatePolicy.clampRequestedFps(
                host.getContext(), glass != null
                        ? glass.passBlurRenderFps : PassBlurQualityPolicy.DEFAULT_RENDER_FPS));
        mainHandler = new Handler(host.getContext().getMainLooper());
        renderThread = new HandlerThread("LiquidDock-NotifGlass-Prismal");
        renderThread.start();
        renderHandler = new Handler(renderThread.getLooper());
        quadBuffer = ByteBuffer.allocateDirect(QUAD.length * Float.BYTES)
                .order(ByteOrder.nativeOrder()).asFloatBuffer();
        quadBuffer.put(QUAD).position(0);
    }

    void setOrigin(int x, int y) {
        originX = x;
        originY = y;
    }

    void start(int w, int h) {
        width = Math.max(1, w);
        height = Math.max(1, h);
        renderHandler.post(() -> {
            if (shuttingDown) return;
            try {
                ensureEgl();
                ensureSource();
                mainHandler.post(this::bindSource);
            } catch (Throwable error) {
                fail("start", error);
            }
        });
    }

    void attachCardOutput(final android.view.View card, final Surface surface,
                          final int w, final int h) {
        if (card == null || surface == null || shuttingDown) {
            if (surface != null) surface.release();
            return;
        }
        boolean queued;
        try {
            queued = renderHandler.post(() -> {
                if (shuttingDown) { surface.release(); return; }
                try {
                    ensureEgl();
                    CardOutput output = new CardOutput();
                    output.surface = surface;
                    output.width = Math.max(1, w);
                    output.height = Math.max(1, h);
                    output.egl = EGL14.eglCreateWindowSurface(eglDisplay, eglConfig, surface,
                            new int[]{EGL14.EGL_NONE}, 0);
                    checkEgl("eglCreateWindowSurface(card)", output.egl != EGL14.EGL_NO_SURFACE);
                    CardOutput previous = outputs.put(card, output);
                    if (previous != null) destroyOutput(previous);
                    NotifGlassDiag.log("card output " + output.width + "x" + output.height
                            + " total=" + outputs.size());
                    render();
                } catch (Throwable error) {
                    try { surface.release(); } catch (Throwable ignored) { }
                    NotifGlassDiag.log("card output failed", error);
                }
            });
        } catch (Throwable error) {
            queued = false;
        }
        if (!queued) { try { surface.release(); } catch (Throwable ignored) { } }
    }

    void resizeCardOutput(final android.view.View card, int w, int h) {
        final int width = Math.max(1, w), height = Math.max(1, h);
        try {
            renderHandler.post(() -> {
                CardOutput output = outputs.get(card);
                if (output == null || shuttingDown) return;
                output.width = width;
                output.height = height;
            });
        } catch (Throwable ignored) { }
    }

    void detachCardOutput(final android.view.View card, Surface surface) {
        try {
            renderHandler.post(() -> {
                CardOutput output = outputs.get(card);
                if (output != null && (surface == null || output.surface == surface)) {
                    outputs.remove(card);
                    destroyOutput(output);
                } else if (surface != null) {
                    surface.release();
                }
            });
        } catch (Throwable error) {
            if (surface != null) try { surface.release(); } catch (Throwable ignored) { }
        }
    }

    private void destroyOutput(CardOutput output) {
        if (output.egl != EGL14.EGL_NO_SURFACE) {
            EGL14.eglMakeCurrent(eglDisplay, pbuffer, pbuffer, eglContext);
            EGL14.eglDestroySurface(eglDisplay, output.egl);
            output.egl = EGL14.EGL_NO_SURFACE;
        }
        if (output.surface != null) {
            try { output.surface.release(); } catch (Throwable ignored) { }
            output.surface = null;
        }
    }

    /** 下拉展开：端点可能重建，未绑定时补绑；绑定有效就不再动它。 */
    void onShadeShown() {
        mainHandler.post(() -> {
            if (shuttingDown || bound) return;
            bindSource();
        });
    }

    /** 几何变了就重画：复用上一帧的规范化纹理。 */
    void requestFrame() {
        if (shuttingDown) return;
        if (!frameLimiter.shouldSchedule(System.nanoTime(), false)) return;
        Miuix307PassBlurBridge.Binding current = binding;
        if (current != null) {
            try { Miuix307PassBlurBridge.renewForceRefresh(current); } catch (Throwable ignored) { }
        }
        try {
            renderHandler.post(() -> {
                if (shuttingDown || normalizedTexture == 0) return;
                try {
                    makePbufferCurrent();
                    render();
                } catch (Throwable error) {
                    fail("requestFrame", error);
                }
            });
        } catch (Throwable ignored) { }
    }

    void shutdown() {
        if (shuttingDown) return;
        shuttingDown = true;
        if (active == this) active = null;
        SystemUiNotificationGlassHook.onSessionInactive();
        SystemUiNotificationGlassHook.onSessionClosed();
        try {
            mainHandler.post(this::unbindSource);
        } catch (Throwable ignored) { }
        try {
            renderHandler.postDelayed(() -> {
                releaseOutput();
                releaseSource();
                releaseNormalized();
                prismalRenderer = null;
                if (eglDisplay != EGL14.EGL_NO_DISPLAY) {
                    EGL14.eglMakeCurrent(eglDisplay, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_SURFACE,
                            EGL14.EGL_NO_CONTEXT);
                    if (pbuffer != EGL14.EGL_NO_SURFACE) EGL14.eglDestroySurface(eglDisplay, pbuffer);
                    if (eglContext != EGL14.EGL_NO_CONTEXT) EGL14.eglDestroyContext(eglDisplay, eglContext);
                    EGL14.eglTerminate(eglDisplay);
                }
                eglDisplay = EGL14.EGL_NO_DISPLAY;
                eglContext = EGL14.EGL_NO_CONTEXT;
                pbuffer = EGL14.EGL_NO_SURFACE;
            }, 800L);
            renderThread.quitSafely();
        } catch (Throwable ignored) { }
    }

    // ------------------------------------------------------------------ 绑定

    private void bindSource() {
        if (shuttingDown || bound || inputProducerSurface == null) return;
        if (!sourceRoot.isAttachedToWindow() || !endpoint.rootSurface.isValid()) return;
        try {
            Miuix307PassBlurBridge.Binding next = Miuix307PassBlurBridge.bind(
                    PassBlurBindRequest.systemUiNotification(sourceRoot), inputProducerSurface);
            if (next == null) {
                fail("producer bind unavailable", null);
                return;
            }
            binding = next;
            bound = true;
            // 关键：只绑 surface 不够，SF 不会主动投递。必须打开该窗口的 pass-blur 开关
            // （MIUI 自己的 ShadeBlendBlurControllerImpl$BlurProvider.setPassBlur 做的就是这件事）。
            mainHandler.post(() -> setPassWindowBlur(true));
            scheduleFrameWatchdog(0);
            NotifGlassDiag.log( "notif glass producer bound layer="
                    + endpoint.rootLayerId + " seq=" + endpoint.surfaceSequenceId
                    + " " + endpoint.surfaceWidth + "x" + endpoint.surfaceHeight);
        } catch (Throwable error) {
            fail("bind", error);
        }
    }

    private void scheduleFrameWatchdog(final int attempt) {
        renderHandler.postDelayed(() -> {
            if (shuttingDown || firstFramePresented || frameCallbacks > 0) return;
            if (attempt < 2) {
                NotifGlassDiag.log( "notif glass no frame, rebind attempt="
                        + (attempt + 1));
                mainHandler.post(() -> {
                    unbindSource();
                    bindSource();
                });
                return;
            }
            NotifGlassDiag.log( "notif glass watchdog gave up after "
                    + (attempt + 1) + " attempts");
            fail("watchdog", null);
        }, FIRST_FRAME_TIMEOUT_MS);
    }

    /** 解绑并等 detach 提交后再绑；老 surface 被新的一代替换时必须走这条。 */
    private void unbindForRebind() {
        Miuix307PassBlurBridge.Binding current = binding;
        binding = null;
        bound = false;
        if (current == null) {
            bindSource();
            return;
        }
        try {
            boolean released = Miuix307PassBlurBridge.tryUnbind(current,
                    () -> mainHandler.post(this::bindSource));
            if (released) mainHandler.post(this::bindSource);
        } catch (Throwable error) {
            Api101Bridge.log(TAG + " rebind unbind failed", error);
            mainHandler.postDelayed(this::bindSource, 300);
        }
    }

    /** 走和 handle-menu 相同的原生材质路径：enabled + blurMode + radius + viewBlurMode。 */
    private void setPassWindowBlur(boolean enabled) {
        boolean ok;
        if (enabled) {
            ok = MiBlurBridge.applyPassWindowBlur(host, 48);
        } else {
            MiBlurBridge.clearPassWindowBlur(host);
            ok = true;
        }
        NotifGlassDiag.log("notif glass passWindowBlur=" + enabled + " ok=" + ok
                + " state=" + MiBlurBridge.getPassWindowBlurEnabled(host));
    }

    private void unbindSource() {
        setPassWindowBlur(false);
        Miuix307PassBlurBridge.Binding current = binding;
        if (current == null) { bound = false; return; }
        try {
            if (Miuix307PassBlurBridge.tryUnbind(current)) bound = false;
        } catch (Throwable error) {
            Api101Bridge.log(TAG + " unbind failed", error);
        }
    }

    private void ensureSource() {
        makePbufferCurrent();
        oesTexture = createOesTexture();
        inputTexture = new SurfaceTexture(oesTexture);
        inputTexture.setDefaultBufferSize(
                Math.max(1, endpoint.bufferWidth), Math.max(1, endpoint.bufferHeight));
        inputProducerSurface = new Surface(inputTexture);
        inputTexture.setOnFrameAvailableListener(this::onFrameAvailable, renderHandler);
    }

    private void releaseSource() {
        if (inputTexture != null) {
            try { inputTexture.release(); } catch (Throwable ignored) { }
            inputTexture = null;
        }
        if (inputProducerSurface != null) {
            try { inputProducerSurface.release(); } catch (Throwable ignored) { }
            inputProducerSurface = null;
        }
        if (oesTexture != 0) {
            try { GLES20.glDeleteTextures(1, new int[]{oesTexture}, 0); } catch (Throwable ignored) { }
            oesTexture = 0;
        }
    }

    // ------------------------------------------------------------------ 每帧

    private int frameCallbacks;
    private int clearPresented;
    private int cropSamples;
    private int renderSkips;

    private void onFrameAvailable(SurfaceTexture texture) {
        if (shuttingDown || texture == null || texture != inputTexture) return;
        if (frameCallbacks++ < 3) NotifGlassDiag.log("notif glass frame callback #" + frameCallbacks);
        try {
            makePbufferCurrent();
            texture.updateTexImage();
            texture.getTransformMatrix(textureMatrix);
            if (!frameLimiter.shouldSchedule(System.nanoTime(), false)) return;
            ensureRenderResources();
            normalizeBackdrop();
            render();
        } catch (Throwable error) {
            fail("frame", error);
        }
    }

    private void normalizeBackdrop() {
        // 纹理是"整窗"的：叠加层只是窗口里的一块，比例不能拿叠加层尺寸去压
        int nw = Math.max(1, endpoint.surfaceWidth);
        int nh = Math.max(1, endpoint.surfaceHeight);
        ensureNormalizedTarget(nw, nh);
        GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, normalizedFramebuffer);
        GLES20.glViewport(0, 0, nw, nh);
        GLES20.glDisable(GLES20.GL_BLEND);
        GLES20.glDisable(GLES20.GL_SCISSOR_TEST);
        GLES20.glClearColor(0f, 0f, 0f, 0f);
        GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT);
        GLES20.glUseProgram(normalizeProgram);
        bindQuad(normalizePosition, normalizeUv);
        GLES20.glActiveTexture(GLES20.GL_TEXTURE0);
        GLES20.glBindTexture(GLES11Ext.GL_TEXTURE_EXTERNAL_OES, oesTexture);
        GLES20.glUniformMatrix4fv(normalizeMatrixLocation, 1, false, textureMatrix, 0);
        GLES20.glUniform4f(normalizeRectLocation,
                contentRect.left, contentRect.bottom, contentRect.width, contentRect.height);
        GLES20.glUniform1i(normalizeRotLocation, endpoint.rotation);
        GLES20.glUniform4f(normalizeDockLocation, 0f, 0f, 1f, 1f);
        GLES20.glDrawArrays(GLES20.GL_TRIANGLE_STRIP, 0, 4);
        unbindQuad(normalizePosition, normalizeUv);
        GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, 0);
    }

    private void render() {
        if (shuttingDown || normalizedTexture == 0) {
            if (renderSkips++ < 3) NotifGlassDiag.log("render skipped norm=" + normalizedTexture);
            return;
        }
        java.util.List<SystemUiNotificationGlassNodes.Node> nodes =
                SystemUiNotificationGlassNodes.snapshot();
        if (!firstFramePresented) {
            firstFramePresented = true;
            if (active == null) active = this;
            NotifGlassDiag.log("first frame " + width + "x" + height + " nodes=" + nodes.size());
            SystemUiNotificationGlassHook.onSessionActive();
        }
        if (outputs.isEmpty()) {
            clearOutput();
            return;
        }
        // 单一来源几何：每帧从系统几何取一次，绘制与裁剪共用，滚动时不会两套数据错帧
        java.util.ArrayList<android.view.View> cards = new java.util.ArrayList<>();
        java.util.ArrayList<float[]> rects = new java.util.ArrayList<>();
        for (android.view.View card : outputs.keySet()) {
            float[] rect = cardRect(card);
            if (rect == null) continue;
            cards.add(card);
            rects.add(rect);
        }
        if (rects.isEmpty()) {
            clearOutput();
            return;
        }
        makePbufferCurrent();
        prismalRenderer.prepareBackdrop(normalizedTexture,
                Math.max(1, endpoint.surfaceWidth), Math.max(1, endpoint.surfaceHeight),
                width, height, params);
        prismalRenderer.beginGlassFrame();
        for (int i = 0; i < cards.size(); i++) {
            float[] rect = rects.get(i);
            float[] radii = radiiOf(cards.get(i));
            prismalRenderer.drawGlass(new PrismalGeometry(width, height,
                            rect[0] + rect[2] * 0.5f, rect[1] + rect[3] * 0.5f,
                            rect[2], rect[3],
                            radii[0], radii[1], radii[2], radii[3]),
                    params, highlights, PrismalInteractionState.IDLE);
        }
        for (int i = 0; i < cards.size(); i++) {
            CardOutput output = outputs.get(cards.get(i));
            if (output == null || output.egl == EGL14.EGL_NO_SURFACE) continue;
            float[] rect = rects.get(i);
            checkEgl("eglMakeCurrent(card)", EGL14.eglMakeCurrent(
                    eglDisplay, output.egl, output.egl, eglContext));
            GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, 0);
            GLES20.glViewport(0, 0, output.width, output.height);
            GLES20.glDisable(GLES20.GL_BLEND);
            GLES20.glDisable(GLES20.GL_SCISSOR_TEST);
            GLES20.glClearColor(0f, 0f, 0f, 0f);
            GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT);
            GLES20.glUseProgram(compositeProgram);
            bindQuad(compositePosition, compositeUv);
            GLES20.glActiveTexture(GLES20.GL_TEXTURE0);
            GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, prismalRenderer.outputTexture());
            GLES20.glUniform4f(compositeCrop, rect[0] / width,
                    (height - rect[1] - rect[3]) / height, rect[2] / width, rect[3] / height);
            GLES20.glDrawArrays(GLES20.GL_TRIANGLE_STRIP, 0, 4);
            unbindQuad(compositePosition, compositeUv);
            EGL14.eglSwapBuffers(eglDisplay, output.egl);
        }
        if (presentedFrames++ % 240 == 0) {
            NotifGlassDiag.log("frames=" + presentedFrames + " nodes=" + nodes.size()
                    + " outputs=" + outputs.size());
        }
    }

    /** 卡片在窗口内的绘制矩形；系统几何拿不到时退回 View 自己的矩形，避免整卡透明。 */
    private float[] cardRect(android.view.View card) {
        if (card == null) return null;
        // 固定用卡片自身在窗口里的矩形：它是连续变化的，不会因为裁剪量逐帧跳变而抖动。
        int w = card.getWidth(), h = card.getHeight();
        if (w <= 0 || h <= 0) return null;
        // 关键：用窗口（根视图）坐标，不是屏幕坐标。进入多任务后窗口整体缩放，
        // 屏幕坐标会缩小而背景纹理仍是整窗尺寸，玻璃透出的背景就会显得异常大。
        // 卡片自己带着窗口变换，缩放交给视图树，这里只负责根坐标系里的矩形。
        int[] location = new int[2];
        card.getLocationInWindow(location);
        return new float[]{location[0], location[1], w, h};
    }

    /** 圆角：原生 mCornerRadii 在该版本是相对短边的比例，≤1 按比例、>1 按像素。 */
    private static float[] radiiOf(android.view.View card) {
        float[] r = SystemUiGlassCardDrawable.readRadii(card);
        float max = Math.max(Math.max(r[0], r[2]), Math.max(r[4], r[6]));
        float unit = (max > 0f && max <= 1f)
                ? Math.min(card.getWidth(), card.getHeight()) : 1f;
        if (unit <= 0f) unit = 1f;
        return new float[]{r[0] * unit, r[2] * unit, r[4] * unit, r[6] * unit};
    }

    /** 卡片在窗口内的归一化裁剪区。 */
    private float[] cropOf(android.view.View card) {
        if (card == null || width <= 0 || height <= 0) return null;
        android.graphics.Rect local = SystemUiGlassGeometry.resolve(card);
        if (local.width() <= 0 || local.height() <= 0) return null;
        float[] mapped = SystemUiGlassGeometry.toScreen(card, local);
        // uCropRect = (offsetX, offsetY, scaleX, scaleY)：uv = xy + vUv * zw。
        // GL 纹理 v 轴向上，屏幕 y 向下，所以纵向要翻转。
        float x = mapped[0], y = mapped[1], w = mapped[2], h = mapped[3];
        return new float[]{x / width, (height - y - h) / height, w / width, h / height};
    }

    /** 清空所有卡片输出，卡片消失后不留残影。 */
    private void clearOutput() {
        for (CardOutput output : new java.util.ArrayList<>(outputs.values())) {
            if (output.egl == EGL14.EGL_NO_SURFACE) continue;
            EGL14.eglMakeCurrent(eglDisplay, output.egl, output.egl, eglContext);
            GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, 0);
            GLES20.glViewport(0, 0, output.width, output.height);
            GLES20.glClearColor(0f, 0f, 0f, 0f);
            GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT);
            EGL14.eglSwapBuffers(eglDisplay, output.egl);
        }
    }

    // ------------------------------------------------------------------ EGL/GL

    private void ensureEgl() {
        if (eglDisplay != EGL14.EGL_NO_DISPLAY && eglContext != EGL14.EGL_NO_CONTEXT
                && pbuffer != EGL14.EGL_NO_SURFACE) return;
        eglDisplay = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY);
        checkEgl("eglGetDisplay", eglDisplay != EGL14.EGL_NO_DISPLAY);
        int[] version = new int[2];
        checkEgl("eglInitialize", EGL14.eglInitialize(eglDisplay, version, 0, version, 1));
        int[] configAttrs = new int[]{
                EGL14.EGL_RED_SIZE, 8, EGL14.EGL_GREEN_SIZE, 8,
                EGL14.EGL_BLUE_SIZE, 8, EGL14.EGL_ALPHA_SIZE, 8,
                EGL14.EGL_RENDERABLE_TYPE, EGL14.EGL_OPENGL_ES2_BIT,
                EGL14.EGL_SURFACE_TYPE, EGL14.EGL_WINDOW_BIT | EGL14.EGL_PBUFFER_BIT,
                EGL14.EGL_NONE
        };
        EGLConfig[] configs = new EGLConfig[1];
        int[] count = new int[1];
        checkEgl("eglChooseConfig", EGL14.eglChooseConfig(
                eglDisplay, configAttrs, 0, configs, 0, 1, count, 0) && count[0] > 0);
        eglConfig = configs[0];
        eglContext = EGL14.eglCreateContext(eglDisplay, eglConfig, EGL14.EGL_NO_CONTEXT,
                new int[]{EGL14.EGL_CONTEXT_CLIENT_VERSION, 2, EGL14.EGL_NONE}, 0);
        checkEgl("eglCreateContext", eglContext != EGL14.EGL_NO_CONTEXT);
        pbuffer = EGL14.eglCreatePbufferSurface(eglDisplay, eglConfig,
                new int[]{EGL14.EGL_WIDTH, 1, EGL14.EGL_HEIGHT, 1, EGL14.EGL_NONE}, 0);
        checkEgl("eglCreatePbufferSurface", pbuffer != EGL14.EGL_NO_SURFACE);
        makePbufferCurrent();
    }

    private void ensureRenderResources() {
        makePbufferCurrent();
        if (normalizeProgram == 0) {
            normalizeProgram = createProgram(
                    Miuix307PassBlurShaders.QUAD_VERTEX, Miuix307PassBlurShaders.OES_NORMALIZE_FRAGMENT);
            normalizePosition = GLES20.glGetAttribLocation(normalizeProgram, "aPosition");
            normalizeUv = GLES20.glGetAttribLocation(normalizeProgram, "aUv");
            normalizeTexLocation = requireUniform(normalizeProgram, "uTexture");
            normalizeMatrixLocation = requireUniform(normalizeProgram, "uTexMatrix");
            normalizeRectLocation = requireUniform(normalizeProgram, "uBackdropRect");
            normalizeRotLocation = requireUniform(normalizeProgram, "uConfigRot");
            normalizeDockLocation = requireUniform(normalizeProgram, "uValidDockRect");
            GLES20.glUseProgram(normalizeProgram);
            GLES20.glUniform1i(normalizeTexLocation, 0);
        }
        if (compositeProgram == 0) {
            compositeProgram = createProgram(
                    Miuix307PassBlurShaders.QUAD_VERTEX, Miuix307PrismalCompositeShaders.FRAGMENT);
            compositePosition = GLES20.glGetAttribLocation(compositeProgram, "aPosition");
            compositeUv = GLES20.glGetAttribLocation(compositeProgram, "aUv");
            compositeTexture = requireUniform(compositeProgram, "uTexture");
            compositeCrop = requireUniform(compositeProgram, "uCropRect");
            GLES20.glUseProgram(compositeProgram);
            GLES20.glUniform1i(compositeTexture, 0);
        }
        if (prismalRenderer == null) prismalRenderer = new PrismalRenderer();
    }

    private void ensureNormalizedTarget(int w, int h) {
        if (normalizedFramebuffer != 0 && normalizedW == w && normalizedH == h) return;
        releaseNormalized();
        normalizedTexture = createTexture2d(w, h);
        normalizedFramebuffer = createFramebuffer(normalizedTexture);
        normalizedW = w;
        normalizedH = h;
    }

    private void releaseNormalized() {
        if (normalizedFramebuffer != 0) {
            GLES20.glDeleteFramebuffers(1, new int[]{normalizedFramebuffer}, 0);
            normalizedFramebuffer = 0;
        }
        if (normalizedTexture != 0) {
            GLES20.glDeleteTextures(1, new int[]{normalizedTexture}, 0);
            normalizedTexture = 0;
        }
    }

    private void releaseOutput() {
        for (CardOutput output : new java.util.ArrayList<>(outputs.values())) destroyOutput(output);
        outputs.clear();
    }

    private void makePbufferCurrent() {
        checkEgl("eglMakeCurrent(pbuffer)",
                EGL14.eglMakeCurrent(eglDisplay, pbuffer, pbuffer, eglContext));
    }

    private static int createOesTexture() {
        int[] tex = new int[1];
        GLES20.glGenTextures(1, tex, 0);
        GLES20.glBindTexture(GLES11Ext.GL_TEXTURE_EXTERNAL_OES, tex[0]);
        GLES20.glTexParameteri(GLES11Ext.GL_TEXTURE_EXTERNAL_OES,
                GLES20.GL_TEXTURE_MIN_FILTER, GLES20.GL_LINEAR);
        GLES20.glTexParameteri(GLES11Ext.GL_TEXTURE_EXTERNAL_OES,
                GLES20.GL_TEXTURE_MAG_FILTER, GLES20.GL_LINEAR);
        GLES20.glTexParameteri(GLES11Ext.GL_TEXTURE_EXTERNAL_OES,
                GLES20.GL_TEXTURE_WRAP_S, GLES20.GL_CLAMP_TO_EDGE);
        GLES20.glTexParameteri(GLES11Ext.GL_TEXTURE_EXTERNAL_OES,
                GLES20.GL_TEXTURE_WRAP_T, GLES20.GL_CLAMP_TO_EDGE);
        return tex[0];
    }

    private static int createTexture2d(int w, int h) {
        int[] tex = new int[1];
        GLES20.glGenTextures(1, tex, 0);
        GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, tex[0]);
        GLES20.glTexImage2D(GLES20.GL_TEXTURE_2D, 0, GLES20.GL_RGBA, w, h, 0,
                GLES20.GL_RGBA, GLES20.GL_UNSIGNED_BYTE, null);
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D, GLES20.GL_TEXTURE_MIN_FILTER, GLES20.GL_LINEAR);
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D, GLES20.GL_TEXTURE_MAG_FILTER, GLES20.GL_LINEAR);
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D, GLES20.GL_TEXTURE_WRAP_S, GLES20.GL_CLAMP_TO_EDGE);
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D, GLES20.GL_TEXTURE_WRAP_T, GLES20.GL_CLAMP_TO_EDGE);
        return tex[0];
    }

    private static int createFramebuffer(int texture) {
        int[] fbo = new int[1];
        GLES20.glGenFramebuffers(1, fbo, 0);
        GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, fbo[0]);
        GLES20.glFramebufferTexture2D(GLES20.GL_FRAMEBUFFER, GLES20.GL_COLOR_ATTACHMENT0,
                GLES20.GL_TEXTURE_2D, texture, 0);
        int status = GLES20.glCheckFramebufferStatus(GLES20.GL_FRAMEBUFFER);
        GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, 0);
        if (status != GLES20.GL_FRAMEBUFFER_COMPLETE) {
            throw new IllegalStateException("framebuffer incomplete 0x" + Integer.toHexString(status));
        }
        return fbo[0];
    }

    private static int createProgram(String vertex, String fragment) {
        int vs = compileShader(GLES20.GL_VERTEX_SHADER, vertex);
        int fs = compileShader(GLES20.GL_FRAGMENT_SHADER, fragment);
        int program = GLES20.glCreateProgram();
        GLES20.glAttachShader(program, vs);
        GLES20.glAttachShader(program, fs);
        GLES20.glLinkProgram(program);
        int[] linked = new int[1];
        GLES20.glGetProgramiv(program, GLES20.GL_LINK_STATUS, linked, 0);
        GLES20.glDeleteShader(vs);
        GLES20.glDeleteShader(fs);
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
        int[] ok = new int[1];
        GLES20.glGetShaderiv(shader, GLES20.GL_COMPILE_STATUS, ok, 0);
        if (ok[0] == 0) {
            String log = GLES20.glGetShaderInfoLog(shader);
            GLES20.glDeleteShader(shader);
            throw new IllegalStateException("shader compile failed: " + log);
        }
        return shader;
    }

    private static int requireUniform(int program, String name) {
        int location = GLES20.glGetUniformLocation(program, name);
        if (location < 0) throw new IllegalStateException("uniform missing: " + name);
        return location;
    }

    private void bindQuad(int position, int uv) {
        quadBuffer.position(0);
        GLES20.glEnableVertexAttribArray(position);
        GLES20.glVertexAttribPointer(position, 2, GLES20.GL_FLOAT, false, 16, quadBuffer);
        quadBuffer.position(2);
        GLES20.glEnableVertexAttribArray(uv);
        GLES20.glVertexAttribPointer(uv, 2, GLES20.GL_FLOAT, false, 16, quadBuffer);
    }

    private void unbindQuad(int position, int uv) {
        GLES20.glDisableVertexAttribArray(position);
        GLES20.glDisableVertexAttribArray(uv);
    }

    private static void checkEgl(String what, boolean ok) {
        if (!ok) throw new IllegalStateException(what + " failed egl=0x"
                + Integer.toHexString(EGL14.eglGetError()));
    }

    private void fail(String what, Throwable error) {
        if (error != null) Api101Bridge.log(TAG + " " + what + " failed", error);
        else Api101Bridge.log(TAG + " " + what + " failed");
        NotifGlassDiag.log( "notif glass " + what + " failed");
        shutdown();
    }
}
