/* ColorOS-style horizontal swipe paging for HyperOS 4 big folders (>= 2x2).
 *
 * Architecture (100% Dart UI thread, dynamic offset/CID decode, zero raw-pointer GC hazard):
 *   1. Data slicing:
 *      - Hook FolderIconGetxController.runLoadAction & createView (pre/post TLS scope).
 *      - Hook FolderInfoModel.getRealContentCount (post: subtract page_offset when in scope).
 *      - Hook FolderLayoutStrategy.updateFolderItemsCount (post: learn large_icon_num from
 *        previewItemInfos big_mask so 2x2Grid4, 2x2Grid9, 4x2Grid10, 4x2Grid18, and any
 *        future >= 2x2 strategy work automatically; single-page folders stay untouched).
 *      - Hook ShortcutsAdapter.getItem (pre: add page_offset to index when in scope).
 *      Because HyperOS renders preview icons and click handlers directly from the items
 *      loaded by runLoadAction / createView, tapping any icon on Page 1+ launches the exact
 *      right app natively, and the last page automatically promotes the bottom-right slot
 *      from a 2x2 mini-thumbnail to full-size clickable icons.
 *   2. Gesture interception:
 *      - Hook GestureBinding._handlePointerEventImmediately (LD_DART_ROUTED_OBSERVER).
 *      - Hit-test PointerDownEvent(x, y) against visible multi-page >= 2x2 folders on the
 *        active workspace screenId using live GridConfig (originX, originY, cellW, cellH).
 *      - On horizontal drag beyond slop (12 dp) in a valid page direction, lock the gesture,
 *        call GestureBinding.cancelPointer(binding, pointer) so Workspace PageView stops
 *        scrolling immediately, and swallow subsequent Move/Up events.
 *      - Edge swipes (Page 0 swiping right, or Last Page swiping left) pass straight through
 *        to Workspace PageView so normal desktop page flipping stays seamless.
 *      - On PointerUpEvent beyond commit threshold (24 dp), advance/retreat current_page and
 *        invoke FolderIconGetxController.runLoadAction(ctrl, predictBool) on the Dart UI thread.
 */
#ifndef LD_FOLDER_SWIPE_PAGE_H
#define LD_FOLDER_SWIPE_PAGE_H

#include <math.h>
#include <stdint.h>
#include <string.h>
#include "bootlog.h"
#include "dart_field_offsets.h"
#include "dart_heap.h"
#include "dart_observer.h"
#include "executable_range.h"
#include "folder_layout_sync.h"
#include "sha256_region.h"
#include "home_margins.h"
#include "workstation.h"

#define LD_FSP_MAX_FOLDERS 64
#define LD_FSP_MAX_STRATS  16

struct ld_fsp_folder {
    int valid;
    int64_t folder_id;
    int64_t screen_id;
    int cell_x, cell_y;
    int span_x, span_y;
    int container;
    uint32_t strat_cid;
    int large_icon_num;
    int total_count;
    int page_count;
    int current_page;
    uintptr_t ctrl_hint; /* Verified via ctrl_cid + model_cid + model.id == folder_id before use. */
    uint64_t last_used_seq;
};

struct ld_fsp_strat_cap {
    int valid;
    uint32_t cid;
    int large_icon_num;
};

static struct ld_fsp_folder g_fsp_folders[LD_FSP_MAX_FOLDERS] __attribute__((used));
static struct ld_fsp_strat_cap g_fsp_strats[LD_FSP_MAX_STRATS] __attribute__((used));
static uint64_t g_fsp_lru_seq __attribute__((used));

static volatile int g_fsp_enabled __attribute__((used));
/* Published once with g_fsp_enabled. Only the touch path may arm an animation. */
static int g_fsp_anim_ready;
static int g_fsp_installed __attribute__((used));
static int g_fsp_core_ok __attribute__((used));
static int g_fsp_hooks_count __attribute__((used));
static volatile int64_t g_fsp_cur_screen_id __attribute__((used)) = -1;

/* Dynamically decoded offsets & CIDs. */
static unsigned g_fsp_model_off __attribute__((used));
static unsigned g_fsp_strat_off __attribute__((used));
static unsigned g_fsp_predict_off __attribute__((used));
static unsigned g_fsp_pos_off __attribute__((used));
static unsigned g_fsp_ptr_off __attribute__((used));
static uint32_t g_fsp_cid_down_a __attribute__((used));
static uint32_t g_fsp_cid_down_b __attribute__((used));
static uint32_t g_fsp_cid_up_a __attribute__((used));
static uint32_t g_fsp_cid_up_b __attribute__((used));
static uint32_t g_fsp_cid_cancel_a __attribute__((used));
static uint32_t g_fsp_cid_cancel_b __attribute__((used));
static uint32_t g_fsp_ctrl_cid __attribute__((used));
static uint32_t g_fsp_model_cid __attribute__((used));
static uint32_t g_fsp_ws_ctrl_cid __attribute__((used));
static uintptr_t g_fsp_ws_ctrl_hint __attribute__((used));
static uint32_t g_fsp_lws_ctrl_cid __attribute__((used));
static uintptr_t g_fsp_lws_ctrl_hint __attribute__((used));
static unsigned g_fsp_ws_list_off __attribute__((used));
static unsigned g_fsp_ws_idx_off __attribute__((used));
static unsigned g_fsp_lws_list_off __attribute__((used));
static unsigned g_fsp_lws_idx_off __attribute__((used));
static unsigned g_fsp_rx_list_val_off __attribute__((used));
static unsigned g_fsp_rx_int_val_off __attribute__((used));
static unsigned g_fsp_singl_ft_off __attribute__((used));
static unsigned g_fsp_dep_off __attribute__((used));
static unsigned g_fsp_edit_editing_off __attribute__((used));
static unsigned g_fsp_edit_quick_off __attribute__((used));
static unsigned g_fsp_edit_menu_off __attribute__((used));
static uintptr_t g_fsp_edit_ctrl_hint __attribute__((used));
static uint32_t g_fsp_edit_ctrl_cid __attribute__((used));

/* Hook originals & callable targets. */
static void *g_orig_fsp_run_load __attribute__((used));
static void *g_orig_fsp_create_view __attribute__((used));
static void *g_orig_fsp_get_count __attribute__((used));
static void *g_orig_fsp_get_item __attribute__((used));
static void *g_orig_fsp_direct_idx __attribute__((used));
static void *g_orig_fsp_inline_idx __attribute__((used));
static void *g_orig_fsp_inline_idx2 __attribute__((used));
static void *g_orig_fsp_handle_pointer __attribute__((used));
static void *g_orig_fsp_ws_screen_id __attribute__((used));
static void *g_orig_fsp_lws_screen_id __attribute__((used));
static void *g_orig_fsp_update_items_count __attribute__((used));
static void *g_orig_fsp_anim_normal __attribute__((used));
static void *g_orig_fsp_anim_reset __attribute__((used));
static void *g_orig_fsp_anim_target_x __attribute__((used));
static void *g_orig_fsp_stack_paint __attribute__((used));
static void *g_orig_fsp_clip_rect __attribute__((used));
static volatile uint64_t g_fsp_clip_until_ms __attribute__((used));
static volatile int64_t g_fsp_clip_folder_id __attribute__((used));
static unsigned g_fsp_stack_clip_off __attribute__((used));
static unsigned g_fsp_stack_ovf_off __attribute__((used));
static unsigned g_fsp_box_size_off __attribute__((used));
static unsigned g_fsp_clip_none_pp_off __attribute__((used));
static uint32_t g_fsp_clip_hard_edge __attribute__((used));
static void *g_orig_fsp_anim_alpha_join __attribute__((used));
static void *g_orig_fsp_has_empty_slot __attribute__((used));
static void *g_orig_fsp_value_to __attribute__((used));
static uintptr_t g_fn_fsp_alpha_alloc __attribute__((used));
static int32_t g_fsp_alpha_ctx_fp_off __attribute__((used));
static uintptr_t g_fn_fsp_run_load __attribute__((used));
static uintptr_t g_fsp_size_run_ret;
static uintptr_t g_fn_fsp_cancel_pointer __attribute__((used));
static uintptr_t g_fn_fsp_anim_normal __attribute__((used));
static uintptr_t g_fn_fsp_value_set __attribute__((used));

/* TLS scope for active FolderIconGetxController.runLoadAction / createView. */
static __thread int g_fsp_tls_depth;
static __thread int g_fsp_tls_offset;
static __thread int g_fsp_tls_total_count;
static __thread int g_fsp_tls_folder_idx = -1;
static __thread int g_fsp_anim_in_scope;
static __thread int g_fsp_anim_depth;
static __thread int g_fsp_anim_instant;
static __thread int g_fsp_anim_alpha_done;
static __thread double g_fsp_anim_dx;
static __thread double g_fsp_anim_alpha = -1.0;
static __thread int g_fsp_anim_in_flip;
static __thread int g_fsp_anim_enter_slide;
static __thread int g_fsp_anim_flip_dir;
static uintptr_t g_fsp_anim_pass2_ctrl __attribute__((used));
static int64_t g_fsp_expect_self_cancel_ptr = -1;

/* Active touch gesture state (Dart UI thread only). */
enum {
    LD_FSP_GEST_IDLE = 0,
    LD_FSP_GEST_PENDING = 1,
    LD_FSP_GEST_LOCKED = 2,
    LD_FSP_GEST_REJECTED = 3,
};

static struct {
    int state;
    int64_t pointer;
    int64_t folder_id;
    int64_t down_ns;
    double down_x;
    double down_y;
    double last_x;
} g_fsp_gest;

static inline int64_t ld_fsp_mono_ns(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (int64_t)ts.tv_sec * 1000000000LL + (int64_t)ts.tv_nsec;
}

__attribute__((naked, used)) static void ld_fsp_return_null(void)
{
    __asm__ volatile("mov x0, x22\n\tret\n\t");
}

static inline uint32_t ld_fsp_obj_cid(uintptr_t obj)
{
    uint32_t hdr = 0;
    if (!(obj & 1u) || obj < 0x100000u) return 0u;
    if (!ld_read_heap(obj - 1u, &hdr, sizeof hdr)) return 0u;
    return (hdr >> 12) & 0xfffffu;
}

