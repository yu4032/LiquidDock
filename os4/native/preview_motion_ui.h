#ifndef LD_PREVIEW_MOTION_UI_H
#define LD_PREVIEW_MOTION_UI_H
/* Actual UI-built motion, not target-animation values. Include after the
 * early native scene interface and exact folder/lattice source readers. */
#include "preview_motion.h"
#include "preview_static_scene.h"
#include "preview_motion_ui_sig.h"
static void *g_orig_preview_motion_child __attribute__((used));
static void *g_orig_preview_motion_render __attribute__((used));
static int g_preview_motion_ui_attempted,g_preview_motion_ui_ready;
static int g_shared_scene_render_attempted,g_shared_scene_render_ready;
static void (*g_shared_scene_render_pre_observer)(struct ld_ws_ctx *);
static void (*g_scroll_motion_ui_pre_hook)(struct ld_ws_ctx *);
static void (*g_scroll_motion_ui_post_hook)(void);
static uintptr_t g_preview_motion_render_return;
static __thread struct ld_preview_scene_packet g_preview_ui_packet;
static __thread uint64_t g_preview_ui_epoch=1;
struct ld_preview_ui_arm_state {
    uint64_t serial,version,retire_epoch,last_log_ms,logged_gen;
    uint64_t rx_gen,rx_last_probe_ms,rx_submit_epoch,rx_pending_epoch,rx_arm_serial;
    uint64_t settle_gen;
    unsigned logged_status,rx_confirmed,rx_pending,settle_pending;
};
static __thread struct ld_preview_ui_arm_state g_preview_ui_arm_states[LD_PREVIEW_ARM_SLOTS];
static void ld_preview_ui_forget(int64_t id){
    if(id<=0)return;
    pthread_mutex_lock(&ld_preview_motion_lock);
    struct ld_preview_pose *p=ld_preview_pose_find_locked(id,0);
    if(p)memset(p,0,sizeof *p);
    pthread_mutex_unlock(&ld_preview_motion_lock);
}
static unsigned ld_preview_ui_find(int64_t id){
    for(unsigned i=0;i<LD_PREVIEW_ARM_SLOTS;i++)if(id>0&&g_preview_arms[i].id==id)return i;
    return LD_PREVIEW_ARM_SLOTS;
}
static void ld_preview_ui_sync_arm(unsigned i){
    const struct ld_preview_arm *a=&g_preview_arms[i];struct ld_preview_ui_arm_state *s=&g_preview_ui_arm_states[i];
    /* A new gesture does not invalidate previously built widgets. Their
     * poses are keyed by exact semantic page generation, and current list
     * authority is checked in each actual build. */
    if(s->serial!=a->serial){memset(s,0,sizeof *s);s->serial=a->serial;}
    if(s->version!=a->version){s->version=a->version;s->rx_confirmed=0;s->rx_pending=0;s->settle_pending=0;s->rx_last_probe_ms=0;if(!++g_preview_ui_epoch)++g_preview_ui_epoch;s->retire_epoch=g_preview_ui_epoch;}
}
/* Settlement requires a complete current coherent pose, including at least
 * one actual witness after the most recent FSP arm (release/flip), and no
 * locked touch. Other unchanged retained slots are still actual widgets. */
static int ld_preview_ui_fresh(const struct ld_preview_view *v,uint64_t epoch,unsigned *seen){
    uint32_t mask=ld_preview_motion_witness_slots(v);*seen=0;int fresh=0;
    if(pthread_mutex_trylock(&ld_preview_motion_lock)!=0)return 0;
    const struct ld_preview_pose *p=ld_preview_pose_find_locked(v->id,0);
    if(p&&p->generation==v->generation){
        *seen=(unsigned)__builtin_popcount(p->seen&mask);
        for(unsigned i=0;i<v->count;i++)if((mask&(1u<<i))&&(p->seen&(1u<<i))&&p->slot[i].frame_epoch>=epoch)fresh=1;
    }
    pthread_mutex_unlock(&ld_preview_motion_lock);return fresh;
}
/* Current copied list model IDs must still match the exact current live
 * list. This keeps old-page witness callbacks from inheriting a new view's
 * cached mask when the controller has already switched contents. */
