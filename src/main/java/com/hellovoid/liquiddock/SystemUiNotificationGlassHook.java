package com.hellovoid.liquiddock;

import android.graphics.drawable.Drawable;
import android.view.View;

import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.HashMap;
import java.util.Map;

/**
 * 把 SystemUI 的柔光玻璃（OS4 MiGlass 材质）换成 LiquidDock 的 Prismal 液态玻璃。
 *
 * <p>反编译 SystemUI 17.03.260226.r 取证：{@code NotificationRowGlassEffect.apply} 先跑
 * {@code NotificationRowBlurEffect}（装自定义背景 + 视图模糊），再对
 * {@code getBackgroundNormal()} 调 {@code MiGlassCompat.setMiGlassCompat(view, 42 参数)} 和
 * {@code setMiViewMaterialTypeCompat(1, view)} —— 柔光玻璃就挂在这个背景视图上；控制中心的玻璃
 * 走插件里的 {@code MiBackgroundStyle} → 反射 {@code View.setMiGlass}。
 *
 * <p>替换 = 改 {@code mBackground} 为 {@link SystemUiGlassCardDrawable}，并在 {@code android.view.View}
 * 的材质入口上对这批视图放空，系统就不再叠自己的玻璃；视图模糊也一并关掉，否则 SF 模糊和
 * Prismal 的折射会叠成两层。
 */
final class SystemUiNotificationGlassHook {
    private static final String TAG = "[DC][NotifGlass]";
    private static final String BACKGROUND =
            "com.android.systemui.statusbar.notification.row.NotificationBackgroundView";
    private static final String BLUR_COMPAT = "com.miui.systemui.util.MiBlurCompat";
    private static final String CC_PREFIX = "miui.systemui.controlcenter";
    private static final String THEME_BACKGROUND = "theme_background";

    private static final Api102HookDomain DOMAIN =
            Api102HookDomain.forProcess("systemui.notification.glass");
    private static final Map<Integer, Boolean> ID_NAMES = new HashMap<>();

    private static volatile LiquidDockConfig.Glass glassConfig;
    private static volatile Field backgroundField;
    private static volatile Field radiiField;
    private static boolean installed;
    private static boolean initWarned;
    private static int swaps;
    private static int suppressed;
    private static int failures;

    private SystemUiNotificationGlassHook() {}

    static synchronized void install(ClassLoader classLoader, LiquidDockConfig.Glass glass,
                                     boolean coreEnabled) {
        if (installed || classLoader == null || glass == null) return;
        if (!coreEnabled || !glass.enabled || !glass.systemUiNotificationGlass) return;
        glassConfig = glass;
        try {
            DOMAIN.begin();

            Class<?> backgroundClass = Class.forName(BACKGROUND, false, classLoader);
            Field fBackground = HookUtil.findField(backgroundClass, "mBackground");
            Field fRadii = HookUtil.findField(backgroundClass, "mCornerRadii");
            Method setCustomBackground = HookUtil.findMethodExact(backgroundClass,
                    "setCustomBackground", new Class<?>[]{Drawable.class});
            backgroundField = fBackground;
            radiiField = fRadii;
            DOMAIN.hook(setCustomBackground, chain -> {
                Object result = chain.proceed();
                Object self = chain.getThisObject();
                if (self instanceof View) {
                    DOMAIN.runActiveSideEffect(() -> swapNotificationBackground((View) self));
                }
                return result;
            });

            installMaterialSuppression(classLoader);

            Method attach = null;
            for (Method m : View.class.getDeclaredMethods()) {
                if ("dispatchAttachedToWindow".equals(m.getName()) && m.getParameterCount() == 2) {
                    attach = m;
                    break;
                }
            }
            if (attach != null) {
                attach.setAccessible(true);
                DOMAIN.hook(attach, chain -> {
                    Object result = chain.proceed();
                    Object self = chain.getThisObject();
                    if (self instanceof View) {
                        View view = (View) self;
                        DOMAIN.runActiveSideEffect(() -> {
                            if (BACKGROUND.equals(view.getClass().getName())) {
                                probeNativeEndpoint(view);
                            }
                            if (BACKGROUND.equals(view.getClass().getName())) {
                                scheduleGlassSession(view);
                            }
                        });
                    }
                    return result;
                });
            }

            DOMAIN.commit();
            installed = true;
            Api101Bridge.log(TAG + " installed (notification cards + control center)");
            NotifGlassDiag.log( "notif glass hooks installed, ready="
                    + (SystemUiGlassCardRenderer.get() != null));
        } catch (Throwable error) {
            if (DOMAIN.state() == Api102HookDomain.State.INSTALLING
                    || DOMAIN.state() == Api102HookDomain.State.BLOCKED) {
                installed = !DOMAIN.abort();
            } else {
                installed = false;
            }
            Api101Bridge.log(TAG + " install failed", error);
        }
    }