static int ld_fsp_lookup_strat_cap(uint32_t cid)
{
    if (!cid) return 0;
    for (int i = 0; i < LD_FSP_MAX_STRATS; i++) {
        if (g_fsp_strats[i].valid && g_fsp_strats[i].cid == cid) {
            return g_fsp_strats[i].large_icon_num;
        }
    }
    return 0;
}

static void ld_fsp_record_strat_cap(uint32_t cid, int large_icon_num)
{
    if (!cid || large_icon_num < 2 || large_icon_num > 30) return;
    int free_idx = -1;
    for (int i = 0; i < LD_FSP_MAX_STRATS; i++) {
        if (g_fsp_strats[i].valid && g_fsp_strats[i].cid == cid) {
            g_fsp_strats[i].large_icon_num = large_icon_num;
            return;
        }
        if (!g_fsp_strats[i].valid && free_idx < 0) free_idx = i;
    }
    int slot = (free_idx >= 0) ? free_idx : 0;
    g_fsp_strats[slot].valid = 1;
    g_fsp_strats[slot].cid = cid;
    g_fsp_strats[slot].large_icon_num = large_icon_num;
}

static void ld_fsp_recompute_pages(struct ld_fsp_folder *f)
{
    if (!f) return;
    if (f->span_x < 2 || f->span_y < 2 || f->large_icon_num < 2) {
        f->page_count = 1;
        f->current_page = 0;
        return;
    }
    int single_cap = f->large_icon_num + 1;
    if (f->total_count <= single_cap) {
        f->page_count = 1;
        f->current_page = 0;
        return;
    }
    int extra = f->total_count - single_cap;
    int pages = 1 + (extra + f->large_icon_num - 1) / f->large_icon_num;
    if (pages < 1) pages = 1;
    if (pages > 32) pages = 32;
    f->page_count = pages;
    if (f->current_page < 0) f->current_page = 0;
    if (f->current_page >= pages) f->current_page = pages - 1;
}

static int ld_fsp_find_or_alloc_folder(int64_t folder_id)
{
    if (folder_id <= 0) return -1;
    int free_idx = -1;
    int lru_idx = -1;
    uint64_t lru_seq = UINT64_MAX;
    int64_t active_folder_id = (g_fsp_gest.state != LD_FSP_GEST_IDLE) ? g_fsp_gest.folder_id : -1;
    for (int i = 0; i < LD_FSP_MAX_FOLDERS; i++) {
        if (g_fsp_folders[i].valid && g_fsp_folders[i].folder_id == folder_id) {
            g_fsp_folders[i].last_used_seq = ++g_fsp_lru_seq;
            return i;
        }
        if (!g_fsp_folders[i].valid && free_idx < 0) {
            free_idx = i;
        } else if (g_fsp_folders[i].valid && g_fsp_folders[i].folder_id != active_folder_id &&
                   g_fsp_folders[i].last_used_seq < lru_seq) {
            lru_seq = g_fsp_folders[i].last_used_seq;
            lru_idx = i;
        }
    }
    int slot = (free_idx >= 0) ? free_idx : ((lru_idx >= 0) ? lru_idx : 0);
    memset(&g_fsp_folders[slot], 0, sizeof g_fsp_folders[slot]);
    g_fsp_folders[slot].valid = 1;
    g_fsp_folders[slot].folder_id = folder_id;
    g_fsp_folders[slot].page_count = 1;
    g_fsp_folders[slot].last_used_seq = ++g_fsp_lru_seq;
    return slot;
}

static int ld_fsp_find_folder(int64_t folder_id)
{
    if (folder_id <= 0) return -1;
    for (int i = 0; i < LD_FSP_MAX_FOLDERS; i++) {
        if (g_fsp_folders[i].valid && g_fsp_folders[i].folder_id == folder_id) {
            g_fsp_folders[i].last_used_seq = ++g_fsp_lru_seq;
            return i;
        }
    }
    return -1;
}

/* --- Dynamic Decoders --- */

#include "folder_swipe_decode.h"

static void ld_fsp_enter_load(struct ld_ws_ctx *c)
{
    if (!c) return;
    uintptr_t ctrl = (uintptr_t)c->x[1];
    uintptr_t null_obj = (uintptr_t)c->x[22];
    uint64_t x28 = c->x[28];
    if (!(ctrl & 1u) || ctrl == null_obj || !g_fsp_model_off || !g_fsp_strat_off) {
        g_fsp_tls_depth++;
        return;
    }

    uint32_t mw = 0, sw = 0;
    uintptr_t model = 0, strat = 0;
    if (ld_read_heap(ctrl + g_fsp_model_off, &mw, sizeof mw) && (mw & 1u) && mw >= 0x100000u) {
        model = (uintptr_t)mw + (uintptr_t)(x28 << 32);
        if (model == null_obj) model = 0;
    }
    if (ld_read_heap(ctrl + g_fsp_strat_off, &sw, sizeof sw) && (sw & 1u) && sw >= 0x100000u) {
        strat = (uintptr_t)sw + (uintptr_t)(x28 << 32);
        if (strat == null_obj) strat = 0;
    }

    if (g_fsp_tls_depth == 0) {
        g_fsp_tls_offset = 0;
        g_fsp_tls_total_count = 0;
        g_fsp_tls_folder_idx = -1;

        if (model) {
            uint32_t ccid = ld_fsp_obj_cid(ctrl);
            uint32_t mcid = ld_fsp_obj_cid(model);
            uint32_t scid = strat ? ld_fsp_obj_cid(strat) : 0u;
            if (ccid && !g_fsp_ctrl_cid) g_fsp_ctrl_cid = ccid;
            if (mcid && !g_fsp_model_cid) g_fsp_model_cid = mcid;

            int64_t fid = ld_heap_i64(model, g_ld_off.item_id);
#ifdef LD_PREVIEW_LATTICE_H
            ld_preview_lattice_reset(fid);
#endif
            int64_t sx = ld_heap_i64(model, g_ld_off.item_span_x);
            int64_t sy = ld_heap_i64(model, g_ld_off.item_span_y);
            int64_t cx = ld_heap_i64(model, g_ld_off.item_cell_x);
            int64_t cy = ld_heap_i64(model, g_ld_off.item_cell_y);
            int64_t scr = ld_heap_i64(model, g_ld_off.item_screen);
            int64_t cont = ld_heap_i64(model, g_ld_off.item_container);

            int idx = ld_fsp_find_or_alloc_folder(fid);
            if (idx >= 0) {
                struct ld_fsp_folder *f = &g_fsp_folders[idx];
                int prev_sx = f->span_x, prev_sy = f->span_y;
                uint32_t prev_scid = f->strat_cid;
                f->screen_id = scr;
                f->cell_x = (int)cx;
                f->cell_y = (int)cy;
                f->span_x = (int)sx;
                f->span_y = (int)sy;
                f->container = (int)cont;
                f->strat_cid = scid;
                f->ctrl_hint = ctrl;
                if (prev_sx != f->span_x || prev_sy != f->span_y || prev_scid != scid) {
                    f->large_icon_num = ld_fsp_lookup_strat_cap(scid);
                    f->current_page = 0;
                } else if (f->large_icon_num < 2 && scid) {
                    f->large_icon_num = ld_fsp_lookup_strat_cap(scid);
                }
                ld_fsp_recompute_pages(f);
                g_fsp_tls_folder_idx = idx;
                if (__atomic_load_n(&g_fsp_enabled, __ATOMIC_ACQUIRE) &&
                    f->page_count > 1 && f->current_page > 0 && f->large_icon_num >= 2) {
                    g_fsp_tls_offset = f->current_page * f->large_icon_num;
                }
            }
        }
    }
    g_fsp_tls_depth++;
}

static void ld_fsp_exit_load(struct ld_ws_ctx *c)
{
    (void)c;
    if (g_fsp_tls_depth > 0) g_fsp_tls_depth--;
    if (g_fsp_tls_depth == 0) {
        /* A reload may return before animReset. Do not consume the next folder's reset. */
        g_fsp_anim_in_flip = 0;
        g_fsp_tls_offset = 0;
        g_fsp_tls_total_count = 0;
        g_fsp_tls_folder_idx = -1;
    }
}

__attribute__((used)) static void ld_fsp_pre_run_load(struct ld_ws_ctx *c) { ld_fsp_enter_load(c); }
__attribute__((used)) static void ld_fsp_post_run_load(struct ld_ws_ctx *c) { ld_fsp_exit_load(c); }
__attribute__((used)) static void ld_fsp_pre_create_view(struct ld_ws_ctx *c) { ld_fsp_enter_load(c); }
__attribute__((used)) static void ld_fsp_post_create_view(struct ld_ws_ctx *c) { ld_fsp_exit_load(c); }

/* Post FolderInfoModel.getRealContentCount: record real total_count and return
 * remaining items for the active page when inside runLoadAction / createView. */
__attribute__((used)) static void ld_fsp_post_get_count(struct ld_ws_ctx *c)
{
    if (!c || g_fsp_tls_depth <= 0 || g_fsp_tls_folder_idx < 0) return;
    int real_total = (int)(int64_t)c->ret_x0;
    if (real_total < 0 || real_total > 10000) return;
    g_fsp_tls_total_count = real_total;

    struct ld_fsp_folder *f = &g_fsp_folders[g_fsp_tls_folder_idx];
    f->total_count = real_total;
    ld_fsp_recompute_pages(f);

    if (!__atomic_load_n(&g_fsp_enabled, __ATOMIC_ACQUIRE) ||
        f->page_count <= 1 || f->current_page <= 0 || f->large_icon_num < 2) {
        g_fsp_tls_offset = 0;
        return;
    }
    int off = f->current_page * f->large_icon_num;
    if (off > 0 && off < real_total) {
        g_fsp_tls_offset = off;
        c->ret_x0 = (uint64_t)(int64_t)(real_total - off);
    } else {
        g_fsp_tls_offset = 0;
    }
}

static uintptr_t ld_fsp_find_live_ctrl(const struct ld_dart_context *c, struct ld_fsp_folder *f);
/* The native update may allocate and trigger Scavenger GC. Resolve the
 * controller from the attested caller's rooted frame (1383) or from the
 * existing verified GetX lookup, then re-read its current strategy. Never
 * carry a raw strategy address from runLoadAction entry into this callback. */
