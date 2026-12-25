/* Independent Dock & Workspace/AllApps icon size scaling.
 *
 * GridConfig.icons.iconSize is kept 100% untouched so Workspace icon scaling
 * never leaks into Dock, Dock background, Folders, or Widgets.
 *   - Dock (Normal & Workstation independently):
 *       HotSeatsConstants2.mHotSeatsScale, HotseatLayerGetxControllerPadNew._getItemActualWidth/Height,
 *       and ShortCutCommonMixin.launcherIconWidth/Height Dock branch (`stur d0, [x0, #0x7]`)
 *       scale directly by `dock_pct / 100.0`.
 *   - Workspace & AllApps:
 *       ShortCutCommonMixin.launcherIconWidth/Height non-Dock branch (`stur d1, [x0, #0x7]`)
 *       scales directly by `icon_size_percent / 100.0` (only for container <= 0,
 *       leaving opened-folder items untouched).
 */
#ifndef LD_DOCK_ICON_SIZE_H
#define LD_DOCK_ICON_SIZE_H

#include "bootlog.h"
#include "dart_observer.h"
#include "executable_range.h"
#include "grid_conf.h"
#include "lib_base.h"
#include "native_api.h"
#include "workstation.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

static void *g_orig_dock_icon_scale __attribute__((used));
static void *g_orig_dock_item_w __attribute__((used));
static void *g_orig_dock_item_h __attribute__((used));
static void *g_orig_sc_dim_0 __attribute__((used));
static void *g_orig_sc_dim_1 __attribute__((used));
static void *g_orig_sc_dim_2 __attribute__((used));
static void *g_orig_sc_dim_3 __attribute__((used));
static void *g_orig_sc_vsync_0 __attribute__((used));
static void *g_orig_sc_vsync_1 __attribute__((used));
static uint32_t g_ws_sc_info_off[4] __attribute__((used)) = { 0x157u, 0x157u, 0x157u, 0x157u };
static uint32_t g_ws_sc_cont_off[4] __attribute__((used)) = { 0x47u, 0x47u, 0x47u, 0x47u };
static uint32_t g_ws_sc_field_off[4] __attribute__((used)) = { 0u, 0u, 0u, 0u };
static uint32_t g_ws_sc_vsync_info_off[2] __attribute__((used)) = { 0x157u, 0x13fu };
static uint32_t g_ws_sc_vsync_cont_off[2] __attribute__((used)) = { 0x47u, 0x47u };
static __thread int64_t g_sc_dim_cont[LD_WS_SHADOW_MAX];
static __thread uint8_t g_sc_dim_cont_valid[LD_WS_SHADOW_MAX];
static int g_sc_dim_active __attribute__((used));
static int g_sc_vsync_active __attribute__((used));
static int g_dock_icon_scale_installed __attribute__((used));

static inline double ld_dock_icon_ratio(int *is_laptop_out, int *dock_pct_out)
{
    if (!g_hook_pin_ok || !g_home_options.icon_size_enabled) return 1.0;
    int is_laptop = __atomic_load_n(&g_ws_is_laptop_mode, __ATOMIC_RELAXED) ? 1 : 0;
    int dock_pct = is_laptop
        ? g_home_options.ws_dock_icon_size_percent
        : g_home_options.dock_icon_size_percent;
    if (dock_pct < 70 || dock_pct > 130) dock_pct = 100;
    if (is_laptop_out) *is_laptop_out = is_laptop;
    if (dock_pct_out) *dock_pct_out = dock_pct;
    if (dock_pct == 100) return 1.0;
    return (double)dock_pct / 100.0;
}

static inline double ld_ws_icon_ratio(int *ws_pct_out)
{
    if (!g_hook_pin_ok || !g_home_options.icon_size_enabled) return 1.0;
    int ws_pct = g_home_options.icon_size_percent;
    if (ws_pct < 70 || ws_pct > 130) ws_pct = 100;
    if (ws_pct_out) *ws_pct_out = ws_pct;
    if (ws_pct == 100) return 1.0;
    return (double)ws_pct / 100.0;
}

