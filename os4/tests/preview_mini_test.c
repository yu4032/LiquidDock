#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "preview_motion_fixture.h"
static struct ld_preview_view two(void){
    struct ld_preview_view v={.id=117,.fw=100,.fh=100,.count=7,.direction=1,.seen=127,.normal=7|8|64,.reference_icon_dp=58};
    v.rect[0]=(struct ld_preview_rect){0,0,40,40};v.rect[1]=(struct ld_preview_rect){50,0,40,40};v.rect[2]=(struct ld_preview_rect){0,50,40,40};
    for(unsigned i=0;i<4;i++)v.rect[3+i]=(struct ld_preview_rect){50+(i&1)*20,50+(i>>1)*20,17,17};
    return v;
}
static struct ld_preview_view four(void){
    struct ld_preview_view v={.id=1,.fw=393,.fh=170,.count=13,.direction=1,.seen=8191,.normal=8191,.reference_icon_dp=58};
    for(unsigned i=0;i<9;i++)v.rect[i]=(struct ld_preview_rect){(i%5)*78,(i/5)*84,70,70};
    for(unsigned i=0;i<4;i++)v.rect[9+i]=(struct ld_preview_rect){312+(i&1)*36,84+(i>>1)*36,32,32};
    return v;
}
static float unpack_origin(uint32_t word,int high){int16_t bit=(int16_t)(word>>(high?16:0));return bit*(2.0f/32767.0f);}
int main(void){
    struct ld_preview_view v=two();struct ld_preview_mini mini;struct ld_preview_lattice main;uint32_t src,packed[8];
    assert(ld_preview_encode(&v,v.direction,100,100,&main));assert(main.mask==7);
    assert(ld_preview_encode_mini(&v,&mini,&src));assert(src==(8|64)&&mini.mask==9);
    assert(fabsf(mini.origin[0]-.585f)<1e-6f&&fabsf(mini.pitch[1]-.2f)<1e-6f);
    assert(ld_preview_pack_compact(&main,&mini,packed));assert(packed[4]==7&&((packed[3]>>10)&15u)==9);
    assert((packed[3]&31u)==1&&((packed[3]>>5)&31u)==1);
    assert(fabsf(unpack_origin(packed[5],0)-mini.origin[0])<.0001f);
    v.direction=2;assert(ld_preview_encode_mini(&v,&mini,&src));assert(mini.mask==6);
    v=two();v.rect[6].w=40;v.rect[6].h=40;assert(!ld_preview_encode_mini(&v,&mini,&src)); /* special promoted-full */
    v=two();v.rect[6].x+=3;assert(!ld_preview_encode_mini(&v,&mini,&src)); /* nonuniform */
    v=four();assert(ld_preview_encode(&v,v.direction,393,170,&main));assert(ld_preview_encode_mini(&v,&mini,&src));assert(mini.mask==15&&src==(15u<<9));
    assert(ld_preview_pack_compact(&main,&mini,packed));
    mini.origin[0]=1.25f;assert(ld_preview_pack_compact(&main,&mini,packed));assert(fabsf(unpack_origin(packed[5],0)-1.25f)<.0001f);
    mini.origin[0]=2.1f;assert(!ld_preview_pack_compact(&main,&mini,packed));
    struct ld_preview_motion_item item;ld_preview_motion_begin(v.id,10);
    for(unsigned i=0;i<9;i++)assert(ld_preview_motion_observe(v.id,10,1,i,-16,0,1,1,.5));
    assert(ld_preview_motion_build(&v,10,58,&item)==LD_PREVIEW_MOTION_VALID&&item.mini.mask==0);
    for(unsigned i=9;i<13;i++)assert(ld_preview_motion_observe(v.id,10,1,i,-15.5,0,1,1,.5));
    assert(ld_preview_motion_build(&v,10,58,&item)==LD_PREVIEW_MOTION_VALID&&item.mini.mask==15);
    assert(ld_preview_encode_mini(&v,&mini,NULL));assert(fabsf(item.mini.origin[0]-(mini.origin[0]-15.5f/393.0f))<.0001f);
    assert(ld_preview_pack_compact(&item.lattice,&item.mini,packed));assert(packed[3]>>16==32768);
    assert(ld_preview_motion_observe(v.id,10,2,9,-15.5,0,1,1,.7));
    assert(ld_preview_motion_build(&v,10,58,&item)==LD_PREVIEW_MOTION_VALID&&item.mini.mask==0);
    /* Capture publishes the raw mini/masks and base lattice atomically with
     * the semantic generation. Refresh direction, occupancy and geometry;
     * compare the cached motion packet with the original direct encoder. */
    __atomic_store_n(&g_preview_lattice_enabled,1,__ATOMIC_RELEASE);
    uint64_t prior=0;
    for(unsigned pass=0;pass<4;pass++){
        struct ld_preview_view page=four(),snapshot;
        page.id=501;page.actual_build=1;page.direction=pass&1?2:1;
        if(pass>=2)page.normal&=~(1u<<10);
        if(pass==3)page.rect[12].x+=3; /* malformed mini grid must not persist */
        struct ld_preview_lattice base;float ref=0;
        assert(ld_preview_lattice_publish(&page));
        assert(ld_preview_lattice_capture(page.id,&snapshot,&base,&ref)&&snapshot.generation>prior);
        prior=snapshot.generation;
        struct ld_preview_mini raw;uint32_t small=0;
        ld_preview_encode_mini(&page,&raw,&small);
        assert(snapshot.motion.normal_slots==ld_preview_motion_normal_slots(&page));
        assert(snapshot.motion.mini_slots==small&&!memcmp(&raw,&snapshot.motion.mini,sizeof raw));
        struct ld_preview_child_identity child;
        for(unsigned i=0;i<page.count;i++){
            unsigned included=!!((snapshot.motion.normal_slots|small)&(1u<<i));
            assert(ld_preview_lattice_child(page.id,i,&child)==(int)included);
            if(included)assert(child.generation==prior&&child.direction==page.direction&&
                               child.item_id==page.item_id[i]&&child.count==page.count);
        }
        assert(!ld_preview_lattice_child(page.id,32,&child));
        ld_preview_motion_begin(page.id,prior);
        for(unsigned i=0;i<page.count;i++)
            assert(ld_preview_motion_observe(page.id,prior,1,i,-8,0,1,1,.5));
        struct ld_preview_motion_item a,b;
        assert(ld_preview_motion_build(&page,prior,ref,&a)==LD_PREVIEW_MOTION_VALID);
        assert(ld_preview_motion_build_from_layout(&snapshot,prior,ref,&base,&snapshot.motion,&b)==LD_PREVIEW_MOTION_VALID);
        assert(!memcmp(&a,&b,sizeof a));
    }
    puts("preview mini tests passed");return 0;
}
