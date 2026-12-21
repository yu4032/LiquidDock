#ifndef LIQUIDDOCK_PHONE_DOCK_GLASS_H
#define LIQUIDDOCK_PHONE_DOCK_GLASS_H

#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include "dart_abi.h"

static void pin_installed_hook(uintptr_t site);

static void *g_orig_pd_hotseat_stack = NULL;
static void *g_orig_pd_calc_pos_x = NULL;

static uintptr_t g_pd_alloc_glass_fn = 0;
static uintptr_t g_pd_alloc_double_fn = 0;
static uintptr_t g_pd_alloc_pos_fn = 0;
static uintptr_t g_pd_alloc_unlock_fn = 0;
static uint64_t g_pd_double_hdr = 0;
static uint32_t g_pd_unlock_cid = 0;
static size_t g_pd_style_pp_off = 0;

/* Dynamically decoded Dart field offsets (resolved from symbol-looked-up AOT functions). */
static size_t g_pd_glass_radius_off = 0;
static size_t g_pd_glass_style_off = 0;
static size_t g_pd_glass_opacity_off = 0;
static size_t g_pd_glass_zero_off = 0;

static size_t g_pd_pos_child_off = 0;
static size_t g_pd_pos_left_off = 0;
static size_t g_pd_pos_right_off = 0;
static size_t g_pd_pos_bottom_off = 0;
static size_t g_pd_pos_height_off = 0;

static size_t g_pd_unlock_child_off = 0;
static size_t g_pd_unlock_key_off = 0;
static size_t g_pd_unlock_item_off = 0;
static size_t g_pd_unlock_smi_off = 0;
static size_t g_pd_unlock_neg_off = 0;
static size_t g_pd_unlock_bool_off = 0;
static size_t g_pd_unlock_extra_off = 0;

static size_t g_pd_dock_offset_y_off = 0x2bu;

static int g_pd_installed = 0;

struct ld_pd_pill_params {
    double horiz_inset;
    double bottom;
    double height;
    double radius;
    uintptr_t style_obj;
    uintptr_t alloc_glass;
    uintptr_t alloc_double;
    uintptr_t alloc_pos;
    uintptr_t alloc_unlock;
    uint32_t unlock_item_cptr;
    uint32_t unlock_extra_cptr;
};

struct ld_pd_pill_objs {
    uintptr_t glass;
    uintptr_t horiz_box;
    uintptr_t bottom_box;
    uintptr_t height_box;
    uintptr_t pos;
    uintptr_t unlock;
};

static inline uintptr_t ld_pd_decode_bl(uintptr_t pc) {
    uint32_t insn = *(const uint32_t *)pc;
    if ((insn & 0xfc000000u) != 0x94000000u) return 0;
    int32_t imm = (int32_t)(insn & 0x03ffffffu);
    if (imm & 0x02000000) imm |= ~0x03ffffff;
    return (uintptr_t)((intptr_t)pc + ((intptr_t)imm << 2));
}

static inline size_t ld_pd_decode_pp_load(uintptr_t pc_add, uintptr_t pc_ldr) {
    uint32_t ldr_i = *(const uint32_t *)pc_ldr;
    if ((ldr_i & 0xffc003e0u) == 0xf9400360u) {
        return (size_t)((ldr_i >> 10) & 0xfffu) * 8u;
    }
    uint32_t add_i = *(const uint32_t *)pc_add;
    if ((add_i & 0xffc003e0u) == 0x91400360u &&
        (ldr_i & 0xffc00000u) == 0xf9400000u &&
        ((ldr_i >> 5) & 0x1fu) == (add_i & 0x1fu)) {
        return ((size_t)((add_i >> 10) & 0xfffu) << 12) +
               (size_t)((ldr_i >> 10) & 0xfffu) * 8u;
    }
    return 0;
}

static uintptr_t ld_pd_find_hotseat_stack_closure(uintptr_t build_items_rt) {
    if (!build_items_rt || !executable_range(build_items_rt - 0x400u, 0x400u)) return 0;
    uintptr_t bl_site = 0;
    for (uintptr_t a = build_items_rt - 4u; a >= build_items_rt - 0x400u; a -= 4u) {
        if (ld_pd_decode_bl(a) == build_items_rt) {
            bl_site = a;
            break;
        }
    }
    if (!bl_site) return 0;
    uintptr_t closure = 0;
    for (uintptr_t a = bl_site; a >= bl_site - 0x400u; a -= 4u) {
        if (*(const uint32_t *)a == 0xa9bf79fdu) {
            closure = a;
            break;
        }
    }
    for (uintptr_t a = bl_site; a < build_items_rt; a += 4u) {
        uintptr_t t = ld_pd_decode_bl(a);
        if (!t) continue;
        uint32_t prev1 = *(const uint32_t *)(a - 4u);
        uint32_t prev2 = *(const uint32_t *)(a - 8u);
        if (prev1 == 0xa9bf05e0u &&
            ((prev2 & 0xfffffc00u) == 0x3c9f0c00u || (prev2 & 0xfffffc00u) == 0xa9bf1000u)) {
            g_pd_alloc_double_fn = t;
        }
    }
    return closure;
}

static uintptr_t ld_pd_decode_calc_pos_x(uintptr_t bg_layout_rt, size_t bg_layout_sz) {
    if (!bg_layout_rt || bg_layout_sz < 64u || !executable_range(bg_layout_rt, bg_layout_sz)) return 0;
    uintptr_t end = bg_layout_rt + bg_layout_sz - 8u;
    for (uintptr_t a = bg_layout_rt + 4u; a < end; a += 4u) {
        uintptr_t t = ld_pd_decode_bl(a);
        if (!t) continue;
        uint32_t prev = *(const uint32_t *)(a - 4u);
        uint32_t next = *(const uint32_t *)(a + 4u);
        /* Match: ldr x4, [x27, #imm]; bl calculatePositionX; mov v1.16b, v0.16b */
        if ((prev & 0xffc003ffu) == 0xf9400364u && next == 0x4ea01c01u) {
            return t;
        }
    }
    return 0;
}

static inline int ld_pd_decode_unscaled(uint32_t insn, uint32_t op_mask,
                                        uint32_t *out_rt, uint32_t *out_rn, size_t *out_off) {
    if ((insn & 0xffe00c00u) != op_mask) return 0;
    int32_t simm9 = ((int32_t)((insn >> 12) & 0x1ffu) << 23) >> 23;
    if (simm9 <= 0) return 0;
    if (out_rt) *out_rt = insn & 0x1fu;
    if (out_rn) *out_rn = (insn >> 5) & 0x1fu;
    if (out_off) *out_off = (size_t)simm9;
    return 1;
}