static int ld_preview_ui_slot_current(const struct ld_dart_context *c,uintptr_t ctrl,
                                      const struct ld_preview_view *v,unsigned i){
    if(i>=v->count||v->item_id[i]<=0)return 0;
    const struct ld_preview_heap h={.base=c->x[28]<<32,.null_obj=c->x[22],.read=ld_read_heap,
        .id_off=g_ld_off.item_id,.type_off=g_ld_off.item_type_id,.sx_off=g_ld_off.item_span_x,.sy_off=g_ld_off.item_span_y};
    uintptr_t rx=ld_preview_source_ref(&h,ctrl,0x163),list=ld_preview_source_ref(&h,rx,0xf),arr=0;
    unsigned n=0;struct ld_preview_array_probe probe={0};
    if(!ld_preview_source_array(&h,list,&arr,&n,&probe)||n!=v->count)return 0;
    uintptr_t entry=ld_preview_source_ref(&h,arr,0xf+4*i),model=ld_preview_source_ref(&h,entry,0x1f);
    int64_t id=-1;
    return ld_preview_source_cid(&h,entry)==0xa9eu&&model&&ld_read_heap(model+h.id_off,&id,8)&&id==v->item_id[i];
}
/* The stock getPreviewIconAnimController@17ca5a4 looks up this exact Smi
 * index in ctrl+1a7 linked map. Check its current compact data membership
 * with one bounded bulk read (not a C→Dart call or a retained anim pointer). */
static int ld_preview_ui_anim_current(const struct ld_dart_context *c,uintptr_t ctrl,uintptr_t anim,unsigned i){
    uintptr_t map=ld_preview_diag_ref(c,ctrl,0x1a7),data=ld_preview_diag_ref(c,map,0xf);
    uint32_t cap=0,used=0,raw[256];
    if(ld_preview_diag_cid(data)!=LD_PREVIEW_1383_ARRAY_CID||!ld_read_heap(data+0xb,&cap,4)||
       !ld_read_heap(map+0x13,&used,4)||(cap&3u)||(used&3u)||used>cap||used>sizeof raw/2u||!used||
       !ld_read_heap(data+0xf,raw,(used/2u)*4u))return 0;
    unsigned found=0;
    for(unsigned n=0;n<used/2u;n+=2u)if(raw[n]==2u*i){
        if(raw[n+1]!=(uint32_t)anim)return 0;
        ++found;
    }
    return found==1;
}
/* Recovery after a released gesture's watchdog. Resolve the controller from
 * the actual current GetX dependency registry, never the saved ctrl_hint.
 * The registry's compressed map fields are the same as verified stock
 * _LinkedHashMapMixin.forEach@1b77160. Deleted keys equal data itself. */
