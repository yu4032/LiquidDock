#ifndef LD_WS_GLASS_MOTION_UI_H
#define LD_WS_GLASS_MOTION_UI_H
#include "ws_glass_motion_sig.h"

static uintptr_t ld_ws_motion_static(const struct ld_preview_heap *h,uintptr_t fields,unsigned off){
    uintptr_t value=0;
    return fields&&h->read(fields+off,&value,8)&&(value&1u)&&value!=h->null_obj&&
        (value&~(uintptr_t)UINT32_MAX)==h->base&&ld_preview_source_cid(h,value)?value:0;
}
static int ld_ws_motion_double(const struct ld_preview_heap *h,uintptr_t obj,double *out){
    return ld_preview_source_cid(h,obj)==0x3eu&&h->read(obj+7,out,8)&&isfinite(*out);
}
static int ld_ws_motion_bool(const struct ld_preview_heap *h,uintptr_t obj,unsigned off,int *out){
    uint32_t raw=0;
    if(!obj||!h->read(obj+off,&raw,4))return 0;
    if(raw==(uint32_t)(h->null_obj+32)){*out=1;return 1;}
    if(raw==(uint32_t)(h->null_obj+48)){*out=0;return 1;}
    return 0;
}
static int ld_ws_motion_value_active(const struct ld_preview_heap *h,uintptr_t value,uintptr_t idle){
    uintptr_t state=ld_preview_source_ref(h,value,0x3b);
    if(ld_preview_source_cid(h,value)!=0x2709u)return 0;
    if(state&&idle&&ld_preview_source_cid(h,state)==ld_preview_source_cid(h,idle)&&state!=idle)return 1;
    /* Stock Value.to schedules delayed timers before setting its active
     * enum. Pending entries in the attested LinkedHashSet count as motion. */
    uintptr_t pending=ld_preview_source_ref(h,value,0x1f);
    uint32_t used=0,deleted=0;
    return ld_preview_source_cid(h,pending)==0x58u&&h->read(pending+0x13,&used,4)&&
        h->read(pending+0x17,&deleted,4)&&!(used&1u)&&!(deleted&1u)&&used>deleted;
}
static int ld_ws_motion_stagger(const struct ld_preview_heap *h,uintptr_t ctrl,uintptr_t idle){
    uintptr_t list=ld_preview_source_ref(h,ctrl,0x23),arr=ld_preview_source_ref(h,list,0xf);
    uint32_t len=0,cap=0,items[128];
    if(ld_preview_source_cid(h,list)!=LD_PREVIEW_1383_GROWABLE_CID||
       ld_preview_source_cid(h,arr)!=LD_PREVIEW_1383_ARRAY_CID||
       !h->read(list+0xb,&len,4)||!h->read(arr+0xb,&cap,4)||(len&1u)||(cap&1u)||
       len>cap||len>2u*128u||!len||!h->read(arr+0xf,items,len*2u))return 0;
    for(unsigned i=0;i<len/2u;i++){
        uintptr_t rec=(items[i]&1u)?h->base+items[i]:0;
        if(ld_preview_source_cid(h,rec)==0x827u&&
           ld_ws_motion_value_active(h,ld_preview_source_ref(h,rec,0xb),idle))return 1;
    }
    return 0;
}
static int ld_ws_motion_page_scrolling(const struct ld_preview_heap *h,uintptr_t workspace){
    /* PageController.page reads the one live _PagePosition; missing or
     * multiple positions (detach/rotation) do not preserve old state. */
    uintptr_t ctrl=ld_preview_source_ref(h,workspace,0x2b),arr=0;
    unsigned n=0;struct ld_preview_array_probe list_probe={0};
    if(!ld_preview_source_array(h,ld_preview_source_ref(h,ctrl,0x3b),&arr,&n,&list_probe)||n!=1)return 0;
    uintptr_t pos=ld_preview_source_ref(h,arr,0xf),notifier=ld_preview_source_ref(h,pos,0x63);
    int scrolling=0;
    if(ld_preview_source_cid(h,pos)!=0x1af1u||ld_preview_source_cid(h,notifier)!=0x1afeu||
       !ld_ws_motion_bool(h,notifier,0x27,&scrolling)||!scrolling)return 0;
    /* Last animation tick may reach its exact page before notifier changes.
     * Do not hide the terminal aligned frame and require no extra redraw. */
    double pixels,viewport,fraction;
    if(!ld_ws_motion_double(h,ld_preview_source_ref(h,pos,0x3f),&pixels)||
       !ld_ws_motion_double(h,ld_preview_source_ref(h,pos,0x43),&viewport)||
       !h->read(pos+0x87,&fraction,8)||!isfinite(fraction)||fraction<=0.||viewport<=0.)return 0;
    double min=0.,max=0.;
    if(ld_ws_motion_double(h,ld_preview_source_ref(h,pos,0x2f),&min)&&
       ld_ws_motion_double(h,ld_preview_source_ref(h,pos,0x33),&max)&&
       (pixels<min-.05||pixels>max+.05))return 1;
    /* Inside the valid page lattice, physical alignment restores glass. */
    return ld_ws_glass_page_moving(pixels,viewport,fraction);
}
__attribute__((used)) static void ld_ws_motion_composite(struct ld_dart_context *c){
    unsigned motion=0;uint64_t fpsr=0;
#if defined(__aarch64__)
    __asm__ volatile("mrs %0,fpsr":"=r"(fpsr));
#endif
    if(ld_ws_glass_pause_enabled()&&__atomic_load_n(&g_ws_is_laptop_mode,__ATOMIC_ACQUIRE)&&
       g_home_options.glass_enabled&&g_home_options.glass_icons){
        const struct ld_preview_heap h={.base=c->x[28]<<32,.null_obj=c->x[22],.read=ld_read_heap};
        uintptr_t fields=0,idle=0;
        if(h.read(c->x[26]+0x78,&fields,8)&&fields&&!(fields&7u)){
            uintptr_t ctrl=ld_ws_motion_static(&h,fields,0x4ca0);
            uintptr_t ws=ld_ws_motion_static(&h,fields,0x5078);
            int visible=0,open=0;
            uintptr_t visibility=ld_preview_source_ref(&h,ctrl,0x2b);
            if(ld_ws_motion_bool(&h,visibility,0x13,&visible)&&visible){
                if(ld_ws_motion_bool(&h,ctrl,0x2f,&open)&&!open)
                    motion|=LD_WS_MOTION_TRANSITION; /* closing before removal */
                double progress=0;
                uintptr_t rx=ld_ws_motion_static(&h,fields,0x2da0);
                if(ld_ws_motion_double(&h,ld_preview_source_ref(&h,rx,0x13),&progress)&&progress>0.&&progress<1.)
                    motion|=LD_WS_MOTION_TRANSITION;
                if(!(motion&LD_WS_MOTION_TRANSITION)&&h.read(c->x[27]+0x4640,&idle,8)&&
                   ld_preview_source_cid(&h,idle)){
                    if(ld_ws_motion_value_active(&h,ld_preview_source_ref(&h,ctrl,0x73),idle)||
                       ld_ws_motion_value_active(&h,ld_preview_source_ref(&h,ctrl,0x6f),idle)||
                       ld_ws_motion_value_active(&h,ld_preview_source_ref(&h,ctrl,0x6b),idle)||
                       ld_ws_motion_stagger(&h,ctrl,idle))
                        motion|=LD_WS_MOTION_TRANSITION;
                }
                if(ld_ws_motion_page_scrolling(&h,ws))motion|=LD_WS_MOTION_SCROLL;
            }
        }
    }
    /* Every submitted frame overwrites this scalar, including unknown or
     * detached state. No start/end latch, timers, or Dart object retained. */
    unsigned old=__atomic_exchange_n(&g_ws_glass_motion,motion,__ATOMIC_RELEASE);
    if(old!=motion&&g_home_options.debug_logging)
        ld_blog("ws icon motion state=%u",motion);
#if defined(__aarch64__)
    __asm__ volatile("msr fpsr,%0"::"r"(fpsr));
#else
    (void)fpsr;
#endif
}
/* Called only from the shared exact FlutterView.render call site's pre
 * observer after our independent AOT reader attestation succeeded. */