static uintptr_t ld_fsp_current_update_strategy(const struct ld_ws_ctx *c,struct ld_fsp_folder *f)
{
    struct ld_dart_context live={0};
    memcpy(live.x,c->x,sizeof live.x);
    uintptr_t ctrl=0;
    if(g_fsp_size_run_ret&&c->x[30]==g_fsp_size_run_ret) {
        if(!ld_read_heap(c->x[29]-8,&ctrl,8))return 0;
    } else ctrl=ld_fsp_find_live_ctrl(&live,f);
    if(!ctrl||ld_fsp_obj_cid(ctrl)!=g_fsp_ctrl_cid)return 0;
    uintptr_t model=ld_heap_pointer(&live,ctrl,g_fsp_model_off);
    if(!model||ld_fsp_obj_cid(model)!=g_fsp_model_cid||
       ld_heap_i64(model,g_ld_off.item_id)!=f->folder_id)return 0;
    uintptr_t strat=ld_heap_pointer(&live,ctrl,g_fsp_strat_off);
    uint32_t cid=ld_fsp_obj_cid(strat);
    return cid&&(!f->strat_cid||cid==f->strat_cid)?strat:0;
}

/* Post FolderLayoutStrategy.updateFolderItemsCount: inspect previewItemInfos to
 * dynamically learn large_icon_num whenever a bottom-right mini-thumbnail is present. */
__attribute__((used)) static void ld_fsp_post_update_items_count(struct ld_ws_ctx *c)
{
    if (!c || g_fsp_tls_depth <= 0 || g_fsp_tls_folder_idx < 0 || !g_fls_list_off) return;
    struct ld_fsp_folder *f = &g_fsp_folders[g_fsp_tls_folder_idx];
    if (f->span_x < 2 || f->span_y < 2) return;
    uintptr_t strat=ld_fsp_current_update_strategy(c,f);
    if(!strat)return;

    uint64_t x28 = c->x[28];
    uint32_t null_low = (uint32_t)c->x[22];
    uint32_t lw = 0;
    if (!ld_read_heap(strat + g_fls_list_off, &lw, sizeof lw) || !(lw & 1u) || lw < 0x100000u) return;
    uintptr_t list = (uintptr_t)lw + (uintptr_t)(x28 << 32);
    if (null_low && (uint32_t)list == null_low) return;
    uint32_t lhdr = 0, len_smi = 0, aw = 0;
    if (!ld_read_heap(list - 1u, &lhdr, sizeof lhdr) ||
        ((lhdr >> 12) & 0xfffffu) != LD_CID_GROWABLE_LIST ||
        !ld_read_heap(list + 0xbu, &len_smi, sizeof len_smi) || (len_smi & 1u) ||
        !ld_read_heap(list + 0xfu, &aw, sizeof aw) || !(aw & 1u) || aw < 0x100000u) return;

    unsigned len = len_smi >> 1;
    /* HyperOS big folder strategies pre-allocate (largeIconNum + 4) previewItemInfos:
     * 2x2Grid4=7 (3+4), 2x2Grid9=12 (8+4), 4x2Grid10=13 (9+4), 4x2Grid18=21 (17+4). */
    if (len < 6u || len > 32u) return;
    int cap = (int)len - 4;
    if (cap >= 2 && cap <= 28) {
        uint32_t scid = f->strat_cid ? f->strat_cid : ld_fsp_obj_cid(strat);
        ld_fsp_record_strat_cap(scid, cap);
        if (f->large_icon_num != cap) {
            f->large_icon_num = cap;
            ld_fsp_recompute_pages(f);
            static unsigned cap_logs;
            if (__atomic_fetch_add(&cap_logs, 1u, __ATOMIC_RELAXED) < 12u) {
                ld_blog("folder_swipe_page: learned folder=%lld (%dx%d) large_icon_num=%d total=%d pages=%d",
                        (long long)f->folder_id, f->span_x, f->span_y,
                        cap, f->total_count, f->page_count);
            }
        }
    }
}

/* Native runLoadAction changes real count before updateFolderItemsCount.
 * The latter may clear/rebuild previewItemInfos through resetPositions. Use
 * one exact hook on that actual producer, including the fresh strategy used
 * by _startLayoutThresholdAnim, before either list is consumed. */
static void *g_orig_fsp_size_reset __attribute__((used));
static uintptr_t g_fsp_size_update_ret,g_fsp_size_ctor_ret,g_fsp_size_wrap_ret,
                 g_fsp_size_factory_direct_ret,g_fsp_size_factory_lo,g_fsp_size_factory_hi,
                 g_fsp_size_threshold_ret;
struct ld_fsp_size_reset_frame { int64_t id;unsigned mode,cid;int sx,sy; };
static __thread struct ld_fsp_size_reset_frame g_fsp_size_frames[LD_WS_SHADOW_MAX];
/* LR and rooted Dart frame slots (not saved receiver addresses) are exact
 * for two callers in 1383. For the fresh temporary target, require its entire
 * factory→constructor→reset ancestry from the threshold-animation caller. */
