#ifndef LD_DART_FIELD_OFFSETS_H
#define LD_DART_FIELD_OFFSETS_H

#include <stddef.h>
#include <stdint.h>
#include "bootlog.h"
#include "executable_range.h"
#include "lib_base.h"

/* Dart VM core class IDs (stable within a Flutter/Dart VM build). */
#define LD_CID_MINT            0x3du
#define LD_CID_ARRAY           0x59u
#define LD_CID_IMMUTABLE_ARRAY 0x5au
#define LD_CID_GROWABLE_LIST   0x5cu

/* Single source of truth for launcher Dart business-class field offsets
 * (GridConfig, GridVariables, IconConfig, ItemInfoModel, controllers, Rx).
 * Initialized with verified OS4 defaults and refined dynamically by decoding
 * resolved AOT getter/method instructions at startup. */
struct ld_dart_offsets {
    /* GridConfig */
    size_t gc_cols;
    size_t gc_rows;
    size_t gc_cell_w;
    size_t gc_cell_h;
    size_t gc_origin;
    size_t gc_dock_h;
    size_t gc_icons;
    size_t gc_title;
    size_t gc_variables;
    /* GridVariables */
    size_t gv_orientation;
    size_t gv_layout_mode;
    /* IconConfig / TitleConfig */
    size_t ic_icon_size;
    size_t tc_title_h;
    /* ItemInfoModel / MiuiAppWidgetInfoModel */
    size_t item_id;
    size_t item_type_id;
    size_t item_span_x;
    size_t item_span_y;
    size_t item_screen;
    size_t item_cell_x;
    size_t item_cell_y;
    size_t item_container;
    size_t item_min_span_x;
    size_t item_min_span_y;
    size_t item_kind;
    size_t item_widget_flags;
    /* FolderLayoutStrategy (1x1) & FolderClingBlurController */
    size_t fls_in_hotseat;
    size_t fls_preview_h;
    size_t fls_preview_w;
    size_t folder_blur_in_laptop;
    /* Widget / Resize controllers */
    size_t devcfg_is_pad;
    size_t widget_ctrl_item;
    size_t maml_ctrl_item;
    size_t ws_ctrl_resize_mgr;
    size_t rfc_widget_rx;
    size_t rfc_cell_x;
    size_t rfc_cell_y;
    size_t rfc_span_x;
    size_t rfc_span_y;
    size_t menu_item_widget;
    /* Rx */
    size_t rx_value;
    /* Dynamically decoded static global offset for GridController (if found) */
    uintptr_t grid_ctrl_global_off;
};

static struct ld_dart_offsets g_ld_off = {
    .gc_cols = 0x1bu,
    .gc_rows = 0x23u,
    .gc_cell_w = 0x2bu,
    .gc_cell_h = 0x33u,
    .gc_origin = 0x3bu,
    .gc_dock_h = 0x4bu,
    .gc_icons = 0x6bu,
    .gc_title = 0x6fu,
    .gc_variables = 0x8fu,
    .gv_orientation = 0x23u,
    .gv_layout_mode = 0x27u,
    .ic_icon_size = 0x17u,
    .tc_title_h = 0x27u,
    .item_id = 0x07u,
    .item_type_id = 0x0fu,
    .item_span_x = 0x1fu,
    .item_span_y = 0x27u,
    .item_screen = 0x2fu,
    .item_cell_x = 0x37u,
    .item_cell_y = 0x3fu,
    .item_container = 0x47u,
    .item_min_span_x = 0x4fu,
    .item_min_span_y = 0x57u,
    .item_kind = 0x6bu,
    .item_widget_flags = 0xfbu,
    .fls_in_hotseat = 0x43u,
    .fls_preview_h = 0x1fu,
    .fls_preview_w = 0x27u,
    .folder_blur_in_laptop = 0x2fu,
    .devcfg_is_pad = 0xe7u,
    .widget_ctrl_item = 0x9bu,
    .maml_ctrl_item = 0xcbu,
    .ws_ctrl_resize_mgr = 0x1d7u,
    .rfc_widget_rx = 0x23u,
    .rfc_cell_x = 0x97u,
    .rfc_cell_y = 0x9bu,
    .rfc_span_x = 0x9fu,
    .rfc_span_y = 0xa3u,
    .menu_item_widget = 0x23u,
    .rx_value = 0x13u,
    .grid_ctrl_global_off = 0u,
};

static inline int ld_dfo_decode_ldur_d(uint32_t insn, uint32_t *rt, uint32_t *rn, size_t *imm)
{
    if ((insn & 0xffe00c00u) != 0xfc400000u) return 0;
    int32_t s9 = (int32_t)((insn >> 12) & 0x1ffu);
    if (s9 & 0x100) return 0;
    if (rt) *rt = insn & 31u;
    if (rn) *rn = (insn >> 5) & 31u;
    if (imm) *imm = (size_t)s9;
    return 1;
}

static inline int ld_dfo_decode_ldur_w(uint32_t insn, uint32_t *rt, uint32_t *rn, size_t *imm)
{
    if ((insn & 0xffe00c00u) != 0xb8400000u) return 0;
    int32_t s9 = (int32_t)((insn >> 12) & 0x1ffu);
    if (s9 & 0x100) return 0;
    if (rt) *rt = insn & 31u;
    if (rn) *rn = (insn >> 5) & 31u;
    if (imm) *imm = (size_t)s9;
    return 1;
}

