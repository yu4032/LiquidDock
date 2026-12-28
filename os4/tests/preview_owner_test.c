#include "preview_owner_table.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>

struct icon_probe_job {uintptr_t key;int got;};
static void *icon_probe_worker(void *opaque){
    struct icon_probe_job *job=opaque;
    job->got=ld_icon_bg_probe_once(job->key);
    for(unsigned i=0;i<2048;i++)ld_icon_bg_owner_mark(job->key,1);
    return NULL;
}
static void test_icon_associative_collision(void){
    /* Actual CI268 allocator addresses in one bucket. They are independent
     * native lifetimes; the failure is deterministic even on host. */
    uintptr_t source=UINT64_C(0xb4000073848a0ae8),clone=UINT64_C(0xb4000073848c09e8),other=UINT64_C(0xb4000073848b8a28);
    assert(ld_icon_bg_bucket(source)==ld_icon_bg_bucket(clone)&&ld_icon_bg_bucket(source)==ld_icon_bg_bucket(other));
    assert(ld_icon_bg_probe_once(source)&&ld_icon_bg_probe_once(clone)&&ld_icon_bg_probe_once(other));
    ld_icon_bg_owner_mark(source,1);ld_icon_bg_owner_copy(source,clone);ld_icon_bg_owner_mark(other,1);
    assert(ld_icon_bg_owner_get(source)==1&&ld_icon_bg_owner_get(clone)==1&&ld_icon_bg_owner_get(other)==1);
    ld_icon_bg_owner_mark(source,0);ld_icon_bg_owner_copy(source,clone);
    assert(ld_icon_bg_owner_get(source)==-1&&ld_icon_bg_owner_get(clone)==-1&&ld_icon_bg_owner_get(other)==1);
    ld_icon_bg_owner_erase(clone);assert(!ld_icon_bg_owner_get(clone)&&ld_icon_bg_owner_get(source)==-1&&ld_icon_bg_owner_get(other)==1);
    assert(ld_icon_bg_probe_once(clone)&&!ld_icon_bg_probe_once(source)&&!ld_icon_bg_probe_once(other));
    ld_icon_bg_owner_erase(source);ld_icon_bg_owner_erase(clone);ld_icon_bg_owner_erase(other);
    uintptr_t keys[9];keys[0]=0x1000;
    for(unsigned i=1;i<9;i++){keys[i]=keys[i-1]+8;while(ld_icon_bg_bucket(keys[i])!=ld_icon_bg_bucket(keys[0]))keys[i]+=8;}
    for(unsigned i=0;i<8;i++){assert(ld_icon_bg_probe_once(keys[i]));ld_icon_bg_owner_mark(keys[i],1);}
    assert(!ld_icon_bg_probe_once(keys[8]));ld_icon_bg_owner_mark(keys[8],1);assert(!ld_icon_bg_owner_get(keys[8]));
    for(unsigned i=0;i<8;i++)assert(ld_icon_bg_owner_get(keys[i])==1);
    ld_icon_bg_owner_erase(keys[4]);assert(ld_icon_bg_probe_once(keys[8]));ld_icon_bg_owner_mark(keys[8],1);
    assert(!ld_icon_bg_owner_get(keys[4])&&ld_icon_bg_owner_get(keys[8])==1);
    for(unsigned i=0;i<9;i++)ld_icon_bg_owner_erase(keys[i]);
    /* Concurrent writers of equal and colliding keys must never publish a
     * duplicate lane. Exactly one probe wins per live key. */
    pthread_t threads[8];struct icon_probe_job jobs[8];
    for(unsigned i=0;i<8;i++){jobs[i]=(struct icon_probe_job){.key=keys[i/2]};assert(!pthread_create(&threads[i],NULL,icon_probe_worker,&jobs[i]));}
    for(unsigned i=0;i<8;i++)assert(!pthread_join(threads[i],NULL));
    for(unsigned i=0;i<4;i++){
        assert(jobs[2*i].got+jobs[2*i+1].got==1);
        assert(ld_icon_bg_owner_get(keys[i])==1);
        ld_icon_bg_owner_mark(keys[i],0);ld_icon_bg_owner_mark(keys[i],1);assert(ld_icon_bg_owner_get(keys[i])==-1);
        ld_icon_bg_owner_erase(keys[i]);assert(!ld_icon_bg_owner_get(keys[i])&&ld_icon_bg_probe_once(keys[i]));ld_icon_bg_owner_erase(keys[i]);
    }
}


