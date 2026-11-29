package com.hellovoid.liquiddock;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Matrix;
import android.graphics.Paint;
import android.graphics.PixelFormat;
import android.graphics.Rect;
import android.hardware.HardwareBuffer;
import android.media.Image;
import android.media.ImageReader;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.IBinder;
import android.graphics.RenderNode;
import android.view.View;
import android.graphics.HardwareRenderer;
import android.app.WallpaperManager;

import java.nio.ByteBuffer;

import java.util.Collections;
import java.util.List;
import java.util.Set;
import java.util.WeakHashMap;

/**
 * 通知/控制中心面板下方那张 task 的画面，后台线程持续刷新，作为 Prismal 的折射源。
 *
 * <p>为什么不是整屏截屏：MIUI 的 {@code WindowManagerService.getCaptureArgs()} 会用
 * {@code SurfaceControl.getCastLayer()} 覆盖调用方传的 excludeLayers，整屏捕获必然拍到自己；
 * 走 {@code IActivityTaskManager.takeTaskSnapshot(taskId, false)} 只抓 task 自己的层，天然不含面板。
 *
 * <p>放大缩小的位图（1/4 屏幕、软件 ARGB）是 GLUtils 唯一能吃的形式；每一帧只保留这张，硬件缓冲
 * 用完立刻关闭，不做跨线程持有。
 */
final class SystemUiGlassCardBackdrop {
    private static final String TAG = "[DC][NotifBackdrop]";
    private static final long INTERVAL_MS = 200L;
    private static final int BLUR_DIV = 4;

    static final class Frame {
        final Bitmap bitmap;        // 1/BLUR_DIV 屏幕、软件位图，正立
        final float pxPerScreen;
        final int rotation;         // 位图相对屏幕转了 0/1/2/3 * 90°
        final int dispW, dispH;
        final long at;

        Frame(Bitmap bitmap, float pxPerScreen, int rotation, int dispW, int dispH, long at) {
            this.bitmap = bitmap;
            this.pxPerScreen = pxPerScreen;
            this.rotation = rotation;
            this.dispW = dispW;
            this.dispH = dispH;
            this.at = at;
        }
    }

    private static final SystemUiGlassCardBackdrop INSTANCE = new SystemUiGlassCardBackdrop();

    static SystemUiGlassCardBackdrop get() { return INSTANCE; }

    private final HandlerThread worker = new HandlerThread("LiquidDock-NotifGlass");
    private Handler bg;
    private final Handler main = new Handler(android.os.Looper.getMainLooper());
    private final Set<View> hosts = Collections.newSetFromMap(new WeakHashMap<View, Boolean>());

    private volatile Frame frame;
    private volatile long pauseUntil;
    private boolean running;
    private int captures;
    private int badSnapshots;
    private Bitmap wallpaper;
    private Context appContext;
    private Object atm;

    // hwui 侧的下采样器：整屏 HARDWARE 快照 -> 1/4 RGBA 软件位图，GPU 完成缩放
    private RenderNode hwNode;
    private HardwareRenderer hwRenderer;
    private ImageReader hwReader;
    private int hwWidth, hwHeight;
    private final Paint hwPaint = new Paint(Paint.FILTER_BITMAP_FLAG);

    private SystemUiGlassCardBackdrop() {}

    void attach(Context context) {
        if (context != null && appContext == null) appContext = context.getApplicationContext();
        if (running) return;
        running = true;
        worker.start();
        bg = new Handler(worker.getLooper());
        bg.post(this::tick);
    }

    void watch(View host) {
        if (host != null) hosts.add(host);
    }

    Frame current() { return frame; }

    void pauseFor(long ms) {
        pauseUntil = android.os.SystemClock.uptimeMillis() + ms;
    }

    private void tick() {
        if (!running) return;
        try {
            if (hasVisibleHost() && android.os.SystemClock.uptimeMillis() >= pauseUntil) {
                Frame next = capture();
                if (next != null) {
                    frame = next;
                    main.post(this::invalidateHosts);
                }
            }
        } catch (Throwable error) {
            Api101Bridge.log(TAG + " capture failed", error);
        } finally {
            if (running && bg != null) bg.postDelayed(this::tick, INTERVAL_MS);
        }
    }

    /** 面板收起来时没人看玻璃，别抓也别算。 */
    private boolean hasVisibleHost() {
        for (View host : hosts) {
            if (host != null && host.isAttachedToWindow() && host.isShown()) return true;
        }
        return false;
    }

    private void invalidateHosts() {
        for (View host : hosts) {
            if (host != null && host.isAttachedToWindow()) host.postInvalidateOnAnimation();
        }
    }

