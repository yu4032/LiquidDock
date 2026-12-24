#include <assert.h>
#include <math.h>
#include <stdint.h>
#include "icon_sf_render_policy.h"
int main(void) {
    float rect[4]={10,20,70,80};
    float m[16]={3,0,0,0,0,3,0,0,0,0,1,0,40,50,0,1};
    struct ld_rf_render_rect r={0};
    assert(ld_rf_render_transform(rect,m,&r));
    assert(r.cx==160 && r.cy==200 && r.w==180 && r.h==180);
    struct ld_rf_render_rect target={160,200,182,182};
    assert(ld_rf_render_match(r,target));
    target.cx+=100; assert(!ld_rf_render_match(r,target));
    target.cx-=100; target.w=80; assert(!ld_rf_render_match(r,target));
    m[1]=.01f; assert(!ld_rf_render_transform(rect,m,&r));
    m[1]=0;m[15]=0;assert(!ld_rf_render_transform(rect,m,&r));
    m[15]=1;rect[2]=NAN;assert(!ld_rf_render_transform(rect,m,&r));
    uint64_t screen=UINT64_C(1880)<<32|UINT64_C(3008)<<16|1;
    assert(ld_rf_render_full_root(screen,(float[]){0,0,3008,1880},
        (float[]){1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1}));
    assert(!ld_rf_render_full_root(screen,(float[]){1,0,3008,1880},
        (float[]){1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1}));
    assert(!ld_rf_render_full_root(screen,(float[]){0,0,3008,1880},
        (float[]){1,0,0,0,0,1,0,0,0,0,1,0,1,0,0,1}));
    struct ld_rf_render_guard g={0};
    ld_rf_render_begin(&g,8); assert(ld_rf_render_candidate(&g)); assert(!ld_rf_render_candidate(&g));
    ld_rf_render_end(&g);ld_rf_render_begin(&g,8);assert(!ld_rf_render_candidate(&g));
    ld_rf_render_end(&g);ld_rf_render_begin(&g,9);assert(ld_rf_render_candidate(&g));
    return 0;
}