static inline int ld_dock_item_is_divider(const struct ld_ws_ctx *c)
{
    uintptr_t item = (uintptr_t)c->x[2];
    if (!(item & 1u) || item < 0x100000u) return 0;
    uint32_t mw = 0;
    if (!ld_read_heap(item + 7u, &mw, sizeof mw) || !(mw & 1u) || mw < 0x100000u) return 0;
    uintptr_t model = (uintptr_t)mw + (c->x[28] << 32);
    int64_t t = 0;
    if (!ld_read_heap(model + g_ld_off.item_kind, &t, sizeof t)) return 0;
    return (t == 0x3eb || t == 0x3ef) ? 1 : 0;
}

static volatile uint64_t g_ws_desktop_dock_scale_bits[2] __attribute__((used));
static volatile uint64_t g_ws_desktop_item_dim_bits[2] __attribute__((used));

__attribute__((used)) static void ld_post_dock_icon_scale(struct ld_ws_ctx *c)
{
    if (!c) return;
    int is_laptop = __atomic_load_n(&g_ws_is_laptop_mode, __ATOMIC_RELAXED) ? 1 : 0;
    int dock_pct = 100;
    double ratio = ld_dock_icon_ratio(NULL, &dock_pct);

    double orig_scale = 0.0;
    memcpy(&orig_scale, &c->ret_d0, sizeof(double));
    if (!isfinite(orig_scale) || orig_scale <= 0.0 || orig_scale > 4.0) return;

    /* Prevent OS4 from slightly shrinking near-full Workstation Dock icons when
     * opening AllApps: record Desktop orig_scale per orientation and clamp AllApps
     * orig_scale so it never drops below Desktop orig_scale. */
    double base_scale = orig_scale;
    if (is_laptop) {
        int dir = __atomic_load_n(&g_ws_last_dir, __ATOMIC_RELAXED);
        int idx = (dir == 0) ? 0 : 1;
        int in_allapps = __atomic_load_n(&g_ws_in_allapps_build, __ATOMIC_RELAXED);
        if (!in_allapps) {
            uint64_t bits = 0;
            memcpy(&bits, &orig_scale, sizeof bits);
            __atomic_store_n(&g_ws_desktop_dock_scale_bits[idx], bits, __ATOMIC_RELAXED);
        } else {
            uint64_t bits = __atomic_load_n(&g_ws_desktop_dock_scale_bits[idx], __ATOMIC_RELAXED);
            double desk_scale = 0.0;
            memcpy(&desk_scale, &bits, sizeof desk_scale);
            if (isfinite(desk_scale) && desk_scale > 0.2 && desk_scale <= 2.0 &&
                orig_scale < desk_scale - 0.001) {
                base_scale = desk_scale;
            }
        }
    }

    if (ratio == 1.0 && base_scale == orig_scale) return;

    double adj = base_scale * ratio;
    if (!isfinite(adj) || adj <= 0.1 || adj > 3.0) return;
    memcpy(&c->ret_d0, &adj, sizeof(double));

    static unsigned logs;
    if (logs++ < 6u) {
        ld_blog("dock_icon_size: laptop=%d dock=%d%% scale=%.3f->%.3f",
                is_laptop, dock_pct, orig_scale, adj);
    }
}

