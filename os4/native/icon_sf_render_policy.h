#ifndef LD_ICON_SF_RENDER_POLICY_H
#define LD_ICON_SF_RENDER_POLICY_H
#include <stdint.h>
#include <math.h>

/* Root framebuffer pixels only. Refuse projected, rotated, skewed and mirrored
 * clip transforms rather than fitting a guessed bounding box. */
struct ld_rf_render_rect { double cx,cy,w,h; };
static inline int ld_rf_render_transform(const float r[4], const float m[16],
                                          struct ld_rf_render_rect *o) {
    for (unsigned i=0;i<4;i++) if (!isfinite(r[i])) return 0;
    for (unsigned i=0;i<16;i++) if (!isfinite(m[i])) return 0;
    if (!(r[2]>r[0] && r[3]>r[1] && m[0]>0 && m[5]>0 &&
          m[0]<=16 && m[5]<=16 && fabsf(m[0]-m[5])<.02f &&
          fabsf(m[10]-1)<.0001f && fabsf(m[15]-1)<.0001f)) return 0;
    const unsigned zero[]={1,2,3,4,6,7,8,9,11,14};
    for (unsigned i=0;i<sizeof zero/sizeof zero[0];i++)
        if (fabsf(m[zero[i]])>.0001f) return 0;
    *o=(struct ld_rf_render_rect){
        .cx=(r[0]+(r[2]-r[0])*.5)*m[0]+m[12],
        .cy=(r[1]+(r[3]-r[1])*.5)*m[5]+m[13],
        .w=(r[2]-r[0])*m[0],.h=(r[3]-r[1])*m[5]};
    return o->w>0 && o->h>0 && isfinite(o->cx) && isfinite(o->cy) &&
        isfinite(o->w) && isfinite(o->h);
}
/* The vendor bitmap and the glass may differ in size; the centers must still
 * coincide within a tight physical-pixel neighborhood. Never match on size
 * alone, and refuse non-square/oversized destination geometries here. */
static inline int ld_rf_render_match(struct ld_rf_render_rect r,
                                      struct ld_rf_render_rect t) {
    if (!isfinite(t.cx)||!isfinite(t.cy)||!isfinite(t.w)||!isfinite(t.h)||
        !(t.w>=16 && t.h>=16 && t.w<=512 && t.h<=512 &&
          r.w>=16 && r.h>=16 && t.w/t.h>=.75 && t.w/t.h<=1.333 &&
          r.w/r.h>=.75 && r.w/r.h<=1.333)) return 0;
    double center=fmin(12.0,fmin(t.w,t.h)*.08);
    return fabs(r.cx-t.cx)<=center && fabs(r.cy-t.cy)<=center &&
           fabs(r.w-t.w)<=t.w*.25 && fabs(r.h-t.h)<=t.h*.25;
}
static inline int ld_rf_render_full_root(uint64_t screen,const float rect[4],const float m[16]) {
    unsigned rot=screen&0xffu,w=(screen>>16)&0xffffu,h=(screen>>32)&0xffffu;
    if (!w || !h || rot<1 || rot>4 || !rect || !m) return 0;
    if (rect[0]!=0 || rect[1]!=0 || rect[2]!=(float)w || rect[3]!=(float)h) return 0;
    for(unsigned i=0;i<16;i++) if(m[i]!=(i%5==0?1.0f:0.0f)) return 0;
    return 1;
}
struct ld_rf_render_guard { uint64_t epoch; unsigned hits,ambiguous; };
static inline void ld_rf_render_begin(struct ld_rf_render_guard *g,uint64_t epoch) {
    if (g->epoch!=epoch) {g->epoch=epoch;g->ambiguous=0;}
    g->hits=0;
}
static inline int ld_rf_render_candidate(struct ld_rf_render_guard *g) {
    if (!g->epoch || g->ambiguous) return 0;
    if (g->hits++) {g->ambiguous=1;return 0;}
    return 1;
}
static inline void ld_rf_render_end(struct ld_rf_render_guard *g) {(void)g;}
#endif
