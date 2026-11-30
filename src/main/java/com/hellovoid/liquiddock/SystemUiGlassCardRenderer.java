package com.hellovoid.liquiddock;

import android.graphics.Bitmap;
import android.opengl.EGL14;
import android.opengl.EGLConfig;
import android.opengl.EGLContext;
import android.opengl.EGLDisplay;
import android.opengl.EGLSurface;
import android.opengl.GLES20;
import android.opengl.GLUtils;

import com.hellovoid.prismal.PrismalGeometry;
import com.hellovoid.prismal.PrismalHighlightProfile;
import com.hellovoid.prismal.PrismalParams;
import com.hellovoid.prismal.PrismalRenderer;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;

/**
 * 一张卡片的 Prismal 离屏渲染宿主：EGL 上下文 + framebuffer 回读。
 *
 * <p>材质走 LiquidDock 自己的链路（{@link Miuix307PrismalMaterial#fromConfig} →
 * {@link Miuix307PrismalAdapter#toPortable}），不另造参数。背景纹理是调用方按卡片屏幕矩形
 * 裁好的位图，所以 geometry 的 center 就是卡片中心、玻璃尺寸就是卡片尺寸 —— 与
 * "整屏 framebuffer + 节点放在屏幕位置"的采样结果等价（shader 用 framebuffer 归一化坐标取纹理）。
 */
final class SystemUiGlassCardRenderer {
    private static final String TAG = "[DC][NotifGlass]";

    private static SystemUiGlassCardRenderer instance;
    private static boolean failed;

    private final EGLDisplay display;
    private final EGLContext context;
    private final EGLSurface surface;
    private final PrismalRenderer renderer = new PrismalRenderer();
    private final int[] tex = new int[1];
    private int readFbo;
    private int readFboW, readFboH;

    private volatile LiquidDockConfig.Glass config;
    private PrismalParams params;
    private PrismalHighlightProfile highlights;
    private int renders;
    private int failures;

    private SystemUiGlassCardRenderer(EGLDisplay display, EGLContext context, EGLSurface surface,
                                      LiquidDockConfig.Glass config, float density) {
        this.display = display;
        this.context = context;
        this.surface = surface;
        rebind(config, density);
    }

    static SystemUiGlassCardRenderer get() { return instance; }

