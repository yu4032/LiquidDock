/* Keep cached FolderLayoutStrategy padding fields (newPaddingHorizontal /
 * newPaddingVertical) synchronized with the active GridConfig cellWidth /
 * cellHeight from home_margins.h.
 *
 * Root cause:
 *   FolderHelper._initLayoutStrategyCache() caches global FolderLayoutStrategy
 *   singletons (including FolderLayout1x1) and computes:
 *     newPaddingVertical   = (cellHeight * spanY - folderHeight - titleHeight) / 2
 *     newPaddingHorizontal = (cellWidth  * spanX - folderWidth) / 2
 *   When entering Workstation AllApps (scope 2) with custom grid offsets,
 *   home_margins.h updates GridConfig.cellWidth/cellHeight in place, but the
 *   cached FolderLayout1x1 singleton still holds Workspace (scope 1) padding
 *   until a screen rotation forces _initLayoutStrategyCache() to re-run.
 *
 * Fix (100% GC-safe, zero cached Dart object pointers, dynamic field decode):
 *   1. Decode field offsets semantically from newPaddingHorizontal,
 *      newPaddingVertical, and FolderLayoutStrategy.calItemSize.
 *   2. On FolderLayoutStrategy.calItemSize exit, record {cid, spanX, spanY,
 *      titleHeight} keyed by immutable Dart class ID (cid).
 *   3. On FolderIconGetxController.putIfAbsent exit (called immediately before
 *      FolderIconWidget._buildPreviewContainer reads strategy padding), sync
 *      the live strategy object's padding fields to (g_hm_active_cw, g_hm_active_ch).
 */
#ifndef LD_FOLDER_LAYOUT_SYNC_H
#define LD_FOLDER_LAYOUT_SYNC_H

#include <math.h>
#include <stdint.h>
#include <string.h>
#include "bootlog.h"
#include "executable_range.h"
#include "folder_preview_inset.h"
#include "folder_preview_rebuild.h"
#include "home_margins.h"
#include "workstation.h"

#define LD_FLS_MAX_CIDS 16

struct ld_fls_cid_entry {
    uint32_t cid;
    int span_x;
    int span_y;
    double title_h;
    int valid;
};

static struct ld_fls_cid_entry g_fls_cids[LD_FLS_MAX_CIDS] __attribute__((used));
static unsigned g_fls_strat_off __attribute__((used));
static unsigned g_fls_fw_off __attribute__((used));
static unsigned g_fls_fh_off __attribute__((used));
static unsigned g_fls_pv_off __attribute__((used));
static unsigned g_fls_ph_off __attribute__((used));
static unsigned g_fls_list_off __attribute__((used));
static unsigned g_fls_def_off __attribute__((used));
static unsigned g_fls_piw_off __attribute__((used));
static unsigned g_fls_pih_off __attribute__((used));
static volatile int g_fls_ready __attribute__((used));

static void *g_orig_fls_cal_item_size __attribute__((used));
static void *g_orig_fls_put_if_absent __attribute__((used));

/* Decode FolderIconGetxController.newPaddingHorizontal / newPaddingVertical:
 *   movz x17, #strat_off ; ldr w0, [x1, x17]   (or ldur w0, [x1, #strat_off])
 *   add  x0, x0, x28, lsl #32
 *   ...
 *   ldur d0, [x0, #pad_off]
 *   ret
 */
