#ifndef LD_WORKSPACE_MOTION_UI_H
#define LD_WORKSPACE_MOTION_UI_H
#include "workspace_motion_reader.h"
#include "workspace_motion_sig.h"
static void ld_workspace_motion_scene_pre(struct ld_ws_ctx*w){
    g_workspace_motion_pending=-1;
    if(!ld_workspace_motion_enabled()||__atomic_load_n(&g_ws_is_laptop_mode,__ATOMIC_ACQUIRE)||
       !__atomic_load_n(&g_workspace_motion_reader_ready,__ATOMIC_ACQUIRE))return;
    const struct ld_preview_heap h={.base=w->x[28]<<32,.null_obj=w->x[22],.read=ld_read_heap};
    uintptr_t fields=0;uint64_t fpsr=0;
#if defined(__aarch64__)
    __asm__ volatile("mrs %0,fpsr":"=r"(fpsr));
#endif
    if(h.read(w->x[26]+0x78,&fields,8)&&fields&&!(fields&7u))
        g_workspace_motion_pending=ld_workspace_motion_read(&h,fields);
#if defined(__aarch64__)
    __asm__ volatile("msr fpsr,%0"::"r"(fpsr));
#else
    (void)fpsr;
#endif
}
static void ld_workspace_motion_ui_install(const struct native_api *api,const ld_lib_info *lib){
    static int attempted;
    if(attempted||!ld_workspace_motion_enabled()||!api||!api->hook)return;
    attempted=1;
    for(unsigned i=0;i<sizeof ld_workspace_motion_sig/sizeof ld_workspace_motion_sig[0];i++)
        if(!ld_preview_diag_body(lib,ld_workspace_motion_sig[i].va,ld_workspace_motion_sig[i].n,ld_workspace_motion_sig[i].sha,NULL)){
            ld_blog("workspace motion disabled: exact AOT mismatch +%lx",(unsigned long)ld_workspace_motion_sig[i].va);return;
        }
    if(!ld_preview_motion_native_install(api,__atomic_load_n(&g_glass_shared_scope_ready,__ATOMIC_ACQUIRE))||
       !ld_shared_scene_render_install(api,lib))return;
    __atomic_store_n(&g_workspace_scene_render_pre_observer,ld_workspace_motion_scene_pre,__ATOMIC_RELEASE);
    __atomic_store_n(&g_workspace_motion_reader_ready,1,__ATOMIC_RELEASE);
    ld_blog("workspace motion phase reader + scene transport ready");
}
#endif
