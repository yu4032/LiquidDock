#ifndef LD_PREVIEW_OPEN_TRANSITION_H
#define LD_PREVIEW_OPEN_TRANSITION_H
/* Stock 1383 FolderCling lifecycle. onGridAnimEnd invokes the aggregate
 * open completion only after the last grid animation. Cancellation routes
 * via handleFolderClingCloseImmediately, teardown via onClose. These three
 * safe entry observers only end a matching scalar model's handoff. */
static void *g_orig_preview_open_finish __attribute__((used));
static void *g_orig_preview_open_abort __attribute__((used));
static void *g_orig_preview_cling_dispose __attribute__((used));
__attribute__((used)) static void ld_preview_open_finished(struct ld_dart_context *c){
    ld_preview_open_end(ld_preview_cling_model_id(c));
}
LD_DART_OBSERVER(repl_preview_open_finish,ld_preview_open_finished,g_orig_preview_open_finish)
LD_DART_OBSERVER(repl_preview_open_abort,ld_preview_open_finished,g_orig_preview_open_abort)
LD_DART_OBSERVER(repl_preview_cling_dispose,ld_preview_open_finished,g_orig_preview_cling_dispose)
static const struct {uintptr_t va;size_t n;unsigned char sha[32];} ld_preview_open_regions[]={
    {0xa8f820u,1344u,{0x5bu,0x9bu,0xcbu,0xadu,0xf9u,0x22u,0xffu,0x07u,0xfbu,0x24u,0x16u,0x38u,0x4eu,0x40u,0xa8u,0x24u,0xfcu,0xadu,0x7du,0x4cu,0xadu,0x09u,0x85u,0x7eu,0x48u,0x62u,0xd8u,0x28u,0xc6u,0x94u,0x73u,0x15u}},
    {0xb87af8u,576u,{0xc6u,0xa0u,0x62u,0xb0u,0x06u,0xb8u,0xd4u,0x72u,0xb4u,0xc9u,0x97u,0x9eu,0xa3u,0xadu,0x6au,0x4fu,0x91u,0xdcu,0x9au,0xcfu,0xe2u,0x4du,0xc4u,0x77u,0xe8u,0xe2u,0x05u,0xa3u,0x47u,0x77u,0x7cu,0x63u}},
    {0xa910d0u,524u,{0x23u,0xb9u,0xe5u,0x5bu,0x5au,0x8eu,0x06u,0xc8u,0xf1u,0x83u,0xe2u,0xd3u,0xd5u,0x02u,0x97u,0xf1u,0x6eu,0x7eu,0xfau,0x0bu,0x6au,0x0du,0x60u,0xc4u,0xfdu,0xaau,0x50u,0x37u,0x59u,0xa7u,0xd2u,0x57u}},
    {0xa95330u,596u,{0xebu,0x4cu,0xc4u,0x9au,0x42u,0x41u,0xdbu,0x12u,0x9bu,0x2du,0x1au,0xa2u,0x23u,0xddu,0x6du,0x0fu,0xa3u,0xc0u,0xccu,0xf1u,0x8eu,0x3cu,0x94u,0x3au,0xbau,0xb6u,0xa1u,0x6bu,0xf5u,0xaeu,0x5eu,0x59u}},
    {0x105c994u,880u,{0xbcu,0xa6u,0xf3u,0xc8u,0x33u,0xbau,0xb3u,0xa8u,0xa0u,0xf1u,0x35u,0x3du,0xf4u,0x70u,0x31u,0x00u,0xd5u,0x29u,0xdcu,0x25u,0x3au,0xa3u,0x05u,0x98u,0xeeu,0x55u,0xa8u,0xc7u,0xd4u,0x03u,0xa4u,0xcau}},
};
static void ld_preview_open_transition_install(const struct native_api *api,const ld_lib_info *lib){
    static int attempted;
    if(attempted||!__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE)||
       !g_home_options.folder_title_anim_present)return;
    attempted=1;
    if(g_home_options.folder_title_anim_vaddr[0]!=ld_preview_open_regions[0].va||
       g_home_options.folder_title_anim_vaddr[1]!=ld_preview_open_regions[1].va)return;
    uintptr_t rt[5]={0};
    /* Called before folder_size installs the existing open/start observers. */
    for(unsigned i=0;i<5;i++)if(!ld_preview_diag_body(lib,ld_preview_open_regions[i].va,
            ld_preview_open_regions[i].n,ld_preview_open_regions[i].sha,&rt[i]))return;
    void *replace[]={ (void*)repl_preview_open_finish,(void*)repl_preview_open_abort,(void*)repl_preview_cling_dispose };
    void **orig[]={ &g_orig_preview_open_finish,&g_orig_preview_open_abort,&g_orig_preview_cling_dispose };
    for(unsigned i=0;i<3;i++)if(!ld_hook_site_safe(rt[i+2],"preview-opening-lifecycle")||!ld_pin_code_pages_soft(rt[i+2],16))return;
    for(unsigned i=0;i<3;i++)if(api->hook((void*)rt[i+2],replace[i],orig[i])||!*orig[i])return;
    __atomic_store_n(&g_preview_open_lifecycle_ready,1,__ATOMIC_RELEASE);
    ld_blog("preview exposed icon opening handoff lifecycle ready");
}
#endif