static void ld_pd_decode_strategy(uintptr_t strat_rt, size_t strat_sz) {
    if (!strat_rt) return;
    size_t scan_sz = (strat_sz >= 64u && strat_sz <= 4096u) ? strat_sz : 0x200u;
    if (!executable_range(strat_rt, scan_sz) || scan_sz <= 36u) return;
    uintptr_t end = strat_rt + scan_sz - 36u;
    for (uintptr_t a = strat_rt; a < end; a += 4u) {
        uintptr_t t = ld_pd_decode_bl(a);
        if (!t) continue;
        /* Match mode==0 (_DockGlassWidget) allocation & field stores dynamically:
         *   bl <AllocDockGlass>
         *   stur xzr, [x0, #glass_zero_off]
         *   ldur d*, [x29, #-imm]
         *   stur d*, [x0, #glass_radius_off]
         *   add/ldr x*, [x27 + style_pp]
         *   stur w*, [x0, #glass_style_off]
         *   fmov d*, #1.0
         *   stur d*, [x0, #glass_opacity_off]
         */
        uint32_t i1 = *(const uint32_t *)(a + 4u);
        uint32_t i3 = *(const uint32_t *)(a + 12u);
        uint32_t i6 = *(const uint32_t *)(a + 24u);
        uint32_t i7 = *(const uint32_t *)(a + 28u);
        uint32_t i8 = *(const uint32_t *)(a + 32u);
        uint32_t z_rt = 0, z_rn = 0, r_rn = 0, s_rn = 0, o_rt = 0, o_rn = 0;
        size_t z_off = 0, r_off = 0, s_off = 0, o_off = 0;
        if (!ld_pd_decode_unscaled(i1, 0xf8000000u, &z_rt, &z_rn, &z_off) ||
            z_rt != 31u || z_rn != 0u) continue;
        if (!ld_pd_decode_unscaled(i3, 0xfc000000u, NULL, &r_rn, &r_off) ||
            r_rn != 0u) continue;
        if (!ld_pd_decode_unscaled(i6, 0xb8000000u, NULL, &s_rn, &s_off) ||
            s_rn != 0u) continue;
        if ((i7 & 0xffffffe0u) != 0x1e6e1000u) continue; /* fmov d*, #1.0 */
        if (!ld_pd_decode_unscaled(i8, 0xfc000000u, &o_rt, &o_rn, &o_off) ||
            o_rn != 0u || o_rt != (i7 & 0x1fu)) continue;
        size_t pp = ld_pd_decode_pp_load(a + 16u, a + 20u);
        if (pp) {
            g_pd_alloc_glass_fn = t;
            g_pd_style_pp_off = pp;
            g_pd_glass_zero_off = z_off;
            g_pd_glass_radius_off = r_off;
            g_pd_glass_style_off = s_off;
            g_pd_glass_opacity_off = o_off;
            return;
        }
    }
}

static void ld_pd_decode_positioned(uintptr_t cnt_rt, size_t cnt_sz) {
    if (!cnt_rt || cnt_sz < 64u || !executable_range(cnt_rt, cnt_sz)) return;
    uintptr_t end_pos = cnt_rt + cnt_sz - 36u;
    for (uintptr_t a = cnt_rt; a < end_pos; a += 4u) {
        if (!g_pd_alloc_pos_fn) {
            uintptr_t t = ld_pd_decode_bl(a);
            if (t) {
                /* Match Positioned allocation in _DockLightContentState._buildContent dynamically */
                uint32_t i1 = *(const uint32_t *)(a + 4u);
                if ((i1 & 0xffffffe0u) == 0xaa0003e0u) { /* mov xRn, x0 */
                    uint32_t rn = i1 & 0x1fu;
                    uint32_t i4 = *(const uint32_t *)(a + 16u);
                    uint32_t i5 = *(const uint32_t *)(a + 20u);
                    uint32_t i6 = *(const uint32_t *)(a + 24u);
                    uint32_t i8 = *(const uint32_t *)(a + 32u);
                    uint32_t l_rt = 0, l_rn = 0, r_rt = 0, r_rn = 0, b_rt = 0, b_rn = 0, c_rn = 0;
                    size_t l_off = 0, r_off = 0, b_off = 0, c_off = 0;
                    if (ld_pd_decode_unscaled(i4, 0xb8000000u, &l_rt, &l_rn, &l_off) && l_rn == rn &&
                        ld_pd_decode_unscaled(i5, 0xb8000000u, &r_rt, &r_rn, &r_off) && r_rn == rn && r_rt == l_rt &&
                        ld_pd_decode_unscaled(i6, 0xb8000000u, &b_rt, &b_rn, &b_off) && b_rn == rn && b_rt == l_rt &&
                        ld_pd_decode_unscaled(i8, 0xb8000000u, NULL, &c_rn, &c_off) && c_rn == rn &&
                        r_off == l_off + 8u && b_off == r_off + 4u && c_off < l_off) {
                        g_pd_alloc_pos_fn = t;
                        g_pd_pos_child_off = c_off;
                        g_pd_pos_left_off = l_off;
                        g_pd_pos_right_off = r_off;
                        g_pd_pos_bottom_off = b_off;
                        g_pd_pos_height_off = b_off + 8u;
                    }
                }
            }
        }
        if (!g_pd_double_hdr) {
            /* Match inlined Double TLAB fast-path:
             *   sub  xO, xO, #0xf
             *   movz xH, #lo
             *   movk xH, #hi, lsl #16
             *   stur xH, [xO, #-1]
             *   stur dD, [xO, #7]
             */
            uint32_t w0 = *(const uint32_t *)a;
            uint32_t w1 = *(const uint32_t *)(a + 4u);
            uint32_t w2 = *(const uint32_t *)(a + 8u);
            uint32_t w3 = *(const uint32_t *)(a + 12u);
            uint32_t w4 = *(const uint32_t *)(a + 16u);
            if ((w0 & 0xfffffc00u) == 0xd1003c00u && (w1 & 0xffe00000u) == 0xd2800000u) {
                uint32_t xo = w0 & 0x1fu;
                uint32_t xh = w1 & 0x1fu;
                if ((w2 & 0xffe0001fu) == (0xf2a00000u | xh) &&
                    w3 == (0xf81ff000u | (xo << 5) | xh) &&
                    (w4 & 0xffffffe0u) == (0xfc007000u | (xo << 5))) {
                    uint64_t lo = (uint64_t)((w1 >> 5) & 0xffffu);
                    uint64_t hi = (uint64_t)((w2 >> 5) & 0xffffu);
                    g_pd_double_hdr = (hi << 16) | lo;
                }
            }
        }
        if (g_pd_alloc_pos_fn && g_pd_double_hdr) return;
    }
}