static __attribute__((unused)) void ld_ws_motion_scene_pre(struct ld_ws_ctx *w){
    struct ld_dart_context c={0};memcpy(c.x,w->x,sizeof c.x);
    ld_ws_motion_composite(&c);
}
static void ld_ws_motion_ui_install(const struct native_api *api,const ld_lib_info *lib){
#if defined(__aarch64__)
    static int attempted;
    if(attempted||!api||!api->hook||!g_home_options.glass_enabled||!g_home_options.glass_icons)return;
    attempted=1;
    for(unsigned i=0;i<sizeof ld_ws_glass_motion_sig/sizeof ld_ws_glass_motion_sig[0];i++)
        if(!ld_preview_diag_body(lib,ld_ws_glass_motion_sig[i].va,ld_ws_glass_motion_sig[i].n,ld_ws_glass_motion_sig[i].sha,NULL)){
            ld_blog("ws icon motion disabled: AOT mismatch +%lx",(unsigned long)ld_ws_glass_motion_sig[i].va);return;
        }
    if(ld_shared_scene_render_install(api,lib)){
        __atomic_store_n(&g_shared_scene_render_pre_observer,ld_ws_motion_scene_pre,__ATOMIC_RELEASE);
        ld_blog("ws icon motion shared scene observer ready");
    }
#else
    (void)api;(void)lib;
#endif
}
#endif