__attribute__((used)) static void ld_post_dock_item_dim(struct ld_ws_ctx *c)
{
    if (!c || ld_dock_item_is_divider(c)) return;
    int is_laptop = __atomic_load_n(&g_ws_is_laptop_mode, __ATOMIC_RELAXED) ? 1 : 0;
    double ratio = ld_dock_icon_ratio(NULL, NULL);
    double orig = 0.0;
    memcpy(&orig, &c->ret_d0, sizeof(double));
    if (!isfinite(orig) || orig <= 10.0 || orig > 500.0) return;

    double base_dim = orig;
    if (is_laptop) {
        int dir = __atomic_load_n(&g_ws_last_dir, __ATOMIC_RELAXED);
        int idx = (dir == 0) ? 0 : 1;
        int in_allapps = __atomic_load_n(&g_ws_in_allapps_build, __ATOMIC_RELAXED);
        if (!in_allapps) {
            uint64_t bits = 0;
            memcpy(&bits, &orig, sizeof bits);
            __atomic_store_n(&g_ws_desktop_item_dim_bits[idx], bits, __ATOMIC_RELAXED);
        } else {
            uint64_t bits = __atomic_load_n(&g_ws_desktop_item_dim_bits[idx], __ATOMIC_RELAXED);
            double desk_dim = 0.0;
            memcpy(&desk_dim, &bits, sizeof desk_dim);
            if (isfinite(desk_dim) && desk_dim >= 20.0 && desk_dim <= 200.0 &&
                orig < desk_dim - 0.1) {
                base_dim = desk_dim;
            }
        }
    }

    if (ratio == 1.0 && base_dim == orig) return;
    double adj = base_dim * ratio;
    if (!isfinite(adj) || adj <= 10.0 || adj > 500.0) return;
    memcpy(&c->ret_d0, &adj, sizeof(double));
}

static inline int ld_sc_dim_is_dock_container(int64_t container)
{
    return container == -101 || container == -102 || container == -103 ||
           container == -105 || container == -106;
}

static inline int ld_sc_read_container(const struct ld_ws_ctx *c,
                                       uint32_t info_off, uint32_t cont_off,
                                       int64_t *out_cont)
{
    if (!c || !out_cont) return 0;
    uintptr_t self = (uintptr_t)c->x[1];
    if (!(self & 1u) || self <= 0x100000u || self == (uintptr_t)c->x[22]) return 0;
    uint32_t info_w = 0;
    if (!ld_read_heap(self + info_off, &info_w, sizeof info_w) ||
        !(info_w & 1u) || info_w == (uint32_t)c->x[22]) return 0;
    uintptr_t info = (uintptr_t)info_w + (c->x[28] << 32);
    return ld_read_heap(info + cont_off, out_cont, sizeof *out_cont) ? 1 : 0;
}

static inline double ld_sc_select_ratio(int64_t container, int *is_dock_out,
                                        int *is_laptop_out, int *pct_out)
{
    int is_dock = ld_sc_dim_is_dock_container(container);
    if (is_dock_out) *is_dock_out = is_dock;
    if (is_dock) return ld_dock_icon_ratio(is_laptop_out, pct_out);
    if (container > 0) return 1.0;
    return ld_ws_icon_ratio(pct_out);
}

__attribute__((used)) static void ld_pre_sc_dim_site(struct ld_ws_ctx *c, size_t idx)
{
    uint32_t slot = (g_ws_shadow_depth - 1u) & (LD_WS_SHADOW_MAX - 1u);
    g_sc_dim_cont_valid[slot] = 0u;
    g_sc_dim_cont[slot] = 0;
    if (!c || idx >= 4u) return;
    int64_t container = 0;
    if (!ld_sc_read_container(c, g_ws_sc_info_off[idx], g_ws_sc_cont_off[idx], &container)) return;
#ifdef LD_ICON_GLASS_H
    if (g_icon_glass_radius_installed && g_ws_sc_info_off[idx] == g_off_ctrl_info) {
        ld_icon_cache_rx_from_ctrl_raw((uintptr_t)c->x[1], c->x[22], c->x[28],
                                       ld_sc_dim_is_dock_container(container) != 0);
    }
#endif
    g_sc_dim_cont[slot] = container;
    g_sc_dim_cont_valid[slot] = 1u;
}

