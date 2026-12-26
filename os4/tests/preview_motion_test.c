#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <time.h>
#include <sched.h>
#include "preview_motion_fixture.h"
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

struct contention_job {
    unsigned path,started,done; const struct ld_preview_view *view;
    uintptr_t key,root;
    uint64_t generation; int result;
};
static void *read_contended(void *opaque){
    struct contention_job *j=opaque;struct ld_preview_motion_item x;struct ld_preview_scene_packet p;
    __atomic_store_n(&j->started,1u,__ATOMIC_RELEASE);
    if(j->path==0)j->result=ld_preview_clone_lookup(j->key,j->view->id,&x);
    else if(j->path==1)j->result=ld_preview_scene_lookup(j->key,j->root,&p);
    else j->result=ld_preview_motion_build(j->view,j->generation,48,&x);
    __atomic_store_n(&j->done,1u,__ATOMIC_RELEASE);return NULL;
}
static void test_wait_for_bounded_snapshot(pthread_mutex_t *lock,struct contention_job *j,int expected){
    pthread_t reader;pthread_mutex_lock(lock);
    assert(!pthread_create(&reader,NULL,read_contended,j));
    while(!__atomic_load_n(&j->started,__ATOMIC_ACQUIRE))sched_yield();
    /* Give the reader a scheduling opportunity while the POD writer holds
     * the mutex. Old trylock would immediately report UNKNOWN/INVALID. */
    const struct timespec t={0,20000000};nanosleep(&t,NULL);
    assert(!__atomic_load_n(&j->done,__ATOMIC_ACQUIRE));
    pthread_mutex_unlock(lock);assert(!pthread_join(reader,NULL));assert(j->result==expected);
}
static void test_clone_collision_and_contention(struct ld_preview_view *v){
    struct ld_preview_motion_item a=make_item(v,21,-8,.25),b=make_item(v,22,8,.75),x;
    uintptr_t keys[9]={UINT64_C(0xb4000073848aeca8),UINT64_C(0xb4000073848e94e8)};
    assert(ld_preview_motion_address_hash(keys[0],LD_PREVIEW_CLONES)==ld_preview_motion_address_hash(keys[1],LD_PREVIEW_CLONES));
    for(unsigned i=2;i<9;i++){keys[i]=keys[i-1]+8;while(ld_preview_motion_address_hash(keys[i],LD_PREVIEW_CLONES)!=ld_preview_motion_address_hash(keys[0],LD_PREVIEW_CLONES))keys[i]+=8;}
    assert(ld_preview_clone_store(keys[0],&a)&&ld_preview_clone_copy(keys[0],keys[1]));
    for(unsigned i=2;i<8;i++)assert(ld_preview_clone_store(keys[i],&b));
    assert(!ld_preview_clone_store(keys[8],&b));
    for(unsigned i=0;i<8;i++)assert(ld_preview_clone_lookup(keys[i],v->id,&x)==LD_PREVIEW_MOTION_VALID&&x.layout_generation==(i<2?21:22));
    ld_preview_clone_erase(keys[4]);assert(ld_preview_clone_store(keys[8],&b));
    assert(!ld_preview_clone_lookup(keys[4],v->id,&x));
    assert(ld_preview_clone_lookup(keys[8],v->id,&x)==LD_PREVIEW_MOTION_VALID&&x.layout_generation==22);
    struct contention_job c={.path=0,.view=v,.key=keys[1]};
    test_wait_for_bounded_snapshot(&ld_preview_clone_lock,&c,LD_PREVIEW_MOTION_VALID);
    struct ld_preview_scene_packet p={.generation=41,.count=1,.item={b}};
    assert(ld_preview_scene_store(0x9500,0x9600,&p));
    c=(struct contention_job){.path=1,.view=v,.key=0x9500,.root=0x9600};
    test_wait_for_bounded_snapshot(&ld_preview_scene_lock,&c,1);
    c=(struct contention_job){.path=2,.view=v,.generation=22};
    test_wait_for_bounded_snapshot(&ld_preview_motion_lock,&c,LD_PREVIEW_MOTION_VALID);
    ld_preview_scene_erase(0x9500);
    for(unsigned i=0;i<9;i++)ld_preview_clone_erase(keys[i]);
}


