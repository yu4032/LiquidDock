#ifndef LIQUIDDOCK_FOLDER_SWIPE_DECODE_H
#define LIQUIDDOCK_FOLDER_SWIPE_DECODE_H

/* AOT instruction decoders for folder_swipe_page.h (included after globals). */


static inline uintptr_t ld_fsp_decode_bl(uintptr_t pc, uint32_t w)
{
    if ((w & 0xfc000000u) != 0x94000000u) return 0;
    int32_t imm26 = (int32_t)(w & 0x03ffffffu);
    if (imm26 & 0x02000000) imm26 |= (int32_t)0xfc000000u;
    return (uintptr_t)((intptr_t)pc + ((intptr_t)imm26 << 2));
}

/* Decode model_off (before BL getRealContentCount) and strat_off (before BL updateFolderItemsCount)
 * from FolderIconGetxController.runLoadAction. */
static int ld_fsp_decode_run_load(uintptr_t fn, size_t sz, uintptr_t fn_count, uintptr_t fn_update,
                                  unsigned *out_model_off, unsigned *out_strat_off)
{
    if (!fn || sz < 0x80u || !executable_range(fn, sz)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = sz / 4u;
    if (n > 128u) n = 128u;
    unsigned model_off = 0, strat_off = g_fls_strat_off;
    for (size_t i = 0; i < n; i++) {
        uintptr_t target = ld_fsp_decode_bl(fn + i * 4u, w[i]);
        if (!target) continue;
        if (target == fn_count && !model_off) {
            size_t back = (i > 8u) ? (i - 8u) : 0u;
            for (size_t j = i; j > back; j--) {
                uint32_t ins = w[j - 1u];
                if ((ins & 0xffe00c00u) == 0xb8400000u) {
                    unsigned rn = (ins >> 5) & 31u;
                    unsigned imm9 = (ins >> 12) & 0x1ffu;
                    if (rn != 29u && imm9 >= 0x10u && imm9 < 0x180u) {
                        model_off = imm9;
                        break;
                    }
                }
            }
        } else if (target == fn_update && !strat_off) {
            size_t back = (i > 12u) ? (i - 12u) : 0u;
            for (size_t j = i; j > back; j--) {
                uint32_t ins = w[j - 1u];
                if ((ins & 0xffe0001fu) == 0xd2800011u) {
                    unsigned imm16 = (ins >> 5) & 0xffffu;
                    if (imm16 >= 0x40u && imm16 < 0x400u) {
                        strat_off = imm16;
                        break;
                    }
                }
            }
        }
    }
    if (!model_off || !strat_off) return 0;
    *out_model_off = model_off;
    *out_strat_off = strat_off;
    return 1;
}

/* Decode predict_off (ldur w2, [x1, #imm9]) right before BL runLoadAction in loadItemIcons. */
static int ld_fsp_decode_load_item_icons(uintptr_t fn, size_t sz, uintptr_t fn_run_load,
                                         unsigned *out_predict_off)
{
    if (!fn || sz < 0x40u || !executable_range(fn, sz)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = sz / 4u;
    if (n > 256u) n = 256u;
    for (size_t i = 0; i < n; i++) {
        if (ld_fsp_decode_bl(fn + i * 4u, w[i]) != fn_run_load) continue;
        size_t back = (i > 6u) ? (i - 6u) : 0u;
        for (size_t j = i; j > back; j--) {
            uint32_t ins = w[j - 1u];
            if ((ins & 0xffe00fffu) == 0xb8400022u) { /* ldur w2, [x1, #imm9] */
                unsigned imm9 = (ins >> 12) & 0x1ffu;
                if (imm9 >= 0x10u && imm9 < 0x180u) {
                    *out_predict_off = imm9;
                    return 1;
                }
            }
        }
    }
    return 0;
}

/* Decode PointerEvent.position offset from PointerEvent.position (ldur w0, [x1, #imm9]). */
static int ld_fsp_decode_pos_off(uintptr_t fn, size_t sz, unsigned *out_off)
{
    if (!fn || sz < 8u || !executable_range(fn, sz)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = sz / 4u;
    if (n > 12u) n = 12u;
    for (size_t i = 0; i < n; i++) {
        if ((w[i] & 0xffe00fffu) == 0xb8400020u) { /* ldur w0, [x1, #imm9] */
            unsigned imm9 = (w[i] >> 12) & 0x1ffu;
            if (imm9 >= 0x07u && imm9 < 0x100u) {
                *out_off = imm9;
                return 1;
            }
        }
    }
    return 0;
}

/* Decode PointerEvent.pointer offset from _TransformedPointerEvent.pointer (ldur x1, [x0, #imm9]). */
static int ld_fsp_decode_ptr_off(uintptr_t fn, size_t sz, unsigned *out_off)
{
    if (!fn || sz < 16u || !executable_range(fn, sz)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = sz / 4u;
    if (n > 20u) n = 20u;
    for (size_t i = 0; i < n; i++) {
        if ((w[i] & 0xffe00fffu) == 0xf8400001u) { /* ldur x1, [x0, #imm9] */
            unsigned imm9 = (w[i] >> 12) & 0x1ffu;
            if (imm9 >= 0x07u && imm9 < 0x100u) {
                *out_off = imm9;
                return 1;
            }
        }
    }
    return 0;
}

/* Decode field offsets from WorkspaceGetxController.getCurrentScreenId so we can
 * read currentScreenId directly from the Dart heap without calling any Dart function. */
static unsigned ld_fsp_decode_rx_val_off(uintptr_t fn)
{
    if (!fn || !executable_range(fn, 0x48u)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    unsigned off = 0;
    for (size_t i = 0; i < 18u; i++) {
        if ((w[i] & 0xffe00fffu) == 0xb8400020u) { /* ldur w0, [x1, #imm9] */
            unsigned imm9 = (w[i] >> 12) & 0x1ffu;
            if (imm9 >= 0x07u && imm9 < 0x40u) off = imm9;
        }
        if (w[i] == 0xd65f03c0u) break;
    }
    return off;
}

static void ld_fsp_decode_screen_id_offsets(uintptr_t fn, size_t sz,
                                            unsigned *out_list_off, unsigned *out_idx_off,
                                            unsigned *out_rx_list_val, unsigned *out_rx_int_val)
{
    if (!fn || sz < 0x90u || !executable_range(fn, sz)) return;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = sz / 4u;
    if (n > 48u) n = 48u;
    unsigned list_off = 0, idx_off = 0;
    uintptr_t list_fn = 0, idx_fn = 0;
    for (size_t i = 0; i + 4u < n; i++) {
        if (!list_off && (w[i] & 0xffe00fffu) == 0xb8400003u) { /* ldur w3, [x0, #imm9] */
            unsigned imm9 = (w[i] >> 12) & 0x1ffu;
            if (imm9 >= 0x10u && imm9 < 0x180u) {
                for (size_t k = 1u; k <= 5u && i + k < n; k++) {
                    uintptr_t tgt = ld_fsp_decode_bl(fn + (i + k) * 4u, w[i + k]);
                    if (tgt) { list_off = imm9; list_fn = tgt; break; }
                }
            }
        } else if (list_off && !idx_off && (w[i] & 0xffe00fffu) == 0xb8400001u) { /* ldur w1, [x0, #imm9] */
            unsigned imm9 = (w[i] >> 12) & 0x1ffu;
            if (imm9 >= 0x10u && imm9 < 0x180u) {
                for (size_t k = 1u; k <= 4u && i + k < n; k++) {
                    uintptr_t tgt = ld_fsp_decode_bl(fn + (i + k) * 4u, w[i + k]);
                    if (tgt) { idx_off = imm9; idx_fn = tgt; break; }
                }
            }
        }
    }
    if (list_off && idx_off) {
        *out_list_off = list_off;
        *out_idx_off = idx_off;
        unsigned rv = ld_fsp_decode_rx_val_off(list_fn);
        unsigned iv = ld_fsp_decode_rx_val_off(idx_fn);
        if (rv && out_rx_list_val && !*out_rx_list_val) *out_rx_list_val = rv;
        if (iv && out_rx_int_val && !*out_rx_int_val) *out_rx_int_val = iv;
    }
}

/* Decode GetInstance._singl field-table offset and _InstanceBuilderFactory.dependency offset
 * by following FolderIconGetxController.find -> GetInstance.find -> find_inner -> getDependency. */
static void ld_fsp_decode_getx_singl(uintptr_t fn_find, size_t sz_find,
                                     unsigned *out_singl_ft_off, unsigned *out_dep_off)
{
    if (!fn_find || sz_find < 0x40u || !executable_range(fn_find, sz_find)) return;
    const uint32_t *w = (const uint32_t *)fn_find;
    size_t n = sz_find / 4u;
    if (n > 48u) n = 48u;
    uintptr_t fn_get_find = 0;
    for (size_t i = 0; i < n; i++) {
        if (w[i] == 0xd65f03c0u) break;
        uintptr_t tgt = ld_fsp_decode_bl(fn_find + i * 4u, w[i]);
        if (tgt) fn_get_find = tgt;
    }
    if (!fn_get_find || !executable_range(fn_get_find, 0xa0u)) return;
    const uint32_t *wf = (const uint32_t *)fn_get_find;
    uintptr_t fn_inner = 0;
    for (size_t i = 0; i < 48u; i++) {
        if (wf[i] == 0xd65f03c0u) break;
        uintptr_t tgt = ld_fsp_decode_bl(fn_get_find + i * 4u, wf[i]);
        if (tgt) fn_inner = tgt;
    }
    if (!fn_inner || !executable_range(fn_inner, 0x160u)) return;
    const uint32_t *wi = (const uint32_t *)fn_inner;
    unsigned ft_off = 0, dep_off = 0;
    for (size_t i = 0; i + 2u < 96u; i++) {
        if (!ft_off && wi[i] == 0xf9403f40u && (wi[i + 1u] & 0xffc003ffu) == 0xf9400000u) {
            /* ldr x0, [x26, #0x78]; ldr x0, [x0, #imm12*8] */
            unsigned imm = ((wi[i + 1u] >> 10) & 0xfffu) * 8u;
            if (imm >= 0x100u && imm < 0x8000u) ft_off = imm;
        }
        if (ft_off && !dep_off) {
            uintptr_t tgt = ld_fsp_decode_bl(fn_inner + i * 4u, wi[i]);
            if (tgt && executable_range(tgt, 0x40u)) {
                const uint32_t *wd = (const uint32_t *)tgt;
                for (size_t j = 0; j < 10u; j++) {
                    if ((wd[j] & 0xffe00fffu) == 0xb8400001u) { /* ldur w1, [x0, #imm9] */
                        unsigned imm9 = (wd[j] >> 12) & 0x1ffu;
                        if (imm9 >= 0x07u && imm9 < 0x40u) {
                            dep_off = imm9;
                            break;
                        }
                    }
                }
            }
        }
    }
    if (ft_off && dep_off) {
        *out_singl_ft_off = ft_off;
        *out_dep_off = dep_off;
    }
}

/* Decode PointerDownEvent (a,b), PointerUpEvent (a,b), and PointerCancelEvent (a,b) CIDs
 * from GestureBinding._handlePointerEventImmediately.
 * Each `is Pointer*Event` check compiles to `ubfx x3, x3, #12, #20` followed by two
 * `movz x17, #cid` instructions (subclass + base class). */
static int ld_fsp_decode_pointer_cids(uintptr_t fn, size_t sz,
                                      uint32_t *down_a, uint32_t *down_b,
                                      uint32_t *up_a, uint32_t *up_b,
                                      uint32_t *cancel_a, uint32_t *cancel_b)
{
    if (!fn || sz < 0x600u || !executable_range(fn, sz)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = sz / 4u;
    if (n > 0x200u) n = 0x200u;
    uint32_t da = 0, db = 0, ua = 0, ub = 0, ca = 0, cb = 0;
    uint32_t prev2_a = 0, prev2_b = 0;
    uint32_t prev_a = 0, prev_b = 0;
    for (size_t i = 0; i + 6u < n; i++) {
        if (w[i] != 0xd34c7c63u) continue; /* ubfx x3, x3, #12, #20 */
        uint32_t c1 = 0, c2 = 0;
        for (size_t k = 1; k <= 8u && i + k < n; k++) {
            uint32_t ins = w[i + k];
            if ((ins & 0xffe0001fu) == 0xd2800011u) { /* movz x17, #imm16 */
                uint32_t imm = (ins >> 5) & 0xffffu;
                if (imm > 100u) {
                    if (!c1) c1 = imm;
                    else if (!c2 && imm != c1) { c2 = imm; break; }
                }
            }
        }
        if (!c1 || !c2) continue;
        if (!da) {
            da = c1; db = c2;
        } else if (i * 4u >= 0x480u) {
            int has_hit_tests_load = 0;
            for (size_t k = 8u; k <= 20u && i + k < n; k++) {
                uint32_t ins = w[i + k];
                unsigned imm9 = (ins >> 12) & 0x1ffu;
                if ((ins & 0xffe00c00u) == 0xb8400000u && imm9 >= 0x10u && imm9 < 0x60u) {
                    has_hit_tests_load = 1;
                    break;
                }
            }
            if (has_hit_tests_load) {
                /* Flutter checks `event is PointerUpEvent || event is PointerCancelEvent || event is PointerRemovedEvent`:
                 * prev2 = PointerUpEvent, prev = PointerCancelEvent, current = PointerRemovedEvent. */
                ua = prev2_a; ub = prev2_b;
                ca = prev_a; cb = prev_b;
                break;
            }
        }
        prev2_a = prev_a; prev2_b = prev_b;
        prev_a = c1; prev_b = c2;
    }
    if (!da || !db || !ua || !ub) return 0;
    *down_a = da; *down_b = db;
    *up_a = ua; *up_b = ub;
    *cancel_a = ca; *cancel_b = cb;
    return 1;
}

/* Find runLoadAction's direct model.contents[x6] loop index site. */
static uintptr_t ld_fsp_find_direct_idx_site(uintptr_t fn, size_t sz)
{
    if (!fn || sz < 0x100u || !executable_range(fn, sz)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = sz / 4u;
    for (size_t i = 0; i + 4u < n; i++) {
        if (w[i] == 0xb840b100u &&
            w[i + 1u] == 0x93417c01u &&
            w[i + 2u] == 0xaa0103e0u &&
            w[i + 3u] == 0xaa0603e1u) {
            return fn + i * 4u;
        }
    }
    return 0;
}

/* Find the inlined ShortcutsAdapter fast-path index sites inside runLoadAction:
 *   Branch A: ldur x3, [x29, #-simm9]; ldur w1, [x0, #0xf]; add x1, x1, x28, lsl #32; ldur w2, [x1, #0xb]
 *   Branch B: ldur x3, [x29, #-simm9]; ldur w1, [x0, #0x7]; add x1, x1, x28, lsl #32; ldur w4, [x1, #imm9] */
static uintptr_t ld_fsp_find_inline_idx_site(uintptr_t fn, size_t sz)
{
    if (!fn || sz < 0x100u || !executable_range(fn, sz)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = sz / 4u;
    for (size_t i = 1u; i + 4u < n; i++) {
        if ((w[i - 1u] & 0xffe00fffu) == 0xf84003a3u &&
            w[i] == 0xb840f001u &&
            w[i + 1u] == 0x8b1c8021u &&
            w[i + 2u] == 0xb840b022u) {
            return fn + i * 4u;
        }
    }
    return 0;
}

static uintptr_t ld_fsp_find_inline_idx2_site(uintptr_t fn, size_t sz)
{
    if (!fn || sz < 0x100u || !executable_range(fn, sz)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = sz / 4u;
    for (size_t i = 1u; i + 4u < n; i++) {
        if ((w[i - 1u] & 0xffe00fffu) == 0xf84003a3u &&
            w[i] == 0xb8407001u &&
            w[i + 1u] == 0x8b1c8021u &&
            (w[i + 2u] & 0xffe00fffu) == 0xb8400024u) {
            return fn + i * 4u;
        }
    }
    return 0;
}

/* Find the real preview-icon targetX store site inside FolderPreviewIconAnimController.refreshIconProperties
 * (index < previewItemInfos.length branch):
 *   stur d6, [x8, #7]         (0xfc007106)  <-- hook site (4 straight-line non-PC-rel insns)
 *   mov  x0, x8               (0xaa0803e0)
 *   stur x8, [x29, #-simm9]   ((w & 0xffe00fff) == 0xf80003a8)
 *   stur w0, [x5, #imm9]      ((w & 0xffe00fff) == 0xb80000a0) */
static uintptr_t ld_fsp_find_anim_target_x_site(uintptr_t fn, size_t sz)
{
    if (!fn || sz < 0x500u || !executable_range(fn, sz)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = sz / 4u;
    for (size_t i = 0; i + 4u < n; i++) {
        if (w[i] == 0xfc007106u &&
            w[i + 1u] == 0xaa0803e0u &&
            (w[i + 2u] & 0xffe00fffu) == 0xf80003a8u &&
            (w[i + 3u] & 0xffe00fffu) == 0xb80000a0u) {
            return fn + i * 4u;
        }
    }
    return 0;
}

/* Find the visible-icon alpha join point (0x9bf720) and its preceding Dart Double allocator
 * (0x9bf6a0) inside FolderPreviewIconAnimController.refreshIconProperties:
 *   alloc: ldp x0, x3, [x26, #0x60] ... stur d0, [x0, #7]; stur w0, [x2, #0x33] ...
 *   join:  ldur x0, [x29, #-simm9]; ldr x0, [x26, #0x78]; ldr x0, [x0, #imm]; ldr x16, [x27, #0x40] */
static int ld_fsp_find_anim_alpha_sites(uintptr_t fn, size_t sz,
                                        uintptr_t *out_join, uintptr_t *out_alloc,
                                        int32_t *out_ctx_fp_off)
{
    if (!fn || sz < 0x820u || !executable_range(fn, sz)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = sz / 4u;
    uintptr_t ta_store = 0;
    for (size_t i = 0x600u / 4u; i + 4u < n; i++) {
        if (w[i] == 0xfc007000u &&
            (w[i + 1u] & 0xffe00fffu) == 0xb8000040u &&
            w[i + 2u] == 0x385ff050u &&
            w[i + 3u] == 0x385ff011u) {
            ta_store = i;
            break;
        }
    }
    if (!ta_store || ta_store < 16u) return 0;
    uintptr_t alloc = 0;
    for (size_t i = ta_store; i > ta_store - 16u; i--) {
        if (w[i - 1u] == 0xa9460f40u) { /* ldp x0, x3, [x26, #0x60] */
            alloc = fn + (i - 1u) * 4u;
            break;
        }
    }
    uintptr_t join = 0;
    int32_t ctx_fp = 0;
    for (size_t i = ta_store + 4u; i + 4u < n && i < ta_store + 40u; i++) {
        if (!ctx_fp && (w[i] & 0xffe00fffu) == 0xf84003a2u) { /* ldur x2, [x29, #-simm9] */
            int32_t imm9 = (int32_t)((w[i] >> 12) & 0x1ffu);
            if (imm9 & 0x100) imm9 |= ~0x1ff;
            ctx_fp = imm9;
        }
        if ((w[i] & 0xffe00fffu) == 0xf84003a0u &&
            w[i + 1u] == 0xf9403f40u &&
            (w[i + 2u] & 0xffc003ffu) == 0xf9400000u &&
            w[i + 3u] == 0xf9402370u) {
            join = fn + i * 4u;
            break;
        }
    }
    if (!alloc || !join || ctx_fp >= 0) return 0;
    *out_join = join;
    *out_alloc = alloc;
    *out_ctx_fp_off = ctx_fp;
    return 1;
}



/* Decode RenderStack clipBehavior, _hasVisualOverflow, Clip.none PP offset,
 * and RenderBox._size offset dynamically from RenderStack.paint. */
static void ld_fsp_decode_stack_paint(uintptr_t fn, size_t sz)
{
    if (!fn || sz < 0x80u || !executable_range(fn, sz)) return;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = sz / 4u;
    if (n > 40u) n = 40u;
    unsigned clip_off = 0, ovf_off = 0, pp_off = 0, size_off = 0;
    for (size_t i = 0; i + 2u < n; i++) {
        if (!clip_off && (w[i] & 0xffe00fffu) == 0xb8400041u) { /* ldur w1, [x2, #imm9] */
            unsigned imm9 = (w[i] >> 12) & 0x1ffu;
            if (imm9 >= 0x40u && imm9 < 0x120u) clip_off = imm9;
        } else if (clip_off && !pp_off &&
                   (w[i] & 0xffc003ffu) == 0x91400370u && /* add x16, x27, #hi, lsl #12 */
                   (w[i + 1u] & 0xffc003ffu) == 0xf9400210u) { /* ldr x16, [x16, #lo*8] */
            unsigned hi = ((w[i] >> 10) & 0xfffu) << 12;
            unsigned lo = ((w[i + 1u] >> 10) & 0xfffu) * 8u;
            pp_off = hi + lo;
        } else if (clip_off && !ovf_off && (w[i] & 0xffe00fffu) == 0xb8400041u) {
            unsigned imm9 = (w[i] >> 12) & 0x1ffu;
            if (imm9 >= 0x40u && imm9 < 0x120u && imm9 != clip_off) ovf_off = imm9;
        }
        if (ovf_off && !size_off) {
            uintptr_t tgt = ld_fsp_decode_bl(fn + i * 4u, w[i]);
            if (tgt && executable_range(tgt, 0x30u)) {
                const uint32_t *ws = (const uint32_t *)tgt;
                for (size_t j = 0; j < 10u; j++) {
                    if ((ws[j] & 0xffe00fffu) == 0xb8400001u) { /* ldur w1, [x0, #imm9] */
                        unsigned imm9 = (ws[j] >> 12) & 0x1ffu;
                        if (imm9 >= 0x20u && imm9 < 0xc0u) { size_off = imm9; break; }
                    }
                }
            }
        }
    }
    if (clip_off && ovf_off && pp_off && size_off) {
        g_fsp_stack_clip_off = clip_off;
        g_fsp_stack_ovf_off = ovf_off;
        g_fsp_clip_none_pp_off = pp_off;
        g_fsp_box_size_off = size_off;
    }
}

struct ld_fsp_clip_save {
    uintptr_t stack_obj;
    uint32_t orig_clip;
    uint32_t orig_ovf;
    double off_x;
    double off_y;
};

/* Find the post-`Offset.&(Offset.zero, size)` Rect capture site inside RenderStack.paint:
 *   mov x2, x0               (0xaa0003e2)
 *   ldr x1, [x27, #imm]      ((w & 0xffc003ff) == 0xf9400361)
 *   bl  Offset.&             ((w & 0xfc000000) == 0x94000000)
 *   mov x3, x0               (0xaa0003e3)  <-- hook site (4 straight-line non-PC-rel insns) */
static uintptr_t ld_fsp_find_clip_rect_site(uintptr_t fn, size_t sz)
{
    if (!fn || sz < 0x80u || !executable_range(fn, sz)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = sz / 4u;
    if (n > 80u) n = 80u;
    for (size_t i = 0; i + 4u < n; i++) {
        if (w[i] == 0xaa0003e2u &&
            (w[i + 1u] & 0xffc003ffu) == 0xf9400361u &&
            (w[i + 2u] & 0xfc000000u) == 0x94000000u &&
            w[i + 3u] == 0xaa0003e3u) {
            return fn + (i + 3u) * 4u;
        }
    }
    return 0;
}
static __thread struct ld_fsp_clip_save g_fsp_clip_saves[4];
static __thread int g_fsp_clip_depth;

/* Pre RenderStack.paint(this=x1, context=x2, offset=x3): while a folder swipe/enter-slide
 * animation is active, temporarily enable Clip.hardEdge + _hasVisualOverflow=true on ONLY
 * the active folder's inner preview RenderStack so full-distance icon slides are cleanly
 * clipped to the folder boundary without overflowing onto neighboring icons. */

/* Decode Rx<bool> field offset from a tiny EditModeGetxController getter:
 *   ldur w0, [x1, #imm9] ; add x0, x0, x28, lsl #32 ; mov x1, x0 ; bl RxObjectMixin.value */
static unsigned ld_fsp_decode_edit_rx_off(uintptr_t fn, size_t sz)
{
    if (!fn || sz < 16u || !executable_range(fn, 16u)) return 0;
    size_t n = sz / 4u;
    if (n > 16u) n = 16u;
    const uint32_t *code = (const uint32_t *)fn;
    for (size_t i = 0; i < n; i++) {
        uint32_t w = code[i];
        /* ldur w0, [x1, #imm9]: 0xb8400020 */
        if ((w & 0xffe00fffu) == 0xb8400020u) {
            unsigned imm9 = (w >> 12) & 0x1ffu;
            if (imm9 >= 7u && imm9 < 0x180u) return imm9;
        }
    }
    return 0;
}

#endif /* LIQUIDDOCK_FOLDER_SWIPE_DECODE_H */
