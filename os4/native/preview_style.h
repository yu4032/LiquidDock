#ifndef LD_PREVIEW_STYLE_H
#define LD_PREVIEW_STYLE_H
/* Style for the existing single-parent preview lens. No child filter, extra
 * texture or extra samples. Source widths are ordinary icon material physical
 * pixels, converted to the actual child geometry with its measured reference. */
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "icon_paint_scale.h"
#define LD_PREVIEW_STYLE_CONTINUOUS 64u
struct ld_preview_icon_material {
    float radius,edge,highlight,lens,reach,front,opposite,outline,backlit,lx,ly;
    float shadow_radius,shadow_offset,shadow_follow,shadow_rgba[4];
    unsigned continuous;
};
/* std140 scalar layout at UBO 0x164..0x17f. 0x160 belongs to the engine.
 * Geometry/optics: two unsigned 11.5 physical-pixel components each.
 * Shadow RGBA8; radius / signed Y offset (12-bit, 1/8 physical px),
 * followed by UNORM8 directional light-follow. Widths are bounded before
 * packing. Light: 10-bit front/opposite in [0,4], highlight in [0,3].
 * Outline: unsigned 8.8 physical-pixel width, 16-bit unorm strength.
 * Direction: two 16-bit unorm values mapping [-1,1]. */
struct ld_preview_icon_style {
    uint32_t geometry,optics,shadow_rgba,shadow_params,light,outline,direction;
};
_Static_assert(sizeof(struct ld_preview_icon_style)==28u,"child style UBO ABI");
static inline float ld_preview_style_clamp(float value,float lo,float hi) {
    return isfinite(value)?fmaxf(lo,fminf(hi,value)):lo;
}
static inline unsigned ld_preview_style_quant(float x,float hi,unsigned max) {
    return (unsigned)floorf(ld_preview_style_clamp(x,0,hi)*(float)max/hi+.5f);
}
static inline uint32_t ld_preview_style_px_pair(float x,float y) {
    unsigned a=(unsigned)floorf(ld_preview_style_clamp(x,0,2047.96875f)*32.0f);
    unsigned b=(unsigned)floorf(ld_preview_style_clamp(y,0,2047.96875f)*32.0f);
    return a|(b<<16);
}
static inline float ld_preview_style_radius(struct ld_preview_icon_style s){return (float)(s.geometry&65535u)/32.0f;}
static inline float ld_preview_style_edge(struct ld_preview_icon_style s){return (float)(s.geometry>>16)/32.0f;}
static inline float ld_preview_style_lens(struct ld_preview_icon_style s){return (float)(s.optics&65535u)/32.0f;}
static inline float ld_preview_style_reach(struct ld_preview_icon_style s){return (float)(s.optics>>16)/32.0f;}
static inline float ld_preview_style_shadow_radius(uint32_t p){return (float)(p&4095u)/8.0f;}
static inline float ld_preview_style_shadow_offset(uint32_t p){int t=(int)((p>>12)&4095u);return (float)(t>=2048?t-4096:t)/8.0f;}
static inline float ld_preview_style_shadow_follow(uint32_t p){return (float)(p>>24)/255.0f;}
static inline float ld_preview_style_outline(uint32_t packed){return (float)(packed&65535u)/256.0f;}
static inline float ld_preview_style_backlit(uint32_t packed){return (float)(packed>>16)/65535.0f;}
static inline float ld_preview_style_front(uint32_t packed){return (float)(packed&1023u)*(4.0f/1023.0f);}
static inline float ld_preview_style_opposite(uint32_t packed){return (float)((packed>>10)&1023u)*(4.0f/1023.0f);}
static inline float ld_preview_style_highlight(uint32_t packed){return (float)((packed>>20)&1023u)*(3.0f/1023.0f);}
static inline float ld_preview_style_light_coord(uint32_t packed,unsigned axis) {
    return (float)((packed>>(axis?16u:0u))&65535u)*(2.0f/65535.0f)-1.0f;
}
/* GridConfig stores the unscaled ordinary workspace icon logical size.
 * Mirror its verified non-Dock size scaling and native glass background
 * delta; no reference is fabricated when the actual scalar is missing. */