__attribute__((used)) static void ld_post_sc_dim_site(struct ld_ws_ctx *c, size_t idx)
{
    if (!c || idx >= 4u) return;
    uint32_t slot = g_ws_shadow_depth & (LD_WS_SHADOW_MAX - 1u);
    if (!g_sc_dim_cont_valid[slot]) return;
    int64_t container = g_sc_dim_cont[slot];
    g_sc_dim_cont_valid[slot] = 0u;

    int is_dock = 0, is_laptop = 0, pct = 100;
    double ratio = ld_sc_select_ratio(container, &is_dock, &is_laptop, &pct);
    if (ratio == 1.0) return;

    double orig = 0.0;
    memcpy(&orig, &c->ret_d0, sizeof(double));
    if (!isfinite(orig) || orig <= 10.0 || orig > 500.0) return;
    double adj = orig * ratio;
    if (!isfinite(adj) || adj <= 10.0 || adj > 500.0) return;
    memcpy(&c->ret_d0, &adj, sizeof(double));

    /* Keep the freshly boxed double cached on self._launcherIconWidth/Height in sync. */
    uintptr_t box = (uintptr_t)c->ret_x0;
    if ((box & 1u) && box > 0x100000u && box != (uintptr_t)c->x[22] &&
        !ld_dart_is_ro_addr(box)) {
        double boxed = 0.0;
        if (ld_read_heap(box + 7u, &boxed, sizeof boxed) && boxed == orig) {
            memcpy((void *)(box + 7u), &adj, sizeof adj);
        }
    }
    static unsigned logs;
    if (logs++ < 8u) {
        ld_blog("dock_icon_size: sc[%zu] dock=%d laptop=%d pct=%d%% icon=%.2f->%.2f",
                idx, is_dock, is_laptop, pct, orig, adj);
    }
}

__attribute__((used)) static void ld_pre_sc_vsync_site(struct ld_ws_ctx *c, size_t idx)
{
    if (!c || idx >= 2u) return;
    int64_t container = 0;
    if (!ld_sc_read_container(c, g_ws_sc_vsync_info_off[idx],
                              g_ws_sc_vsync_cont_off[idx], &container)) return;
#ifdef LD_ICON_GLASS_H
    if (g_icon_glass_radius_installed && g_ws_sc_vsync_info_off[idx] == g_off_ctrl_info) {
        ld_icon_cache_rx_from_ctrl_raw((uintptr_t)c->x[1], c->x[22], c->x[28],
                                       ld_sc_dim_is_dock_container(container) != 0);
    }
#endif
    if (!__atomic_load_n(&g_sc_dim_active, __ATOMIC_ACQUIRE)) return;
    int is_dock = 0, is_laptop = 0, pct = 100;
    double ratio = ld_sc_select_ratio(container, &is_dock, &is_laptop, &pct);
    if (ratio == 1.0) return;

    uintptr_t sz_obj = (uintptr_t)c->x[2];
    if (!(sz_obj & 1u) || sz_obj <= 0x100000u || sz_obj == (uintptr_t)c->x[22] ||
        ld_dart_is_ro_addr(sz_obj)) return;
    double w = 0.0, h = 0.0;
    if (!ld_read_heap(sz_obj + 7u, &w, sizeof w) ||
        !ld_read_heap(sz_obj + 15u, &h, sizeof h)) return;
    if (!isfinite(w) || w <= 10.0 || w > 500.0 ||
        !isfinite(h) || h <= 10.0 || h > 500.0) return;
    double adj_w = w * ratio;
    double adj_h = h * ratio;
    if (!isfinite(adj_w) || adj_w <= 10.0 || adj_w > 500.0 ||
        !isfinite(adj_h) || adj_h <= 10.0 || adj_h > 500.0) return;
    memcpy((void *)(sz_obj + 7u), &adj_w, sizeof adj_w);
    memcpy((void *)(sz_obj + 15u), &adj_h, sizeof adj_h);
    static unsigned logs;
    if (logs++ < 8u) {
        ld_blog("dock_icon_size: vsync[%zu] dock=%d laptop=%d pct=%d%% size=(%.2f,%.2f)->(%.2f,%.2f)",
                idx, is_dock, is_laptop, pct, w, h, adj_w, adj_h);
    }
}

__attribute__((used)) static void ld_pre_sc_vsync_0(struct ld_ws_ctx *c) { ld_pre_sc_vsync_site(c, 0u); }
__attribute__((used)) static void ld_pre_sc_vsync_1(struct ld_ws_ctx *c) { ld_pre_sc_vsync_site(c, 1u); }
__attribute__((used)) static void ld_post_sc_vsync_noop(struct ld_ws_ctx *c) { (void)c; }

