#ifndef LIQUIDDOCK_FOLDER_SWIPE_ANIM_H
#define LIQUIDDOCK_FOLDER_SWIPE_ANIM_H

/* Animation observers and exact-dimension RenderStack.paint clipping for folder_swipe_page.h. */

static uint64_t ld_fsp_now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)(ts.tv_nsec / 1000000);
}

static void ld_fsp_arm_clip(int64_t folder_id)
{
    __atomic_store_n(&g_fsp_clip_folder_id, folder_id, __ATOMIC_RELAXED);
    __atomic_store_n(&g_fsp_clip_until_ms, ld_fsp_now_ms() + 1200u, __ATOMIC_RELEASE);
}

__attribute__((used)) static void ld_fsp_pre_stack_paint(struct ld_ws_ctx *c)
{
    if (!c || !g_fsp_stack_clip_off || !g_fsp_stack_ovf_off || !g_fsp_box_size_off) return;
    uintptr_t self = (uintptr_t)c->x[1];
    if (!(self & 1u) || self == (uintptr_t)c->x[22]) return;

    /* Dynamically learn Clip.hardEdge from any naturally-clipping RenderStack (once). */
    uint32_t clip_none = 0;
    if (g_fsp_clip_none_pp_off && c->x[27] > 0x100000u) {
        uint64_t cn = 0;
        if (ld_read_heap((uintptr_t)c->x[27] + g_fsp_clip_none_pp_off, &cn, sizeof cn)) {
            clip_none = (uint32_t)cn;
        }
    }
    uint32_t cur_clip = ld_heap_u32(self, g_fsp_stack_clip_off);
    if (!g_fsp_clip_hard_edge && clip_none && cur_clip && cur_clip != clip_none && (cur_clip & 1u)) {
        g_fsp_clip_hard_edge = cur_clip;
    }

    uint64_t until = __atomic_load_n(&g_fsp_clip_until_ms, __ATOMIC_ACQUIRE);
    if (!until || ld_fsp_now_ms() > until) return;

    uint32_t use_clip = g_fsp_clip_hard_edge ? g_fsp_clip_hard_edge : (clip_none ? (clip_none + 0x20u) : 0u);
    if (!use_clip || g_fsp_clip_depth >= 4) return;

    int idx = ld_fsp_find_folder(__atomic_load_n(&g_fsp_clip_folder_id, __ATOMIC_RELAXED));
    if (idx < 0) return;
    struct ld_fsp_folder *f = &g_fsp_folders[idx];
    double cw = g_hm_active_cw, ch = g_hm_active_ch;
    if (!isfinite(cw) || !isfinite(ch) || cw < 20.0 || ch < 20.0) return;
    double cell_w = (double)f->span_x * cw;
    double cell_h = (double)f->span_y * ch;

    uint32_t sp_w = ld_heap_u32(self, g_fsp_box_size_off);
    if (!(sp_w & 1u) || sp_w < 0x100000u) return;
    uintptr_t sp = (uintptr_t)sp_w + (uintptr_t)(c->x[28] << 32);
    double w = 0.0, h = 0.0;
    if (!ld_read_heap(sp + 7u, &w, sizeof w) || !ld_read_heap(sp + 0xfu, &h, sizeof h)) return;
    /* Match against the exact recorded glass box (fw, fh) for this folder's (span_x, span_y)
     * from folder_layout_sync.h / folder_size.h; fall back to cell span bounds only if unrecorded. */
    int dim_matched = 0, has_recorded = 0;
#ifdef LD_GLASS_SUPERELLIPSE_H
    int lf_n = __atomic_load_n(&g_ld_gse_lf_dim_count, __ATOMIC_ACQUIRE);
    if (lf_n > LD_GSE_LF_DIM_SLOTS) lf_n = LD_GSE_LF_DIM_SLOTS;
    for (int i = 0; i < lf_n; i++) {
        if (g_ld_gse_lf_dims[i].span_x == f->span_x &&
            g_ld_gse_lf_dims[i].span_y == f->span_y &&
            g_ld_gse_lf_dims[i].w > 10.0f && g_ld_gse_lf_dims[i].h > 10.0f) {
            has_recorded = 1;
            if (fabs(w - (double)g_ld_gse_lf_dims[i].w) < 3.0 &&
                fabs(h - (double)g_ld_gse_lf_dims[i].h) < 3.0) {
                dim_matched = 1;
            }
            break;
        }
    }
#endif
    if (has_recorded) {
        if (!dim_matched) return;
    } else {
        if (w < cell_w * 0.55 || w > cell_w * 0.92 || h < cell_h * 0.55 || h > cell_h * 0.92) return;
    }

    uint32_t orig_ovf = ld_heap_u32(self, g_fsp_stack_ovf_off);
    uint32_t dart_true = (uint32_t)((uintptr_t)c->x[22] + 0x20u);
    if (ld_dart_is_ro_addr(self + g_fsp_stack_clip_off)) return;

    double off_x = 0.0, off_y = 0.0;
    if (f->span_x == 2 && f->span_y == 1) {
        off_x = g_home_options.large_folder_2x1_bg_offset_x;
        off_y = g_home_options.large_folder_2x1_bg_offset_y;
    } else if (f->span_x == 1 && f->span_y == 2) {
        off_x = g_home_options.large_folder_1x2_bg_offset_x;
        off_y = g_home_options.large_folder_1x2_bg_offset_y;
    } else if (f->span_x == 2 && f->span_y == 2) {
        off_x = g_home_options.large_folder_2x2_bg_offset_x;
        off_y = g_home_options.large_folder_2x2_bg_offset_y;
    } else if (f->span_x == 4 && f->span_y == 2) {
        off_x = g_home_options.large_folder_4x2_bg_offset_x;
        off_y = g_home_options.large_folder_4x2_bg_offset_y;
    }
    if (!isfinite(off_x)) off_x = 0.0;
    if (!isfinite(off_y)) off_y = 0.0;
    if (off_x != 0.0) {
        double min_hx = w * 0.5 - 12.0;
        if (min_hx < 0.0) min_hx = 0.0;
        if (off_x < -min_hx) off_x = -min_hx;
        if (off_x > 40.0) off_x = 40.0;
    }
    if (off_y != 0.0) {
        double min_hy = h * 0.5 - 12.0;
        if (min_hy < 0.0) min_hy = 0.0;
        if (off_y < -min_hy) off_y = -min_hy;
        if (off_y > 40.0) off_y = 40.0;
    }

    struct ld_fsp_clip_save *sv = &g_fsp_clip_saves[g_fsp_clip_depth++];
    sv->stack_obj = self;
    sv->orig_clip = cur_clip;
    sv->orig_ovf = orig_ovf;
    sv->off_x = off_x;
    sv->off_y = off_y;
    *(uint32_t *)(self + g_fsp_stack_clip_off) = use_clip;
    *(uint32_t *)(self + g_fsp_stack_ovf_off) = dart_true;
}

