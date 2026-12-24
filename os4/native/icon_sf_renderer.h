#ifndef LD_ICON_SF_RENDERER_H
#define LD_ICON_SF_RENDERER_H
/* Exact 1383 engine adapter. No new surface, capture, or forced animation.
 * A root framebuffer render owns a bounded transient flight snapshot.
 * No native or Dart address is retained across a render invocation. */
#include "icon_sf_return.h"
#include "icon_sf_diagnostics.h"
#include "icon_sf_render_policy.h"
#include "icon_sf_probe.h"
#include "dart_heap.h"
#include "hyper_engine_resolver.h"
#include "sha256_region.h"

struct ld_rf_hfa4 { float x,y,r,b; };
typedef void (*ld_rf_render_target_fn)(void *, void *, void *, struct ld_rf_hfa4, unsigned, const float *);
typedef void (*ld_rf_dispatch_ctor_fn)(void *,void *,void *,unsigned,unsigned,unsigned,uint64_t,uint64_t);
static ld_rf_render_target_fn g_rf_render_target_orig;
static ld_rf_dispatch_ctor_fn g_rf_dispatch_ctor_orig;
/* Optional debug-only observer; no change to renderer input/output/state. */
static void (*g_rf_end_replay_orig)(void *);
static struct ld_rf_probe_layout g_rf_probe_layout;
static struct ld_rf_probe_budget g_rf_probe_budget;
static uintptr_t g_rf_engine_base, g_rf_exact_dhm;
static unsigned g_rf_root_hooks, g_rf_renderer_bound, g_rf_rotated_root_ready;
struct ld_rf_root_draw {
    void *canvas;
    struct ld_rf_flight flight;
    uint64_t screen;
    struct ld_rf_root_map map;
    int valid;
    unsigned candidate_matches, confirmed_draws;
};
static __thread struct ld_rf_root_draw *g_rf_root_draw;
static __thread struct ld_rf_render_guard g_rf_root_guard;
static inline int ld_rf_renderer_ready(void) {
    return __atomic_load_n(&g_rf_renderer_bound,__ATOMIC_ACQUIRE)!=0;
}
static inline uint64_t ld_rf_render_now(void) {
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t)) return 0;
    return (uint64_t)t.tv_sec*UINT64_C(1000000000)+t.tv_nsec;
}
static void ld_rf_dispatch_ctor(void *self,void *context,void *target,unsigned a,unsigned b,
                               unsigned blend,uint64_t rect0,uint64_t rect1) {
    uintptr_t lr=(uintptr_t)__builtin_return_address(0);
    g_rf_dispatch_ctor_orig(self,context,target,a,b,blend,rect0,rect1);
    if (g_rf_root_draw && g_rf_root_draw->valid &&
        lr==g_rf_engine_base+0xc63218u && self) {
        if (g_rf_root_draw->canvas) g_rf_root_draw->valid=0;
        else g_rf_root_draw->canvas=(uint8_t*)self+0x1d0u;
    }
}
/* Report only a changed rejection reason, not every raster pass. */
static __thread int g_rf_last_root_rejection=-1;
static inline void ld_rf_root_note(enum ld_rf_note_code code,const char*reason) {
    if(!__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)) return;
    if(g_rf_last_root_rejection!=(int)code) {
        g_rf_last_root_rejection=(int)code;
        ld_rf_note(code,reason);
    }
}
static void ld_rf_render_target(void *context,void *target,void *list,
        struct ld_rf_hfa4 rect,unsigned flag,const float *matrix) {
    uintptr_t lr=(uintptr_t)__builtin_return_address(0);
    struct ld_rf_root_draw root={0};
    struct ld_rf_root_draw *prior=g_rf_root_draw;
    if (!prior && (!ld_rf_renderer_ready() || !ld_rf_source_ready() || !ld_rf_tracking())) {
        g_rf_last_root_rejection=-1;
        g_rf_render_target_orig(context,target,list,rect,flag,matrix);
        return;
    }
    if (!prior && ld_rf_renderer_ready() && ld_rf_source_ready() && ld_rf_tracking() &&
        (lr==g_rf_engine_base+0xf48820u||lr==g_rf_engine_base+0xf4bb8cu||
         lr==g_rf_engine_base+0xf4d2d0u)) {
        root.screen=atomic_load_explicit(&g_ld_screen_state,memory_order_acquire);
        float r[4]={rect.x,rect.y,rect.r,rect.b};
        unsigned w,h;
        enum ld_rf_root_map_result map_result;
        if(!ld_rf_target_extent(target,g_rf_engine_base+0xdb2860u,&w,&h))
            ld_rf_root_note(LD_RF_ROOT_TEXTURE,"root rejected: verified texture extent unavailable");
        else if((map_result=ld_rf_root_map_validate(root.screen,r,matrix,w,h,
                    g_rf_rotated_root_ready && lr==g_rf_engine_base+0xf4d2d0u,&root.map))!=LD_RF_MAP_OK) {
            if(map_result==LD_RF_MAP_INVALID)
                ld_rf_root_note(LD_RF_ROOT_VIEWPORT,"root rejected: origin, logical viewport or unknown rotation");
            else if(map_result==LD_RF_MAP_DISPLAY)
                ld_rf_root_note(LD_RF_ROOT_DISPLAY,"root rejected: known framework display disagrees with logical viewport");
            else if(map_result==LD_RF_MAP_EXTENT)
                ld_rf_root_note(LD_RF_ROOT_EXTENT,"root rejected: logical viewport cannot cover texture with admitted rotations");
            else ld_rf_root_note(LD_RF_ROOT_MATRIX,"root rejected: no exact admitted root matrix");
        }
        else if(!ld_rf_read_root(&root.flight,ld_rf_render_now(),root.screen,
                                 root.map.width,root.map.height))
            ld_rf_root_note(LD_RF_ROOT_FLIGHT,"root rejected: fresh fullscreen return not available");
        else {
            g_rf_last_root_rejection=-1;
            root.valid=1;
            ld_rf_render_begin(&g_rf_root_guard,root.flight.epoch);
        }
    }
    else if(!prior) ld_rf_root_note(LD_RF_ROOT_CALLER,"root rejected: unverified present-frame caller");
    /* Unknown/nested targets must not inherit an outer canvas. */
    g_rf_root_draw=&root;
    g_rf_render_target_orig(context,target,list,rect,flag,matrix);
    g_rf_root_draw=prior;
    if (root.valid) {
        ld_rf_render_end(&g_rf_root_guard);
        /* Small, opt-in persistent breadcrumbs for test devices. No per-icon
         * logging, frame capture, names, pointers or coordinates. */
        if (__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)) {
            static __thread uint64_t last_epoch,last_ns;
            static __thread unsigned reports;
            uint64_t now=ld_rf_render_now();
            if(last_epoch!=root.flight.epoch) {last_epoch=root.flight.epoch;last_ns=0;reports=0;}
            if(reports<14u && (!last_ns || now-last_ns>=UINT64_C(100000000))) {
                ++reports;last_ns=now;
                ld_blog("icon SF return root epoch=%llu canvas=%d quarter=%u matches=%u confirmed=%u ambiguous=%u alpha=%.4f",
                    (unsigned long long)root.flight.epoch,root.canvas!=NULL,root.map.quarter,
                    root.candidate_matches,root.confirmed_draws,g_rf_root_guard.ambiguous,
                    ld_rf_tail_alpha(&root.flight));
            }
        }
    }
}
static inline int ld_rf_draw_matches(void *canvas,const float rect[4],const float m[16],
                                     const float top_matrix[16]) {
    struct ld_rf_root_draw *root=g_rf_root_draw;
    if (!root || !root->valid || root->canvas!=canvas ||
        root->screen!=atomic_load_explicit(&g_ld_screen_state,memory_order_acquire)) return 0;
    /* A later transform can change the clip's meaning; decline such cases. */
    for(unsigned i=0;i<16;i++) if(!(fabsf(m[i]-top_matrix[i])<=.0001f)) return 0;
    struct ld_rf_render_rect observed;
    if(!ld_rf_render_map_clip(&root->map,rect,m,&observed)) return 0;
    struct ld_rf_render_rect dest={root->flight.end.cx,root->flight.end.cy,
                                  root->flight.end.w,root->flight.end.h};
    int match=ld_rf_render_match(observed,dest);
    if(match) ++root->candidate_matches;
    return match;
}
static inline float ld_rf_draw_alpha(void) {
    struct ld_rf_root_draw *root=g_rf_root_draw;
    if (!root || !root->valid ||
        root->screen!=atomic_load_explicit(&g_ld_screen_state,memory_order_acquire) ||
        !ld_rf_render_candidate(&g_rf_root_guard)) return 1.0f;
    ++root->confirmed_draws;
    return ld_rf_tail_alpha(&root->flight);
}
static void ld_rf_probe_end_replay(void *self) {
    uintptr_t lr=(uintptr_t)__builtin_return_address(0);
    struct ld_rf_root_draw *root=g_rf_root_draw;
    if(root && ld_rf_probe_gate(__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED),
       ld_rf_renderer_ready() && ld_rf_source_ready() && ld_rf_tracking() &&
       atomic_load_explicit(&g_ld_rf_live,memory_order_acquire),
       root->valid,(uintptr_t)root->canvas,(uintptr_t)self,lr,g_rf_engine_base+0xc64454u,
       root->screen,atomic_load_explicit(&g_ld_screen_state,memory_order_acquire),
       root->flight.epoch)) {
        unsigned phase=ld_rf_probe_phase(ld_rf_tail_alpha(&root->flight));
        if(ld_rf_probe_available(&g_rf_probe_budget,root->flight.epoch,phase)) {
            struct ld_rf_flight now;
            if(ld_rf_read_root(&now,ld_rf_render_now(),root->screen,
                               root->map.width,root->map.height) &&
               now.epoch==root->flight.epoch &&
               root->screen==atomic_load_explicit(&g_ld_screen_state,memory_order_acquire)) {
                phase=ld_rf_probe_phase(ld_rf_tail_alpha(&now));
                if(ld_rf_probe_claim(&g_rf_probe_budget,now.epoch,phase)) {
                    struct ld_rf_probe_sample sample;
                    enum ld_rf_probe_code status=ld_rf_probe_inspect(
                        (uintptr_t)self,&g_rf_probe_layout,ld_read_heap,&sample);
                    ld_blog("icon SF return source probe epoch=%llu phase=%u status=%u texture=%u verified_extent=%u size=%ux%u pending=%u pending_extent=%u pending_pair30_34=%ux%u",
                        (unsigned long long)now.epoch,phase,(unsigned)status,
                        sample.texture_present,sample.texture_extent,sample.width,sample.height,
                        sample.pending,sample.pending_extent,sample.pending_a,sample.pending_b);
                }
            }
        }
    }
    g_rf_end_replay_orig(self);
}
static inline int ld_rf_engine_hash(const struct ld_hyper_engine_info *eng,
        uintptr_t va,size_t len,const char *expected) {
    uintptr_t p=eng->elf_base+va;
    if(p<eng->text_start||p>=eng->text_end||len>eng->text_end-p) return 0;
    struct ld_sha256 sha;
    unsigned char digest[32];
    static const char hex[]="0123456789abcdef";
    ld_sha256_init(&sha);ld_sha256_update(&sha,(const void*)p,len);ld_sha256_final(&sha,digest);
    for(unsigned i=0;i<32;i++)
        if(expected[i*2]!=hex[digest[i]>>4]||expected[i*2+1]!=hex[digest[i]&15]) return 0;
    return expected[64]==0;
}
static void ld_rf_renderer_install(const struct native_api *api,int enabled) {
    static int attempted;
    if(!enabled||attempted||!api||!api->hook) return;
    struct ld_hyper_engine_info eng;
    if(!ld_hyper_engine_locate(&eng)) return;
    attempted=1;
    /* Full bodies + exact leaf clip producer and three caller instructions.
     * No version-dependent fallback: unknown build retains legacy fallback. */
    if(!ld_rf_engine_hash(&eng,0xc621dc,0x5ee4,"d6c9314a0eeaa8eab4aad2617fdc71615c2983c483a279771ec023fbb4351bcd")||
       !ld_rf_engine_hash(&eng,0xc5cc9c,0x518,"a9dbc7f9680914efef0d20bda8de3577aeef191a595294fbec4050369e38f20b")||
       !ld_rf_engine_hash(&eng,0xc3c20c,0x5834,"d898880c9060e1e07fbb4831fd4736d95a067eb0dc4ab2602784fd8ff2b29de7")||
       !ld_rf_engine_hash(&eng,0xdb2860,0xc,"555f60d5f2bd8c2d583a7065ec07d06b98fa39a0689e802817a023473f32e91d")||
       !ld_rf_engine_hash(&eng,0xf48760,392,"e0e2d7bebc09a3629d2d9d2d63d58ef344544fc9603ab41bf399f0fc2baa3bab")||
       !ld_rf_engine_hash(&eng,0xf4bafc,340,"3a90d2dc7e31c9d2d3688c233a5ebd0501bbdc65545a313fe18243b2636825fa")||
       !ld_rf_engine_hash(&eng,0xf4bf4c,5304,"334066265a47c5263fc9e9cf750c0b495612c1f1e108f9914ae69d8ea13b9c55")||
       !ld_rf_engine_hash(&eng,0xc3aac8,0x64,"eef61d0fd2209cdee5a65dca0d1886ffc9d464bc6ac80a90e8331cf84fcb9b90")) {
        ld_blog("icon SF return renderer skipped: engine body mismatch");
        return;
    }
    static const uintptr_t sites[]={0xf4881c,0xf4bb88,0xf4d2cc};
    for(unsigned i=0;i<3;i++) {
        uint32_t ins=0;uintptr_t p=eng.elf_base+sites[i];
        if(p<eng.text_start||p>eng.text_end-4u) return;
        memcpy(&ins,(void*)p,4);
        uint32_t expected=UINT32_C(0x94000000)|((uint32_t)((INT64_C(0xc621dc)-(int64_t)sites[i])/4)&0x03ffffffu);
        if(ins!=expected) {ld_blog("icon SF return renderer skipped: caller mismatch");return;}
    }
    /* Pre-rotation only: attest the producers of captured logical extent
     * and angle, plus the out-of-line 90-degree matrix constant-load thunk.
     * On mismatch the previously proven identity-only path remains available. */
    g_rf_rotated_root_ready=
       ld_rf_engine_hash(&eng,0xe05e78,9788,"c7fe149cd58310cb92dc2ce48f5f0b87cb99a075a3d92031c61e284ec6209311") &&
       ld_rf_engine_hash(&eng,0xe09680,4352,"22e68ab164dfa1af8dfc1364cbf9610401acb79da2803b1a2d7f92089443758b") &&
       ld_rf_engine_hash(&eng,0xf48c3c,9256,"59231e591c892f51da300a76be007b1185844ea85f2b82eee6a99491c4cc8fea") &&
       ld_rf_engine_hash(&eng,0x1152cc8,8,"ab5676fabe1aa1ce05c9bb5fc068b24745d58cd9d010af728bcd7674f0fed1fb");
    ld_blog("icon SF return verified Vulkan pre-rotation=%u",g_rf_rotated_root_ready);
    /* Probe-only attestation is independent of the functional renderer.
     * Acquire's chain and Consume's pending/texture fields are checked
     * before their own hooks install; nothing is called by the probe. */
    int probe_verified=__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED) &&
       ld_rf_engine_hash(&eng,0xc4d868,5272,"6619aa38d3e1ec76ad000671e2becb95cf2589d67c7bd44ba06b9ada5bc59420") &&
       ld_rf_engine_hash(&eng,0xc45964,11624,"5d93f3fee620a6d9af51305ab3f54625321fbea0fd71cf5ce47ffb4e746cba82") &&
       ld_rf_engine_hash(&eng,0xc3be0c,596,"05ab94794d0b647aa2b37d55d516a097f2fc0913030a71eff97cda8524583981");
    g_rf_engine_base=eng.elf_base;
    g_rf_exact_dhm=eng.elf_base+0xc3c20cu;
    void *ctor=(void*)(eng.elf_base+0xc5cc9cu),*render=(void*)(eng.elf_base+0xc621dcu);
    if(api->hook(ctor,(void*)ld_rf_dispatch_ctor,(void**)&g_rf_dispatch_ctor_orig)!=0||!g_rf_dispatch_ctor_orig) {
        ld_blog("icon SF return renderer skipped: dispatcher hook failed");return;
    }
    if(api->hook(render,(void*)ld_rf_render_target,(void**)&g_rf_render_target_orig)!=0||!g_rf_render_target_orig) {
        ld_blog("icon SF return renderer skipped: root hook failed");return;
    }
    if(probe_verified) {
        g_rf_probe_layout=(struct ld_rf_probe_layout){
            eng.elf_base+0x119d7c0u, eng.elf_base+0x119c1b8u,
            eng.elf_base+0x119f270u, eng.elf_base+0x119cc50u,
            eng.elf_base+0xdb2860u};
        void *end=(void*)(eng.elf_base+0xc4d868u);
        int rc=api->hook(end,(void*)ld_rf_probe_end_replay,(void**)&g_rf_end_replay_orig);
        ld_blog("icon SF return read-only source probe installed=%d",rc==0&&g_rf_end_replay_orig!=NULL);
    } else if(__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED))
        ld_blog("icon SF return read-only source probe skipped: body attestation");
    __atomic_store_n(&g_rf_root_hooks,1u,__ATOMIC_RELEASE);
    ld_blog("icon SF return root renderer hooks installed; awaiting exact DrawHyperMaterial");
}
static inline int ld_rf_root_hooks_ready(void) {
    return __atomic_load_n(&g_rf_root_hooks,__ATOMIC_ACQUIRE)!=0;
}
static inline void ld_rf_renderer_bind_dhm(uintptr_t dhm) {
    if(ld_rf_root_hooks_ready()&&dhm==g_rf_exact_dhm) {
        __atomic_store_n(&g_rf_renderer_bound,1u,__ATOMIC_RELEASE);
        ld_blog("icon SF return renderer ready: exact root canvas and clip path");
    }
}
#endif