static inline int ld_dfo_decode_ldur_x(uint32_t insn, uint32_t *rt, uint32_t *rn, size_t *imm)
{
    if ((insn & 0xffe00c00u) != 0xf8400000u) return 0;
    int32_t s9 = (int32_t)((insn >> 12) & 0x1ffu);
    if (s9 & 0x100) return 0;
    if (rt) *rt = insn & 31u;
    if (rn) *rn = (insn >> 5) & 31u;
    if (imm) *imm = (size_t)s9;
    return 1;
}

static inline int ld_dfo_decode_stur_d(uint32_t insn, uint32_t *rt, uint32_t *rn, size_t *imm)
{
    if ((insn & 0xffe00c00u) != 0xfc000000u) return 0;
    int32_t s9 = (int32_t)((insn >> 12) & 0x1ffu);
    if (s9 & 0x100) return 0;
    if (rt) *rt = insn & 31u;
    if (rn) *rn = (insn >> 5) & 31u;
    if (imm) *imm = (size_t)s9;
    return 1;
}

static void ld_dart_offsets_decode(const ld_lib_info *lib,
                                   int home_opt_present,
                                   const uint64_t *home_opt_vaddr,
                                   const size_t *home_opt_size,
                                   int layout_extra_present,
                                   const uint64_t *layout_extra_vaddr,
                                   const size_t *layout_extra_size,
                                   int widget_scale_present,
                                   const uint64_t *widget_scale_vaddr,
                                   const size_t *widget_scale_size)
{
    static int decoded;
    if (decoded || !lib) return;
    decoded = 1;

    /* 1. From GridController.hotSeatsHeight ([11]): decode GridController static
     *    global offset (ldr x0,[x26,#0x78]; ldr x0,[x0,#uimm]) and GridConfig.dockHeightPx (+0x4b). */
    if (home_opt_present && home_opt_vaddr && home_opt_size &&
        home_opt_vaddr[11] && home_opt_size[11] >= 16u) {
        uintptr_t fn = 0;
        if (ld_vaddr_to_runtime(lib, (uintptr_t)home_opt_vaddr[11], &fn) &&
            executable_range(fn, home_opt_size[11])) {
            const uint32_t *w = (const uint32_t *)fn;
            size_t n = home_opt_size[11] / 4u;
            for (size_t i = 0; i + 1 < n; i++) {
                /* ldr xR, [x26, #0x78]; ldr xR2, [xR, #global_off] (register-agnostic) */
                if ((w[i] & 0xffffffe0u) == 0xf9403f40u) {
                    uint32_t r = w[i] & 31u;
                    if ((w[i + 1] & 0xffc003e0u) == (0xf9400000u | (r << 5))) {
                        uintptr_t goff = (uintptr_t)(((w[i + 1] >> 10) & 0xfffu) << 3);
                        if (goff >= 0x100u && goff < 0x8000u) {
                            g_ld_off.grid_ctrl_global_off = goff;
                            break;
                        }
                    }
                }
            }
            /* [VERSION-COMPAT] 8.01.03.1032+: GridController.hotSeatsHeight calls
             * GridController.currentConfig via BL instead of inlining the global load. */
            if (!g_ld_off.grid_ctrl_global_off) {
                for (size_t i = 0; i < n && !g_ld_off.grid_ctrl_global_off; i++) {
                    if ((w[i] & 0xfc000000u) != 0x94000000u) continue;
                    int32_t imm26 = (int32_t)(w[i] & 0x03ffffffu);
                    if (imm26 & (1 << 25)) imm26 |= ~0x03ffffff;
                    uintptr_t callee = fn + i * 4u + (uintptr_t)((int64_t)imm26 << 2);
                    if (!executable_range(callee, 0x80u)) continue;
                    const uint32_t *cw = (const uint32_t *)callee;
                    for (size_t j = 0; j + 1 < 0x20u; j++) {
                        if ((cw[j] & 0xffffffe0u) == 0xf9403f40u) {
                            uint32_t r = cw[j] & 31u;
                            if ((cw[j + 1] & 0xffc003e0u) == (0xf9400000u | (r << 5))) {
                                uintptr_t goff = (uintptr_t)(((cw[j + 1] >> 10) & 0xfffu) << 3);
                                if (goff >= 0x100u && goff < 0x8000u) {
                                    g_ld_off.grid_ctrl_global_off = goff;
                                    break;
                                }
                            }
                        }
                    }
                }
            }
            for (size_t i = n; i > 0; i--) {
                uint32_t rt = 0, rn = 0;
                size_t imm = 0;
                if (ld_dfo_decode_ldur_d(w[i - 1], &rt, &rn, &imm) &&
                    rt == 0u && rn == 0u && imm >= 0x1fu && imm <= 0x9fu) {
                    g_ld_off.gc_dock_h = imm;
                    break;
                }
            }
        }
    }

    /* 2. From _HotseatWidgetPadState.build closure ([12]): decode GridConfig.icons
     *    (+0x6b) & IconConfig.iconSize (+0x17). */
    if (home_opt_present && home_opt_vaddr && home_opt_vaddr[12]) {
        uintptr_t fn = 0;
        size_t fn_sz = (home_opt_size && home_opt_size[12] >= 0x200u)
            ? home_opt_size[12] : 0x1000u;
        if (ld_vaddr_to_runtime(lib, (uintptr_t)home_opt_vaddr[12], &fn) &&
            executable_range(fn, fn_sz)) {
            const uint32_t *w = (const uint32_t *)fn;
            size_t n_insns = fn_sz / 4u;
            for (size_t i = 5; i < n_insns; i++) {
                if (w[i] != 0x1e610802u) continue; /* fmul d2, d0, d1 */
                for (size_t k = 1; k <= 4; k++) {
                    uint32_t drt = 0, drn = 0;
                    size_t dimm = 0;
                    if (!ld_dfo_decode_ldur_d(w[i - k], &drt, &drn, &dimm) || drt != 0u) continue;
                    if (i - k >= 2u) {
                        uint32_t wrt = 0, wrn = 0;
                        size_t wimm = 0;
                        if (ld_dfo_decode_ldur_w(w[i - k - 2], &wrt, &wrn, &wimm) &&
                            wrt == drn && wrn == 0u && wimm >= 0x3fu && wimm <= 0xbfu &&
                            dimm >= 0x07u && dimm <= 0x4fu) {
                            g_ld_off.gc_icons = wimm;
                            g_ld_off.ic_icon_size = dimm;
                            goto done_icons;
                        }
                    }
                }
            }
        }
    }
done_icons:

    /* 3. From GridController._filterActiveGridConfig (layout_extra[0]): decode
     *    GridConfig.cols / rows consecutive 8-byte int64 loads in 0x13..0x2f. */
    if (layout_extra_present && layout_extra_vaddr && layout_extra_size &&
        layout_extra_vaddr[0] && layout_extra_size[0] >= 0x40u) {
        uintptr_t fn = 0;
        if (ld_vaddr_to_runtime(lib, (uintptr_t)layout_extra_vaddr[0], &fn) &&
            executable_range(fn, layout_extra_size[0])) {
            const uint32_t *w = (const uint32_t *)fn;
            size_t n = layout_extra_size[0] / 4u;
            for (size_t i = 0; i + 4 < n; i++) {
                uint32_t rt1 = 0, rn1 = 0;
                size_t imm1 = 0;
                if (!ld_dfo_decode_ldur_x(w[i], &rt1, &rn1, &imm1)) continue;
                if (rn1 == 29u || imm1 < 0x13u || imm1 > 0x2bu) continue;
                for (size_t j = 1; j <= 4 && i + j < n; j++) {
                    uint32_t rt2 = 0, rn2 = 0;
                    size_t imm2 = 0;
                    if (ld_dfo_decode_ldur_x(w[i + j], &rt2, &rn2, &imm2) &&
                        rn2 == rn1 && imm2 == imm1 + 8u) {
                        g_ld_off.gc_cols = imm1;
                        g_ld_off.gc_rows = imm2;
                        goto done_cols;
                    }
                }
            }
        }
    }
done_cols:

    /* 4. From WidgetContainerWidget.widgetContainerWidth (home_opt[2]): decode
     *    GridConfig.cell_w/cell_h, DeviceConfig.isPad, ItemInfoModel.spanX/spanY & widget_flags. */
    if (home_opt_present && home_opt_vaddr && home_opt_size &&
        home_opt_vaddr[2] && home_opt_size[2] >= 0x40u) {
        uintptr_t fn = 0;
        if (ld_vaddr_to_runtime(lib, (uintptr_t)home_opt_vaddr[2], &fn) &&
            executable_range(fn, home_opt_size[2])) {
            const uint32_t *w = (const uint32_t *)fn;
            size_t n = home_opt_size[2] / 4u;
            int got_cells = 0, got_span = 0, got_pad = 0, got_flags = 0;
            for (size_t i = 0; i + 4 < n; i++) {
                uint32_t rt1 = 0, rn1 = 0;
                size_t imm1 = 0;
                if (!got_cells && ld_dfo_decode_ldur_d(w[i], &rt1, &rn1, &imm1) &&
                    rn1 != 29u && imm1 >= 0x23u && imm1 <= 0x3bu) {
                    for (size_t j = 1; j <= 4 && i + j < n; j++) {
                        uint32_t rt2 = 0, rn2 = 0;
                        size_t imm2 = 0;
                        if (ld_dfo_decode_ldur_d(w[i + j], &rt2, &rn2, &imm2) &&
                            rn2 == rn1 && imm2 == imm1 + 8u) {
                            g_ld_off.gc_cell_w = imm1;
                            g_ld_off.gc_cell_h = imm2;
                            got_cells = 1;
                            break;
                        }
                    }
                }
                if (!got_span && ld_dfo_decode_ldur_x(w[i], &rt1, &rn1, &imm1) &&
                    rn1 == 0u && imm1 >= 0x0fu && imm1 <= 0x40u) {
                    uint32_t rt2 = 0, rn2 = 0;
                    size_t imm2 = 0;
                    if (ld_dfo_decode_ldur_x(w[i + 1], &rt2, &rn2, &imm2) &&
                        rn2 == 0u && imm2 == imm1 + 8u) {
                        g_ld_off.item_span_x = imm1;
                        g_ld_off.item_span_y = imm2;
                        got_span = 1;
                    }
                }
                if ((!got_pad || !got_flags) && ld_dfo_decode_ldur_w(w[i], &rt1, &rn1, &imm1) &&
                    rn1 == 0u && imm1 >= 0x80u && imm1 <= 0x180u) {
                    for (size_t j = 1; j <= 3 && i + j < n; j++) {
                        if (!got_pad && (w[i + j] & 0xfff8001fu) == (0x37200000u | rt1)) {
                            g_ld_off.devcfg_is_pad = imm1;
                            got_pad = 1;
                            break;
                        }
                        if (!got_flags && (w[i + j] & 0xfff8001fu) == (0x36200000u | rt1)) {
                            g_ld_off.item_widget_flags = imm1;
                            got_flags = 1;
                            break;
                        }
                    }
                }
            }
        }
    }

    /* 5. From MamlWidgetGetxController.pushUpdateScale (widget_scale[7]): decode
     *    MamlWidgetGetxController.item (+0xc7 on 9261, +0xcb on newer) and ItemInfoModel.container. */
    if (widget_scale_present && widget_scale_vaddr && widget_scale_size &&
        widget_scale_vaddr[7] && widget_scale_size[7] >= 0x40u) {
        uintptr_t fn = 0;
        if (ld_vaddr_to_runtime(lib, (uintptr_t)widget_scale_vaddr[7], &fn) &&
            executable_range(fn, widget_scale_size[7])) {
            const uint32_t *w = (const uint32_t *)fn;
            size_t n = widget_scale_size[7] / 4u;
            if (n > 48u) n = 48u;
            for (size_t i = 0; i < n; i++) {
                uint32_t rt = 0, rn = 0;
                size_t imm = 0;
                if (ld_dfo_decode_ldur_w(w[i], &rt, &rn, &imm) &&
                    rn == 1u && imm >= 0x80u && imm <= 0x180u) {
                    g_ld_off.maml_ctrl_item = imm;
                    for (size_t j = i + 1; j < n && j <= i + 8u; j++) {
                        uint32_t rt2 = 0, rn2 = 0;
                        size_t imm2 = 0;
                        if (ld_dfo_decode_ldur_x(w[j], &rt2, &rn2, &imm2) &&
                            rn2 == rt && imm2 >= 0x2fu && imm2 <= 0x80u) {
                            g_ld_off.item_container = imm2;
                            break;
                        }
                    }
                    break;
                }
            }
        }
    }

    ld_blog("dart_field_offsets: gc(cols=%#zx rows=%#zx cw=%#zx ch=%#zx dock_h=%#zx icons=%#zx vars=%#zx) "
            "ic=%#zx item(sx=%#zx sy=%#zx cont=%#zx fl=%#zx) pad=%#zx maml_it=%#zx gctrl=%#lx",
            g_ld_off.gc_cols, g_ld_off.gc_rows, g_ld_off.gc_cell_w, g_ld_off.gc_cell_h,
            g_ld_off.gc_dock_h, g_ld_off.gc_icons, g_ld_off.gc_variables, g_ld_off.ic_icon_size,
            g_ld_off.item_span_x, g_ld_off.item_span_y, g_ld_off.item_container,
            g_ld_off.item_widget_flags, g_ld_off.devcfg_is_pad, g_ld_off.maml_ctrl_item,
            (unsigned long)g_ld_off.grid_ctrl_global_off);
}