    /** 柔光玻璃的两个开关都在 android.view.View 上：参数（setMiGlass）和材质类型。 */
    private static void installMaterialSuppression(ClassLoader classLoader) throws Exception {
        Method setMiGlass = HookUtil.findMethodExact(View.class, "setMiGlass",
                new Class<?>[]{float[].class});
        DOMAIN.hook(setMiGlass, chain -> {
            Object self = chain.getThisObject();
            if (self instanceof View && isPrismalSurface((View) self)) {
                noteSuppressed("setMiGlass");
                return null;
            }
            return chain.proceed();
        });

        Method setMaterial = HookUtil.findMethodExact(View.class, "setMiViewMaterialType",
                new Class<?>[]{int.class});
        DOMAIN.hook(setMaterial, chain -> {
            Object self = chain.getThisObject();
            Object type = chain.getArg(0);
            if (self instanceof View && type instanceof Integer && (Integer) type != 0
                    && isPrismalSurface((View) self)) {
                noteSuppressed("setMiViewMaterialType");
                return null;
            }
            return chain.proceed();
        });

        try {
            Class<?> blurCompat = Class.forName(BLUR_COMPAT, false, classLoader);
            Method blurMode = HookUtil.findMethodExact(blurCompat, "setMiViewBlurModeCompat",
                    new Class<?>[]{int.class, View.class});
            DOMAIN.hook(blurMode, chain -> {
                Object view = chain.getArg(1);
                Object mode = chain.getArg(0);
                if (view instanceof View && mode instanceof Integer && (Integer) mode != 0
                        && isPrismalSurface((View) view)) {
                    noteSuppressed("setMiViewBlurMode");
                    return null;
                }
                return chain.proceed();
            });
        } catch (Throwable error) {
            Api101Bridge.log(TAG + " blur suppression unavailable", error);
        }
    }

    private static android.content.Context currentApplication() {
        try {
            Class<?> activityThread = Class.forName("android.app.ActivityThread", false,
                    ClassLoader.getSystemClassLoader());
            Object app = activityThread.getMethod("currentApplication").invoke(null);
            return app instanceof android.content.Context ? (android.content.Context) app : null;
        } catch (Throwable error) {
            return null;
        }
    }

    private static boolean probed;
    private static SystemUiNotificationGlassSession glassSession;
    private static SystemUiNotificationGlassView glassOverlay;
    private static final java.util.Map<View, SystemUiNotificationGlassView> CARD_VIEWS =
            new java.util.WeakHashMap<>();

    /**
     * 让卡片里的 Prismal 层严格贴合系统算出的背景矩形：分组卡片每一行的宽度/圆角/落点都不同，
     * 铺满 View 外框会把接缝和圆角画错。
     */
    private static void syncCardViewLayouts() {
        for (java.util.Map.Entry<View, SystemUiNotificationGlassView> entry
                : new java.util.ArrayList<>(CARD_VIEWS.entrySet())) {
            View card = entry.getKey();
            SystemUiNotificationGlassView texture = entry.getValue();
            if (card == null || texture == null) continue;
            android.graphics.Rect rect = SystemUiGlassGeometry.resolve(card);
            if (rect.width() <= 0 || rect.height() <= 0) continue;
            android.view.ViewGroup.LayoutParams params = texture.getLayoutParams();
            if (!(params instanceof android.widget.FrameLayout.LayoutParams)) continue;
            android.widget.FrameLayout.LayoutParams frame =
                    (android.widget.FrameLayout.LayoutParams) params;
            if (frame.width == rect.width() && frame.height == rect.height()
                    && frame.leftMargin == rect.left && frame.topMargin == rect.top) continue;
            frame.width = rect.width();
            frame.height = rect.height();
            frame.leftMargin = rect.left;
            frame.topMargin = rect.top;
            texture.setLayoutParams(frame);
        }
    }
    private static final java.util.Map<View, Drawable> previousBackgrounds =
            new java.util.WeakHashMap<>();

    static Drawable previousBackground(View view) {
        return previousBackgrounds.get(view);
    }
    private static final String STACK =
            "com.android.systemui.statusbar.notification.stack.NotificationStackScrollLayout";

