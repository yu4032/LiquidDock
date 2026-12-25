#ifndef LD_PREVIEW_LATTICE_BRIDGE_H
#define LD_PREVIEW_LATTICE_BRIDGE_H
/* Exact 1383: sample the actual list which becomes the preview children,
 * not a count of calls made by individual potentially retained widgets. */
#include "preview_lattice_fingerprints.h"
#include "preview_source.h"
static void *g_orig_preview_producer __attribute__((used));
static int g_lattice_attempted;
static int g_preview_reference_ok;
static float ld_preview_reference_icon(const struct ld_dart_context *c) {
    if(!g_preview_reference_ok)return 0.f;
    uintptr_t ft=0,controller=0;double dp=0;
    if(!ld_read_heap(c->x[26]+0x78,&ft,8)||!ld_read_heap(ft+0x2fe8,&controller,8))return 0;
    uintptr_t rx=ld_preview_diag_ref(c,controller,0x2f),cfg=ld_preview_diag_ref(c,rx,0x13);
    uintptr_t icon=ld_preview_diag_ref(c,cfg,0x6b);
    return icon&&ld_read_heap(icon+0x17,&dp,8)&&isfinite(dp)&&dp>=5.0&&dp<=256.0?(float)dp:0.f;
}
static void ld_preview_publish_from_ui(const struct ld_dart_context *c,uintptr_t ctrl,
                                       uintptr_t actual_list,int direction,int64_t known_id) {
    if(!__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE)||direction<1||direction>2)return;
    struct ld_preview_heap h={.base=c->x[28]<<32,.null_obj=c->x[22],.read=ld_read_heap,
        .id_off=g_ld_off.item_id,.type_off=g_ld_off.item_type_id,
        .sx_off=g_ld_off.item_span_x,.sy_off=g_ld_off.item_span_y};
    int64_t id=-1,sx=-1,sy=-1;
    if(!ld_preview_diag_model(h.base,h.null_obj,ctrl,&id,&sx,&sy)||!ld_preview_large_span(sx,sy)||
       (known_id>0&&id!=known_id))return;
    // A positively observed edit/drag is excluded. The former mandatory
    // lookup of optional FSP editor service was not itself proof of editing.
    if(ld_fsp_is_editing_or_dragging(c)){ld_preview_lattice_reset(id);return;}
    struct ld_preview_view page;
    struct ld_preview_parse_probe probe;
    int parsed=ld_preview_source_page_checked(&h,ctrl,actual_list,&page,&probe);
    int fit=0;
    if(parsed&&page.id==id){page.direction=(unsigned)direction;page.actual_build=actual_list!=0;page.reference_icon_dp=ld_preview_reference_icon(c);fit=ld_preview_lattice_publish(&page);}
    else ld_preview_lattice_reset(id);
    if(__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)){
        static unsigned reports;static __thread struct ld_preview_diag_seen samples[LD_PREVIEW_DIAG_SEEN_MAX];
        struct ld_preview_diag_sample sample={.id=id,.index=actual_list?1:0,.status=(unsigned)(parsed?fit+1:0),
            .length=parsed?page.count:0,.cid=parsed?page.normal:0,.capacity=(unsigned)probe.stage,
            .values={(uint64_t)probe.live.cid<<32|probe.live.backing_cid,(uint64_t)probe.copy.cid<<32|probe.copy.backing_cid,
                     (uint64_t)probe.geo.cid<<32|probe.geo.backing_cid,
                     (uint64_t)probe.index<<32|probe.geo_cid}};
        if(ld_preview_diag_new_sample(samples,&sample)&&ld_preview_diag_claim(&reports,1,64))
            ld_blog("preview direct list id=%lld live_build=%d count=%u mask=%08x dir=%d fit=%d parsed=%d stage=%u live=%x/%x:%u copy=%x/%x:%u geo=%x/%x:%u index=%u item_cid=%x",
                    (long long)id,actual_list!=0,sample.length,sample.cid,direction,fit,parsed,
                    (unsigned)probe.stage,probe.live.cid,probe.live.backing_cid,probe.live.length,
                    probe.copy.cid,probe.copy.backing_cid,probe.copy.length,probe.geo.cid,probe.geo.backing_cid,probe.geo.length,
                    probe.index,probe.geo_cid);
    }
}
static unsigned ld_preview_owner_direction(const struct ld_dart_context *c,uintptr_t el) {
    /* Exact Directionality allocator @1cf1eec yields CID 0x2243. Element.parent
     * and widget fields are independently attested; closest inherited
     * direction wins. _DirectionalityWrapperState.build uses pool+37a8 for RTL. */
    uintptr_t rtl=0,ltr=0;
    if(!ld_read_heap(c->x[27]+0x37a8,&rtl,8)||!ld_read_heap(c->x[27]+0x37e8,&ltr,8)||
       !(rtl&1u)||!(ltr&1u)||rtl==ltr)return 0;
    for(unsigned i=0;el&&i<64;i++){
        uintptr_t widget=ld_preview_diag_ref(c,el,0x17);
        if(ld_preview_diag_cid(widget)==0x2243u){
            uintptr_t dir=ld_preview_diag_ref(c,widget,0xf);
            return dir==rtl?2u:dir==ltr?1u:0u;
        }
        uintptr_t next=ld_preview_diag_ref(c,el,7);
        if(next==el)return 0;
        el=next;
    }
    return 0;
}
/* The actual preview-list callback wins when present; owner hook provides
 * a usable complete snapshot in retained roots without any per-child hooks.
 * It is called only with the already matched controller/model/element. */
