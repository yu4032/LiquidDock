#ifndef LD_PREVIEW_INITIAL_OWNER_H
#define LD_PREVIEW_INITIAL_OWNER_H
/* Exact 1383, first material association. At 18d2574 the stock Dart
 * scene builder returned its actual native filter wrapper, and has not
 * yet invoked the native pushBackdropFilterWithRect FFI/clone. */
#include "preview_scene_tree.h"
#include "preview_heap_read_cache.h"
#include "preview_scene_path_cache.h"
#include "preview_scene_owner_sig.h"
static void *g_orig_preview_scene_owner __attribute__((used));
static void *g_orig_preview_scene_owner_norect __attribute__((used));
static uintptr_t g_scene_owner_return;
static int g_scene_owner_attempted;
static struct ld_preview_visit_method g_preview_visit_methods[]={
    {0x1af5a54,LD_PV_CHILD_3B},{0x1af596c,LD_PV_CHILD_43},
    {0x1af58b8,LD_PV_CHILD_47},{0x1af5614,LD_PV_CHILD_ARRAY_43},
    {0x1af5af0,LD_PV_CHILD_LIST_3B},{0x1af572c,LD_PV_CHILD_TWO_43_47},
    {0x1af57a8,LD_PV_CHILD_SPLAY_47},{0x1af59ac,LD_PV_CHILD_SPLAY_47},
    {0x1af58f8,LD_PV_CHILD_MAP_47}
};
struct ld_preview_scene_match {
    const struct ld_dart_context *ctx;
    const struct ld_preview_heap *traversal_heap;
    const struct ld_preview_tree_path *traversal_path;
    uintptr_t target_layer,target_recipe;
    int icon_candidate,folder_candidate,icon_match,folder_match,target_found,index_only;
    unsigned indexed_paths,target_depth;
    struct ld_icon_bg_probe icon_probe;
};

/* Diagnostic only: exact 1383 current two-child icon Stack after paint.
 * Container>0 is the stock folder branch (buildDesktopIcon@1ae253c).
 * Sizes and child offsets are in Stack-local dp, rect is paint-local.
 * The animated 0x25a4 widget's scale property is not a global transform.
 * No reference is retained, no tree rediscovery or extra hook. */
