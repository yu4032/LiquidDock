#ifndef LD_WIDGET_1X1_SCALE_HOOKS_H
#define LD_WIDGET_1X1_SCALE_HOOKS_H

#include "widget_1x1_scale_decode.h"

static inline size_t ld_w1x1_tlab_avail(const struct ld_dart_context *c)
{
    if (!c || !c->x[26]) return 0;
    uintptr_t top = *(const uintptr_t *)(c->x[26] + g_w1x1_scale.tlab_top_off);
    uintptr_t end = *(const uintptr_t *)(c->x[26] + g_w1x1_scale.tlab_top_off + sizeof(uintptr_t));
    return end > top ? (size_t)(end - top) : 0;
}

static inline void ld_w1x1_prewarm_tlab(struct ld_dart_context *c, size_t min_bytes)
{
    if (!g_w1x1_scale.ready || !g_w1x1_scale.alloc_double_slow) return;
    size_t target = min_bytes < 4096u ? min_bytes : 4096u;
    if (ld_w1x1_tlab_avail(c) >= target) return;
    uint64_t dummy_args[8] = { 0 };
    for (int i = 0; i < 64 && ld_w1x1_tlab_avail(c) < target; i++) {
        (void)ld_dart_call_raw(c, g_w1x1_scale.alloc_double_slow, dummy_args, 0);
    }
}

static inline uintptr_t ld_w1x1_make_sized_box(struct ld_dart_context *c, uintptr_t child, uintptr_t dw, uintptr_t dh)
{
    uint64_t empty[8] = { 0 };
    uintptr_t sb = (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale.alloc_sized_box, empty, 0);
    if (!(sb & 1) || sb == c->x[22]) return 0;
    uint32_t dw32 = (uint32_t)dw, dh32 = (uint32_t)dh, ch32 = (uint32_t)child;
    memcpy((void *)(sb + g_w1x1_scale.off_sb_w), &dw32, sizeof dw32);
    memcpy((void *)(sb + g_w1x1_scale.off_sb_h), &dh32, sizeof dh32);
    memcpy((void *)(sb + g_w1x1_scale.off_sb_child), &ch32, sizeof ch32);
    return sb;
}

