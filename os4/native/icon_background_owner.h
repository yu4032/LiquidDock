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
/* Report the render object only together with an exact, live creator match.
 * Both results stay inside this synchronous UI observation. */
static inline uintptr_t ld_icon_bg_creator_element(const struct ld_preview_heap *h,uintptr_t layer,uintptr_t recipe,
                                                  uintptr_t *render){
    *render=0;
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
    *render=r;return element;
}
enum ld_icon_bg_stage {LD_ICON_BG_STATE=1,LD_ICON_BG_DIRECT_NOT_VERIFIED,LD_ICON_BG_BUILDER,LD_ICON_BG_CLIP,
    LD_ICON_BG_ANCESTORS,LD_ICON_BG_STACK,LD_ICON_BG_OK};
struct ld_icon_bg_probe {unsigned stage,direct,n,cid[12];uintptr_t branch_element;int allapps,drawer,workspace;};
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
    if(!entry||ld_preview_source_cid(h,widget)!=0x25cbu)return 0;
    uintptr_t closure=ld_preview_source_ref(h,widget,0xb),code=0;
    return ld_preview_source_cid(h,closure)==0x39u&&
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
    unsigned widget_cid=ld_preview_source_cid(h,widget);ld_icon_bg_probe_cid(p,widget_cid);
    if(widget_cid!=0x2486u||!state||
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
    uintptr_t child=clip,ch=cw;
    for(unsigned i=0;i<12;i++){
        uintptr_t parent=ld_preview_source_ref(h,child,7);
        if(!parent||parent==child)return 0;
        uintptr_t pw=ld_preview_source_ref(h,parent,0x17);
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
        child=parent;ch=pw;
    }
    return 0;
}
/* UI mutator only, within a single native observation (no Dart calls).
 * In this ABI Element.parent and Element.widget are 16 bytes apart. Read
 * them together instead of entering process_vm_readv twice per ancestor.
 * Preserve the exact-field fallback if the combined range is unreadable. */
struct ld_icon_bg_ancestor {uintptr_t el,next,widget;};
static inline int ld_icon_bg_ancestor_next(const struct ld_preview_heap *h,struct ld_icon_bg_ancestor *it){
    uintptr_t el=it->next;
    if(!el||el==it->el)return 0;
    it->el=el;uint32_t fields[5];
    if(h->read(el+7,fields,sizeof fields)){
        it->next=ld_preview_source_decode(h,fields[0]);
        it->widget=ld_preview_source_decode(h,fields[4]);
    }else{
        it->next=ld_preview_source_ref(h,el,7);
        it->widget=ld_preview_source_ref(h,el,0x17);
    }
    return 1;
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
    struct ld_icon_bg_ancestor it={.el=branch,.next=ld_preview_source_ref(h,branch,7)};
    uintptr_t screen_widget=0;
    for(unsigned i=0;i<128&&ld_icon_bg_ancestor_next(h,&it);i++){
        w=it.widget;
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
    struct ld_icon_bg_ancestor it={.el=branch,.next=ld_preview_source_ref(h,branch,7)};
    for(unsigned i=0;i<256&&ld_icon_bg_ancestor_next(h,&it);i++){
        if(ld_preview_source_cid(h,it.widget)==0x2162u&&prove(h,it.el,drawer_entry))return 1;
    }
    return 0;
}
/* Only the actual CellScreen.build Obx closure, then the captured exact
 * CellScreen widget ancestor, then an actual Workspace.build Obx closure
 * and its captured exact Workspace ancestor authorize this positive scope.
 * A model container alone or unclassified ordinary icon is not proof. */
static inline int ld_icon_bg_function_context(const struct ld_preview_heap*h,uintptr_t widget,
                                               uintptr_t fn,unsigned count,uintptr_t *context){
    if(!fn||ld_preview_source_cid(h,widget)!=0x25cbu)return 0;
    uintptr_t closure=ld_preview_source_ref(h,widget,0xb),entry=0,expected=0;
    if(ld_preview_source_cid(h,closure)!=0x39u||ld_preview_source_ref(h,closure,0x13)!=fn||
       !h->read(fn+7,&expected,8)||!expected||!h->read(closure+0x1f,&entry,8)||entry!=expected)return 0;
    uintptr_t ctx=ld_preview_source_ref(h,closure,0x17);uint32_t n=0;
    if(ld_preview_source_cid(h,ctx)!=0x1du||!h->read(ctx+7,&n,4)||n!=count)return 0;
    *context=ctx;return 1;
}
static inline int ld_icon_bg_workspace_witness(const struct ld_preview_heap*h,uintptr_t branch,
        uintptr_t outer_entry,uintptr_t workspace,uintptr_t cell_fn,const uintptr_t workspace_fns[3]){
    if(!workspace||!cell_fn||!workspace_fns[0]||!workspace_fns[1]||!workspace_fns[2])return 0;
    uintptr_t w=ld_preview_source_ref(h,branch,0x17);
    if(!ld_icon_bg_closure(h,w,outer_entry))return 0;
    uintptr_t closure=ld_preview_source_ref(h,w,0xb),ctx=ld_preview_source_ref(h,closure,0x17);
    uint32_t count=0;
    if(ld_preview_source_cid(h,ctx)!=0x1du||!h->read(ctx+7,&count,4)||count!=1)return 0;
    uintptr_t owner=ld_preview_source_ref(h,ctx,0xf),ctrl=ld_preview_source_ref(h,owner,0x2b);
    uintptr_t item=ld_preview_source_ref(h,ctrl,0x15b);int64_t container=0;
    if(!item||!h->read(item+0x47,&container,8)||container!=-100)return 0;
    uintptr_t cell_widget=0,workspace_widget=0;unsigned phase=0;
    struct ld_icon_bg_ancestor it={.el=branch,.next=ld_preview_source_ref(h,branch,7)};
    for(unsigned i=0;i<256&&ld_icon_bg_ancestor_next(h,&it);i++){
        w=it.widget;
        if(phase==0&&ld_icon_bg_function_context(h,w,cell_fn,3,&ctx)){
            if(ld_preview_source_ref(h,ctx,0x13)!=workspace)return 0;
            cell_widget=ld_preview_source_ref(h,ctx,0xf);if(!cell_widget)return 0;phase=1;
        }else if(phase==1&&w==cell_widget){phase=2;}
        else if(phase==2){
            for(unsigned f=0;f<3;f++)if(ld_icon_bg_function_context(h,w,workspace_fns[f],4,&ctx)){
                workspace_widget=ld_preview_source_ref(h,ctx,0xf);if(!workspace_widget)return 0;phase=3;break;
            }
        }else if(phase==3&&w==workspace_widget)return 1;
    }
    return 0;
}
static inline int ld_icon_bg_probe_scope(const struct ld_icon_bg_probe *p){
    return p->allapps?1:p->drawer?2:p->workspace?3:0;
}
#endif