/* Decode WorkspaceGetxController.widgetResizeFrameManager field offset from the
 * closure immediately preceding WidgetResizeFrameManager.addResizeFrame.
 * Scans backward in `code[0..pre_words)` (ending at `add_resize_frame`) for a
 * `bl add_resize_frame` instruction, then scans backward up to 24 instructions
 * for `movz x17, #imm; ldr wRt, [xRn, x17]` (or `ldur wRt, [xRn, #imm]`).
 * Returns 1 and writes *out_off on success, 0 on failure (fail-closed). */
static inline int ld_dfo_decode_ws_ctrl_resize_mgr(const uint32_t *pre_code,
                                                   size_t pre_words,
                                                   size_t *out_off)
{
    if (!pre_code || pre_words < 4u || !out_off) return 0;
    size_t bl_idx = pre_words;
    for (size_t i = pre_words; i > 0u; i--) {
        uint32_t w = pre_code[i - 1u];
        if ((w & 0xfc000000u) != 0x94000000u) continue;
        int32_t imm26 = (int32_t)(w & 0x03ffffffu);
        if (imm26 & (1 << 25)) imm26 |= ~0x03ffffff;
        /* Target relative to pre_code[i - 1] must equal pre_code[pre_words]. */
        if ((int64_t)(i - 1u) + (int64_t)imm26 == (int64_t)pre_words) {
            bl_idx = i - 1u;
            break;
        }
    }
    if (bl_idx >= pre_words) return 0;

    size_t scan_lo = (bl_idx > 24u) ? (bl_idx - 24u) : 0u;
    for (size_t i = bl_idx; i > scan_lo; i--) {
        uint32_t w = pre_code[i - 1u];
        if (w == 0xd65f03c0u) break; /* ret */
        if (w == 0xa9bf79fdu) break; /* stp x29, x30, [x15, #-0x10]! */
        /* Pattern A: movz x17, #imm16; ldr wRt, [xRn, x17] (offset >= 0x100). */
        if ((w & 0xfffffc00u) == 0xb8716800u && i >= 2u) {
            uint32_t prev = pre_code[i - 2u];
            if ((prev & 0xffe0001fu) == 0xd2800011u) {
                size_t imm = (size_t)((prev >> 5) & 0xffffu);
                if (imm >= 0x100u && imm < 0x800u && (imm & 3u) == 3u) {
                    *out_off = imm;
                    return 1;
                }
            }
        }
        /* Pattern B: ldur wRt, [xRn, #imm] (if offset ever drops below 0x100). */
        uint32_t rt = 0, rn = 0;
        size_t imm = 0;
        if (ld_dfo_decode_ldur_w(w, &rt, &rn, &imm) &&
            imm >= 0x80u && imm <= 0xffu && (imm & 3u) == 3u) {
            *out_off = imm;
            return 1;
        }
    }
    return 0;
}

