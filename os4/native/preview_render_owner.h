#ifndef LD_PREVIEW_RENDER_OWNER_H
#define LD_PREVIEW_RENDER_OWNER_H
/* 1383 only. A returned GlassWidget is only a filter RECIPE.
 * Native creation is lazy in BackdropFilterLayer.addToScene. At a later
 * actual RenderObject update observe the current filter after its setter,
 * including the old material retained when equal; never force construction. */
#include "preview_owner_sig.h"
#include "icon_background_owner.h"
#include "icon_background_owner_sig.h"
#include "drawer_mask_owner.h"
static void *g_orig_preview_render_owner __attribute__((used));
static uintptr_t g_owner_return;
static uintptr_t g_icon_bg_allapps_page_entry;
static int g_owner_attempted;
static int g_icon_stack_diag_ready;
static const struct {uintptr_t va;size_t n;unsigned char sha[32];} ld_icon_stack_diag_sig[]={
    {0x1ab68a4u,148u,{0xd9,0xd5,0x61,0x59,0xe6,0x25,0x72,0x83,0xa9,0x1f,0x34,0x46,0x01,0x13,0xbe,0x1e,0x19,0x57,0xe8,0x13,0x1b,0x79,0xe9,0xe0,0xc6,0x48,0x3a,0x35,0x72,0x28,0x1c,0xd9}},
    {0x1f788dcu,12u,{0x11,0xab,0xbb,0x25,0xe1,0x07,0x1d,0x91,0x6a,0xd1,0x77,0x37,0xf0,0x45,0x4a,0xc3,0x0c,0x15,0x63,0x41,0x47,0xc3,0xd9,0x44,0xd4,0x84,0xe0,0xf0,0x1f,0x28,0x89,0x6e}},
    {0x12a3560u,1284u,{0x7f,0xdd,0x5b,0xf6,0xa8,0x1e,0x67,0xf2,0xc2,0x2a,0x64,0x79,0xa0,0x4d,0xc7,0x9c,0x85,0x17,0xb8,0x5e,0x70,0x7e,0x02,0xfa,0xf7,0x62,0x34,0x48,0xa8,0xb4,0x0c,0xac}},
    {0x123ac98u,640u,{0xcb,0x5f,0xd4,0x3e,0xd1,0x06,0xea,0x5d,0xa7,0x95,0xce,0x0b,0x9a,0x5e,0xd8,0x55,0x21,0x12,0x06,0xd9,0x13,0x51,0xd7,0xf6,0x8d,0xf2,0xb1,0xea,0xd6,0x28,0xbd,0x98}},
    {0x1242dacu,188u,{0xe4,0x0e,0x21,0x17,0x36,0x21,0xb1,0xe3,0xd2,0xa0,0xa8,0x48,0x85,0x19,0x10,0xaa,0x96,0xa2,0xc2,0xca,0xdd,0xdf,0x50,0x72,0x96,0x7c,0x89,0x2c,0xf4,0xf9,0x7f,0xe0}},
    {0x967688u,232u,{0x81,0xbc,0xbe,0x3a,0x63,0x43,0x07,0xe9,0xb7,0x14,0x0e,0x16,0xca,0x61,0xa9,0x5e,0xf2,0x7e,0x55,0x41,0x8b,0x4d,0xe7,0xa2,0x6b,0xa5,0x76,0xf6,0x73,0x6b,0xa8,0x91}},
    {0x1c74280u,12u,{0x44,0x2d,0x52,0x45,0x0d,0xbc,0x96,0xce,0xd9,0xcf,0x92,0x7d,0x35,0xec,0xa0,0xe6,0x0b,0x4a,0x31,0xbc,0x78,0x0d,0x2c,0xf4,0x2f,0xb3,0x30,0x32,0xdc,0x93,0x89,0x14}},
    {0x1c74300u,12u,{0x2b,0xe7,0x6f,0xa6,0xd5,0xc2,0x6e,0xcf,0x3d,0x40,0xb5,0x27,0xec,0x74,0xe9,0x34,0xbc,0x2c,0x21,0xc8,0x57,0xf4,0xc7,0xab,0x1b,0x73,0xe9,0xdf,0x6a,0xb2,0xcd,0xf3}},
    {0x1c74c4cu,12u,{0xd5,0x17,0xf8,0x63,0x51,0xfb,0xb2,0xd6,0xf7,0x01,0x8a,0x08,0x10,0x91,0xf4,0xf0,0x6e,0x59,0x8a,0xcc,0x6a,0x1c,0x48,0x76,0x39,0x18,0x78,0x9b,0xde,0xfc,0x5e,0x26}},
    {0x1e66898u,12u,{0xb3,0x13,0x30,0xc9,0x40,0xda,0xec,0xa5,0x34,0x16,0x5d,0x13,0xb2,0x3c,0xe2,0x86,0x7f,0xe0,0x6e,0x2e,0x1e,0xfa,0x8e,0xe9,0xfc,0xe7,0xa1,0x73,0xbc,0x7d,0xcc,0xc6}},
};