static void ld_pd_decode_unlock_anim(uintptr_t items_rt, size_t items_sz) {
    if (!items_rt || items_sz < 128u || !executable_range(items_rt, items_sz)) return;
    size_t count = items_sz / sizeof(uint32_t);
    const uint32_t *w = (const uint32_t *)items_rt;
    for (size_t i = 0; i + 18u < count; i++) {
        if ((w[i] & 0xfc000000u) != 0x94000000u) continue;
        if ((w[i + 1] & 0xffffffe0u) != 0xaa0003e0u) continue; /* mov xR, x0 */
        uint32_t rn = w[i + 1] & 0x1fu;
        int has_mov2 = 0, has_true = 0, has_neg1 = 0;
        size_t w_offs[8];
        size_t x_offs[4];
        size_t nw = 0, nx = 0;
        for (size_t k = 2; k < 18u; k++) {
            uint32_t ins = w[i + k];
            if (ins == 0xd2800040u) has_mov2 = 1;
            if (ins == 0x910082c3u) has_true = 1;
            if (ins == 0x92800004u) has_neg1 = 1;
            uint32_t rt = 0, rrn = 0;
            size_t off = 0;
            if (ld_pd_decode_unscaled(ins, 0xb8000000u, &rt, &rrn, &off) && rrn == rn && nw < 8u) {
                w_offs[nw++] = off;
            } else if (ld_pd_decode_unscaled(ins, 0xf8000000u, &rt, &rrn, &off) && rrn == rn && nx < 4u) {
                x_offs[nx++] = off;
            }
        }
        if (!has_mov2 || !has_true || !has_neg1 || nw < 5u || nx < 2u) continue;
        uintptr_t stub = ld_pd_decode_bl(items_rt + i * 4u);
        if (!stub || !executable_range(stub, 12u)) continue;
        const uint32_t *sw = (const uint32_t *)stub;
        if ((sw[0] & 0xffe0001fu) != 0xd2800002u || (sw[1] & 0xffe0001fu) != 0xf2a00002u) continue;
        uint32_t tag = ((sw[0] >> 5) & 0xffffu) | (((sw[1] >> 5) & 0xffffu) << 16);
        g_pd_alloc_unlock_fn = stub;
        g_pd_unlock_cid = (tag >> 12) & 0xfffffu;
        g_pd_unlock_child_off = w_offs[0];
        g_pd_unlock_key_off = w_offs[1];
        g_pd_unlock_item_off = w_offs[2];
        g_pd_unlock_bool_off = w_offs[3];
        g_pd_unlock_extra_off = w_offs[4];
        g_pd_unlock_smi_off = x_offs[0];
        g_pd_unlock_neg_off = x_offs[1];
        return;
    }
}

static void ld_pd_decode_dock_offset_y(uintptr_t sr_rt, size_t sr_sz) {
    if (!sr_rt || sr_sz < 24u || !executable_range(sr_rt, sr_sz)) return;
    uintptr_t end = sr_rt + sr_sz - 12u;
    for (uintptr_t a = sr_rt; a <= end; a += 4u) {
        uint32_t i0 = *(const uint32_t *)a;
        uint32_t i1 = *(const uint32_t *)(a + 4u);
        uint32_t i2 = *(const uint32_t *)(a + 8u);
        uint32_t rt0 = 0, rn0 = 0, rt1 = 0, rn1 = 0;
        size_t off0 = 0, off1 = 0;
        if (!ld_pd_decode_unscaled(i0, 0xfc400000u, &rt0, &rn0, &off0)) continue;
        if (!ld_pd_decode_unscaled(i1, 0xfc400000u, &rt1, &rn1, &off1)) continue;
        if (off0 != off1 || rn0 == rn1 || (off0 & 3u) != 3u) continue;
        if ((i2 & 0xffe0fc1fu) != 0x1e602000u) continue; /* fcmp dN, dM */
        uint32_t fn = (i2 >> 5) & 0x1fu;
        uint32_t fm = (i2 >> 16) & 0x1fu;
        if ((fn == rt0 && fm == rt1) || (fn == rt1 && fm == rt0)) {
            g_pd_dock_offset_y_off = off0;
            return;
        }
    }
}

