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
        (float[]){1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},3008,1880));
    assert(!ld_rf_render_full_root(screen,(float[]){1,0,3008,1880},
        (float[]){1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1},3008,1880));
    assert(!ld_rf_render_full_root(screen,(float[]){0,0,3008,1880},
        (float[]){1,0,0,0,0,1,0,0,0,0,1,0,1,0,0,1},3008,1880));
    float identity[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    assert(ld_rf_render_full_root(4,(float[]){0,0,3008,1880},identity,3008,1880));
    assert(!ld_rf_render_full_root(4,(float[]){0,0,3008,1880},identity,1880,3008));
    assert(!ld_rf_render_full_root(0,(float[]){0,0,3008,1880},identity,3008,1880));
    /* 1383 rotated Vulkan root: logical display 3008x1880, pre-rotated
     * texture 1880x3008; only the exact full quarter-turn is admitted. */
    float vp[4]={0,0,3008,1880};
    float rot270[16]={0,-1,0,0,1,0,0,0,0,0,1,0,0,3008,0,1};
    struct ld_rf_root_map map;
    assert(ld_rf_root_map_init(4,vp,rot270,1880,3008,1,&map));
    assert(map.width==3008 && map.height==1880);
    assert(!ld_rf_root_map_init(4,vp,rot270,1880,3008,0,&map));
    assert(!ld_rf_root_map_init(4,vp,rot270,3008,1880,1,&map));
    assert(!ld_rf_root_map_init(4,(float[]){0,0,3007,1880},rot270,1880,3008,1,&map));
    assert(ld_rf_root_map_init(4,vp,rot270,1880,3008,1,&map));
    float rotated_clip[16]={0,-3,0,0,3,0,0,0,0,0,1,0,50,2968,0,1};
    assert(ld_rf_render_map_clip(&map,(float[]){10,20,70,80},rotated_clip,&r));
    assert(r.cx==160 && r.cy==200 && r.w==180 && r.h==180);
    rotated_clip[1]=3; assert(!ld_rf_render_map_clip(&map,(float[]){10,20,70,80},rotated_clip,&r));
    float rot90[16]={0,1,0,0,-1,0,0,0,0,0,1,0,1880,0,0,1};
    assert(ld_rf_root_map_init(4,vp,rot90,1880,3008,1,&map));
    assert(ld_rf_render_map_clip(&map,(float[]){10,20,70,80},
        (float[]){0,3,0,0,-3,0,0,0,0,0,1,0,1830,40,0,1},&r));
    assert(r.cx==160 && r.cy==200);
    float rot180[16]={-1,0,0,0,0,-1,0,0,0,0,1,0,3008,1880,0,1};
    assert(ld_rf_root_map_init(4,vp,rot180,3008,1880,1,&map));
    assert(ld_rf_render_map_clip(&map,(float[]){10,20,70,80},
        (float[]){-3,0,0,0,0,-3,0,0,0,0,1,0,2968,1830,0,1},&r));
    assert(r.cx==160 && r.cy==200);
    rot180[13]+=1;assert(!ld_rf_root_map_init(4,vp,rot180,3008,1880,1,&map));
    rot90[0]=.1f;assert(!ld_rf_root_map_init(4,vp,rot90,1880,3008,1,&map));
    uintptr_t target_memory[8]={0},texture[6]={0},vtable[6]={0};
    target_memory[0]=(uintptr_t)texture;
    ((unsigned char*)target_memory)[0x38]=1;
    texture[0]=(uintptr_t)vtable; texture[4]=3008;texture[5]=1880;vtable[5]=0x100000;
    unsigned w,h;
    assert(ld_rf_target_extent(target_memory,0x100000,&w,&h)&&w==3008&&h==1880);
    assert(!ld_rf_target_extent(target_memory,0x100001,&w,&h));
    texture[4]=0;assert(!ld_rf_target_extent(target_memory,0x100000,&w,&h));
    struct ld_rf_render_guard g={0};
    ld_rf_render_begin(&g,8); assert(ld_rf_render_candidate(&g)); assert(!ld_rf_render_candidate(&g));
    ld_rf_render_end(&g);ld_rf_render_begin(&g,8);assert(!ld_rf_render_candidate(&g));
    ld_rf_render_end(&g);ld_rf_render_begin(&g,9);assert(ld_rf_render_candidate(&g));
    /* Flying draw geometry + scissor transform across all 4 Vulkan pre-rotations. */
    struct ld_rf_flying_draw fd;
    const double cx=1000,cy=600,nw=240,nh=240,ew=160,eh=160;
    const float off_px=6.0f,pad_px=20.0f,donor_cr=36.0f;
    /* Expected logical quad: body = 240 + 2*6*(240/160) = 258, quad = 258 + 40 = 298 */
    const float exp_qw=298.0f,exp_qx=(float)(cx-exp_qw*0.5),exp_qy=(float)(cy-exp_qw*0.5);
    /* quarter 0: identity, 3008x1880 */
    assert(ld_rf_root_map_init(4,vp,identity,3008,1880,1,&map));
    assert(ld_rf_compute_flying_draw(&map,cx,cy,nw,nh,ew,eh,off_px,pad_px,donor_cr,3008,1880,&fd));
    assert(fabsf(fd.quad_alt[0]-exp_qx)<1e-3f && fabsf(fd.quad_alt[1]-exp_qy)<1e-3f);
    assert(fabsf(fd.quad_alt[2]-exp_qw)<1e-3f && fabsf(fd.quad_alt[3]-exp_qw)<1e-3f);
    assert(fabsf(fd.cr_px-donor_cr*1.5f)<1e-3f);
    assert((int32_t)fd.sc_lt==851 && (int32_t)(fd.sc_lt>>32)==451);
    assert((int32_t)fd.sc_rb==1149 && (int32_t)(fd.sc_rb>>32)==749);
    /* quarter 1: rot90, physical 1880x3008: px = 1880 - y, py = x */
    rot90[0]=0.0f;
    assert(ld_rf_root_map_init(4,vp,rot90,1880,3008,1,&map));
    assert(ld_rf_compute_flying_draw(&map,cx,cy,nw,nh,ew,eh,off_px,pad_px,donor_cr,1880,3008,&fd));
    assert((int32_t)fd.sc_lt==1880-749 && (int32_t)(fd.sc_lt>>32)==851);
    assert((int32_t)fd.sc_rb==1880-451 && (int32_t)(fd.sc_rb>>32)==1149);
    /* quarter 2: rot180, physical 3008x1880: px = 3008 - x, py = 1880 - y */
    rot180[13]-=1.0f;
    assert(ld_rf_root_map_init(4,vp,rot180,3008,1880,1,&map));
    assert(ld_rf_compute_flying_draw(&map,cx,cy,nw,nh,ew,eh,off_px,pad_px,donor_cr,3008,1880,&fd));
    assert((int32_t)fd.sc_lt==3008-1149 && (int32_t)(fd.sc_lt>>32)==1880-749);
    assert((int32_t)fd.sc_rb==3008-851  && (int32_t)(fd.sc_rb>>32)==1880-451);
    /* quarter 3: rot270, physical 1880x3008: px = y, py = 3008 - x */
    assert(ld_rf_root_map_init(4,vp,rot270,1880,3008,1,&map));
    assert(ld_rf_compute_flying_draw(&map,cx,cy,nw,nh,ew,eh,off_px,pad_px,donor_cr,1880,3008,&fd));
    assert((int32_t)fd.sc_lt==451 && (int32_t)(fd.sc_lt>>32)==3008-1149);
    assert((int32_t)fd.sc_rb==749 && (int32_t)(fd.sc_rb>>32)==3008-851);
    /* Mismatched physical extent must be rejected */
    assert(!ld_rf_compute_flying_draw(&map,cx,cy,nw,nh,ew,eh,off_px,pad_px,donor_cr,3008,1880,&fd));
    return 0;
}