static inline int ld_icon_stack_diag_pair(const struct ld_preview_heap *h,uintptr_t obj,
                                          unsigned cid,double v[2]){
    uint64_t bits[2];
    if(ld_preview_source_cid(h,obj)!=cid||!h->read(obj+7,bits,sizeof bits))return 0;
    for(unsigned i=0;i<2;i++)if((bits[i]&UINT64_C(0x7fffffffffffffff))>UINT64_C(0x40f0000000000000))return 0;
    memcpy(v,bits,sizeof bits);return 1;
}
static void ld_icon_stack_diag(const struct ld_dart_context *c,const struct ld_icon_bg_probe *p,
                               uintptr_t glass_el,uintptr_t backdrop,uintptr_t layer){
    static unsigned reports;
    if(!g_icon_stack_diag_ready||!g_icon_bg_creator_ready||
       !__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)||
       __atomic_load_n(&reports,__ATOMIC_RELAXED)>=32||p->stage!=LD_ICON_BG_OK)return;
    const struct ld_preview_heap h={.base=c->x[28]<<32,.null_obj=c->x[22],.read=ld_read_heap};
    uintptr_t branch=p->branch_element;
    uintptr_t w=ld_preview_source_ref(&h,branch,0x17);
    if(!ld_icon_bg_closure(&h,w,g_icon_bg_outer_entry))return;
    uintptr_t closure=ld_preview_source_ref(&h,w,0xb),ctx=ld_preview_source_ref(&h,closure,0x17);
    uint32_t count=0;
    if(ld_preview_source_cid(&h,ctx)!=0x1du||!h.read(ctx+7,&count,4)||count!=1)return;
    uintptr_t owner=ld_preview_source_ref(&h,ctx,0xf),ctrl=ld_preview_source_ref(&h,owner,0x2b);
    uintptr_t item=ld_preview_source_ref(&h,ctrl,0x15b);
    int64_t container=0;
    if(!item||!h.read(item+0x47,&container,8)||container<=0)return;
    uintptr_t stack_el=ld_preview_source_ref(&h,branch,7);
    uintptr_t stack=ld_preview_source_ref(&h,stack_el,0x3b);
    if(ld_preview_source_cid(&h,stack)!=0x176au||ld_preview_source_cid(&h,backdrop)!=0x17fau)return;
    uintptr_t bg=ld_preview_source_ref(&h,stack,0x6f),pd0=ld_preview_source_ref(&h,bg,7);
    unsigned cid0=ld_preview_source_cid(&h,pd0);
    if(cid0!=0x18a6u&&cid0!=0x18a7u)return;
    uintptr_t fg=ld_preview_source_ref(&h,pd0,0x13),pd1=ld_preview_source_ref(&h,fg,7);
    unsigned cid1=ld_preview_source_cid(&h,pd1);
    if(!fg||fg==bg||(cid1!=0x18a6u&&cid1!=0x18a7u)||ld_preview_source_ref(&h,pd1,0x13))return;
    double ss[2],bs[2],fs[2],bo[2],fo[2],gs[2],rect[4]={0},scale=-1.,opacity=-1.;
    if(!ld_icon_stack_diag_pair(&h,ld_preview_source_ref(&h,stack,0x63),0x27e6u,ss)||
       !ld_icon_stack_diag_pair(&h,ld_preview_source_ref(&h,bg,0x63),0x27e6u,bs)||
       !ld_icon_stack_diag_pair(&h,ld_preview_source_ref(&h,fg,0x63),0x27e6u,fs)||
       !ld_icon_stack_diag_pair(&h,ld_preview_source_ref(&h,pd0,7),0x27e9u,bo)||
       !ld_icon_stack_diag_pair(&h,ld_preview_source_ref(&h,pd1,7),0x27e9u,fo)||
       !ld_icon_stack_diag_pair(&h,ld_preview_source_ref(&h,backdrop,0x63),0x27e6u,gs))return;
    uintptr_t r=ld_preview_source_ref(&h,layer,0x5b);uint64_t bits[4];
    int have_rect=ld_preview_source_cid(&h,r)==0x27e4u&&h.read(r+7,bits,sizeof bits)&&ld_preview_diag_values_valid(bits);
    if(have_rect)memcpy(rect,bits,sizeof bits);
    for(uintptr_t e=glass_el,i=0;e&&e!=branch&&i<12;i++,e=ld_preview_source_ref(&h,e,7)){
        uintptr_t ew=ld_preview_source_ref(&h,e,0x17);uint64_t b=0;
        if(ld_preview_source_cid(&h,ew)==0x25a4u){
            /* didUpdateWidget@167a29c/167a360: +0x1f opacity, +0x27 scale. */
            if(h.read(ew+0x27,&b,8)&&b<=UINT64_C(0x4020000000000000))memcpy(&scale,&b,8);
            if(h.read(ew+0x1f,&b,8)&&b<=UINT64_C(0x3ff0000000000000))memcpy(&opacity,&b,8);
            break;
        }
    }
    if(ld_preview_diag_claim(&reports,1,32))
        ld_blog("folder icon geometry offset=%g stack=%g,%g bg=%g,%g@%g,%g fg=%g,%g@%g,%g backdrop=%g,%g rect=%d:%g,%g,%g,%g widgetScale=%g widgetOpacity=%g",
            (double)g_home_options.glass_icon_size,ss[0],ss[1],bs[0],bs[1],bo[0],bo[1],
            fs[0],fs[1],fo[0],fo[1],gs[0],gs[1],have_rect,rect[0],rect[1],rect[2],rect[3],scale,opacity);
}