__attribute__((used)) static int ld_pd_prepare_pill(
    uintptr_t stack, uintptr_t constraints, uintptr_t thread,
    uintptr_t pp, uintptr_t heap_base, struct ld_pd_pill_params *out)
{
    if (!g_home_options.phone_dock_glass) return 0;
    if (__atomic_load_n(&g_ws_is_laptop_mode, __ATOMIC_RELAXED)) return 0;
    if (!g_pd_installed || !out) return 0;
    if ((stack & 1u) == 0 || (constraints & 1u) == 0 || !thread || !pp) return 0;

    /* Ensure TLAB has >= 512 bytes free so all 5 allocations hit lock-free fast path (zero GC). */
    uintptr_t tlab_top = 0, tlab_end = 0;
    if (!ld_read_heap(thread + 0x60u, &tlab_top, 8) ||
        !ld_read_heap(thread + 0x68u, &tlab_end, 8) ||
        tlab_end <= tlab_top || (tlab_end - tlab_top) < 0x200u) {
        return 0;
    }

    /* Validate Stack.children has room (len < cap). */
    uint32_t children_cptr = 0;
    if (!ld_read_heap(stack + 0xbu, &children_cptr, 4) || (children_cptr & 1u) == 0) return 0;
    uintptr_t children = ((uint64_t)heap_base << 32) | (uintptr_t)children_cptr;
    uint32_t len_smi = 0, data_cptr = 0;
    if (!ld_read_heap(children + 0xbu, &len_smi, 4) || (len_smi & 1u) != 0) return 0;
    if (!ld_read_heap(children + 0xfu, &data_cptr, 4) || (data_cptr & 1u) == 0) return 0;
    uintptr_t data = ((uint64_t)heap_base << 32) | (uintptr_t)data_cptr;
    uint32_t cap_smi = 0;
    if (!ld_read_heap(data + 0xbu, &cap_smi, 4) || (cap_smi & 1u) != 0) return 0;
    uint32_t len = len_smi >> 1;
    uint32_t cap = cap_smi >> 1;
    if (len == 0 || len >= cap || cap > 32) return 0;

    double max_w = 0.0;
    if (!ld_read_heap(constraints + 0xfu, &max_w, 8) || !isfinite(max_w) ||
        max_w < 200.0 || max_w > 1200.0) {
        return 0;
    }

    uintptr_t style_obj = 0;
    if (!ld_read_heap(pp + g_pd_style_pp_off, &style_obj, 8) || (style_obj & 1u) == 0) return 0;

    double width = max_w - 28.0;
    double height = 78.0;
    double radius = 28.0;
    double bottom = 22.0;

    if (g_home_options.dock.enabled) {
        if (isfinite(g_home_options.dock.width)) {
            width += g_home_options.dock.width;
            if (width < 40.0) width = 40.0;
            if (width > max_w) width = max_w;
        }
        double dh = 0.0;
        if (isfinite(g_home_options.dock.height)) {
            double h_new = height + g_home_options.dock.height;
            if (h_new < 24.0) h_new = 24.0;
            if (h_new > 240.0) h_new = 240.0;
            dh = h_new - height;
            height = h_new;
        }
        if (isfinite(g_home_options.dock.corner)) {
            radius += g_home_options.dock.corner;
            if (radius < 1.0) radius = 1.0;
            if (radius > height * 0.5) radius = height * 0.5;
        }
        /* Shift only the Phone Dock (both glass pill and Hotseat icons) by dock.bottom
         * without touching GridController.hotSeatsMarginBottom, so the page indicator
         * and workspace layout remain fixed. */
        double db = 0.0;
        if (isfinite(g_home_options.dock.bottom)) {
            db = g_home_options.dock.bottom;
        }
        bottom = bottom - dh * 0.5 + db;
        if (bottom < -60.0) bottom = -60.0;
        if (bottom > 200.0) bottom = 200.0;

        if (db != 0.0) {
            /* Walk Stack.children[len-1] -> wrap2 (+0xb/+0xf) -> wrap1 (+0xf)
             * -> CustomMultiChildLayout (+0xf) -> HotSeatLayoutDelegate (+0x2b = dockOffsetY). */
            uint32_t item_cptr = 0;
            if (ld_read_heap(data + 0xfu + (size_t)(len - 1u) * 4u, &item_cptr, 4) &&
                (item_cptr & 1u) != 0) {
                uintptr_t wrap2 = ((uint64_t)heap_base << 32) | (uintptr_t)item_cptr;
                static const size_t w2_offs[2] = { 0xbu, 0xfu };
                for (size_t k = 0; k < 2; k++) {
                    uint32_t w1_c = 0, mc_c = 0, del_c = 0;
                    if (!ld_read_heap(wrap2 + w2_offs[k], &w1_c, 4) || (w1_c & 1u) == 0) continue;
                    uintptr_t wrap1 = ((uint64_t)heap_base << 32) | (uintptr_t)w1_c;
                    if (!ld_read_heap(wrap1 + 0xfu, &mc_c, 4) || (mc_c & 1u) == 0) continue;
                    uintptr_t mc = ((uint64_t)heap_base << 32) | (uintptr_t)mc_c;
                    if (!ld_read_heap(mc + 0xfu, &del_c, 4) || (del_c & 1u) == 0) continue;
                    uintptr_t del = ((uint64_t)heap_base << 32) | (uintptr_t)del_c;
                    double oy = 0.0;
                    if (g_pd_dock_offset_y_off &&
                        ld_read_heap(del + g_pd_dock_offset_y_off, &oy, 8) && isfinite(oy) &&
                        oy >= -100.0 && oy <= 200.0) {
                        double new_oy = oy - db;
                        memcpy((void *)(del + g_pd_dock_offset_y_off), &new_oy, 8);
                        static unsigned oy_logs = 0;
                        if (__atomic_fetch_add(&oy_logs, 1u, __ATOMIC_RELAXED) < 4) {
                            ld_blog("phone_dock_glass: shifted icon dockOffsetY %.1f->%.1f (db=%.1f w2+0x%zx oy_off=0x%zx)",
                                    oy, new_oy, db, w2_offs[k], g_pd_dock_offset_y_off);
                        }
                        break;
                    }
                }
            }
        }
    }

    out->horiz_inset = (max_w - width) * 0.5;
    out->bottom = bottom;
    out->height = height;
    out->radius = radius;
    out->style_obj = style_obj;
    out->alloc_glass = g_pd_alloc_glass_fn;
    out->alloc_double = g_pd_alloc_double_fn;
    out->alloc_pos = g_pd_alloc_pos_fn;
    out->alloc_unlock = 0;
    out->unlock_item_cptr = 0;
    out->unlock_extra_cptr = 0;

    /* Probe existing Hotseat item UnlockAnimWidget to inherit unlock animation metadata. */
    if (g_pd_alloc_unlock_fn && g_pd_unlock_cid) {
        uint32_t item_cptr = 0;
        if (ld_read_heap(data + 0xfu + (size_t)(len - 1u) * 4u, &item_cptr, 4) &&
            (item_cptr & 1u) != 0) {
            uintptr_t wrap2 = ((uint64_t)heap_base << 32) | (uintptr_t)item_cptr;
            static const size_t w2_offs[2] = { 0xbu, 0xfu };
            for (size_t k = 0; k < 2; k++) {
                uint32_t w1_c = 0, mc_c = 0, list_c = 0, arr_c = 0, list_len_smi = 0;
                if (!ld_read_heap(wrap2 + w2_offs[k], &w1_c, 4) || (w1_c & 1u) == 0) continue;
                uintptr_t wrap1 = ((uint64_t)heap_base << 32) | (uintptr_t)w1_c;
                if (!ld_read_heap(wrap1 + 0xfu, &mc_c, 4) || (mc_c & 1u) == 0) continue;
                uintptr_t mc = ((uint64_t)heap_base << 32) | (uintptr_t)mc_c;
                if (!ld_read_heap(mc + 0xbu, &list_c, 4) || (list_c & 1u) == 0) continue;
                uintptr_t ilist = ((uint64_t)heap_base << 32) | (uintptr_t)list_c;
                if (!ld_read_heap(ilist + 0xbu, &list_len_smi, 4) || (list_len_smi & 1u) != 0) continue;
                uint32_t ilen = list_len_smi >> 1;
                if (ilen == 0 || ilen > 16u) continue;
                if (!ld_read_heap(ilist + 0xfu, &arr_c, 4) || (arr_c & 1u) == 0) continue;
                uintptr_t iarr = ((uint64_t)heap_base << 32) | (uintptr_t)arr_c;
                uint32_t lid_c = 0, uw_c = 0;
                if (!ld_read_heap(iarr + 0xfu + (size_t)(ilen / 2u) * 4u, &lid_c, 4) || (lid_c & 1u) == 0) continue;
                uintptr_t lid = ((uint64_t)heap_base << 32) | (uintptr_t)lid_c;
                if (!ld_read_heap(lid + 0xbu, &uw_c, 4) || (uw_c & 1u) == 0) continue;
                uintptr_t uw = ((uint64_t)heap_base << 32) | (uintptr_t)uw_c;
                uint64_t uhdr = 0;
                if (!ld_read_heap(uw - 1u, &uhdr, 8)) continue;
                if (((uint32_t)((uhdr >> 12) & 0xfffffu)) != g_pd_unlock_cid) continue;
                uint32_t u_item = 0, u_extra = 0;
                if (ld_read_heap(uw + g_pd_unlock_item_off, &u_item, 4) && (u_item & 1u) != 0 &&
                    ld_read_heap(uw + g_pd_unlock_extra_off, &u_extra, 4)) {
                    out->alloc_unlock = g_pd_alloc_unlock_fn;
                    out->unlock_item_cptr = u_item;
                    out->unlock_extra_cptr = u_extra;
                    break;
                }
            }
        }
    }
    return 1;
}