/* Mid-function observer inside RenderStack.paint right after `Offset.zero & size`:
 * expand/shrink the newly allocated clip Rect symmetrically by (off_x, off_y) so
 * swiping icons clip cleanly at the offset glass background boundary. */
__attribute__((used)) static void ld_fsp_on_clip_rect(struct ld_dart_context *c)
{
    if (!c || g_fsp_clip_depth <= 0) return;
    struct ld_fsp_clip_save *sv = &g_fsp_clip_saves[g_fsp_clip_depth - 1];
    if (sv->off_x == 0.0 && sv->off_y == 0.0) return;
    uintptr_t rect = (uintptr_t)c->x[0];
    if (!(rect & 1u) || rect == (uintptr_t)c->x[22]) return;
    double ltrb[4] = {0, 0, 0, 0};
    if (!ld_read_heap(rect + 7u, ltrb, sizeof ltrb)) return;
    if (!isfinite(ltrb[0]) || !isfinite(ltrb[1]) || !isfinite(ltrb[2]) || !isfinite(ltrb[3])) return;
    ltrb[0] -= sv->off_x;
    ltrb[1] -= sv->off_y;
    ltrb[2] += sv->off_x;
    ltrb[3] += sv->off_y;
    if (!ld_dart_is_ro_addr(rect + 7u)) {
        memcpy((void *)(rect + 7u), ltrb, sizeof ltrb);
    }
}

__attribute__((used)) static void ld_fsp_post_stack_paint(struct ld_ws_ctx *c)
{
    if (!c || g_fsp_clip_depth <= 0) return;
    uintptr_t self = (uintptr_t)c->x[1];
    struct ld_fsp_clip_save *sv = &g_fsp_clip_saves[g_fsp_clip_depth - 1];
    if (sv->stack_obj != self) return;
    g_fsp_clip_depth--;
    *(uint32_t *)(self + g_fsp_stack_clip_off) = sv->orig_clip;
    *(uint32_t *)(self + g_fsp_stack_ovf_off) = sv->orig_ovf;
    sv->stack_obj = 0;
}

__attribute__((used)) static void ld_fsp_pre_anim_target_x(struct ld_dart_context *c)
{
    if (!c || !g_fsp_anim_in_scope || g_fsp_anim_dx == 0.0) return;
    double d6 = 0.0;
    memcpy(&d6, c->q[6], sizeof d6);
    if (isfinite(d6)) {
        d6 += g_fsp_anim_dx;
        memcpy(c->q[6], &d6, sizeof d6);
    }
}

/* Routed observer at the visible-icon alpha join point (0x9bf720): when we want a custom
 * opacity, route back to the native Dart Double allocator (0x9bf6a0) with d0 = g_fsp_anim_alpha
 * and x2 = [x29 + ctx_fp_off], which allocates a GC-safe Double and stores it into [x2, #0x33]
 * before falling right back to join (where g_fsp_anim_alpha_done lets it continue normally). */