static unsigned ld_fsp_size_root(const struct ld_ws_ctx *c,uintptr_t *out)
{
    uintptr_t fp=c->x[29],lr=c->x[30],outer=0,ret=0;
    if(lr==g_fsp_size_update_ret){
        if(!ld_read_heap(fp+8,&ret,8)||!ld_read_heap(fp-0x10,out,8))return 0;
        if(ret==g_fsp_size_run_ret)return 1;
        /* updateFolderItemsCount already has a GC-safe observer. Its own
         * frame returns to the observer, and its saved FP points to the
         * observer's empty bridge [actual caller FP, real Dart LR]. Match
         * that bridge to the exact active outer shadow frame, not an
         * arbitrary native return address. */
        uintptr_t bridge=0,parent=0;
        if(!ld_read_heap(fp,&bridge,8)||!ld_read_heap(bridge,&parent,8)||
           !ld_read_heap(bridge+8,&ret,8)||ret!=g_fsp_size_run_ret)return 0;
        unsigned depth=g_ws_shadow_depth;
        if(depth>LD_WS_SHADOW_MAX)return 0;
        for(unsigned i=depth;i>0;i--){
            const struct ld_ws_ctx *outer=&g_ws_shadow[i-1];
            if(outer->x[30]==ret&&outer->x[15]>=16&&outer->x[15]-16==bridge&&outer->x[29]==parent)return 1;
        }
        return 0;
    }
    if(lr!=g_fsp_size_ctor_ret||!ld_read_heap(fp-8,out,8)||
       !ld_read_heap(fp,&outer,8)||!ld_read_heap(fp+8,&ret,8))return 0;
    if(ret==g_fsp_size_wrap_ret){
        uintptr_t factory=0;
        if(!ld_read_heap(outer+8,&ret,8)||ret<g_fsp_size_factory_lo||ret>=g_fsp_size_factory_hi||
           !ld_read_heap(outer,&factory,8))return 0;
        outer=factory;
    }else if(ret!=g_fsp_size_factory_direct_ret)return 0;
    return ld_read_heap(outer+8,&ret,8)&&ret==g_fsp_size_threshold_ret?2:0;
}
__attribute__((used)) static void ld_fsp_pre_size_reset(struct ld_ws_ctx *c)
{
    unsigned depth=g_ws_shadow_depth;
    if(!depth||depth>LD_WS_SHADOW_MAX)return;
    struct ld_fsp_size_reset_frame *m=&g_fsp_size_frames[depth-1];memset(m,0,sizeof *m);
    if(!__atomic_load_n(&g_fsp_enabled,__ATOMIC_ACQUIRE)||!__atomic_load_n(&g_fls_ready,__ATOMIC_ACQUIRE)||
       g_fsp_tls_depth<=0||g_fsp_tls_folder_idx<0||g_fsp_tls_folder_idx>=LD_FSP_MAX_FOLDERS)return;
    struct ld_fsp_folder *f=&g_fsp_folders[g_fsp_tls_folder_idx];
    if(!f->valid||f->span_x<2||f->span_y<2)return;
    uintptr_t strat=0;unsigned mode=ld_fsp_size_root(c,&strat);
    if(!mode||strat!=(uintptr_t)c->x[1]||!(strat&1u)||strat==c->x[22]||ld_ws_is_const_ro(strat))return;
    uint32_t cid=ld_fsp_obj_cid(strat);
    /* Both the real and temporary strategy belong to the same verified
     * folder layout type; do not decorate a different constructor CID. */
    if(!cid||cid!=f->strat_cid)return;
    if(mode==1&&!ld_fls_reset_restore_native(strat,c->x[28],(uint32_t)c->x[22],cid)){
        static unsigned skipped;
        if(__atomic_fetch_add(&skipped,1u,__ATOMIC_RELAXED)<4u)
            ld_blog("folder swipe size reset skipped: no trusted native baseline cid=%x",cid);
        return;
    }
    *m=(struct ld_fsp_size_reset_frame){f->folder_id,mode,cid,f->span_x,f->span_y};
}
__attribute__((used)) static void ld_fsp_post_size_reset(struct ld_ws_ctx *c)
{
    unsigned depth=g_ws_shadow_depth;
    if(depth>=LD_WS_SHADOW_MAX)return;
    struct ld_fsp_size_reset_frame m=g_fsp_size_frames[depth];
    memset(&g_fsp_size_frames[depth],0,sizeof g_fsp_size_frames[depth]);
    if(!m.mode||g_fsp_tls_folder_idx<0||g_fsp_tls_folder_idx>=LD_FSP_MAX_FOLDERS||
       g_fsp_folders[g_fsp_tls_folder_idx].folder_id!=m.id)return;
    uintptr_t strat=0;
    if(ld_fsp_size_root(c,&strat)!=m.mode||ld_fsp_obj_cid(strat)!=m.cid)return;
    static unsigned seen[2];
    unsigned report=__atomic_fetch_add(&seen[m.mode-1],1u,__ATOMIC_RELAXED)<2u;
    double before=0,after=0;
    if(report)ld_read_heap(strat+g_fls_piw_off,&before,8);
    int applied=0;
    if(m.mode==2)applied=ld_fls_reset_apply_target(strat,c->x[28],(uint32_t)c->x[22],m.sx,m.sy);
    else {
        double fw,fh,ph,pv;
        if(!ld_fls_reset_geometry(strat,&fw,&fh,&ph,&pv))return;
        ld_fls_sync_ten_icon_inset(strat,c->x[28],(uint32_t)c->x[22],m.cid,m.sx,m.sy,fw,fh,ph,pv,1);
    }
    if(report&&ld_read_heap(strat+g_fls_piw_off,&after,8))
        ld_blog("folder swipe size reset %s %dx%d width %.2f->%.2f applied=%d",
            m.mode==2?"threshold-target":"live",m.sx,m.sy,before,after,
            applied||fabs(before-after)>.05);
}
LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_fsp_size_reset,ld_fsp_pre_size_reset,ld_fsp_post_size_reset,g_orig_fsp_size_reset)
static void ld_fsp_size_reset_install(const struct native_api *api,const ld_lib_info *lib)
{
    if(g_orig_fsp_size_reset||!g_fls_ready||g_fls_strat_off!=0x1a3||g_fls_fw_off!=0xf||
       g_fls_fh_off!=0x17||g_fls_pv_off!=0x2f||g_fls_ph_off!=0x37||g_fls_list_off!=0x4b||
       g_fls_piw_off!=0x4f||g_fls_pih_off!=0x57)return;
    static const struct {uintptr_t va;size_t n;unsigned char sha[32];} attested[]={
        {0x97f360,108,{0x44,0x69,0x1b,0x75,0xbf,0x62,0xf6,0x23,0x5c,0xf9,0x37,0xa9,0xe0,0x3a,0xc2,0x66,0xd0,0xca,0x7f,0x7c,0xc7,0x0a,0x1e,0x6b,0x69,0x6d,0x46,0x96,0x99,0x5f,0x7f,0x6a}},
        {0x9c8a10,280,{0xe5,0xf6,0x19,0xbc,0xa6,0x4a,0x89,0xd0,0xe9,0x35,0xa2,0x52,0xb8,0x20,0xcc,0x69,0x42,0x8e,0xfa,0x3a,0xda,0x7f,0x5c,0xd5,0xe4,0x2b,0x5d,0x28,0x87,0x90,0x04,0x53}},
        {0x97f2b0,176,{0xfe,0xc4,0x05,0x63,0x7a,0xd1,0x8c,0xd2,0x7e,0x6c,0x95,0xf0,0xc8,0x04,0x4e,0x0b,0xe2,0x0e,0xa1,0xb3,0x3a,0x6a,0x87,0xa8,0x8a,0x8d,0x93,0xe8,0x62,0x15,0x91,0x3a}},
        {0x97f280,48,{0x32,0x45,0x40,0xa8,0x60,0x60,0xa5,0xdf,0x9e,0x0c,0x7e,0x69,0x94,0x1c,0xb8,0x8a,0x93,0xf3,0xff,0x12,0x3b,0x19,0x7c,0xdf,0x0f,0x4d,0xb3,0xa4,0x76,0xb5,0x46,0xfc}},
        {0x97ef88,760,{0xe6,0xb9,0x68,0xaf,0xd7,0x0b,0x30,0xa6,0x71,0x15,0x9e,0xb8,0x83,0x34,0x11,0xb2,0xb2,0x25,0x39,0x90,0x3a,0xe4,0x77,0x0b,0xde,0x81,0xd6,0xb2,0xb8,0x05,0x18,0x8f}},
        {0x9c8b28,920,{0xec,0xb3,0x24,0x27,0xb3,0x78,0x89,0x99,0x04,0x2c,0xdc,0xf3,0xbd,0xf6,0x8f,0x1b,0xad,0x34,0x6b,0x4b,0xb0,0xf5,0x69,0xf0,0x4a,0xcb,0x40,0xaf,0xcf,0x09,0x92,0xa9}},
        {0x9c8008,156,{0xe6,0x04,0xd5,0xc7,0x30,0xcd,0x8b,0xac,0x52,0x11,0xd1,0xe5,0x1f,0x95,0x0f,0xe3,0xb6,0x9e,0xf4,0x6c,0x27,0xc6,0xd3,0xa7,0x4c,0xb6,0x81,0xb5,0x24,0x47,0xad,0x26}},
        {0x191fd0c,1304,{0x20,0x23,0x3a,0xf3,0xf6,0xbe,0x19,0x19,0x4f,0x74,0xa3,0xa0,0x39,0xce,0xf9,0x9b,0xa8,0xab,0xb1,0xda,0x9e,0xbe,0x39,0x59,0xe0,0xb5,0x2a,0x9c,0x55,0xef,0x52,0xd9}},
    };
    uintptr_t rt[sizeof attested/sizeof *attested];
    for(size_t i=0;i<sizeof attested/sizeof *attested;i++){
        if(!ld_vaddr_to_runtime(lib,attested[i].va,&rt[i])||!executable_range(rt[i],attested[i].n)){
            ld_blog("folder swipe size reset: missing exact target va=%#lx",(unsigned long)attested[i].va);return;
        }
        struct ld_sha256 sha;unsigned char digest[32];ld_sha256_init(&sha);
        ld_sha256_update(&sha,(const void*)rt[i],attested[i].n);ld_sha256_final(&sha,digest);
        if(memcmp(digest,attested[i].sha,32)){
            ld_blog("folder swipe size reset: exact body mismatch va=%#lx",(unsigned long)attested[i].va);return;
        }
    }
    g_fsp_size_update_ret=rt[1]+0x108;g_fsp_size_ctor_ret=rt[2]+0xa0;
    g_fsp_size_wrap_ret=rt[3]+0x20;g_fsp_size_factory_direct_ret=rt[4]+0x2e8;
    g_fsp_size_factory_lo=rt[4];g_fsp_size_factory_hi=rt[4]+0x2f8;
    g_fsp_size_threshold_ret=rt[5]+0x378;g_fsp_size_run_ret=rt[6]+0x98;
    if(ld_hook_site_safe(rt[0],"fsp_size_reset")&&api->hook((void*)rt[0],(void*)repl_fsp_size_reset,&g_orig_fsp_size_reset)==0&&g_orig_fsp_size_reset){
        ld_pin_code_pages_soft(rt[0],16u);ld_blog("folder_swipe_page: native preview size rebuild sync installed");
    }
}

#include "folder_swipe_anim.h"

__attribute__((used)) static void ld_fsp_pre_get_item(struct ld_dart_context *c)
{
    if (!c || g_fsp_tls_depth <= 0 || g_fsp_tls_offset <= 0) return;
    int64_t idx = (int64_t)c->x[2];
    if (idx >= 0 && idx + g_fsp_tls_offset < g_fsp_tls_total_count) {
        c->x[2] = (uint64_t)(idx + g_fsp_tls_offset);
    }
}

/* Mid-function observer in runLoadAction's direct model.contents[x6] fast path:
 * shift untagged loop index x6 by page_offset (stack slot [x29, #-0x38] stays unshifted for output). */
__attribute__((used)) static void ld_fsp_pre_direct_idx(struct ld_dart_context *c)
{
    if (!c || g_fsp_tls_depth <= 0 || g_fsp_tls_offset <= 0) return;
    int64_t idx = (int64_t)c->x[6];
    if (idx >= 0 && idx + g_fsp_tls_offset < g_fsp_tls_total_count) {
        c->x[6] = (uint64_t)(idx + g_fsp_tls_offset);
    }
}

/* Mid-function observer right after `ldur x3, [x29, #-simm9]` in runLoadAction's inlined
 * ShortcutsAdapter fast paths: shift untagged loop index x3 by page_offset. */
__attribute__((used)) static void ld_fsp_pre_inline_idx(struct ld_dart_context *c)
{
    if (!c || g_fsp_tls_depth <= 0 || g_fsp_tls_offset <= 0) return;
    int64_t idx = (int64_t)c->x[3];
    if (idx >= 0 && idx + g_fsp_tls_offset < g_fsp_tls_total_count) {
        c->x[3] = (uint64_t)(idx + g_fsp_tls_offset);
    }
}

/* Post WorkspaceGetxController / LaptopWorkspaceGetxController.getCurrentScreenId. */
__attribute__((used)) static void ld_fsp_post_ws_screen_id(struct ld_ws_ctx *c)
{
    if (!c) return;
    uintptr_t ctrl = (uintptr_t)c->x[1];
    uint32_t cid = ld_fsp_obj_cid(ctrl);
    if (cid) {
        g_fsp_ws_ctrl_cid = cid;
        g_fsp_ws_ctrl_hint = ctrl;
    }
    int64_t sid = (int64_t)c->ret_x0;
    if (sid >= 0 && sid < 1000000) {
        __atomic_store_n(&g_fsp_cur_screen_id, sid, __ATOMIC_RELAXED);
    }
}

__attribute__((used)) static void ld_fsp_post_lws_screen_id(struct ld_ws_ctx *c)
{
    if (!c) return;
    uintptr_t ctrl = (uintptr_t)c->x[1];
    uint32_t cid = ld_fsp_obj_cid(ctrl);
    if (cid) {
        g_fsp_lws_ctrl_cid = cid;
        g_fsp_lws_ctrl_hint = ctrl;
    }
    int64_t sid = (int64_t)c->ret_x0;
    if (sid >= 0 && sid < 1000000) {
        __atomic_store_n(&g_fsp_cur_screen_id, sid, __ATOMIC_RELAXED);
    }
}

