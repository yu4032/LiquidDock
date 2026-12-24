#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "../native/preview_motion.h"
static struct ld_preview_view fixture(int64_t id){
    struct ld_preview_view v={.id=id,.fw=100,.fh=100,.count=3,.direction=1,.seen=7,.normal=7,
        .rect={{0,0,20,20},{25,0,20,20},{50,0,8,8}}};return v;
}
static struct ld_preview_motion_item make_item(struct ld_preview_view *v,uint64_t gen,double dx,double alpha){
    struct ld_preview_motion_item x;ld_preview_motion_begin(v->id,gen);
    assert(ld_preview_motion_observe(v->id,gen,1,0,dx,0,1,1,alpha));
    assert(ld_preview_motion_observe(v->id,gen,1,1,dx,0,1,1,alpha));
    assert(ld_preview_motion_build(v,gen,48,&x)==LD_PREVIEW_MOTION_VALID);return x;
}
int main(void){
    struct ld_preview_view v=fixture(11);
    assert(ld_preview_motion_normal_slots(&v)==3);
    struct ld_preview_motion_item old=make_item(&v,1,-16,.25),newer=make_item(&v,2,16,.75),x;
    assert(old.valid&&old.id==11&&old.layout_generation==1&&old.reference_dp==48);
    assert(fabs(old.lattice.origin[0]+.06)<1e-6&&fabs(newer.lattice.origin[0]-.26)<1e-6);
    assert((old.lattice.dims&65535u)==0x102&&old.lattice.mask==3);
    assert((old.lattice.dims>>16)==16384&&(newer.lattice.dims>>16)==49151);
    assert(ld_preview_motion_build(&v,1,48,&x)==LD_PREVIEW_MOTION_INVALID);
    ld_preview_motion_begin(v.id,3);
    assert(!ld_preview_motion_observe(v.id,2,1,0,1,0,1,1,1));
    assert(!ld_preview_motion_observe(v.id,3,1,32,1,0,1,1,1));
    assert(ld_preview_motion_observe(v.id,3,1,0,1,0,1,1,1));
    assert(ld_preview_motion_build(&v,3,48,&x)==LD_PREVIEW_MOTION_INVALID);
    assert(!ld_preview_motion_observe(v.id,3,1,1,1,0,1,1,NAN));
    assert(ld_preview_motion_build(&v,3,48,&x)==LD_PREVIEW_MOTION_INVALID);
    ld_preview_motion_begin(v.id,4);
    assert(ld_preview_motion_observe(v.id,4,1,0,1,0,1,1,.5));
    assert(ld_preview_motion_observe(v.id,4,1,1,1.126,0,1,1,.5));
    assert(ld_preview_motion_build(&v,4,48,&x)==LD_PREVIEW_MOTION_INVALID);
    ld_preview_motion_begin(v.id,5);
    assert(ld_preview_motion_observe(v.id,5,1,0,1,0,1,1,.5));
    assert(ld_preview_motion_observe(v.id,5,1,1,1,0,1,1,.505));
    assert(ld_preview_motion_build(&v,5,48,&x)==LD_PREVIEW_MOTION_INVALID);
    ld_preview_motion_begin(v.id,6);
    assert(!ld_preview_motion_observe(v.id,6,1,0,65,0,1,1,.5));
    assert(!ld_preview_motion_observe(v.id,6,1,1,0,0,1.001,1,.5));
    assert(ld_preview_motion_build(&v,6,48,&x)==LD_PREVIEW_MOTION_INVALID);
    ld_preview_motion_begin(v.id,7);
    assert(!ld_preview_motion_observe(v.id,7,1,0,0,.2,1,1,.5));
    assert(!ld_preview_motion_observe(v.id,7,1,1,0,0,1,1,1.01));
    assert(ld_preview_motion_build(&v,7,48,&x)==LD_PREVIEW_MOTION_INVALID);
    const struct ld_preview_motion_item invalid=x;
    x=make_item(&v,8,0,1.001);assert((x.lattice.dims>>16)==65535u);
    v.direction=2;x=make_item(&v,9,-16,1);assert(fabs(x.lattice.origin[0]-.49)<1e-6);
    ld_preview_motion_begin(v.id,20);
    assert(ld_preview_motion_observe(v.id,20,1,0,0,0,1,1,.2));
    assert(ld_preview_motion_observe(v.id,20,1,1,0,0,1,1,.2));
    assert(ld_preview_motion_build(&v,20,48,&x)==LD_PREVIEW_MOTION_VALID);
    assert(ld_preview_motion_observe(v.id,20,2,0,0,0,1,1,.2));
    assert(ld_preview_motion_build(&v,20,48,&x)==LD_PREVIEW_MOTION_VALID);
    assert(!ld_preview_motion_observe(v.id,20,2,0,1,0,1,1,.2));
    assert(ld_preview_motion_build(&v,20,48,&x)==LD_PREVIEW_MOTION_INVALID);
    assert(ld_preview_motion_observe(v.id,20,3,0,0,0,1,1,.2));
    assert(!ld_preview_motion_observe(v.id,20,2,0,3,0,1,1,.2));
    assert(ld_preview_motion_build(&v,20,48,&x)==LD_PREVIEW_MOTION_VALID);
    ld_preview_motion_begin(v.id,19);
    assert(ld_preview_motion_build(&v,20,48,&x)==LD_PREVIEW_MOTION_VALID);
    assert(ld_preview_motion_build(&v,19,48,&x)==LD_PREVIEW_MOTION_INVALID);
    assert(!ld_preview_motion_observe(v.id,20,0,0,0,0,1,1,1));
    struct ld_preview_scene_packet p={.generation=100,.count=1,.item={old}},q={.generation=200,.count=1,.item={newer}},r;
    const uintptr_t t1=0x1000u,t2=0x1008u,root=0x2000u;
    assert(ld_preview_scene_store(t1,root,&p));assert(ld_preview_scene_store(t2,root,&q));
    assert(ld_preview_scene_lookup(t2,root,&r)&&ld_preview_scene_item(&r,11,&x)==LD_PREVIEW_MOTION_VALID&&x.layout_generation==2);
    assert(ld_preview_scene_lookup(t1,root,&r)&&ld_preview_scene_item(&r,11,&x)==LD_PREVIEW_MOTION_VALID&&x.layout_generation==1);
    assert(!ld_preview_scene_lookup(t1,root+8,&r));
    assert(!ld_preview_scene_store(t1,root,NULL));assert(!ld_preview_scene_lookup(t1,root,&r));
    assert(ld_preview_scene_lookup(t2,root,&r));
    q.generation=201;q.item[0]=invalid;assert(ld_preview_scene_store(t2,root+8,&q));
    assert(!ld_preview_scene_lookup(t2,root,&r));assert(ld_preview_scene_lookup(t2,root+8,&r));
    assert(ld_preview_scene_item(&r,11,&x)==LD_PREVIEW_MOTION_INVALID);assert(ld_preview_scene_item(&r,12,&x)==LD_PREVIEW_MOTION_UNKNOWN);
    const uintptr_t f1=0x3000u,f2=0x3008u,f3=0x3010u;
    assert(ld_preview_clone_store(f1,&old));assert(ld_preview_clone_store(f2,&newer));
    assert(ld_preview_clone_lookup(f2,11,&x)==LD_PREVIEW_MOTION_VALID&&x.layout_generation==2);
    assert(ld_preview_clone_lookup(f1,11,&x)==LD_PREVIEW_MOTION_VALID&&x.layout_generation==1);
    assert(ld_preview_clone_lookup(f1,99,&x)==LD_PREVIEW_MOTION_UNKNOWN);
    assert(ld_preview_clone_copy(f1,f3));ld_preview_clone_erase(f1);
    assert(ld_preview_clone_lookup(f1,11,&x)==LD_PREVIEW_MOTION_UNKNOWN);
    assert(ld_preview_clone_lookup(f3,11,&x)==LD_PREVIEW_MOTION_VALID&&x.layout_generation==1);
    assert(!ld_preview_clone_copy(f1,f3));assert(ld_preview_clone_lookup(f3,11,&x)==LD_PREVIEW_MOTION_UNKNOWN);
    assert(ld_preview_clone_store(f1,&invalid));assert(ld_preview_clone_lookup(f1,11,&x)==LD_PREVIEW_MOTION_INVALID);
    assert(ld_preview_clone_copy(f1,f3));assert(ld_preview_clone_lookup(f3,11,&x)==LD_PREVIEW_MOTION_INVALID);
    assert(!ld_preview_clone_copy(0,f3));assert(ld_preview_clone_lookup(f3,11,&x)==LD_PREVIEW_MOTION_UNKNOWN);
    ld_preview_clone_erase(f1);ld_preview_clone_erase(f2);ld_preview_clone_erase(f3);ld_preview_scene_erase(t2);
    struct ld_preview_scene_packet z={.generation=1000,.count=1,.item={old}};
    for(unsigned i=0;i<LD_PREVIEW_SCENES+1;i++){z.generation=1000+i;assert(ld_preview_scene_store(0x10000+8*i,root,&z));}
    assert(!ld_preview_scene_lookup(0x10000,root,&r));
    assert(ld_preview_scene_lookup(0x10008,root,&r)&&r.generation==1001&&r.item[0].layout_generation==1);
    assert(ld_preview_scene_lookup(0x10000+8*LD_PREVIEW_SCENES,root,&r)&&r.generation==1000+LD_PREVIEW_SCENES);
    for(unsigned i=0;i<LD_PREVIEW_SCENES+1;i++)ld_preview_scene_erase(0x10000+8*i);
    puts("preview motion tests passed");return 0;
}
