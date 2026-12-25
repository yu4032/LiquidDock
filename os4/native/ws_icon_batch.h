#ifndef LD_WS_ICON_BATCH_H
#define LD_WS_ICON_BATCH_H
/* 1383 frame-owned background-only AllApps capture policy.
 * The previous-frame bounds are navigation hints, not retained textures.
 * A native cache entry is seeded only by the FIRST exact AllApps draw of a
 * verified root render, and only when the preceding measured icon footprint
 * predicts a useful sharing cohort. The actual current capture/hit still
 * must pass native containment and generation checks. */
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "icon_exterior_clip.h"
#define LD_WS_BATCH_RATE ((int32_t)0x804c4401u)
#define LD_WS_BATCH_RESULT_BYTES 168u
struct ld_ws_batch_bounds {struct ld_icon_clip_rect union_rect;float native_area;unsigned n;};
struct ld_ws_batch_hint {struct ld_ws_batch_bounds bounds;unsigned w,h;uint64_t screen;};
struct ld_ws_batch_frame {
    void *canvas;
    const void *context;
    unsigned w,h;
    uint64_t screen;
    struct ld_ws_batch_bounds observed;
    struct ld_ws_batch_hint prior;
    struct ld_icon_clip_rect captured;
    uint8_t key[32];
    uint32_t material[8];
    float linear[4],current_linear[4];
    unsigned draws,seeded,attempted,hits,rejected,compose;
};
static __thread struct ld_ws_batch_frame *g_ld_ws_batch_frame __attribute__((unused));
static __thread struct ld_ws_batch_hint g_ld_ws_batch_hint __attribute__((unused));
static uintptr_t g_ld_ws_batch_engine_base __attribute__((unused));
static inline float ld_ws_batch_area(struct ld_icon_clip_rect r){
    return ld_icon_rect_ok(r)?(r.r-r.l)*(r.b-r.t):0.f;
}
static inline struct ld_icon_clip_rect ld_ws_batch_union(struct ld_icon_clip_rect a,struct ld_icon_clip_rect b){
    if(!ld_icon_rect_ok(a))return b;
    return (struct ld_icon_clip_rect){fminf(a.l,b.l),fminf(a.t,b.t),fmaxf(a.r,b.r),fmaxf(a.b,b.b)};
}
static inline struct ld_icon_clip_rect ld_ws_batch_pad(struct ld_icon_clip_rect r,unsigned w,unsigned h){
    /* Native negative-rate acquisition extends the requested rectangle
     * by 64 pixels and rounds its capture to a 64-pixel lattice. */
    return (struct ld_icon_clip_rect){
        fmaxf(0.f,floorf((r.l-64.f)/64.f)*64.f),fmaxf(0.f,floorf((r.t-64.f)/64.f)*64.f),
        fminf((float)w,ceilf((r.r+64.f)/64.f)*64.f),fminf((float)h,ceilf((r.b+64.f)/64.f)*64.f)};
}
static inline int ld_ws_batch_observe(struct ld_ws_batch_frame *f,struct ld_icon_clip_rect r){
    if(!f||!ld_icon_rect_contains((struct ld_icon_clip_rect){0,0,(float)f->w,(float)f->h},r,0.75f))return 0;
    f->observed.union_rect=ld_ws_batch_union(f->observed.union_rect,r);
    f->observed.native_area+=ld_ws_batch_area(ld_ws_batch_pad(r,f->w,f->h));
    ++f->observed.n;return 1;
}
static inline int ld_ws_batch_plan(const struct ld_ws_batch_frame *f,struct ld_icon_clip_rect first,
                                  struct ld_icon_clip_rect *out){
    if(!f||!out||f->prior.w!=f->w||f->prior.h!=f->h||f->prior.screen!=f->screen||
       f->prior.bounds.n<6||!ld_icon_rect_ok(first)||!ld_icon_rect_ok(f->prior.bounds.union_rect))return 0;
    struct ld_icon_clip_rect union_rect=ld_ws_batch_union(first,f->prior.bounds.union_rect);
    struct ld_icon_clip_rect padded=ld_ws_batch_pad(union_rect,f->w,f->h);
    /* At most twice the predicted independent pixel footprint, to trade
     * bounded additional pixel work for many fewer actual render passes.
     * Limit transient full-quality texture area. No fixed icon positions. */
    float area=ld_ws_batch_area(padded);
    if(!(area>0.f&&area<=4194304.f&&area<=2.f*f->prior.bounds.native_area))return 0;
    *out=union_rect;return 1;
}
static inline int ld_ws_batch_can_hit(const struct ld_ws_batch_frame *f,struct ld_icon_clip_rect r){
    return f&&f->seeded&&ld_icon_rect_contains(f->captured,ld_ws_batch_pad(r,f->w,f->h),.75f);
}
#endif
