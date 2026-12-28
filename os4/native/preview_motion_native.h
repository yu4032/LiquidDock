#ifndef LD_PREVIEW_MOTION_NATIVE_H
#define LD_PREVIEW_MOTION_NATIVE_H
/* 1383 only; a scene submission carries POD snapshot, never Dart pointers.
 * Current FlutterView.render pre/post sets UI TLS, Engine::Render transfers
 * it into the exact LayerTree, and verified on-screen ScopedFrame::Raster
 * scopes DL clone creation (offscreen raster cannot consume a stale key). */
#include "preview_motion.h"
static unsigned g_preview_motion_native_installed;
static uintptr_t g_preview_motion_engine_base;
static uint64_t g_preview_motion_scene_serial;
static __thread const struct ld_preview_scene_packet *g_preview_motion_ui;
static __thread const struct ld_preview_scene_packet *g_preview_motion_paint;
static void (*g_scroll_motion_engine_render_hook)(uintptr_t tree, uintptr_t root, uintptr_t lr);
static int (*g_scroll_motion_raster_enter_hook)(uintptr_t tree, uintptr_t root, uintptr_t lr);
static void (*g_scroll_motion_raster_exit_hook)(int prev);
static void (*g_orig_preview_engine_render)(void*,int64_t,uintptr_t*,float);
static int (*g_orig_preview_scoped_raster)(void*,const void*,bool,void*,int64_t);
static void ld_preview_engine_render(void *engine,int64_t view,uintptr_t *unique_tree,float dpr) {
    /* std::unique_ptr is passed by invisible reference (x2), confirmed by
     * exact Engine::Render prologue. The live root pair is LayerTree+0. */
    uintptr_t lr=(uintptr_t)__builtin_return_address(0);
    void (*scroll_render)(uintptr_t,uintptr_t,uintptr_t)=__atomic_load_n(&g_scroll_motion_engine_render_hook,__ATOMIC_ACQUIRE);
    if(scroll_render&&unique_tree){
        uintptr_t tree=*unique_tree,root=0;
        if(tree&&!(tree&7u))memcpy(&root,(const void*)tree,sizeof root);
        scroll_render(tree,root,lr);
    }
    if(__atomic_load_n(&g_preview_motion_enabled,__ATOMIC_ACQUIRE)&&unique_tree) {
        uintptr_t tree=*unique_tree,root=0;
        if(tree && !(tree&7u)) {
            memcpy(&root,(const void*)tree,sizeof root);
            const struct ld_preview_scene_packet *ui=lr==g_preview_motion_engine_base+0xf338c4u?g_preview_motion_ui:NULL;
            if(ui&&ui->count) {
                struct ld_preview_scene_packet frozen=*ui;
                frozen.generation=__atomic_add_fetch(&g_preview_motion_scene_serial,1,__ATOMIC_RELAXED);
                if(!frozen.generation)frozen.generation=__atomic_add_fetch(&g_preview_motion_scene_serial,1,__ATOMIC_RELAXED);
                g_preview_motion_ui=NULL; /* one verified submit per witnessed UI scene */
                int ok=ld_preview_scene_store(tree,root,&frozen);
                if(__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)) {
                    static unsigned reports;static __thread int last=-1;
                    unsigned valid=0;for(unsigned i=0;i<frozen.count&&i<LD_PREVIEW_MOTION_ITEMS;i++)valid+=!!frozen.item[i].valid;
                    int state=ok?(int)valid:-2;
                    if(state!=last&&__atomic_fetch_add(&reports,1u,__ATOMIC_RELAXED)<24u) {
                        last=state;ld_blog("preview motion scene submit ok=%d serial=%llu items=%u valid=%u",ok,(unsigned long long)frozen.generation,frozen.count,valid);
                    }
                }
            } else ld_preview_scene_store(tree,root,NULL);
        }
    }
    g_orig_preview_engine_render(engine,view,unique_tree,dpr);
#ifdef LD_ICON_SF_RENDERER_H
    ld_rf_set_dpr(dpr);
    void (*rf_render)(void*)=__atomic_load_n(&g_rf_engine_render_hook,__ATOMIC_ACQUIRE);
    if(rf_render&&engine)rf_render(engine);
