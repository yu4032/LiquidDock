#ifndef LD_ICON_BACKGROUND_OWNER_H
#define LD_ICON_BACKGROUND_OWNER_H
/* Exact 1383 owner witness. No Dart reference survives this observation.
 * ShortcutIconWidget.buildDesktopIcon places only the animated glass
 * background in Stack.children[0], and the actual icon in children[1]. */
#include "preview_source.h"
static uintptr_t g_icon_bg_entry __attribute__((unused)),g_icon_bg_outer_entry __attribute__((unused));
static uintptr_t g_icon_bg_patch_a __attribute__((unused)),g_icon_bg_patch_b __attribute__((unused));
static int g_icon_bg_creator_ready __attribute__((unused));
/* Exact stock RenderObjectElement/RenderBackdropFilter/DebugCreator ABI.
 * No pointers are retained by LiquidDock; the VM owns both DebugCreator
 * references and executes its existing allocation/write barriers. */
static inline int ld_icon_bg_creator_needs_stock(const struct ld_preview_heap *h,uintptr_t element){
    uintptr_t w=ld_preview_source_ref(h,element,0x17);
    uintptr_t r=ld_preview_source_ref(h,element,0x3b);
    if(ld_preview_source_cid(h,w)!=0x21ddu||ld_preview_source_cid(h,r)!=0x17fau)return 0;
    uintptr_t creator=ld_preview_source_ref(h,r,0x17);
    return ld_preview_source_cid(h,creator)!=0x15e0u||ld_preview_source_ref(h,creator,7)!=element;
}
static inline uintptr_t ld_icon_bg_creator_element(const struct ld_preview_heap *h,uintptr_t layer,uintptr_t recipe){
    if(ld_preview_source_cid(h,layer)!=0x170du||ld_preview_source_cid(h,recipe)!=0x27bfu||
       ld_preview_source_ref(h,layer,0x4f)!=recipe)return 0;
    uintptr_t creator=ld_preview_source_ref(h,layer,0x3f);
    if(ld_preview_source_cid(h,creator)!=0x15e0u)return 0;
    uintptr_t element=ld_preview_source_ref(h,creator,7);
    if(ld_preview_source_cid(h,ld_preview_source_ref(h,element,0x17))!=0x21ddu)return 0;
    uintptr_t r=ld_preview_source_ref(h,element,0x3b);
    if(ld_preview_source_cid(h,r)!=0x17fau||ld_preview_source_ref(h,r,0x17)!=creator||
       ld_preview_source_ref(h,r,0x6f)!=recipe||
       ld_preview_source_ref(h,ld_preview_source_ref(h,r,0x33),0xb)!=layer)return 0;
    return element;
}
enum ld_icon_bg_stage {LD_ICON_BG_STATE=1,LD_ICON_BG_DIRECT_NOT_VERIFIED,LD_ICON_BG_BUILDER,LD_ICON_BG_CLIP,
    LD_ICON_BG_ANCESTORS,LD_ICON_BG_STACK,LD_ICON_BG_OK};
struct ld_icon_bg_probe {unsigned stage,direct,n,cid[12];uintptr_t branch_element;int allapps,drawer,small_folder;};
static inline int ld_icon_bg_patch_words_ok(int installed,const uint32_t a[9],const uint32_t b[9]){
    /* Attested 1383 registered 9-word replacement of each original Obx
     * allocation. Direct buildFolderGlass@147eb40 then branch to ClipRRect. */
    const uint32_t expected_a[9]={0x91402764u,0xf947a884u,0x97e6721eu,0xf81f83a0u,0x14000005u,
        0xd503201fu,0xd503201fu,0xd503201fu,0xd503201fu};
    const uint32_t expected_b[9]={0x91402764u,0xf947a884u,0x97f24423u,0xf81f83a0u,0x14000005u,
        0xd503201fu,0xd503201fu,0xd503201fu,0xd503201fu};
    return installed&&a&&b&&!memcmp(a,expected_a,sizeof expected_a)&&!memcmp(b,expected_b,sizeof expected_b);
}
/* Only an early-workload gate, never positive identity. Reference is an
 * attested maximum physical icon size; permit smaller logical/Dock/animated
 * variants. Unknown reference retains the previous conservative bounds. */