static int ld_fls_decode_padding_getter(uintptr_t fn, size_t size,
                                        unsigned *out_strat_off,
                                        unsigned *out_pad_off)
{
    if (!fn || !out_strat_off || !out_pad_off) return 0;
    if (size < 20u || size > 256u) size = 64u;
    if (!executable_range(fn, size)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = size / 4u;
    if (n > 20u) n = 20u;
    unsigned strat_off = 0, pad_off = 0;
    for (size_t i = 0; i < n; i++) {
        uint32_t ins = w[i];
        if (!strat_off) {
            if ((ins & 0xffe0001fu) == 0xd2800011u) {
                /* movz x17, #imm16 */
                strat_off = (ins >> 5) & 0xffffu;
            } else if ((ins & 0xffe00fffu) == 0xb8400020u) {
                /* ldur w0, [x1, #imm9] */
                unsigned imm9 = (ins >> 12) & 0x1ffu;
                if (imm9 < 256u) strat_off = imm9;
            }
        }
        if (strat_off && !pad_off && (ins & 0xffe00fffu) == 0xfc400000u) {
            /* ldur d0, [x0, #imm9] */
            unsigned imm9 = (ins >> 12) & 0x1ffu;
            if (imm9 < 256u) pad_off = imm9;
        }
        if (ins == 0xd65f03c0u) break; /* ret */
    }
    if (strat_off < 7u || strat_off > 4096u || pad_off < 7u || pad_off > 255u)
        return 0;
    *out_strat_off = strat_off;
    *out_pad_off = pad_off;
    return 1;
}

/* Decode FolderLayoutStrategy.calItemSize to find fh_off and fw_off and
 * cross-check against pv_off and ph_off:
 *   ldur d*, [xN, #fh_off] ; fsub ... ; ... ; stur d*, [xM, #pv_off]
 *   ...
 *   ldur d*, [xN, #fw_off] ; fsub ... ; ... ; stur d*, [xM, #ph_off]
 */
static int ld_fls_decode_cal_item_size(uintptr_t fn, size_t size,
                                       unsigned pv_off, unsigned ph_off,
                                       unsigned *out_fw_off, unsigned *out_fh_off)
{
    if (!fn || !out_fw_off || !out_fh_off) return 0;
    if (size < 64u || size > 4096u) size = 1024u;
    if (!executable_range(fn, size)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = size / 4u;
    unsigned fh_off = 0, fw_off = 0;
    int saw_pv = 0, saw_ph = 0;
    unsigned last_ldur_before_fsub = 0;
    for (size_t i = 0; i < n; i++) {
        uint32_t ins = w[i];
        /* ldur d*, [xRn, #imm9] with Rn != 29 and positive imm9 */
        if ((ins & 0xffe00c00u) == 0xfc400000u) {
            unsigned rn = (ins >> 5) & 0x1fu;
            unsigned imm9 = (ins >> 12) & 0x1ffu;
            if (rn != 29u && imm9 >= 7u && imm9 < 256u) {
                /* Check if followed within 4 instructions by fsub d*, d*, d* */
                for (size_t j = 1; j <= 4u && i + j < n; j++) {
                    if ((w[i + j] & 0xffe0fc00u) == 0x1e603800u) {
                        last_ldur_before_fsub = imm9;
                        break;
                    }
                }
            }
        }
        /* stur d*, [xRn, #imm9] with Rn != 29 */
        if ((ins & 0xffe00c00u) == 0xfc000000u) {
            unsigned rn = (ins >> 5) & 0x1fu;
            unsigned imm9 = (ins >> 12) & 0x1ffu;
            if (rn != 29u && imm9 < 256u) {
                if (imm9 == pv_off && last_ldur_before_fsub) {
                    fh_off = last_ldur_before_fsub;
                    saw_pv = 1;
                    last_ldur_before_fsub = 0;
                } else if (imm9 == ph_off && last_ldur_before_fsub) {
                    fw_off = last_ldur_before_fsub;
                    saw_ph = 1;
                    last_ldur_before_fsub = 0;
                }
            }
        }
    }
    if (!saw_pv || !saw_ph || !fw_off || !fh_off) return 0;
    *out_fw_off = fw_off;
    *out_fh_off = fh_off;
    return 1;
}

/* Decode FolderLayoutStrategy.getPreviewItemInfo to locate previewItemInfos
 * (_GrowableList field) and defaultPreviewItemInfo field on FolderLayoutStrategy:
 *   ldur w2, [x0, #list_off] ; add x2, x2, x28, lsl #32 ; ldur w3, [x2, #11]
 *   ...
 *   ldur w0, [x3, #def_off]  ; add x0, x0, x28, lsl #32
 */
static int ld_fls_decode_preview_fields(uintptr_t fn, size_t size,
                                        unsigned *out_list_off,
                                        unsigned *out_def_off)
{
    if (!fn || !out_list_off || !out_def_off) return 0;
    if (size < 64u || size > 4096u) size = 256u;
    if (!executable_range(fn, size)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = size / 4u;
    unsigned list_off = 0, def_off = 0;
    for (size_t i = 0; i + 1u < n; i++) {
        uint32_t ins = w[i];
        uint32_t next = w[i + 1u];
        /* ldur wRt, [xRn, #imm9] with Rn != 29, followed by add xRt, xRt, x28, lsl #32 */
        if ((ins & 0xffe00c00u) == 0xb8400000u && (next & 0xfffffc00u) == 0x8b1c8000u) {
            unsigned rn = (ins >> 5) & 0x1fu;
            unsigned imm9 = (ins >> 12) & 0x1ffu;
            if (rn == 29u || imm9 < 40u || imm9 >= 256u) continue;
            if (!list_off && i + 2u < n && (w[i + 2u] & 0xffe00c00u) == 0xb8400000u) {
                unsigned len_imm = (w[i + 2u] >> 12) & 0x1ffu;
                if (len_imm == 11u) {
                    list_off = imm9;
                    continue;
                }
            }
            if (list_off && !def_off && imm9 != list_off) {
                def_off = imm9;
                break;
            }
        }
    }
    if (!list_off || !def_off) return 0;
    *out_list_off = list_off;
    *out_def_off = def_off;
    return 1;
}

static int ld_fls_shift_preview_item(uintptr_t item, uint32_t null_low,
                                     double dph, double dpv)
{
    if (!(item & 1u) || item < 0x100000u) return 0;
    if (null_low && (uint32_t)item == null_low) return 0;
    if (ld_ws_is_const_ro(item)) return 0;
    double w = 0.0, h = 0.0, x = 0.0, y = 0.0;
    if (!ld_read_heap(item + 7u, &w, sizeof w) ||
        !ld_read_heap(item + 15u, &h, sizeof h) ||
        !ld_read_heap(item + 23u, &x, sizeof x) ||
        !ld_read_heap(item + 31u, &y, sizeof y))
        return 0;
    if (!isfinite(w) || !isfinite(h) || !isfinite(x) || !isfinite(y)) return 0;
    if (w < 2.0 || w > 500.0 || h < 2.0 || h > 500.0) return 0;
    double nx = x + dph;
    double ny = y + dpv;
    if (!isfinite(nx) || !isfinite(ny)) return 0;
    memcpy((void *)(item + 23u), &nx, sizeof nx);
    memcpy((void *)(item + 31u), &ny, sizeof ny);
    return 1;
}

static unsigned ld_fls_shift_preview_items(uintptr_t strat, uintptr_t x28,
                                           uint32_t null_low,
                                           double dph, double dpv)
{
    unsigned shifted = 0;
    if (g_fls_def_off) {
        uint32_t dw = 0;
        if (ld_read_heap(strat + g_fls_def_off, &dw, sizeof dw) && (dw & 1u) && dw >= 0x100000u) {
            shifted += (unsigned)ld_fls_shift_preview_item(
                (uintptr_t)dw + (x28 << 32), null_low, dph, dpv);
        }
    }
    if (g_fls_list_off) {
        uint32_t lw = 0;
        if (ld_read_heap(strat + g_fls_list_off, &lw, sizeof lw) && (lw & 1u) && lw >= 0x100000u) {
            uintptr_t list = (uintptr_t)lw + (x28 << 32);
            uint32_t lhdr = 0, len_smi = 0, aw = 0;
            if ((!null_low || (uint32_t)list != null_low) &&
                ld_read_heap(list - 1u, &lhdr, sizeof lhdr) &&
                ((lhdr >> 12) & 0xfffffu) == LD_CID_GROWABLE_LIST &&
                ld_read_heap(list + 0xbu, &len_smi, sizeof len_smi) &&
                !(len_smi & 1u) &&
                ld_read_heap(list + 0xfu, &aw, sizeof aw) &&
                (aw & 1u) && aw >= 0x100000u) {
                unsigned len = len_smi >> 1;
                if (len > 64u) len = 64u;
                uintptr_t arr = (uintptr_t)aw + (x28 << 32);
                for (unsigned i = 0; i < len; i++) {
                    uint32_t ew = 0;
                    if (!ld_read_heap(arr + 0xfu + (size_t)i * 4u, &ew, sizeof ew)) break;
                    if (!(ew & 1u) || ew < 0x100000u) continue;
                    shifted += (unsigned)ld_fls_shift_preview_item(
                        (uintptr_t)ew + (x28 << 32), null_low, dph, dpv);
                }
            }
        }
    }
    return shifted;
}

/* Synchronize big-folder previewItemInfos in place (5x2 ten-icon inset +
 * per-type big folder icon size scaling for 2x2 / 1x2 / 2x1 / 4x2) so
 * preview rendering, folder open/close animations, and app launch/return
 * animations all target the exact same adjusted icon rectangles. */
#define LD_FLS_TEN_ICON_COUNT 13u
#define LD_FLS_MAX_PREVIEW_ITEMS 32u
#define LD_FLS_PREVIEW_SLOTS 16u

struct ld_fls_preview_slot {
    int valid;
    uint32_t cid;
    uint32_t big_mask;
    int span_x, span_y;
    unsigned len;
    double fw, fh, pad0, big_w;
    double applied_inset;
    int applied_pct;
    int written_valid;
    struct ld_folder_preview_rect orig[LD_FLS_MAX_PREVIEW_ITEMS];
    struct ld_folder_preview_rect written[LD_FLS_MAX_PREVIEW_ITEMS];
};

static struct ld_fls_preview_slot g_fls_preview_slots[LD_FLS_PREVIEW_SLOTS];

static int ld_fls_folder_icon_pct_for_span(int span_x, int span_y, unsigned len)
{
    if (!__atomic_load_n(&g_home_options.icon_size_enabled, __ATOMIC_ACQUIRE)) return 100;
    int pct = 100;
    if (span_x == 2 && span_y == 2) {
        pct = (len > 9u)
            ? __atomic_load_n(&g_home_options.folder_icon_size_2x2_9, __ATOMIC_ACQUIRE)
            : __atomic_load_n(&g_home_options.folder_icon_size_2x2, __ATOMIC_ACQUIRE);
    } else if (span_x == 1 && span_y == 2) {
        pct = __atomic_load_n(&g_home_options.folder_icon_size_1x2, __ATOMIC_ACQUIRE);
    } else if (span_x == 2 && span_y == 1) {
        pct = __atomic_load_n(&g_home_options.folder_icon_size_2x1, __ATOMIC_ACQUIRE);
    } else if (span_x >= 4 && span_y == 2) {
        pct = (len > 16u)
            ? __atomic_load_n(&g_home_options.folder_icon_size_4x2_6x3, __ATOMIC_ACQUIRE)
            : __atomic_load_n(&g_home_options.folder_icon_size_4x2, __ATOMIC_ACQUIRE);
    }
    return (pct >= 70 && pct <= 130) ? pct : 100;
}

static uint32_t ld_fls_compute_big_mask(const struct ld_folder_preview_rect *cur, unsigned len)
{
    if (!cur || len == 0 || cur[0].width < 10.0) return 0u;
    double thresh = cur[0].width * 0.7;
    uint32_t mask = 0u;
    for (unsigned i = 0; i < len && i < 32u; i++) {
        if (cur[i].width >= thresh) mask |= (1u << i);
    }
    return mask;
}

static int ld_fls_cid_has_modified_slot(uint32_t cid)
{
    for (unsigned i = 0; i < LD_FLS_PREVIEW_SLOTS; i++) {
        if (g_fls_preview_slots[i].valid && g_fls_preview_slots[i].cid == cid &&
            (g_fls_preview_slots[i].applied_pct != 100 ||
             g_fls_preview_slots[i].applied_inset != 0.0))
            return 1;
    }
    return 0;
}

static struct ld_fls_preview_slot *ld_fls_get_preview_slot(uint32_t cid, uint32_t big_mask)
{
    struct ld_fls_preview_slot *free_slot = NULL;
    for (unsigned i = 0; i < LD_FLS_PREVIEW_SLOTS; i++) {
        if (g_fls_preview_slots[i].valid &&
            g_fls_preview_slots[i].cid == cid &&
            g_fls_preview_slots[i].big_mask == big_mask)
            return &g_fls_preview_slots[i];
        if (!g_fls_preview_slots[i].valid && !free_slot)
            free_slot = &g_fls_preview_slots[i];
    }
    return free_slot ? free_slot : &g_fls_preview_slots[0];
}

static void ld_fls_sync_ten_icon_inset(uintptr_t strat, uintptr_t x28, uint32_t null_low,
                                       uint32_t cid, int span_x, int span_y,
                                       double fw, double fh, double ph, double pv,
                                       int from_cal_item_size)
{
    if (!g_fls_list_off || (span_x == 1 && span_y == 1)) return;

    int is_ten_icon_shape = (span_x == 4 && span_y == 2 && fw > fh * 1.5);
    double inset = is_ten_icon_shape
        ? (double)__atomic_load_n(&g_home_options.folder_preview_inset, __ATOMIC_ACQUIRE)
        : 0.0;

    uint32_t lw = 0;
    if (!ld_read_heap(strat + g_fls_list_off, &lw, sizeof lw) || !(lw & 1u) || lw < 0x100000u) {
        return;
    }
    uintptr_t list = (uintptr_t)lw + (x28 << 32);
    uint32_t lhdr = 0, len_smi = 0, aw = 0;
    if ((null_low && (uint32_t)list == null_low) ||
        !ld_read_heap(list - 1u, &lhdr, sizeof lhdr) ||
        ((lhdr >> 12) & 0xfffffu) != LD_CID_GROWABLE_LIST ||
        !ld_read_heap(list + 0xbu, &len_smi, sizeof len_smi) ||
        (len_smi & 1u) ||
        !ld_read_heap(list + 0xfu, &aw, sizeof aw) ||
        !(aw & 1u) || aw < 0x100000u) {
        return;
    }
    unsigned len = len_smi >> 1;
    if (len == 0 || len > LD_FLS_MAX_PREVIEW_ITEMS) return;
    int pct = ld_fls_folder_icon_pct_for_span(span_x, span_y, len);
    int is_ten_icon = is_ten_icon_shape && (len == LD_FLS_TEN_ICON_COUNT);
    if (!is_ten_icon) inset = 0.0;

    if (pct == 100 && inset == 0.0 && !ld_fls_cid_has_modified_slot(cid)) {
        return;
    }

    uintptr_t arr = (uintptr_t)aw + (x28 << 32);
    uintptr_t items[LD_FLS_MAX_PREVIEW_ITEMS];
    struct ld_folder_preview_rect cur[LD_FLS_MAX_PREVIEW_ITEMS];
    for (unsigned i = 0; i < len; i++) {
        uint32_t ew = 0;
        if (!ld_read_heap(arr + 0xfu + (size_t)i * 4u, &ew, sizeof ew) ||
            !(ew & 1u) || ew < 0x100000u)
            return;
        uintptr_t item = (uintptr_t)ew + (x28 << 32);
        if ((null_low && (uint32_t)item == null_low) || ld_ws_is_const_ro(item)) return;
        double w = 0.0, h = 0.0, x = 0.0, y = 0.0;
        if (!ld_read_heap(item + 7u, &w, sizeof w) ||
            !ld_read_heap(item + 15u, &h, sizeof h) ||
            !ld_read_heap(item + 23u, &x, sizeof x) ||
            !ld_read_heap(item + 31u, &y, sizeof y) ||
            !isfinite(w) || !isfinite(h) || !isfinite(x) || !isfinite(y) ||
            w < 2.0 || w > 500.0 || h < 2.0 || h > 500.0)
            return;
        items[i] = item;
        cur[i] = (struct ld_folder_preview_rect){x - ph, y - pv, w, h};
    }

    /* Strategies such as FolderLayout2x2Grid4/Grid9 reuse one class (cid) and
     * identical previewItemInfos length across both "4-large" (items <= largeIconNum+1,
     * where the last large slot is full-sized) and "3-large + 2x2 mini" modes. Key
     * the baseline cache on (cid, big_mask) so neither mode poisons the other. */
    uint32_t big_mask = ld_fls_compute_big_mask(cur, len);
    struct ld_fls_preview_slot *slot = ld_fls_get_preview_slot(cid, big_mask);
    if (pct == 100 && inset == 0.0 &&
        (!slot->valid || (slot->applied_pct == 100 && slot->applied_inset == 0.0))) {
        return;
    }

    int same_shape = slot->valid && slot->cid == cid && slot->big_mask == big_mask &&
                     slot->len == len &&
                     fabs(fw - slot->fw) <= 0.5 && fabs(fh - slot->fh) <= 0.5;
    int cur_is_our_written = 0;
    if (slot->valid && slot->written_valid && slot->len == len) {
        if (fabs(cur[0].width - slot->written[0].width) < 0.25 &&
            fabs(cur[0].height - slot->written[0].height) < 0.25 &&
            fabs(cur[len - 1].width - slot->written[len - 1].width) < 0.25 &&
            fabs(cur[len - 1].height - slot->written[len - 1].height) < 0.25) {
            cur_is_our_written = 1;
        }
    }
    if (!same_shape) {
        if (cur_is_our_written) {
            /* Margins or folder size changed, but previewItemInfos still holds
             * our previously scaled/inset rectangles (calItemSize has not
             * recomputed native rects yet). Never poison slot->orig[] with our
             * own scaled output, which would compound shrinking on every edit. */
            slot->fw = fw;
            slot->fh = fh;
        } else {
            slot->written_valid = 0;
            double pad0 = fmin(cur[0].x, cur[0].y);
            double big_w = cur[0].width;
            if (big_w < 10.0) return;
            for (unsigned i = 0; i < len; i++) slot->orig[i] = cur[i];
            slot->cid = cid;
            slot->big_mask = big_mask;
            slot->span_x = span_x;
            slot->span_y = span_y;
            slot->len = len;
            slot->fw = fw;
            slot->fh = fh;
            slot->pad0 = pad0;
            slot->big_w = big_w;
            slot->applied_inset = 0.0;
            slot->applied_pct = 100;
            slot->valid = 1;
        }
    }
    /* When same_shape holds, slot->orig[] is the immutable native geometry for
     * (cid, big_mask, len, fw, fh). Never overwrite slot->orig[] with cur[] here:
     * on folder drag, calItemSize can recompute bottom-right mini-icons from our
     * already-scaled previewIconWidth, which would poison orig[] and shrink
     * mini-icons cumulatively on every drag. */

    struct ld_folder_preview_rect adj[LD_FLS_MAX_PREVIEW_ITEMS];
    ld_fls_adjust_preview_rects(slot->orig,len,fw,fh,slot->pad0,slot->big_w,
                               is_ten_icon,inset,pct,adj);

    if (!from_cal_item_size && fabs(inset - slot->applied_inset) < 0.01 &&
        pct == slot->applied_pct) {
        int all_match = 1;
        for (unsigned i = 0; i < len; i++) {
            if (fabs(cur[i].x - adj[i].x) >= 0.05 ||
                fabs(cur[i].y - adj[i].y) >= 0.05 ||
                fabs(cur[i].width - adj[i].width) >= 0.05 ||
                fabs(cur[i].height - adj[i].height) >= 0.05) {
                all_match = 0;
                break;
            }
        }
        if (all_match) return;
    }

    for (unsigned i = 0; i < len; i++) {
        if (ld_dart_is_ro_addr(items[i])) continue;
        double nx = adj[i].x + ph;
        double ny = adj[i].y + pv;
        memcpy((void *)(items[i] + 7u), &adj[i].width, sizeof adj[i].width);
        memcpy((void *)(items[i] + 15u), &adj[i].height, sizeof adj[i].height);
        memcpy((void *)(items[i] + 23u), &nx, sizeof nx);
        memcpy((void *)(items[i] + 31u), &ny, sizeof ny);
        /* Store strategy-local (x, y) without ph/pv so subsequent padding syncs
         * do not invalidate the idempotency check and compound scale/inset. */
        slot->written[i] = (struct ld_folder_preview_rect){adj[i].x, adj[i].y, adj[i].width, adj[i].height};
    }
    if (g_fls_piw_off && g_fls_pih_off && !ld_ws_is_const_ro(strat)) {
        memcpy((void *)(strat + g_fls_piw_off), &adj[0].width, sizeof adj[0].width);
        memcpy((void *)(strat + g_fls_pih_off), &adj[0].height, sizeof adj[0].height);
    }
    slot->written_valid = 1;
    slot->applied_inset = inset;
    slot->applied_pct = pct;
}

/* Caller attests 1383 resetPositions, its owner/caller frame and offsets.
 * Read an entire real current preview list; do not retain heap pointers. */
static unsigned ld_fls_reset_read(uintptr_t strat,uintptr_t x28,uint32_t null_low,
        double ph,double pv,uintptr_t *items,struct ld_folder_preview_rect *cur)
{
    uint32_t lw=0,hdr=0,ls=0,aw=0,cap=0;
    uintptr_t base=x28<<32;
    if(!ld_read_heap(strat+g_fls_list_off,&lw,4)||!(lw&1u)||lw==null_low)return 0;
    uintptr_t list=base+lw;
    if(!ld_read_heap(list-1,&hdr,4)||((hdr>>12)&0xfffff)!=0x5cu||
       !ld_read_heap(list+0xb,&ls,4)||(ls&1u)||!ls||ls/2>LD_FLS_MAX_PREVIEW_ITEMS||
       !ld_read_heap(list+0xf,&aw,4)||!(aw&1u)||aw==null_low)return 0;
    uintptr_t arr=base+aw;
    if(!ld_read_heap(arr-1,&hdr,4)||((hdr>>12)&0xfffff)!=0x5au||
       !ld_read_heap(arr+0xb,&cap,4)||(cap&1u)||cap<ls)return 0;
    for(unsigned i=0;i<ls/2;i++){
        uint32_t ew=0;double raw[4];
        if(!ld_read_heap(arr+0xf+4*i,&ew,4)||!(ew&1u)||ew==null_low)return 0;
        uintptr_t item=base+ew;
        if(ld_ws_is_const_ro(item)||!ld_read_heap(item-1,&hdr,4)||((hdr>>12)&0xfffff)!=0xa99u||
           !ld_read_heap(item+7,raw,sizeof raw)||!isfinite(raw[0])||!isfinite(raw[1])||
           !isfinite(raw[2])||!isfinite(raw[3])||raw[0]<2||raw[1]<2||raw[0]>500||raw[1]>500)return 0;
        items[i]=item;cur[i]=(struct ld_folder_preview_rect){raw[2]-ph,raw[3]-pv,raw[0],raw[1]};
    }
    return ls/2;
}
static int ld_fls_reset_geometry(uintptr_t strat,double *fw,double *fh,double *ph,double *pv)
{
    return !ld_ws_is_const_ro(strat)&&ld_read_heap(strat+g_fls_fw_off,fw,8)&&
        ld_read_heap(strat+g_fls_fh_off,fh,8)&&ld_read_heap(strat+g_fls_ph_off,ph,8)&&
        ld_read_heap(strat+g_fls_pv_off,pv,8)&&isfinite(*fw)&&isfinite(*fh)&&
        isfinite(*ph)&&isfinite(*pv)&&*fw>=10&&*fw<=1500&&*fh>=10&&*fh<=1500;
}
/* resetPositions rebuilds slot pitches from previewIconWidth/Height. Restore
 * those two scalars only when the entire current list matches our cached
 * decorated geometry (or already matches the original). A partial match
 * is insufficient, especially when a CID is shared by mini/full modes. */
static int ld_fls_reset_restore_native(uintptr_t strat,uintptr_t x28,uint32_t null_low,uint32_t cid)
{
    double fw,fh,ph,pv,w,h;
    if(!g_fls_piw_off||!g_fls_pih_off||!ld_fls_reset_geometry(strat,&fw,&fh,&ph,&pv)||
       !ld_read_heap(strat+g_fls_piw_off,&w,8)||!ld_read_heap(strat+g_fls_pih_off,&h,8))return 0;
    uintptr_t items[LD_FLS_MAX_PREVIEW_ITEMS];struct ld_folder_preview_rect cur[LD_FLS_MAX_PREVIEW_ITEMS];
    unsigned len=ld_fls_reset_read(strat,x28,null_low,ph,pv,items,cur);
    if(!len)return 0;
    int modified=0;
    for(unsigned i=0;i<LD_FLS_PREVIEW_SLOTS;i++){
        struct ld_fls_preview_slot *s=&g_fls_preview_slots[i];
        if(!s->valid||s->cid!=cid)continue;
        modified|=s->applied_pct!=100||s->applied_inset!=0;
        if(s->len!=len||fabs(s->fw-fw)>.5||fabs(s->fh-fh)>.5)continue;
        if(s->written_valid&&fabs(w-s->written[0].width)<.05&&fabs(h-s->written[0].height)<.05&&
           ld_fls_preview_rects_match(cur,s->written,len)){
            memcpy((void*)(strat+g_fls_piw_off),&s->orig[0].width,8);
            memcpy((void*)(strat+g_fls_pih_off),&s->orig[0].height,8);return 1;
        }
        if(fabs(w-s->orig[0].width)<.05&&fabs(h-s->orig[0].height)<.05&&
           ld_fls_preview_rects_match(cur,s->orig,len))return 1;
    }
    /* No decorated cache for this class: let the freshly generated native
     * list provide the original geometry, not a synthetic baseline. */
    return !modified;
}
/* Temporary target strategies are created solely for the threshold animation
 * ratio; never publish their geometry into the live strategy cache. */
static int ld_fls_reset_apply_target(uintptr_t strat,uintptr_t x28,uint32_t null_low,int sx,int sy)
{
    double fw,fh,ph,pv;
    if(!g_fls_piw_off||!g_fls_pih_off||!ld_fls_reset_geometry(strat,&fw,&fh,&ph,&pv))return 0;
    uintptr_t items[LD_FLS_MAX_PREVIEW_ITEMS];struct ld_folder_preview_rect cur[LD_FLS_MAX_PREVIEW_ITEMS],adj[LD_FLS_MAX_PREVIEW_ITEMS];
    unsigned len=ld_fls_reset_read(strat,x28,null_low,ph,pv,items,cur);
    if(!len)return 0;
    int pct=ld_fls_folder_icon_pct_for_span(sx,sy,len);
    int ten=sx==4&&sy==2&&fw>fh*1.5&&len==LD_FLS_TEN_ICON_COUNT;
    double inset=ten?(double)__atomic_load_n(&g_home_options.folder_preview_inset,__ATOMIC_ACQUIRE):0;
    if(pct==100&&inset==0)return 0;
    ld_fls_adjust_preview_rects(cur,len,fw,fh,fmin(cur[0].x,cur[0].y),cur[0].width,ten,inset,pct,adj);
    for(unsigned i=0;i<len;i++){
        double x=adj[i].x+ph,y=adj[i].y+pv;
        memcpy((void*)(items[i]+7),&adj[i].width,8);memcpy((void*)(items[i]+15),&adj[i].height,8);
        memcpy((void*)(items[i]+23),&x,8);memcpy((void*)(items[i]+31),&y,8);
    }
    memcpy((void*)(strat+g_fls_piw_off),&adj[0].width,8);memcpy((void*)(strat+g_fls_pih_off),&adj[0].height,8);
    return 1;
}

static struct ld_fls_cid_entry *ld_fls_find_cid(uint32_t cid)
{
    for (int i = 0; i < LD_FLS_MAX_CIDS; i++) {
        if (g_fls_cids[i].valid && g_fls_cids[i].cid == cid)
            return &g_fls_cids[i];
    }
    return NULL;
}

static void ld_fls_record_cid(uint32_t cid, int span_x, int span_y, double title_h)
{
    struct ld_fls_cid_entry *slot = ld_fls_find_cid(cid);
    if (!slot) {
        for (int i = 0; i < LD_FLS_MAX_CIDS; i++) {
            if (!g_fls_cids[i].valid) {
                slot = &g_fls_cids[i];
                break;
            }
        }
    }
    if (!slot) return;
    slot->cid = cid;
    slot->span_x = span_x;
    slot->span_y = span_y;
    slot->title_h = title_h;
    slot->valid = 1;
}

__attribute__((used)) static void ld_fls_post_cal_item_size(struct ld_ws_ctx *c)
{
    if (!__atomic_load_n(&g_fls_ready, __ATOMIC_RELAXED) || !c) return;
    double cw = g_hm_active_cw;
    double ch = g_hm_active_ch;
    if (!isfinite(cw) || !isfinite(ch) || cw <= 10.0 || ch <= 10.0) return;

    uintptr_t strat = (uintptr_t)c->x[1];
    if (!(strat & 1u) || strat < 0x100000u || strat == (uintptr_t)c->x[22]) return;
    uint32_t hdr = 0;
    if (!ld_read_heap(strat - 1u, &hdr, sizeof hdr)) return;
    uint32_t cid = (hdr >> 12) & 0xfffffu;
    if (cid < 0x20u) return;

    double fw = 0.0, fh = 0.0, pv = 0.0, ph = 0.0;
    if (!ld_read_heap(strat + g_fls_fw_off, &fw, sizeof fw) ||
        !ld_read_heap(strat + g_fls_fh_off, &fh, sizeof fh) ||
        !ld_read_heap(strat + g_fls_pv_off, &pv, sizeof pv) ||
        !ld_read_heap(strat + g_fls_ph_off, &ph, sizeof ph))
        return;
    if (!isfinite(fw) || !isfinite(fh) || !isfinite(pv) || !isfinite(ph)) return;
    if (fw < 10.0 || fw > 1500.0 || fh < 10.0 || fh > 1500.0) return;

    double span_x_f = (2.0 * ph + fw) / cw;
    int span_x = (int)llround(span_x_f);
    if (span_x < 1 || span_x > 6 || fabs(span_x_f - (double)span_x) > 0.18) return;

    double span_y_f = (2.0 * pv + fh) / ch;
    int span_y = (int)ceil(span_y_f - 0.02);
    if (span_y < 1 || span_y > 6) return;

    double title_h = ch * (double)span_y - fh - 2.0 * pv;
    if (!isfinite(title_h) || title_h < -1.0 || title_h > ch * 0.85) return;

    uint64_t null_obj = 0;
    if (c->x[27]) ld_read_heap((uintptr_t)c->x[27] + 64u, &null_obj, sizeof null_obj);
    uint32_t hot_w = 0;
    int in_hotseat = (span_x == 1 && span_y == 1) &&
                     ld_read_heap(strat + g_ld_off.fls_in_hotseat, &hot_w, sizeof hot_w) &&
                     hot_w == (uint32_t)(null_obj + 0x20u);
    if (in_hotseat) return;
    ld_fls_record_cid(cid, span_x, span_y, title_h);
    if (span_x > 1 || span_y > 1) {
        ld_gse_record_large_folder_dim(span_x, span_y, 0, (float)fw);
        ld_gse_record_large_folder_dim(span_x, span_y, 1, (float)fh);
    }
    if (span_x == 1 && span_y == 1 && !ld_ws_is_const_ro(strat)) {
        double ws_ratio = ld_ws_icon_ratio(NULL);
        if (ws_ratio != 1.0) {
            double nfw = fw * ws_ratio;
            double nfh = fh * ws_ratio;
            if (isfinite(nfw) && isfinite(nfh) && nfw >= 10.0 && nfw <= 400.0 && nfh >= 10.0 && nfh <= 400.0) {
                double nph = ph - 0.5 * (nfw - fw);
                double npv = pv - 0.5 * (nfh - fh);
                if (isfinite(nph) && isfinite(npv)) {
                    memcpy((void *)(strat + g_fls_fw_off), &nfw, sizeof nfw);
                    memcpy((void *)(strat + g_fls_fh_off), &nfh, sizeof nfh);
                    memcpy((void *)(strat + g_fls_ph_off), &nph, sizeof nph);
                    memcpy((void *)(strat + g_fls_pv_off), &npv, sizeof npv);
                    fw = nfw;
                    fh = nfh;
                    ph = nph;
                    pv = npv;
                }
            }
            double pw = 0.0, ph_box = 0.0;
            if (ld_read_heap(strat + g_ld_off.fls_preview_w, &pw, sizeof pw) &&
                ld_read_heap(strat + g_ld_off.fls_preview_h, &ph_box, sizeof ph_box) &&
                isfinite(pw) && isfinite(ph_box) &&
                pw >= 10.0 && pw <= 400.0 && ph_box >= 10.0 && ph_box <= 400.0) {
                double npw = pw * ws_ratio;
                double nph_box = ph_box * ws_ratio;
                memcpy((void *)(strat + g_ld_off.fls_preview_w), &npw, sizeof npw);
                memcpy((void *)(strat + g_ld_off.fls_preview_h), &nph_box, sizeof nph_box);
            }
        }
    }
    ld_fls_sync_ten_icon_inset(strat, c->x[28], (uint32_t)null_obj,
                               cid, span_x, span_y, fw, fh, ph, pv, 1);
}

__attribute__((used)) static void ld_fls_post_put_if_absent(struct ld_ws_ctx *c)
{
    if (!__atomic_load_n(&g_fls_ready, __ATOMIC_RELAXED) || !c) return;
    double cw = g_hm_active_cw;
    double ch = g_hm_active_ch;
    if (!isfinite(cw) || !isfinite(ch) || cw <= 10.0 || ch <= 10.0) return;

    uintptr_t ctrl = (uintptr_t)c->ret_x0;
    if (!(ctrl & 1u) || ctrl < 0x100000u) return;

    uint32_t sw = 0;
    if (!ld_read_heap(ctrl + g_fls_strat_off, &sw, sizeof sw)) return;
    if (!(sw & 1u) || sw < 0x100000u) return;

    uintptr_t strat = (uintptr_t)sw + (c->x[28] << 32);
    /* Compare against Dart null object stored in pool [x27 + 64] */
    uint64_t null_obj = 0;
    if (c->x[27] && ld_read_heap((uintptr_t)c->x[27] + 64u, &null_obj, sizeof null_obj)) {
        if ((uint32_t)strat == (uint32_t)null_obj) return;
    }

    uint32_t hdr = 0;
    if (!ld_read_heap(strat - 1u, &hdr, sizeof hdr)) return;
    uint32_t cid = (hdr >> 12) & 0xfffffu;
    double fw = 0.0, fh = 0.0, cur_pv = 0.0, cur_ph = 0.0;
    if (!ld_read_heap(strat + g_fls_fw_off, &fw, sizeof fw) ||
        !ld_read_heap(strat + g_fls_fh_off, &fh, sizeof fh) ||
        !ld_read_heap(strat + g_fls_pv_off, &cur_pv, sizeof cur_pv) ||
        !ld_read_heap(strat + g_fls_ph_off, &cur_ph, sizeof cur_ph))
        return;
    if (!isfinite(fw) || !isfinite(fh) || fw < 10.0 || fh < 10.0) return;

    struct ld_fls_cid_entry *e = ld_fls_find_cid(cid);
    if (!e) {
        /* calItemSize may have run on cold boot before g_hm_active_cw was populated;
         * derive (span_x, span_y, title_h) directly from the live strategy here. */
        double sx_f = (2.0 * cur_ph + fw) / cw;
        int sx = (int)llround(sx_f);
        double sy_f = (2.0 * cur_pv + fh) / ch;
        int sy = (int)ceil(sy_f - 0.02);
        double th = ch * (double)sy - fh - 2.0 * cur_pv;
        if (sx >= 1 && sx <= 6 && fabs(sx_f - (double)sx) <= 0.18 &&
            sy >= 1 && sy <= 6 && isfinite(th) && th >= -1.0 && th <= ch * 0.85) {
            ld_fls_record_cid(cid, sx, sy, th);
            e = ld_fls_find_cid(cid);
        }
        if (!e) return;
    }
    if (e->span_x == 1 && e->span_y == 1) {
        uint32_t hot_w = 0;
        if (ld_read_heap(strat + g_ld_off.fls_in_hotseat, &hot_w, sizeof hot_w) &&
            hot_w == (uint32_t)(null_obj + 0x20u)) {
            return;
        }
    }
    if (e->span_x > 1 || e->span_y > 1) {
        ld_gse_record_large_folder_dim(e->span_x, e->span_y, 0, (float)fw);
        ld_gse_record_large_folder_dim(e->span_x, e->span_y, 1, (float)fh);
    }

    double new_ph = (cw * (double)e->span_x - fw) * 0.5;
    double new_pv = (ch * (double)e->span_y - fh - e->title_h) * 0.5;
    if (!isfinite(new_ph) || !isfinite(new_pv)) return;
    double active_ph = cur_ph, active_pv = cur_pv;
    if ((fabs(cur_ph - new_ph) >= 0.01 || fabs(cur_pv - new_pv) >= 0.01) && !ld_ws_is_const_ro(strat)) {
        double dph = new_ph - cur_ph;
        double dpv = new_pv - cur_pv;
        memcpy((void *)(strat + g_fls_ph_off), &new_ph, sizeof new_ph);
        memcpy((void *)(strat + g_fls_pv_off), &new_pv, sizeof new_pv);
        (void)ld_fls_shift_preview_items(strat, c->x[28], (uint32_t)null_obj, dph, dpv);
        active_ph = new_ph;
        active_pv = new_pv;
    }
    ld_fls_sync_ten_icon_inset(strat, c->x[28], (uint32_t)null_obj,
                               cid, e->span_x, e->span_y, fw, fh, active_ph, active_pv, 0);
}

__attribute__((used)) static void ld_fls_pre_cal_item_size(struct ld_ws_ctx *c)
{
    if (!__atomic_load_n(&g_fls_ready, __ATOMIC_RELAXED) || !c) return;
    if (!g_fls_piw_off || !g_fls_pih_off) return;
    uintptr_t strat = (uintptr_t)c->x[1];
    if (!(strat & 1u) || strat < 0x100000u || strat == (uintptr_t)c->x[22]) return;
    if (ld_ws_is_const_ro(strat)) return;
    uint32_t hdr = 0;
    if (!ld_read_heap(strat - 1u, &hdr, sizeof hdr)) return;
    uint32_t cid = (hdr >> 12) & 0xfffffu;
    if (cid < 0x20u) return;
    for (unsigned i = 0; i < LD_FLS_PREVIEW_SLOTS; i++) {
        if (g_fls_preview_slots[i].valid && g_fls_preview_slots[i].cid == cid &&
            g_fls_preview_slots[i].written_valid &&
            g_fls_preview_slots[i].orig[0].width >= 10.0 &&
            g_fls_preview_slots[i].orig[0].height >= 10.0) {
            double cur_piw = 0.0;
            if (ld_read_heap(strat + g_fls_piw_off, &cur_piw, sizeof cur_piw) &&
                fabs(cur_piw - g_fls_preview_slots[i].written[0].width) < 0.25) {
                memcpy((void *)(strat + g_fls_piw_off),
                       &g_fls_preview_slots[i].orig[0].width, sizeof(double));
                memcpy((void *)(strat + g_fls_pih_off),
                       &g_fls_preview_slots[i].orig[0].height, sizeof(double));
            }
            break;
        }
    }
}

LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_fls_cal_item_size, ld_fls_pre_cal_item_size, ld_fls_post_cal_item_size, g_orig_fls_cal_item_size)
LD_WS_POST_OBSERVER_GC_SAFE(repl_fls_put_if_absent, ld_fls_post_put_if_absent, g_orig_fls_put_if_absent)

static void *g_orig_corner_start_from_body __attribute__((used));
static void *g_orig_corner_top_local __attribute__((used));
static unsigned g_cd_span_off;
static unsigned g_cd_phase_off;
static unsigned g_cd_phase_idle_pp_off;
static __thread double g_tls_cd_off_x;
static __thread double g_tls_cd_off_y;

static int ld_cd_is_state_dragging(struct ld_ws_ctx *c)
{
    if (!c || !g_cd_phase_off || !g_cd_phase_idle_pp_off || c->x[27] < 0x100000u) return 0;
    uintptr_t self = (uintptr_t)c->x[1];
    if (!(self & 1u) || self == (uintptr_t)c->x[22]) return 0;
    uint32_t phase = ld_heap_u32(self, g_cd_phase_off);
    uint64_t idle = 0;
    if (!ld_read_heap((uintptr_t)c->x[27] + g_cd_phase_idle_pp_off, &idle, sizeof idle)) return 0;
    return phase != 0u && phase != (uint32_t)idle;
}

static double ld_cd_lookup_offset(struct ld_ws_ctx *c, int vertical)
{
    if (!c || !g_cd_span_off) return 0.0;
    uintptr_t self = (uintptr_t)c->x[1];
    if (!(self & 1u) || self == (uintptr_t)c->x[22]) return 0.0;
    uint32_t span_w = ld_heap_u32(self, g_cd_span_off);
    if (!(span_w & 1u) || span_w < 0x100000u) return 0.0;
    uintptr_t span = (uintptr_t)span_w + (uintptr_t)(c->x[28] << 32);
    if (span == (uintptr_t)c->x[22]) return 0.0;
    int64_t sx = 0, sy = 0;
    if (!ld_read_heap(span + 7u, &sx, sizeof sx) ||
        !ld_read_heap(span + 0xfu, &sy, sizeof sy)) {
        return 0.0;
    }
    double off = 0.0;
    if (sx == 2 && sy == 1) {
        off = vertical ? g_home_options.large_folder_2x1_bg_offset_y
                       : g_home_options.large_folder_2x1_bg_offset_x;
    } else if (sx == 1 && sy == 2) {
        off = vertical ? g_home_options.large_folder_1x2_bg_offset_y
                       : g_home_options.large_folder_1x2_bg_offset_x;
    } else if (sx == 2 && sy == 2) {
        off = vertical ? g_home_options.large_folder_2x2_bg_offset_y
                       : g_home_options.large_folder_2x2_bg_offset_x;
    } else if (sx == 4 && sy == 2) {
        off = vertical ? g_home_options.large_folder_4x2_bg_offset_y
                       : g_home_options.large_folder_4x2_bg_offset_x;
    }
    return isfinite(off) ? off : 0.0;
}

__attribute__((used)) static void ld_cd_pre_start(struct ld_ws_ctx *c)
{
    double ox = ld_cd_lookup_offset(c, 0);
    g_tls_cd_off_x = ox;
#ifdef LD_GLASS_SUPERELLIPSE_H
    if (ld_cd_is_state_dragging(c)) {
        g_ld_cd_active_off_x = (float)ox;
        __atomic_store_n(&g_ld_cd_active_until_ms, ld_gse_mono_ms() + 150u, __ATOMIC_RELEASE);
    }
#endif
}

__attribute__((used)) static void ld_cd_post_start(struct ld_ws_ctx *c)
{
    double off = g_tls_cd_off_x;
    g_tls_cd_off_x = 0.0;
    if (!c || off == 0.0) return;
    double v = 0.0;
    memcpy(&v, &c->ret_d0, sizeof v);
    if (isfinite(v)) {
        v += off;
        memcpy(&c->ret_d0, &v, sizeof v);
    }
}

__attribute__((used)) static void ld_cd_pre_top(struct ld_ws_ctx *c)
{
    double oy = ld_cd_lookup_offset(c, 1);
    g_tls_cd_off_y = oy;
#ifdef LD_GLASS_SUPERELLIPSE_H
    if (ld_cd_is_state_dragging(c)) {
        g_ld_cd_active_off_y = (float)oy;
        __atomic_store_n(&g_ld_cd_active_until_ms, ld_gse_mono_ms() + 150u, __ATOMIC_RELEASE);
    }
#endif
}

__attribute__((used)) static void ld_cd_post_top(struct ld_ws_ctx *c)
{
    double off = g_tls_cd_off_y;
    g_tls_cd_off_y = 0.0;
    if (!c || off == 0.0) return;
    double v = 0.0;
    memcpy(&v, &c->ret_d0, sizeof v);
    if (isfinite(v)) {
        v += off;
        memcpy(&c->ret_d0, &v, sizeof v);
    }
}

LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_corner_start_from_body, ld_cd_pre_start, ld_cd_post_start, g_orig_corner_start_from_body)
LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_corner_top_local, ld_cd_pre_top, ld_cd_post_top, g_orig_corner_top_local)

