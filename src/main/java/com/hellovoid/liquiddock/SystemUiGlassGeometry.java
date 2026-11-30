package com.hellovoid.liquiddock;

import android.graphics.Matrix;
import android.graphics.Rect;
import android.graphics.RectF;
import android.view.View;
import android.view.ViewParent;

import java.lang.reflect.Field;
import java.lang.reflect.Method;

/**
 * 通知卡片背景的真实几何。
 *
 * <p>抄自 {@code NotificationBackgroundView.onDraw}：
 * <pre>
 *   height = getActualHeight()
 *   if (mBottomIsRounded && mBottomAmountClips && !mExpandAnimationRunning)
 *       height -= max(mClipBottomAmount, mBottomOverlap)
 *   if (injector.extClipBottomAmount > 0)
 *       height = min(height, getActualHeight() - extClipBottomAmount)
 *   if (isAlignedToRight()) left = width - actualWidth, right = width
 *   else                    left = 0,                    right = actualWidth
 *   if (mExpandAnimationRunning) left = (width - actualWidth)/2, right = left + actualWidth
 * </pre>
 * 卡片视觉宽度是 {@code actualWidth}（mActualWidth），不是 View 的宽度；直接拿 View 外框会画出
 * 比原生玻璃更宽、圆角也对不上的矩形。
 */
final class SystemUiGlassGeometry {
    private static Field fActualWidth, fClipBottom, fBottomOverlap, fBottomIsRounded,
            fBottomAmountClips, fExpandAnimation, fInjector, fExtClip;
    private static Method mActualHeight, mAlignedRight;
    private static boolean resolved;

    private SystemUiGlassGeometry() {}

    private static void resolve(Class<?> type) {
        if (resolved) return;
        resolved = true;
        try {
            fActualWidth = field(type, "mActualWidth");
            fClipBottom = field(type, "mClipBottomAmount");
            fBottomOverlap = field(type, "mBottomOverlap");
            fBottomIsRounded = field(type, "mBottomIsRounded");
            fBottomAmountClips = field(type, "mBottomAmountClips");
            fExpandAnimation = field(type, "mExpandAnimationRunning");
            fInjector = field(type, "mNotificationBackgroundViewInjector");
            if (fInjector != null) {
                fExtClip = field(fInjector.getType(), "extClipBottomAmount");
            }
            mActualHeight = method(type, "getActualHeight");
            mAlignedRight = method(type, "isAlignedToRight");
        } catch (Throwable ignored) {
        }
    }

    private static Field field(Class<?> type, String name) {
        try {
            Field f = type.getDeclaredField(name);
            f.setAccessible(true);
            return f;
        } catch (Throwable error) {
            return null;
        }
    }

    private static Method method(Class<?> type, String name) {
        try {
            Method m = type.getDeclaredMethod(name);
            m.setAccessible(true);
            return m;
        } catch (Throwable error) {
            return null;
        }
    }

    /**
     * 本地坐标 → 屏幕坐标的完整变换：沿父链累积每个 View 的 matrix（含 scaleX/scaleY/rotation）、
     * left/top 与父级 scroll。getLocationOnScreen 只给位移，面板拖动缩放时会错位。
     *
     * @return {x, y, w, h, scale}，scale 用于同步缩放圆角
     */
    static float[] toScreen(View view, Rect local) {
        Matrix matrix = new Matrix();
        View current = view;
        while (current != null) {
            matrix.postConcat(current.getMatrix());
            matrix.postTranslate(current.getLeft(), current.getTop());
            ViewParent parent = current.getParent();
            if (!(parent instanceof View)) break;
            current = (View) parent;
            matrix.postTranslate(-current.getScrollX(), -current.getScrollY());
        }
        float[] points = new float[]{local.left, local.top, local.right, local.bottom, 0f, 0f};
        matrix.mapPoints(points);
        float left = Math.min(points[0], points[2]);
        float top = Math.min(points[1], points[3]);
        float right = Math.max(points[0], points[2]);
        float bottom = Math.max(points[1], points[3]);
        float[] scale = new float[9];
        matrix.getValues(scale);
        float sx = (float) Math.hypot(scale[Matrix.MSCALE_X], scale[Matrix.MSKEW_Y]);
        float sy = (float) Math.hypot(scale[Matrix.MSKEW_X], scale[Matrix.MSCALE_Y]);
        return new float[]{left, top, right - left, bottom - top, (sx + sy) * 0.5f};
    }

    /** 视图本地坐标系下的矩形；失败时退回 View 外框。 */
    static Rect resolve(View view) {
        int width = view.getWidth();
        if (width <= 0) return new Rect();
        resolve(view.getClass());
        int actualWidth = number(fActualWidth, view, width);
        int actualHeight = call(mActualHeight, view, view.getHeight());
        if (actualWidth <= 0) actualWidth = width;
        if (actualHeight <= 0) actualHeight = view.getHeight();

        int clipBottom = number(fClipBottom, view, 0);
        if (bool(fBottomIsRounded, view) && bool(fBottomAmountClips, view)
                && !bool(fExpandAnimation, view)) {
            actualHeight -= Math.max(clipBottom, number(fBottomOverlap, view, 0));
        }
        int extClip = 0;
        if (fInjector != null && fExtClip != null) {
            try {
                Object injector = fInjector.get(view);
                if (injector != null) extClip = number(fExtClip, injector, 0);
            } catch (Throwable ignored) { }
        }
        if (extClip > 0) {
            actualHeight = Math.min(actualHeight, call(mActualHeight, view, view.getHeight()) - extClip);
        }
        if (actualHeight <= 0) return new Rect();

        int left;
        int right;
        if (bool(mAlignedRight, view)) {
            left = width - actualWidth;
            right = width;
        } else {
            left = 0;
            right = actualWidth;
        }
        if (bool(fExpandAnimation, view)) {
            left = (width - actualWidth) / 2;
            right = left + actualWidth;
        }
        return new Rect(left, 0, right, actualHeight);
    }

    private static int number(Field f, Object target, int fallback) {
        if (f == null || target == null) return fallback;
        try {
            Object value = f.get(target);
            return value instanceof Integer ? (Integer) value : fallback;
        } catch (Throwable error) {
            return fallback;
        }
    }

    private static boolean bool(Field f, Object target) {
        if (f == null || target == null) return false;
        try {
            Object value = f.get(target);
            return value instanceof Boolean && (Boolean) value;
        } catch (Throwable error) {
            return false;
        }
    }

    private static boolean bool(Method m, Object target) {
        return call(m, target, 0) != 0;
    }

    private static int call(Method m, Object target, int fallback) {
        if (m == null || target == null) return fallback;
        try {
            Object value = m.invoke(target);
            return value instanceof Integer ? (Integer) value
                    : value instanceof Boolean ? ((Boolean) value ? 1 : 0) : fallback;
        } catch (Throwable error) {
            return fallback;
        }
    }
}
