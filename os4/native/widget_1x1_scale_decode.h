#ifndef LD_WIDGET_1X1_SCALE_DECODE_H
#define LD_WIDGET_1X1_SCALE_DECODE_H

#include "widget_1x1_store.h"

static inline uint64_t ld_w1x1_decode_bl_target(uint32_t insn, uintptr_t pc)
{
    if ((insn & 0xfc000000u) != 0x94000000u) return 0;
    int32_t imm26 = (int32_t)(insn & 0x03ffffffu);
    if (imm26 & (1 << 25)) imm26 |= ~0x03ffffff;
    return (uint64_t)((int64_t)pc + ((int64_t)imm26 << 2));
}

static inline int ld_w1x1_decode_ldur_w(uint32_t insn, uint32_t *rt, uint32_t *rn, size_t *off)
{
    if ((insn & 0xffe00c00u) != 0xb8400000u) return 0;
    int32_t imm9 = (int32_t)((insn >> 12) & 0x1ffu);
    if (imm9 & 0x100) return 0; /* expecting positive object field offset */
    if (rt) *rt = insn & 31u;
    if (rn) *rn = (insn >> 5) & 31u;
    if (off) *off = (size_t)imm9;
    return 1;
}

static inline int ld_w1x1_decode_stur_w(uint32_t insn, uint32_t *rt, uint32_t *rn, size_t *off)
{
    if ((insn & 0xffe00c00u) != 0xb8000000u) return 0;
    int32_t imm9 = (int32_t)((insn >> 12) & 0x1ffu);
    if (imm9 & 0x100) return 0;
    if (rt) *rt = insn & 31u;
    if (rn) *rn = (insn >> 5) & 31u;
    if (off) *off = (size_t)imm9;
    return 1;
}

static inline int ld_w1x1_decode_pp_load(const uint32_t *ws, size_t n, size_t i,
                                         uint32_t *reg_out, uintptr_t *pp_off_out, size_t *adv_out)
{
    uint32_t w0 = ws[i];
    if ((w0 & 0xffc003e0u) == 0xf9400360u) {
        *reg_out = w0 & 31u;
        *pp_off_out = (uintptr_t)(((w0 >> 10) & 0xfffu) * 8u);
        *adv_out = 1;
        return 1;
    }
    if (i + 1 < n && (w0 & 0xffc003e0u) == 0x91400360u) {
        uint32_t rd = w0 & 31u;
        uintptr_t hi = (uintptr_t)(((w0 >> 10) & 0xfffu) << 12);
        uint32_t w1 = ws[i + 1];
        if ((w1 & 0xffc003e0u) == (0xf9400000u | (rd << 5))) {
            uintptr_t lo = (uintptr_t)(((w1 >> 10) & 0xfffu) * 8u);
            *reg_out = w1 & 31u;
            *pp_off_out = hi + lo;
            *adv_out = 2;
            return 1;
        }
    }
    return 0;
}

static uintptr_t ld_w1x1_find_obx_closure(uintptr_t fn_rt, size_t fn_size)
{
    if (!fn_rt) return 0;
    /* Resolved directly to the Obx anonymous closure (~1.3KB) via InstructionsTable. */
    if (fn_size >= 600u && executable_range(fn_rt, fn_size)) {
        if (*(const uint32_t *)fn_rt == 0xa9bf79fdu) return fn_rt;
    }
    /* Legacy fallback when the outer build wrapper (~176..372B) was synced. */
    size_t scan_bytes = fn_size + 0x80u;
    if (scan_bytes > 0x300u) scan_bytes = 0x300u;
    if (!executable_range(fn_rt, scan_bytes)) return 0;
    const uint32_t *ws = (const uint32_t *)fn_rt;
    size_t n = scan_bytes / 4u;
    for (size_t i = 0x40u / 4u; i < n; i++) {
        if (ws[i] == 0xa9bf79fdu) { /* stp x29, x30, [x15, #-0x10]! */
            uintptr_t c = fn_rt + i * 4u;
            return executable_range(c, 16u) ? c : 0;
        }
    }
    return 0;
}

