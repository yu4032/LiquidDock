#include "preview_lattice.h"
#include <assert.h>
#include <time.h>
/* Status3 in CI269 briefly blanked both previously valid stationary
 * folders. A busy snapshot lock must not be interpreted as no geometry. */
static pthread_mutex_t read_test_lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t read_test_cv=PTHREAD_COND_INITIALIZER;
static int read_started,read_done,read_ok;
static void *read_while_publishing(void *unused){
    (void)unused;struct ld_preview_lattice l;float ref=0;
    pthread_mutex_lock(&read_test_lock);read_started=1;pthread_cond_broadcast(&read_test_cv);pthread_mutex_unlock(&read_test_lock);
    int ok=ld_preview_lattice_get_with_reference(1,400,180,&l,&ref);
    pthread_mutex_lock(&read_test_lock);read_ok=ok&&ref==72.f;read_done=1;pthread_cond_broadcast(&read_test_cv);pthread_mutex_unlock(&read_test_lock);
    return NULL;
}
static void test_busy_lock_is_not_missing(void){
    pthread_t reader;
    pthread_mutex_lock(&g_preview_views_lock);
    assert(!pthread_create(&reader,NULL,read_while_publishing,NULL));
    pthread_mutex_lock(&read_test_lock);while(!read_started)pthread_cond_wait(&read_test_cv,&read_test_lock);
    struct timespec until;clock_gettime(CLOCK_REALTIME,&until);until.tv_nsec+=100000000;
    if(until.tv_nsec>=1000000000){until.tv_sec++;until.tv_nsec-=1000000000;}
    while(!read_done&&pthread_cond_timedwait(&read_test_cv,&read_test_lock,&until)==0){}
    assert(!read_done); /* a live snapshot must not prematurely disappear */
    pthread_mutex_unlock(&read_test_lock);pthread_mutex_unlock(&g_preview_views_lock);
    assert(!pthread_join(reader,NULL));assert(read_ok);
}

/* Two independently observed models may share a model-ID hash. A subsequent
 * page publish or clear must not erase the other model's actual snapshot. */
static void test_model_collision(void){
    struct ld_preview_view a={.id=1,.fw=100,.fh=100,.count=1,.seen=1,.normal=1,.direction=1,.actual_build=1,
        .rect={{10,10,40,40}},.item_id={10001}};
    struct ld_preview_view b=a;b.id=65;b.item_id[0]=20001;b.rect[0].x=20;
    assert(ld_preview_slot(a.id)==ld_preview_slot(b.id));
    assert(ld_preview_lattice_publish(&a)&&ld_preview_lattice_publish(&b));
    struct ld_preview_lattice l;struct ld_preview_view v;float ref;
    assert(ld_preview_lattice_capture(a.id,&v,&l,&ref)&&v.item_id[0]==10001);
    uint64_t gen=v.generation;
    assert(ld_preview_lattice_capture(b.id,&v,&l,&ref)&&v.item_id[0]==20001);
    b.rect[0].x=30;assert(ld_preview_lattice_publish(&b));
    assert(ld_preview_lattice_capture(a.id,&v,&l,&ref)&&v.generation==gen&&v.rect[0].x==10);
    ld_preview_lattice_reset(b.id);assert(!ld_preview_lattice_capture(b.id,&v,&l,&ref));
    assert(ld_preview_lattice_capture(a.id,&v,&l,&ref)&&v.item_id[0]==10001);
    /* At capacity replace only the oldest untracked snapshot; never
     * invalidate the four active model identities to admit a fifth. */
    ld_preview_motion_track(a.id,100);
    for(int64_t id=65;id<=257;id+=64){b=a;b.id=id;b.item_id[0]=id+9000;assert(ld_preview_lattice_publish(&b));}
    assert(ld_preview_lattice_capture(a.id,&v,&l,&ref)&&v.generation==gen);
    assert(!ld_preview_lattice_capture(65,&v,&l,&ref));
    for(int64_t id=129;id<=257;id+=64)ld_preview_motion_track(id,100);
    b.id=321;assert(!ld_preview_lattice_publish(&b)&&!ld_preview_lattice_capture(321,&v,&l,&ref));
    assert(ld_preview_lattice_capture(a.id,&v,&l,&ref));
    for(int64_t id=129;id<=257;id+=64)assert(ld_preview_lattice_capture(id,&v,&l,&ref)&&v.id==id);
    for(unsigned i=0;i<LD_PREVIEW_ARM_SLOTS;i++)ld_preview_motion_untrack(i);
    for(int64_t id=1;id<=321;id+=64)ld_preview_lattice_reset(id);
}

