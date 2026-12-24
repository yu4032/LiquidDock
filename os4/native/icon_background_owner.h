#ifndef LD_ICON_BACKGROUND_OWNER_H
#define LD_ICON_BACKGROUND_OWNER_H
/* Exact 1383 owner witness. No Dart reference survives this observation.
 * ShortcutIconWidget.buildDesktopIcon places only the animated glass
 * background in Stack.children[0], and the actual icon in children[1]. */
#include "preview_source.h"
static uintptr_t g_icon_bg_entry __attribute__((unused));
static inline int ld_icon_bg_witness(const struct ld_preview_heap *h,uintptr_t element,uintptr_t entry){
    if(!h||!element||!entry)return 0;
    uintptr_t widget=ld_preview_source_ref(h,element,0x17);
    uintptr_t state=ld_preview_source_ref(h,element,0x3f);
    if(ld_preview_source_cid(h,widget)!=0x2486u||!state||
       ld_preview_source_ref(h,state,0xb)!=widget||ld_preview_source_ref(h,state,0xf)!=element)return 0;
    uintptr_t builder=ld_preview_source_ref(h,element,7),bw=ld_preview_source_ref(h,builder,0x17);
    uintptr_t closure=ld_preview_source_ref(h,bw,0xb),code=0;
    if(ld_preview_source_cid(h,bw)!=0x25cbu||ld_preview_source_cid(h,closure)!=0x39u||
       !h->read(closure+0x1f,&code,8)||code!=entry)return 0;
    uintptr_t clip=ld_preview_source_ref(h,builder,7),cw=ld_preview_source_ref(h,clip,0x17);
    if(ld_preview_source_cid(h,cw)!=0x21d9u||ld_preview_source_ref(h,cw,0xb)!=bw||
       ld_preview_source_cid(h,ld_preview_source_ref(h,clip,0x3b))!=0x17f8u)return 0;
    int outer_seen=0,sized_seen=0;
    uintptr_t child=clip;
    for(unsigned i=0;i<12;i++){
        uintptr_t parent=ld_preview_source_ref(h,child,7);
        if(!parent||parent==child)return 0;
        uintptr_t pw=ld_preview_source_ref(h,parent,0x17),ch=ld_preview_source_ref(h,child,0x17);
        unsigned cid=ld_preview_source_cid(h,pw);
        if(cid==0x2485u)outer_seen=1;
        if(cid==0x21c9u&&outer_seen&&ld_preview_source_ref(h,pw,0xb)==ch)sized_seen=1;
        if(cid==0x2135u){
            uintptr_t list=ld_preview_source_ref(h,pw,0xb),arr=0;
            unsigned n=0;struct ld_preview_array_probe probe={0};
            return outer_seen&&sized_seen&&ld_preview_source_cid(h,ch)==0x25cbu&&
                ld_preview_source_array(h,list,&arr,&n,&probe)&&n==2&&
                ld_preview_source_ref(h,arr,0xf)==ch&&ld_preview_source_ref(h,arr,0x13)!=ch&&
                ld_preview_source_ref(h,arr,0x13)!=0;
        }
        child=parent;
    }
    return 0;
}
#endif
