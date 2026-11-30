package com.hellovoid.liquiddock;

import android.view.View;

import java.lang.reflect.Method;

/**
 * 直接接管原生柔光玻璃的参数管线。
 *
 * <p>不新建容器、不额外绘制：SystemUI 把玻璃参数交给 {@code MiGlassCompat.setMiGlassCompat(View, float[])}
 * → {@code View.setMiGlass(float[])}，由系统渲染器出图。我们只替换这 42 个 float，
 * 层级、裁剪、滚动、缩放、AOD/锁屏变体全部保持原生。
 *
 * <p>参数槽位来自 aapt2 反编译（见 docs/systemui-glass-os4.md）：
 * [10..13] 边缘/折射衰减、[14][15][23] 高光与透明度、[19..22] 边缘光长度与厚度、
 * [28..34] 色散/菲涅尔/高光形态。
 */
final class SystemUiGlassParamHook {
    private static final String TAG = "[DC][GlassParam]";
    private static final String COMPAT = "com.miui.systemui.util.MiGlassCompat";

    /** notification_glass_params_normal 原值，作为基线。 */
    private static final float[] BASE = new float[]{
            0.67f, 0.16f, 0.09f, 0f, 0.24f, 1.4f, -0.02f, 0.30f, 0.6f, 1.0f,
            0.03f, 1.0f, 1.0f, 1.0f, 0.10f, 0.2f, 0.3f, 1.0f, 1.0f, 72.0f,
            3.8f, 80.0f, 800.0f, 1.2f, 1.0f, -0.4f, 0.6f, -0.8f, 1.4f, 0.7f,
            0.8f, 1.15f, 4.0f, 2.0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f, 0f
    };

    private static volatile float[] preset;
    private static boolean installed;
    private static int applied;

    private SystemUiGlassParamHook() {}

    static synchronized void install(ClassLoader classLoader, LiquidDockConfig.Glass glass,
                                     boolean coreEnabled) {
        if (installed || classLoader == null || glass == null || !coreEnabled || !glass.enabled) {
            return;
        }
        preset = buildPreset(glass);
        try {
            Class<?> compat = Class.forName(COMPAT, false, classLoader);
            Method setter = null;
            for (Method method : compat.getDeclaredMethods()) {
                if ("setMiGlassCompat".equals(method.getName())
                        && method.getParameterCount() == 2
                        && method.getParameterTypes()[0] == View.class
                        && method.getParameterTypes()[1] == float[].class) {
                    setter = method;
                    break;
                }
            }
            if (setter == null) {
                Api101Bridge.log(TAG + " setMiGlassCompat not found");
                return;
            }
            setter.setAccessible(true);
            Api102HookDomain domain = Api102HookDomain.forProcess("systemui.glass.params");
            domain.begin();
            domain.hook(setter, chain -> {
                Object[] args = chain.getArgs().toArray();
                if (args.length == 2 && args[1] instanceof float[]) {
                    args[1] = preset;
                }
                Object result = chain.proceed(args);
                if (applied++ < 3) {
                    NotifGlassDiag.log("native glass params applied #" + applied);
                }
                return result;
            });
            domain.commit();
            installed = true;
            NotifGlassDiag.log("native glass param hook installed");
        } catch (Throwable error) {
            Api101Bridge.log(TAG + " install failed", error);
            NotifGlassDiag.log("native glass param hook failed", error);
        }
    }

    /**
     * 把 Prismal 的观感投影到原生槽位：边缘折射更强、边缘光更长更细、色散更高、底色更淡。
     * 每个槽位只做强度缩放，保持系统参数之间的相对关系，避免调出非法组合。
     */
    private static float[] buildPreset(LiquidDockConfig.Glass glass) {
        float[] values = BASE.clone();
        float strength = 0.6f;
        // 底色/透明度：Prismal 更通透
        values[0] = lerp(values[0], 0.30f, strength);
        // 边缘折射衰减（[10..13]）
        values[10] = lerp(values[10], 0.16f, strength);
        values[11] = lerp(values[11], 1.5f, strength);
        values[12] = lerp(values[12], 1.5f, strength);
        values[13] = lerp(values[13], 1.5f, strength);
        // 高光强度
        values[14] = lerp(values[14], 0.20f, strength);
        values[15] = lerp(values[15], 0.26f, strength);
        values[23] = lerp(values[23], 1.35f, strength);
        // 边缘光长度/厚度
        values[20] = lerp(values[20], 4.6f, strength);
        values[21] = lerp(values[21], 110f, strength);
        values[22] = lerp(values[22], 900f, strength);
        // 色散 / 菲涅尔 / 高光形态
        values[28] = lerp(values[28], 1.9f, strength);
        values[29] = lerp(values[29], 0.95f, strength);
        values[30] = lerp(values[30], 1.15f, strength);
        values[31] = lerp(values[31], 1.2f, strength);
        values[32] = lerp(values[32], 5.0f, strength);
        values[33] = lerp(values[33], 2.6f, strength);
        return values;
    }

    private static float lerp(float from, float to, float t) {
        return from + (to - from) * t;
    }
}
