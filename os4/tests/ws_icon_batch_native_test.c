#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include "ws_icon_batch.h"
struct control {int refs;};
static struct control old_a={1},old_b={1},native_a,native_b;
static unsigned remove_count,compose_count,query_count;
static uint8_t native_key[32];
static struct ld_icon_clip_rect native_rect;
static void ld_sp_release_shared(uint8_t *ctrl){if(ctrl){struct control *c=(void*)ctrl;assert(c->refs>0);--c->refs;}}
static void fake_pair(uint8_t *r,unsigned off,struct control *c){void *p=c;memcpy(r+off,&p,8);memcpy(r+off+8,&p,8);++c->refs;}
static void fake_query(void *out,void *filter,void *context,const void *r,uint64_t a,uint64_t b,const void *key,const void *matrix,int special){
    (void)filter;(void)context;(void)matrix;assert(!a&&!b&&!special);++query_count;
    uint8_t *v=out;struct ld_icon_clip_rect rect;memcpy(&rect,r,sizeof rect);
    if(memcmp(key,native_key,28)||!ld_icon_rect_contains(native_rect,rect,0))return;
    v[0]=1;memcpy(v+24,&native_rect,16);memcpy(v+88,native_key,32);
    fake_pair(v,40,&native_a);fake_pair(v,152,&native_b);
}
static void fake_remove(void *cache,const void *key){
    (void)cache;++remove_count;memcpy(native_key,key,32);
    if(native_a.refs){assert(native_a.refs==1);--native_a.refs;}
    if(native_b.refs){assert(native_b.refs==1);--native_b.refs;}
}
static bool fake_acquire(void *canvas,void *filter,void *a2,void *a3,void *a4,void *a5,int w6,float s0){
    (void)canvas;(void)s0;assert(!a3&&!a4&&!w6);++compose_count;
    int32_t rate;memcpy(&rate,(uint8_t*)filter+0x34,4);assert(rate==LD_WS_BATCH_RATE);
    struct ld_icon_clip_rect r;memcpy(&r,a2,sizeof r);
    native_rect=ld_ws_batch_pad(r,3008,1880);
    uint8_t *v=a5;fake_pair(v,40,&native_a);fake_pair(v,152,&native_b);
    ++native_a.refs;++native_b.refs; /* stock cache retains its own leases/refs */
    memcpy(v+24,&native_rect,16);memcpy(v+88,native_key,32);return true;
}
static bool (*g_orig_acquire_blur)(void*,void*,void*,void*,void*,void*,int,float)=fake_acquire;
#define LD_WS_BATCH_QUERY_FN(base) fake_query
#define LD_WS_BATCH_REMOVE_FN(base) fake_remove
#include "ws_icon_batch_native.h"
int main(void){
    struct ld_ws_batch_frame prior={.w=3008,.h=1880,.screen=3};
    for(unsigned i=0;i<24;i++){
        float x=320.f+(i%8)*280.f,y=300.f+(i/8)*260.f;
        assert(ld_ws_batch_observe(&prior,(struct ld_icon_clip_rect){x,y,x+124,y+124}));
    }
    struct ld_ws_batch_frame f={.w=3008,.h=1880,.screen=3,.prior={prior.observed,3008,1880,3}};
    uint8_t filter[320]={0},canvas[1600]={0},context[1024]={0};
    f.context=context;f.canvas=canvas;
    uint8_t original[168]={0};int32_t rate=-1;memcpy(filter+0x34,&rate,4);memcpy(original+88,&rate,4);
    fake_pair(original,40,&old_a);fake_pair(original,152,&old_b);
    ld_sp_release_shared((uint8_t*)&old_a);ld_sp_release_shared((uint8_t*)&old_b); /* only output owns these refs */
    g_ld_ws_batch_engine_base=1;
    struct ld_icon_clip_rect first={320,300,444,424};
    assert(ld_ws_batch_seed(&f,canvas,filter,first,original,1.f));
    assert(remove_count==1&&compose_count==1&&native_a.refs==1&&native_b.refs==1);
    assert(old_a.refs==1&&old_b.refs==1); /* original first draw remains unchanged */
    struct ld_icon_clip_rect second={600,300,724,424};
    assert(ld_ws_batch_query_hit(&f,canvas,filter,&second,original));
    assert(query_count==1&&native_a.refs==2&&native_b.refs==2&&old_a.refs==0&&old_b.refs==0);
    struct ld_icon_clip_rect outside={2900,1700,3000,1800};
    assert(!ld_ws_batch_query_hit(&f,canvas,filter,&outside,original));
    assert(native_a.refs==2&&native_b.refs==2);
    memcpy(&rate,filter+0x34,4);assert(rate==-1);
    ld_ws_batch_result_release(original);
    assert(native_a.refs==1&&native_b.refs==1&&compose_count==1);
    printf("native-cache ABI model: one seeded Compose, hit transfers refs, miss retains caller result\n");
}