static uintptr_t ld_w1x1_wrap_scale_2x(struct ld_dart_context *c, uintptr_t child, double target_w, double target_h)
{
    if (!g_w1x1_scale.ready || !child || !(child & 1) || child == c->x[22]) return 0;
    if (!isfinite(target_w) || !isfinite(target_h) || target_w <= 0.0 || target_h <= 0.0) return 0;
    if (ld_w1x1_tlab_avail(c) < 640u) {
        ld_blog("OS4 widget scale skipped: low TLAB=%zu", ld_w1x1_tlab_avail(c));
        return 0;
    }

    double hw = target_w * 0.5;
    double hh = target_h * 0.5;
    uint64_t args[8] = { 0 };
    uintptr_t dw_in = (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale.alloc_double_slow, args, 0);
    uintptr_t dh_in = (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale.alloc_double_slow, args, 0);
    uintptr_t dw_out = (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale.alloc_double_slow, args, 0);
    uintptr_t dh_out = (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale.alloc_double_slow, args, 0);
    if (!(dw_in & 1) || !(dh_in & 1) || !(dw_out & 1) || !(dh_out & 1) ||
        dw_in == c->x[22] || dh_in == c->x[22] || dw_out == c->x[22] || dh_out == c->x[22]) {
        return 0;
    }
    memcpy((void *)(dw_in + 7), &hw, sizeof hw);
    memcpy((void *)(dh_in + 7), &hh, sizeof hh);
    memcpy((void *)(dw_out + 7), &target_w, sizeof target_w);
    memcpy((void *)(dh_out + 7), &target_h, sizeof target_h);

    uintptr_t sb_in = ld_w1x1_make_sized_box(c, child, dw_in, dh_in);
    if (!sb_in) return 0;

    uintptr_t tr = (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale.alloc_transform, args, 0);
    if (!(tr & 1) || tr == c->x[22]) return 0;
    uint64_t ts_args_desc = *(const uint64_t *)(c->x[27] + g_w1x1_scale.ts_args_pp_off);
    uint64_t ts_args[8] = { 0, tr, sb_in, 0, ts_args_desc, 0, 0, 0 };
    if (g_w1x1_scale.ts_scale_boxed_stack) {
        /* [LEGACY-COMPAT] 旧版桌面（如 8.01.02.9261）：Transform.scale 要求装箱 Double 压入 Dart 栈 [x15]。 */
        uintptr_t d_scale = (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale.alloc_double_slow, args, 0);
        if (!(d_scale & 1) || d_scale == c->x[22]) return 0;
        double sv = 2.0;
        memcpy((void *)(d_scale + 7), &sv, sizeof sv);
        (void)ld_dart_call_raw(c, g_w1x1_scale.ctor_transform_scale, ts_args, d_scale);
    } else {
        (void)ld_dart_call_raw_d0(c, g_w1x1_scale.ctor_transform_scale, ts_args, 2.0);
    }

    uintptr_t ob = (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale.alloc_overflow_box, args, 0);
    if (!(ob & 1) || ob == c->x[22]) return 0;
    uintptr_t pp = c->x[27];
    uint32_t align32 = (uint32_t)(*(const uint64_t *)(pp + g_w1x1_scale.ob_align_pp_off));
    uint32_t fit32 = (uint32_t)(*(const uint64_t *)(pp + g_w1x1_scale.ob_fit_pp_off));
    uint32_t hw32 = (uint32_t)dw_in;
    uint32_t hh32 = (uint32_t)dh_in;
    uint32_t tr32 = (uint32_t)tr;
    memcpy((void *)(ob + g_w1x1_scale.off_ob_align), &align32, sizeof align32);
    /* Constrain inner Transform+SizedBox cleanly to exact (hw, hh) even inside tight parent (w, h). */
    memcpy((void *)(ob + g_w1x1_scale.off_ob_maxw - 4u), &hw32, sizeof hw32);
    memcpy((void *)(ob + g_w1x1_scale.off_ob_maxw), &hw32, sizeof hw32);
    memcpy((void *)(ob + g_w1x1_scale.off_ob_maxh - 4u), &hh32, sizeof hh32);
    memcpy((void *)(ob + g_w1x1_scale.off_ob_maxh), &hh32, sizeof hh32);
    memcpy((void *)(ob + g_w1x1_scale.off_ob_fit), &fit32, sizeof fit32);
    memcpy((void *)(ob + g_w1x1_scale.off_ob_child), &tr32, sizeof tr32);

    return ld_w1x1_make_sized_box(c, ob, dw_out, dh_out);
}

static inline uintptr_t ld_w1x1_obx_container(struct ld_dart_context *c)
{
    uintptr_t closure = c->x[15] ? *(const uintptr_t *)c->x[15] : 0;
    if (!closure || !(closure & 1) || closure == c->x[22]) return 0;
    uintptr_t ctx = ld_heap_pointer(c, closure, 0x17u);
    if (!ctx) return 0;
    return ld_heap_pointer(c, ctx, g_w1x1_scale.off_obx_wc);
}

static inline double ld_w1x1_read_boxed_double(struct ld_dart_context *c, uintptr_t boxed, double fallback)
{
    if (!boxed || !(boxed & 1) || boxed == c->x[22]) return fallback;
    double v = fallback;
    if (!ld_read_heap(boxed + 7, &v, sizeof v) || !isfinite(v)) return fallback;
    return v;
}