__attribute__((used)) static void ld_pre_sc_dim_0(struct ld_ws_ctx *c) { ld_pre_sc_dim_site(c, 0u); }
__attribute__((used)) static void ld_pre_sc_dim_1(struct ld_ws_ctx *c) { ld_pre_sc_dim_site(c, 1u); }
__attribute__((used)) static void ld_pre_sc_dim_2(struct ld_ws_ctx *c) { ld_pre_sc_dim_site(c, 2u); }
__attribute__((used)) static void ld_pre_sc_dim_3(struct ld_ws_ctx *c) { ld_pre_sc_dim_site(c, 3u); }
__attribute__((used)) static void ld_post_sc_dim_0(struct ld_ws_ctx *c) { ld_post_sc_dim_site(c, 0u); }
__attribute__((used)) static void ld_post_sc_dim_1(struct ld_ws_ctx *c) { ld_post_sc_dim_site(c, 1u); }
__attribute__((used)) static void ld_post_sc_dim_2(struct ld_ws_ctx *c) { ld_post_sc_dim_site(c, 2u); }
__attribute__((used)) static void ld_post_sc_dim_3(struct ld_ws_ctx *c) { ld_post_sc_dim_site(c, 3u); }

#define LD_DIS_GATED_SC_DIM(name, inner, gate, orig) \
__attribute__((naked, used)) static void name(void) { \
    __asm__ volatile( \
        "adrp x16, " #gate "\n" \
        "add  x16, x16, :lo12:" #gate "\n" \
        "ldar w16, [x16]\n" \
        "cbz  w16, 1f\n" \
        "b    " #inner "\n" \
        "1:\n" \
        "adrp x16, " #orig "\n" \
        "ldr  x16, [x16, :lo12:" #orig "]\n" \
        "br   x16\n" \
    ); \
}

#define LD_DIS_GATED_SC_VSYNC(name, inner, gate, orig) \
__attribute__((naked, used)) static void name(void) { \
    __asm__ volatile( \
        "adrp x17, g_dock_size_dirty\n" \
        "add  x17, x17, :lo12:g_dock_size_dirty\n" \
        "ldar w16, [x17]\n" \
        "cbz  w16, 2f\n" \
        "stlr wzr, [x17]\n" \
        "stp x0,  x1,  [sp, #-16]!\n" \
        "stp x2,  x3,  [sp, #-16]!\n" \
        "stp x4,  x5,  [sp, #-16]!\n" \
        "stp x6,  x7,  [sp, #-16]!\n" \
        "stp q0,  q1,  [sp, #-32]!\n" \
        "stp q2,  q3,  [sp, #-32]!\n" \
        "stp q4,  q5,  [sp, #-32]!\n" \
        "stp q6,  q7,  [sp, #-32]!\n" \
        "stp x14, x15, [sp, #-16]!\n" \
        "stp x19, x20, [sp, #-16]!\n" \
        "stp x21, x22, [sp, #-16]!\n" \
        "stp x23, x24, [sp, #-16]!\n" \
        "stp x25, x26, [sp, #-16]!\n" \
        "stp x27, x28, [sp, #-16]!\n" \
        "stp x29, x30, [sp, #-16]!\n" \
        "mov x0, sp\n" \
        "bl  ld_icon_refresh_cached_rx_from_regs\n" \
        "ldp x29, x30, [sp], #16\n" \
        "ldp x27, x28, [sp], #16\n" \
        "ldp x25, x26, [sp], #16\n" \
        "ldp x23, x24, [sp], #16\n" \
        "ldp x21, x22, [sp], #16\n" \
        "ldp x19, x20, [sp], #16\n" \
        "ldp x14, x15, [sp], #16\n" \
        "ldp q6,  q7,  [sp], #32\n" \
        "ldp q4,  q5,  [sp], #32\n" \
        "ldp q2,  q3,  [sp], #32\n" \
        "ldp q0,  q1,  [sp], #32\n" \
        "ldp x6,  x7,  [sp], #16\n" \
        "ldp x4,  x5,  [sp], #16\n" \
        "ldp x2,  x3,  [sp], #16\n" \
        "ldp x0,  x1,  [sp], #16\n" \
        "2:\n" \
        "adrp x16, " #gate "\n" \
        "add  x16, x16, :lo12:" #gate "\n" \
        "ldar w16, [x16]\n" \
        "cbz  w16, 1f\n" \
        "b    " #inner "\n" \
        "1:\n" \
        "adrp x16, " #orig "\n" \
        "ldr  x16, [x16, :lo12:" #orig "]\n" \
        "br   x16\n" \
    ); \
}

