package com.hellovoid.liquiddock;

import android.graphics.SurfaceTexture;
import android.view.Surface;
import android.view.TextureView;
import android.view.View;
import android.view.ViewGroup;

/**
 * 通知栈里的透明 Prismal 输出层。放在卡片下面、栈背景上面的位置，卡片本体的背景保持透明，
 * 玻璃像素由 {@link SystemUiNotificationGlassSession} 一次性画进这块 TextureView。
 */
final class SystemUiNotificationGlassView extends TextureView
        implements TextureView.SurfaceTextureListener {
    private final SystemUiNotificationGlassSession session;
    private Surface surface;

    private SystemUiNotificationGlassView(View host, SystemUiNotificationGlassSession session) {
        super(host.getContext());
        this.session = session;
        setOpaque(false);
        setClickable(false);
        setFocusable(false);
        setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        setSurfaceTextureListener(this);
    }

    /** 插在 anchor（通知栈）之前：栈背景之上、卡片之下；anchor 不在 host 里就插最底。 */
    static SystemUiNotificationGlassView attachInto(ViewGroup host, View anchor,
                                                    SystemUiNotificationGlassSession session) {
        if (host == null || session == null) return null;
        SystemUiNotificationGlassView view = new SystemUiNotificationGlassView(host, session);
        int index = anchor != null ? host.indexOfChild(anchor) : 0;
        if (index < 0) index = 0;
        host.addView(view, index, new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
        return view;
    }

    @Override
    public void onSurfaceTextureAvailable(SurfaceTexture texture, int width, int height) {
        try {
            surface = new Surface(texture);
            session.attachOutput(surface, width, height);
        } catch (Throwable error) {
            Api101Bridge.log("[DC][NotifGlass] output surface failed", error);
        }
    }

    @Override
    public void onSurfaceTextureSizeChanged(SurfaceTexture texture, int width, int height) {
        session.resizeOutput(width, height);
    }

    @Override
    public boolean onSurfaceTextureDestroyed(SurfaceTexture texture) {
        session.detachOutput(surface);
        surface = null;
        return true;
    }

    @Override
    public void onSurfaceTextureUpdated(SurfaceTexture texture) {
    }
}