__attribute__((used)) static void ld_fsp_on_anim_alpha_join(struct ld_dart_context *c)
{
    c->reserved = (uintptr_t)g_orig_fsp_anim_alpha_join;
    if (!c || !g_fsp_anim_in_scope || g_fsp_anim_alpha < 0.0 || !g_fn_fsp_alpha_alloc) return;
    if (g_fsp_anim_alpha_done) {
        g_fsp_anim_alpha_done = 0;
        return;
    }
    uint64_t ctx_obj = 0;
    if (!ld_read_heap((uintptr_t)((intptr_t)c->x[29] + g_fsp_alpha_ctx_fp_off),
                      &ctx_obj, sizeof ctx_obj) || !(ctx_obj & 1u)) {
        return;
    }
    double a = g_fsp_anim_alpha;
    if (a < 0.0) a = 0.0;
    if (a > 1.0) a = 1.0;
    g_fsp_anim_alpha_done = 1;
    c->x[2] = ctx_obj;
    memcpy(c->q[0], &a, sizeof a);
    c->reserved = g_fn_fsp_alpha_alloc;
}

__attribute__((used)) static void ld_fsp_pre_anim_normal(struct ld_ws_ctx *c)
{
    (void)c;
    g_fsp_anim_depth++;
}

__attribute__((used)) static void ld_fsp_post_anim_normal(struct ld_ws_ctx *c)
{
    (void)c;
    if (g_fsp_anim_depth > 0) g_fsp_anim_depth--;
    if (g_fsp_anim_depth == 0) {
        g_fsp_anim_in_scope = 0;
        g_fsp_anim_instant = 0;
        g_fsp_anim_alpha_done = 0;
        g_fsp_anim_dx = 0.0;
        g_fsp_anim_alpha = -1.0;
    } else {
        /* Nested instant-teleport pass finished; restore normal animated target (0.0, 1.0)
         * for the outer _animToNormalState pass that immediately follows. */
        g_fsp_anim_instant = 0;
        g_fsp_anim_alpha_done = 0;
        g_fsp_anim_dx = 0.0;
        g_fsp_anim_alpha = 1.0;
    }
}

/* Routed observer on Value.to: when g_fsp_anim_instant is set (pre-enter teleport to
 * opposite incoming edge at alpha=0), route directly to Value.set for instant apply. */
__attribute__((used)) static void ld_fsp_on_value_to(struct ld_dart_context *c)
{
    c->reserved = (uintptr_t)g_orig_fsp_value_to;
    if (!c || !g_fsp_anim_in_scope || !g_fsp_anim_instant || !g_fn_fsp_value_set) return;
    c->reserved = g_fn_fsp_value_set;
}

/* Routed observer on FolderIconGetxController._hasEmptySlotWithZeroAlpha (first BL inside
 * _animToNormalState): when g_fsp_anim_enter_slide is armed, run a nested instant-teleport
 * _animToNormalState pass that snaps all icons to (+dir * 38dp, alpha = 0.0) on the opposite
 * incoming edge; when it returns, the outer _animToNormalState immediately animates them
 * smoothly in the exact swipe direction from (+dir * 38dp, 0.0) -> (0.0, 1.0). */
__attribute__((used)) static void ld_fsp_on_has_empty_slot(struct ld_dart_context *c)
{
    c->reserved = (uintptr_t)g_orig_fsp_has_empty_slot;
    if (!c || !g_fsp_anim_enter_slide || !g_fn_fsp_anim_normal) return;
    g_fsp_anim_enter_slide = 0;
    g_fsp_anim_instant = 1;
    g_fsp_anim_dx = (double)g_fsp_anim_flip_dir * 38.0;
    g_fsp_anim_alpha = 0.15;
    g_fsp_anim_in_scope = 1;
    c->reserved = g_fn_fsp_anim_normal;
}

/* Routed observer on FolderIconGetxController.animReset (called inside runLoadAction
 * RIGHT AFTER RxList.assignAll swaps icons): arm g_fsp_anim_enter_slide and tail-call
 * _animToNormalState(ctrl) so icons enter from the opposite edge at alpha=0 and smoothly
 * slide + fade in to (0.0, 1.0). */
__attribute__((used)) static void ld_fsp_on_anim_reset(struct ld_dart_context *c)
{
    c->reserved = (uintptr_t)g_orig_fsp_anim_reset;
    if (!c || !g_fsp_anim_in_flip || !g_fn_fsp_anim_normal) return;
    g_fsp_anim_in_flip = 0;
    g_fsp_anim_enter_slide = 1;
    g_fsp_anim_instant = 0;
    g_fsp_anim_dx = 0.0;
    g_fsp_anim_alpha = 1.0;
    g_fsp_anim_in_scope = 1;
    c->reserved = g_fn_fsp_anim_normal;
}

/* Pre ShortcutsAdapter.getItem(adapter, index): shift index by page_offset inside folder load. */

#endif /* LIQUIDDOCK_FOLDER_SWIPE_ANIM_H */