static void ld_cd_decode_top_fields(uintptr_t fn, size_t sz,
                                    unsigned *out_span_off,
                                    unsigned *out_phase_off,
                                    unsigned *out_idle_pp_off)
{
    if (!fn || sz < 0x30u || !executable_range(fn, 0x30u)) return;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = sz / 4u;
    if (n > 40u) n = 40u;
    unsigned span_off = 0, phase_off = 0, idle_pp = 0;
    for (size_t i = 0; i + 2u < n; i++) {
        /* ldur w0, [x1, #imm9] -> 0xb8400020 (this._span) */
        if (!span_off && (w[i] & 0xffe00fffu) == 0xb8400020u) {
            unsigned imm9 = (w[i] >> 12) & 0x1ffu;
            if (imm9 >= 0x0fu && imm9 < 0x80u) span_off = imm9;
        }
        /* ldur w2, [x0, #imm9] -> 0xb8400002 (this._phase), followed by PP load */
        if (span_off && !phase_off && (w[i] & 0xffe00fffu) == 0xb8400002u) {
            unsigned imm9 = (w[i] >> 12) & 0x1ffu;
            if (imm9 >= 0x20u && imm9 < 0x100u) phase_off = imm9;
        } else if (phase_off && !idle_pp &&
                   (w[i] & 0xffc003ffu) == 0x91400370u && /* add x16, x27, #hi, lsl #12 */
                   (w[i + 1u] & 0xffc003ffu) == 0xf9400210u) { /* ldr x16, [x16, #lo*8] */
            unsigned hi = ((w[i] >> 10) & 0xfffu) << 12;
            unsigned lo = ((w[i + 1u] >> 10) & 0xfffu) * 8u;
            idle_pp = hi + lo;
        }
    }
    *out_span_off = span_off;
    *out_phase_off = phase_off;
    *out_idle_pp_off = idle_pp;
}