static inline float ld_preview_style_reference_px(float dp,float density,
        int use_ws_scale,int ws_percent,float glass_delta_dp) {
    if(!isfinite(dp)||dp<5||dp>256||!isfinite(density)||density<=.1f||
       !isfinite(glass_delta_dp))return 0;
    if(!use_ws_scale||ws_percent<70||ws_percent>130)ws_percent=100;
    float base=dp*(float)ws_percent/100.0f;
    float actual=base*(float)ld_icon_paint_scale(base,base,glass_delta_dp,1.0);
    return isfinite(actual)&&actual>=5&&actual<=512?actual*density:0;
}
static inline int ld_preview_style_make(float child_px,float reference_px,
        const struct ld_preview_icon_material *m,struct ld_preview_icon_style *o) {
    if(!o) return 0;
    memset(o,0,sizeof *o);
    if(!m||!isfinite(child_px)||child_px<=4||child_px>4096)return 0;
    int measured=isfinite(reference_px)&&reference_px>=5&&reference_px<=4096;
    float ratio=measured?child_px/reference_px:0;
    float highlight=ld_preview_style_clamp(m->highlight,.5f,3.0f);
    float normal_radius=ld_preview_style_clamp(m->radius,0,4096);
    float normal_edge=ld_preview_style_clamp(m->edge,0,4096);
    if(normal_edge<=0)normal_edge=ld_preview_style_clamp(6.0f*highlight,3.0f,18.0f);
    float normal_lens=ld_preview_style_clamp(m->lens,0,4096);
    float normal_reach=ld_preview_style_clamp(m->reach,0,4096);
    float normal_outline=ld_preview_style_clamp(m->outline,0,4096);
    float backlit=ld_preview_style_clamp(m->backlit,0,1);
    float stroke,radius,edge,lens,reach;
    if(measured) {
        radius=normal_radius>0?fminf(normal_radius*ratio,child_px*.5f):child_px*.21f;
        edge=fminf(normal_edge*ratio,child_px*.18f);
        /* Match ordinary icons: refraction displacement is bounded by .85
         * of the full glass dimension, not the much narrower shadow support. */
        lens=fminf(normal_lens*ratio,child_px*.85f);
        reach=fminf(normal_reach*ratio,child_px*.49f);
        stroke=fminf(normal_outline*ratio,child_px*.08f);
    } else {
        /* No guessed normal icon size. Preserve the visible lens with a
         * bounded child-relative fallback. Configured absolute values remain
         * ceilings, so reducing a setting still reduces the tiny lens. */
        radius=normal_radius>0?fminf(normal_radius,child_px*.21f):child_px*.21f;
        edge=fminf(normal_edge,child_px*.035f);
        reach=fminf(normal_reach,child_px*.18f);
        /* Scale the displacement by the same real reach ratio without
         * inventing a normal icon size. Zero reach means no lens. */
        lens=fminf(normal_reach>0?normal_lens*(reach/normal_reach):0.0f,child_px*.85f);
        stroke=fminf(normal_outline,child_px*.025f);
    }
    o->geometry=ld_preview_style_px_pair(radius,edge);
    o->optics=ld_preview_style_px_pair(lens,reach);
    /* A bounded support (< half the actual child dimension) permits the
     * shader to resolve the nearest occupied cell even beside sparse slots.
     * Preserve configured tint and enablement; never reuse parent shadow. */
    float normal_shadow=ld_preview_style_clamp(m->shadow_radius,0,4096);
    float sh=measured?fminf(normal_shadow*ratio,child_px*.16f):fminf(normal_shadow,child_px*.06f);
    float offset=ld_preview_style_clamp(m->shadow_offset,-4096,4096);
    float offset_cap=child_px*(measured?.10f:.04f);
    offset=ld_preview_style_clamp(measured?offset*ratio:offset,-offset_cap,offset_cap);
    unsigned sr=(unsigned)floorf(fminf(sh,511.875f)*8.f);
    int sy=(int)(ld_preview_style_clamp(offset,-256,255.875f)*8.f);
    unsigned sa=ld_preview_style_quant(m->shadow_rgba[3],1,255);
    if(sr&&sa) {
        for(unsigned i=0;i<4;i++)o->shadow_rgba|=ld_preview_style_quant(m->shadow_rgba[i],1,255)<<(8*i);
        o->shadow_params=sr|(((uint32_t)sy&4095u)<<12)|(ld_preview_style_quant(m->shadow_follow,1,255)<<24);
    }
    o->light=ld_preview_style_quant(m->front,4,1023u) |
        (ld_preview_style_quant(m->opposite,4,1023u)<<10) |
        (ld_preview_style_quant(highlight,3,1023u)<<20);
    if(backlit>0 && stroke>0) {
        unsigned width=(unsigned)floorf(fminf(stroke,255.996f)*256.0f+.5f);
        o->outline=width|(ld_preview_style_quant(backlit,1,65535u)<<16);
    }
    float lx=ld_preview_style_clamp(m->lx,-1,1),ly=ld_preview_style_clamp(m->ly,-1,1);
    if(!isfinite(m->lx)||!isfinite(m->ly))lx=ly=0;
    o->direction=ld_preview_style_quant(lx+1,2,65535u)|
        (ld_preview_style_quant(ly+1,2,65535u)<<16);
    return 1;
}
#endif