/* Both callers have checked this exact element, RenderBackdropFilter,
 * recipe and layer in this native callback. No cached Dart pointer or
 * tree-navigation hint may enter this classifier as owner evidence. */
static int64_t ld_preview_scene_classify_target(struct ld_preview_scene_match *m,
                                               uintptr_t element,uintptr_t render){
    const struct ld_dart_context *c=m->ctx;
    m->target_found=1;
    if(m->traversal_path){m->target_depth=m->traversal_path->depth;ld_preview_path_put(m->target_layer,m->traversal_path,1);}
    /* Exact parent ownership already demonstrated in retained-update logs.
     * Here no inference from rectangle, group, draw order or matching text. */
    uintptr_t glass_el=ld_preview_diag_ref(c,element,7);
    if(m->icon_candidate&&ld_icon_bg_element_checked(c,glass_el,&m->icon_probe)){m->icon_match=1;ld_icon_stack_diag(c,&m->icon_probe,glass_el,render,m->target_layer);return 1;}
    /* We found the exact current layer+recipe. Stop even on rejection; a
     * complete second walk cannot improve this actual owner's ancestry. */
    if(!m->folder_candidate||!__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE))return 1;
    if(ld_preview_diag_cid(ld_preview_diag_ref(c,glass_el,0x17))!=0x2486u)return 1;
    uintptr_t parent_el=ld_preview_diag_ref(c,glass_el,7);
    uintptr_t state=ld_preview_diag_ref(c,parent_el,0x3f);
    if(ld_preview_diag_cid(state)!=0x1f54u||ld_preview_diag_ref(c,state,0xf)!=parent_el)return 1;
    uintptr_t parent=ld_preview_diag_ref(c,parent_el,0x17);
    if(!parent||parent!=ld_preview_diag_ref(c,state,0xb))return 1;
    uintptr_t ctrl=ld_preview_diag_ref(c,parent,0x13);
    int64_t id=-1,wid=-1,sx=-1,sy=-1;
    if(!ld_preview_diag_model(c->x[28]<<32,c->x[22],ctrl,&id,&sx,&sy)||!ld_preview_large_span(sx,sy)||
       !ld_read_heap(parent+0xb,&wid,8)||wid!=id)return 1;
    m->folder_match=1;return id;
}
static int64_t ld_preview_scene_match_element(void *opaque,uintptr_t element) {
    struct ld_preview_scene_match *m=opaque;
    const struct ld_dart_context *c=m->ctx;
    const struct ld_preview_heap *h=m->traversal_heap;
    if(h){
        /* Fast rejection and opportunistic navigation indexing only. A
         * candidate must still pass the current uncached exact proof below. */
        uintptr_t w=ld_preview_source_ref(h,element,0x17);
        if(ld_preview_source_cid(h,w)!=0x21ddu)return 0;
        uintptr_t r=ld_preview_source_ref(h,element,0x3b);
        if(ld_preview_source_cid(h,r)!=0x17fau)return 0;
        uintptr_t recipe=ld_preview_source_ref(h,r,0x6f);
        uintptr_t handle=ld_preview_source_ref(h,r,0x33),layer=ld_preview_source_ref(h,handle,0xb);
        if(m->traversal_path&&ld_preview_source_cid(h,layer)==0x170du&&
           ld_preview_source_cid(h,recipe)==0x27bfu&&ld_preview_source_ref(h,layer,0x4f)==recipe){
            ld_preview_path_put(layer,m->traversal_path,0);++m->indexed_paths;
        }
        if(recipe!=m->target_recipe||layer!=m->target_layer)return 0;
    }
    if(m->index_only)return 0;
    uintptr_t widget=ld_preview_diag_ref(c,element,0x17);
    if(ld_preview_diag_cid(widget)!=0x21ddu)return 0;
    uintptr_t render=ld_preview_diag_ref(c,element,0x3b);
    if(ld_preview_diag_cid(render)!=0x17fau || ld_preview_diag_ref(c,render,0x6f)!=m->target_recipe)return 0;
    uintptr_t handle=ld_preview_diag_ref(c,render,0x33);
    if(ld_preview_diag_ref(c,handle,0xb)!=m->target_layer)return 0;
    return ld_preview_scene_classify_target(m,element,render);
}
static int64_t ld_preview_scene_match_indexed(void *opaque,uintptr_t element,const struct ld_preview_tree_path *path,int index_only){
    struct ld_preview_scene_match *m=opaque;
    m->traversal_path=path;m->index_only=index_only;
    int64_t id=ld_preview_scene_match_element(m,element);
    m->traversal_path=NULL;m->index_only=0;return id;
}
static void ld_preview_initial_owner_common(struct ld_dart_context *c,int norect) {
    if((!ld_icon_bg_enabled()&&!__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE))||
       !__atomic_load_n(&g_glass_shared_scope_ready,__ATOMIC_ACQUIRE))return;
    uintptr_t fp=c->x[29],caller=0,pc=0,layer=0,recipe=0,rect=0;
    if(!ld_read_heap(fp,&caller,8)||!ld_read_heap(fp+8,&pc,8)||pc!=g_scene_owner_return||
       !ld_read_heap(caller-8,&layer,8)||ld_preview_diag_cid(layer)!=0x170du||
       !ld_read_heap(fp-0x10,&recipe,8)||ld_preview_diag_cid(recipe)!=0x27bfu||
       ld_preview_diag_ref(c,layer,0x4f)!=recipe||
       !ld_read_heap(fp-0x18,&rect,8)||ld_preview_diag_ref(c,layer,0x5b)!=(rect==c->x[22]?0:rect))return;
    uintptr_t native=c->x[0],carrier=0,field=0,holder=0,filter=0,vt=0,shared=0;
    uintptr_t expected=__atomic_load_n(&g_preview_scene_shared_entry,__ATOMIC_ACQUIRE);
    if(!expected||ld_preview_diag_cid(native)!=0x2de2u||ld_preview_diag_ref(c,native,0xb)!=recipe||
       !(carrier=ld_preview_diag_ref(c,native,7))||
       !ld_read_heap(carrier+7,&field,8)||field<4096||(field&7)||
       !ld_read_heap(field,&holder,8)||holder<4096||(holder&7)||
       !ld_read_heap(holder+0x30,&filter,8)||filter<4096||(filter&7)||
       !ld_read_heap(filter,&vt,8)||!vt||!ld_read_heap(vt+0x10,&shared,8)||shared!=expected)return;
    uint64_t fpsr=0;