static void test_pose_collision(void){
    struct ld_preview_view a=fixture(1),b=fixture(65);
    assert(ld_preview_motion_pose_index(a.id)==ld_preview_motion_pose_index(b.id));
    struct ld_preview_motion_item a0=make_item(&a,101,-10,.3),b0=make_item(&b,102,10,.7),x;
    assert(ld_preview_motion_build(&a,101,48,&x)==LD_PREVIEW_MOTION_VALID&&x.lattice.dims==a0.lattice.dims);
    assert(ld_preview_motion_build(&b,102,48,&x)==LD_PREVIEW_MOTION_VALID&&x.lattice.dims==b0.lattice.dims);
    __atomic_store_n(&g_preview_lattice_enabled,1,__ATOMIC_RELEASE);
    ld_preview_motion_track(a.id,100);
    for(int64_t id=129;id<=257;id+=64){b=fixture(id);(void)make_item(&b,(uint64_t)id,0,.5);}
    assert(ld_preview_motion_build(&a,101,48,&x)==LD_PREVIEW_MOTION_VALID);
    b=fixture(65);assert(ld_preview_motion_build(&b,102,48,&x)==LD_PREVIEW_MOTION_INVALID);
    for(int64_t id=129;id<=257;id+=64)ld_preview_motion_track(id,100);
    ld_preview_motion_begin(321,321);
    assert(!ld_preview_motion_observe(321,321,1,0,0,0,1,1,1));
    assert(ld_preview_motion_build(&a,101,48,&x)==LD_PREVIEW_MOTION_VALID);
    for(int64_t id=129;id<=257;id+=64){b=fixture(id);assert(ld_preview_motion_build(&b,(uint64_t)id,48,&x)==LD_PREVIEW_MOTION_VALID);}
    for(unsigned i=0;i<LD_PREVIEW_ARM_SLOTS;i++)ld_preview_motion_untrack(i);
}

/* The raster snapshot carries count live items; unused capacity is not a
 * transfer payload. Check both key reuse and shrinking an existing scene. */
static void test_live_packet_prefix(void){
    struct ld_preview_scene_packet p={.generation=123,.count=2},out;
    struct ld_preview_motion_item x;
    p.item[0]=(struct ld_preview_motion_item){.id=17,.layout_generation=8,.valid=1};
    p.item[1]=(struct ld_preview_motion_item){.id=19,.layout_generation=7,.valid=0};
    assert(ld_preview_scene_store(0x4100,0x4200,&p));
    assert(ld_preview_scene_lookup(0x4100,0x4200,&out)&&out.count==2);
    assert(ld_preview_scene_item(&out,19,&x)==LD_PREVIEW_MOTION_INVALID);
    p.count=1;++p.generation;
    assert(ld_preview_scene_store(0x4100,0x4208,&p));
    memset(&out,0xa5,sizeof out);
    assert(!ld_preview_scene_lookup(0x4100,0x4200,&out));
    assert(ld_preview_scene_lookup(0x4100,0x4208,&out)&&out.count==1);
    assert(ld_preview_scene_item(&out,17,&x)==LD_PREVIEW_MOTION_VALID);
    assert(ld_preview_scene_item(&out,19,&x)==LD_PREVIEW_MOTION_UNKNOWN);
    for(size_t i=sizeof out.item[0];i<sizeof out.item;i++)
        assert(((const unsigned char *)out.item)[i]==0xa5);
    p.count=LD_PREVIEW_MOTION_ITEMS+1u;
    assert(!ld_preview_scene_store(0x4100,0x4208,&p));
    assert(!ld_preview_scene_lookup(0x4100,0x4208,&out));
}

int main(void){
    test_live_packet_prefix();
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
    test_clone_collision_and_contention(&v);
    test_pose_collision();
    puts("preview motion tests passed");return 0;
}