    /**
     * 一次性探测：通知卡片的 ViewRoot 有没有可用的原生 PassBlur endpoint。
     * 有 —— 就能照 launcher 的做法零拷贝接管，不用抓屏回读。
     */
    private static void probeNativeEndpoint(View view) {
        if (probed) return;
        probed = true;
        try {
            RootPassBlurEndpointBridge.Endpoint endpoint =
                    RootPassBlurEndpointBridge.inspect(view);
            String state = endpoint == null ? "null" : ("valid=" + endpoint.isValid()
                    + " surf=" + endpoint.surfaceWidth + "x" + endpoint.surfaceHeight
                    + " buf=" + endpoint.bufferWidth + "x" + endpoint.bufferHeight
                    + " rot=" + endpoint.rotation
                    + " seq=" + endpoint.surfaceSequenceId
                    + " layer=" + endpoint.rootLayerId);
            NotifGlassDiag.log( "passblur endpoint " + state
                    + " host=" + view.getClass().getName()
                    + " root=" + (view.getRootView() == null ? "-"
                    : view.getRootView().getClass().getName()));
        } catch (Throwable error) {
            NotifGlassDiag.log( "passblur endpoint probe failed", error);
        }
    }

    /**
     * 通知栈挂上来后建一个 session：绑原生 PassBlur，叠加层插在栈的 0 号位（栈背景之上、
     * 卡片之下）。卡片背景此刻起透明，玻璃全部由叠加层提供。
     */
    private static android.view.ViewGroup findStackAncestor(View view) {
        android.view.ViewParent parent = view.getParent();
        while (parent instanceof View) {
            View current = (View) parent;
            if (STACK.equals(current.getClass().getName())
                    && current instanceof android.view.ViewGroup) {
                return (android.view.ViewGroup) current;
            }
            parent = current.getParent();
        }
        return null;
    }

    private static int sessionRetries;
    /** -1 未判定 / 1 允许 / 0 已封禁（本进程内永久不再建 session）。 */
    private static int guardState = -1;

    /**
     * 建 session 不能发生在框架的 dispatchAttachedToWindow 同步路径里（上一版崩在这里），
     * 统一 post 到下一帧，并且等根视图真正完成布局。
     */
    private static void scheduleGlassSession(View card) {
        LiquidDockConfig.Glass config = glassConfig;
        if (config == null || !config.systemUiNotificationGlass) return;
        if (glassSession != null) return;
        final View rootView = card.getRootView();
        if (!(rootView instanceof android.view.ViewGroup)) return;
        final android.view.ViewGroup root = (android.view.ViewGroup) rootView;
        if (root.getWidth() <= 0 || root.getHeight() <= 0) {
            if (sessionRetries++ < 40) {
                root.postDelayed(() -> scheduleGlassSession(card), 50);
            }
            return;
        }
        root.post(() -> createGlassSession(root, card));
    }

    private static void createGlassSession(android.view.ViewGroup root, View card) {
        SystemUiNotificationGlassSession session = null;
        try {
            LiquidDockConfig.Glass config = glassConfig;
            if (config == null || !config.systemUiNotificationGlass) return;
            if (glassSession != null) return;
            if (guardState < 0) {
                guardState = SystemUiNotificationGlassGuard.allow(root.getContext(),
                        new android.os.Handler(android.os.Looper.getMainLooper())) ? 1 : 0;
                if (guardState == 0) {
                    NotifGlassDiag.log(
                            "notif glass crash guard blocked start (permanent this process)");
                }
            }
            if (guardState != 1) return;
            // 不做全屏叠加层：Prismal 直接放进每张卡片自己的 NotificationBackgroundView，
            // 和桌面 dock 的 install(host.addView(gpuBackdrop)) 同一结构。
            android.view.ViewGroup stack = findStackAncestor(card);
            session = new SystemUiNotificationGlassSession(root, root, config);
            session.start(root.getWidth(), root.getHeight());
            glassSession = session;
            NotifGlassDiag.log("session ready root=" + root.getWidth() + "x" + root.getHeight()
                    + " source=NotificationBackgroundView");
            startGeometryTicker(root, stack);
        } catch (Throwable error) {
            NotifGlassDiag.log( "notif glass session failed", error);
            Api101Bridge.log(TAG + " session failed; keeping stock glass", error);
            if (session != null) {
                try { session.shutdown(); } catch (Throwable ignored) { }
            }
            glassSession = null;
        }
    }