#endif
}
static int ld_preview_scoped_raster(void *frame,const void *tree,bool ignore_cache,void *damage,int64_t view) {
    struct ld_preview_scene_packet packet;
    const struct ld_preview_scene_packet *old=g_preview_motion_paint;
    uintptr_t root=0,lr=(uintptr_t)__builtin_return_address(0);
    if(tree)memcpy(&root,tree,sizeof root);
    int (*scroll_enter)(uintptr_t,uintptr_t,uintptr_t)=__atomic_load_n(&g_scroll_motion_raster_enter_hook,__ATOMIC_ACQUIRE);
    void (*scroll_exit)(int)=__atomic_load_n(&g_scroll_motion_raster_exit_hook,__ATOMIC_ACQUIRE);
    int prev_scroll=scroll_enter?scroll_enter((uintptr_t)tree,root,lr):0;
    g_preview_motion_paint=NULL;
    /* On-screen Rasterizer::DrawToSurfacesUnsafe at e381e8 has exact
     * virtual dispatch to ScopedFrame::Raster. Offscreen raster does not. */
    if(lr==g_preview_motion_engine_base+0xe381ecu &&
       __atomic_load_n(&g_preview_motion_enabled,__ATOMIC_ACQUIRE)&&tree) {
        if(ld_preview_scene_lookup((uintptr_t)tree,root,&packet)) {
            g_preview_motion_paint=&packet;
            if(__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)) {
                static unsigned reports;static __thread int last=-1;
                unsigned valid=0;for(unsigned i=0;i<packet.count&&i<LD_PREVIEW_MOTION_ITEMS;i++)valid+=!!packet.item[i].valid;
                if((int)valid!=last&&__atomic_fetch_add(&reports,1u,__ATOMIC_RELAXED)<24u) {
                    last=(int)valid;ld_blog("preview motion raster scene serial=%llu items=%u valid=%u",(unsigned long long)packet.generation,packet.count,valid);
                }
            }
        }
    }
    int result=g_orig_preview_scoped_raster(frame,tree,ignore_cache,damage,view);
    g_preview_motion_paint=old;
    if(scroll_exit)scroll_exit(prev_scroll);
    return result;
}
static inline void ld_preview_motion_clone_bind(uintptr_t src,uintptr_t dst,uintptr_t lr,int64_t id) {
    if(!dst || src==dst)return;
    if(!__atomic_load_n(&g_preview_motion_enabled,__ATOMIC_ACQUIRE)||id<=0){ld_preview_clone_erase(dst);return;}
    struct ld_preview_motion_item item;
    enum ld_preview_motion_status s;
    if(lr==g_preview_motion_engine_base+0x7dc114u && g_preview_motion_paint) {
        /* The stored SaveLayerBackdropOp+0x28 owns this exact new clone.
         * A current scene (even invalid) supersedes old motion metadata. */
        s=ld_preview_scene_item(g_preview_motion_paint,id,&item);
        if(s!=LD_PREVIEW_MOTION_UNKNOWN){
            int ok=ld_preview_clone_store(dst,&item);
            if(__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)) {
                static unsigned reports;static __thread int64_t last_id;static __thread int last_status=-1;
                int state=ok?(int)s:0;
                if((last_id!=id||state!=last_status)&&__atomic_fetch_add(&reports,1u,__ATOMIC_RELAXED)<32u) {
                    last_id=id;last_status=state;ld_blog("preview motion native clone id=%lld status=%d",(long long)id,state);
                }
            }
            return;
        }
        ld_preview_clone_erase(dst);return;
    }
    /* No frame packet on a fresh display-list operation: do not carry a
     * previous scene's pose through its reusable native recipe. */
    if(lr==g_preview_motion_engine_base+0x7dc114u){ld_preview_clone_erase(dst);return;}
    s=ld_preview_clone_lookup(src,id,&item);
    if(s!=LD_PREVIEW_MOTION_UNKNOWN)ld_preview_clone_store(dst,&item);
    else ld_preview_clone_erase(dst);
}
static int ld_preview_motion_native_install(const struct native_api *api,int shared_ready) {
    static int attempted;
    if(g_preview_motion_native_installed)return 1;
    if(attempted||!shared_ready||!api||!api->hook)return 0;
    struct ld_hyper_engine_info eng;
    if(!ld_hyper_engine_locate(&eng))return 0;
    attempted=1;
    if(!ld_engine_1383_match(&eng,LD_ENGINE_1383_PREVIEW_SCENE,"folder preview scene transport"))return 0;
    g_preview_motion_engine_base=eng.elf_base;
    void *r=(void*)(eng.elf_base+0xe2c964u),*p=(void*)(eng.elf_base+0xb230b4u);
    if(api->hook(r,(void*)ld_preview_engine_render,(void**)&g_orig_preview_engine_render)!=0||!g_orig_preview_engine_render||
       api->hook(p,(void*)ld_preview_scoped_raster,(void**)&g_orig_preview_scoped_raster)!=0||!g_orig_preview_scoped_raster) {
        ld_blog("preview motion native hook failed");return 0;
    }
    g_preview_motion_native_installed=1;return 1;
}
#endif
