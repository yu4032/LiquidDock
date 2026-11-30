package com.hellovoid.liquiddock;

import android.graphics.SurfaceTexture;
import android.view.Surface;
import android.view.TextureView;
import android.view.View;
import android.view.ViewGroup;

/**
 * 卡片内部的 Prismal 输出层。
 *
 * <p>与桌面 dock 同样的结构（{@code Miuix307ZeroCopyRenderer.install}：host.addView(gpuBackdrop)）：
 * 放进 {@code NotificationBackgroundView} 自己的 0 号子级 —— 原生玻璃原本就画在这一层，
 * 所以层级、裁剪、滚动、折叠、缩放全由系统负责，我们只把这一层的像素换成 Prismal。
 */
final class SystemUiNotificationGlassView extends TextureView
        implements TextureView.SurfaceTextureListener {
    private final SystemUiNotificationGlassSession session;
    private Surface surface;

    private SystemUiNotificationGlassView(ViewGroup host, SystemUiNotificationGlassSession session) {
        super(host.getContext());
        this.session = session;
        setOpaque(false);
        setClickable(false);
        setFocusable(false);
        setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        setSurfaceTextureListener(this);
    }

    static SystemUiNotificationGlassView attachIntoCard(ViewGroup card,
                                                        SystemUiNotificationGlassSession session) {
        if (card == null || session == null) return null;
        for (int i = 0; i < card.getChildCount(); i++) {
            if (card.getChildAt(i) instanceof SystemUiNotificationGlassView) {
                return (SystemUiNotificationGlassView) card.getChildAt(i);
            }
        }
        SystemUiNotificationGlassView view = new SystemUiNotificationGlassView(card, session);
        card.addView(view, 0, new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        return view;
    }

    @Override
    public void onSurfaceTextureAvailable(SurfaceTexture texture, int width, int height) {
        try {
            surface = new Surface(texture);
            session.attachCardOutput((View) getParent(), surface, width, height);
        } catch (Throwable error) {
            NotifGlassDiag.log("card output surface failed", error);
        }
    }

    @Override
    public void onSurfaceTextureSizeChanged(SurfaceTexture texture, int width, int height) {
        session.resizeCardOutput((View) getParent(), width, height);
    }

    @Override
    public boolean onSurfaceTextureDestroyed(SurfaceTexture texture) {
        session.detachCardOutput((View) getParent(), surface);
        surface = null;
        return true;
    }

    @Override
    public void onSurfaceTextureUpdated(SurfaceTexture texture) {
    }
}