static uintptr_t ld_preview_ui_live_ctrl(const struct ld_dart_context *c,int64_t wanted){
    uintptr_t ft=0,map=0,found=0;
    if(!g_fsp_singl_ft_off||!g_fsp_dep_off||!ld_read_heap(c->x[26]+0x78,&ft,8)||
       !ld_read_heap(ft+g_fsp_singl_ft_off,&map,8))return 0;
    uintptr_t data=ld_preview_diag_ref(c,map,0xf);uint32_t cap=0,used=0;
    if(ld_preview_diag_cid(data)!=LD_PREVIEW_1383_ARRAY_CID||!ld_read_heap(data+0xb,&cap,4)||
       !ld_read_heap(map+0x13,&used,4)||(cap&3u)||(used&3u)||used>cap||used>8192u)return 0;
    for(unsigned k=0;k<used/2u;){
        uint32_t words[64];unsigned n=used/2u-k;if(n>64)n=64;
        if(!ld_read_heap(data+0xf+4*k,words,4*n))return 0;
        for(unsigned j=0;j<n;j+=2){
            if(words[j]==(uint32_t)data||!(words[j+1]&1u)||words[j+1]==(uint32_t)c->x[22])continue;
            uintptr_t dep=ld_preview_diag_ref(c,(c->x[28]<<32)+words[j+1],g_fsp_dep_off);
            if(!g_fsp_ctrl_cid||ld_preview_diag_cid(dep)!=g_fsp_ctrl_cid)continue;
            uintptr_t model=ld_preview_diag_ref(c,dep,0x83);
            int64_t id=-1,sx=-1,sy=-1;
            if(!g_fsp_model_cid||ld_preview_diag_cid(model)!=g_fsp_model_cid||
               !ld_preview_diag_model(c->x[28]<<32,c->x[22],dep,&id,&sx,&sy)||id!=wanted||sx<2||sy<2)continue;
            if(found&&found!=dep)return 0; /* competing live owners */
            found=dep;
        }
        k+=n;
    }
    return found;
}
static int ld_preview_ui_rx_double(const struct ld_dart_context *c,uintptr_t anim,unsigned off,double *value){
    uintptr_t rx=ld_preview_diag_ref(c,anim,off),val=ld_preview_diag_ref(c,rx,0x13);
    return ld_preview_diag_cid(val)==0x3eu&&ld_read_heap(val+7,value,8)&&isfinite(*value);
}
static int ld_preview_ui_settled_rx(const struct ld_dart_context *c,const struct ld_preview_view *v){
    uintptr_t ctrl=ld_preview_ui_live_ctrl(c,v->id);
    if(!ctrl)return 0;
    const struct ld_preview_heap h={.base=c->x[28]<<32,.null_obj=c->x[22],.read=ld_read_heap,
        .id_off=g_ld_off.item_id,.type_off=g_ld_off.item_type_id,.sx_off=g_ld_off.item_span_x,.sy_off=g_ld_off.item_span_y};
    struct ld_preview_view live;struct ld_preview_parse_probe probe;
    if(!ld_preview_source_page_checked(&h,ctrl,0,&live,&probe))return 0;
    live.direction=v->direction;live.actual_build=v->actual_build;live.reference_icon_dp=v->reference_icon_dp;
    if(!ld_preview_view_equal(&live,v))return 0;
    /* v.normal is the exact occupied ordinary source slots, including mini
     * cells, rather than assuming the full-size shader lattice mask. */
    uint32_t want=v->normal&ld_preview_bits(v->count),seen=0;
    if(!want)return 0;
    uintptr_t map=ld_preview_diag_ref(c,ctrl,0x1a7),data=ld_preview_diag_ref(c,map,0xf);
    uint32_t cap=0,used=0,raw[256];
    if(ld_preview_diag_cid(data)!=LD_PREVIEW_1383_ARRAY_CID||!ld_read_heap(data+0xb,&cap,4)||
       !ld_read_heap(map+0x13,&used,4)||(cap&3u)||(used&3u)||used>cap||used>sizeof raw/2u||!used||
       !ld_read_heap(data+0xf,raw,(used/2u)*4u))return 0;
    for(unsigned n=0;n<used/2u;n+=2u){
        if(raw[n]&1u)continue;
        unsigned i=raw[n]>>1;if(i>=32||!(want&(1u<<i)))continue;
        if((seen&(1u<<i))||!(raw[n+1]&1u)||raw[n+1]==(uint32_t)c->x[22])return 0;
        uintptr_t anim=(c->x[28]<<32)+raw[n+1];int64_t index=-1;
        double x,y,scale,a;
        if(ld_preview_diag_cid(anim)!=0xaabu||ld_preview_diag_ref(c,anim,7)!=ctrl||
           !ld_read_heap(anim+0xb,&index,8)||index!=(int64_t)i||
           !ld_preview_ui_rx_double(c,anim,0x23,&x)||!ld_preview_ui_rx_double(c,anim,0x27,&y)||
           !ld_preview_ui_rx_double(c,anim,0x2b,&scale)||!ld_preview_ui_rx_double(c,anim,0x2f,&a)||
           fabs(x)>LD_PREVIEW_POSE_POS_EPS||fabs(y)>LD_PREVIEW_POSE_POS_EPS||
           fabs(scale-1)>LD_PREVIEW_POSE_SCALE_EPS||fabs(a-1)>LD_PREVIEW_POSE_ALPHA_EPS)return 0;
        seen|=1u<<i;
    }
    return seen==want;
}
static void ld_preview_motion_child_inner(struct ld_dart_context *c){
    /* Stationary retained widgets may not rebuild at the first FSP lock.
     * Prime their actual constructed poses too, not target animation values.
     * This callback runs only for real widget builds, never per raster frame. */
    if(!__atomic_load_n(&g_preview_motion_enabled,__ATOMIC_ACQUIRE))return;
    uintptr_t context=0,constructed=c->x[0];
    if(ld_preview_diag_cid(constructed)!=0x216du||!ld_read_heap(c->x[29]-0x10,&context,8))return;
    uintptr_t original=ld_preview_diag_ref(c,context,0xf),anim=ld_preview_diag_ref(c,context,0x13);
    if(ld_preview_diag_cid(original)!=0x237fu||ld_preview_diag_cid(anim)!=0xaabu)return;
    uintptr_t ctrl=ld_preview_diag_ref(c,original,0xf);
    if(!ctrl||ld_preview_diag_ref(c,anim,7)!=ctrl||!g_fsp_ctrl_cid||ld_preview_diag_cid(ctrl)!=g_fsp_ctrl_cid)return;
    uintptr_t model=ld_preview_diag_ref(c,ctrl,0x83);
    if(!g_fsp_model_cid||ld_preview_diag_cid(model)!=g_fsp_model_cid)return;
    int64_t id=-1,sx=-1,sy=-1,index=-1,ai=-1;
    if(!ld_preview_diag_model(c->x[28]<<32,c->x[22],ctrl,&id,&sx,&sy)||sx<2||sy<2||
       !ld_read_heap(original+0x13,&index,8)||index<0||index>=32||!ld_read_heap(anim+0xb,&ai,8)||index!=ai)return;
    unsigned arm=ld_preview_ui_find(id);if(arm<LD_PREVIEW_ARM_SLOTS)ld_preview_ui_sync_arm(arm);
    unsigned dir=ld_preview_direction_result(c->x[22],ld_preview_diag_ref(c,original,0x1b));
    struct ld_preview_view v;struct ld_preview_lattice l;float ref;
    if(!ld_preview_lattice_capture(id,&v,&l,&ref)||!v.actual_build||
       !(ld_preview_motion_witness_slots(&v)&(1u<<(unsigned)index)))return;
    /* Bounded pose-cache selection preserves every tracked model even when
     * unrelated stationary folders hash to the same bucket. */
    ld_preview_motion_begin(id,v.generation);
    if(!dir||v.direction!=dir||!ld_preview_ui_anim_current(c,ctrl,anim,(unsigned)index)||
       !ld_preview_ui_slot_current(c,ctrl,&v,(unsigned)index)){
        ld_preview_motion_observe(id,v.generation,g_preview_ui_epoch,(unsigned)index,NAN,NAN,NAN,NAN,NAN);return;
    }
    uintptr_t offset=ld_preview_diag_ref(c,constructed,0x17);
    double dx=0,dy=0,a=0,scale=0;
    if(ld_preview_diag_cid(offset)!=0x27e9u||!ld_read_heap(offset+7,&dx,8)||!ld_read_heap(offset+0xf,&dy,8)||
       !ld_read_heap(constructed+0xf,&a,8)||!ld_read_heap(constructed+0x1b,&scale,8)){
        /* Positively matched slot, but incomplete constructed pose. Invalidate
         * this frame's observation; do not silently retain old movement. */
        ld_preview_motion_observe(id,v.generation,g_preview_ui_epoch,(unsigned)index,NAN,NAN,NAN,NAN,NAN);return;
    }
    /* x already physically mirrored by actual closure. Never mirror again. */
    ld_preview_motion_observe(id,v.generation,g_preview_ui_epoch,(unsigned)index,dx,dy,scale,scale,a);
}
__attribute__((used)) static void ld_preview_motion_child(struct ld_dart_context *c){
    uint64_t fpsr=0;
#if defined(__aarch64__)
    __asm__ volatile("mrs %0,fpsr":"=r"(fpsr));
#endif
    ld_preview_motion_child_inner(c);
#if defined(__aarch64__)
    __asm__ volatile("msr fpsr,%0"::"r"(fpsr));
#else
    (void)fpsr;
#endif
}
LD_DART_OBSERVER(repl_preview_motion_child,ld_preview_motion_child,g_orig_preview_motion_child)
static void ld_preview_motion_ui_prepare(const struct ld_ws_ctx *w){
    /* Only an actual FlutterView.render from the attested compositeFrame
     * caller can expose the packet to synchronous native Engine::Render. */
    g_preview_motion_ui=NULL;
    memset(&g_preview_ui_packet,0,sizeof g_preview_ui_packet);
    for(unsigned i=0;i<LD_PREVIEW_ARM_SLOTS;i++){g_preview_ui_arm_states[i].rx_pending=0;g_preview_ui_arm_states[i].settle_pending=0;}
    if(!__atomic_load_n(&g_preview_motion_enabled,__ATOMIC_ACQUIRE))return;
    int any=0;for(unsigned i=0;i<LD_PREVIEW_ARM_SLOTS;i++)any|=g_preview_arms[i].id>0;
    if(!any){
        ld_preview_scene_append_static(&g_preview_ui_packet);
        if(g_preview_ui_packet.count)g_preview_motion_ui=&g_preview_ui_packet;
        return;
    }
    struct ld_dart_context c={0};memcpy(c.x,w->x,sizeof c.x);
    uint64_t now=ld_fsp_now_ms();
    int locked=g_fsp_gest.state==LD_FSP_GEST_LOCKED;
    int64_t locked_id=locked?g_fsp_gest.folder_id:0;
    if(locked_id>0&&ld_preview_ui_find(locked_id)>=LD_PREVIEW_ARM_SLOTS)
        __atomic_store_n(&g_preview_motion_overflow_until,now+3000u,__ATOMIC_RELEASE);
    int editing=ld_fsp_is_editing_or_dragging(&c);
    for(unsigned i=0;i<LD_PREVIEW_ARM_SLOTS;i++){
        struct ld_preview_arm *arm=&g_preview_arms[i];if(!arm->id)continue;
        ld_preview_ui_sync_arm(i);struct ld_preview_ui_arm_state *state=&g_preview_ui_arm_states[i];
        struct ld_preview_view v;struct ld_preview_lattice l;float ref=0;
        int fit=ld_preview_lattice_capture(arm->id,&v,&l,&ref);
        if(v.id!=arm->id||!v.generation){state->rx_confirmed=0;continue;} /* tracked ID suppresses absent clone */
        struct ld_preview_motion_item *item=&g_preview_ui_packet.item[g_preview_ui_packet.count++];
        item->id=arm->id;item->layout_generation=v.generation;
        item->fw=(float)v.fw;item->fh=(float)v.fh;item->reference_dp=ref;
        if(fit&&v.actual_build&&!editing)ld_preview_motion_build(&v,v.generation,ref,item);
        unsigned seen=0;int fresh=ld_preview_ui_fresh(&v,state->retire_epoch,&seen);
        int settled=item->valid&&fabs((item->lattice.origin[0]-l.origin[0])*v.fw)<=LD_PREVIEW_POSE_POS_EPS&&
            ((item->lattice.dims>>16)>=65278u);
        struct ld_preview_mini stationary_mini;
        if(ld_preview_encode_mini(&v,&stationary_mini,NULL))
            settled=settled&&item->mini.mask==stationary_mini.mask&&
                fabs((item->mini.origin[0]-stationary_mini.origin[0])*v.fw)<=LD_PREVIEW_POSE_POS_EPS;
        if(settled&&fresh&&locked_id!=arm->id){
            /* Keep this exact terminal packet alive until Engine::Render has
             * consumed it. Merely composing a Dart frame is not retirement. */
            state->settle_pending=1;state->settle_gen=v.generation;state->rx_confirmed=0;
        }else if(locked_id!=arm->id&&now>arm->last_ms&&now-arm->last_ms>3000u){
            if(!settled)item->valid=0; /* uncertain, never render a stale displaced lens */
            /* Two actual submitted scenes with the same generation, no new
             * gesture/arm, and every live occupied slot's settled Rx. A failed
             * first poll is rate-limited; its consecutive confirmation is not. */
            if(g_fsp_gest.state!=LD_FSP_GEST_IDLE||editing||!fit||!v.actual_build){state->rx_confirmed=0;}
            else {
                int consecutive=state->rx_confirmed&&state->rx_gen==v.generation&&
                    state->rx_submit_epoch+1u==g_preview_ui_epoch&&state->rx_arm_serial==g_preview_arm_serial;
                if(!consecutive)state->rx_confirmed=0;
                if(consecutive||!state->rx_last_probe_ms||now-state->rx_last_probe_ms>=250u){
                    state->rx_last_probe_ms=now;
                    if(ld_preview_ui_settled_rx(&c,&v)){
                        state->rx_pending=consecutive?2u:1u;state->rx_gen=v.generation;
                        state->rx_pending_epoch=g_preview_ui_epoch;state->rx_arm_serial=g_preview_arm_serial;
                        if(consecutive){
                            /* Second qualifying frame carries exact static geometry.
                             * Untrack only after native Engine::Render consumes it. */
                            item->valid=1;item->lattice=l;item->lattice.dims=(l.dims&0xffffu)|0xffff0000u;
                            struct ld_preview_mini rest;
                            if(ld_preview_encode_mini(&v,&rest,NULL)&&ld_preview_groups_disjoint(&l,&rest,v.fw,v.fh))item->mini=rest;
                            else memset(&item->mini,0,sizeof item->mini);
                        }
                    }else state->rx_confirmed=0;
                }
            }
        }else state->rx_confirmed=0;
        if(__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)){
            static unsigned reports;unsigned status=item->valid?settled?2u:1u:0u;
            if((state->logged_gen!=v.generation||state->logged_status!=status||now-state->last_log_ms>=250u)&&ld_preview_diag_claim(&reports,1,48)){
                state->last_log_ms=now;state->logged_gen=v.generation;state->logged_status=status;
                ld_blog("preview motion frame id=%lld gen=%llu ok=%u seen=%u need=%u settled=%d",(long long)v.id,(unsigned long long)v.generation,item->valid,seen,(unsigned)__builtin_popcount(ld_preview_motion_witness_slots(&v)),settled);
            }
        }
    }
    if(!editing)ld_preview_scene_append_static(&g_preview_ui_packet);
    if(g_preview_ui_packet.count)g_preview_motion_ui=&g_preview_ui_packet;
}
__attribute__((used)) static void ld_preview_motion_render_pre(struct ld_ws_ctx *w){
    /* Clear any stale token first, even if a prior Dart render threw before
     * its post callback. Unexpected nested render also fails closed. */
    g_preview_motion_ui=NULL;
    void (*clear_scroll)(void)=__atomic_load_n(&g_scroll_motion_ui_post_hook,__ATOMIC_ACQUIRE);
    if(clear_scroll)clear_scroll();
    if(w->x[30]!=g_preview_motion_render_return)return;
    /* This is the actual scene submission through the independently
     * attested RenderView.compositeFrame call site. Both features consume
     * the same synchronous live UI state without patching our caller. */
    void (*observe)(struct ld_ws_ctx *)=__atomic_load_n(&g_shared_scene_render_pre_observer,__ATOMIC_ACQUIRE);
    if(observe)observe(w);
    void (*scroll_pre)(struct ld_ws_ctx *)=__atomic_load_n(&g_scroll_motion_ui_pre_hook,__ATOMIC_ACQUIRE);
    if(scroll_pre)scroll_pre(w);
    if(!__atomic_load_n(&g_preview_motion_enabled,__ATOMIC_ACQUIRE))return;
    uint64_t fpsr=0;
#if defined(__aarch64__)
    __asm__ volatile("mrs %0,fpsr":"=r"(fpsr));
#endif
    ld_preview_motion_ui_prepare(w);
    if(!++g_preview_ui_epoch)++g_preview_ui_epoch;
#if defined(__aarch64__)
    __asm__ volatile("msr fpsr,%0"::"r"(fpsr));
#else
    (void)fpsr;
#endif
}
__attribute__((used)) static void ld_preview_motion_render_post(struct ld_ws_ctx *w){
    /* Native exact Engine::Render consumes the token (sets pointer NULL).
     * A merely built or exceptional/unsubmitted Dart scene does not count. */
    int submitted=w->x[30]==g_preview_motion_render_return&&g_preview_ui_packet.count&&!g_preview_motion_ui;
    g_preview_motion_ui=NULL;
    void (*scroll_post)(void)=__atomic_load_n(&g_scroll_motion_ui_post_hook,__ATOMIC_ACQUIRE);
    if(scroll_post)scroll_post();
    if(!__atomic_load_n(&g_preview_motion_enabled,__ATOMIC_ACQUIRE))return;
    for(unsigned i=0;i<LD_PREVIEW_ARM_SLOTS;i++){
        struct ld_preview_ui_arm_state *s=&g_preview_ui_arm_states[i];
        struct ld_preview_arm *a=&g_preview_arms[i];
        if(s->settle_pending){
            struct ld_preview_view v;struct ld_preview_lattice l;float ref=0;
            int same=submitted&&a->id>0&&s->serial==a->serial&&s->version==a->version&&
                !(g_fsp_gest.state==LD_FSP_GEST_LOCKED&&g_fsp_gest.folder_id==a->id)&&
                ld_preview_lattice_capture(a->id,&v,&l,&ref)&&v.generation==s->settle_gen;
            if(same)ld_preview_motion_untrack(i); /* preserve actual settled built pose for next arm */
            s->settle_pending=0;
        }
        if(s->rx_pending){
            struct ld_preview_view v;struct ld_preview_lattice l;float ref=0;
            int same=submitted&&a->id>0&&s->serial==a->serial&&s->version==a->version&&
                s->rx_arm_serial==g_preview_arm_serial&&g_fsp_gest.state==LD_FSP_GEST_IDLE&&
                ld_preview_lattice_capture(a->id,&v,&l,&ref)&&v.generation==s->rx_gen;
            if(!same)s->rx_confirmed=0;
            else if(s->rx_pending==2){
                if(__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED))ld_blog("preview motion recovered via settled Rx id=%lld gen=%llu",(long long)a->id,(unsigned long long)s->rx_gen);
                ld_preview_ui_forget(a->id);ld_preview_motion_untrack(i);s->rx_confirmed=0;
            }else {s->rx_confirmed=1;s->rx_submit_epoch=s->rx_pending_epoch;}
            s->rx_pending=0;
        }
    }
}
LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_preview_motion_render,ld_preview_motion_render_pre,ld_preview_motion_render_post,g_orig_preview_motion_render)
/* FSP motion installation runs after ld_install_os4_glass's Pad bypass.
 * Only admit its exact recorded single-word patch when the same options
 * authorize that bypass. Whole body still has an exact SHA. */