static void ld_folder_corner_handle_install(const struct native_api *api, const ld_lib_info *lib)
{
    if (g_orig_corner_start_from_body || !api || !api->hook || !lib) return;
    if (!g_home_options.folder_size_targets_present ||
        !g_home_options.folder_size_vaddr[3] || !g_home_options.folder_size_vaddr[4]) return;
    uintptr_t fn_start = 0, fn_top = 0;
    if (!ld_vaddr_to_runtime(lib, g_home_options.folder_size_vaddr[3], &fn_start) ||
        !ld_vaddr_to_runtime(lib, g_home_options.folder_size_vaddr[4], &fn_top) ||
        !executable_range(fn_start, 0x30u) || !executable_range(fn_top, 0x30u)) {
        return;
    }
    unsigned span_off = 0, phase_off = 0, idle_pp = 0;
    ld_cd_decode_top_fields(fn_top, g_home_options.folder_size_size[4],
                            &span_off, &phase_off, &idle_pp);
    if (!span_off) return;
    g_cd_span_off = span_off;
    g_cd_phase_off = phase_off;
    g_cd_phase_idle_pp_off = idle_pp;
    int ok = 0;
    if (ld_hook_site_safe(fn_start, "corner_start_from_body") &&
        api->hook((void *)fn_start, (void *)repl_corner_start_from_body, &g_orig_corner_start_from_body) == 0 &&
        g_orig_corner_start_from_body) {
        ld_pin_code_pages_soft(fn_start, 16u);
        ok++;
    }
    if (ld_hook_site_safe(fn_top, "corner_top_local") &&
        api->hook((void *)fn_top, (void *)repl_corner_top_local, &g_orig_corner_top_local) == 0 &&
        g_orig_corner_top_local) {
        ld_pin_code_pages_soft(fn_top, 16u);
        ok++;
    }
    ld_blog("big folder corner handle offset sync installed=%d/2 span=%#x phase=%#x idle_pp=%#x",
            ok, span_off, phase_off, idle_pp);
}