LD_WS_POST_OBSERVER_GC_SAFE(repl_dock_icon_scale, ld_post_dock_icon_scale, g_orig_dock_icon_scale)
LD_WS_POST_OBSERVER_GC_SAFE(repl_dock_item_w, ld_post_dock_item_dim, g_orig_dock_item_w)
LD_WS_POST_OBSERVER_GC_SAFE(repl_dock_item_h, ld_post_dock_item_dim, g_orig_dock_item_h)
LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_sc_dim_0_inner, ld_pre_sc_dim_0, ld_post_sc_dim_0, g_orig_sc_dim_0)
LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_sc_dim_1_inner, ld_pre_sc_dim_1, ld_post_sc_dim_1, g_orig_sc_dim_1)
LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_sc_dim_2_inner, ld_pre_sc_dim_2, ld_post_sc_dim_2, g_orig_sc_dim_2)
LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_sc_dim_3_inner, ld_pre_sc_dim_3, ld_post_sc_dim_3, g_orig_sc_dim_3)
LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_sc_vsync_0_inner, ld_pre_sc_vsync_0, ld_post_sc_vsync_noop, g_orig_sc_vsync_0)
LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_sc_vsync_1_inner, ld_pre_sc_vsync_1, ld_post_sc_vsync_noop, g_orig_sc_vsync_1)
LD_DIS_GATED_SC_DIM(repl_sc_dim_0, repl_sc_dim_0_inner, g_sc_dim_active, g_orig_sc_dim_0)
LD_DIS_GATED_SC_DIM(repl_sc_dim_1, repl_sc_dim_1_inner, g_sc_dim_active, g_orig_sc_dim_1)
LD_DIS_GATED_SC_DIM(repl_sc_dim_2, repl_sc_dim_2_inner, g_sc_dim_active, g_orig_sc_dim_2)
LD_DIS_GATED_SC_DIM(repl_sc_dim_3, repl_sc_dim_3_inner, g_sc_dim_active, g_orig_sc_dim_3)
LD_DIS_GATED_SC_DIM(repl_sc_vsync_0, repl_sc_vsync_0_inner, g_sc_vsync_active, g_orig_sc_vsync_0)
LD_DIS_GATED_SC_DIM(repl_sc_vsync_1, repl_sc_vsync_1_inner, g_sc_vsync_active, g_orig_sc_vsync_1)

/* Verify ShortCutCommonMixin.launcherIconWidth/Height prologue and decode
 * ctrl_info_off, info_container_off & cached field offset. */
static bool ld_decode_sc_dim_prologue(uintptr_t fn, size_t size,
                                      uint32_t *out_info_off, uint32_t *out_cont_off,
                                      uint32_t *out_field_off)
{
    if (!fn || size < 64u || !executable_range(fn, size)) return false;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = size / 4u;
    for (size_t i = 0; i + 4u < n && i < 16u; i++) {
        if ((w[i] & 0xffe0001fu) == 0xd2800011u && /* mov x17, #ctrl_info_off */
            w[i + 1] == 0xb8716820u && /* ldr w0, [x1, x17] */
            w[i + 2] == 0x8b1c8000u && /* add x0, x0, x28, lsl #32 */
            (w[i + 3] & 0xffe00fffu) == 0xf8400002u) { /* ldur x2, [x0, #container_off] */
            if (out_info_off) *out_info_off = (w[i] >> 5) & 0xffffu;
            if (out_cont_off) *out_cont_off = (w[i + 3] >> 12) & 0x1ffu;
            if (out_field_off) {
                *out_field_off = 0u;
                for (size_t j = i + 4u; j < n && j < 48u; j++) {
                    if ((w[j] & 0xffe003ffu) == 0xb8000020u) { /* stur w0, [x1, #field_off] */
                        *out_field_off = (w[j] >> 12) & 0x1ffu;
                        break;
                    }
                }
            }
            return true;
        }
    }
    return false;
}

