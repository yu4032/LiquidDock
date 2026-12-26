#ifndef LD_STATIC_BACKGROUND_UI_H
#define LD_STATIC_BACKGROUND_UI_H
#include "static_background_sig.h"

/* GetInstance.find@95f378 reads the live registry at fields+0x2518;
 * getDependency@95f66c reads the initialized object at factory+0x13.
 * Cache only the key's scalar index, revalidate the current array and key
 * on every read. Never retain a Dart object or call into Dart. */
static uintptr_t ld_static_bg_edit_controller(const struct ld_preview_heap *h,uintptr_t fields){
    uintptr_t ctrl=ld_ws_motion_static(h,fields,0x3f68u);
    if(ctrl)return ctrl;
    uintptr_t map=ld_ws_motion_static(h,fields,0x2518u);
    uintptr_t arr=ld_preview_source_ref(h,map,0xfu);
    uint32_t len=0;
    if(ld_preview_source_cid(h,arr)!=LD_PREVIEW_1383_ARRAY_CID||
       !h->read(arr+0xbu,&len,4)||(len&3u)||len>8192u)return 0;
    static __thread unsigned hint=UINT32_MAX;
    for(unsigned attempt=0;attempt<2;attempt++){
        unsigned first=attempt==0?hint:0u,end=attempt==0?hint+2u:len/2u;
        if(first>=len/2u||end>len/2u)continue;
        for(unsigned i=first;i<end;i+=2u){
            uintptr_t k=ld_preview_source_ref(h,arr,0xfu+4u*i);
            uint32_t n=0;char key[22];
            if(!k||!h->read(k+7,&n,4)||n!=sizeof key*2u||
               !h->read(k+15,key,sizeof key)||memcmp(key,"EditModeGetxController",sizeof key))continue;
            uintptr_t factory=ld_preview_source_ref(h,arr,0xfu+4u*(i+1u));
            ctrl=ld_preview_source_ref(h,factory,0x13u);
            if(ctrl){hint=i;return ctrl;}
        }
    }
    return 0;
}

static inline int ld_static_bg_rx_false(const struct ld_preview_heap*h,uintptr_t owner,unsigned offset){
    int flag=1;
    return ld_ws_motion_bool(h,ld_preview_source_ref(h,owner,offset),0x13u,&flag)&&!flag;
}

/* The actual DesktopState (CID 0xaf7, constructor/allocate stub attested)
 * with no desktop substate is stricter than "not laptop". AllApps, open
 * folders, recents and unknown states are rejected. DragStateListenerManager
 * onDragStart/onDragEnd publish the live Rx at +0xf; the edit flags include
 * quick edit and shortcut menu. Unknown/missing values always fail closed. */
static int ld_static_bg_read_ui_reason(const struct ld_dart_context *c,int *reason){
    *reason=1;
    if(!c||!ld_static_bg_ready())return 0;
    const struct ld_preview_heap h={.base=c->x[28]<<32,.null_obj=c->x[22],.read=ld_read_heap};
    uintptr_t fields=0;
    if(!h.read(c->x[26]+0x78u,&fields,8)||!fields||(fields&7u))return 0;
    *reason=2;
    uintptr_t machine=ld_ws_motion_static(&h,fields,0x3300u);
    uintptr_t state=ld_preview_source_ref(&h,machine,0x57u);
    uintptr_t sub=ld_preview_source_ref(&h,machine,0x1bu);
    uint32_t n=1;
    if(ld_preview_source_cid(&h,state)!=0xaf7u||
       (ld_preview_source_cid(&h,sub)!=LD_PREVIEW_1383_GROWABLE_CID&&ld_preview_source_cid(&h,sub)!=LD_PREVIEW_1383_ARRAY_CID)||
       !h.read(sub+0xbu,&n,4)||n)return 0;
    *reason=3;
    uintptr_t drag=ld_ws_motion_static(&h,fields,0x3d00u);
    int end_guard=1;
    if(ld_preview_source_cid(&h,drag)!=0xab6u||!ld_static_bg_rx_false(&h,drag,0xfu)||
       !ld_ws_motion_bool(&h,drag,0x33u,&end_guard)||end_guard)return 0;
    *reason=4;
    uintptr_t edit=ld_static_bg_edit_controller(&h,fields);
    if(!edit||!ld_static_bg_rx_false(&h,edit,0x87u)||
       !ld_static_bg_rx_false(&h,edit,0x53u)||!ld_static_bg_rx_false(&h,edit,0x5bu))return 0;
    /* AllApps can begin its overlay transition before desktop state commits. */
    *reason=5;
    uintptr_t apps=ld_ws_motion_static(&h,fields,0x46d0u);int open=1;
    if(ld_preview_source_cid(&h,apps)!=0xa1cu||!ld_ws_motion_bool(&h,apps,0x3fu,&open)||open)return 0;
    *reason=0;return 1;
}
static int ld_static_bg_read_ui(const struct ld_dart_context *c){
    int reason=0,ok=ld_static_bg_read_ui_reason(c,&reason);
    if(ld_static_bg_requested()&&__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)){
        static __thread int last=-1;
        if(last!=reason){last=reason;ld_blog("static background UI admission=%d reason=%d",ok,reason);}
    }
    return ok;
}
static void ld_static_bg_attest(const ld_lib_info *lib){
    if(!ld_static_bg_requested()||__atomic_load_n(&g_ld_static_bg_reader_ready,__ATOMIC_ACQUIRE))return;
    static int attempted;
    if(attempted)return;
    attempted=1;
    for(unsigned i=0;i<sizeof ld_static_bg_sig/sizeof ld_static_bg_sig[0];i++)
        if(!ld_preview_diag_body(lib,ld_static_bg_sig[i].va,ld_static_bg_sig[i].n,ld_static_bg_sig[i].sha,NULL)){
            ld_blog("static background unavailable: AOT mismatch +%lx",(unsigned long)ld_static_bg_sig[i].va);return;
        }
    __atomic_store_n(&g_ld_static_bg_reader_ready,1,__ATOMIC_RELEASE);
    ld_blog("static background UI state reader verified");
}
#endif