int main(void) {
    assert(ld_preview_direction_result(0x1001,0x1021)==2);
    assert(ld_preview_direction_result(0x1001,0x1031)==1);
    assert(ld_preview_direction_result(0x1001,0x1001)==0);
    struct ld_preview_view v={.id=1,.fw=400,.fh=180,.ph=26,.pv=27,.count=6,.seen=63,.normal=63};
    v.rect[0]=(struct ld_preview_rect){36,37,50,50};
    v.rect[1]=(struct ld_preview_rect){116,37,50,50};
    v.rect[2]=(struct ld_preview_rect){196,37,50,50};
    v.rect[3]=(struct ld_preview_rect){36,117,50,50};
    v.rect[4]=(struct ld_preview_rect){196,117,50,50};
    v.rect[5]=(struct ld_preview_rect){290,120,20,20};
    v.item_id[0]=1001; v.item_id[1]=1002; v.item_id[2]=1003;
    v.item_id[3]=1004; v.item_id[4]=1005; v.item_id[5]=1006;
    struct ld_preview_lattice l;
    assert(ld_preview_encode(&v,1,400,180,&l) && l.dims==0x203 && l.mask==0x2f);
    assert(ld_preview_encode(&v,2,400,180,&l) && l.mask==0x2f);
    assert(!ld_preview_encode(&v,0,400,180,&l));
    assert(!ld_preview_encode(&v,1,401,180,&l));
    v.direction=1;v.reference_icon_dp=72.f;
    __atomic_store_n(&g_preview_lattice_enabled,1,__ATOMIC_RELEASE);
    assert(ld_preview_lattice_publish(&v));
    assert(ld_preview_is_exposed_child(1,1001));
    assert(ld_preview_is_exposed_child(1,1005));
    assert(!ld_preview_is_exposed_child(1,1006)); /* mini thumbnail rejected */
    assert(!ld_preview_is_exposed_child(1,9999)); /* unknown item rejected */
    assert(!ld_preview_is_exposed_child(99,1001)); /* unknown folder rejected */
    assert(ld_preview_lattice_get(1,400,180,&l));
    assert(ld_preview_lattice_child_bit(1,1001,&l)==(1u<<0));
    assert(ld_preview_lattice_child_bit(1,1003,&l)==(1u<<2));
    assert(ld_preview_lattice_child_bit(1,1004,&l)==(1u<<3));
    assert(ld_preview_lattice_child_bit(1,1005,&l)==(1u<<5));
    assert(ld_preview_lattice_child_bit(1,1006,&l)==0u);
    float dp=0;
    assert(ld_preview_lattice_size_candidate(400,180));
    assert(!ld_preview_lattice_size_candidate(200,180));
    assert(ld_preview_lattice_get_with_reference(v.id,400,180,&l,&dp)&&dp==72.f);
    test_busy_lock_is_not_missing();
    struct ld_preview_view cap;assert(ld_preview_lattice_capture(v.id,&cap,&l,&dp));
    uint64_t gen=cap.generation;assert(gen&&dp==72.f);
    assert(ld_preview_lattice_publish(&v));assert(ld_preview_lattice_capture(v.id,&cap,&l,&dp)&&gen==cap.generation);
    v.item_id[0]=543;assert(ld_preview_lattice_publish(&v));assert(ld_preview_lattice_capture(v.id,&cap,&l,&dp)&&gen!=cap.generation);
    gen=cap.generation;ld_preview_lattice_reset(v.id);assert(!ld_preview_lattice_capture(v.id,&cap,&l,&dp)&&!cap.id);
    assert(ld_preview_lattice_publish(&v));assert(ld_preview_lattice_capture(v.id,&cap,&l,&dp)&&cap.generation!=gen);
    assert(!ld_preview_lattice_get_with_reference(v.id,401,180,&l,&dp)&&dp==0.f);
    v.seen=31;
    assert(!ld_preview_encode(&v,1,400,180,&l));
    v.seen=63;
    v.rect[2].x=193;
    assert(!ld_preview_encode(&v,1,400,180,&l));
    __atomic_store_n(&g_preview_lattice_enabled,1,__ATOMIC_RELEASE);
    g_preview_views[ld_preview_slot(1)]=v;
    ld_preview_lattice_reset(1);
    assert(!ld_preview_lattice_get(1,400,180,&l));
    test_model_collision();
}