static int g_small_folder_owner_ready;
static uint32_t g_po_cid_render_bf = 0x17fau;
static uint32_t g_po_cid_hmw = 0x2486u;
static uint32_t g_po_cid_folder_state = 0x1f54u;
static uint32_t g_po_cid_native_filter = 0x2de2u;
static uint32_t g_po_cid_recipe = 0x27bfu; /* 0 in dynamic mode: verified via native->[+0xb]==recipe */
static size_t g_po_filter_off = 0x6fu;
static size_t g_po_native_filter_off = 0x143u;
static inline int ld_icon_bg_enabled(void){return g_icon_bg_entry&&g_home_options.glass_enabled&&g_home_options.glass_icons;}
static inline int ld_small_folder_bg_enabled(void){
    return __atomic_load_n(&g_small_folder_owner_ready,__ATOMIC_ACQUIRE)&&
           g_home_options.glass_enabled&&
           g_ld_off.item_id&&g_ld_off.item_span_x&&g_ld_off.item_span_y;
}
static inline int ld_icon_or_small_folder_bg_enabled(void){
    return ld_icon_bg_enabled()||ld_small_folder_bg_enabled();
}
static void ld_icon_bg_attest(const ld_lib_info *lib){
    static int attempted;
    if(attempted||!g_home_options.glass_enabled)return;
    attempted=1;
    /* Reference only narrows optional owner search scheduling. Attest it
     * independently of the large-folder paging feature, if not already set. */
    if(!g_preview_reference_ok){
        g_preview_reference_ok=1;
        for(size_t i=0;i<sizeof(ld_preview_reference_sig)/sizeof(ld_preview_reference_sig[0]);i++)
            if(!ld_preview_diag_body(lib,ld_preview_reference_sig[i].va,ld_preview_reference_sig[i].n,ld_preview_reference_sig[i].sha,NULL)){
                g_preview_reference_ok=0;break;
            }
    }
    g_icon_bg_creator_ready=1;
    for(size_t i=0;i<sizeof(ld_icon_bg_creator_sig)/sizeof(ld_icon_bg_creator_sig[0]);i++)
        if(!ld_preview_diag_body(lib,ld_icon_bg_creator_sig[i].va,ld_icon_bg_creator_sig[i].n,ld_icon_bg_creator_sig[i].sha,NULL)){
            g_icon_bg_creator_ready=0;break;
        }
    if(!g_home_options.glass_icons)return;
    for(size_t i=0;i<sizeof(ld_icon_bg_sig)/sizeof(ld_icon_bg_sig[0]);i++)
        if(!ld_preview_diag_body(lib,ld_icon_bg_sig[i].va,ld_icon_bg_sig[i].n,ld_icon_bg_sig[i].sha,NULL)){
            ld_blog("icon exterior owner disabled: mismatch +%lx",(unsigned long)ld_icon_bg_sig[i].va);return;
        }
    if(!ld_vaddr_to_runtime(lib,0x1ae26acu,&g_icon_bg_outer_entry)||
       !ld_vaddr_to_runtime(lib,0x1ae22c0u,&g_icon_bg_patch_a)||
       !ld_vaddr_to_runtime(lib,0x17edaacu,&g_icon_bg_patch_b)||
       !ld_vaddr_to_runtime(lib,0x17edb08u,&g_icon_bg_entry))return;
    int allapps_ok=1;
    for(size_t i=0;i<sizeof ld_icon_bg_allapps_sig/sizeof ld_icon_bg_allapps_sig[0];i++)
        if(!ld_preview_diag_body(lib,ld_icon_bg_allapps_sig[i].va,ld_icon_bg_allapps_sig[i].n,ld_icon_bg_allapps_sig[i].sha,NULL)){allapps_ok=0;break;}
    if(allapps_ok)ld_vaddr_to_runtime(lib,0x1843534,&g_icon_bg_allapps_page_entry);
    g_icon_stack_diag_ready=1;
    for(size_t i=0;i<sizeof ld_icon_stack_diag_sig/sizeof ld_icon_stack_diag_sig[0];i++)
        if(!ld_preview_diag_body(lib,ld_icon_stack_diag_sig[i].va,ld_icon_stack_diag_sig[i].n,ld_icon_stack_diag_sig[i].sha,NULL)){
            g_icon_stack_diag_ready=0;break;
        }
    (void)ld_drawer_mask_widget_attest(lib);
    ld_blog("icon exterior background owner witness ready (stock creator=%d allapps=%d)",g_icon_bg_creator_ready,g_icon_bg_allapps_page_entry!=0);
}
/* 1383 only. Use Flutter's stock creator plumbing to avoid a root Element
 * DFS for every newly materialized backdrop. Route the register-only helper
 * through its existing allocation and managed store, not a native ref table.
 * The paint guard's one-word change enables only the existing copy in
 * RenderBackdropFilter.paint. No isolate-wide tracing is enabled. */
