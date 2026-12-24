#ifndef LD_ICON_SF_RENDER_POLICY_H
#define LD_ICON_SF_RENDER_POLICY_H
#include <stdint.h>
#include <math.h>
#include <string.h>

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
/* 1383 RenderToTarget reads target+0x38 (present color attachment), then
 * texture pointer at target+0 and the vtable+0x28 GetSize() slot. Both
 * TextureGLES/VK implement this leaf as ldp x8,x1,[x0,#0x20];mov x0,x8;ret.
 * After verifying the leaf address in the live vtable, read the exact same
 * immutable dimensions; never invoke C++ methods or retain texture pointers. */
static inline int ld_rf_target_extent(const void *target,uintptr_t getsize,
                                       unsigned *w,unsigned *h) {
    if(!target || !getsize || ((uintptr_t)target&7u)) return 0;
    const unsigned char *t=target;
    uintptr_t texture=0,vtable=0,fn=0;
    if(t[0x38]!=1) return 0;
    memcpy(&texture,t,sizeof texture);
    if(texture<4096 || (texture&7u)) return 0;
    memcpy(&vtable,(const void*)texture,sizeof vtable);
    if(vtable<4096 || (vtable&7u)) return 0;
    memcpy(&fn,(const void*)(vtable+0x28),sizeof fn);
    if(fn!=getsize) return 0;
    int64_t size[2];
    memcpy(size,(const void*)(texture+0x20),sizeof size);
    if(size[0]<=0 || size[0]>65535 || size[1]<=0 || size[1]>65535) return 0;
    *w=(unsigned)size[0]; *h=(unsigned)size[1];
    return 1;
}
/* Vulkan pre-rotation maps the requested logical display viewport to the
 * swapchain's actual texture extent. Store only the proven inverse isometry. */
struct ld_rf_root_map {
    unsigned width,height,quarter;
    float a,b,c,d,tx,ty;
};
enum ld_rf_root_map_result {
    LD_RF_MAP_OK=0, LD_RF_MAP_INVALID, LD_RF_MAP_DISPLAY, LD_RF_MAP_EXTENT, LD_RF_MAP_MATRIX
};
static inline enum ld_rf_root_map_result ld_rf_root_map_validate(
                                     uint64_t screen,const float rect[4],const float m[16],
                                     unsigned texture_w,unsigned texture_h,int allow_rotation,
                                     struct ld_rf_root_map *out) {
    unsigned rot=screen&255u,fw=(screen>>16)&65535u,fh=(screen>>32)&65535u;
    if(!out || !rect || !m || !texture_w || !texture_h || texture_w>65535u ||
       texture_h>65535u || rot<1 || rot>4 || rect[0]!=0 || rect[1]!=0 ||
       !(rect[2]>0 && rect[2]<=65535 && rect[3]>0 && rect[3]<=65535)) return LD_RF_MAP_INVALID;
    unsigned w=(unsigned)rect[2],h=(unsigned)rect[3];
    if(rect[2]!=(float)w || rect[3]!=(float)h) return LD_RF_MAP_INVALID;
    if((fw||fh)&&(fw!=w||fh!=h)) return LD_RF_MAP_DISPLAY;
    /* Exact matrices emitted by the attested Vulkan AcquireFrame callback.
     * Every unlisted entry must be zero except the homogeneous/Z diagonal.
     * Translation maps all four logical corners to physical texture corners. */
    static const float linear[4][4]={{1,0,0,1},{0,1,-1,0},{-1,0,0,-1},{0,-1,1,0}};
    int has_extent=0;
    for(unsigned q=0;q<(allow_rotation?4u:1u);q++) {
        unsigned pw=(q&1)?h:w,ph=(q&1)?w:h;
        if(pw!=texture_w || ph!=texture_h) continue;
        has_extent=1;
        float expect[16]={0};
        expect[0]=linear[q][0];expect[1]=linear[q][1];
        expect[4]=linear[q][2];expect[5]=linear[q][3];expect[10]=expect[15]=1;
        expect[12]=(q==1||q==2)?(float)texture_w:0;
        expect[13]=(q==2||q==3)?(float)texture_h:0;
        unsigned k=0;for(;k<16;k++) if(m[k]!=expect[k]) break;
        if(k!=16) continue;
        *out=(struct ld_rf_root_map){w,h,q,m[0],m[1],m[4],m[5],m[12],m[13]};
        return LD_RF_MAP_OK;
    }
    return has_extent?LD_RF_MAP_MATRIX:LD_RF_MAP_EXTENT;
}
static inline int ld_rf_root_map_init(uint64_t screen,const float rect[4],const float m[16],
                                     unsigned texture_w,unsigned texture_h,int allow_rotation,
                                     struct ld_rf_root_map *out) {
    return ld_rf_root_map_validate(screen,rect,m,texture_w,texture_h,allow_rotation,out)==LD_RF_MAP_OK;
}
static inline int ld_rf_render_full_root(uint64_t screen,const float rect[4],const float m[16],
                                        unsigned w,unsigned h) {
    struct ld_rf_root_map map;
    return ld_rf_root_map_init(screen,rect,m,w,h,0,&map);
}
static inline int ld_rf_render_map_clip(const struct ld_rf_root_map *root,const float rect[4],
                                        const float physical[16],struct ld_rf_render_rect *out) {
    if(!root->quarter) return ld_rf_render_transform(rect,physical,out);
    /* R is an orthogonal signed permutation: R^-1 = R^T. Remove only
     * the already-attested root transform, retaining local clip transforms.
     * Mirrored, skewed, projected or locally rotated icon draws still fail
     * the ordinary logical-icon transform classifier below. */
    float m[16];memcpy(m,physical,sizeof m);
    for(unsigned col=0;col<4;col++) {
        float x=physical[4*col],y=physical[4*col+1];
        if(col==3) {x-=root->tx;y-=root->ty;}
        m[4*col]=root->a*x+root->b*y;
        m[4*col+1]=root->c*x+root->d*y;
    }
    return ld_rf_render_transform(rect,m,out);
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