/* Decode ResizeFrameController.widgetRx offset from resizeWidgetIfNeeded head. */
static inline int ld_dfo_decode_rfc_widget_rx(const uint32_t *code,
                                              size_t words,
                                              size_t *out_off)
{
    if (!code || words < 8u || !out_off) return 0;
    size_t limit = words < 24u ? words : 24u;
    for (size_t i = 0; i < limit; i++) {
        uint32_t rt = 0, rn = 0;
        size_t imm = 0;
        if (ld_dfo_decode_ldur_w(code[i], &rt, &rn, &imm) &&
            rt == 1u && rn == 0u && imm >= 0x0bu && imm <= 0x80u && (imm & 3u) == 3u) {
            *out_off = imm;
            return 1;
        }
    }
    return 0;
}

/* Decode ResizeFrameController.{cellX,cellY,spanX,spanY} (4 consecutive +4 Smi
 * fields) from ResizeFrameController.commitWidgetResize. */
static inline int ld_dfo_decode_rfc_cell_offsets(const uint32_t *code,
                                                 size_t words,
                                                 size_t out_offs[4])
{
    if (!code || words < 16u || !out_offs) return 0;
    size_t seen[64];
    size_t n_seen = 0;
    for (size_t i = 0; i < words && n_seen < 64u; i++) {
        uint32_t rt = 0, rn = 0;
        size_t imm = 0;
        if (ld_dfo_decode_ldur_w(code[i], &rt, &rn, &imm) &&
            rt == 1u && rn == 0u && imm >= 0x40u && imm <= 0x140u && (imm & 3u) == 3u) {
            seen[n_seen++] = imm;
        }
    }
    for (size_t i = 0; i + 3u < n_seen; i++) {
        if (seen[i + 1u] == seen[i] + 4u &&
            seen[i + 2u] == seen[i] + 8u &&
            seen[i + 3u] == seen[i] + 12u) {
            out_offs[0] = seen[i];
            out_offs[1] = seen[i + 1u];
            out_offs[2] = seen[i + 2u];
            out_offs[3] = seen[i + 3u];
            return 1;
        }
    }
    return 0;
}