static int g_icon_bg_direct_creator_ready __attribute__((used));
static void *g_orig_icon_bg_creator __attribute__((used));
static uintptr_t g_icon_bg_creator_resume __attribute__((used));
static uintptr_t g_icon_bg_creator_mount_lr,g_icon_bg_creator_update_lr;
#if defined(__aarch64__)
__attribute__((naked,used)) static void ld_icon_bg_creator_stock_body(void){
    __asm__ volatile(
        "stp x29, x30, [x15, #-16]!\n"
        "mov x29, x15\n"
        "sub x15, x15, #16\n"
        "mov x2, x1\n"
        "stur x1, [x29, #-8]\n"
        "adrp x16, g_icon_bg_creator_resume\n"
        "ldr x16, [x16, :lo12:g_icon_bg_creator_resume]\n"
        "br x16\n");
}
__attribute__((used)) static void ld_icon_bg_route_creator(struct ld_dart_context *c){
    c->reserved=(uintptr_t)g_orig_icon_bg_creator;
    /* Both workspace pages and the ordinary drawer lazily materialize the
     * same Flutter BackdropFilter. The creator ABI is not mode-dependent. */
    if(!__atomic_load_n(&g_icon_bg_direct_creator_ready,__ATOMIC_ACQUIRE)||
       !ld_icon_or_small_folder_bg_enabled()||
       (c->x[30]!=g_icon_bg_creator_mount_lr&&c->x[30]!=g_icon_bg_creator_update_lr))return;
    const struct ld_preview_heap h={.base=c->x[28]<<32,.null_obj=c->x[22],.read=ld_read_heap};
    if(ld_icon_bg_creator_needs_stock(&h,c->x[1])||
       (!__atomic_load_n(&g_ws_is_laptop_mode,__ATOMIC_ACQUIRE)&&ld_drawer_mask_creator_needs_stock(&h,c->x[1])))
        c->reserved=(uintptr_t)ld_icon_bg_creator_stock_body;
}
LD_DART_ROUTED_OBSERVER(repl_icon_bg_creator_routed,ld_icon_bg_route_creator)
/* Most RenderObjectElements are unrelated: no C bridge, no checked-heap
 * syscalls and no allocation for them. x16/x17 are scratch at this exact
 * Dart function entry; x1 is the stock live Element argument. */