__attribute__((used)) static int ld_w1x1_on_pad_wrap(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_w1x1_scale.ready) return 0;
    uintptr_t container = c->x[1];
    if (!container || !(container & 1) || container == c->x[22]) return 0;
    uintptr_t item = ld_heap_pointer(c, container, g_w1x1_scale.off_wc_item);
    int64_t osx = 0, osy = 0;
    if (!ld_w1x1_is_enlarged_item(c, item, &osx, &osy)) return 0;

    double target_w = 0.0, target_h = 0.0;
    memcpy(&target_h, c->q[0], sizeof target_h); /* d0 = height */
    memcpy(&target_w, c->q[1], sizeof target_w); /* d1 = width */
    if (!isfinite(target_w) || !isfinite(target_h) || target_w <= 0.0 || target_h <= 0.0) return 0;

    uintptr_t wrapped = ld_w1x1_wrap_scale_2x(c, c->x[2], target_w, target_h);
    if (!wrapped) return 0;

    static unsigned logged;
    if (__atomic_fetch_add(&logged, 1u, __ATOMIC_RELAXED) < 8u) {
        ld_blog("OS4 widget scale pad 2x: orig=%lldx%lld box=%.1fx%.1f -> child=%.1fx%.1f",
                (long long)osx, (long long)osy, target_w, target_h, target_w * 0.5, target_h * 0.5);
    }
    c->x[0] = wrapped;
    return 1;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_pad_wrap, g_w1x1_has_enlarged, ld_w1x1_on_pad_wrap, g_orig_w1x1_pad_wrap)

__attribute__((used)) static int ld_w1x1_on_pad_obx(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_w1x1_scale.ready) return 0;
    uintptr_t wc = ld_w1x1_obx_container(c);
    uintptr_t item = wc ? ld_heap_pointer(c, wc, g_w1x1_scale.off_wc_item) : 0;
    if (ld_w1x1_is_enlarged_item(c, item, NULL, NULL)) {
        ld_w1x1_prewarm_tlab(c, 4096u);
    }
    return 0;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_pad_obx, g_w1x1_has_enlarged, ld_w1x1_on_pad_obx, g_orig_w1x1_pad_obx)

__attribute__((used)) static int ld_w1x1_on_phone_obx(struct ld_dart_context *c)
{
    g_w1x1_pending_wrap.active = 0;
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_w1x1_scale.ready) return 0;
    uintptr_t wc = ld_w1x1_obx_container(c);
    uintptr_t item = wc ? ld_heap_pointer(c, wc, g_w1x1_scale.off_wc_item) : 0;
    int64_t osx = 0, osy = 0;
    if (!ld_w1x1_is_enlarged_item(c, item, &osx, &osy)) return 0;

    ld_w1x1_prewarm_tlab(c, 4096u);
    uint64_t a_wc[8] = { 0, wc, 0, 0, 0, 0, 0, 0 };
    double w = ld_w1x1_read_boxed_double(
        c, (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale_rt[LD_WSCALE_CONTAINER_WIDTH], a_wc, 0), 0.0);
    double h = ld_w1x1_read_boxed_double(
        c, (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale_rt[LD_WSCALE_CONTAINER_HEIGHT], a_wc, 0), 0.0);
    double top_pad = ld_dart_call_raw_f64(c, g_w1x1_scale_rt[LD_WSCALE_TOP_PADDING], a_wc, 0);
    if (isfinite(top_pad) && top_pad > 0.0 && top_pad < h) h -= top_pad;
    if (w > 0.0 && h > 0.0) {
        g_w1x1_pending_wrap.active = 1;
        g_w1x1_pending_wrap.w = w;
        g_w1x1_pending_wrap.h = h;
        g_w1x1_pending_wrap.item = item;
    }
    return 0;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_phone_obx, g_w1x1_has_enlarged, ld_w1x1_on_phone_obx, g_orig_w1x1_phone_obx)