/* Decode GridConfig.origin, GridVariables.orientation & layoutMode from ComputePipeline.compute. */
static inline int ld_dfo_decode_compute_pipeline(const uint32_t *code,
                                                 size_t words,
                                                 size_t gc_cell_h,
                                                 size_t *out_gc_origin,
                                                 size_t *out_gv_orientation,
                                                 size_t *out_gv_layout_mode)
{
    if (!code || words < 16u) return 0;
    int got_orig = 0, got_gv = 0;
    for (size_t i = 0; i < words; i++) {
        uint32_t rt = 0, rn = 0;
        size_t imm = 0;
        if (!got_orig && out_gc_origin &&
            ld_dfo_decode_ldur_d(code[i], &rt, &rn, &imm) && imm == gc_cell_h) {
            for (size_t k = 1u; k <= 6u && i + k < words; k++) {
                uint32_t wrt = 0, wrn = 0;
                size_t wimm = 0;
                if (ld_dfo_decode_ldur_w(code[i + k], &wrt, &wrn, &wimm) &&
                    wrn == rn && wimm > gc_cell_h && wimm <= gc_cell_h + 0x30u && (wimm & 3u) == 3u) {
                    *out_gc_origin = wimm;
                    got_orig = 1;
                    break;
                }
            }
        }
        if (!got_gv && out_gv_orientation && out_gv_layout_mode &&
            ld_dfo_decode_ldur_w(code[i], &rt, &rn, &imm) &&
            rn == 0u && imm >= 0x17u && imm <= 0x40u && (imm & 3u) == 3u) {
            for (size_t k = 1u; k <= 5u && i + k < words; k++) {
                uint32_t rt2 = 0, rn2 = 0;
                size_t imm2 = 0;
                if (ld_dfo_decode_ldur_w(code[i + k], &rt2, &rn2, &imm2) &&
                    rn2 == 0u && imm2 == imm + 4u) {
                    *out_gv_orientation = imm;
                    *out_gv_layout_mode = imm2;
                    got_gv = 1;
                    break;
                }
            }
        }
    }
    return got_orig || got_gv;
}

/* Decode GridConfig.title & TitleConfig.titleHeight from WidgetContainerWidget.widgetContainerHeight. */
static inline int ld_dfo_decode_widget_height_title(const uint32_t *code,
                                                    size_t words,
                                                    size_t *out_gc_title,
                                                    size_t *out_tc_title_h)
{
    if (!code || words < 8u || !out_gc_title || !out_tc_title_h) return 0;
    for (size_t i = 0; i + 3u < words; i++) {
        uint32_t wrt = 0, wrn = 0;
        size_t wimm = 0;
        if (!ld_dfo_decode_ldur_w(code[i], &wrt, &wrn, &wimm)) continue;
        if (wrn != 0u || wimm < 0x50u || wimm > 0x90u || (wimm & 3u) != 3u) continue;
        for (size_t k = 1u; k <= 3u && i + k < words; k++) {
            uint32_t drt = 0, drn = 0;
            size_t dimm = 0;
            if (ld_dfo_decode_ldur_d(code[i + k], &drt, &drn, &dimm) &&
                drn == wrt && dimm >= 0x0fu && dimm <= 0x50u) {
                *out_gc_title = wimm;
                *out_tc_title_h = dimm;
                return 1;
            }
        }
    }
    return 0;
}