    // ------------------------------------------------------------------ 抓取

    private Frame capture() {
        Object info = topTask();
        if (info == null) return wallpaperFrame();
        int taskId;
        try {
            taskId = (Integer) info.getClass().getField("taskId").get(info);
        } catch (Throwable t) {
            return null;
        }
        Rect bounds = null;
        try { bounds = (Rect) info.getClass().getField("bounds").get(info); } catch (Throwable ignored) { }

        Object snapshot = takeSnapshot(taskId);
        if (snapshot == null) return wallpaperFrame();

        HardwareBuffer buffer = null;
        try {
            buffer = (HardwareBuffer) snapshot.getClass().getMethod("getHardwareBuffer").invoke(snapshot);
            int rotation = (Integer) snapshot.getClass().getMethod("getRotation").invoke(snapshot);
            if (buffer == null) return null;
            int snapW = buffer.getWidth(), snapH = buffer.getHeight();
            Bitmap sharp = Bitmap.wrapHardwareBuffer(buffer,
                    (android.graphics.ColorSpace) snapshot.getClass()
                            .getMethod("getColorSpace").invoke(snapshot));
            if (sharp == null) return null;

            int dispW = bounds != null && bounds.width() > 0 ? bounds.width() : snapW;
            int dispH = bounds != null && bounds.height() > 0 ? bounds.height() : snapH;
            // 快照是否相对屏幕转了 90°：只看尺寸（getRotation 报的是 task 旋转，不是位图方向）
            boolean swapped = (snapW == dispH && snapH == dispW && dispW != dispH);
            int effRot = swapped ? rotation : 0;
            float pxPerScreen = swapped
                    ? (float) snapW / Math.max(1, dispH)
                    : (float) snapW / Math.max(1, dispW);

            // task 快照是 HARDWARE 位图：Canvas/GLUtils 都不能直接用。用 hwui 自己把整屏快照
            // 直接画进一个 1/BLUR_DIV 的 RGBA ImageReader（GPU 完成缩放和回读），避免整屏
            // copy(ARGB_8888) 那种 20MB/帧 的搬运。
            int sw = Math.max(1, snapW / BLUR_DIV), sh = Math.max(1, snapH / BLUR_DIV);
            Bitmap small = downscale(sharp, sw, sh);
            int luma = meanLuma(small);
            if (small == null || luma <= 2) {
                if (badSnapshots++ < 3) {
                    android.util.Log.w("LiquidDockDiag", "notif backdrop black snapshot "
                            + snapW + "x" + snapH + " small="
                            + (small == null ? "null" : sw + "x" + sh) + " luma=" + luma
                            + " -> wallpaper fallback");
                }
                return wallpaperFrame();
            }
            if (captures < 2) {
                dump(appContext, small, "frame-" + captures);
            }
            if (captures++ == 0) {
                android.util.Log.i("LiquidDockDiag", "notif backdrop #1 id=" + taskId + " "
                        + snapW + "x" + snapH + " -> " + small.getWidth() + "x"
                        + small.getHeight() + " bounds=" + bounds + " rot=" + rotation
                        + " scale=" + pxPerScreen + " luma=" + luma);
            }
            return new Frame(small, pxPerScreen / BLUR_DIV, effRot, dispW, dispH,
                    android.os.SystemClock.uptimeMillis());
        } catch (Throwable t) {
            Api101Bridge.log(TAG + " snapshot decode failed", t);
            return null;
        } finally {
            if (buffer != null) { try { buffer.close(); } catch (Throwable ignored) { } }
        }
    }

