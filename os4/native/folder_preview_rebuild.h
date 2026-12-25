#ifndef LD_FOLDER_PREVIEW_REBUILD_H
#define LD_FOLDER_PREVIEW_REBUILD_H
#include "folder_preview_inset.h"
#include <stdint.h>
#include <stddef.h>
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

static inline struct ld_fls_preview_slot *ld_fls_get_preview_slot(struct ld_fls_preview_slot *slots,unsigned count,uint32_t cid,uint32_t big_mask)
{
    struct ld_fls_preview_slot *free_slot = NULL;
    for (unsigned i = 0; i < count; i++) {
        if (slots[i].valid &&
            slots[i].cid == cid &&
            slots[i].big_mask == big_mask)
            return &slots[i];
        if (!slots[i].valid && !free_slot)
            free_slot = &slots[i];
    }
    /* Losing an applied baseline is irreversible until native rebuild.
     * Refuse a new unsupported shape rather than evicting a decorated one. */
    return free_slot;
}

static inline int ld_fls_preview_rects_match(const struct ld_folder_preview_rect *a,
        const struct ld_folder_preview_rect *b,unsigned len) {
    for(unsigned i=0;i<len;i++) if(!(fabs(a[i].x-b[i].x)<.05 && fabs(a[i].y-b[i].y)<.05 &&
        fabs(a[i].width-b[i].width)<.05 && fabs(a[i].height-b[i].height)<.05))return 0;
    return 1;
}
/* A written baseline is identified by the complete strategy key and the
 * complete local rectangle list, never just matching first/last sizes. */
static inline int ld_fls_preview_was_written(const struct ld_fls_preview_slot *slot,uint32_t cid,uint32_t mask,
        const struct ld_folder_preview_rect *cur,unsigned len) {
    return slot&&slot->valid&&slot->written_valid&&slot->cid==cid&&slot->big_mask==mask&&
        slot->len==len&&len&&len<=LD_FLS_MAX_PREVIEW_ITEMS&&ld_fls_preview_rects_match(cur,slot->written,len);
}
static inline void ld_fls_adjust_preview_rects(const struct ld_folder_preview_rect *orig,unsigned len,
        double fw,double fh,double pad0,double big_w,int is_ten_icon,double inset,int pct,
        struct ld_folder_preview_rect *adj)
{
    for (unsigned i = 0; i < len; i++) {
        adj[i] = orig[i];
        if (is_ten_icon && inset != 0.0 && pad0 > 1.0 && big_w >= 30.0) {
            struct ld_folder_preview_rect tmp;
            if (ld_inset_folder_preview(fw, fh, pad0, big_w, inset,
                                        &orig[i], &tmp)) {
                adj[i] = tmp;
            }
        }
    }

    if (pct != 100) {
        double scale = (double)pct / 100.0;
        double ref_big_w = adj[0].width;
        double mini_min_x = 1e9, mini_min_y = 1e9, mini_max_x = -1e9, mini_max_y = -1e9;
        int has_mini = 0;
        for (unsigned i = 0; i < len; i++) {
            if (adj[i].width < ref_big_w * 0.7) {
                has_mini = 1;
                if (adj[i].x < mini_min_x) mini_min_x = adj[i].x;
                if (adj[i].y < mini_min_y) mini_min_y = adj[i].y;
                if (adj[i].x + adj[i].width > mini_max_x) mini_max_x = adj[i].x + adj[i].width;
                if (adj[i].y + adj[i].height > mini_max_y) mini_max_y = adj[i].y + adj[i].height;
            }
        }
        double mini_cx = has_mini ? (mini_min_x + mini_max_x) * 0.5 : 0.0;
        double mini_cy = has_mini ? (mini_min_y + mini_max_y) * 0.5 : 0.0;
        for (unsigned i = 0; i < len; i++) {
            double nw = adj[i].width * scale;
            double nh = adj[i].height * scale;
            if (has_mini && adj[i].width < ref_big_w * 0.7) {
                double cx = adj[i].x + adj[i].width * 0.5;
                double cy = adj[i].y + adj[i].height * 0.5;
                double ncx = mini_cx + (cx - mini_cx) * scale;
                double ncy = mini_cy + (cy - mini_cy) * scale;
                adj[i].x = ncx - nw * 0.5;
                adj[i].y = ncy - nh * 0.5;
            } else {
                adj[i].x -= (nw - adj[i].width) * 0.5;
                adj[i].y -= (nh - adj[i].height) * 0.5;
            }
            adj[i].width = nw;
            adj[i].height = nh;
        }
    }

}
#endif