static void ld_folder_layout_sync_install(const struct native_api *api, ld_lib_info *lib)
{
    ld_folder_corner_handle_install(api, lib);
    static int installed;
    if (installed || !api || !api->hook || !lib) return;
    installed = 1;
    if (!g_home_options.folder_layout_sync_present) {
        ld_blog("folder_layout_sync: targets not present");
        return;
    }

    uintptr_t fn_cal = 0, fn_put = 0, fn_ph = 0, fn_pv = 0, fn_prev = 0;
    if (!ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.folder_layout_sync_vaddr[0], &fn_cal) ||
        !ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.folder_layout_sync_vaddr[1], &fn_put) ||
        !ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.folder_layout_sync_vaddr[2], &fn_ph) ||
        !ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.folder_layout_sync_vaddr[3], &fn_pv) ||
        !ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.folder_layout_sync_vaddr[4], &fn_prev)) {
        ld_blog("folder_layout_sync: vaddr translation failed");
        return;
    }

    unsigned strat_h = 0, strat_v = 0, ph_off = 0, pv_off = 0, fw_off = 0, fh_off = 0;
    unsigned list_off = 0, def_off = 0;
    if (!ld_fls_decode_padding_getter(fn_ph, g_home_options.folder_layout_sync_size[2], &strat_h, &ph_off) ||
        !ld_fls_decode_padding_getter(fn_pv, g_home_options.folder_layout_sync_size[3], &strat_v, &pv_off) ||
        strat_h != strat_v) {
        ld_blog("folder_layout_sync: padding getter decode failed (sh=0x%x sv=0x%x ph=%u pv=%u)",
                strat_h, strat_v, ph_off, pv_off);
        return;
    }
    if (!ld_fls_decode_cal_item_size(fn_cal, g_home_options.folder_layout_sync_size[0],
                                     pv_off, ph_off, &fw_off, &fh_off)) {
        ld_blog("folder_layout_sync: calItemSize decode failed (pv=%u ph=%u)", pv_off, ph_off);
        return;
    }
    if (!ld_fls_decode_preview_fields(fn_prev, g_home_options.folder_layout_sync_size[4],
                                      &list_off, &def_off)) {
        ld_blog("folder_layout_sync: preview fields decode failed");
        return;
    }

    g_fls_strat_off = strat_h;
    g_fls_fw_off = fw_off;
    g_fls_fh_off = fh_off;
    g_fls_pv_off = pv_off;
    g_fls_ph_off = ph_off;
    g_fls_list_off = list_off;
    g_fls_def_off = def_off;
    if (g_home_options.folder_preview_dim_present) {
        uintptr_t piw_rt = 0, pih_rt = 0;
        if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.folder_preview_dim_vaddr[0], &piw_rt) &&
            ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.folder_preview_dim_vaddr[1], &pih_rt) &&
            executable_range(piw_rt, 8u) && executable_range(pih_rt, 8u)) {
            const uint32_t *w0 = (const uint32_t *)piw_rt;
            const uint32_t *w1 = (const uint32_t *)pih_rt;
            if ((w0[0] & 0xffe00fffu) == 0xfc400020u && w0[1] == 0xd65f03c0u &&
                (w1[0] & 0xffe00fffu) == 0xfc400020u && w1[1] == 0xd65f03c0u) {
                unsigned o0 = (w0[0] >> 12) & 0x1ffu;
                unsigned o1 = (w1[0] >> 12) & 0x1ffu;
                if (o0 >= 7u && o0 < 256u && o1 >= 7u && o1 < 256u) {
                    g_fls_piw_off = o0;
                    g_fls_pih_off = o1;
                }
            }
        }
    }

    if (!executable_range(fn_cal, 16u) || !executable_range(fn_put, 16u)) {
        ld_blog("folder_layout_sync: non-executable hook targets");
        return;
    }
    void *bk_cal = NULL, *bk_put = NULL;
    if (!g_orig_fls_cal_item_size) {
        if (api->hook((void *)fn_cal, (void *)repl_fls_cal_item_size, &bk_cal) != 0 || !bk_cal) {
            ld_blog("folder_layout_sync: calItemSize hook failed");
            return;
        }
        g_orig_fls_cal_item_size = bk_cal;
    }

    if (!g_orig_fls_put_if_absent) {
        if (api->hook((void *)fn_put, (void *)repl_fls_put_if_absent, &bk_put) != 0 || !bk_put) {
            ld_blog("folder_layout_sync: putIfAbsent hook failed");
            return;
        }
        g_orig_fls_put_if_absent = bk_put;
    }

    __atomic_store_n(&g_fls_ready, 1, __ATOMIC_RELEASE);
    ld_blog("folder_layout_sync: installed strat=0x%x fw=%u fh=%u pv=%u ph=%u list=%u def=%u piw=0x%x pih=0x%x",
            g_fls_strat_off, g_fls_fw_off, g_fls_fh_off, g_fls_pv_off, g_fls_ph_off,
            g_fls_list_off, g_fls_def_off, g_fls_piw_off, g_fls_pih_off);
}

#endif /* LD_FOLDER_LAYOUT_SYNC_H */