    /**
     * 整屏 HARDWARE 快照 → dw×dh 软件位图。
     *
     * <p>走 hwui 自己的 RenderNode/HardwareRenderer 画进 RGBA ImageReader：硬件位图在硬件画布上
     * 是合法的，缩放和回读都在 GPU 侧完成；`Bitmap.copy(ARGB_8888)` 或 `createScaledBitmap`
     * 对这种缓冲区要么抛、要么出全黑。
     */
    private Bitmap downscale(Bitmap src, int dw, int dh) {
        try {
            if (hwRenderer == null) {
                hwNode = new RenderNode("LiquidDock-NotifBackdrop");
                hwRenderer = new HardwareRenderer();
                hwRenderer.setName("LiquidDock-NotifBackdrop");
                hwRenderer.setContentRoot(hwNode);
            }
            if (hwReader == null || hwWidth != dw || hwHeight != dh) {
                if (hwReader != null) {
                    hwRenderer.setSurface(null);
                    hwReader.close();
                    hwReader = null;
                }
                hwReader = ImageReader.newInstance(dw, dh, PixelFormat.RGBA_8888, 2,
                        HardwareBuffer.USAGE_GPU_COLOR_OUTPUT | HardwareBuffer.USAGE_CPU_READ_OFTEN);
                hwRenderer.setSurface(hwReader.getSurface());
                hwWidth = dw;
                hwHeight = dh;
            }
            Canvas canvas = hwNode.beginRecording(dw, dh);
            canvas.drawBitmap(src, null, new Rect(0, 0, dw, dh), hwPaint);
            hwNode.endRecording();
            HardwareRenderer.FrameRenderRequest request = hwRenderer.createRenderRequest();
            request.setWaitForPresent(true);
            request.syncAndDraw();

            Image image = hwReader.acquireLatestImage();
            if (image == null) return null;
            try {
                Image.Plane plane = image.getPlanes()[0];
                ByteBuffer buffer = plane.getBuffer();
                int rowStride = plane.getRowStride();
                int pixelStride = plane.getPixelStride();
                Bitmap out = Bitmap.createBitmap(dw, dh, Bitmap.Config.ARGB_8888);
                if (pixelStride == 4 && rowStride == dw * 4) {
                    out.copyPixelsFromBuffer(buffer);
                } else {
                    byte[] pixels = new byte[dw * dh * 4];
                    byte[] row = new byte[dw * 4];
                    for (int y = 0; y < dh; y++) {
                        buffer.position(y * rowStride);
                        buffer.get(row, 0, dw * 4);
                        System.arraycopy(row, 0, pixels, y * dw * 4, dw * 4);
                    }
                    out.copyPixelsFromBuffer(ByteBuffer.wrap(pixels));
                }
                return out;
            } finally {
                image.close();
            }
        } catch (Throwable error) {
            if (badSnapshots++ < 3) {
                android.util.Log.w("LiquidDockDiag", "notif backdrop downscale failed", error);
            }
            return null;
        }
    }

    private Frame wallpaperFrame() {
        Bitmap wp = wallpaper();
        if (wp == null) return null;
        android.util.DisplayMetrics dm =
                android.content.res.Resources.getSystem().getDisplayMetrics();
        int dw = Math.max(1, dm.widthPixels), dh = Math.max(1, dm.heightPixels);
        float px = (float) wp.getWidth() / dw;
        return new Frame(wp, px, 0, dw, dh, android.os.SystemClock.uptimeMillis());
    }

    private Bitmap wallpaper() {
        if (wallpaper != null) return wallpaper;
        if (appContext == null) return null;
        try {
            WallpaperManager wm = WallpaperManager.getInstance(appContext);
            Bitmap b = null;
            try {
                android.graphics.drawable.Drawable d = wm.getDrawable();
                if (d != null) {
                    int w = Math.max(1, d.getIntrinsicWidth()), h = Math.max(1, d.getIntrinsicHeight());
                    b = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
                    d.draw(new android.graphics.Canvas(b));
                }
            } catch (Throwable ignored) { }
            if (b == null) {
                android.graphics.drawable.Drawable d = wm.getBuiltInDrawable();
                if (d != null) {
                    int w = Math.max(1, d.getIntrinsicWidth()), h = Math.max(1, d.getIntrinsicHeight());
                    b = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
                    d.draw(new android.graphics.Canvas(b));
                }
            }
            wallpaper = b;
            return b;
        } catch (Throwable t) {
            Api101Bridge.log(TAG + " wallpaper unavailable", t);
            return null;
        }
    }

    private Object atm() {
        if (atm != null) return atm;
        try {
            Object sm = Class.forName("android.os.ServiceManager", false, null)
                    .getMethod("getService", String.class).invoke(null, "activity_task");
            Class<?> stub = Class.forName("android.app.IActivityTaskManager$Stub", false, null);
            atm = stub.getMethod("asInterface", IBinder.class).invoke(null, sm);
            return atm;
        } catch (Throwable t) {
            Api101Bridge.log(TAG + " no IActivityTaskManager", t);
            return null;
        }
    }

    private Object topTask() {
        Object a = atm();
        if (a == null) return null;
        try {
            Object list = a.getClass().getMethod("getTasks",
                    int.class, boolean.class, boolean.class, int.class)
                    .invoke(a, 1, false, false, 0);
            if (!(list instanceof List) || ((List<?>) list).isEmpty()) return null;
            return ((List<?>) list).get(0);
        } catch (Throwable t) {
            Api101Bridge.log(TAG + " getTasks failed", t);
            return null;
        }
    }