    /** session 退场：摘掉叠加层、停掉 ticker、允许下次重建。 */
    static void onSessionClosed() {
        try {
            new android.os.Handler(android.os.Looper.getMainLooper()).post(() -> {
                SystemUiNotificationGlassView overlay = glassOverlay;
                glassOverlay = null;
                if (overlay != null && overlay.getParent() instanceof android.view.ViewGroup) {
                    ((android.view.ViewGroup) overlay.getParent()).removeView(overlay);
                }
                glassSession = null;
                if (geometryTicker != null) {
                    android.view.Choreographer.getInstance().removeFrameCallback(geometryTicker);
                    geometryTicker = null;
                }
            });
        } catch (Throwable error) {
            Api101Bridge.log(TAG + " session close failed", error);
        }
    }

    private static android.view.Choreographer.FrameCallback geometryTicker;

    /**
     * 屏幕刷新驱动：每帧按 View 树的当前位置刷新卡片矩形，再让 session 用缓存的背景纹理重画。
     * 之前只在 PassBlur producer 出帧时渲染，卡片一滚动画面就冻住。
     */
    private static void startGeometryTicker(android.view.ViewGroup root, final android.view.View stack) {
        if (geometryTicker != null) return;
        final android.view.Choreographer choreographer = android.view.Choreographer.getInstance();
        geometryTicker = new android.view.Choreographer.FrameCallback() {
            private boolean wasShown;

            @Override
            public void doFrame(long frameTimeNanos) {
                if (glassSession == null) {
                    geometryTicker = null;
                    return;
                }
                try {
                    boolean shown = root.isShown();
                    if (shown && !wasShown && glassSession != null) glassSession.onShadeShown();
                    wasShown = shown;
                    if (shown || !CARD_VIEWS.isEmpty()) {
                        // 层的尺寸固定为卡片自身大小：逐帧改尺寸会让 Surface 反复重建，
                        // 滚动/展开时背景会抖。位置由卡片本身带着走。
                        SystemUiNotificationGlassNodes.refreshAll();
                        glassSession.requestFrame();
                    }
                } catch (Throwable error) {
                    Api101Bridge.log(TAG + " geometry ticker failed", error);
                    geometryTicker = null;
                    return;
                }
                choreographer.postFrameCallback(this);
            }
        };
        choreographer.postFrameCallback(geometryTicker);
    }

    private static void noteSuppressed(String what) {
        if (suppressed++ < 6) {
            Api101Bridge.log(TAG + " suppressed " + what + " (Prismal owns this view)");
        }
    }

    /** 已经由 Prismal 负责玻璃的视图：通知卡片背景，或控制中心的 theme_background。 */
    private static boolean isPrismalSurface(View view) {
        if (!SystemUiNotificationGlassSession.isActive()) return false;
        try {
            if (view.getBackground() instanceof SystemUiGlassCardDrawable) return true;
            if (BACKGROUND.equals(view.getClass().getName())) return true;
            return THEME_BACKGROUND.equals(idName(view));
        } catch (Throwable error) {
            return false;
        }
    }

    private static String idName(View view) {
        int id = view.getId();
        if (id == View.NO_ID) return null;
        Boolean theme = ID_NAMES.get(id);
        if (theme == null) {
            theme = Boolean.FALSE;
            try {
                theme = THEME_BACKGROUND.equals(view.getResources().getResourceEntryName(id));
            } catch (Throwable ignored) { }
            ID_NAMES.put(id, theme);
        }
        return theme ? THEME_BACKGROUND : null;
    }

    private static boolean ensureRenderer(View view) {
        LiquidDockConfig.Glass config = glassConfig;
        if (config == null) return false;
        boolean ready = SystemUiGlassCardRenderer.ensure(
                config, view.getResources().getDisplayMetrics().density);
        if (ready) {
            SystemUiGlassCardBackdrop.get().attach(view.getContext());
        } else if (!initWarned) {
            initWarned = true;
            Api101Bridge.log(TAG + " prismal unavailable; keeping stock glass");
        }
        return ready;
    }

    /**
     * 背景层替换：直接改 {@code mBackground}（onDraw 画的就是它），系统算好的 bounds/裁剪不变。
     * Prismal 没起来就什么都不做 —— 宁可留系统柔光玻璃，也不留一张空白卡片。
     */
    private static final java.util.Map<View, Boolean> CANDIDATES = new java.util.WeakHashMap<>();

