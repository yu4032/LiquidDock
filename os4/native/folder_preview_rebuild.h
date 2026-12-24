#ifndef LD_FOLDER_PREVIEW_REBUILD_H
#define LD_FOLDER_PREVIEW_REBUILD_H
#include "folder_preview_inset.h"
static inline int ld_fls_preview_rects_match(const struct ld_folder_preview_rect *a,
        const struct ld_folder_preview_rect *b,unsigned len) {
    for(unsigned i=0;i<len;i++) if(!(fabs(a[i].x-b[i].x)<.05 && fabs(a[i].y-b[i].y)<.05 &&
        fabs(a[i].width-b[i].width)<.05 && fabs(a[i].height-b[i].height)<.05))return 0;
    return 1;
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
