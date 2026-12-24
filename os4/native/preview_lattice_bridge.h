#ifndef LD_PREVIEW_LATTICE_BRIDGE_H
#define LD_PREVIEW_LATTICE_BRIDGE_H
/* Experimental, exact 1383. FolderPreviewIcon.build is authoritative for
 * which slots actually build; _buildIconItem receives the resolved model
 * only after toggle/fallback branches have returned. A whole strategy
 * snapshot invalidates old occupancy on size/position/list-size changes.
 * Existing swipe reload callback invalidates every identified folder. */
#include "preview_lattice_fingerprints.h"
static void *g_orig_lattice_build __attribute__((used)),*g_orig_lattice_item __attribute__((used)),*g_orig_lattice_rtl __attribute__((used));
static uintptr_t g_lattice_item_lr;
static int g_lattice_attempted;
static int ld_preview_read_list(const struct ld_dart_context *c,uintptr_t list,uintptr_t *arr,unsigned *count) {
    unsigned cid=ld_preview_diag_cid(list);
    uint32_t len=0,capacity=0;
    if(!list || !ld_read_heap(list+0xb,&len,4) || (len&1u) || len>64u || !len) return 0;
    *count=len>>1;
    if(cid==LD_CID_GROWABLE_LIST){
        *arr=ld_preview_diag_ref(c,list,0xf);
        return ld_preview_diag_cid(*arr)==LD_CID_ARRAY && ld_read_heap(*arr+0xb,&capacity,4) &&
               !(capacity&1u) && capacity>=len && capacity<=1024;
    }
    *arr=list;
    return cid==LD_CID_ARRAY || cid==LD_CID_IMMUTABLE_ARRAY;
}
static int ld_preview_read_layout(const struct ld_dart_context *c,uintptr_t ctrl,struct ld_preview_view *v) {
    int64_t sx=-1,sy=-1;
    memset(v,0,sizeof *v);
    if (!ld_preview_diag_model(c->x[28]<<32,c->x[22],ctrl,&v->id,&sx,&sy) || sx<2 || sy<2) return 0;
    uintptr_t strategy=ld_preview_diag_ref(c,ctrl,0x1a3);
    if(!strategy || !ld_read_heap(strategy+0xf,&v->fw,8) || !ld_read_heap(strategy+0x17,&v->fh,8) ||
       !ld_read_heap(strategy+0x37,&v->ph,8) || !ld_read_heap(strategy+0x2f,&v->pv,8) ||
       !isfinite(v->fw)||!isfinite(v->fh)||!isfinite(v->ph)||!isfinite(v->pv)||
       v->fw<10||v->fh<10||v->fw>2048||v->fh>2048||fabs(v->ph)>2048||fabs(v->pv)>2048) return 0;
    uintptr_t rx=ld_preview_diag_ref(c,ctrl,0x163);
    uintptr_t active=ld_preview_diag_ref(c,rx,0xf);
    uintptr_t active_arr=0,geo_arr=0;unsigned geo_count=0;
    if (!ld_preview_read_list(c,active,&active_arr,&v->count) ||
        !ld_preview_read_list(c,ld_preview_diag_ref(c,strategy,0x4b),&geo_arr,&geo_count) ||
        v->count>geo_count || v->count>LD_PREVIEW_LATTICE_CHILDREN) return 0;
    for(unsigned i=0;i<v->count;i++){
        uintptr_t item=ld_preview_diag_ref(c,geo_arr,0xf+4*i);
        double whxy[4];
        if(ld_preview_diag_cid(item)!=0xa99 || !ld_read_heap(item+7,whxy,sizeof whxy) ||
            !isfinite(whxy[0])||!isfinite(whxy[1])||!isfinite(whxy[2])||!isfinite(whxy[3]) ||
            whxy[0]<0||whxy[1]<0||whxy[0]>512||whxy[1]>512||fabs(whxy[2])>4096||fabs(whxy[3])>4096) return 0;
        v->rect[i]=(struct ld_preview_rect){whxy[2],whxy[3],whxy[0],whxy[1]};
    }
    return 1;
}
static void ld_preview_lattice_mark(struct ld_dart_context *c,int normal) {
    if(!__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE))return;
    uintptr_t widget=c->x[1],ctrl=ld_preview_diag_ref(c,widget,0x2b);
    int64_t index=-1,id=-1,sx=-1,sy=-1;
    if(!ld_preview_diag_model(c->x[28]<<32,c->x[22],ctrl,&id,&sx,&sy)|| sx<2||sy<2) return;
    if (!__atomic_load_n(&g_fsp_enabled,__ATOMIC_ACQUIRE) ||
        !ld_fsp_find_edit_ctrl(c) || ld_fsp_is_editing_or_dragging(c) ||
        !ld_read_heap(widget+0xb,&index,8) || index<0 || index>=32) {
        ld_preview_lattice_reset(id);return;
    }
    struct ld_preview_view v;
    if(!ld_preview_read_layout(c,ctrl,&v) || index>=v.count){ld_preview_lattice_reset(id);return;}
    pthread_mutex_lock(&g_preview_views_lock);
    struct ld_preview_view *old=&g_preview_views[ld_preview_slot(id)];
    if(old->id!=id || old->count!=v.count ||
       memcmp(&old->fw,&v.fw,4*sizeof(double)) || memcmp(old->rect,v.rect,sizeof v.rect)) *old=v;
    uint32_t bit=1u<<(unsigned)index;
    old->seen|=bit;
    if(normal)old->normal|=bit;else old->normal&=~bit;
    unsigned bucket=ld_preview_slot(id);
    for(int dir=1;dir<=2;dir++)
        g_preview_encoded_ok[bucket][dir-1]=ld_preview_encode(old,dir,(float)old->fw,(float)old->fh,&g_preview_encoded[bucket][dir-1]);
    unsigned seen=old->seen,mask=old->normal;
    int fit=g_preview_encoded_ok[bucket][0];
    pthread_mutex_unlock(&g_preview_views_lock);
    if(__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)) {
        static unsigned reports; static __thread struct ld_preview_diag_seen samples[LD_PREVIEW_DIAG_SEEN_MAX];
        struct ld_preview_diag_sample sample={.id=id,.index=index,.status=(unsigned)fit,.length=v.count,.capacity=seen,.cid=mask};
        if(ld_preview_diag_new_sample(samples,&sample)&&ld_preview_diag_claim(&reports,1,160))
            ld_blog("preview lattice id=%lld index=%lld count=%u seen=%08x normal=%08x fit=%d",
                    (long long)id,(long long)index,v.count,seen,mask,fit);
    }
}
__attribute__((used)) static void ld_preview_lattice_build(struct ld_dart_context *c) {
    uint64_t fpsr=0;
#if defined(__aarch64__)
    __asm__ volatile("mrs %0,fpsr":"=r"(fpsr));
#endif
    ld_preview_lattice_mark(c,0);
#if defined(__aarch64__)
    __asm__ volatile("msr fpsr,%0"::"r"(fpsr));
#else
    (void)fpsr;
#endif
}
__attribute__((used)) static void ld_preview_lattice_item(struct ld_dart_context *c) {
    if(c->x[30]!=g_lattice_item_lr || c->x[3]!=ld_preview_diag_ref(c,c->x[1],0x2b)) return;
    uintptr_t m=c->x[6];int64_t type=-1,sx=-1,sy=-1;
    if(!(m&1u) || m==c->x[22] ||
       ld_preview_diag_cid(m)==0x8dau || /* vendor pair branch */
       !ld_read_heap(m+g_ld_off.item_type_id,&type,8)||(type!=0 && type!=1) ||
       !ld_read_heap(m+g_ld_off.item_span_x,&sx,8)||sx!=1 ||
       !ld_read_heap(m+g_ld_off.item_span_y,&sy,8)||sy!=1) return;
    uint64_t fpsr=0;
#if defined(__aarch64__)
    __asm__ volatile("mrs %0,fpsr":"=r"(fpsr));
#endif
    ld_preview_lattice_mark(c,1);
#if defined(__aarch64__)
    __asm__ volatile("msr fpsr,%0"::"r"(fpsr));
#else
    (void)fpsr;
#endif
}
__attribute__((used)) static void ld_preview_lattice_rtl(struct ld_ws_ctx *c) {
    unsigned val=ld_preview_direction_result(c->x[22],c->ret_x0);
    __atomic_store_n(&g_preview_lattice_direction,(int)val,__ATOMIC_RELEASE);
}
LD_DART_OBSERVER(repl_lattice_build,ld_preview_lattice_build,g_orig_lattice_build)
LD_DART_OBSERVER(repl_lattice_item,ld_preview_lattice_item,g_orig_lattice_item)
LD_WS_POST_OBSERVER_GC_SAFE(repl_lattice_rtl,ld_preview_lattice_rtl,g_orig_lattice_rtl)
static void ld_preview_lattice_install(const struct native_api *api,const ld_lib_info *lib) {
    if(g_lattice_attempted || !g_home_options.glass_enabled || !g_home_options.glass_icons ||
       !g_home_options.large_folder_glass || !g_home_options.folder_swipe_page_enabled)return;
    g_lattice_attempted=1;
    uintptr_t build=0,item=0,rtl=0;
    for(size_t i=0;i<sizeof(ld_preview_lattice_sig)/sizeof(ld_preview_lattice_sig[0]);i++){
        if(!ld_preview_diag_body(lib,ld_preview_lattice_sig[i].va,ld_preview_lattice_sig[i].n,
                                ld_preview_lattice_sig[i].sha,NULL)){
            ld_blog("preview lattice unavailable: signature +%lx",(unsigned long)ld_preview_lattice_sig[i].va);return;
        }
    }
    if(!ld_vaddr_to_runtime(lib,0x17abc90,&build)||!ld_vaddr_to_runtime(lib,0x17bac60,&item)||
       !ld_vaddr_to_runtime(lib,0x993b78,&rtl)||!ld_hook_site_safe(build,"preview-lattice-build")||
       !ld_hook_site_safe(item,"preview-lattice-item")||!ld_hook_site_safe(rtl,"preview-lattice-rtl")||
       !ld_pin_code_pages_soft(build,16)||!ld_pin_code_pages_soft(item,16)||!ld_pin_code_pages_soft(rtl,16))return;
    g_lattice_item_lr=build+(0x17ac034-0x17abc90);
    int ok=api->hook((void*)build,(void*)repl_lattice_build,&g_orig_lattice_build)==0&&g_orig_lattice_build &&
        api->hook((void*)item,(void*)repl_lattice_item,&g_orig_lattice_item)==0&&g_orig_lattice_item &&
        api->hook((void*)rtl,(void*)repl_lattice_rtl,&g_orig_lattice_rtl)==0&&g_orig_lattice_rtl;
    __atomic_store_n(&g_preview_lattice_enabled,!!ok,__ATOMIC_RELEASE);
    ld_blog("preview lattice hooks ready=%d; exact 1383, experimental single-pass mode",!!ok);
}
#endif