static int64_t ld_fsp_query_cur_screen_id(const struct ld_dart_context *c)
{
    int is_laptop = __atomic_load_n(&g_ws_is_laptop_mode, __ATOMIC_RELAXED);
    uintptr_t ctrl = is_laptop ? g_fsp_lws_ctrl_hint : g_fsp_ws_ctrl_hint;
    uint32_t want_cid = is_laptop ? g_fsp_lws_ctrl_cid : g_fsp_ws_ctrl_cid;
    unsigned list_off = is_laptop ? g_fsp_lws_list_off : g_fsp_ws_list_off;
    unsigned idx_off = is_laptop ? g_fsp_lws_idx_off : g_fsp_ws_idx_off;

    if (c && ctrl && want_cid && list_off && idx_off &&
        g_fsp_rx_list_val_off && g_fsp_rx_int_val_off &&
        ld_fsp_obj_cid(ctrl) == want_cid) {
        uintptr_t null_obj = (uintptr_t)c->x[22];
        uintptr_t rx_list = ld_heap_pointer(c, ctrl, list_off);
        uintptr_t rx_idx = ld_heap_pointer(c, ctrl, idx_off);
        if (rx_list && rx_list != null_obj && rx_idx && rx_idx != null_obj) {
            uint32_t idx_w = 0;
            uintptr_t list = ld_heap_pointer(c, rx_list, g_fsp_rx_list_val_off);
            if (list && list != null_obj &&
                ld_read_heap(rx_idx + g_fsp_rx_int_val_off, &idx_w, sizeof idx_w)) {
                int64_t cur_idx = -1;
                if (!(idx_w & 1u)) {
                    cur_idx = (int64_t)((int32_t)idx_w >> 1);
                } else if (idx_w >= 0x100000u) {
                    uintptr_t mint = (uintptr_t)idx_w + (uintptr_t)(c->x[28] << 32);
                    int64_t mv = 0;
                    if (ld_read_heap(mint + 7u, &mv, sizeof mv)) cur_idx = mv;
                }
                uint32_t len_smi = 0;
                uintptr_t backing = 0;
                if (cur_idx >= 0 &&
                    ld_fsp_obj_cid(list) == LD_CID_GROWABLE_LIST &&
                    ld_read_heap(list + 0xbu, &len_smi, sizeof len_smi) && !(len_smi & 1u) &&
                    (uint64_t)cur_idx < (uint64_t)(len_smi >> 1) &&
                    (backing = ld_heap_pointer(c, list, 0xfu)) != 0 && backing != null_obj) {
                    uintptr_t scr_obj = ld_heap_pointer(c, backing, 0xfu + (unsigned)cur_idx * 4u);
                    int64_t sid = -1;
                    if (scr_obj && scr_obj != null_obj &&
                        ld_read_heap(scr_obj + 7u, &sid, sizeof sid) &&
                        sid >= 0 && sid < 1000000) {
                        __atomic_store_n(&g_fsp_cur_screen_id, sid, __ATOMIC_RELAXED);
                        return sid;
                    }
                }
            }
        }
    }
    return __atomic_load_n(&g_fsp_cur_screen_id, __ATOMIC_RELAXED);
}

/* --- Pointer Gesture Interception & Page Flip --- */



/* Refresh live cell/span/screen coordinates from FolderInfoModel so dragging or resizing
 * a folder on the desktop never leaves stale hit-test coordinates. */
static void ld_fsp_refresh_folder_geom(const struct ld_dart_context *c, struct ld_fsp_folder *f)
{
    if (!c || !f || !g_fsp_model_off) return;
    uintptr_t ctrl = ld_fsp_find_live_ctrl(c, f);
    if (!ctrl) return;
    uintptr_t model = ld_heap_pointer(c, ctrl, g_fsp_model_off);
    if (!model || model == (uintptr_t)c->x[22]) return;
    int64_t sx = ld_heap_i64(model, g_ld_off.item_span_x);
    int64_t sy = ld_heap_i64(model, g_ld_off.item_span_y);
    int64_t cx = ld_heap_i64(model, g_ld_off.item_cell_x);
    int64_t cy = ld_heap_i64(model, g_ld_off.item_cell_y);
    int64_t scr = ld_heap_i64(model, g_ld_off.item_screen);
    int64_t cont = ld_heap_i64(model, g_ld_off.item_container);
    if (sx >= 1 && sx <= 12 && sy >= 1 && sy <= 12 && cx >= 0 && cx < 24 && cy >= 0 && cy < 24) {
        f->cell_x = (int)cx;
        f->cell_y = (int)cy;
        f->span_x = (int)sx;
        f->span_y = (int)sy;
        f->screen_id = scr;
        f->container = (int)cont;
    }
}

static int ld_fsp_hit_test(const struct ld_dart_context *c, double x, double y)
{
    double ox = g_hm_active_ox;
    double oy = g_hm_active_oy;
    double cw = g_hm_active_cw;
    double ch = g_hm_active_ch;
    if (!isfinite(cw) || !isfinite(ch) || cw < 20.0 || ch < 20.0) return -1;
    int64_t cur_scr = ld_fsp_query_cur_screen_id(c);
    int fallback = -1;
    int fallback_matches = 0;
    for (int i = 0; i < LD_FSP_MAX_FOLDERS; i++) {
        struct ld_fsp_folder *f = &g_fsp_folders[i];
        if (!f->valid || f->page_count <= 1) continue;
        ld_fsp_refresh_folder_geom(c, f);
        if (f->span_x < 2 || f->span_y < 2) continue;
        if (f->container != -100 && f->container != 0) continue;
        double l = ox + (double)f->cell_x * cw;
        double t = oy + (double)f->cell_y * ch;
        double r = l + (double)f->span_x * cw;
        double b = t + (double)f->span_y * ch;
        if (x < l || x > r || y < t || y > b) continue;
        if (cur_scr >= 0 && f->screen_id == cur_scr) return i;
        if (cur_scr < 0) {
            fallback = i;
            fallback_matches++;
        }
    }
    /* When cur_scr is temporarily unknown, only accept an unambiguous single-screen match. */
    return (fallback_matches == 1) ? fallback : -1;
}

/* Find the live FolderIconGetxController for folder_id. Fast-path verifies ctrl_hint;
 * if Scavenger GC moved the object, scans GetInstance._singl directly from the live
 * IsolateGroup field table (zero Dart calls, 100% GC-proof). */
static uintptr_t ld_fsp_find_live_ctrl(const struct ld_dart_context *c, struct ld_fsp_folder *f)
{
    if (!c || !f || !g_fsp_ctrl_cid || !g_fsp_model_cid || !g_fsp_model_off) return 0;
    uintptr_t null_obj = (uintptr_t)c->x[22];

    uintptr_t ctrl = f->ctrl_hint;
    if ((ctrl & 1u) && ctrl != null_obj && ld_fsp_obj_cid(ctrl) == g_fsp_ctrl_cid) {
        uintptr_t model = ld_heap_pointer(c, ctrl, g_fsp_model_off);
        if (model && model != null_obj &&
            ld_fsp_obj_cid(model) == g_fsp_model_cid &&
            ld_heap_i64(model, g_ld_off.item_id) == f->folder_id) {
            return ctrl;
        }
    }

    if (!g_fsp_singl_ft_off || !g_fsp_dep_off) return 0;
    uintptr_t ft = 0, map = 0;
    if (!ld_read_heap((uintptr_t)c->x[26] + 0x78u, &ft, sizeof ft) || ft < 0x100000u) return 0;
    if (!ld_read_heap(ft + g_fsp_singl_ft_off, &map, sizeof map) || !(map & 1u) || map == null_obj) return 0;
    uintptr_t data = ld_heap_pointer(c, map, 0xfu);
    if (!data || data == null_obj) return 0;
    uint32_t len_smi = 0;
    if (!ld_read_heap(data + 0xbu, &len_smi, sizeof len_smi) || (len_smi & 1u)) return 0;
    unsigned len = len_smi >> 1;
    if (len > 4096u) len = 4096u;
    for (unsigned k = 1u; k < len; k += 2u) {
        uintptr_t val = ld_heap_pointer(c, data, 0xfu + k * 4u);
        if (!val || val == null_obj) continue;
        uintptr_t dep = ld_heap_pointer(c, val, g_fsp_dep_off);
        if (!dep || dep == null_obj || ld_fsp_obj_cid(dep) != g_fsp_ctrl_cid) continue;
        uintptr_t model = ld_heap_pointer(c, dep, g_fsp_model_off);
        if (!model || model == null_obj || ld_fsp_obj_cid(model) != g_fsp_model_cid) continue;
        if (ld_heap_i64(model, g_ld_off.item_id) == f->folder_id) {
            f->ctrl_hint = dep;
            return dep;
        }
    }
    return 0;
}

/* Read live EditModeGetxController state (isInEditing || inQuickEditing || inShortcutMenu)
 * directly from GetInstance._singl (zero Dart calls, 100% GC-proof). */
static int ld_fsp_rx_bool_is_true(const struct ld_dart_context *c, uintptr_t obj, unsigned rx_off)
{
    if (!obj || !rx_off || !g_fsp_rx_int_val_off) return 0;
    uintptr_t null_obj = (uintptr_t)c->x[22];
    uintptr_t rx = ld_heap_pointer(c, obj, rx_off);
    if (!rx || rx == null_obj) return 0;
    uint32_t val_low = ld_heap_u32(rx, g_fsp_rx_int_val_off);
    return val_low == (uint32_t)(null_obj + 0x20u);
}

static uintptr_t ld_fsp_find_edit_ctrl(const struct ld_dart_context *c)
{
    if (!c || !g_fsp_singl_ft_off || !g_fsp_dep_off) return 0;
    uintptr_t null_obj = (uintptr_t)c->x[22];
    if (g_fsp_edit_ctrl_cid && (g_fsp_edit_ctrl_hint & 1u) && g_fsp_edit_ctrl_hint != null_obj &&
        ld_fsp_obj_cid(g_fsp_edit_ctrl_hint) == g_fsp_edit_ctrl_cid) {
        return g_fsp_edit_ctrl_hint;
    }
    uintptr_t ft = 0, map = 0;
    if (!ld_read_heap((uintptr_t)c->x[26] + 0x78u, &ft, sizeof ft) || ft < 0x100000u) return 0;
    if (!ld_read_heap(ft + g_fsp_singl_ft_off, &map, sizeof map) || !(map & 1u) || map == null_obj) return 0;
    uintptr_t data = ld_heap_pointer(c, map, 0xfu);
    if (!data || data == null_obj) return 0;
    uint32_t len_smi = 0;
    if (!ld_read_heap(data + 0xbu, &len_smi, sizeof len_smi) || (len_smi & 1u)) return 0;
    unsigned len = len_smi >> 1;
    if (len > 4096u) len = 4096u;
    static const char k_edit_key[22] = "EditModeGetxController";
    for (unsigned k = 1u; k < len; k += 2u) {
        uintptr_t key = ld_heap_pointer(c, data, 0xfu + (k - 1u) * 4u);
        if (!key || key == null_obj) continue;
        uint32_t slen = 0;
        if (!ld_read_heap(key + 7u, &slen, sizeof slen) || slen != (22u << 1)) continue;
        char buf[22];
        if (!ld_read_heap(key + 15u, buf, sizeof buf) || memcmp(buf, k_edit_key, sizeof buf) != 0) continue;
        uintptr_t val = ld_heap_pointer(c, data, 0xfu + k * 4u);
        if (!val || val == null_obj) continue;
        uintptr_t dep = ld_heap_pointer(c, val, g_fsp_dep_off);
        if (!dep || dep == null_obj) continue;
        uint32_t cid = ld_fsp_obj_cid(dep);
        if (cid >= 0x20u) {
            g_fsp_edit_ctrl_cid = cid;
            g_fsp_edit_ctrl_hint = dep;
            return dep;
        }
    }
    return 0;
}