__attribute__((naked,used)) static void repl_icon_bg_creator(void){
    __asm__ volatile(
        "adrp x16, g_icon_bg_direct_creator_ready\n"
        "add x16, x16, :lo12:g_icon_bg_direct_creator_ready\n"
        "ldar w16, [x16]\n"
        "cbz w16, 1f\n"
        "tbz w1, #0, 1f\n"
        "cmp w1, w22\n"
        "b.eq 1f\n"
        "ldur w16, [x1, #0x17]\n"
        "tbz w16, #0, 1f\n"
        "cmp w16, w22\n"
        "b.eq 1f\n"
        "add x16, x16, x28, lsl #32\n"
        "ldur w16, [x16, #-1]\n"
        "ubfx w16, w16, #12, #20\n"
        "mov w17, #0x21dd\n"
        "cmp w16, w17\n"
        "b.eq repl_icon_bg_creator_routed\n"
        "mov w17, #0x2162\n"
        "cmp w16, w17\n"
        "b.eq repl_icon_bg_creator_routed\n"
        "1: adrp x16, g_orig_icon_bg_creator\n"
        "ldr x16, [x16, :lo12:g_orig_icon_bg_creator]\n"
        "br x16\n");
}
static void ld_icon_bg_direct_creator_install(const struct native_api *api,const ld_lib_info *lib){
    static int attempted;
    if(attempted||!g_icon_bg_creator_ready||!ld_icon_or_small_folder_bg_enabled())return;
    attempted=1;
    for(size_t i=0;i<sizeof ld_icon_bg_creator_route_sig/sizeof ld_icon_bg_creator_route_sig[0];i++)
        if(!ld_preview_diag_body(lib,ld_icon_bg_creator_route_sig[i].va,ld_icon_bg_creator_route_sig[i].n,ld_icon_bg_creator_route_sig[i].sha,NULL)){
            ld_blog("icon direct creator disabled: caller ABI mismatch");return;
        }
    uintptr_t entry=0,guard=0;
    if(!ld_vaddr_to_runtime(lib,0x131147c,&entry)||
       !ld_vaddr_to_runtime(lib,0x131149c,&g_icon_bg_creator_resume)||
       !ld_vaddr_to_runtime(lib,0x13170e0,&g_icon_bg_creator_mount_lr)||
       !ld_vaddr_to_runtime(lib,0x13113c4,&g_icon_bg_creator_update_lr)||
       !ld_vaddr_to_runtime(lib,0x125426c,&guard)||
       !ld_hook_site_safe(entry,"icon direct creator")||
       !ld_pin_code_pages_soft(entry,16))return;
    if(api->hook((void*)entry,(void*)repl_icon_bg_creator,&g_orig_icon_bg_creator)!=0||!g_orig_icon_bg_creator){
        ld_blog("icon direct creator disabled: helper hook failed");return;
    }
    /* Stock paint copies RenderObject.debugCreator to Layer.debugCreator
     * with its original GC write barrier. Only skip its trace-enable test;
     * render objects without a populated creator still propagate null. */
    int rc=ld_patch_text_word(guard,0x37200320u,0xd503201fu);
    if(rc==0){
        __atomic_store_n(&g_icon_bg_direct_creator_ready,1,__ATOMIC_RELEASE);
    }
    ld_blog("icon direct creator ready=%d guard_rc=%d",g_icon_bg_direct_creator_ready,rc);
}
#else
static inline void ld_icon_bg_direct_creator_install(const struct native_api *api,const ld_lib_info *lib){(void)api;(void)lib;}
#endif
static inline int ld_icon_bg_direct_verified(void){
    uint32_t a[9],b[9];
    if(!__atomic_load_n(&g_icon_glass_container_patched,__ATOMIC_ACQUIRE)||!g_icon_bg_patch_a||!g_icon_bg_patch_b||
       !ld_read_heap(g_icon_bg_patch_a,a,sizeof a)||!ld_read_heap(g_icon_bg_patch_b,b,sizeof b))return 0;
    return ld_icon_bg_patch_words_ok(1,a,b);
}
static int ld_icon_bg_element_checked(const struct ld_dart_context *c,uintptr_t glass_el,struct ld_icon_bg_probe *p){
    if(!ld_icon_or_small_folder_bg_enabled()){memset(p,0,sizeof *p);return 0;}
    const struct ld_preview_heap h={.base=c->x[28]<<32,.null_obj=c->x[22],.read=ld_read_heap,
        .id_off=(unsigned)g_ld_off.item_id,.sx_off=(unsigned)g_ld_off.item_span_x,.sy_off=(unsigned)g_ld_off.item_span_y};
    int ok=0;
    if(ld_icon_bg_enabled()){
        ok=ld_icon_bg_witness_checked(&h,glass_el,g_icon_bg_entry,g_icon_bg_outer_entry,ld_icon_bg_direct_verified(),p);
        if(ok&&__atomic_load_n(&g_ws_is_laptop_mode,__ATOMIC_ACQUIRE)&&g_icon_bg_allapps_page_entry){
            uintptr_t fn=0,entry=0;
            if(ld_read_heap(c->x[27]+0x101248,&fn,8)&&(fn&1)&&
               ld_read_heap(fn+7,&entry,8)&&entry==g_icon_bg_allapps_page_entry)
                p->allapps=ld_icon_bg_allapps_witness(&h,p->branch_element,g_icon_bg_outer_entry,entry);
        }
        if(ok&&!p->allapps&&g_drawer_mask_builder_entry){
            uintptr_t fn=0,entry=0;
            /* The live function loaded by the stock category mask builder
             * resolves to the independently attested closure entry. */
            if(ld_read_heap(c->x[27]+0x109508,&fn,8)&&(fn&1)&&
               ld_read_heap(fn+7,&entry,8)&&entry==g_drawer_mask_builder_entry)
                p->drawer=ld_icon_bg_drawer_witness(&h,p->branch_element,g_icon_bg_outer_entry,
                                                    entry,ld_drawer_mask_widget_witness);
        }
    }else{
        memset(p,0,sizeof *p);
    }
    if(!ok&&ld_small_folder_bg_enabled()&&
       ld_small_folder_bg_witness_dyn(&h,glass_el,g_po_cid_hmw,g_po_cid_folder_state,
                                      g_icon_model_off?g_icon_model_off:0x83u)){
        p->small_folder=1;p->stage=LD_ICON_BG_OK;return 1;
    }
    return ok;
}
static inline void ld_icon_bg_report(const char *path,int found,const struct ld_icon_bg_probe *p,unsigned nodes){
    if(!__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED))return;
    static unsigned reports_ok,reports_found,reports_missing;
    unsigned *reports=p->stage==LD_ICON_BG_OK?&reports_ok:(found?&reports_found:&reports_missing);
    if(ld_preview_diag_claim(reports,1,p->stage==LD_ICON_BG_OK?12u:(found?20u:8u)))ld_blog("icon exterior owner %s target=%d stage=%u direct=%u nodes=%u cids=%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%x",
        path,found,p->stage,p->direct,nodes,p->cid[0],p->cid[1],p->cid[2],p->cid[3],p->cid[4],p->cid[5],p->cid[6],p->cid[7],p->cid[8],p->cid[9],p->cid[10],p->cid[11]);
}
/* Current retained render element, not a retained Dart pointer. Native filter
 * may not yet exist on first build; lazy addToScene observer covers that case. */
