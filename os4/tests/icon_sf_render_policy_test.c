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
    return 0;
}