static inline uintptr_t ld_pd_alloc_double_tlab(uintptr_t thread, double val) {
    if (!thread || !g_pd_double_hdr) return 0;
    uintptr_t top = 0, end = 0;
    if (!ld_read_heap(thread + 0x60u, &top, 8) ||
        !ld_read_heap(thread + 0x68u, &end, 8) ||
        end <= top || (end - top) < 16u) {
        return 0;
    }
    uintptr_t next_top = top + 16u;
    memcpy((void *)(thread + 0x60u), &next_top, 8);
    uintptr_t obj = top + 1u;
    memcpy((void *)(obj - 1u), &g_pd_double_hdr, 8);
    memcpy((void *)(obj + 7u), &val, 8);
    return obj;
}

__attribute__((used)) static void ld_pd_wire_and_prepend(
    uintptr_t stack, uintptr_t heap_base,
    struct ld_pd_pill_objs *o, const struct ld_pd_pill_params *p,
    uintptr_t thread, uintptr_t null_obj)
{
    if (!o || !p) return;
    if ((o->glass & 1u) == 0 || (o->pos & 1u) == 0) {
        return;
    }
    if ((o->horiz_box & 1u) == 0) {
        o->horiz_box = ld_pd_alloc_double_tlab(thread, p->horiz_inset);
        o->bottom_box = ld_pd_alloc_double_tlab(thread, p->bottom);
        o->height_box = ld_pd_alloc_double_tlab(thread, p->height);
    } else {
        memcpy((void *)(o->horiz_box + 0x7u), &p->horiz_inset, 8);
        memcpy((void *)(o->bottom_box + 0x7u), &p->bottom, 8);
        memcpy((void *)(o->height_box + 0x7u), &p->height, 8);
    }
    if ((o->horiz_box & 1u) == 0 || (o->bottom_box & 1u) == 0 || (o->height_box & 1u) == 0) {
        return;
    }

    double opacity = 1.0;
    uint64_t zero64 = 0;
    uint32_t style_cptr = (uint32_t)p->style_obj;
    uint32_t glass_cptr = (uint32_t)o->glass;
    uint32_t horiz_cptr = (uint32_t)o->horiz_box;
    uint32_t bottom_cptr = (uint32_t)o->bottom_box;
    uint32_t height_cptr = (uint32_t)o->height_box;
    uint32_t pos_cptr = (uint32_t)o->pos;

    /* 1. _DockGlassWidget (mode==0 full Liquid Glass) */
    memcpy((void *)(o->glass + g_pd_glass_radius_off), &p->radius, 8);
    memcpy((void *)(o->glass + g_pd_glass_style_off), &style_cptr, 4);
    memcpy((void *)(o->glass + g_pd_glass_opacity_off), &opacity, 8);
    memcpy((void *)(o->glass + g_pd_glass_zero_off), &zero64, 8);

    /* 3. Optional UnlockAnimWidget wrapping glass so Dock follows Hotseat unlock animation */
    uint32_t null_cptr = (uint32_t)null_obj;
    uint32_t pos_child_cptr = glass_cptr;
    if ((o->unlock & 1u) != 0 && p->unlock_item_cptr && null_cptr) {
        uint64_t smi1 = 2u;
        int64_t neg1 = -1;
        uint32_t true_cptr = (uint32_t)(null_obj + 0x20u);
        memcpy((void *)(o->unlock + g_pd_unlock_child_off), &glass_cptr, 4);
        memcpy((void *)(o->unlock + g_pd_unlock_key_off), &null_cptr, 4);
        memcpy((void *)(o->unlock + g_pd_unlock_item_off), &p->unlock_item_cptr, 4);
        memcpy((void *)(o->unlock + g_pd_unlock_smi_off), &smi1, 8);
        memcpy((void *)(o->unlock + g_pd_unlock_neg_off), &neg1, 8);
        memcpy((void *)(o->unlock + g_pd_unlock_bool_off), &true_cptr, 4);
        memcpy((void *)(o->unlock + g_pd_unlock_extra_off), &p->unlock_extra_cptr, 4);
        pos_child_cptr = (uint32_t)o->unlock;
    }

    /* 4. Positioned(left: horiz, right: horiz, bottom: bottom, height: height, child: unlock/glass) */
    memcpy((void *)(o->pos + g_pd_pos_child_off), &pos_child_cptr, 4);
    if (null_cptr && g_pd_pos_child_off + 4u < g_pd_pos_left_off) {
        memcpy((void *)(o->pos + g_pd_pos_child_off + 4u), &null_cptr, 4);
    }
    memcpy((void *)(o->pos + g_pd_pos_left_off), &horiz_cptr, 4);
    if (null_cptr && g_pd_pos_left_off + 4u < g_pd_pos_right_off) {
        memcpy((void *)(o->pos + g_pd_pos_left_off + 4u), &null_cptr, 4);
    }
    memcpy((void *)(o->pos + g_pd_pos_right_off), &horiz_cptr, 4);
    memcpy((void *)(o->pos + g_pd_pos_bottom_off), &bottom_cptr, 4);
    if (null_cptr && g_pd_pos_bottom_off + 4u < g_pd_pos_height_off) {
        memcpy((void *)(o->pos + g_pd_pos_bottom_off + 4u), &null_cptr, 4);
    }
    memcpy((void *)(o->pos + g_pd_pos_height_off), &height_cptr, 4);

    /* 4. Prepend Positioned to Stack.children */
    uint32_t children_cptr = 0;
    if (!ld_read_heap(stack + 0xbu, &children_cptr, 4) || (children_cptr & 1u) == 0) return;
    uintptr_t children = ((uint64_t)heap_base << 32) | (uintptr_t)children_cptr;
    uint32_t len_smi = 0, data_cptr = 0;
    if (!ld_read_heap(children + 0xbu, &len_smi, 4)) return;
    if (!ld_read_heap(children + 0xfu, &data_cptr, 4) || (data_cptr & 1u) == 0) return;
    uintptr_t data = ((uint64_t)heap_base << 32) | (uintptr_t)data_cptr;
    uint32_t cap_smi = 0;
    if (!ld_read_heap(data + 0xbu, &cap_smi, 4)) return;
    uint32_t len = len_smi >> 1;
    uint32_t cap = cap_smi >> 1;
    if (len >= cap) return;

    for (uint32_t i = len; i > 0; i--) {
        uint32_t prev = 0;
        memcpy(&prev, (void *)(data + 0xfu + (size_t)(i - 1u) * 4u), 4);
        memcpy((void *)(data + 0xfu + (size_t)i * 4u), &prev, 4);
    }
    memcpy((void *)(data + 0xfu), &pos_cptr, 4);
    uint32_t new_len_smi = (len + 1u) << 1;
    memcpy((void *)(children + 0xbu), &new_len_smi, 4);

    static unsigned logs = 0;
    if (__atomic_fetch_add(&logs, 1u, __ATOMIC_RELAXED) < 4) {
        ld_blog("phone_dock_glass: injected Positioned lr=%.1f h=%.1f r=%.1f mb=%.1f unlock=%d children=%u->%u",
                p->horiz_inset, p->height, p->radius, p->bottom,
                (pos_child_cptr != glass_cptr) ? 1 : 0, len, len + 1u);
    }
}

