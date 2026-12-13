package com.hellovoid.liquiddock;

import android.view.View;
import android.view.ViewGroup;

import java.lang.ref.WeakReference;
import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.WeakHashMap;

/**
 * Synchronously samples the real Security Center material carriers when Folme mutates their
 * stable View properties. This is observation only: LiquidDock never supplies animation values.
 */
final class SecurityCenterMaterialTransformSyncHook {
    private static final class Entry {
        final WeakReference<View> viewRef;
        final WeakReference<SecurityCenterGlassSinkView> sinkRef;

        Entry(View view, SecurityCenterGlassSinkView sink) {
            this.viewRef = new WeakReference<>(view);
            this.sinkRef = new WeakReference<>(sink);
        }
    }

    private static final Entry[] EMPTY = new Entry[0];
    private static final Object LOCK = new Object();
    private static final Map<View, WeakReference<SecurityCenterGlassSinkView>> SINKS =
            new WeakHashMap<>();
    private static volatile Entry[] snapshot = EMPTY;
    private static boolean installed;

    private SecurityCenterMaterialTransformSyncHook() {}

    static void install() {
        synchronized (LOCK) {
            if (installed) return;
            installed = true;
        }
        hookFloatSetter("setScaleX");
        hookFloatSetter("setScaleY");
        hookFloatSetter("setTranslationX");
        hookFloatSetter("setTranslationY");
        hookFloatSetter("setAlpha");
        hookLayoutParams();
    }

    static void bind(View material, SecurityCenterGlassSinkView sink) {
        if (material == null || sink == null) return;
        install();
        synchronized (LOCK) {
            SINKS.put(material, new WeakReference<>(sink));
            rebuildSnapshotLocked();
        }
    }

    static void unbind(View material, SecurityCenterGlassSinkView sink) {
        if (material == null) return;
        synchronized (LOCK) {
            WeakReference<SecurityCenterGlassSinkView> ref = SINKS.get(material);
            SecurityCenterGlassSinkView current = ref != null ? ref.get() : null;
            if (current == null || current == sink) SINKS.remove(material);
            rebuildSnapshotLocked();
        }
    }

    private static void rebuildSnapshotLocked() {
        if (SINKS.isEmpty()) {
            snapshot = EMPTY;
            return;
        }
        List<Entry> list = new ArrayList<>(SINKS.size());
        for (Map.Entry<View, WeakReference<SecurityCenterGlassSinkView>> e : SINKS.entrySet()) {
            View v = e.getKey();
            SecurityCenterGlassSinkView s = e.getValue() != null ? e.getValue().get() : null;
            if (v != null && s != null) list.add(new Entry(v, s));
        }
        snapshot = list.isEmpty() ? EMPTY : list.toArray(new Entry[0]);
    }

    private static void hookFloatSetter(String name) {
        try {
            Method method = HookUtil.findMethodExact(
                    View.class, name, new Class<?>[]{float.class});
            HookUtil.hook(method, chain -> {
                Object result = chain.proceed(chain.getArgs().toArray(new Object[0]));
                notifyMutation(chain.getThisObject());
                return result;
            });
        } catch (Throwable error) {
            log("failed to hook View." + name, error);
        }
    }

    private static void hookLayoutParams() {
        try {
            Method method = HookUtil.findMethodExact(
                    View.class, "setLayoutParams",
                    new Class<?>[]{ViewGroup.LayoutParams.class});
            HookUtil.hook(method, chain -> {
                Object result = chain.proceed(chain.getArgs().toArray(new Object[0]));
                notifyMutation(chain.getThisObject());
                return result;
            });
        } catch (Throwable error) {
            log("failed to hook View.setLayoutParams", error);
        }
    }

    private static void notifyMutation(Object receiver) {
        Entry[] current = snapshot;
        if (current.length == 0 || !(receiver instanceof View)) return;
        for (int i = 0; i < current.length; i++) {
            Entry e = current[i];
            if (e.viewRef.get() == receiver) {
                SecurityCenterGlassSinkView sink = e.sinkRef.get();
                if (sink != null) sink.onNativeMaterialTransformMutated();
                return;
            }
        }
    }

    private static void log(String message, Throwable error) {
        try {
            Api101Bridge.log("[DC][SecurityCenterGlass] transform-sync " + message, error);
        } catch (Throwable ignored) {}
    }
}
