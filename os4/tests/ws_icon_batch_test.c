#include <assert.h>
#include <stdio.h>
#include "ws_icon_batch.h"
static struct ld_icon_clip_rect icon(unsigned i,float dx){
    float x=320.f+(float)(i%8)*280.f+dx,y=300.f+(float)(i/8)*260.f;
    return (struct ld_icon_clip_rect){x,y,x+124.f,y+124.f};
}
int main(void){
    struct ld_ws_batch_frame prior={.w=3008,.h=1880,.screen=3};
    g_ld_ws_batch_frame=&prior;
    for(unsigned i=0;i<24;i++)assert(ld_ws_batch_observe(&prior,icon(i,0)));
    g_ld_ws_batch_hint=(struct ld_ws_batch_hint){prior.observed,prior.w,prior.h,prior.screen};
    struct ld_ws_batch_frame f={.w=3008,.h=1880,.screen=3,.prior=g_ld_ws_batch_hint};
    struct ld_icon_clip_rect plan;
    assert(ld_ws_batch_plan(&f,icon(0,12.f),&plan));
    /* Simulate native successful coverage; actual engine result, not this
     * predicted rectangle, will authorize each real hit. */
    f.captured=ld_ws_batch_pad(plan,f.w,f.h);f.seeded=1;
    unsigned hits=0;
    for(unsigned i=0;i<24;i++)hits+=ld_ws_batch_can_hit(&f,icon(i,0));
    assert(hits==24);
    assert(!ld_ws_batch_can_hit(&f,icon(7,400.f)));
    assert(!ld_ws_batch_plan(&(struct ld_ws_batch_frame){.w=1880,.h=3008,.screen=4,.prior=g_ld_ws_batch_hint},icon(0,0),&plan));
    assert(!ld_ws_batch_plan(&(struct ld_ws_batch_frame){.w=3008,.h=1880,.screen=3},icon(0,0),&plan));
    f.prior.bounds.native_area=100;assert(!ld_ws_batch_plan(&f,icon(0,0),&plan));
    f.seeded=0;assert(!ld_ws_batch_can_hit(&f,icon(0,0)));
    printf("24 icon warmup, next-frame model: %u contained native hits, 2 producers (first icon + union) vs 24; shifted outside declines\n",hits);
}