__attribute__((used)) static int ld_w1x1_on_maml_obx(struct ld_dart_context *c)
{
    g_w1x1_pending_wrap.active = 0;
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_w1x1_scale.ready) return 0;
    if (!g_orig_w1x1_maml_update_scale) return 0;
    uintptr_t wc = ld_w1x1_obx_container(c);
    uintptr_t item = wc ? ld_heap_pointer(c, wc, g_w1x1_scale.off_wc_item) : 0;
    int64_t osx = 0, osy = 0;
    if (!ld_w1x1_is_enlarged_item(c, item, &osx, &osy)) return 0;

    ld_w1x1_prewarm_tlab(c, 4096u);
    uint64_t a_wc[8] = { 0, wc, 0, 0, 0, 0, 0, 0 };
    double w = ld_w1x1_read_boxed_double(
        c, (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale_rt[LD_WSCALE_CONTAINER_WIDTH], a_wc, 0), 0.0);
    double h = ld_w1x1_read_boxed_double(
        c, (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale_rt[LD_WSCALE_CONTAINER_HEIGHT], a_wc, 0), 0.0);
    uint32_t is_miui_bool = 0;
    if (ld_read_heap(item + g_ld_off.item_widget_flags, &is_miui_bool, sizeof is_miui_bool) && !(is_miui_bool & 0x10u)) {
        uint64_t a_empty[8] = { 0 };
        double top_pad = ld_dart_call_raw_f64(c, g_w1x1_scale_rt[LD_WSCALE_MIUI_PADDING_TOP], a_empty, 0);
        if (isfinite(top_pad) && top_pad > 0.0 && top_pad < h) h -= top_pad;
    }
    if (w > 0.0 && h > 0.0) {
        g_w1x1_pending_wrap.active = 1;
        g_w1x1_pending_wrap.w = w;
        g_w1x1_pending_wrap.h = h;
        g_w1x1_pending_wrap.item = item;
    }
    return 0;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_maml_obx, g_w1x1_has_enlarged, ld_w1x1_on_maml_obx, g_orig_w1x1_maml_obx)

__attribute__((used)) static int ld_w1x1_on_wrap_stack_bg(struct ld_dart_context *c)
{
    if (!g_w1x1_pending_wrap.active) return 0;
    double cw = g_w1x1_pending_wrap.w;
    double ch = g_w1x1_pending_wrap.h;
    g_w1x1_pending_wrap.active = 0;
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_w1x1_scale.ready) return 0;

    uintptr_t wrapped = ld_w1x1_wrap_scale_2x(c, c->x[3], cw, ch);
    if (wrapped) {
        c->x[3] = wrapped;
    }
    return 0;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_wrap_stack_bg, g_w1x1_has_enlarged, ld_w1x1_on_wrap_stack_bg, g_orig_w1x1_wrap_stack_bg)

__attribute__((used)) static int ld_w1x1_on_get_default_options(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled || g_w1x1_in_opt || !g_orig_w1x1_get_default_options) return 0;
    uintptr_t item = c->x[2];
    int64_t osx = 0, osy = 0;
    if (!ld_w1x1_is_enlarged_item(c, item, &osx, &osy)) return 0;

    int64_t saved_sx = ld_heap_i64(item, g_ld_off.item_span_x);
    int64_t saved_sy = ld_heap_i64(item, g_ld_off.item_span_y);
    g_w1x1_in_opt = 1;
    memcpy((void *)(item + g_ld_off.item_span_x), &osx, sizeof osx);
    memcpy((void *)(item + g_ld_off.item_span_y), &osy, sizeof osy);
    uint64_t args[8] = { c->x[0], c->x[1], item, c->x[3], c->x[4], c->x[5], c->x[6], c->x[7] };
    uint64_t res = ld_dart_call_raw(c, g_orig_w1x1_get_default_options, args, 0);
    memcpy((void *)(item + g_ld_off.item_span_x), &saved_sx, sizeof saved_sx);
    memcpy((void *)(item + g_ld_off.item_span_y), &saved_sy, sizeof saved_sy);
    g_w1x1_in_opt = 0;

    static unsigned logged;
    if (__atomic_fetch_add(&logged, 1u, __ATOMIC_RELAXED) < 8u) {
        ld_blog("OS4 widget options spoofed %lldx%lld -> %lldx%lld",
                (long long)saved_sx, (long long)saved_sy, (long long)osx, (long long)osy);
    }
    c->x[0] = res;
    return 1;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_get_default_options, g_w1x1_has_enlarged, ld_w1x1_on_get_default_options, g_orig_w1x1_get_default_options)