/* Decode MiuiWidgetGetxController.item from MiuiWidgetGetxController.initWidgetSize. */
static inline int ld_dfo_decode_widget_ctrl_item(const uint32_t *code,
                                                 size_t words,
                                                 size_t *out_off)
{
    if (!code || words < 4u || !out_off) return 0;
    size_t limit = words < 16u ? words : 16u;
    for (size_t i = 0; i < limit; i++) {
        uint32_t rt = 0, rn = 0;
        size_t imm = 0;
        if (ld_dfo_decode_ldur_w(code[i], &rt, &rn, &imm) &&
            rn != 29u && imm >= 0x60u && imm <= 0x140u && (imm & 3u) == 3u) {
            *out_off = imm;
            return 1;
        }
    }
    return 0;
}

/* Decode ValidSizeAdaptShortcutMenu item->widget field from onItemClick. */
static inline int ld_dfo_decode_menu_item_widget(const uint32_t *code,
                                                 size_t words,
                                                 size_t *out_off)
{
    if (!code || words < 8u || !out_off) return 0;
    for (size_t i = 0; i + 4u < words; i++) {
        uint32_t rt = 0, rn = 0;
        size_t imm = 0;
        if (!ld_dfo_decode_ldur_w(code[i], &rt, &rn, &imm)) continue;
        if (rt != 3u || rn != 1u || imm < 0x13u || imm > 0x60u || (imm & 3u) != 3u) continue;
        for (size_t k = 1u; k <= 4u && i + k < words; k++) {
            if (code[i + k] == 0xf85ff060u) { /* ldur x0, [x3, #-1] */
                *out_off = imm;
                return 1;
            }
        }
    }
    return 0;
}

/* Decode RxImpl._value from RxImpl.value getter body (ldur w0, [x1, #imm]). */
static inline int ld_dfo_decode_rx_value(const uint32_t *code,
                                         size_t words,
                                         size_t *out_off)
{
    if (!code || words < 4u || !out_off) return 0;
    size_t limit = words < 20u ? words : 20u;
    for (size_t i = 0; i < limit; i++) {
        uint32_t rt = 0, rn = 0;
        size_t imm = 0;
        if (ld_dfo_decode_ldur_w(code[i], &rt, &rn, &imm) &&
            rt == 0u && rn == 1u && imm >= 0x07u && imm <= 0x30u && (imm & 3u) == 3u) {
            *out_off = imm;
            return 1;
        }
    }
    return 0;
}

/* Decode all 11 core ItemInfoModel int64 offsets from ItemInfoModel.copy:
 * out[0..10] = { id, type_id, span_x, span_y, screen, cell_x, cell_y,
 *                container, min_span_x, min_span_y, kind }. */
static inline int ld_dfo_decode_item_info_copy(const uint32_t *code,
                                               size_t words,
                                               size_t out[11])
{
    if (!code || words < 16u || !out) return 0;
    size_t limit = words < 48u ? words : 48u;
    size_t raw[16];
    size_t n = 0;
    for (size_t i = 0; i < limit && n < 16u; i++) {
        uint32_t rt = 0, rn = 0;
        size_t imm = 0;
        if (ld_dfo_decode_ldur_x(code[i], &rt, &rn, &imm) &&
            rn == 1u && imm >= 0x07u && imm <= 0xa0u) {
            raw[n++] = imm;
        }
    }
    if (n < 12u) return 0;
    /* raw[0]=id, [1]=type_id, [2]=title/rank, [3]=span_x, [4]=span_y,
     * [5]=screen, [6]=cell_x, [7]=cell_y, [8]=container, [9]=min_span_x,
     * [10]=min_span_y, [11]=kind. Require strictly monotonic offsets. */
    for (size_t i = 1u; i < 12u; i++) {
        if (raw[i] <= raw[i - 1u]) return 0;
    }
    out[0] = raw[0];
    out[1] = raw[1];
    out[2] = raw[3];
    out[3] = raw[4];
    out[4] = raw[5];
    out[5] = raw[6];
    out[6] = raw[7];
    out[7] = raw[8];
    out[8] = raw[9];
    out[9] = raw[10];
    out[10] = raw[11];
    return 1;
}

/* Decode FolderLayout1x1.{inHotseat, previewW, previewH} from FolderLayout1x1.calItemSize. */
static inline int ld_dfo_decode_fls_1x1(const uint32_t *code,
                                        size_t words,
                                        size_t *out_in_hotseat,
                                        size_t *out_preview_w,
                                        size_t *out_preview_h)
{
    if (!code || words < 16u || !out_in_hotseat || !out_preview_w || !out_preview_h) return 0;
    size_t limit = words < 24u ? words : 24u;
    size_t hot = 0;
    size_t sturs[8];
    size_t n_stur = 0;
    for (size_t i = 0; i < limit; i++) {
        uint32_t rt = 0, rn = 0;
        size_t imm = 0;
        if (!hot && ld_dfo_decode_ldur_w(code[i], &rt, &rn, &imm) &&
            rn == 1u && imm >= 0x17u && imm <= 0x80u && (imm & 3u) == 3u) {
            hot = imm;
        }
        if (n_stur < 8u && ld_dfo_decode_stur_d(code[i], &rt, &rn, &imm) &&
            rn == 1u && imm >= 0x07u && imm <= 0x60u) {
            sturs[n_stur++] = imm;
        }
    }
    if (!hot || n_stur < 4u) return 0;
    *out_in_hotseat = hot;
    *out_preview_w = sturs[2];
    *out_preview_h = sturs[3];
    return 1;
}

