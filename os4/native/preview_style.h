#ifndef LD_PREVIEW_STYLE_H
#define LD_PREVIEW_STYLE_H
/* Style for the existing single-parent preview lens. No child filter, extra
 * texture or extra samples. Source widths are ordinary icon material physical
 * pixels, converted to the actual child geometry with its measured reference. */
#include <math.h>
#include <stdint.h>
#include <string.h>
#define LD_PREVIEW_STYLE_CONTINUOUS 64u
struct ld_preview_icon_material {
    float radius,edge,highlight,lens,reach,front,opposite,outline,backlit,lx,ly;
    unsigned continuous;
};
/* std140 scalar layout at UBO 0x164..0x17f. 0x160 belongs to the engine.
 * Light: 10-bit front/opposite in [0,4], highlight in [0,3].
 * Outline: unsigned 8.8 physical-pixel width, 16-bit unorm strength.
 * Direction: two 16-bit unorm values mapping [-1,1]. */
struct ld_preview_icon_style {
    float radius,edge,lens,reach;
    uint32_t light,outline,direction;
};
_Static_assert(sizeof(struct ld_preview_icon_style)==28u,"child style UBO ABI");
static inline float ld_preview_style_clamp(float value,float lo,float hi) {
    return isfinite(value)?fmaxf(lo,fminf(hi,value)):lo;
}
static inline unsigned ld_preview_style_quant(float x,float hi,unsigned max) {
    return (unsigned)floorf(ld_preview_style_clamp(x,0,hi)*(float)max/hi+.5f);
}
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
    float actual=dp*(float)ws_percent/100.0f+2.0f*glass_delta_dp;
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
    float stroke;
    if(measured) {
        o->radius=normal_radius>0?fminf(normal_radius*ratio,child_px*.5f):child_px*.21f;
        o->edge=fminf(normal_edge*ratio,child_px*.18f);
        o->lens=fminf(normal_lens*ratio,child_px*.16f);
        o->reach=fminf(normal_reach*ratio,child_px*.49f);
        stroke=fminf(normal_outline*ratio,child_px*.08f);
    } else {
        /* No guessed normal icon size. Preserve the visible lens with a
         * bounded child-relative fallback. Configured absolute values remain
         * ceilings, so reducing a setting still reduces the tiny lens. */
        o->radius=normal_radius>0?fminf(normal_radius,child_px*.21f):child_px*.21f;
        o->edge=fminf(normal_edge,child_px*.035f);
        o->lens=fminf(normal_lens,child_px*.16f);
        o->reach=fminf(normal_reach,child_px*.18f);
        stroke=fminf(normal_outline,child_px*.025f);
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