#if defined(__aarch64__)
    __asm__ volatile("mrs %0,fpsr":"=r"(fpsr));
#endif
    double width=0,height=0,bounds[4];
    if(rect!=c->x[22]&&ld_read_heap(rect+7,bounds,sizeof bounds)){
        width=bounds[2]-bounds[0];height=bounds[3]-bounds[1];
    }else if(norect&&__atomic_load_n(&g_preview_scene_native_size_ready,__ATOMIC_ACQUIRE)){
        float wh[2];if(ld_read_heap(filter+0x10,wh,sizeof wh)){width=wh[0];height=wh[1];}
    }
    int icon_candidate=0;
    if(ld_icon_bg_enabled()&&!ld_icon_bg_owner_get(filter)){
        /* GridConfig only narrows an unknown icon's candidate dimensions.
         * A known filter does not need the six checked reads of its reference. */
        float ref_dp=ld_preview_reference_icon(c),density=ld_prismal_get_density();
        float ref_px=ld_preview_style_reference_px(ref_dp,density,g_home_options.icon_size_enabled,
            g_home_options.icon_size_percent,ld_icon_glass_effective_offset());
        if(ref_px>0.f)ref_px=fmaxf(ref_px,(float)ld_icon_get_dock_size()*density);
        icon_candidate=ld_icon_bg_size_candidate(width,height,ref_px);
    }
    int folder_candidate=__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE)&&
        !ld_preview_owner_get(filter)&&ld_preview_lattice_size_candidate(width,height);
    if(icon_candidate||folder_candidate){
        /* Existing native open/startAnim(false) observers report the stock
         * transition. Neither is a rendering suppression flag. */
        const uint64_t open_epoch=__atomic_load_n(&g_fsp_folder_open_epoch,__ATOMIC_ACQUIRE);
        const int opening=__atomic_load_n(&g_fsp_folder_open,__ATOMIC_ACQUIRE);
        const uint64_t probe_epoch=(open_epoch<<1)|!!opening;
        struct ld_preview_scene_match match={.ctx=c,.target_layer=layer,.target_recipe=recipe,
            .icon_candidate=icon_candidate,.folder_candidate=folder_candidate};
        int64_t id=0;unsigned nodes=0,unsupported=0;
        struct ld_preview_read_stats cache_stats={0};
        uint64_t walk_us=0;unsigned path_nodes=0,nearby_nodes=0;int path_hit=0,fallback=0;
        /* Stock trace creator (if already populated) provides the exact
         * current RenderObjectElement without traversing the root. Never
         * enable tracing or trust its pointer without layer+recipe checks. */
        if((icon_candidate||folder_candidate)&&g_icon_bg_creator_ready){
            const struct ld_preview_heap h={.base=c->x[28]<<32,.null_obj=c->x[22],.read=ld_read_heap};
            uintptr_t render=0,element=ld_icon_bg_creator_element(&h,layer,recipe,&render);
            if(element){id=ld_preview_scene_classify_target(&match,element,render);nodes=1;}
        }
        if(!match.target_found){
            uintptr_t ft=0,binding=0,root=0;
            if(ld_read_heap(c->x[26]+0x78,&ft,8)&&ld_read_heap(ft+0xe58,&binding,8)&&
               (root=ld_preview_diag_ref(c,binding,0x123))&&!ld_preview_diag_ref(c,root,7)){
                icon_candidate=icon_candidate&&ld_icon_bg_probe_once(filter);
                if(folder_candidate){
                    struct timespec now={0};(void)clock_gettime(CLOCK_MONOTONIC,&now);
                    uint64_t ms=(uint64_t)now.tv_sec*1000u+(uint64_t)now.tv_nsec/1000000u;
                    folder_candidate=ld_preview_probe_due_epoch(filter,ms,probe_epoch);
                }
                match.icon_candidate=icon_candidate;match.folder_candidate=folder_candidate;
                if(icon_candidate||folder_candidate){
                    struct ld_preview_tree tree={.heap={.base=c->x[28]<<32,.null_obj=c->x[22],.read=ld_read_heap},
                        .dispatch=c->x[21],.method=g_preview_visit_methods,.methods=sizeof(g_preview_visit_methods)/sizeof(g_preview_visit_methods[0])};
                    int timing=__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED);
                    struct timespec begin={0},end={0};
                    if(timing)clock_gettime(CLOCK_MONOTONIC,&begin);
                    int cached=ld_preview_read_cache_begin(ld_read_heap);
                    if(cached){tree.heap.read=ld_preview_read_cache_read;match.traversal_heap=&tree.heap;}
                    struct ld_preview_tree_path path;
                    int hint=ld_preview_path_get(layer,&path);
                    if(hint){
                        /* CI279: expanded-folder targets are adjacent in
                         * the live DFS order (typically 93 nodes apart).
                         * Rebuild the pending siblings during checked path
                         * replay, then walk its immediate successor only.
                         * A hint is never sufficient owner evidence. */
                        struct ld_preview_tree_frontier frontier={0};
                        int nearby=opening&&icon_candidate&&!folder_candidate;
                        uintptr_t el=nearby?ld_preview_tree_replay_frontier(&tree,root,&path,&frontier):
                            ld_preview_tree_replay_path(&tree,root,&path);
                        path_nodes=tree.visited;
                        if(el)id=ld_preview_scene_match_indexed(&match,el,&path,0);
                        if(match.target_found)path_hit=hint;
                        else if(el&&nearby){
                            unsigned before=tree.visited;
                            id=ld_preview_tree_continue_indexed(&tree,el,&path,&frontier,ld_preview_scene_match_indexed,&match);
                            nearby_nodes=tree.visited-before;
                            if(match.target_found)path_hit=3;
                        }
                        /* Neither a failed replay nor the bounded neighbour
                         * search consumes the normal DFS budget. */
                        if(!match.target_found){ld_preview_path_forget(layer);tree.visited=tree.unsupported=0;id=0;}
                    }
                    if(!match.target_found){
                        /* A full index on the first opening miss used to
                         * deliberately visit 6000 nodes even after the match.
                         * CI279 found the next 18 targets outside those
                         * reusable layer hashes, so retain only ordinary
                         * opportunistic indexing and stop at the exact match. */
                        fallback=1;
                        id=ld_preview_tree_find_indexed(&tree,root,ld_preview_scene_match_indexed,&match);
                    }
                    match.traversal_heap=NULL;
                    if(cached){cache_stats=ld_preview_read_stats;ld_preview_read_cache_end();}
                    if(timing&&clock_gettime(CLOCK_MONOTONIC,&end)==0){
                        int64_t ns=(int64_t)(end.tv_sec-begin.tv_sec)*1000000000LL+end.tv_nsec-begin.tv_nsec;
                        if(ns>0)walk_us=(uint64_t)ns/1000u;
                    }
                    nodes=tree.visited;unsupported=tree.unsupported;
                }
            }
        }
        if(match.icon_candidate&&nodes){
            if(match.icon_match)ld_icon_bg_owner_mark_scope(filter,1,ld_icon_bg_probe_scope(&match.icon_probe));
            ld_icon_bg_report(path_hit==3?"nearby":path_hit?"path":nodes==1?"creator":"first material",match.target_found,&match.icon_probe,nodes);
        }
        if(match.folder_match&&id>0&&folder_candidate){
            __atomic_store_n(&ld_preview_owner_active,1,__ATOMIC_RELEASE);
            ld_preview_owner_put(filter,id);
            if(ld_preview_owner_get(filter)!=id)id=0;
        }else id=0;
        if(nodes&&__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)){
            /* Startup-only cap hid the actual CI278 opening intervals.
             * Keep a limited sample for each observed open/close transition. */
            static __thread uint64_t last_epoch;
            static __thread unsigned reports;
            if(last_epoch!=probe_epoch){last_epoch=probe_epoch;reports=0;}
            /* Report bursts independently of folder-open sampling. AllApps
             * page changes do not increment that epoch; the old first-32
             * diagnostic cap masked subsequent batches. CPU wall time only. */
            static __thread struct {unsigned direct,walk,miss,visited,allapps;uint64_t us;} agg;
            static __thread uint64_t last_report_ms;
            if(__atomic_load_n(&g_ws_is_laptop_mode,__ATOMIC_ACQUIRE)){
                agg.direct+=nodes==1;agg.walk+=nodes>1;agg.miss+=!match.target_found;
                agg.visited+=nodes;agg.us+=walk_us;agg.allapps+=match.icon_probe.allapps!=0;
            }else memset(&agg,0,sizeof agg);
            struct timespec now={0};
            if(clock_gettime(CLOCK_MONOTONIC,&now)==0){
                uint64_t ms=(uint64_t)now.tv_sec*1000u+(uint64_t)now.tv_nsec/1000000u;
                if(__atomic_load_n(&g_ws_is_laptop_mode,__ATOMIC_ACQUIRE)&&
                   (agg.direct+agg.walk>=8u||ms-last_report_ms>=500u)){
                    ld_blog("ws owner lookup batch: direct=%u walk=%u miss=%u visited=%u allapps=%u walk_us=%llu",
                        agg.direct,agg.walk,agg.miss,agg.visited,agg.allapps,(unsigned long long)agg.us);
                    memset(&agg,0,sizeof agg);last_report_ms=ms;
                }
            }
            if(reports<32u){++reports;
                ld_blog("preview scene owner id=%lld nodes=%u unsupported=%u walk_us=%llu cache_raw=%u cache_hits=%u path=%d path_nodes=%u nearby_nodes=%u fallback=%d depth=%u indexed_routes=%u epoch=%llu open=%d icon=%d folder=%d found=%d folder_match=%d scope=%d",
                    (long long)id,nodes,unsupported,(unsigned long long)walk_us,cache_stats.raw_reads,cache_stats.block_hits,path_hit,path_nodes,nearby_nodes,fallback,match.target_depth,match.indexed_paths,(unsigned long long)probe_epoch,opening,icon_candidate,folder_candidate,match.target_found,match.folder_match,ld_glass_filter_scope_lookup(filter));}

        }
    }