static inline int ld_icon_bg_size_candidate(double w,double h,double reference_px){
    double hi=isfinite(reference_px)&&reference_px>8?fmin(512.,2.0*reference_px+8.):512.;
    return isfinite(w)&&isfinite(h)&&w>=12&&h>=12&&w<=hi&&h<=hi&&fabs(w-h)<=fmin(w,h)*.2;
}
static inline int ld_icon_bg_closure(const struct ld_preview_heap *h,uintptr_t widget,uintptr_t entry){
    uintptr_t closure=ld_preview_source_ref(h,widget,0xb),code=0;
    return entry&&ld_preview_source_cid(h,widget)==0x25cbu&&ld_preview_source_cid(h,closure)==0x39u&&
        h->read(closure+0x1f,&code,8)&&code==entry;
}
static inline void ld_icon_bg_probe_cid(struct ld_icon_bg_probe *p,unsigned cid){if(p->n<12)p->cid[p->n++]=cid;}
static inline int ld_icon_bg_witness_checked(const struct ld_preview_heap *h,uintptr_t element,uintptr_t entry,
                                            uintptr_t outer_entry,int direct_verified,struct ld_icon_bg_probe *p){
    if(!p)return 0;
    memset(p,0,sizeof *p);p->stage=LD_ICON_BG_STATE;
    if(!h||!element||!entry||!outer_entry)return 0;
    uintptr_t widget=ld_preview_source_ref(h,element,0x17);
    uintptr_t state=ld_preview_source_ref(h,element,0x3f);
    ld_icon_bg_probe_cid(p,ld_preview_source_cid(h,widget));
    if(ld_preview_source_cid(h,widget)!=0x2486u||!state||
       ld_preview_source_ref(h,state,0xb)!=widget||ld_preview_source_ref(h,state,0xf)!=element)return 0;
    uintptr_t builder=ld_preview_source_ref(h,element,7),bw=ld_preview_source_ref(h,builder,0x17);
    uintptr_t clip=0,cw=0,clip_child=0;
    unsigned bc=ld_preview_source_cid(h,bw);ld_icon_bg_probe_cid(p,bc);
    if(bc==0x21d9u){
        p->direct=1;p->stage=LD_ICON_BG_DIRECT_NOT_VERIFIED;
        if(!direct_verified)return 0;
        clip=builder;cw=bw;clip_child=widget;
    }else{
        p->stage=LD_ICON_BG_BUILDER;
        if(!ld_icon_bg_closure(h,bw,entry))return 0;
        clip=ld_preview_source_ref(h,builder,7);cw=ld_preview_source_ref(h,clip,0x17);clip_child=bw;
        ld_icon_bg_probe_cid(p,ld_preview_source_cid(h,cw));
    }
    p->stage=LD_ICON_BG_CLIP;
    if(ld_preview_source_cid(h,cw)!=0x21d9u||ld_preview_source_ref(h,cw,0xb)!=clip_child||
       ld_preview_source_cid(h,ld_preview_source_ref(h,clip,0x3b))!=0x17f8u)return 0;
    p->stage=LD_ICON_BG_ANCESTORS;
    int outer_seen=0,sized_seen=0;
    uintptr_t child=clip;
    for(unsigned i=0;i<12;i++){
        uintptr_t parent=ld_preview_source_ref(h,child,7);
        if(!parent||parent==child)return 0;
        uintptr_t pw=ld_preview_source_ref(h,parent,0x17),ch=ld_preview_source_ref(h,child,0x17);
        unsigned cid=ld_preview_source_cid(h,pw);ld_icon_bg_probe_cid(p,cid);
        if(cid==0x2485u)outer_seen=1;
        if(cid==0x21c9u&&outer_seen&&ld_preview_source_ref(h,pw,0xb)==ch)sized_seen=1;
        if(cid==0x2135u){
            p->stage=LD_ICON_BG_STACK;
            uintptr_t list=ld_preview_source_ref(h,pw,0xb),arr=0;
            unsigned n=0;struct ld_preview_array_probe probe={0};
            /* Actual _addFolderBgAnim closure, still the first Stack child
             * after the independent inner background factory patches. */
            if(!(outer_seen&&sized_seen&&ld_icon_bg_closure(h,ch,outer_entry)&&
                ld_preview_source_array(h,list,&arr,&n,&probe)&&n==2&&
                ld_preview_source_ref(h,arr,0xf)==ch&&ld_preview_source_ref(h,arr,0x13)!=ch&&
                ld_preview_source_ref(h,arr,0x13)!=0))return 0;
            p->stage=LD_ICON_BG_OK;p->branch_element=child;return 1;
        }
        child=parent;
    }
    return 0;
}
/* Exact 1383: the outer Obx captures ShortcutIconWidget; only -104 is
 * the AllApps container. Require the actual LaptopCellScreen page Obx
 * ancestor too so a detached drag preview cannot inherit group identity. */