struct folder_probe_job {uintptr_t key;int64_t id;int got;};
static void *folder_probe_worker(void *opaque){
    struct folder_probe_job *job=opaque;
    job->got=ld_preview_probe_once(job->key);
    for(unsigned i=0;i<2048;i++) ld_preview_owner_put(job->key,job->id);
    return NULL;
}
static void test_folder_associative_collision(void){
    /* CI269 51580.048: same-bucket source/clone are simultaneously live
     * within verified native shared(). The source was not yet owner-logged;
     * this fixture supplies its exact model identity. */
    uintptr_t a=UINT64_C(0xb4000073848aeca8),b=UINT64_C(0xb4000073848e94e8);
    assert(ld_preview_owner_bucket(a)==ld_preview_owner_bucket(b));
    assert(ld_preview_probe_once(a)&&ld_preview_probe_once(b));
    ld_preview_owner_put(a,1);ld_preview_owner_copy(a,b);
    assert(ld_preview_owner_get(a)==1&&ld_preview_owner_get(b)==1);
    ld_preview_owner_put(a,117);ld_preview_owner_put(a,1);
    assert(ld_preview_owner_get(a)==-1&&ld_preview_owner_get(b)==1);
    ld_preview_owner_copy(a,b);assert(ld_preview_owner_get(b)==-1);
    ld_preview_owner_put(a,0);ld_preview_owner_copy(a,b);
    assert(!ld_preview_owner_get(b));
    ld_preview_probe_erase(a);ld_preview_probe_erase(b);
    uintptr_t keys[9];keys[0]=a;keys[1]=b;
    for(unsigned i=2;i<9;i++){keys[i]=keys[i-1]+8;while(ld_preview_owner_bucket(keys[i])!=ld_preview_owner_bucket(keys[0]))keys[i]+=8;}
    for(unsigned i=0;i<8;i++){assert(ld_preview_probe_once(keys[i]));ld_preview_owner_put(keys[i],i+1);}
    assert(!ld_preview_probe_once(keys[8]));ld_preview_owner_put(keys[8],9);assert(!ld_preview_owner_get(keys[8]));
    for(unsigned i=0;i<8;i++)assert(ld_preview_owner_get(keys[i])==i+1);
    ld_preview_owner_put(keys[4],0);ld_preview_probe_erase(keys[4]);
    assert(ld_preview_probe_once(keys[8]));ld_preview_owner_put(keys[8],9);
    assert(!ld_preview_owner_get(keys[4])&&ld_preview_owner_get(keys[8])==9);
    for(unsigned i=0;i<9;i++){ld_preview_owner_put(keys[i],0);ld_preview_probe_erase(keys[i]);}
    pthread_t threads[8];struct folder_probe_job jobs[8];
    for(unsigned i=0;i<8;i++){jobs[i]=(struct folder_probe_job){.key=keys[i/2],.id=i/2+1};assert(!pthread_create(&threads[i],NULL,folder_probe_worker,&jobs[i]));}
    for(unsigned i=0;i<8;i++)assert(!pthread_join(threads[i],NULL));
    for(unsigned i=0;i<4;i++){
        assert(jobs[2*i].got+jobs[2*i+1].got==1);
        assert(ld_preview_owner_get(keys[i])==i+1);
        ld_preview_owner_put(keys[i],0);ld_preview_probe_erase(keys[i]);
        assert(!ld_preview_owner_get(keys[i])&&ld_preview_probe_once(keys[i]));ld_preview_probe_erase(keys[i]);
    }
}