struct ld_pd_stack_frame {
    struct ld_pd_pill_params params;
    struct ld_pd_pill_objs objs;
    uintptr_t saved_x15;
    uintptr_t saved_constraints;
    uintptr_t ret_stack;
    uintptr_t saved_csp;
    uintptr_t saved_x19;
    uintptr_t saved_x20;
    uintptr_t saved_x29;
    uintptr_t saved_x30;
    uint32_t alloc_stage;
};

struct ld_pd_alloc_next {
    uintptr_t fn;
    uintptr_t saved_csp;
    uintptr_t saved_x15;
};

struct ld_pd_leave_out {
    uintptr_t ret_stack;
    uintptr_t saved_x15;
    uintptr_t saved_csp;
    uintptr_t saved_x19;
    uintptr_t saved_x20;
    uintptr_t saved_x29;
    uintptr_t saved_x30;
};

_Static_assert(__builtin_offsetof(struct ld_pd_alloc_next, fn) == 0, "alloc_next.fn");
_Static_assert(__builtin_offsetof(struct ld_pd_alloc_next, saved_csp) == 8, "alloc_next.saved_csp");
_Static_assert(__builtin_offsetof(struct ld_pd_alloc_next, saved_x15) == 16, "alloc_next.saved_x15");
_Static_assert(__builtin_offsetof(struct ld_pd_leave_out, ret_stack) == 0, "leave_out.ret_stack");
_Static_assert(__builtin_offsetof(struct ld_pd_leave_out, saved_x15) == 8, "leave_out.saved_x15");
_Static_assert(__builtin_offsetof(struct ld_pd_leave_out, saved_csp) == 16, "leave_out.saved_csp");
_Static_assert(__builtin_offsetof(struct ld_pd_leave_out, saved_x19) == 24, "leave_out.saved_x19");
_Static_assert(__builtin_offsetof(struct ld_pd_leave_out, saved_x20) == 32, "leave_out.saved_x20");
_Static_assert(__builtin_offsetof(struct ld_pd_leave_out, saved_x29) == 40, "leave_out.saved_x29");
_Static_assert(__builtin_offsetof(struct ld_pd_leave_out, saved_x30) == 48, "leave_out.saved_x30");

enum { LD_PD_STACK_MAX = 8 };
static __thread struct ld_pd_stack_frame g_pd_frames[LD_PD_STACK_MAX];
static __thread struct ld_pd_stack_frame g_pd_frame_overflow;
static __thread uint32_t g_pd_frame_depth;

static inline struct ld_pd_stack_frame *ld_pd_top_frame(void) {
    uint32_t d = g_pd_frame_depth;
    if (d == 0u) return NULL;
    uint32_t idx = d - 1u;
    return (idx < LD_PD_STACK_MAX) ? &g_pd_frames[idx] : &g_pd_frame_overflow;
}

__attribute__((used, noinline)) static void ld_pd_enter(
    uintptr_t orig_csp, uintptr_t orig_x15,
    uintptr_t x19, uintptr_t x20, uintptr_t x29, uintptr_t x30)
{
    uint32_t d = g_pd_frame_depth;
    struct ld_pd_stack_frame *f = (d < LD_PD_STACK_MAX) ? &g_pd_frames[d] : &g_pd_frame_overflow;
    memset(f, 0, sizeof(*f));
    g_pd_frame_depth = d + 1u;
    f->saved_csp = orig_csp;
    f->saved_x15 = orig_x15;
    f->saved_x19 = x19;
    f->saved_x20 = x20;
    f->saved_x29 = x29;
    f->saved_x30 = x30;
    (void)ld_read_heap(orig_x15, &f->saved_constraints, sizeof(f->saved_constraints));
}