__attribute__((used)) static int ld_w1x1_on_maml_get_resize_scale(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled || g_w1x1_in_maml_scale || !g_orig_w1x1_maml_get_resize_scale) return 0;
    uintptr_t item = c->x[2];
    if (item && (item & 1) && item != c->x[22]) {
        uint32_t mcid = ld_dart_cid(item);
        if (mcid) __atomic_store_n(&g_w1x1_maml_cid, mcid, __ATOMIC_RELAXED);
    }
    int64_t osx = 0, osy = 0;
    if (!ld_w1x1_is_enlarged_item(c, item, &osx, &osy)) return 0;

    ld_w1x1_prewarm_tlab(c, 2048u);
    int64_t saved_sx = ld_heap_i64(item, g_ld_off.item_span_x);
    int64_t saved_sy = ld_heap_i64(item, g_ld_off.item_span_y);
    g_w1x1_in_maml_scale = 1;
    memcpy((void *)(item + g_ld_off.item_span_x), &osx, sizeof osx);
    memcpy((void *)(item + g_ld_off.item_span_y), &osy, sizeof osy);
    uint64_t args[8] = { c->x[0], c->x[1], item, c->x[3], c->x[4], c->x[5], c->x[6], c->x[7] };
    double scale = ld_dart_call_raw_f64(c, g_orig_w1x1_maml_get_resize_scale, args, 0);
    memcpy((void *)(item + g_ld_off.item_span_x), &saved_sx, sizeof saved_sx);
    memcpy((void *)(item + g_ld_off.item_span_y), &saved_sy, sizeof saved_sy);
    g_w1x1_in_maml_scale = 0;

    memcpy(c->q[0], &scale, sizeof scale);
    return 1;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_maml_get_resize_scale, g_w1x1_has_enlarged, ld_w1x1_on_maml_get_resize_scale, g_orig_w1x1_maml_get_resize_scale)

__attribute__((used)) static int ld_w1x1_on_maml_push_update_scale(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled || g_w1x1_in_maml_push || !g_orig_w1x1_maml_push_update_scale) return 0;
    uintptr_t ctrl = c->x[1];
    uintptr_t item = (ctrl && (ctrl & 1) && ctrl != c->x[22] && g_w1x1_scale.off_maml_ctrl_item)
        ? ld_heap_pointer(c, ctrl, g_w1x1_scale.off_maml_ctrl_item) : 0;
    int64_t osx = 0, osy = 0;
    if (!ld_w1x1_is_enlarged_item(c, item, &osx, &osy)) return 0;

    if (g_orig_w1x1_maml_update_scale) {
        /* Compute exact enlarged 2x2 / 4x2 widgetWidthPx & widgetHeightPx (including cell gap),
         * then halve them in MamlController.updateScale so MAML renders at exact (w/2, h/2)
         * and Flutter Transform.scale(2.0) scales all fixed-size text & graphics cleanly to (w, h). */
        g_w1x1_in_maml_push = 1;
        g_w1x1_halve_maml_update_scale = 1;
        uint64_t args[8] = { c->x[0], ctrl, c->x[2], c->x[3], c->x[4], c->x[5], c->x[6], c->x[7] };
        (void)ld_dart_call_raw(c, g_orig_w1x1_maml_push_update_scale, args, 0);
        g_w1x1_halve_maml_update_scale = 0;
        g_w1x1_in_maml_push = 0;
        c->x[0] = c->x[22];
        return 1;
    }

    /* [LEGACY-COMPAT] 未匹配到 MamlController.updateScale 时的旧版回退：伪造原始 span 调用 pushUpdateScale。 */
    int64_t saved_sx = ld_heap_i64(item, g_ld_off.item_span_x);
    int64_t saved_sy = ld_heap_i64(item, g_ld_off.item_span_y);
    g_w1x1_in_maml_push = 1;
    memcpy((void *)(item + g_ld_off.item_span_x), &osx, sizeof osx);
    memcpy((void *)(item + g_ld_off.item_span_y), &osy, sizeof osy);
    uint64_t args[8] = { c->x[0], ctrl, c->x[2], c->x[3], c->x[4], c->x[5], c->x[6], c->x[7] };
    (void)ld_dart_call_raw(c, g_orig_w1x1_maml_push_update_scale, args, 0);
    memcpy((void *)(item + g_ld_off.item_span_x), &saved_sx, sizeof saved_sx);
    memcpy((void *)(item + g_ld_off.item_span_y), &saved_sy, sizeof saved_sy);
    g_w1x1_in_maml_push = 0;

    c->x[0] = c->x[22];
    return 1;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_maml_push_update_scale, g_w1x1_has_enlarged, ld_w1x1_on_maml_push_update_scale, g_orig_w1x1_maml_push_update_scale)