static int ld_fsp_is_editing_or_dragging(const struct ld_dart_context *c)
{
    if (!g_fsp_edit_editing_off && !g_fsp_edit_quick_off && !g_fsp_edit_menu_off) return 0;
    uintptr_t ctrl = ld_fsp_find_edit_ctrl(c);
    if (!ctrl) return 0;
    return ld_fsp_rx_bool_is_true(c, ctrl, g_fsp_edit_editing_off) ||
           ld_fsp_rx_bool_is_true(c, ctrl, g_fsp_edit_quick_off) ||
           ld_fsp_rx_bool_is_true(c, ctrl, g_fsp_edit_menu_off);
}

/* Validate live FolderIconGetxController and configure a pure Dart tail-call to runLoadAction.
 * Zero C frames on the Dart stack -> 100% GC-safe even if runLoadAction triggers Scavenger GC. */
static int ld_fsp_route_reload(struct ld_dart_context *c, struct ld_fsp_folder *f)
{
    if (!c || !f || !g_fn_fsp_run_load || !g_fsp_predict_off) return 0;
    uintptr_t ctrl = ld_fsp_find_live_ctrl(c, f);
    if (!ctrl) return 0;
    uintptr_t null_obj = (uintptr_t)c->x[22];
    uintptr_t predict_bool = ld_heap_pointer(c, ctrl, g_fsp_predict_off);
    if (!predict_bool) predict_bool = null_obj + 0x30u; /* Dart false */

    c->x[1] = (uint64_t)ctrl;
    c->x[2] = (uint64_t)predict_bool;
    c->x[3] = (uint64_t)(null_obj + 0x30u); /* Dart false -> runLoadAction calls animReset at end */
    c->reserved = g_fn_fsp_run_load;
    return 1;
}

__attribute__((used)) static void ld_fsp_on_pointer_event(struct ld_dart_context *c)
{
    c->reserved = (uintptr_t)g_orig_fsp_handle_pointer;
    if (!c || !__atomic_load_n(&g_fsp_enabled, __ATOMIC_ACQUIRE)) return;

    uintptr_t event = (uintptr_t)c->x[2];
    uintptr_t null_obj = (uintptr_t)c->x[22];
    if (!(event & 1u) || event == null_obj) return;

    uint32_t cid = ld_fsp_obj_cid(event);
    if (!cid) return;

    int64_t pointer = 0;
    if (!ld_read_heap(event + g_fsp_ptr_off, &pointer, sizeof pointer)) return;

    uintptr_t pos = ld_heap_pointer(c, event, g_fsp_pos_off);
    double x = 0.0, y = 0.0;
    if (!pos || pos == null_obj ||
        !ld_read_heap(pos + 7u, &x, sizeof x) ||
        !ld_read_heap(pos + 0xfu, &y, sizeof y) ||
        !isfinite(x) || !isfinite(y)) {
        return;
    }

    int is_down = (cid == g_fsp_cid_down_a || cid == g_fsp_cid_down_b);
    int is_up = (cid == g_fsp_cid_up_a || cid == g_fsp_cid_up_b);
    int is_cancel = (cid == g_fsp_cid_cancel_a || cid == g_fsp_cid_cancel_b);

    if (is_down) {
        g_fsp_gest.state = LD_FSP_GEST_IDLE;
        g_fsp_expect_self_cancel_ptr = -1;
        if (__atomic_load_n(&g_fsp_folder_open, __ATOMIC_ACQUIRE)) return;
        if (__atomic_load_n(&g_ws_in_allapps_build, __ATOMIC_ACQUIRE)) return;
        if (ld_fsp_is_editing_or_dragging(c)) return;

        int idx = ld_fsp_hit_test(c, x, y);
        if (idx >= 0) {
            g_fsp_gest.state = LD_FSP_GEST_PENDING;
            g_fsp_gest.pointer = pointer;
            g_fsp_gest.folder_id = g_fsp_folders[idx].folder_id;
            g_fsp_gest.down_ns = ld_fsp_mono_ns();
            g_fsp_gest.down_x = x;
            g_fsp_gest.down_y = y;
            g_fsp_gest.last_x = x;
        }
        return;
    }

    if (g_fsp_gest.state == LD_FSP_GEST_IDLE || pointer != g_fsp_gest.pointer) return;

    /* GestureBinding.cancelPointer enqueues a synthetic PointerCancelEvent asynchronously.
     * Let that exact self-cancel pass through to Flutter so ScreenPageView cancels cleanly,
     * while keeping our own gesture LOCKED until the real PointerUpEvent arrives. */
    if (is_cancel && pointer == g_fsp_expect_self_cancel_ptr) {
        g_fsp_expect_self_cancel_ptr = -1;
        return;
    }

    if (is_up || is_cancel) {
        int was_locked = (g_fsp_gest.state == LD_FSP_GEST_LOCKED);
        int64_t fid = g_fsp_gest.folder_id;
        double dx = x - g_fsp_gest.down_x;
        g_fsp_gest.state = LD_FSP_GEST_IDLE;
        g_fsp_expect_self_cancel_ptr = -1;

        if (was_locked) {
            c->reserved = (uintptr_t)ld_fsp_return_null;
            int flipped = 0;
            int idx = ld_fsp_find_folder(fid);
            if (idx >= 0) {
                struct ld_fsp_folder *f = &g_fsp_folders[idx];
                if (is_up && fabs(dx) >= 20.0) {
                    int dir = (dx < 0.0) ? 1 : -1;
                    int next = f->current_page + dir;
                    if (next >= 0 && next < f->page_count) {
                        int prev_page = f->current_page;
                        f->current_page = next;
                        if (ld_fsp_route_reload(c, f)) {
                            if (g_fsp_anim_ready) {
                                g_fsp_anim_in_flip = 1;
                                g_fsp_anim_flip_dir = dir;
                                ld_fsp_arm_clip(fid);
                            }
                            flipped = 1;
                            ld_blog("folder_swipe_page: folder=%lld flipped page -> %d/%d (dx=%.1f)",
                                    (long long)fid, next + 1, f->page_count, dx);
                        } else {
                            f->current_page = prev_page;
                            g_fsp_anim_in_flip = 0;
                        }
                    }
                }
                if (!flipped && g_fsp_anim_ready) {
                    /* Swipe cancelled / short drag: smoothly slide back to 0.0 and fade to 1.0. */
                    uintptr_t ctrl = ld_fsp_find_live_ctrl(c, f);
                    if (ctrl) {
                        g_fsp_anim_instant = 0;
                        g_fsp_anim_dx = 0.0;
                        g_fsp_anim_alpha = 1.0;
                        g_fsp_anim_in_scope = 1;
                        c->x[1] = (uint64_t)ctrl;
                        c->reserved = g_fn_fsp_anim_normal;
                    }
                }
            }
        }
        return;
    }

    /* PointerMoveEvent (or other non-Down/Up/Cancel event for our active pointer). */
    if (g_fsp_gest.state == LD_FSP_GEST_REJECTED) return;

    double dx = x - g_fsp_gest.down_x;
    double dy = y - g_fsp_gest.down_y;
    if (g_fsp_gest.state == LD_FSP_GEST_PENDING) {
        /* Reject immediately if Launcher entered edit mode, quick-edit drag mode,
         * or opened the shortcut popup menu on this folder. */
        if (ld_fsp_is_editing_or_dragging(c)) {
            g_fsp_gest.state = LD_FSP_GEST_REJECTED;
            return;
        }
        /* Reject long-press holds (>= 260ms before crossing horizontal swipe slop)
         * so LongPressDraggable can lift and horizontally move the folder smoothly. */
        {
            int64_t now_ns = ld_fsp_mono_ns();
            if (g_fsp_gest.down_ns > 0 && now_ns > g_fsp_gest.down_ns &&
                (now_ns - g_fsp_gest.down_ns) >= 260000000LL) {
                g_fsp_gest.state = LD_FSP_GEST_REJECTED;
                return;
            }
        }
        /* Lock at 5 dp (well below Flutter's 18 dp kTouchSlop) so cancelPointer beats
         * Workspace ScreenPageView's HorizontalDragGestureRecognizer before it starts scrolling. */
        if (fabs(dy) > 8.0 && fabs(dy) > fabs(dx)) {
            g_fsp_gest.state = LD_FSP_GEST_REJECTED;
            return;
        }
        if (fabs(dx) > 5.0 && fabs(dx) > fabs(dy) * 1.25) {
            int idx = ld_fsp_find_folder(g_fsp_gest.folder_id);
            if (idx < 0 || g_fsp_folders[idx].page_count <= 1) {
                g_fsp_gest.state = LD_FSP_GEST_REJECTED;
                return;
            }
            /* Match ColorOS BigFolderTouchController: ALWAYS intercept horizontal swipes
             * on multi-page big folders even at first/last page (damped overscroll at edges,
             * never leaking to Workspace PageView). */
            g_fsp_gest.state = LD_FSP_GEST_LOCKED;
            g_fsp_gest.last_x = x;
            if (g_fsp_anim_ready) ld_fsp_arm_clip(g_fsp_gest.folder_id);
            if (g_fn_fsp_cancel_pointer) {
                g_fsp_expect_self_cancel_ptr = pointer;
                c->x[2] = (uint64_t)(pointer << 1);
                c->reserved = g_fn_fsp_cancel_pointer;
            } else {
                c->reserved = (uintptr_t)ld_fsp_return_null;
            }
        }
        return;
    }

    if (g_fsp_gest.state == LD_FSP_GEST_LOCKED) {
        c->reserved = (uintptr_t)ld_fsp_return_null;
        if (g_fsp_anim_ready && fabs(x - g_fsp_gest.last_x) >= 2.0) {
            g_fsp_gest.last_x = x;
            int idx = ld_fsp_find_folder(g_fsp_gest.folder_id);
            if (idx >= 0) {
                struct ld_fsp_folder *f = &g_fsp_folders[idx];
                uintptr_t ctrl = ld_fsp_find_live_ctrl(c, f);
                if (ctrl) {
                    int dir = (dx < 0.0) ? 1 : -1;
                    int next = f->current_page + dir;
                    double drag_dx, alpha;
                    if (next >= 0 && next < f->page_count) {
                        /* Valid page turn: full slide distance; overflow is clipped by RenderStack clip. */
                        drag_dx = dx * 0.45;
                        if (drag_dx > 40.0) drag_dx = 40.0;
                        if (drag_dx < -40.0) drag_dx = -40.0;
                        double prog = fabs(dx) / 55.0;
                        if (prog > 1.0) prog = 1.0;
                        double inv = 1.0 - prog;
                        alpha = 0.15 + 0.85 * inv * inv;
                    } else {
                        /* ColorOS boundary overscroll: 1/3 damped resistance, stay opaque. */
                        drag_dx = dx * 0.16;
                        if (drag_dx > 16.0) drag_dx = 16.0;
                        if (drag_dx < -16.0) drag_dx = -16.0;
                        alpha = 1.0;
                    }
                    g_fsp_anim_instant = 0;
                    ld_fsp_arm_clip(f->folder_id);
                    g_fsp_anim_dx = drag_dx;
                    g_fsp_anim_alpha = alpha;
                    g_fsp_anim_in_scope = 1;
                    c->x[1] = (uint64_t)ctrl;
                    c->reserved = g_fn_fsp_anim_normal;
                }
            }
        }
    }
}

LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_fsp_run_load, ld_fsp_pre_run_load, ld_fsp_post_run_load, g_orig_fsp_run_load)
LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_fsp_create_view, ld_fsp_pre_create_view, ld_fsp_post_create_view, g_orig_fsp_create_view)
LD_WS_POST_OBSERVER_GC_SAFE(repl_fsp_get_count, ld_fsp_post_get_count, g_orig_fsp_get_count)
LD_WS_POST_OBSERVER_GC_SAFE(repl_fsp_update_items_count, ld_fsp_post_update_items_count, g_orig_fsp_update_items_count)
LD_WS_POST_OBSERVER_GC_SAFE(repl_fsp_ws_screen_id, ld_fsp_post_ws_screen_id, g_orig_fsp_ws_screen_id)
LD_WS_POST_OBSERVER_GC_SAFE(repl_fsp_lws_screen_id, ld_fsp_post_lws_screen_id, g_orig_fsp_lws_screen_id)
/* GC-safe pre/post observer for _animToNormalState with optional Pass 2 tail-call
 * (when Pass 1 instant-snap sets g_fsp_anim_pass2_ctrl, tail-call g_fn_fsp_anim_normal
 * directly on the restored Dart frame with x1 = ctrl). */
LD_WS_SHADOW_OBSERVER_EX(
    repl_fsp_anim_normal,
    "adrp x1, ld_fsp_pre_anim_normal\nadd x1, x1, :lo12:ld_fsp_pre_anim_normal\n",
    ld_fsp_post_anim_normal,
    g_orig_fsp_anim_normal,
    LD_WS_GC_PUSH_BRIDGE,
    LD_WS_GC_POP_BRIDGE,
    "adrp x16, g_fsp_anim_pass2_ctrl\n"
    "add x16, x16, :lo12:g_fsp_anim_pass2_ctrl\n"
    "ldr x17, [x16]\n"
    "cbz x17, 1f\n"
    "str xzr, [x16]\n"
    "mov x1, x17\n"
    "adrp x16, g_fn_fsp_anim_normal\n"
    "ldr x16, [x16, :lo12:g_fn_fsp_anim_normal]\n"
    "br x16\n"
    "1:\n")
LD_DART_OBSERVER(repl_fsp_get_item, ld_fsp_pre_get_item, g_orig_fsp_get_item)
LD_DART_OBSERVER(repl_fsp_direct_idx, ld_fsp_pre_direct_idx, g_orig_fsp_direct_idx)
LD_DART_OBSERVER(repl_fsp_inline_idx, ld_fsp_pre_inline_idx, g_orig_fsp_inline_idx)
LD_DART_OBSERVER(repl_fsp_inline_idx2, ld_fsp_pre_inline_idx, g_orig_fsp_inline_idx2)
LD_DART_OBSERVER(repl_fsp_anim_target_x, ld_fsp_pre_anim_target_x, g_orig_fsp_anim_target_x)
LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_fsp_stack_paint, ld_fsp_pre_stack_paint, ld_fsp_post_stack_paint, g_orig_fsp_stack_paint)
LD_DART_OBSERVER(repl_fsp_clip_rect, ld_fsp_on_clip_rect, g_orig_fsp_clip_rect)
LD_DART_ROUTED_OBSERVER(repl_fsp_anim_alpha_join, ld_fsp_on_anim_alpha_join)
LD_DART_ROUTED_OBSERVER(repl_fsp_value_to, ld_fsp_on_value_to)
LD_DART_ROUTED_OBSERVER(repl_fsp_anim_reset, ld_fsp_on_anim_reset)
LD_DART_ROUTED_OBSERVER(repl_fsp_handle_pointer, ld_fsp_on_pointer_event)

static struct {
    int resolved;
    uintptr_t fns[23];
    uintptr_t direct_idx_site;
    uintptr_t inline_idx_site;
    uintptr_t inline_idx2_site;
    uintptr_t anim_tx_site;
    uintptr_t anim_a_join;
    uintptr_t clip_rect_site;
} g_fsp_sites;

/* A callable Dart entry alone does not install the observer which unwinds TLS.
 * Treat drag, reset, snap/fade, and clipping as a single optional capability. */
static int ld_fsp_animation_hooks_ready(void)
{
    return g_orig_fsp_anim_normal && g_fn_fsp_anim_normal && g_orig_fsp_anim_reset &&
           g_orig_fsp_anim_target_x && g_orig_fsp_anim_alpha_join &&
           g_fn_fsp_alpha_alloc && g_fsp_alpha_ctx_fp_off < 0 &&
           g_orig_fsp_value_to && g_fn_fsp_value_set &&
           g_orig_fsp_stack_paint && g_orig_fsp_clip_rect &&
           g_fsp_stack_clip_off && g_fsp_stack_ovf_off && g_fsp_box_size_off &&
           g_fsp_clip_none_pp_off;
}