    /**
     * 只在 Prismal 真正出帧之后才替换卡片背景。出帧之前一律保留系统柔光玻璃 —— 否则
     * setCustomBackground(null) 时原背景本来是 null，替换后会变成一张全透明卡片。
     */
    private static void swapNotificationBackground(View view) {
        try {
            LiquidDockConfig.Glass config = glassConfig;
            if (config == null || !config.systemUiNotificationGlass) return;
            CANDIDATES.put(view, Boolean.TRUE);
            SystemUiNotificationGlassNodes.register(view, null);
            if (!SystemUiNotificationGlassSession.isActive()) return;
            performSwap(view);
        } catch (Throwable error) {
            if (failures++ < 5) Api101Bridge.log(TAG + " swap failed", error);
        }
    }

    /** 首帧到达：把已经登记过的卡片一次性换成 Prismal 背景。 */
    static void onSessionActive() {
        try {
            new android.os.Handler(android.os.Looper.getMainLooper()).post(() -> {
                for (View view : new java.util.ArrayList<>(CANDIDATES.keySet())) {
                    try {
                        performSwap(view);
                    } catch (Throwable error) {
                        Api101Bridge.log(TAG + " late swap failed", error);
                    }
                }
                NotifGlassDiag.log(
                        "notif glass took over " + CANDIDATES.size() + " card(s)");
            });
        } catch (Throwable error) {
            Api101Bridge.log(TAG + " activate failed", error);
        }
    }

    /** 会话退场（看门狗/异常）：把原背景还回去。 */
    static void onSessionInactive() {
        try {
            new android.os.Handler(android.os.Looper.getMainLooper()).post(() -> {
                Field field = backgroundField;
                if (field == null) return;
                for (java.util.Map.Entry<View, Drawable> entry
                        : new java.util.ArrayList<>(previousBackgrounds.entrySet())) {
                    try {
                        field.set(entry.getKey(), entry.getValue());
                        entry.getKey().invalidate();
                    } catch (Throwable ignored) { }
                }
                previousBackgrounds.clear();
            });
        } catch (Throwable error) {
            Api101Bridge.log(TAG + " restore failed", error);
        }
    }

    private static void performSwap(View view) {
        try {
            Field fBackground = backgroundField;
            Field fRadii = radiiField;
            if (fBackground == null) return;
            Object current = fBackground.get(view);
            if (current instanceof SystemUiGlassCardDrawable) {
                view.invalidate();
                return;
            }
            if (current instanceof Drawable) previousBackgrounds.put(view, (Drawable) current);
            SystemUiGlassCardDrawable drawable = new SystemUiGlassCardDrawable();
            if (fRadii != null) {
                try {
                    Object radii = fRadii.get(view);
                    if (radii instanceof float[]) drawable.setCornerRadii((float[]) radii);
                } catch (Throwable ignored) { }
            }
            drawable.setCallback(view);
            fBackground.set(view, drawable);
            SystemUiNotificationGlassNodes.register(view, drawable);
            if (view instanceof android.view.ViewGroup) {
                SystemUiNotificationGlassView attached =
                        SystemUiNotificationGlassView.attachIntoCard(
                                (android.view.ViewGroup) view, glassSession);
                if (attached != null) CARD_VIEWS.put(view, attached);
            }
            if (swaps++ < 5) {
                Api101Bridge.log(TAG + " prismal background " + view.getWidth() + "x"
                        + view.getHeight());
            }
            view.invalidate();
        } catch (Throwable error) {
            if (failures++ < 5) Api101Bridge.log(TAG + " swap failed", error);
        }
    }

    /** 控制中心的 theme_background 在插件 APK 里，但视图 attach 走的是 SystemUI 进程的 View。 */
    private static void swapControlCenterBackground(View view) {
        try {
            if (!THEME_BACKGROUND.equals(idName(view))) return;
            // 没出帧前一律不动系统背景，否则就是"透明 0 玻璃"
            if (!SystemUiNotificationGlassSession.isActive()) return;
            if (view.getBackground() instanceof SystemUiGlassCardDrawable) return;
            SystemUiGlassCardDrawable drawable = new SystemUiGlassCardDrawable();
            drawable.setCallback(view);
            view.setBackground(drawable);
            SystemUiNotificationGlassNodes.register(view, drawable);
            if (view instanceof android.view.ViewGroup) {
                SystemUiNotificationGlassView attached =
                        SystemUiNotificationGlassView.attachIntoCard(
                                (android.view.ViewGroup) view, glassSession);
                if (attached != null) CARD_VIEWS.put(view, attached);
            }
            view.invalidate();
            Api101Bridge.log(TAG + " control center background " + view.getWidth() + "x"
                    + view.getHeight() + " class=" + view.getClass().getName());
        } catch (Throwable error) {
            Api101Bridge.log(TAG + " control center swap failed", error);
        }
    }
}