static void ld_w1x1_decode_scale_helpers(void)
{
    memset(&g_w1x1_scale, 0, sizeof g_w1x1_scale);
    g_w1x1_scale.tlab_top_off = 0x60u;
    g_w1x1_scale.off_wc_item = 0x0bu;
    g_w1x1_scale.off_obx_wc = 0x0fu;
    g_w1x1_scale.off_maml_ctrl_item = g_ld_off.maml_ctrl_item;
    /* Dynamically refine off_wc_item from WidgetContainerWidget.widgetContainerWidth prologue. */
    uintptr_t wc_w_rt = (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_CONTAINER_WIDTH];
    if (wc_w_rt && executable_range(wc_w_rt, 0x48u)) {
        const uint32_t *wcw = (const uint32_t *)wc_w_rt;
        for (size_t i = 0; i < 16u; i++) {
            uint32_t rt = 0, rn = 0;
            size_t imm = 0;
            if (ld_dfo_decode_ldur_w(wcw[i], &rt, &rn, &imm) &&
                rn == 1u && imm >= 0x07u && imm <= 0x3fu) {
                g_w1x1_scale.off_wc_item = imm;
                break;
            }
        }
    }

    uintptr_t pad_wrap_rt = (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_PAD_WRAP];
    size_t pad_wrap_sz = (size_t)g_home_options.widget_scale_size[LD_WSCALE_PAD_WRAP];
    if (!pad_wrap_rt || pad_wrap_sz < 0x100u || !executable_range(pad_wrap_rt, pad_wrap_sz)) return;

    const uint32_t *ws = (const uint32_t *)pad_wrap_rt;
    size_t n = pad_wrap_sz / 4u;

    /* 1. TLAB top offset & alloc_double_slow stub */
    for (size_t i = 0; i < n; i++) {
        if ((ws[i] & 0xffc003e0u) == 0xa9400340u) {
            size_t tlab_off = (size_t)(((ws[i] >> 15) & 0x7fu) * 8u);
            for (size_t k = i + 1; k < n && k < i + 5; k++) {
                if ((ws[k] & 0xff00001fu) == 0x54000009u) { /* b.ls */
                    int32_t imm19 = (int32_t)((ws[k] >> 5) & 0x7ffffu);
                    if (imm19 & (1 << 18)) imm19 |= ~0x7ffff;
                    uintptr_t slow_pc = pad_wrap_rt + k * 4u + (uintptr_t)((int64_t)imm19 << 2);
                    if (executable_range(slow_pc, 24u)) {
                        for (size_t j = 0; j < 6; j++) {
                            uintptr_t blt = ld_w1x1_decode_bl_target(*(const uint32_t *)(slow_pc + j * 4u),
                                                                     slow_pc + j * 4u);
                            if (blt && executable_range(blt, 16u)) {
                                g_w1x1_scale.tlab_top_off = tlab_off;
                                g_w1x1_scale.alloc_double_slow = (void *)blt;
                                break;
                            }
                        }
                    }
                    break;
                }
            }
            if (g_w1x1_scale.alloc_double_slow) break;
        }
    }

    /* 2. WidgetContainerWidget.item field offset (wc+off_wc_item -> reads item+span_x) */
    for (size_t i = 0; i + 2 < n; i++) {
        uint32_t rd = 0, rn = 0;
        size_t off = 0;
        if (ld_w1x1_decode_ldur_w(ws[i], &rd, &rn, &off) && off > 0 && off < 0x40u &&
            ws[i + 1] == (0x8b1c8000u | (rd << 5) | rd)) {
            uint32_t want_ldur = 0xf8400000u | ((uint32_t)(g_ld_off.item_span_x & 0x1ffu) << 12) | (rd << 5);
            for (size_t j = i + 2; j < n && j < i + 40; j++) {
                if ((ws[j] & 0xffe00fe0u) == want_ldur) {
                    g_w1x1_scale.off_wc_item = off;
                    break;
                }
            }
            if (g_w1x1_scale.off_wc_item == off) break;
        }
    }

    /* 3. SizedBox + FittedBox alloc stubs, PP enum offsets, and field offsets */
    for (size_t i = 0; i < n; i++) {
        uintptr_t pc = pad_wrap_rt + i * 4u;
        uintptr_t fb_bl = ld_w1x1_decode_bl_target(ws[i], pc);
        if (!fb_bl) continue;

        /* [VERSION-COMPAT] 8.01.03.1029+: Dart AOT may move newly allocated FittedBox from x0 to xR
         * (`mov xR, x0`) and spill xR to the stack between PP loads and stores. Track fb_reg and
         * allow a single intervening stack spill between PP load and stur. */
        uint32_t fb_reg = 0;
        uintptr_t pp_offs[3] = { 0, 0, 0 };
        size_t fb_offs[4] = { 0, 0, 0, 0 };
        int pp_cnt = 0;
        size_t k = i + 1;
        if (k < n && (ws[k] & 0xffffffe0u) == 0xaa0003e0u) { /* mov xR, x0 */
            fb_reg = ws[k] & 0x1fu;
            k++;
        }
        while (k < n && k < i + 20 && pp_cnt < 3) {
            uint32_t reg = 0;
            uintptr_t ppoff = 0;
            size_t adv = 0;
            if (!ld_w1x1_decode_pp_load(ws, n, k, &reg, &ppoff, &adv) || k + adv >= n) break;
            size_t st_idx = k + adv;
            uint32_t srt = 0, srn = 0;
            size_t soff = 0;
            if (!ld_w1x1_decode_stur_w(ws[st_idx], &srt, &srn, &soff) || srn != fb_reg || srt != reg) {
                /* Allow one intervening stack spill (e.g. stur x1, [fp, #-0x18]) */
                if (st_idx + 1 < n &&
                    ld_w1x1_decode_stur_w(ws[st_idx + 1], &srt, &srn, &soff) &&
                    srn == fb_reg && srt == reg) {
                    st_idx++;
                } else {
                    break;
                }
            }
            pp_offs[pp_cnt] = ppoff;
            fb_offs[pp_cnt] = soff;
            pp_cnt++;
            k = st_idx + 1;
        }
        if (pp_cnt != 3) continue;

        size_t child_off = 0;
        for (; k < n && k < i + 24; k++) {
            uint32_t srt = 0, srn = 0;
            size_t soff = 0;
            if (ld_w1x1_decode_stur_w(ws[k], &srt, &srn, &soff) && srn == fb_reg) {
                child_off = soff;
                break;
            }
        }
        if (!child_off) continue;

        /* Decode SizedBox alloc stub & field offsets (from _wrapPadHostViewWithFullSizeScale) */
        uintptr_t sb_bl = 0;
        size_t sb_idx = 0;
        for (size_t j = i; j > 0 && j + 25 > i; j--) {
            uintptr_t b = ld_w1x1_decode_bl_target(ws[j - 1], pad_wrap_rt + (j - 1) * 4u);
            if (b) {
                sb_bl = b;
                sb_idx = j - 1;
                break;
            }
        }
        if (!sb_bl) continue;

        size_t sb_offs[3] = { 0, 0, 0 };
        int sb_cnt = 0;
        for (size_t m = sb_idx + 1; m < i && sb_cnt < 3; m++) {
            uint32_t srt = 0, srn = 0;
            size_t soff = 0;
            if (ld_w1x1_decode_stur_w(ws[m], &srt, &srn, &soff) && soff >= 0x0bu && soff <= 0x1bu) {
                sb_offs[sb_cnt++] = soff;
            }
        }
        if (sb_cnt != 3) continue;

        if (executable_range(sb_bl, 16u)) {
            g_w1x1_scale.alloc_sized_box = (void *)sb_bl;
            g_w1x1_scale.off_sb_w = sb_offs[0];
            g_w1x1_scale.off_sb_h = sb_offs[1];
            g_w1x1_scale.off_sb_child = sb_offs[2];
            break;
        }
    }

    /* 3b. Decode Transform.scale + OverflowBox from WidgetContainerWidget.padSplitScaleContainer */
    uintptr_t pss_rt = (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_PAD_SPLIT_SCALE];
    size_t pss_sz = (size_t)g_home_options.widget_scale_size[LD_WSCALE_PAD_SPLIT_SCALE];
    if (pss_rt && pss_sz >= 0x100u && executable_range(pss_rt, pss_sz)) {
        const uint32_t *pws = (const uint32_t *)pss_rt;
        size_t pn = pss_sz / 4u;
        size_t bl_idx[32];
        uintptr_t bl_tgt[32];
        size_t nb = 0;
        for (size_t i = 0; i < pn && nb < 32u; i++) {
            uintptr_t t = ld_w1x1_decode_bl_target(pws[i], pss_rt + i * 4u);
            if (t) {
                bl_idx[nb] = i;
                bl_tgt[nb] = t;
                nb++;
            }
        }
        for (size_t k = 2; k + 1 < nb; k++) {
            size_t i0 = bl_idx[k - 2], i1 = bl_idx[k - 1], i2 = bl_idx[k], i3 = bl_idx[k + 1];
            if (i2 != i1 + 1 || i1 <= i0 + 1 || (i1 - i0) > 10u) continue;
            if (!executable_range(bl_tgt[k - 2], 16u) ||
                !executable_range(bl_tgt[k - 1], 16u) ||
                !executable_range(bl_tgt[k], 16u)) {
                continue;
            }
            uintptr_t ts_args_pp = 0;
            int ts_boxed_stack = 0;
            for (size_t m = i0 + 1u; m < i1; m++) {
                uint32_t reg = 0;
                uintptr_t ppoff = 0;
                size_t adv = 0;
                if (ld_w1x1_decode_pp_load(pws, pn, m, &reg, &ppoff, &adv) && reg == 4u) {
                    ts_args_pp = ppoff;
                }
                /* [LEGACY-COMPAT] 检测旧版桌面（如 9261）对 [x15] 压入装箱 scale 参数的指令。 */
                if ((pws[m] & 0xffc003e0u) == 0xf90001e0u) {
                    ts_boxed_stack = 1;
                }
            }
            uintptr_t pp_offs[2] = { 0, 0 };
            size_t st_offs[5] = { 0, 0, 0, 0, 0 };
            int st_cnt = 0;
            int pp_cnt = 0;
            for (size_t m = i2 + 1; m < i3; ) {
                uint32_t reg = 0;
                uintptr_t ppoff = 0;
                size_t adv = 0;
                if (pp_cnt < 2 && ld_w1x1_decode_pp_load(pws, pn, m, &reg, &ppoff, &adv)) {
                    pp_offs[pp_cnt++] = ppoff;
                    m += adv;
                    continue;
                }
                uint32_t srt = 0, srn = 0;
                size_t soff = 0;
                if (st_cnt < 5 && ld_w1x1_decode_stur_w(pws[m], &srt, &srn, &soff)) {
                    st_offs[st_cnt++] = soff;
                }
                m++;
            }
            if (ts_args_pp && pp_cnt == 2 && st_cnt == 5) {
                g_w1x1_scale.alloc_transform = (void *)bl_tgt[k - 2];
                g_w1x1_scale.ctor_transform_scale = (void *)bl_tgt[k - 1];
                g_w1x1_scale.alloc_overflow_box = (void *)bl_tgt[k];
                g_w1x1_scale.ts_args_pp_off = ts_args_pp;
                g_w1x1_scale.ts_scale_boxed_stack = ts_boxed_stack;
                g_w1x1_scale.ob_align_pp_off = pp_offs[0];
                g_w1x1_scale.ob_fit_pp_off = pp_offs[1];
                g_w1x1_scale.off_ob_align = st_offs[0];
                g_w1x1_scale.off_ob_maxw = st_offs[1];
                g_w1x1_scale.off_ob_maxh = st_offs[2];
                g_w1x1_scale.off_ob_fit = st_offs[3];
                g_w1x1_scale.off_ob_child = st_offs[4];
                break;
            }
        }
        /* [LEGACY-COMPAT] 旧版桌面（如 8.01.02.8604）：OverflowBox 在 Transform.scale 之前构造，
         * BL 序列为 (alloc_overflow_box, alloc_transform, ctor_transform_scale, alloc_sized_box)。 */
        if (!g_w1x1_scale.alloc_overflow_box) {
            for (size_t k = 2; k + 1 < nb; k++) {
                size_t i0 = bl_idx[k - 2], i1 = bl_idx[k - 1], i2 = bl_idx[k], i3 = bl_idx[k + 1];
                if (i3 != i2 + 1 || i2 <= i1 + 1 || (i2 - i1) > 12u || i1 <= i0 + 5 || (i1 - i0) > 24u) continue;
                if (!executable_range(bl_tgt[k - 2], 16u) ||
                    !executable_range(bl_tgt[k - 1], 16u) ||
                    !executable_range(bl_tgt[k], 16u)) {
                    continue;
                }
                uintptr_t pp_offs[2] = { 0, 0 };
                size_t st_offs[5] = { 0, 0, 0, 0, 0 };
                int st_cnt = 0;
                int pp_cnt = 0;
                for (size_t m = i0 + 1u; m < i1; ) {
                    uint32_t reg = 0;
                    uintptr_t ppoff = 0;
                    size_t adv = 0;
                    if (pp_cnt < 2 && ld_w1x1_decode_pp_load(pws, pn, m, &reg, &ppoff, &adv)) {
                        pp_offs[pp_cnt++] = ppoff;
                        m += adv;
                        continue;
                    }
                    uint32_t srt = 0, srn = 0;
                    size_t soff = 0;
                    if (st_cnt < 5 && ld_w1x1_decode_stur_w(pws[m], &srt, &srn, &soff)) {
                        st_offs[st_cnt++] = soff;
                    }
                    m++;
                }
                uintptr_t ts_args_pp = 0;
                int ts_boxed_stack = 0;
                for (size_t m = i1 + 1u; m < i2; m++) {
                    uint32_t reg = 0;
                    uintptr_t ppoff = 0;
                    size_t adv = 0;
                    if (ld_w1x1_decode_pp_load(pws, pn, m, &reg, &ppoff, &adv) && reg == 4u) {
                        ts_args_pp = ppoff;
                    }
                    if ((pws[m] & 0xffc003e0u) == 0xf90001e0u) {
                        ts_boxed_stack = 1;
                    }
                }
                if (ts_args_pp && pp_cnt == 2 && st_cnt == 5) {
                    g_w1x1_scale.alloc_overflow_box = (void *)bl_tgt[k - 2];
                    g_w1x1_scale.alloc_transform = (void *)bl_tgt[k - 1];
                    g_w1x1_scale.ctor_transform_scale = (void *)bl_tgt[k];
                    g_w1x1_scale.ts_args_pp_off = ts_args_pp;
                    g_w1x1_scale.ts_scale_boxed_stack = ts_boxed_stack;
                    g_w1x1_scale.ob_align_pp_off = pp_offs[0];
                    g_w1x1_scale.ob_fit_pp_off = pp_offs[1];
                    g_w1x1_scale.off_ob_align = st_offs[0];
                    g_w1x1_scale.off_ob_maxw = st_offs[1];
                    g_w1x1_scale.off_ob_maxh = st_offs[2];
                    g_w1x1_scale.off_ob_fit = st_offs[3];
                    g_w1x1_scale.off_ob_child = st_offs[4];
                    break;
                }
            }
        }
    }

    /* 4. Obx closure prologues for Phone/Pad AppWidget and MAML Widget */
    g_w1x1_scale.pad_obx_rt = ld_w1x1_find_obx_closure(
        (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_PAD_BUILD],
        (size_t)g_home_options.widget_scale_size[LD_WSCALE_PAD_BUILD]);
    g_w1x1_scale.phone_obx_rt = ld_w1x1_find_obx_closure(
        (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_PHONE_BUILD],
        (size_t)g_home_options.widget_scale_size[LD_WSCALE_PHONE_BUILD]);
    g_w1x1_scale.maml_obx_rt = ld_w1x1_find_obx_closure(
        (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_MAML_BUILD],
        (size_t)g_home_options.widget_scale_size[LD_WSCALE_MAML_BUILD]);

    /* 5. Decode MamlWidgetGetxController.mamlWidget field offset in pushUpdateScale */
    uintptr_t push_rt = (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_MAML_PUSH_UPDATE_SCALE];
    size_t push_sz = (size_t)g_home_options.widget_scale_size[LD_WSCALE_MAML_PUSH_UPDATE_SCALE];
    if (push_rt && push_sz >= 0x40u && executable_range(push_rt, push_sz)) {
        const uint32_t *pws = (const uint32_t *)push_rt;
        size_t pn = push_sz / 4u;
        for (size_t i = 0; i + 1 < pn && i < 32u; i++) {
            uint32_t rd = 0, rn = 0;
            size_t off = 0;
            if (ld_w1x1_decode_ldur_w(pws[i], &rd, &rn, &off) && rn == 1u && off > 0x20u &&
                pws[i + 1] == (0x8b1c8000u | (rd << 5) | rd)) {
                g_w1x1_scale.off_maml_ctrl_item = off;
                break;
            }
        }
        for (size_t i = 3; i + 4 < pn; i++) {
            uintptr_t blt = ld_ft_decode_bl(push_rt + i * 4u, pws[i]);
            if (blt &&
                (pws[i - 3] & 0xffe00fffu) == 0xfc4003a0u &&
                (pws[i - 2] & 0xffe00fffu) == 0xfc4003a1u &&
                (pws[i - 1] & 0xffe00fffu) == 0xfc4003a2u &&
                pws[i + 1] == 0xaa1603e0u &&
                pws[i + 2] == 0xaa1d03efu &&
                pws[i + 3] == 0xa8c179fdu &&
                pws[i + 4] == 0xd65f03c0u &&
                executable_range(blt, 16) && *(const uint32_t *)blt == 0xa9bf79fdu) {
                g_w1x1_scale.maml_update_scale_rt = blt;
                break;
            }
        }
    }

    g_w1x1_scale.ready = (g_w1x1_scale.alloc_double_slow != NULL &&
                          g_w1x1_scale.alloc_sized_box != NULL &&
                          g_w1x1_scale.alloc_transform != NULL &&
                          g_w1x1_scale.ctor_transform_scale != NULL &&
                          g_w1x1_scale.alloc_overflow_box != NULL &&
                          g_w1x1_scale.pad_obx_rt != 0 &&
                          g_w1x1_scale.phone_obx_rt != 0 &&
                          g_w1x1_scale.maml_obx_rt != 0);

    ld_blog("OS4 widget scale decode ready=%d sb=%p(%zu,%zu,%zu) ts=%p/%p(boxed=%d) ob=%p(%zu,%zu,%zu,%zu,%zu) obx=%p/%p/%p maml_off=0x%zx",
            g_w1x1_scale.ready,
            g_w1x1_scale.alloc_sized_box, g_w1x1_scale.off_sb_w, g_w1x1_scale.off_sb_h, g_w1x1_scale.off_sb_child,
            g_w1x1_scale.alloc_transform, g_w1x1_scale.ctor_transform_scale, g_w1x1_scale.ts_scale_boxed_stack,
            g_w1x1_scale.alloc_overflow_box, g_w1x1_scale.off_ob_align, g_w1x1_scale.off_ob_maxw,
            g_w1x1_scale.off_ob_maxh, g_w1x1_scale.off_ob_fit, g_w1x1_scale.off_ob_child,
            (void *)g_w1x1_scale.pad_obx_rt, (void *)g_w1x1_scale.phone_obx_rt, (void *)g_w1x1_scale.maml_obx_rt,
            g_w1x1_scale.off_maml_ctrl_item);
}


#endif /* LD_WIDGET_1X1_SCALE_DECODE_H */