static void ld_folder_swipe_page_install(const struct native_api *api, const ld_lib_info *lib)
{
    if (!g_home_options.folder_swipe_page_enabled) {
        __atomic_store_n(&g_fsp_enabled, 0, __ATOMIC_RELEASE);
        return;
    }
    if (g_fsp_installed || !api || !api->hook || !lib) return;
    if (!g_home_options.folder_swipe_page_present) {
        ld_blog("folder_swipe_page: skipped (targets not published)");
        return;
    }

    /* Resolve and decode all target addresses and instruction sites ONCE before
     * any api->hook() modifies machine code; re-entries reuse g_fsp_sites. */
    if (!g_fsp_sites.resolved) {
        uintptr_t fns[23] = {0};
        for (size_t i = 0; i < 20; i++) {
            if (!ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.folder_swipe_page_vaddr[i], &fns[i]) ||
                !executable_range(fns[i], g_home_options.folder_swipe_page_size[i])) {
                ld_blog("folder_swipe_page: target[%zu] invalid", i);
                return;
            }
        }
        for (size_t i = 20; i < 23; i++) {
            if (g_home_options.folder_swipe_page_vaddr[i]) {
                uintptr_t rt = 0;
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.folder_swipe_page_vaddr[i], &rt) &&
                    executable_range(rt, g_home_options.folder_swipe_page_size[i])) {
                    fns[i] = rt;
                }
            }
        }
        if (fns[20]) g_fsp_edit_editing_off = ld_fsp_decode_edit_rx_off(fns[20], g_home_options.folder_swipe_page_size[20]);
        if (fns[21]) g_fsp_edit_quick_off = ld_fsp_decode_edit_rx_off(fns[21], g_home_options.folder_swipe_page_size[21]);
        if (fns[22]) g_fsp_edit_menu_off = ld_fsp_decode_edit_rx_off(fns[22], g_home_options.folder_swipe_page_size[22]);

        unsigned model_off = 0, strat_off = 0, predict_off = 0, pos_off = 0, ptr_off = 0;
        uint32_t down_a = 0, down_b = 0, up_a = 0, up_b = 0, cancel_a = 0, cancel_b = 0;
        if (!ld_fsp_decode_run_load(fns[0], g_home_options.folder_swipe_page_size[0],
                                    fns[3], fns[11], &model_off, &strat_off) ||
            !ld_fsp_decode_load_item_icons(fns[2], g_home_options.folder_swipe_page_size[2],
                                           fns[0], &predict_off) ||
            !ld_fsp_decode_pos_off(fns[7], g_home_options.folder_swipe_page_size[7], &pos_off) ||
            !ld_fsp_decode_ptr_off(fns[8], g_home_options.folder_swipe_page_size[8], &ptr_off) ||
            !ld_fsp_decode_pointer_cids(fns[5], g_home_options.folder_swipe_page_size[5],
                                        &down_a, &down_b, &up_a, &up_b, &cancel_a, &cancel_b)) {
            ld_blog("folder_swipe_page: decode failed (model=%#x strat=%#x pred=%#x pos=%#x ptr=%#x)",
                    model_off, strat_off, predict_off, pos_off, ptr_off);
            return;
        }

        g_fsp_model_off = model_off;
        g_fsp_strat_off = strat_off;
        g_fsp_predict_off = predict_off;
        g_fsp_pos_off = pos_off;
        g_fsp_ptr_off = ptr_off;
        g_fsp_cid_down_a = down_a;
        g_fsp_cid_down_b = down_b;
        g_fsp_cid_up_a = up_a;
        g_fsp_cid_up_b = up_b;
        g_fsp_cid_cancel_a = cancel_a;
        g_fsp_cid_cancel_b = cancel_b;
        g_fn_fsp_run_load = fns[0];
        g_fn_fsp_cancel_pointer = fns[6];
        g_fn_fsp_anim_normal = fns[13];
        g_fn_fsp_value_set = fns[18];
        ld_fsp_decode_screen_id_offsets(fns[9], g_home_options.folder_swipe_page_size[9],
                                        &g_fsp_ws_list_off, &g_fsp_ws_idx_off,
                                        &g_fsp_rx_list_val_off, &g_fsp_rx_int_val_off);
        ld_fsp_decode_screen_id_offsets(fns[10], g_home_options.folder_swipe_page_size[10],
                                        &g_fsp_lws_list_off, &g_fsp_lws_idx_off,
                                        &g_fsp_rx_list_val_off, &g_fsp_rx_int_val_off);
        ld_fsp_decode_getx_singl(fns[12], g_home_options.folder_swipe_page_size[12],
                                 &g_fsp_singl_ft_off, &g_fsp_dep_off);
        ld_fsp_decode_stack_paint(fns[19], g_home_options.folder_swipe_page_size[19]);

        memcpy(g_fsp_sites.fns, fns, sizeof fns);
        g_fsp_sites.direct_idx_site = ld_fsp_find_direct_idx_site(fns[0], g_home_options.folder_swipe_page_size[0]);
        g_fsp_sites.inline_idx_site = ld_fsp_find_inline_idx_site(fns[0], g_home_options.folder_swipe_page_size[0]);
        g_fsp_sites.inline_idx2_site = ld_fsp_find_inline_idx2_site(fns[0], g_home_options.folder_swipe_page_size[0]);
        g_fsp_sites.anim_tx_site = ld_fsp_find_anim_target_x_site(fns[15], g_home_options.folder_swipe_page_size[15]);
        uintptr_t anim_a_join = 0, anim_a_alloc = 0;
        int32_t anim_a_ctx_fp = 0;
        if (ld_fsp_find_anim_alpha_sites(fns[15], g_home_options.folder_swipe_page_size[15],
                                         &anim_a_join, &anim_a_alloc, &anim_a_ctx_fp)) {
            g_fsp_sites.anim_a_join = anim_a_join;
            g_fn_fsp_alpha_alloc = anim_a_alloc;
            g_fsp_alpha_ctx_fp_off = anim_a_ctx_fp;
        }
        g_fsp_sites.clip_rect_site = ld_fsp_find_clip_rect_site(fns[19], g_home_options.folder_swipe_page_size[19]);
        g_fsp_sites.resolved = 1;
    }

    ld_fsp_size_reset_install(api,lib);
    const uintptr_t *fns = g_fsp_sites.fns;
    struct { uintptr_t fn; void *repl; void **orig; int required; } hooks[] = {
        { fns[0],  (void *)repl_fsp_run_load,           &g_orig_fsp_run_load,           1 },
        { fns[1],  (void *)repl_fsp_create_view,        &g_orig_fsp_create_view,        1 },
        { fns[3],  (void *)repl_fsp_get_count,          &g_orig_fsp_get_count,          1 },
        { fns[4],  (void *)repl_fsp_get_item,           &g_orig_fsp_get_item,           1 },
        { fns[5],  (void *)repl_fsp_handle_pointer,     &g_orig_fsp_handle_pointer,     1 },
        { fns[9],  (void *)repl_fsp_ws_screen_id,       &g_orig_fsp_ws_screen_id,       1 },
        { fns[10], (void *)repl_fsp_lws_screen_id,      &g_orig_fsp_lws_screen_id,      1 },
        { fns[11], (void *)repl_fsp_update_items_count, &g_orig_fsp_update_items_count, 1 },
        { fns[13], (void *)repl_fsp_anim_normal,        &g_orig_fsp_anim_normal,        0 },
        { fns[14], (void *)repl_fsp_anim_reset,         &g_orig_fsp_anim_reset,         0 },
        { fns[17], (void *)repl_fsp_value_to,           &g_orig_fsp_value_to,           0 },
        { fns[19], (void *)repl_fsp_stack_paint,        &g_orig_fsp_stack_paint,        0 },
    };

    int ok = 0;
    int req_total = 0, req_ok = 0;
    for (size_t i = 0; i < sizeof hooks / sizeof *hooks; i++) {
        if (hooks[i].required) req_total++;
        if (*hooks[i].orig) {
            ok++;
            if (hooks[i].required) req_ok++;
        } else if (api->hook((void *)hooks[i].fn, hooks[i].repl, hooks[i].orig) == 0 && *hooks[i].orig) {
            ld_pin_code_pages_soft(hooks[i].fn, 16u);
            ok++;
            if (hooks[i].required) req_ok++;
        }
    }
    int idx_ok = 0;
    if (g_fsp_sites.direct_idx_site) {
        req_total++;
        if (g_orig_fsp_direct_idx) {
            ok++; req_ok++; idx_ok++;
        } else if (api->hook((void *)g_fsp_sites.direct_idx_site, (void *)repl_fsp_direct_idx, &g_orig_fsp_direct_idx) == 0 &&
                   g_orig_fsp_direct_idx) {
            ld_pin_code_pages_soft(g_fsp_sites.direct_idx_site, 16u);
            ok++; req_ok++; idx_ok++;
        }
    }
    if (g_fsp_sites.inline_idx_site) {
        req_total++;
        if (g_orig_fsp_inline_idx) {
            ok++; req_ok++; idx_ok++;
        } else if (api->hook((void *)g_fsp_sites.inline_idx_site, (void *)repl_fsp_inline_idx, &g_orig_fsp_inline_idx) == 0 &&
                   g_orig_fsp_inline_idx) {
            ld_pin_code_pages_soft(g_fsp_sites.inline_idx_site, 16u);
            ok++; req_ok++; idx_ok++;
        }
    }
    if (g_fsp_sites.inline_idx2_site) {
        req_total++;
        if (g_orig_fsp_inline_idx2) {
            ok++; req_ok++; idx_ok++;
        } else if (api->hook((void *)g_fsp_sites.inline_idx2_site, (void *)repl_fsp_inline_idx2, &g_orig_fsp_inline_idx2) == 0 &&
                   g_orig_fsp_inline_idx2) {
            ld_pin_code_pages_soft(g_fsp_sites.inline_idx2_site, 16u);
            ok++; req_ok++; idx_ok++;
        }
    }
    if (g_fsp_sites.anim_tx_site) {
        if (g_orig_fsp_anim_target_x) {
            ok++;
        } else if (api->hook((void *)g_fsp_sites.anim_tx_site, (void *)repl_fsp_anim_target_x, &g_orig_fsp_anim_target_x) == 0 &&
                   g_orig_fsp_anim_target_x) {
            ld_pin_code_pages_soft(g_fsp_sites.anim_tx_site, 16u);
            ok++;
        }
    }
    if (g_fsp_sites.anim_a_join) {
        if (g_orig_fsp_anim_alpha_join) {
            ok++;
        } else if (api->hook((void *)g_fsp_sites.anim_a_join, (void *)repl_fsp_anim_alpha_join, &g_orig_fsp_anim_alpha_join) == 0 &&
                   g_orig_fsp_anim_alpha_join) {
            ld_pin_code_pages_soft(g_fsp_sites.anim_a_join, 16u);
            ok++;
        }
    }
    if (g_fsp_sites.clip_rect_site) {
        if (g_orig_fsp_clip_rect) {
            ok++;
        } else if (api->hook((void *)g_fsp_sites.clip_rect_site, (void *)repl_fsp_clip_rect, &g_orig_fsp_clip_rect) == 0 &&
                   g_orig_fsp_clip_rect) {
            ld_pin_code_pages_soft(g_fsp_sites.clip_rect_site, 16u);
            ok++;
        }
    }
    g_fsp_hooks_count = ok;
    g_fsp_core_ok = (req_ok == req_total && req_total > 0 && idx_ok > 0) ? 1 : 0;
    if (g_fsp_core_ok) {
        g_fsp_anim_ready = ld_fsp_animation_hooks_ready();
        g_fsp_installed = 1;
        __atomic_store_n(&g_fsp_enabled, 1, __ATOMIC_RELEASE);
    } else {
        __atomic_store_n(&g_fsp_enabled, 0, __ATOMIC_RELEASE);
    }
    ld_blog("folder_swipe_page: installed %d/18 hooks (core=%d/%d animation=%d model=%#x strat=%#x pred=%#x pos=%#x ptr=%#x ws=%#x/%#x rx=%#x/%#x singl=%#x/%#x edit=%#x/%#x/%#x clip=%#x/%#x/%#x/%#x crect=%p anim=%p/%p->%p)",
            ok, req_ok, req_total, g_fsp_anim_ready, g_fsp_model_off, g_fsp_strat_off, g_fsp_predict_off, g_fsp_pos_off, g_fsp_ptr_off,
            g_fsp_ws_list_off, g_fsp_ws_idx_off, g_fsp_rx_list_val_off, g_fsp_rx_int_val_off,
            g_fsp_singl_ft_off, g_fsp_dep_off,
            g_fsp_edit_editing_off, g_fsp_edit_quick_off, g_fsp_edit_menu_off,
            g_fsp_stack_clip_off, g_fsp_stack_ovf_off, g_fsp_box_size_off, g_fsp_clip_none_pp_off,
            (void *)g_fsp_sites.clip_rect_site, (void *)g_fsp_sites.anim_tx_site,
            (void *)g_fsp_sites.anim_a_join, (void *)g_fn_fsp_alpha_alloc);
}

#endif /* LD_FOLDER_SWIPE_PAGE_H */