/* Decode FolderClingBlurController.inLaptopAllApps Rx field offset. */
static inline int ld_dfo_decode_folder_blur_laptop(const uint32_t *code,
                                                   size_t words,
                                                   size_t *out_off)
{
    if (!code || words < 2u || !out_off) return 0;
    size_t limit = words < 8u ? words : 8u;
    for (size_t i = 0; i < limit; i++) {
        uint32_t rt = 0, rn = 0;
        size_t imm = 0;
        if (ld_dfo_decode_ldur_w(code[i], &rt, &rn, &imm) &&
            rn == 1u && imm >= 0x0bu && imm <= 0x80u && (imm & 3u) == 3u) {
            *out_off = imm;
            return 1;
        }
    }
    return 0;
}

struct ld_dfo_ext_sources {
    int home_opt_present;
    const uint64_t *home_opt_vaddr;
    const size_t *home_opt_size;
    int widget_scale_present;
    const uint64_t *widget_scale_vaddr;
    const size_t *widget_scale_size;
    int widget_geometry_present;
    const uint64_t *widget_geometry_vaddr;
    const size_t *widget_geometry_size;
    int widget_resize_present;
    const uint64_t *widget_resize_vaddr;
    const size_t *widget_resize_size;
    uint64_t home_margin_vaddr;
    size_t home_margin_size;
    int offset_probe_present;
    const uint64_t *offset_probe_vaddr;
    const size_t *offset_probe_size;
};