__attribute__((used)) static int ld_w1x1_on_maml_update_scale(struct ld_dart_context *c)
{
    if (!g_w1x1_halve_maml_update_scale) return 0;
    double h_px = 0.0, w_px = 0.0;
    memcpy(&h_px, c->q[1], sizeof h_px);
    memcpy(&w_px, c->q[2], sizeof w_px);
    if (isfinite(h_px) && h_px > 0.0) {
        h_px *= 0.5;
        memcpy(c->q[1], &h_px, sizeof h_px);
    }
    if (isfinite(w_px) && w_px > 0.0) {
        w_px *= 0.5;
        memcpy(c->q[2], &w_px, sizeof w_px);
    }
    int64_t tsw = (int64_t)c->x[2];
    if (tsw > 0) {
        c->x[2] = (uint64_t)(tsw / 2);
    }
    return 0;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_maml_update_scale, g_w1x1_halve_maml_update_scale, ld_w1x1_on_maml_update_scale, g_orig_w1x1_maml_update_scale)

static int g_w1x1_in_gadget_scale;

__attribute__((used)) static int ld_w1x1_on_gadget_wrap(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_w1x1_scale.ready) return 0;
    uintptr_t wc = c->x[1];
    if (!wc || !(wc & 1) || wc == c->x[22]) return 0;
    uintptr_t item = ld_heap_pointer(c, wc, g_w1x1_scale.off_wc_item);
    int64_t osx = 0, osy = 0;
    if (!ld_w1x1_is_enlarged_item(c, item, &osx, &osy)) return 0;

    ld_w1x1_prewarm_tlab(c, 4096u);
    uint64_t a_wc[8] = { 0, wc, 0, 0, 0, 0, 0, 0 };
    double w = ld_w1x1_read_boxed_double(
        c, (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale_rt[LD_WSCALE_CONTAINER_WIDTH], a_wc, 0), 0.0);
    double h = ld_w1x1_read_boxed_double(
        c, (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale_rt[LD_WSCALE_CONTAINER_HEIGHT], a_wc, 0), 0.0);
    double top_pad = ld_dart_call_raw_f64(c, g_w1x1_scale_rt[LD_WSCALE_TOP_PADDING], a_wc, 0);
    if (isfinite(top_pad) && top_pad > 0.0 && top_pad < h) h -= top_pad;
    if (w <= 0.0 || h <= 0.0) return 0;

    uintptr_t wrapped = ld_w1x1_wrap_scale_2x(c, c->x[2], w, h);
    if (!wrapped) return 0;
    static unsigned logged;
    if (__atomic_fetch_add(&logged, 1u, __ATOMIC_RELAXED) < 8u) {
        ld_blog("OS4 widget scale gadget 2x: orig=%lldx%lld box=%.1fx%.1f -> child=%.1fx%.1f",
                (long long)osx, (long long)osy, w, h, w * 0.5, h * 0.5);
    }
    c->x[2] = wrapped;
    return 0;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_gadget_wrap, g_w1x1_has_enlarged, ld_w1x1_on_gadget_wrap, g_orig_w1x1_gadget_wrap)

__attribute__((used)) static int ld_w1x1_on_gadget_get_resize_scale(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled || g_w1x1_in_gadget_scale || !g_orig_w1x1_gadget_get_resize_scale) return 0;
    uintptr_t item = c->x[2];
    if (!(item & 1u) || ld_dart_is_ro_addr(item)) return 0;
    int64_t osx = 0, osy = 0;
    if (!ld_w1x1_is_enlarged_item(c, item, &osx, &osy)) return 0;

    ld_w1x1_prewarm_tlab(c, 2048u);
    int64_t saved_sx = ld_heap_i64(item, g_ld_off.item_span_x);
    int64_t saved_sy = ld_heap_i64(item, g_ld_off.item_span_y);
    g_w1x1_in_gadget_scale = 1;
    memcpy((void *)(item + g_ld_off.item_span_x), &osx, sizeof osx);
    memcpy((void *)(item + g_ld_off.item_span_y), &osy, sizeof osy);
    uint64_t args[8] = { c->x[0], c->x[1], item, c->x[3], c->x[4], c->x[5], c->x[6], c->x[7] };
    double scale = ld_dart_call_raw_f64(c, g_orig_w1x1_gadget_get_resize_scale, args, 0);
    memcpy((void *)(item + g_ld_off.item_span_x), &saved_sx, sizeof saved_sx);
    memcpy((void *)(item + g_ld_off.item_span_y), &saved_sy, sizeof saved_sy);
    g_w1x1_in_gadget_scale = 0;

    memcpy(c->q[0], &scale, sizeof scale);
    return 1;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_gadget_get_resize_scale, g_w1x1_has_enlarged, ld_w1x1_on_gadget_get_resize_scale, g_orig_w1x1_gadget_get_resize_scale)

