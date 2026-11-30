package com.hellovoid.liquiddock;

import android.graphics.Canvas;
import android.graphics.Rect;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.GradientDrawable;
import android.os.SystemClock;
import android.view.View;

import java.util.WeakHashMap;

/**
 * 通知卡片 / 控制中心背景的几何占位层。
 *
 * <p>玻璃不再由 Drawable 自己画：屏幕坐标、尺寸、四角半径在这里发布给
 * {@link SystemUiNotificationGlassNodes}，由 {@link SystemUiNotificationGlassSession} 用原生
 * PassBlur 纹理在一个 framebuffer 里统一画。本 Drawable 保持透明，只保留系统的 bounds/裁剪语义
 * （onDraw 会按 mActualWidth、对齐、折叠裁剪量 setBounds 后调用 draw）。
 */
final class SystemUiGlassCardDrawable extends GradientDrawable {
    static final String TAG = "[DC][NotifGlass]";

    private final int[] loc = new int[2];
    private final WeakHashMap<View, Long> lastPublish = new WeakHashMap<>();
    private float[] radii;

    @Override
    public void setCornerRadii(float[] radii) {
        this.radii = radii;
        super.setCornerRadii(radii);
    }

    @Override
    public void draw(Canvas canvas) {
        Rect bounds = getBounds();
        if (bounds.width() <= 0 || bounds.height() <= 0) return;
        View host = hostView();
        if (host == null) return;
        float[] r = radii != null ? radii : readRadii(host);
        host.getLocationOnScreen(loc);
        long now = SystemClock.uptimeMillis();
        Long previous = lastPublish.get(host);
        if (previous == null || now - previous > 16L) {
            lastPublish.put(host, now);
            SystemUiNotificationGlassNodes.publish(new SystemUiNotificationGlassNodes.Node(
                    loc[0] + bounds.left, loc[1] + bounds.top,
                    bounds.width(), bounds.height(),
                    r[0], r[2], r[4], r[6], now));
        }
        if (!SystemUiNotificationGlassSession.isActive()) {
            // 叠加层还没出帧（或已退场）：画回系统原背景，绝不把卡片留成全透明
            android.graphics.drawable.Drawable fallback =
                    SystemUiNotificationGlassHook.previousBackground(host);
            if (fallback != null) {
                if (fallback.getBounds() != bounds) fallback.setBounds(bounds);
                fallback.draw(canvas);
            }
        }
        // active 时保持透明：像素由叠加层提供
    }

    float[] radiiOrEmpty() {
        return radii != null ? radii : EMPTY_RADII;
    }

    private static final float[] EMPTY_RADII = {0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f};

    /** NotificationBackgroundView.mCornerRadii = {TL,TR,BR,BL} 成对，与 GradientDrawable 同序。 */
    static float[] readRadii(View host) {
        try {
            java.lang.reflect.Field f = host.getClass().getDeclaredField("mCornerRadii");
            f.setAccessible(true);
            Object value = f.get(host);
            if (value instanceof float[]) return (float[]) value;
        } catch (Throwable ignored) { }
        return EMPTY_RADII;
    }

    private View hostView() {
        Drawable.Callback callback = getCallback();
        return callback instanceof View ? (View) callback : null;
    }
}