static inline void ld_dart_offsets_decode_ext(const ld_lib_info *lib, const struct ld_dfo_ext_sources *src)
{
    static uint32_t done_mask;
    if (!lib || !src) return;
    uint32_t prev_mask = done_mask;

    /* Bit 0: ComputePipeline.compute -> gc_origin, gv_orientation, gv_layout_mode */
    if (!(done_mask & (1u << 0)) && src->home_opt_present &&
        src->home_opt_vaddr && src->home_opt_size &&
        src->home_opt_vaddr[1] && src->home_opt_size[1] >= 64u) {
        uintptr_t fn = 0;
        if (ld_vaddr_to_runtime(lib, (uintptr_t)src->home_opt_vaddr[1], &fn) &&
            executable_range(fn, src->home_opt_size[1])) {
            size_t orig = g_ld_off.gc_origin, ori = g_ld_off.gv_orientation, lay = g_ld_off.gv_layout_mode;
            if (ld_dfo_decode_compute_pipeline((const uint32_t *)fn, src->home_opt_size[1] / 4u,
                                               g_ld_off.gc_cell_h, &orig, &ori, &lay)) {
                g_ld_off.gc_origin = orig;
                g_ld_off.gv_orientation = ori;
                g_ld_off.gv_layout_mode = lay;
                done_mask |= (1u << 0);
            }
        }
    }

    /* Bit 1: WidgetContainerWidget.widgetContainerHeight -> gc_title, tc_title_h */
    if (!(done_mask & (1u << 1))) {
        uint64_t va = 0;
        size_t sz = 0;
        if (src->widget_scale_present && src->widget_scale_vaddr && src->widget_scale_size &&
            src->widget_scale_vaddr[9] && src->widget_scale_size[9] >= 64u) {
            va = src->widget_scale_vaddr[9];
            sz = src->widget_scale_size[9];
        } else if (src->widget_geometry_present && src->widget_geometry_vaddr && src->widget_geometry_size &&
                   src->widget_geometry_vaddr[0] && src->widget_geometry_size[0] >= 64u) {
            va = src->widget_geometry_vaddr[0];
            sz = src->widget_geometry_size[0];
        }
        uintptr_t fn = 0;
        if (va && ld_vaddr_to_runtime(lib, (uintptr_t)va, &fn) && executable_range(fn, sz)) {
            size_t gt = 0, th = 0;
            if (ld_dfo_decode_widget_height_title((const uint32_t *)fn, sz / 4u, &gt, &th)) {
                g_ld_off.gc_title = gt;
                g_ld_off.tc_title_h = th;
                done_mask |= (1u << 1);
            }
        }
    }

    /* Bit 2: MiuiWidgetGetxController.initWidgetSize -> widget_ctrl_item */
    if (!(done_mask & (1u << 2)) && src->widget_geometry_present &&
        src->widget_geometry_vaddr && src->widget_geometry_size &&
        src->widget_geometry_vaddr[1] && src->widget_geometry_size[1] >= 32u) {
        uintptr_t fn = 0;
        if (ld_vaddr_to_runtime(lib, (uintptr_t)src->widget_geometry_vaddr[1], &fn) &&
            executable_range(fn, src->widget_geometry_size[1])) {
            size_t off = 0;
            if (ld_dfo_decode_widget_ctrl_item((const uint32_t *)fn, src->widget_geometry_size[1] / 4u, &off)) {
                g_ld_off.widget_ctrl_item = off;
                done_mask |= (1u << 2);
            }
        }
    }

    /* Bit 3: ValidSizeAdaptShortcutMenu.onItemClick -> menu_item_widget */
    if (!(done_mask & (1u << 3)) && src->widget_resize_present &&
        src->widget_resize_vaddr && src->widget_resize_size &&
        src->widget_resize_vaddr[11] && src->widget_resize_size[11] >= 64u) {
        uintptr_t fn = 0;
        if (ld_vaddr_to_runtime(lib, (uintptr_t)src->widget_resize_vaddr[11], &fn) &&
            executable_range(fn, src->widget_resize_size[11])) {
            size_t off = 0;
            if (ld_dfo_decode_menu_item_widget((const uint32_t *)fn, src->widget_resize_size[11] / 4u, &off)) {
                g_ld_off.menu_item_widget = off;
                done_mask |= (1u << 3);
            }
        }
    }

    /* Bit 4: GridController.currentConfig -> bl RxImpl.value -> rx_value */
    if (!(done_mask & (1u << 4)) && src->home_margin_vaddr && src->home_margin_size >= 32u) {
        uintptr_t fn = 0;
        if (ld_vaddr_to_runtime(lib, (uintptr_t)src->home_margin_vaddr, &fn) &&
            executable_range(fn, src->home_margin_size)) {
            const uint32_t *w = (const uint32_t *)fn;
            size_t n = src->home_margin_size / 4u;
            for (size_t i = n; i > 0u; i--) {
                if ((w[i - 1u] & 0xfc000000u) != 0x94000000u) continue;
                int32_t imm26 = (int32_t)(w[i - 1u] & 0x03ffffffu);
                if (imm26 & (1 << 25)) imm26 |= ~0x03ffffff;
                uintptr_t callee = (uintptr_t)((int64_t)(fn + (i - 1u) * 4u) + ((int64_t)imm26 << 2));
                size_t rx_off = 0;
                if (executable_range(callee, 80u) &&
                    ld_dfo_decode_rx_value((const uint32_t *)callee, 20u, &rx_off)) {
                    g_ld_off.rx_value = rx_off;
                    done_mask |= (1u << 4);
                    break;
                }
            }
        }
    }

    /* Bits 5..7: offset_probe_targets = { ItemInfoModel.copy, FolderLayout1x1.calItemSize, FolderClingBlurController.inLaptopAllApps } */
    if (src->offset_probe_present && src->offset_probe_vaddr && src->offset_probe_size) {
        if (!(done_mask & (1u << 5)) && src->offset_probe_vaddr[0] && src->offset_probe_size[0] >= 64u) {
            uintptr_t fn = 0;
            if (ld_vaddr_to_runtime(lib, (uintptr_t)src->offset_probe_vaddr[0], &fn) &&
                executable_range(fn, src->offset_probe_size[0])) {
                size_t io[11] = {0};
                if (ld_dfo_decode_item_info_copy((const uint32_t *)fn, src->offset_probe_size[0] / 4u, io)) {
                    g_ld_off.item_id = io[0];
                    g_ld_off.item_type_id = io[1];
                    g_ld_off.item_span_x = io[2];
                    g_ld_off.item_span_y = io[3];
                    g_ld_off.item_screen = io[4];
                    g_ld_off.item_cell_x = io[5];
                    g_ld_off.item_cell_y = io[6];
                    g_ld_off.item_container = io[7];
                    g_ld_off.item_min_span_x = io[8];
                    g_ld_off.item_min_span_y = io[9];
                    g_ld_off.item_kind = io[10];
                    done_mask |= (1u << 5);
                }
            }
        }
        if (!(done_mask & (1u << 6)) && src->offset_probe_vaddr[1] && src->offset_probe_size[1] >= 64u) {
            uintptr_t fn = 0;
            if (ld_vaddr_to_runtime(lib, (uintptr_t)src->offset_probe_vaddr[1], &fn) &&
                executable_range(fn, src->offset_probe_size[1])) {
                size_t hot = 0, pw = 0, ph = 0;
                if (ld_dfo_decode_fls_1x1((const uint32_t *)fn, src->offset_probe_size[1] / 4u, &hot, &pw, &ph)) {
                    g_ld_off.fls_in_hotseat = hot;
                    g_ld_off.fls_preview_w = pw;
                    g_ld_off.fls_preview_h = ph;
                    done_mask |= (1u << 6);
                }
            }
        }
        if (!(done_mask & (1u << 7)) && src->offset_probe_vaddr[2] && src->offset_probe_size[2] >= 16u) {
            uintptr_t fn = 0;
            if (ld_vaddr_to_runtime(lib, (uintptr_t)src->offset_probe_vaddr[2], &fn) &&
                executable_range(fn, src->offset_probe_size[2])) {
                size_t lap = 0;
                if (ld_dfo_decode_folder_blur_laptop((const uint32_t *)fn, src->offset_probe_size[2] / 4u, &lap)) {
                    g_ld_off.folder_blur_in_laptop = lap;
                    done_mask |= (1u << 7);
                }
            }
        }
    }

    if (done_mask != prev_mask) {
        ld_blog("dart_field_offsets_ext: mask=%#x orig=%#zx gv=(%#zx,%#zx) title=(%#zx,%#zx) "
                "wci=%#zx miw=%#zx rx=%#zx item=(id=%#zx ty=%#zx scr=%#zx xy=%#zx,%#zx min=%#zx,%#zx k=%#zx) "
                "fls=(%#zx,%#zx,%#zx) fb=%#zx",
                done_mask, g_ld_off.gc_origin, g_ld_off.gv_orientation, g_ld_off.gv_layout_mode,
                g_ld_off.gc_title, g_ld_off.tc_title_h, g_ld_off.widget_ctrl_item,
                g_ld_off.menu_item_widget, g_ld_off.rx_value, g_ld_off.item_id,
                g_ld_off.item_type_id, g_ld_off.item_screen, g_ld_off.item_cell_x,
                g_ld_off.item_cell_y, g_ld_off.item_min_span_x, g_ld_off.item_min_span_y,
                g_ld_off.item_kind, g_ld_off.fls_in_hotseat, g_ld_off.fls_preview_w,
                g_ld_off.fls_preview_h, g_ld_off.folder_blur_in_laptop);
    }
}

#endif /* LD_DART_FIELD_OFFSETS_H */