static int g_w1x1_in_maml_corner_radius;

__attribute__((used)) static int ld_w1x1_on_maml_corner_radius(struct ld_dart_context *c)
{
    if (g_w1x1_in_maml_corner_radius || !g_orig_w1x1_maml_corner_radius) {
        return 0;
    }
    double override_dp = g_home_options.prismal.widget_corner;
    uintptr_t ctrl = c->x[1];
    uintptr_t item = (ctrl && (ctrl & 1) && ctrl != c->x[22] && g_w1x1_scale.off_maml_ctrl_item)
        ? ld_heap_pointer(c, ctrl, g_w1x1_scale.off_maml_ctrl_item) : 0;
    if (item && (item & 1) && item != c->x[22]) {
        uint32_t mcid = ld_dart_cid(item);
        if (mcid) __atomic_store_n(&g_w1x1_maml_cid, mcid, __ATOMIC_RELAXED);
    }
    int64_t osx = 0, osy = 0;
    int enlarged = (g_home_options.widget_1x1_to_2x2_enabled &&
                    ld_w1x1_is_enlarged_item(c, item, &osx, &osy));
    if (!(override_dp > 0.0) && !enlarged) return 0;

    g_w1x1_in_maml_corner_radius = 1;
    uint64_t args[8] = { c->x[0], ctrl, c->x[2], c->x[3], c->x[4], c->x[5], c->x[6], c->x[7] };
    double r = ld_dart_call_raw_f64(c, g_orig_w1x1_maml_corner_radius, args, 0);
    g_w1x1_in_maml_corner_radius = 0;
    if (override_dp > 0.0 && isfinite(r) && r > 0.0 && r < 55.0) {
        r = override_dp;
    }
    if (enlarged && isfinite(r) && r > 0.0) {
        r *= 0.5;
    }
    memcpy(c->q[0], &r, sizeof r);
    return 1;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_maml_corner_radius, g_w1x1_maml_corner_gate, ld_w1x1_on_maml_corner_radius, g_orig_w1x1_maml_corner_radius)