static void ld_icon_bg_retained(const struct ld_dart_context *c,uintptr_t element,uintptr_t glass_el){
    if(!ld_icon_or_small_folder_bg_enabled()||!__atomic_load_n(&g_glass_shared_scope_ready,__ATOMIC_ACQUIRE))return;
    uintptr_t render=ld_preview_diag_ref(c,element,0x3b),arg=0;
    if(ld_preview_diag_cid(render)!=g_po_cid_render_bf||!ld_read_heap(c->x[29]-0x18,&arg,8)||arg!=render)return;
    uintptr_t recipe=ld_preview_diag_ref(c,render,g_po_filter_off),native=ld_preview_diag_ref(c,recipe,g_po_native_filter_off),carrier,field,holder,filter,vt,shared=0;
    uintptr_t exact_shared=__atomic_load_n(&g_preview_scene_shared_entry,__ATOMIC_ACQUIRE);
    unsigned recipe_cid=ld_preview_diag_cid(recipe);
    if((g_po_cid_recipe?recipe_cid!=g_po_cid_recipe:recipe_cid<0x20u)||
       ld_preview_diag_cid(native)!=g_po_cid_native_filter||
       ld_preview_diag_ref(c,native,0xb)!=recipe||!(carrier=ld_preview_diag_ref(c,native,7))||
       !ld_read_heap(carrier+7,&field,8)||field<4096||(field&7u)||
       !ld_read_heap(field,&holder,8)||holder<4096||(holder&7u)||
       !ld_read_heap(holder+0x30,&filter,8)||filter<4096||(filter&7u)||
       !ld_read_heap(filter,&vt,8)||!vt||!exact_shared||
       !ld_read_heap(vt+0x10,&shared,8)||shared!=exact_shared)return;
    int before=ld_icon_bg_owner_get(filter);
    if(before<0)return; /* sticky exact conflicting owner */
    struct ld_icon_bg_probe p={0};int match=ld_icon_bg_element_checked(c,glass_el,&p);
    ld_icon_bg_owner_mark_scope(filter,match,ld_icon_bg_probe_scope(&p));
    if((match&&before==0)||(!match&&before==1))ld_icon_bg_report("retained",1,&p,0);

}
__attribute__((used)) static void ld_preview_render_owner(struct ld_dart_context *c) {
    if(c->x[30]!=g_owner_return ||
        (!ld_icon_or_small_folder_bg_enabled()&&!__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED) &&
         !__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE))) return;
    const uintptr_t element=c->x[2], widget=c->x[1];
    if (ld_preview_diag_ref(c,element,0x17)!=widget) return;
    uintptr_t glass_el=ld_preview_diag_ref(c,element,7);
    ld_icon_bg_retained(c,element,glass_el);
    if(!__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE)&&!__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED))return;
    uintptr_t glass_widget=ld_preview_diag_ref(c,glass_el,0x17);
    if (ld_preview_diag_cid(glass_widget)!=g_po_cid_hmw) return;
    uintptr_t parent_el=ld_preview_diag_ref(c,glass_el,7);
    uintptr_t state=ld_preview_diag_ref(c,parent_el,0x3f);
    if(ld_preview_diag_cid(state)!=g_po_cid_folder_state || ld_preview_diag_ref(c,state,0xf)!=parent_el) return;
    uintptr_t parent=ld_preview_diag_ref(c,parent_el,0x17);
    if (!parent || parent!=ld_preview_diag_ref(c,state,0xb)) return;
    uintptr_t ctrl=ld_preview_diag_ref(c,parent,0x13);
    int64_t id=-1,wid=-1,sx=-1,sy=-1;
    if (!ld_preview_diag_model(c->x[28]<<32,c->x[22],ctrl,&id,&sx,&sy) ||
        (sx==1 && sy==1) || !ld_read_heap(parent+0xb,&wid,sizeof wid) || wid!=id) return;
    uintptr_t render=ld_preview_diag_ref(c,element,0x3b),arg=0;
    if(ld_preview_diag_cid(render)!=g_po_cid_render_bf || !ld_read_heap(c->x[29]-0x18,&arg,8) || arg!=render) return;
    ld_preview_owner_refresh(c,ctrl,element,id);
    unsigned status=0;
    uintptr_t recipe=ld_preview_diag_ref(c,render,g_po_filter_off),native=0,carrier=0,field=0,holder=0,filter=0,vt=0,shared=0;
    uintptr_t exact_shared=__atomic_load_n(&g_preview_scene_shared_entry,__ATOMIC_ACQUIRE);
    unsigned recipe_cid=ld_preview_diag_cid(recipe);
    if(g_po_cid_recipe?recipe_cid==g_po_cid_recipe:recipe_cid>=0x20u) {
        native=ld_preview_diag_ref(c,recipe,g_po_native_filter_off);
        if(ld_preview_diag_cid(native)!=g_po_cid_native_filter) status=1; /* not materialized */
        else if(ld_preview_diag_ref(c,native,0xb)==recipe && (carrier=ld_preview_diag_ref(c,native,7)) &&
            ld_read_heap(carrier+7,&field,8) && field>=4096 && !(field&7) &&
            ld_read_heap(field,&holder,8) && holder>=4096 && !(holder&7) &&
            ld_read_heap(holder+0x30,&filter,8) && filter>=4096 && !(filter&7) &&
            ld_read_heap(filter,&vt,8) && vt &&
            (vt==__atomic_load_n(&g_glass_vt_expect,__ATOMIC_ACQUIRE) ||
             (exact_shared&&ld_read_heap(vt+0x10,&shared,8)&&shared==exact_shared)) &&
            __atomic_load_n(&g_glass_shared_scope_ready,__ATOMIC_ACQUIRE)) {
            __atomic_store_n(&ld_preview_owner_active,1,__ATOMIC_RELEASE);
            ld_preview_owner_put(filter,id);
            int64_t observed=ld_preview_owner_get(filter);
            status=observed==id?2u:(observed<0?4u:5u);
        } else status=3;
    }
    /* Log distinct stages even when the parent view is retained and updates
     * several times. No pointer or app identity is persisted. */
    static unsigned reports;
    static __thread struct ld_preview_diag_seen seen[LD_PREVIEW_DIAG_SEEN_MAX];
    struct ld_preview_diag_sample s={.id=id,.sx=sx,.sy=sy,.index=status,.status=status};
    if(__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED) && ld_preview_diag_new_sample(seen,&s) && ld_preview_diag_claim(&reports,1,80))
        LD_PREVIEW_RECORD("preview owner render id=%lld span=%lldx%lld status=%u", (long long)id,(long long)sx,(long long)sy,status);
}
LD_DART_OBSERVER(repl_preview_render_owner,ld_preview_render_owner,g_orig_preview_render_owner)
static uintptr_t ld_po_decode_bl(uintptr_t pc, uint32_t insn) {
    if ((insn & 0xfc000000u) != 0x94000000u) return 0u;
    int32_t imm26 = (int32_t)(insn & 0x03ffffffu);
    if (imm26 & 0x02000000) imm26 |= (int32_t)0xfc000000u;
    return (uintptr_t)((intptr_t)pc + ((intptr_t)imm26 << 2));
}
static uint32_t ld_po_decode_alloc_cid(uintptr_t stub) {
    if (!stub || !executable_range(stub, 12u)) return 0u;
    const uint32_t *w = (const uint32_t *)stub;
    if ((w[0] & 0xffe0001fu) != 0xd2800002u || (w[1] & 0xffe0001fu) != 0xf2a00002u) return 0u;
    uint32_t cid = ((((w[1] >> 5) & 0xffffu) << 16) | ((w[0] >> 5) & 0xffffu)) >> 12;
    return (cid >= 0x40u && cid < 0x10000u) ? cid : 0u;
}
static int ld_po_decode_dynamic(const ld_lib_info *lib, uintptr_t *out_site, uintptr_t *out_caller) {
    if (!g_home_options.preview_owner_present) return 0;
    uintptr_t fns[6] = {0};
    for (size_t i = 0; i < 6; ++i) {
        if (g_home_options.preview_owner_size[i] < 0x20u ||
            !ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.preview_owner_vaddr[i], &fns[i]) ||
            !executable_range(fns[i], g_home_options.preview_owner_size[i])) return 0;
    }
    /* fns[0]=BackdropFilter.updateRenderObject, fns[1]=BackdropFilter._getBackdropGroupKey,
     * fns[2]=_FolderGlassLightWidget.createState, fns[3]=FolderBlurUtils.buildFolderGlass,
     * fns[4]=_GlassImageFilter._toNativeImageFilter, fns[5]=_GlassImageFilter.nativeFilter. */
    uint32_t cid_rbf = 0, cid_st = 0, cid_hmw = 0, cid_nf = 0;
    size_t filter_off = 0, nf_off = 0;
    uintptr_t caller = 0, filter_setter = 0;
    {
        const uint32_t *w = (const uint32_t *)fns[0];
        size_t n = g_home_options.preview_owner_size[0] / 4u;
        for (size_t i = 0; i < n; ++i) {
            if (!cid_rbf && i + 1u < n &&
                (w[i] & 0xffe0001fu) == 0xd2800011u && /* mov x17, #imm16 */
                w[i + 1u] == 0xeb11009fu) {            /* cmp x4, x17 */
                cid_rbf = (w[i] >> 5) & 0xffffu;
            }
            uintptr_t tgt = ld_po_decode_bl(fns[0] + i * 4u, w[i]);
            if (!tgt) continue;
            if (tgt == fns[1]) caller = fns[0] + (i + 1u) * 4u;
            if (!filter_setter && i >= 3u &&
                w[i - 1u] == 0xf85e83a1u && /* ldur x1, [x29, #-0x18] */
                w[i - 2u] == 0x8b1c8042u && /* add x2, x2, x28, lsl #32 */
                (w[i - 3u] & 0xfffffc1fu) == 0xb840f002u) {
                filter_setter = tgt;
            }
        }
    }
    if (filter_setter && executable_range(filter_setter, 0x70u)) {
        const uint32_t *w = (const uint32_t *)filter_setter;
        for (size_t i = 0; i < 0x18u; ++i) {
            if ((w[i] & 0xffe00fffu) == 0xb8400040u) { /* ldur w0, [x2, #imm9] */
                filter_off = (size_t)((w[i] >> 12) & 0x1ffu);
                break;
            }
        }
    }
    {
        const uint32_t *w = (const uint32_t *)fns[2];
        size_t n = g_home_options.preview_owner_size[2] / 4u;
        for (size_t i = 0; i < n; ++i) {
            uintptr_t tgt = ld_po_decode_bl(fns[2] + i * 4u, w[i]);
            uint32_t cid = tgt ? ld_po_decode_alloc_cid(tgt) : 0u;
            if (cid) { cid_st = cid; break; }
        }
    }
    {
        const uint32_t *w = (const uint32_t *)fns[3];
        size_t n = g_home_options.preview_owner_size[3] / 4u;
        for (size_t i = n; i-- > 0;) {
            uintptr_t tgt = ld_po_decode_bl(fns[3] + i * 4u, w[i]);
            uint32_t cid = tgt ? ld_po_decode_alloc_cid(tgt) : 0u;
            if (cid) { cid_hmw = cid; break; }
        }
    }
    {
        const uint32_t *w = (const uint32_t *)fns[4];
        size_t n = g_home_options.preview_owner_size[4] / 4u;
        for (size_t i = 0; i + 1u < n; ++i) {
            if ((w[i] & 0xffe0001fu) == 0xd2800011u &&
                w[i + 1u] == 0xb8716820u) { /* ldr w0, [x1, x17] */
                nf_off = (size_t)((w[i] >> 5) & 0xffffu);
                break;
            }
        }
    }
    {
        const uint32_t *w = (const uint32_t *)fns[5];
        size_t n = g_home_options.preview_owner_size[5] / 4u;
        for (size_t i = 0; i < n; ++i) {
            uintptr_t tgt = ld_po_decode_bl(fns[5] + i * 4u, w[i]);
            uint32_t cid = tgt ? ld_po_decode_alloc_cid(tgt) : 0u;
            if (cid) { cid_nf = cid; break; }
        }
    }
    if (!caller || !cid_rbf || !cid_st || !cid_hmw || !cid_nf || !filter_off || !nf_off) return 0;
    g_po_cid_render_bf = cid_rbf;
    g_po_cid_hmw = cid_hmw;
    g_po_cid_folder_state = cid_st;
    g_po_cid_native_filter = cid_nf;
    g_po_cid_recipe = 0u;
    g_po_filter_off = filter_off;
    g_po_native_filter_off = nf_off;
    *out_site = fns[1];
    *out_caller = caller;
    return 1;
}
static void ld_preview_owner_install(const struct native_api *api, const ld_lib_info *lib) {
    ld_icon_bg_attest(lib);
    if (g_owner_attempted || (!ld_icon_bg_enabled()&&!g_home_options.glass_enabled&&!__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED) &&
         !__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE))) return;
    g_owner_attempted=1;
    uintptr_t site=0,caller=0;
    int sig_ok=1;
    uintptr_t mismatch_va=0;
    for(size_t i=0;i<sizeof(ld_owner_sig)/sizeof(ld_owner_sig[0]);i++) {
        if(!ld_preview_diag_body(lib,ld_owner_sig[i].va,ld_owner_sig[i].n,ld_owner_sig[i].sha,NULL)) {
            sig_ok=0; mismatch_va=ld_owner_sig[i].va; break;
        }
    }
    int dynamic_mode=0;
    if (sig_ok) {
        if (!ld_vaddr_to_runtime(lib,0x18a40e8,&site) || !ld_vaddr_to_runtime(lib,0x18a4070,&caller)) return;
    } else if (ld_po_decode_dynamic(lib,&site,&caller)) {
        dynamic_mode=1;
    } else {
        LD_PREVIEW_RECORD("preview owner disabled: mismatch at +%lx",(unsigned long)mismatch_va);
        return;
    }
    if (!ld_hook_site_safe(site,"preview-owner-get-group") || !ld_pin_code_pages_soft(site,16)) return;
    g_owner_return=caller;
    int rc=api->hook((void*)site,(void*)repl_preview_render_owner,&g_orig_preview_render_owner);
    if(rc==0 && g_orig_preview_render_owner!=NULL)
        __atomic_store_n(&g_small_folder_owner_ready,1,__ATOMIC_RELEASE);
    if (dynamic_mode) {
        LD_PREVIEW_RECORD("preview owner installed=%d (dynamic rbf=%#x hmw=%#x st=%#x nf=%#x foff=%#zx nfoff=%#zx)",
                          rc==0 && g_orig_preview_render_owner!=NULL,
                          g_po_cid_render_bf,g_po_cid_hmw,g_po_cid_folder_state,g_po_cid_native_filter,
                          g_po_filter_off,g_po_native_filter_off);
    } else {
        LD_PREVIEW_RECORD("preview owner installed=%d; retained native filter only",rc==0 && g_orig_preview_render_owner!=NULL);
    }
}
#endif