    static boolean ensure(LiquidDockConfig.Glass config, float density) {
        if (instance != null) return true;
        if (failed) return false;
        try {
            EGLDisplay display = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY);
            if (display == EGL14.EGL_NO_DISPLAY) throw new IllegalStateException("no EGL display");
            int[] version = new int[2];
            if (!EGL14.eglInitialize(display, version, 0, version, 1)) {
                throw new IllegalStateException("eglInitialize failed");
            }
            int[] attribs = {
                    EGL14.EGL_RENDERABLE_TYPE, EGL14.EGL_OPENGL_ES2_BIT,
                    EGL14.EGL_SURFACE_TYPE, EGL14.EGL_PBUFFER_BIT,
                    EGL14.EGL_RED_SIZE, 8, EGL14.EGL_GREEN_SIZE, 8, EGL14.EGL_BLUE_SIZE, 8,
                    EGL14.EGL_ALPHA_SIZE, 8,
                    EGL14.EGL_NONE
            };
            EGLConfig[] configs = new EGLConfig[1];
            int[] num = new int[1];
            if (!EGL14.eglChooseConfig(display, attribs, 0, configs, 0, 1, num, 0) || num[0] == 0) {
                throw new IllegalStateException("no EGL config");
            }
            int[] ctxAttribs = {EGL14.EGL_CONTEXT_CLIENT_VERSION, 2, EGL14.EGL_NONE};
            EGLContext context = EGL14.eglCreateContext(
                    display, configs[0], EGL14.EGL_NO_CONTEXT, ctxAttribs, 0);
            if (context == null || context == EGL14.EGL_NO_CONTEXT) {
                throw new IllegalStateException("eglCreateContext failed");
            }
            int[] surfAttribs = {EGL14.EGL_WIDTH, 1, EGL14.EGL_HEIGHT, 1, EGL14.EGL_NONE};
            EGLSurface surface = EGL14.eglCreatePbufferSurface(display, configs[0], surfAttribs, 0);
            if (surface == null || surface == EGL14.EGL_NO_SURFACE) {
                throw new IllegalStateException("eglCreatePbufferSurface failed");
            }
            if (!EGL14.eglMakeCurrent(display, surface, surface, context)) {
                throw new IllegalStateException("eglMakeCurrent failed");
            }
            instance = new SystemUiGlassCardRenderer(display, context, surface, config, density);
            Api101Bridge.log(TAG + " prismal ready density=" + density);
            return true;
        } catch (Throwable error) {
            failed = true;
            Api101Bridge.log(TAG + " prismal init failed", error);
            return false;
        }
    }

    /** 配置活更新：只换材质，不重建 EGL。 */
    private void rebind(LiquidDockConfig.Glass next, float density) {
        if (next == null) return;
        if (next == config && params != null) return;
        try {
            Miuix307PrismalMaterial.Params optical =
                    Miuix307PrismalMaterial.fromConfig(next, density);
            params = Miuix307PrismalAdapter.toPortable(optical);
            highlights = next.largeSurfaceHighlightProfile;
            if (highlights == null) highlights = PrismalHighlightProfile.ALL_ENABLED;
            config = next;
        } catch (Throwable error) {
            Api101Bridge.log(TAG + " material rebuild failed", error);
        }
    }

    /** PrismalRenderer 的 outputFramebuffer 是 private：自己挂一个 FBO 到它的输出纹理上回读。 */
    private void readOutput(int w, int h, ByteBuffer buf) {
        if (readFbo == 0) {
            int[] fbo = new int[1];
            GLES20.glGenFramebuffers(1, fbo, 0);
            readFbo = fbo[0];
        }
        GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, readFbo);
        GLES20.glFramebufferTexture2D(GLES20.GL_FRAMEBUFFER, GLES20.GL_COLOR_ATTACHMENT0,
                GLES20.GL_TEXTURE_2D, renderer.outputTexture(), 0);
        int status = GLES20.glCheckFramebufferStatus(GLES20.GL_FRAMEBUFFER);
        if (status != GLES20.GL_FRAMEBUFFER_COMPLETE) {
            throw new IllegalStateException("read framebuffer incomplete 0x"
                    + Integer.toHexString(status));
        }
        GLES20.glViewport(0, 0, w, h);
        GLES20.glReadPixels(0, 0, w, h, GLES20.GL_RGBA, GLES20.GL_UNSIGNED_BYTE, buf);
        GLES20.glBindFramebuffer(GLES20.GL_FRAMEBUFFER, 0);
        readFboW = w;
        readFboH = h;
    }

    /**
     * @param backdrop 目录裁好的软件位图（GLUtils 不能吃 HARDWARE）
     * @param w/h      卡片屏幕像素
     */
    Bitmap render(LiquidDockConfig.Glass liveConfig, float density, Bitmap backdrop,
                  int w, int h, float tl, float tr, float br, float bl, Bitmap reuse) {
        if (backdrop == null || w <= 0 || h <= 0) return null;
        rebind(liveConfig, density);
        if (params == null) return null;
        try {
            if (!EGL14.eglMakeCurrent(display, surface, surface, context)) {
                throw new IllegalStateException("eglMakeCurrent failed");
            }
            GLES20.glGenTextures(1, tex, 0);
            GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, tex[0]);
            GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,
                    GLES20.GL_TEXTURE_MIN_FILTER, GLES20.GL_LINEAR);
            GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,
                    GLES20.GL_TEXTURE_MAG_FILTER, GLES20.GL_LINEAR);
            GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,
                    GLES20.GL_TEXTURE_WRAP_S, GLES20.GL_CLAMP_TO_EDGE);
            GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D,
                    GLES20.GL_TEXTURE_WRAP_T, GLES20.GL_CLAMP_TO_EDGE);
            GLUtils.texImage2D(GLES20.GL_TEXTURE_2D, 0, backdrop, 0);

            renderer.prepareBackdrop(tex[0], w, h, params);
            renderer.beginGlassFrame();
            renderer.drawGlass(new PrismalGeometry(w, h, w * 0.5f, h * 0.5f, w, h,
                    tl, tr, br, bl), params, highlights);
            GLES20.glFinish();

            ByteBuffer buf = ByteBuffer.allocateDirect(w * h * 4).order(ByteOrder.LITTLE_ENDIAN);
            readOutput(w, h, buf);

            Bitmap out = (reuse != null && !reuse.isRecycled()
                    && reuse.getWidth() == w && reuse.getHeight() == h)
                    ? reuse
                    : Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
            out.copyPixelsFromBuffer(buf);
            renders++;
            if (renders <= 3 || renders % 240 == 0) {
                android.util.Log.i("LiquidDockDiag", "notif card " + w + "x" + h + " #" + renders
                        + " inLuma=" + SystemUiGlassCardBackdrop.meanLuma(backdrop)
                        + " outLuma=" + SystemUiGlassCardBackdrop.meanLuma(out)
                        + " blur=" + params.blurRadiusPx
                        + " soft=" + params.softGlassMode
                        + " tintA=" + params.tintA
                        + " trans=" + params.transmittance);
            }
            return out;
        } catch (Throwable error) {
            if (failures++ < 3) Api101Bridge.log(TAG + " render failed", error);
            return null;
        } finally {
            if (tex[0] != 0) {
                try { GLES20.glDeleteTextures(1, tex, 0); } catch (Throwable ignored) { }
                tex[0] = 0;
            }
        }
    }
}