static int ld_preview_motion_pad_variant(const ld_lib_info *lib,uintptr_t va,size_t n){
    if(va!=0x17d99b4u||n!=0x748u||!g_home_options.folder_pad_targets_present||!g_home_options.big_folder_enabled)return 0;
    uintptr_t site=0;if(!ld_vaddr_to_runtime(lib,0x17d9f48u,&site))return 0;
    int recorded=0;
    pthread_mutex_lock(&g_pin_sites_lock);
    unsigned cnt=__atomic_load_n(&g_pin_site_count,__ATOMIC_RELAXED);
    for(unsigned i=0;i<cnt;i++)if(g_pin_sites[i].site==site&&g_pin_sites[i].n_words==1&&g_pin_sites[i].words[0]==0x1100c2c1u){recorded=1;break;}
    pthread_mutex_unlock(&g_pin_sites_lock);
    if(!recorded||!ld_preview_diag_body(lib,va,n,ld_preview_motion_pad_body_sha,NULL))return 0;
    ld_blog("preview motion UI: exact registered Pad bypass variant accepted");return 1;
}
/* These two exact regions are shared preconditions, not optional
 * exemptions: the renderer call site and original callee must both attest
 * while pristine, before the first and only callee hook. */
static inline int ld_scene_render_shared_region(uintptr_t va){
    return va==0xc1042cu||va==0x1d3c514u;
}
static int ld_shared_scene_render_install(const struct native_api *api,const ld_lib_info *lib){
    if(g_shared_scene_render_attempted)return g_shared_scene_render_ready;
    g_shared_scene_render_attempted=1;
    if(!api||!api->hook)return 0;
    unsigned verified=0;
    for(size_t i=0;i<sizeof(ld_preview_motion_ui_sig)/sizeof(ld_preview_motion_ui_sig[0]);i++){
        uintptr_t va=ld_preview_motion_ui_sig[i].va;
        if(!ld_scene_render_shared_region(va))continue;
        if(!ld_preview_diag_body(lib,va,ld_preview_motion_ui_sig[i].n,ld_preview_motion_ui_sig[i].sha,NULL)){
            ld_blog("shared scene render disabled: mismatch +%lx",(unsigned long)va);return 0;
        }
        verified++;
    }
    uintptr_t render=0;
    if(verified!=2||
       !ld_vaddr_to_runtime(lib,0xc1042c,&render)||
       !ld_vaddr_to_runtime(lib,0x1d3c60c,&g_preview_motion_render_return)||
       !ld_hook_site_safe(render,"shared-scene-render")||!ld_pin_code_pages_soft(render,16))return 0;
    g_shared_scene_render_ready=api->hook((void*)render,(void*)repl_preview_motion_render,&g_orig_preview_motion_render)==0&&g_orig_preview_motion_render;
    ld_blog("shared scene render observer ready=%d",g_shared_scene_render_ready);
    return g_shared_scene_render_ready;
}
static int ld_preview_motion_ui_install(const struct native_api *api,const ld_lib_info *lib){
    if(g_preview_motion_ui_attempted)return g_preview_motion_ui_ready;
    if(!__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE))return 0;
    g_preview_motion_ui_attempted=1;
    for(size_t i=0;i<sizeof(ld_preview_motion_ui_sig)/sizeof(ld_preview_motion_ui_sig[0]);i++){
        uintptr_t va=ld_preview_motion_ui_sig[i].va;
        /* Shared render checks belong to the single installer below, which
         * attests both unmodified regions before installing its hook. */
        if(ld_scene_render_shared_region(va))continue;
        if(!ld_preview_diag_body(lib,va,ld_preview_motion_ui_sig[i].n,ld_preview_motion_ui_sig[i].sha,NULL)&&
           !ld_preview_motion_pad_variant(lib,va,ld_preview_motion_ui_sig[i].n)){
            ld_blog("preview motion UI disabled: mismatch +%lx",(unsigned long)va);return 0;
        }
    }
    uintptr_t child=0;
    if(!ld_shared_scene_render_install(api,lib)||
       !ld_vaddr_to_runtime(lib,0x17ca750,&child)||
       !ld_hook_site_safe(child,"preview-actual-pose")||!ld_pin_code_pages_soft(child,16))return 0;
    int a=api->hook((void*)child,(void*)repl_preview_motion_child,&g_orig_preview_motion_child)==0&&g_orig_preview_motion_child;
    g_preview_motion_ui_ready=a;
    ld_blog("preview motion UI installed child=%d render=%d",!!a,g_shared_scene_render_ready);
    return g_preview_motion_ui_ready;
}
#endif