static bool ld_decode_calc_scaled_prologue(uintptr_t fn, size_t size)
{
    if (!fn || size < 64u || !executable_range(fn, size)) return false;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = size / 4u;
    for (size_t i = 0; i < n && i < 8u; i++) {
        if (w[i] == 0xfc1f83a0u) return true; /* stur d0, [x29, #-8] */
    }
    return false;
}

static bool ld_decode_sc_vsync_prologue(uintptr_t fn, size_t size, uint32_t *out_field_off)
{
    if (!fn || size < 128u || !executable_range(fn, size)) return false;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = size / 4u;
    bool has_d0 = false;
    for (size_t i = 0; i < n && i < 12u; i++) {
        if (w[i] == 0xfc1d83a0u) { has_d0 = true; break; } /* stur d0, [x29, #-0x28] */
    }
    if (!has_d0) return false;
    if (out_field_off) {
        *out_field_off = 0u;
        for (size_t i = 12u; i < n && i < 64u; i++) {
            if ((w[i] & 0xffe003ffu) == 0xb8000060u) { /* stur w0, [x3, #field_off] */
                *out_field_off = (w[i] >> 12) & 0x1ffu;
            }
        }
    }
    return true;
}

static void ld_dock_icon_size_install(const struct native_api *api, const ld_lib_info *lib)
{
    static int attempted;
    if (attempted || !api || !api->hook || !lib) return;
    int need_rx_harvest = (g_home_options.glass_icons && g_home_options.glass_icon_corner > 0.0) ? 1 : 0;
    if (!g_home_options.icon_size_enabled && !need_rx_harvest) return;
    attempted = 1;
    if (!g_home_options.dock_icon_size_target_present || g_home_options.dock_icon_size_target_count < 1) {
        ld_blog("dock_icon_size: target not present, skipped");
        return;
    }
    int ok = 0;
    uintptr_t rt0 = 0;
    if (g_home_options.icon_size_enabled &&
        ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.dock_icon_size_vaddr[0], &rt0) &&
        executable_range(rt0, 16u) &&
        api->hook((void *)rt0, (void *)repl_dock_icon_scale, &g_orig_dock_icon_scale) == 0 &&
        g_orig_dock_icon_scale) {
        pin_installed_hook(rt0);
        ok++;
    }
    void *item_repls[2] = { (void *)repl_dock_item_w, (void *)repl_dock_item_h };
    void **item_origs[2] = { &g_orig_dock_item_w, &g_orig_dock_item_h };
    size_t item_idx = 0;
    void *sc_repls[4] = {
        (void *)repl_sc_dim_0, (void *)repl_sc_dim_1,
        (void *)repl_sc_dim_2, (void *)repl_sc_dim_3,
    };
    void **sc_origs[4] = {
        &g_orig_sc_dim_0, &g_orig_sc_dim_1,
        &g_orig_sc_dim_2, &g_orig_sc_dim_3,
    };
    void *vsync_repls[2] = { (void *)repl_sc_vsync_0, (void *)repl_sc_vsync_1 };
    void **vsync_origs[2] = { &g_orig_sc_vsync_0, &g_orig_sc_vsync_1 };
    size_t sc_idx = 0;
    size_t vsync_idx = 0;
    int calc_scaled_skipped = 0;
    for (size_t i = 1; i < g_home_options.dock_icon_size_target_count && i < 12; i++) {
        uintptr_t fn = 0;
        size_t fsz = g_home_options.dock_icon_size_size[i];
        if (!ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.dock_icon_size_vaddr[i], &fn)) continue;
        uint32_t info_off = 0x157u, cont_off = 0x47u, field_off = 0u;
        if (ld_decode_sc_dim_prologue(fn, fsz, &info_off, &cont_off, &field_off) &&
            sc_idx < 4u) {
            if (!g_home_options.icon_size_enabled) {
                g_ws_sc_info_off[sc_idx] = info_off;
                g_ws_sc_cont_off[sc_idx] = cont_off;
                g_ws_sc_field_off[sc_idx] = field_off;
                sc_idx++;
            } else if (executable_range(fn, 16u) &&
                api->hook((void *)fn, sc_repls[sc_idx], sc_origs[sc_idx]) == 0 &&
                *sc_origs[sc_idx]) {
                g_ws_sc_info_off[sc_idx] = info_off;
                g_ws_sc_cont_off[sc_idx] = cont_off;
                g_ws_sc_field_off[sc_idx] = field_off;
                pin_installed_hook(fn);
                sc_idx++;
                ok++;
            }
        } else if (ld_decode_sc_vsync_prologue(fn, fsz, &field_off) && vsync_idx < 2u) {
            if (executable_range(fn, 16u) &&
                api->hook((void *)fn, vsync_repls[vsync_idx], vsync_origs[vsync_idx]) == 0 &&
                *vsync_origs[vsync_idx]) {
                uint32_t matched_info = g_ws_sc_info_off[vsync_idx];
                uint32_t matched_cont = g_ws_sc_cont_off[vsync_idx];
                if (field_off != 0u) {
                    for (size_t s = 0; s < sc_idx; s++) {
                        if (g_ws_sc_field_off[s] == field_off) {
                            matched_info = g_ws_sc_info_off[s];
                            matched_cont = g_ws_sc_cont_off[s];
                            break;
                        }
                    }
                }
                g_ws_sc_vsync_info_off[vsync_idx] = matched_info;
                g_ws_sc_vsync_cont_off[vsync_idx] = matched_cont;
                pin_installed_hook(fn);
                vsync_idx++;
                ok++;
            }
        } else if (!calc_scaled_skipped && ld_decode_calc_scaled_prologue(fn, fsz)) {
            /* calcScaledIconSize already receives the slot width scaled by _getItemActualWidth;
             * skip it explicitly so it does not consume an item_repls slot. */
            calc_scaled_skipped = 1;
            continue;
        } else if (g_home_options.icon_size_enabled && executable_range(fn, 16u) && item_idx < 2u) {
            if (api->hook((void *)fn, item_repls[item_idx], item_origs[item_idx]) == 0 &&
                *item_origs[item_idx]) {
                pin_installed_hook(fn);
                item_idx++;
                ok++;
            }
        }
    }
    int any_pct = (g_home_options.icon_size_enabled &&
                   (g_home_options.icon_size_percent != 100 ||
                    g_home_options.dock_icon_size_percent != 100 ||
                    g_home_options.ws_dock_icon_size_percent != 100)) ? 1 : 0;
    __atomic_store_n(&g_sc_dim_active, any_pct, __ATOMIC_RELEASE);
    __atomic_store_n(&g_sc_vsync_active, (any_pct || need_rx_harvest) ? 1 : 0, __ATOMIC_RELEASE);
    g_dock_icon_scale_installed = ok;
    ld_blog("dock_icon_size: installed %d prologue hooks (item=%zu sc=%zu calc_skip=%d vsync=%zu info=[0x%x,0x%x,0x%x,0x%x] vinfo=[0x%x,0x%x] cont=0x%x)",
            ok, item_idx, sc_idx, calc_scaled_skipped, vsync_idx,
            g_ws_sc_info_off[0], g_ws_sc_info_off[1], g_ws_sc_info_off[2], g_ws_sc_info_off[3],
            g_ws_sc_vsync_info_off[0], g_ws_sc_vsync_info_off[1],
            g_ws_sc_cont_off[0]);
}

#endif /* LD_DOCK_ICON_SIZE_H */
