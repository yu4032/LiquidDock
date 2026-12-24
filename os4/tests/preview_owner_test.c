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

int main(void) {
    uintptr_t a=0x1000,b=0x2128,c=a+8u;
    while(ld_preview_owner_bucket(c)!=ld_preview_owner_bucket(a))c+=8u;
    assert(ld_preview_probe_once(a));
    assert(!ld_preview_probe_once(a));
    assert(!ld_preview_probe_once(c));
    ld_preview_probe_erase(c);
    assert(!ld_preview_probe_once(a));
    ld_preview_probe_erase(a);
    assert(ld_preview_probe_once(c));
    ld_preview_probe_erase(c);
    ld_preview_owner_put(a,42);
    assert(!ld_preview_owner_get(a));
    __atomic_store_n(&ld_preview_owner_active,1,__ATOMIC_RELEASE);
    ld_preview_owner_put(a,42);
    ld_preview_owner_copy(a,b);
    assert(ld_preview_owner_get(a)==42 && ld_preview_owner_get(b)==42);
    ld_preview_owner_put(c,7);
    assert(ld_preview_owner_get(a)==42 && !ld_preview_owner_get(c));
    ld_preview_owner_put(a,0);
    ld_preview_owner_put(c,7);
    assert(ld_preview_owner_get(c)==7);
    ld_preview_owner_copy(a,b);
    assert(!ld_preview_owner_get(b));
    ld_preview_owner_put(c,71);
    assert(ld_preview_owner_get(c)==-1); /* same live key, two owners */
    ld_preview_owner_copy(c,b);
    assert(ld_preview_owner_get(b)==-1);
    ld_preview_owner_put(c,0);
    assert(!ld_preview_owner_get(c));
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
    test_icon_associative_collision();
    puts("PASS exact owner collision/no-eviction lifetime and concurrent probe");
    return 0;
}
