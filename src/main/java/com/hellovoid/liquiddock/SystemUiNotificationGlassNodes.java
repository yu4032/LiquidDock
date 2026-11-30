package com.hellovoid.liquiddock;

import java.util.ArrayList;
import java.util.List;

/**
 * 通知卡片屏幕几何的每帧快照。
 *
 * <p>卡片背景视图在自己的 onDraw 里发布（那里 bounds/裁剪/圆角都是系统算好的），渲染线程只读
 * volatile 快照，不碰 View 树。
 */
final class SystemUiNotificationGlassNodes {
    static final class Node {
        final int x, y, w, h;
        final float tl, tr, br, bl;
        final long at;

        Node(int x, int y, int w, int h, float tl, float tr, float br, float bl, long at) {
            this.x = x;
            this.y = y;
            this.w = w;
            this.h = h;
            this.tl = tl;
            this.tr = tr;
            this.br = br;
            this.bl = bl;
            this.at = at;
        }
    }

    private static volatile List<Node> snapshot = new ArrayList<>();
    private static volatile int clipLeft, clipTop, clipRight, clipBottom;
    private static long lastScaleLog;

    private static final java.util.WeakHashMap<android.view.View, SystemUiGlassCardDrawable> HOSTS =
            new java.util.WeakHashMap<>();

    private SystemUiNotificationGlassNodes() {}

    static synchronized void publish(Node node) {
        if (node == null) return;
        long now = android.os.SystemClock.uptimeMillis();
        List<Node> next = new ArrayList<>(snapshot.size() + 1);
        for (Node old : snapshot) {
            if (now - old.at <= 400L) next.add(old);
        }
        // 同一张卡（同位置同尺寸）只保留最新一条
        for (int i = next.size() - 1; i >= 0; i--) {
            Node old = next.get(i);
            if (old.x == node.x && old.y == node.y && old.w == node.w && old.h == node.h) {
                next.remove(i);
            }
        }
        next.add(node);
        snapshot = next;
    }

    static List<Node> snapshot() {
        return snapshot;
    }

    /** 空矩形表示不裁剪。 */
    static void setClip(int left, int top, int right, int bottom) {
        clipLeft = left;
        clipTop = top;
        clipRight = right;
        clipBottom = bottom;
    }

    /** 卡片背景替换成功时登记：之后每帧按 View 当前位置重算矩形。 */
    static synchronized void register(android.view.View host, SystemUiGlassCardDrawable drawable) {
        if (host != null) HOSTS.put(host, drawable);
    }

    /**
     * UI 线程每帧调用：用「View 当前屏幕位置 + Drawable 上次 bounds（系统算好的实际宽度/对齐）」
     * 重建快照。卡片滚动、展开、折叠时位置会变，玻璃必须跟着走。
     */
    static void refreshAll() {
        long now = android.os.SystemClock.uptimeMillis();
        List<Node> next = new ArrayList<>(HOSTS.size());
        int[] loc = new int[2];
        for (java.util.Map.Entry<android.view.View, SystemUiGlassCardDrawable> entry
                : new ArrayList<>(HOSTS.entrySet())) {
            android.view.View host = entry.getKey();
            SystemUiGlassCardDrawable drawable = entry.getValue();
            if (host == null || !host.isShown()) continue;
            // 接管前用反编译得到的系统几何（mActualWidth/对齐/裁剪），接管后用系统 setBounds 的结果
            android.graphics.Rect bounds = drawable != null
                    && drawable.getBounds().width() > 0
                    ? new android.graphics.Rect(drawable.getBounds())
                    : SystemUiGlassGeometry.resolve(host);
            if (bounds.width() <= 0 || bounds.height() <= 0) continue;
            float[] mapped;
            try {
                mapped = SystemUiGlassGeometry.toScreen(host, bounds);
            } catch (Throwable ignored) {
                continue;
            }
            int x = Math.round(mapped[0]);
            int y = Math.round(mapped[1]);
            int w = Math.round(mapped[2]);
            int h = Math.round(mapped[3]);
            float scale = mapped[4] > 0.01f ? mapped[4] : 1f;
            if (Math.abs(scale - 1f) > 0.01f && now - lastScaleLog > 400L) {
                lastScaleLog = now;
                NotifGlassDiag.log("node scaled=" + scale + " rect=" + w + "x" + h);
            }
            if (clipRight > clipLeft && clipBottom > clipTop) {
                int right = Math.min(x + w, clipRight);
                int bottom = Math.min(y + h, clipBottom);
                x = Math.max(x, clipLeft);
                y = Math.max(y, clipTop);
                w = right - x;
                h = bottom - y;
                if (w <= 0 || h <= 0) continue;
            }
            float[] r = drawable != null
                    ? drawable.radiiOrEmpty()
                    : SystemUiGlassCardDrawable.readRadii(host);
            // 原生 mCornerRadii 在不同版本里可能是像素，也可能是相对 min(w,h) 的比例；
            // ≤1 的按比例处理，>1 的按像素，两种约定都能贴合原生形状。
            float maxRadius = Math.max(Math.max(r[0], r[2]), Math.max(r[4], r[6]));
            float unit = maxRadius > 0f && maxRadius <= 1f
                    ? Math.min(w, h) * scale : scale;
            next.add(new Node(x, y, w, h,
                    r[0] * unit, r[2] * unit, r[4] * unit, r[6] * unit, now));
        }
        snapshot = next;
    }
}