__attribute__((used, noinline)) static int ld_pd_post_orig(
    uintptr_t ret_stack, uintptr_t cur_x15,
    uintptr_t thr, uintptr_t pp, uintptr_t heap_base,
    struct ld_pd_alloc_next *next)
{
    struct ld_pd_stack_frame *f = ld_pd_top_frame();
    if (!f || !next) return 0;
    f->ret_stack = ret_stack;
    f->saved_x15 = cur_x15;
    if (!ld_pd_prepare_pill(ret_stack, f->saved_constraints, thr, pp, heap_base, &f->params)) {
        return 0;
    }
    f->alloc_stage = 1u;
    next->fn = f->params.alloc_glass;
    next->saved_csp = f->saved_csp;
    next->saved_x15 = f->saved_x15;
    return 1;
}

__attribute__((used, noinline)) static void ld_pd_alloc_advance(
    uintptr_t obj, uintptr_t cur_x15, struct ld_pd_alloc_next *next)
{
    struct ld_pd_stack_frame *f = ld_pd_top_frame();
    if (!f || !next) {
        if (next) memset(next, 0, sizeof(*next));
        return;
    }
    f->saved_x15 = cur_x15;
    uint32_t next_stage = 0u;
    uintptr_t next_fn = 0u;
    switch (f->alloc_stage) {
    case 1u:
        f->objs.glass = obj;
        if (f->params.alloc_double) {
            next_stage = 2u;
            next_fn = f->params.alloc_double;
        } else {
            next_stage = 5u;
            next_fn = f->params.alloc_pos;
        }
        break;
    case 2u:
        f->objs.horiz_box = obj;
        next_stage = 3u;
        next_fn = f->params.alloc_double;
        break;
    case 3u:
        f->objs.bottom_box = obj;
        next_stage = 4u;
        next_fn = f->params.alloc_double;
        break;
    case 4u:
        f->objs.height_box = obj;
        next_stage = 5u;
        next_fn = f->params.alloc_pos;
        break;
    case 5u:
        f->objs.pos = obj;
        if (f->params.alloc_unlock) {
            next_stage = 6u;
            next_fn = f->params.alloc_unlock;
        }
        break;
    case 6u:
        f->objs.unlock = obj;
        break;
    default:
        break;
    }
    f->alloc_stage = next_stage;
    next->fn = next_fn;
    next->saved_csp = f->saved_csp;
    next->saved_x15 = f->saved_x15;
}

__attribute__((used, noinline)) static void ld_pd_finish_wire(
    uintptr_t heap_base, uintptr_t thr, uintptr_t null_obj)
{
    struct ld_pd_stack_frame *f = ld_pd_top_frame();
    if (!f) return;
    ld_pd_wire_and_prepend(f->ret_stack, heap_base, &f->objs, &f->params, thr, null_obj);
}

__attribute__((used, noinline)) static void ld_pd_leave(struct ld_pd_leave_out *out)
{
    uint32_t d = g_pd_frame_depth;
    if (d == 0u || !out) {
        if (out) memset(out, 0, sizeof(*out));
        return;
    }
    d -= 1u;
    g_pd_frame_depth = d;
    struct ld_pd_stack_frame *f = (d < LD_PD_STACK_MAX) ? &g_pd_frames[d] : &g_pd_frame_overflow;
    out->ret_stack = f->ret_stack;
    out->saved_x15 = f->saved_x15;
    out->saved_csp = f->saved_csp;
    out->saved_x19 = f->saved_x19;
    out->saved_x20 = f->saved_x20;
    out->saved_x29 = f->saved_x29;
    out->saved_x30 = f->saved_x30;
}

/* Keep all cross-call state in TLS (never hardware sp, which Bionic MADV_DONTNEED
 * stack trimming can zero at stack_base+0x1b000 on 1.ui) and keep x15 untouched
 * across g_orig_pd_hotseat_stack so [x15, #0] remains the Dart constraints arg. */
__attribute__((naked)) static void repl_pd_hotseat_stack(void) {
    __asm__ volatile(
        "mov x16, sp\n"
        "sub x17, x15, #512\n"
        "and x17, x17, #0xfffffffffffffff0\n"
        "mov sp, x17\n"
        "stp x0, x1, [sp, #0]\n"
        "stp x2, x3, [sp, #16]\n"
        "stp x4, x5, [sp, #32]\n"
        "stp x6, x7, [sp, #48]\n"
        "stp x15, x16, [sp, #64]\n"
        "stp x19, x20, [sp, #80]\n"
        "stp x29, x30, [sp, #96]\n"
        "mov x0, x16\n"
        "mov x1, x15\n"
        "mov x2, x19\n"
        "mov x3, x20\n"
        "mov x4, x29\n"
        "mov x5, x30\n"
        "bl ld_pd_enter\n"
        "ldp x0, x1, [sp, #0]\n"
        "ldp x2, x3, [sp, #16]\n"
        "ldp x4, x5, [sp, #32]\n"
        "ldp x6, x7, [sp, #48]\n"
        "ldp x15, x16, [sp, #64]\n"
        "ldp x19, x20, [sp, #80]\n"
        "ldr x29, [sp, #96]\n"
        "mov sp, x16\n"
        "adrp x16, g_orig_pd_hotseat_stack\n"
        "ldr x16, [x16, :lo12:g_orig_pd_hotseat_stack]\n"
        "blr x16\n"
        "sub x17, x15, #512\n"
        "and x17, x17, #0xfffffffffffffff0\n"
        "mov sp, x17\n"
        "mov x1, x15\n"
        "mov x2, x26\n"
        "mov x3, x27\n"
        "mov x4, x28\n"
        "mov x5, sp\n"
        "bl ld_pd_post_orig\n"
        "cbz w0, 1f\n"
        "2:\n"
        "ldr x16, [sp, #0]\n"
        "ldr x17, [sp, #8]\n"
        "ldr x15, [sp, #16]\n"
        "cbz x16, 3f\n"
        "mov sp, x17\n"
        "mov x1, x22\n"
        "blr x16\n"
        "sub x17, x15, #512\n"
        "and x17, x17, #0xfffffffffffffff0\n"
        "mov sp, x17\n"
        "mov x1, x15\n"
        "mov x2, sp\n"
        "bl ld_pd_alloc_advance\n"
        "b 2b\n"
        "3:\n"
        "mov x0, x28\n"
        "mov x1, x26\n"
        "mov x2, x22\n"
        "bl ld_pd_finish_wire\n"
        "1:\n"
        "mov x0, sp\n"
        "bl ld_pd_leave\n"
        "ldr x0, [sp, #0]\n"
        "ldr x15, [sp, #8]\n"
        "ldr x16, [sp, #16]\n"
        "ldp x19, x20, [sp, #24]\n"
        "ldp x29, x30, [sp, #40]\n"
        "mov sp, x16\n"
        "ret\n"
    );
}