static void ld_preview_owner_refresh(struct ld_dart_context *c,uintptr_t ctrl,uintptr_t element,int64_t id) {
    if(!__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE) ||
       !__atomic_load_n(&g_fsp_enabled,__ATOMIC_ACQUIRE) ||
       ld_preview_lattice_has_snapshot(id))return;
    unsigned dir=ld_preview_owner_direction(c,element);
    if(!dir)return;
    uint64_t fpsr=0;
#if defined(__aarch64__)
    __asm__ volatile("mrs %0,fpsr":"=r"(fpsr));
#endif
    ld_preview_publish_from_ui(c,ctrl,0,(int)dir,id);
#if defined(__aarch64__)
    __asm__ volatile("msr fpsr,%0"::"r"(fpsr));
#else
    (void)fpsr;
#endif
}
__attribute__((used)) static void ld_preview_producer(struct ld_dart_context *c) {
    /* 17d9840: x0 is the returned ListBase.toList of controller+0x163.
     * Ancestor context at fp-8 supplies controller; new context at fp-16
     * contains the actual Directionality.of-derived boolean at +0x13. */
    uintptr_t context=0,local=0;
    if(!__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE)||
       !ld_read_heap(c->x[29]-8,&context,8)||!ld_read_heap(c->x[29]-16,&local,8)||
       ld_preview_diag_ref(c,local,0xb)!=context)return;
    uintptr_t ctrl=ld_preview_diag_ref(c,context,0x13);
    unsigned dir=ld_preview_direction_result(c->x[22],ld_preview_diag_ref(c,local,0x13));
    if(!dir)return;
    uint64_t fpsr=0;
#if defined(__aarch64__)
    __asm__ volatile("mrs %0,fpsr":"=r"(fpsr));
#endif
    ld_preview_publish_from_ui(c,ctrl,c->x[0],(int)dir,-1);
#if defined(__aarch64__)
    __asm__ volatile("msr fpsr,%0"::"r"(fpsr));
#else
    (void)fpsr;
#endif
}
LD_DART_OBSERVER(repl_preview_producer,ld_preview_producer,g_orig_preview_producer)
static void ld_preview_lattice_install(const struct native_api *api,const ld_lib_info *lib) {
    if(g_lattice_attempted||!g_home_options.glass_enabled||!g_home_options.glass_icons||
       !g_home_options.large_folder_glass||!g_home_options.folder_swipe_page_enabled)return;
    g_lattice_attempted=1;
    for(size_t i=0;i<sizeof(ld_preview_source_sig)/sizeof(ld_preview_source_sig[0]);i++){
        if(!ld_preview_diag_body(lib,ld_preview_source_sig[i].va,ld_preview_source_sig[i].n,
             ld_preview_source_sig[i].sha,NULL)){
            ld_blog("preview direct source unavailable: signature +%lx",(unsigned long)ld_preview_source_sig[i].va);return;
        }
    }
    g_preview_reference_ok=1;
    for(size_t i=0;i<sizeof(ld_preview_reference_sig)/sizeof(ld_preview_reference_sig[0]);i++){
        if(!ld_preview_diag_body(lib,ld_preview_reference_sig[i].va,ld_preview_reference_sig[i].n,ld_preview_reference_sig[i].sha,NULL)){g_preview_reference_ok=0;break;}
    }
    /* Proven parent owner fallback does not depend on optional producer hook
     * installation, and failure of either leaves ordinary parent glass intact. */
    __atomic_store_n(&g_preview_lattice_enabled,1,__ATOMIC_RELEASE);
    uintptr_t site=0;
    for(size_t i=0;i<sizeof(ld_preview_producer_sig)/sizeof(ld_preview_producer_sig[0]);i++){
        if(!ld_preview_diag_body(lib,ld_preview_producer_sig[i].va,ld_preview_producer_sig[i].n,
             ld_preview_producer_sig[i].sha,NULL)){
            ld_blog("preview direct producer unavailable: signature +%lx",(unsigned long)ld_preview_producer_sig[i].va);return;
        }
    }
    if(!ld_vaddr_to_runtime(lib,0x17d9840,&site)||!ld_hook_site_safe(site,"preview-direct-list")||
       !ld_pin_code_pages_soft(site,16))return;
    int ok=api->hook((void*)site,(void*)repl_preview_producer,&g_orig_preview_producer)==0&&g_orig_preview_producer;
    ld_blog("preview direct producer=%d, exact current-list parent fallback enabled",!!ok);
}
#endif