static void test_allapps_owner_scope(void){
    uintptr_t a=0x780000,b=0x780008;
    ld_icon_bg_owner_mark_scope(a,1,1);assert(ld_icon_bg_owner_get(a)==1&&ld_icon_bg_owner_allapps(a));
    ld_icon_bg_owner_copy(a,b);assert(ld_icon_bg_owner_allapps(b));
    ld_icon_bg_owner_mark_scope(a,1,0);assert(ld_icon_bg_owner_get(a)==1&&!ld_icon_bg_owner_allapps(a));
    ld_icon_bg_owner_mark_scope(a,1,1);assert(!ld_icon_bg_owner_allapps(a));
    ld_icon_bg_owner_copy(a,b);assert(ld_icon_bg_owner_get(b)==1&&!ld_icon_bg_owner_allapps(b));
    ld_icon_bg_owner_erase(a);ld_icon_bg_owner_erase(b);
}
static void test_drawer_owner_scope(void){
    uintptr_t a=0x880000,b=0x880008,c=0x880010;
    ld_icon_bg_owner_mark_scope(a,1,2);
    assert(ld_icon_bg_owner_state(a)==5&&ld_icon_bg_owner_drawer(a)&&
        ld_icon_bg_owner_get(a)==1&&!ld_icon_bg_owner_allapps(a));
    ld_icon_bg_owner_copy(a,b);assert(ld_icon_bg_owner_drawer(b));
    ld_icon_bg_owner_mark_scope(a,1,2);assert(ld_icon_bg_owner_drawer(a));
    ld_icon_bg_owner_mark_scope(a,1,0);
    assert(ld_icon_bg_owner_state(a)==4&&ld_icon_bg_owner_get(a)==1&&!ld_icon_bg_owner_drawer(a));
    ld_icon_bg_owner_mark_scope(a,1,2);assert(ld_icon_bg_owner_state(a)==4);
    ld_icon_bg_owner_copy(a,b);assert(ld_icon_bg_owner_state(b)==4);
    ld_icon_bg_owner_mark_scope(c,1,2);ld_icon_bg_owner_mark_scope(c,1,1);
    assert(ld_icon_bg_owner_state(c)==4&&!ld_icon_bg_owner_allapps(c)&&!ld_icon_bg_owner_drawer(c));
    ld_icon_bg_owner_mark_scope(c,0,2);assert(ld_icon_bg_owner_get(c)==-1);
    ld_icon_bg_owner_erase(a);ld_icon_bg_owner_erase(b);ld_icon_bg_owner_erase(c);
    ld_icon_bg_owner_mark_scope(a,1,2);assert(ld_icon_bg_owner_drawer(a));
    ld_icon_bg_owner_erase(a);
}
int main(void) {
    test_allapps_owner_scope();
    test_drawer_owner_scope();
    uintptr_t a=0x1000,b=0x2128,c=a+8u;
    while(ld_preview_owner_bucket(c)!=ld_preview_owner_bucket(a))c+=8u;
    assert(ld_preview_probe_once(a));
    assert(!ld_preview_probe_once(a));
    assert(ld_preview_probe_once(c));
    ld_preview_probe_erase(c);
    assert(!ld_preview_probe_once(a));
    ld_preview_probe_erase(a);
    assert(ld_preview_probe_once(c));
    ld_preview_probe_erase(c);
    /* Inconclusive exact scene walk gets two bounded retries, never a
     * permanently poisoned owner or repeated every-frame tree scan. */
    assert(ld_preview_probe_due(a,1000));
    assert(!ld_preview_probe_due(a,1100));
    assert(ld_preview_probe_due(a,1250));
    assert(ld_preview_probe_due(a,1500));
    assert(!ld_preview_probe_due(a,4000));
    ld_preview_probe_erase(a);assert(ld_preview_probe_due(a,4000));ld_preview_probe_erase(a);
    /* Exact native recipe survives an opening/closing transition. Its three
     * inconclusive attempts must not permanently consume the closed scene. */
    assert(ld_preview_probe_due_epoch(a,5000,3));
    assert(ld_preview_probe_due_epoch(a,5250,3));
    assert(ld_preview_probe_due_epoch(a,5500,3));
    assert(!ld_preview_probe_due_epoch(a,6000,3));
    assert(ld_preview_probe_due_epoch(a,6001,2));
    assert(!ld_preview_probe_due_epoch(a,6100,2));
    assert(ld_preview_probe_due_epoch(a,6251,2));
    assert(!ld_preview_owner_get(a));
    ld_preview_probe_erase(a);
    ld_preview_owner_put(a,42);
    assert(!ld_preview_owner_get(a));
    /* Probe state exists before owner activation and must be erased in
     * the same lifetime cleanup even when no owner is published. */
    assert(ld_preview_probe_once(a));ld_preview_owner_erase(a);
    assert(ld_preview_probe_once(a));ld_preview_owner_erase(a);
    __atomic_store_n(&ld_preview_owner_active,1,__ATOMIC_RELEASE);
    ld_preview_owner_put(a,42);
    ld_preview_owner_copy(a,b);
    assert(ld_preview_owner_get(a)==42 && ld_preview_owner_get(b)==42);
    ld_preview_owner_put(c,7);
    assert(ld_preview_owner_get(a)==42 && ld_preview_owner_get(c)==7);
    ld_preview_owner_put(a,0);
    ld_preview_owner_put(c,7);
    assert(ld_preview_owner_get(c)==7);
    ld_preview_owner_copy(a,b);
    assert(!ld_preview_owner_get(b));
    ld_preview_owner_put(c,71);
    assert(ld_preview_owner_get(c)==-1); /* same live key, two owners */
    ld_preview_owner_copy(c,b);
    assert(ld_preview_owner_get(b)==-1);
    assert(ld_preview_probe_once(c));
    ld_preview_owner_erase(c);
    assert(!ld_preview_owner_get(c)&&ld_preview_probe_once(c));
    ld_preview_owner_erase(c);
    assert(ld_icon_bg_owner_get(a)==0);
    ld_icon_bg_owner_mark(a,1);assert(ld_icon_bg_owner_get(a)==1);
    ld_icon_bg_owner_copy(a,b);assert(ld_icon_bg_owner_get(b)==1);
    ld_icon_bg_owner_mark(a,0);assert(ld_icon_bg_owner_get(a)==-1);
    ld_icon_bg_owner_mark(a,1);assert(ld_icon_bg_owner_get(a)==-1);
    ld_icon_bg_owner_copy(a,b);assert(ld_icon_bg_owner_get(b)==-1);
    ld_icon_bg_owner_erase(a);assert(ld_icon_bg_owner_get(a)==0);
    ld_icon_bg_owner_copy(a,b);assert(ld_icon_bg_owner_get(b)==0);
    assert(ld_icon_bg_probe_once(a));assert(!ld_icon_bg_probe_once(a));
    ld_icon_bg_owner_erase(a);assert(ld_icon_bg_probe_once(a));
    ld_icon_bg_owner_erase(a);
    /* Verified 1x1 small folder owner (scope=3 -> state 6): distinct from
     * ordinary/AllApps/drawer icons, preserved by copy, revoked on conflict. */
    ld_icon_bg_owner_mark_scope(a,1,3);
    assert(ld_icon_bg_owner_get(a)==1&&ld_icon_bg_owner_small_folder(a)&&
           !ld_icon_bg_owner_allapps(a)&&!ld_icon_bg_owner_drawer(a));
    ld_icon_bg_owner_copy(a,b);
    assert(ld_icon_bg_owner_get(b)==1&&ld_icon_bg_owner_small_folder(b));
    ld_icon_bg_owner_mark_scope(a,1,0);
    assert(ld_icon_bg_owner_get(a)==1&&!ld_icon_bg_owner_small_folder(a));
    ld_icon_bg_owner_mark_scope(b,0,3);
    assert(ld_icon_bg_owner_get(b)==-1&&!ld_icon_bg_owner_small_folder(b));
    ld_icon_bg_owner_erase(a);ld_icon_bg_owner_erase(b);
    test_icon_associative_collision();
    test_folder_associative_collision();
    puts("PASS exact owner collision/no-eviction lifetime and concurrent probe");
    return 0;
}