__attribute__((used)) static double ld_pd_adjust_pos_x(double x, int64_t count, int64_t index) {
    if (!g_home_options.dock.enabled || !isfinite(g_home_options.dock.spacing) ||
        g_home_options.dock.spacing == 0.0) {
        return x;
    }
    if (__atomic_load_n(&g_ws_is_laptop_mode, __ATOMIC_RELAXED)) return x;
    if (!isfinite(x) || count <= 1 || count > 10 || index < 0 || index >= count) return x;
    double center = (double)(count - 1) * 0.5;
    double shifted = x + ((double)index - center) * (2.0 * g_home_options.dock.spacing);
    return isfinite(shifted) ? shifted : x;
}

__attribute__((used)) static void ld_pd_post_calc_pos_x(struct ld_ws_ctx *c) {
    double x = 0.0;
    memcpy(&x, &c->ret_d0, sizeof(x));
    double out = ld_pd_adjust_pos_x(x, (int64_t)c->x[2], (int64_t)c->x[3]);
    memcpy(&c->ret_d0, &out, sizeof(out));
}

LD_WS_POST_OBSERVER(repl_pd_calc_pos_x, ld_pd_post_calc_pos_x, g_orig_pd_calc_pos_x)

static void ld_install_phone_dock_glass(const struct native_api *api, const ld_lib_info *lib) {
    if (!api || !api->hook || !lib) return;
    if (g_home_options.phone_dock_targets_present) {
        int expected_ws = -1;
        __atomic_compare_exchange_n(&g_ws_mode_hint_value, &expected_ws, 0,
                                    0, __ATOMIC_RELEASE, __ATOMIC_RELAXED);
    }
    if (!g_home_options.phone_dock_glass && !g_home_options.dock.enabled) return;
    if (!g_home_options.phone_dock_targets_present) {
        ld_blog("phone_dock_glass: targets not resolved, skipped");
        return;
    }
    if (g_pd_installed) return;

    uintptr_t items_rt = 0, bg_layout_rt = 0, strat_rt = 0, content_rt = 0;
    if (!ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.phone_dock_vaddr[0], &items_rt) ||
        !ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.phone_dock_vaddr[1], &bg_layout_rt) ||
        !ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.phone_dock_vaddr[2], &strat_rt) ||
        !ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.phone_dock_vaddr[3], &content_rt)) {
        ld_blog("phone_dock_glass: vaddr->runtime failed");
        return;
    }

    uintptr_t stack_closure = ld_pd_find_hotseat_stack_closure(items_rt);
    uintptr_t calc_pos_x_rt = ld_pd_decode_calc_pos_x(bg_layout_rt, g_home_options.phone_dock_size[1]);
    ld_pd_decode_strategy(strat_rt, g_home_options.phone_dock_size[2]);
    ld_pd_decode_positioned(content_rt, g_home_options.phone_dock_size[3]);
    ld_pd_decode_unlock_anim(items_rt, g_home_options.phone_dock_size[0]);
    if (g_home_options.phone_dock_targets_present >= 5) {
        uintptr_t sr_rt = 0;
        if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.phone_dock_vaddr[4], &sr_rt)) {
            ld_pd_decode_dock_offset_y(sr_rt, g_home_options.phone_dock_size[4]);
        }
    }

    int r_stack = -1, r_pos = -1;
    if (g_home_options.phone_dock_glass && stack_closure && g_pd_alloc_glass_fn &&
        (g_pd_alloc_double_fn || g_pd_double_hdr) && g_pd_alloc_pos_fn && g_pd_style_pp_off &&
        g_pd_glass_radius_off && g_pd_glass_style_off && g_pd_glass_opacity_off && g_pd_glass_zero_off &&
        g_pd_pos_child_off && g_pd_pos_left_off && g_pd_pos_right_off && g_pd_pos_bottom_off && g_pd_pos_height_off &&
        executable_range(stack_closure, 16)) {
        r_stack = api->hook((void *)stack_closure, (void *)repl_pd_hotseat_stack, &g_orig_pd_hotseat_stack);
        if (r_stack == 0 && g_orig_pd_hotseat_stack) pin_installed_hook(stack_closure);
    }
    if (g_home_options.dock.enabled && calc_pos_x_rt && executable_range(calc_pos_x_rt, 16)) {
        r_pos = api->hook((void *)calc_pos_x_rt, (void *)repl_pd_calc_pos_x, &g_orig_pd_calc_pos_x);
        if (r_pos == 0 && g_orig_pd_calc_pos_x) pin_installed_hook(calc_pos_x_rt);
    }

    g_pd_installed = (r_stack == 0 || r_pos == 0) ? 1 : 0;
    ld_blog("phone_dock_glass: installed=%d closure=%p pos_x=%p glass=%p pos=%p dbl=%p/0x%llx style_pp=0x%zx "
            "g_off=(0x%zx,0x%zx,0x%zx,0x%zx) p_off=(0x%zx,0x%zx,0x%zx,0x%zx,0x%zx) oy_off=0x%zx r=(%d,%d)",
            g_pd_installed, (void *)stack_closure, (void *)calc_pos_x_rt,
            (void *)g_pd_alloc_glass_fn, (void *)g_pd_alloc_pos_fn,
            (void *)g_pd_alloc_double_fn, (unsigned long long)g_pd_double_hdr,
            g_pd_style_pp_off,
            g_pd_glass_radius_off, g_pd_glass_style_off, g_pd_glass_opacity_off, g_pd_glass_zero_off,
            g_pd_pos_child_off, g_pd_pos_left_off, g_pd_pos_right_off, g_pd_pos_bottom_off, g_pd_pos_height_off,
            g_pd_dock_offset_y_off, r_stack, r_pos);
}

#endif