    private Object takeSnapshot(int taskId) {
        Object a = atm();
        if (a == null) return null;
        try {
            for (java.lang.reflect.Method m : a.getClass().getMethods()) {
                if (!"takeTaskSnapshot".equals(m.getName())) continue;
                Class<?>[] types = m.getParameterTypes();
                if (types.length < 2 || types[0] != int.class || types[1] != boolean.class) continue;
                Object[] args = new Object[types.length];
                args[0] = taskId;
                args[1] = Boolean.FALSE;
                for (int i = 2; i < types.length; i++) {
                    args[i] = primitiveDefault(types[i]);
                }
                return m.invoke(a, args);
            }
        } catch (Throwable t) {
            Api101Bridge.log(TAG + " takeTaskSnapshot failed", t);
        }
        return null;
    }

    private static Object primitiveDefault(Class<?> type) {
        if (type == int.class) return 0;
        if (type == long.class) return 0L;
        if (type == boolean.class) return Boolean.FALSE;
        if (type == float.class) return 0f;
        return null;
    }

    /** 8px 步长采样的平均亮度：判定背景位图是不是全黑。 */
    static int meanLuma(Bitmap bitmap) {
        if (bitmap == null || bitmap.isRecycled()) return -1;
        long sum = 0;
        int count = 0;
        try {
            for (int y = 0; y < bitmap.getHeight(); y += 8) {
                for (int x = 0; x < bitmap.getWidth(); x += 8) {
                    int c = bitmap.getPixel(x, y);
                    sum += ((c >> 16) & 0xFF) * 30 + ((c >> 8) & 0xFF) * 59 + (c & 0xFF) * 11;
                    count++;
                }
            }
        } catch (Throwable error) {
            return -1;
        }
        return count == 0 ? -1 : (int) (sum / (count * 100));
    }

    /** 调试：把中间位图落盘，供 adb pull 后做像素统计。 */
    static void dump(Context context, Bitmap bitmap, String name) {
        if (context == null || bitmap == null) return;
        try {
            java.io.File dir = new java.io.File(context.getCacheDir(), "notifglass");
            if (!dir.exists() && !dir.mkdirs()) return;
            java.io.File file = new java.io.File(dir, name + ".png");
            try (java.io.FileOutputStream out = new java.io.FileOutputStream(file)) {
                bitmap.compress(Bitmap.CompressFormat.PNG, 100, out);
            }
            android.util.Log.i("LiquidDockDiag", "dump " + file.getAbsolutePath() + " "
                    + bitmap.getWidth() + "x" + bitmap.getHeight() + " luma=" + meanLuma(bitmap));
        } catch (Throwable error) {
            android.util.Log.w("LiquidDockDiag", "dump failed " + name, error);
        }
    }

    /**
     * 屏幕矩形 → 背景位图里"正立"的那块。Prismal 用 framebuffer 归一化坐标取纹理，所以
     * framebuffer 是卡片时，纹理必须正好是这张卡片背后的内容。
     */
    static Bitmap cropScreen(Frame f, int sx, int sy, int w, int h) {
        if (f == null || f.bitmap == null || w <= 0 || h <= 0) return null;
        Bitmap src = f.bitmap;
        float s = f.pxPerScreen > 0 ? f.pxPerScreen : 1f;
        int dw = Math.max(1, f.dispW), dh = Math.max(1, f.dispH);
        int bx, by, bw, bh;
        switch (f.rotation) {
            case 1:
                bx = Math.round((dh - sy - h) * s);
                by = Math.round(sx * s);
                bw = Math.round(h * s);
                bh = Math.round(w * s);
                break;
            case 2:
                bx = Math.round((dw - sx - w) * s);
                by = Math.round((dh - sy - h) * s);
                bw = Math.round(w * s);
                bh = Math.round(h * s);
                break;
            case 3:
                bx = Math.round(sy * s);
                by = Math.round((dw - sx - w) * s);
                bw = Math.round(h * s);
                bh = Math.round(w * s);
                break;
            default:
                bx = Math.round(sx * s);
                by = Math.round(sy * s);
                bw = Math.round(w * s);
                bh = Math.round(h * s);
                break;
        }
        if (bx < 0) { bw += bx; bx = 0; }
        if (by < 0) { bh += by; by = 0; }
        if (bx + bw > src.getWidth()) bw = src.getWidth() - bx;
        if (by + bh > src.getHeight()) bh = src.getHeight() - by;
        if (bw < 2 || bh < 2) return null;
        try {
            if (f.rotation == 0) return Bitmap.createBitmap(src, bx, by, bw, bh);
            Matrix m = new Matrix();
            m.setRotate(-90f * f.rotation);
            return Bitmap.createBitmap(src, bx, by, bw, bh, m, true);
        } catch (Throwable t) {
            Api101Bridge.log(TAG + " crop failed", t);
            return null;
        }
    }
}