#if defined(__aarch64__)
    __asm__ volatile("msr fpsr,%0"::"r"(fpsr));
#else
    (void)fpsr;
#endif
}
__attribute__((used)) static void ld_preview_initial_owner(struct ld_dart_context *c){ld_preview_initial_owner_common(c,0);}
__attribute__((used)) static void ld_preview_initial_owner_norect(struct ld_dart_context *c){ld_preview_initial_owner_common(c,1);}
LD_DART_OBSERVER(repl_preview_initial_owner,ld_preview_initial_owner,g_orig_preview_scene_owner)
LD_DART_OBSERVER(repl_preview_initial_owner_norect,ld_preview_initial_owner_norect,g_orig_preview_scene_owner_norect)
static void ld_preview_initial_owner_install(const struct native_api *api,const ld_lib_info *lib){
    if(g_scene_owner_attempted||(!ld_icon_bg_enabled()&&!__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE)))return;
    g_scene_owner_attempted=1;
    for(size_t i=0;i<sizeof(ld_preview_scene_sig)/sizeof(ld_preview_scene_sig[0]);i++)
        if(!ld_preview_diag_body(lib,ld_preview_scene_sig[i].va,ld_preview_scene_sig[i].n,ld_preview_scene_sig[i].sha,NULL)){
            ld_blog("preview scene owner disabled: mismatch +%lx",(unsigned long)ld_preview_scene_sig[i].va);return;
        }
    uintptr_t site=0;
    if(!ld_vaddr_to_runtime(lib,0x18d2574,&site)||!ld_vaddr_to_runtime(lib,0x18d2498,&g_scene_owner_return)||
       !ld_hook_site_safe(site,"preview-initial-owner")||!ld_pin_code_pages_soft(site,16))return;
    for(unsigned i=0;i<sizeof(g_preview_visit_methods)/sizeof(g_preview_visit_methods[0]);i++){
        uintptr_t rt=0;
        if(!ld_vaddr_to_runtime(lib,g_preview_visit_methods[i].target,&rt))return;
        g_preview_visit_methods[i].target=rt;
    }
    int ok=api->hook((void*)site,(void*)repl_preview_initial_owner,&g_orig_preview_scene_owner)==0&&g_orig_preview_scene_owner;
    uintptr_t no_rect=0;
    int nr=ld_vaddr_to_runtime(lib,0x18d269c,&no_rect)&&ld_hook_site_safe(no_rect,"preview-initial-owner-norect")&&
        ld_pin_code_pages_soft(no_rect,16)&&api->hook((void*)no_rect,(void*)repl_preview_initial_owner_norect,&g_orig_preview_scene_owner_norect)==0&&g_orig_preview_scene_owner_norect;
    ld_blog("preview scene initial owner installed=%d no_rect=%d; before native layer submission",!!ok,!!nr);
    if(ok&&nr)ld_icon_bg_direct_creator_install(api,lib);
}
#endif