static inline int ld_icon_bg_allapps_witness(const struct ld_preview_heap *h,uintptr_t branch,
                                            uintptr_t outer_entry,uintptr_t page_entry){
    uintptr_t w=ld_preview_source_ref(h,branch,0x17);
    if(!ld_icon_bg_closure(h,w,outer_entry)||!page_entry)return 0;
    uintptr_t closure=ld_preview_source_ref(h,w,0xb),ctx=ld_preview_source_ref(h,closure,0x17);
    uint32_t count=0;
    if(ld_preview_source_cid(h,ctx)!=0x1du||!h->read(ctx+7,&count,4)||count!=1)return 0;
    uintptr_t owner=ld_preview_source_ref(h,ctx,0xf),ctrl=ld_preview_source_ref(h,owner,0x2b);
    uintptr_t item=ld_preview_source_ref(h,ctrl,0x15b);int64_t container=0;
    if(!item||!h->read(item+0x47,&container,8)||container!=-104)return 0;
    uintptr_t el=branch,screen_widget=0;
    for(unsigned i=0;i<128;i++){
        uintptr_t parent=ld_preview_source_ref(h,el,7);
        if(!parent||parent==el)return 0;
        el=parent;w=ld_preview_source_ref(h,el,0x17);
        if(screen_widget&&w==screen_widget)return 1;
        if(!screen_widget&&ld_icon_bg_closure(h,w,page_entry)){
            closure=ld_preview_source_ref(h,w,0xb);ctx=ld_preview_source_ref(h,closure,0x17);
            if(ld_preview_source_cid(h,ctx)!=0x1du||!h->read(ctx+7,&count,4)||count!=1)return 0;
            screen_widget=ld_preview_source_ref(h,ctx,0xf);if(!screen_widget)return 0;
        }
    }
    return 0;
}
/* The exact outer icon branch must actually descend from the
 * drawer category's attested TopFadeMask Element. Its ratio may be zero:
 * the widget remains in the tree even when paint bypasses ShaderMask. */
typedef int (*ld_icon_bg_drawer_proof_fn)(const struct ld_preview_heap *,uintptr_t,uintptr_t);
static inline int ld_icon_bg_drawer_witness(const struct ld_preview_heap *h,uintptr_t branch,
                                            uintptr_t outer_entry,uintptr_t drawer_entry,
                                            ld_icon_bg_drawer_proof_fn prove){
    if(!drawer_entry||!prove||!ld_icon_bg_closure(h,ld_preview_source_ref(h,branch,0x17),outer_entry))return 0;
    uintptr_t el=branch;
    for(unsigned i=0;i<256;i++){
        uintptr_t parent=ld_preview_source_ref(h,el,7);
        if(!parent||parent==el)return 0;
        el=parent;
        if(ld_preview_source_cid(h,ld_preview_source_ref(h,el,0x17))==0x2162u&&
           prove(h,el,drawer_entry))return 1;
    }
    return 0;
}
/* Dynamic 1x1 small folder witness: HyperMaterialWidget (cid_hmw) whose
 * direct parent Element has _FolderBackgroundState (cid_state), matching
 * widget/element back-pointers, and controller.model with span 1x1 and
 * matching widget id. Never matches large folders (sx != 1 || sy != 1). */
static inline int ld_small_folder_bg_witness_dyn(const struct ld_preview_heap *h,uintptr_t glass_el,
                                                 uint32_t cid_hmw,uint32_t cid_state,size_t model_off){
    if(!h||!glass_el||!h->id_off||!h->sx_off||!h->sy_off||!cid_hmw||!cid_state||!model_off)return 0;
    uintptr_t gw=ld_preview_source_ref(h,glass_el,0x17);
    if(ld_preview_source_cid(h,gw)!=cid_hmw)return 0;
    uintptr_t parent_el=ld_preview_source_ref(h,glass_el,7);
    uintptr_t state=ld_preview_source_ref(h,parent_el,0x3f);
    if(ld_preview_source_cid(h,state)!=cid_state||ld_preview_source_ref(h,state,0xf)!=parent_el)return 0;
    uintptr_t parent=ld_preview_source_ref(h,parent_el,0x17);
    if(!parent||parent!=ld_preview_source_ref(h,state,0xb))return 0;
    uintptr_t ctrl=ld_preview_source_ref(h,parent,0x13);
    uintptr_t model=ld_preview_source_ref(h,ctrl,model_off);
    int64_t id=-1,wid=-1,sx=-1,sy=-1;
    if(!model||!h->read(model+h->id_off,&id,sizeof id)||id<=0||
       !h->read(model+h->sx_off,&sx,sizeof sx)||!h->read(model+h->sy_off,&sy,sizeof sy)||
       sx!=1||sy!=1||!h->read(parent+0xb,&wid,sizeof wid)||wid!=id)return 0;
    return 1;
}
static inline int ld_small_folder_bg_witness(const struct ld_preview_heap *h,uintptr_t glass_el){
    return ld_small_folder_bg_witness_dyn(h,glass_el,0x2486u,0x1f54u,0x83u);
}
static inline int ld_icon_bg_probe_scope(const struct ld_icon_bg_probe *p){
    return p->small_folder?3:p->allapps?1:p->drawer?2:0;
}
#endif
