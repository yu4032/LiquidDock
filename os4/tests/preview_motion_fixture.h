#ifndef LD_PREVIEW_MOTION_FIXTURE_H
#define LD_PREVIEW_MOTION_FIXTURE_H
#include "../native/preview_motion.h"
/* Direct reference path for synthetic, unpublished geometry in motion tests. */
static inline enum ld_preview_motion_status ld_preview_motion_build(const struct ld_preview_view *v,uint64_t gen,
        float ref,struct ld_preview_motion_item *out){
    struct ld_preview_motion_shape shape=ld_preview_motion_shape_make(v);
    struct ld_preview_lattice grid;
    int fit=v&&ld_preview_encode(v,(int)v->direction,(float)v->fw,(float)v->fh,&grid);
    return ld_preview_motion_build_from_layout(v,gen,ref,fit?&grid:NULL,&shape,out);
}
#endif