static void ld_w1x1_scale_install(const struct native_api *api, const ld_lib_info *lib)
{
    if (!api || !api->hook || !lib) return;
    ld_w1x1_load_enlarged();
    ld_w1x1_update_enlarged_gate();
    if (g_home_options.widget_scale_targets_present &&
        g_home_options.widget_scale_target_count > LD_WSCALE_MAML_CORNER_RADIUS &&
        !g_orig_w1x1_maml_corner_radius) {
        uintptr_t rt = 0;
        if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.widget_scale_vaddr[LD_WSCALE_MAML_CORNER_RADIUS], &rt) &&
            executable_range(rt, (size_t)g_home_options.widget_scale_size[LD_WSCALE_MAML_CORNER_RADIUS])) {
            g_w1x1_scale_rt[LD_WSCALE_MAML_CORNER_RADIUS] = (void *)rt;
            if (api->hook((void *)rt, (void *)repl_w1x1_maml_corner_radius, &g_orig_w1x1_maml_corner_radius) == 0 &&
                g_orig_w1x1_maml_corner_radius) {
                ld_pin_code_pages_soft(rt, 16);
                ld_blog("OS4 MAML corner radius hook installed at %p (override=%.1f)",
                        (void *)rt, g_home_options.prismal.widget_corner);
            }
        }
    }
    if (g_w1x1_scale_installed) return;
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_home_options.widget_scale_targets_present) return;

    for (size_t i = 0; i < LD_WSCALE_REQUIRED_COUNT; i++) {
        if (i == LD_WSCALE_MAML_PUSH_UPDATE_SCALE && g_home_options.widget_scale_vaddr[i] == 0) {
            g_w1x1_scale_rt[i] = NULL;
            continue;
        }
        uintptr_t rt = 0;
        if (!ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.widget_scale_vaddr[i], &rt) ||
            !executable_range(rt, (size_t)g_home_options.widget_scale_size[i])) {
            ld_blog("OS4 widget scale target %zu unavailable", i);
            return;
        }
        g_w1x1_scale_rt[i] = (void *)rt;
    }
    for (size_t opt = LD_WSCALE_MAML_CORNER_RADIUS; opt < LD_WSCALE_TARGET_COUNT; opt++) {
        g_w1x1_scale_rt[opt] = NULL;
        if (g_home_options.widget_scale_target_count > opt && g_home_options.widget_scale_vaddr[opt] != 0) {
            uintptr_t rt = 0;
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.widget_scale_vaddr[opt], &rt) &&
                executable_range(rt, (size_t)g_home_options.widget_scale_size[opt])) {
                g_w1x1_scale_rt[opt] = (void *)rt;
            }
        }
    }

    ld_w1x1_decode_scale_helpers();
    if (!g_w1x1_scale.ready) return;

    int ok = 0;
    struct { uintptr_t rt; void *repl; void **orig; } hooks[12] = {
        { (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_PAD_WRAP], (void *)repl_w1x1_pad_wrap, &g_orig_w1x1_pad_wrap },
        { g_w1x1_scale.pad_obx_rt, (void *)repl_w1x1_pad_obx, &g_orig_w1x1_pad_obx },
        { g_w1x1_scale.phone_obx_rt, (void *)repl_w1x1_phone_obx, &g_orig_w1x1_phone_obx },
        { g_w1x1_scale.maml_obx_rt, (void *)repl_w1x1_maml_obx, &g_orig_w1x1_maml_obx },
        { (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_WRAP_STACK_BG], (void *)repl_w1x1_wrap_stack_bg, &g_orig_w1x1_wrap_stack_bg },
        { (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_GET_DEFAULT_OPTIONS], (void *)repl_w1x1_get_default_options, &g_orig_w1x1_get_default_options },
        { (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_MAML_GET_RESIZE_SCALE], (void *)repl_w1x1_maml_get_resize_scale, &g_orig_w1x1_maml_get_resize_scale },
        { (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_MAML_PUSH_UPDATE_SCALE], (void *)repl_w1x1_maml_push_update_scale, &g_orig_w1x1_maml_push_update_scale },
        { g_w1x1_scale.maml_update_scale_rt, (void *)repl_w1x1_maml_update_scale, &g_orig_w1x1_maml_update_scale },
        { (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_MAML_CORNER_RADIUS], (void *)repl_w1x1_maml_corner_radius, &g_orig_w1x1_maml_corner_radius },
        { (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_GADGET_WRAP], (void *)repl_w1x1_gadget_wrap, &g_orig_w1x1_gadget_wrap },
        { (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_GADGET_GET_RESIZE_SCALE], (void *)repl_w1x1_gadget_get_resize_scale, &g_orig_w1x1_gadget_get_resize_scale },
    };
    size_t total = 0;
    for (size_t i = 0; i < 12; i++) {
        if (!hooks[i].rt) continue;
        total++;
        if (*hooks[i].orig) {
            ok++;
            continue;
        }
        if (api->hook((void *)hooks[i].rt, hooks[i].repl, hooks[i].orig) == 0 &&
            *hooks[i].orig && ld_pin_code_pages_soft(hooks[i].rt, 16)) {
            ok++;
        }
    }
    g_w1x1_scale_installed = (ok >= 8);
    ld_blog("OS4 widget proportional 2x scale installed=%d/%zu (maml_us=%p maml_rad=%p)",
            ok, total, (void *)g_w1x1_scale.maml_update_scale_rt, g_w1x1_scale_rt[LD_WSCALE_MAML_CORNER_RADIUS]);
}


#endif /* LD_WIDGET_1X1_SCALE_HOOKS_H */
