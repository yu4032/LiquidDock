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
#include "engine_1383_regions.h"
#include "phone_engine_sampling.h"
#include "icon_exterior_clip.h"
static uintptr_t g_ld_icon_rect_witness_base;
static unsigned g_ld_icon_nested_rect_witness_ready;
static void (*g_drawer_parent_frame_cleanup)(void);
static int (*g_scroll_motion_root_enter_hook)(void *ctx);
static void (*g_scroll_motion_root_exit_hook)(int prev);
static int (*g_scroll_ramp_needs_frame_fn)(uint64_t now_ns);
static void (*g_scroll_ramp_from_rf_fn)(uint64_t epoch);
typedef void (*ld_rf_schedule_frame_fn)(void *engine, bool regenerate_layer_tree);
typedef void (*ld_rf_draw_last_fn)(void *shell, void *recorder_uptr);
static ld_rf_schedule_frame_fn g_rf_schedule_frame;
static ld_rf_draw_last_fn g_rf_draw_last_orig;
static uintptr_t g_rf_last_engine;
static void (*g_rf_engine_render_hook)(void *engine);
static void (*g_rf_ui_kick_fn)(void);
static inline int ld_rf_pump_ready(void) {
    return __atomic_load_n(&g_rf_schedule_frame, __ATOMIC_ACQUIRE) != NULL;
}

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
static uintptr_t g_rf_dispatch_ret_va = 0xc63218u;
static uintptr_t g_rf_root_ret_va[3] = {0xf48820u, 0xf4bb8cu, 0xf4d2d0u};
static uintptr_t g_rf_tex_extent_va = 0xdb2860u;
static unsigned g_rf_root_hooks, g_rf_renderer_bound, g_rf_rotated_root_ready;
static inline int ld_rf_is_root_return(uintptr_t lr) {
    return lr==g_rf_engine_base+g_rf_root_ret_va[0] ||
           lr==g_rf_engine_base+g_rf_root_ret_va[1] ||
           lr==g_rf_engine_base+g_rf_root_ret_va[2];
}
struct ld_rf_root_draw {
    void *canvas;
    struct ld_rf_flight flight;
    struct ld_rf_rect fly_pose;
    uint64_t screen;
    struct ld_rf_root_map map;
    int valid;
    unsigned candidate_matches, confirmed_draws;
    unsigned eligible_donors;
    unsigned target_donor_idx;
    int flying_drawn;
    float fly_alpha;
};
static __thread struct ld_rf_root_draw *g_rf_root_draw;
static __thread struct ld_rf_render_guard g_rf_root_guard;
static __thread uint64_t g_rf_donor_epoch;
static __thread unsigned g_rf_prev_eligible_donors;
static inline int ld_rf_flying_in_root(void) {
    struct ld_rf_root_draw *root=g_rf_root_draw;
    return root && root->valid && root->flight.phase==LD_RF_FLYING &&
        root->screen==atomic_load_explicit(&g_ld_screen_state,memory_order_acquire);
}
static inline int ld_rf_flying_full_shared_in_root(void) {
    return ld_rf_flying_in_root() && g_rf_root_draw->fly_alpha < 0.88f;
}
static inline uint64_t ld_rf_current_epoch_in_root(void) {
    struct ld_rf_root_draw *root=g_rf_root_draw;
    return (root && root->valid) ? root->flight.epoch : 0u;
}
static inline int ld_rf_synthetic_in_root(void) {
    struct ld_rf_root_draw *root=g_rf_root_draw;
    return root && root->valid &&
        ((root->flight.phase==LD_RF_FLYING && root->flight.has_rect) ||
         root->flight.phase==LD_RF_HANDOFF) &&
        root->screen==atomic_load_explicit(&g_ld_screen_state,memory_order_acquire);
}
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
    if(g_ld_icon_rect_witness&&lr==g_rf_engine_base+g_rf_dispatch_ret_va&&self){
        /* Exactly one dispatcher in this root lifetime. Multiple apparent
         * canvases revoke the witness rather than reusing earlier tags. */
        if(g_ld_icon_rect_witness->canvas)g_ld_icon_rect_witness=NULL;
        else g_ld_icon_rect_witness->canvas=(uint8_t*)self+0x1d0u;
    }
    if (g_rf_root_draw && g_rf_root_draw->valid &&
        lr==g_rf_engine_base+g_rf_dispatch_ret_va && self) {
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
/* Scoped to the original native present RenderToTarget calls, independent
 * of whether the separate return-animation state machine has a flight. */
static void ld_rf_render_target_scoped(void *context,void *target,void *list,
        struct ld_rf_hfa4 rect,unsigned flag,const float *matrix,uintptr_t lr){
    struct ld_icon_rect_witness_scope scope;
    struct ld_icon_rect_witness_scope *prior=g_ld_icon_rect_witness;
    scope.canvas=NULL;scope.valid=0;scope.nested_valid=0;
    scope.nested_ready=__atomic_load_n(&g_ld_icon_nested_rect_witness_ready,__ATOMIC_ACQUIRE);
    g_ld_icon_rect_witness=(!prior&&__atomic_load_n(&g_ld_icon_rect_witness_base,__ATOMIC_ACQUIRE)&&
        ld_rf_is_root_return(lr))?&scope:NULL;
    void (*cleanup)(void)=__atomic_load_n(&g_drawer_parent_frame_cleanup,__ATOMIC_ACQUIRE);
    if(!prior&&cleanup)cleanup();
    int (*scroll_enter)(void*)=__atomic_load_n(&g_scroll_motion_root_enter_hook,__ATOMIC_ACQUIRE);
    void (*scroll_exit)(int)=__atomic_load_n(&g_scroll_motion_root_exit_hook,__ATOMIC_ACQUIRE);
    int scroll_root=!prior&&ld_rf_is_root_return(lr);
    int prev_scroll=(scroll_root&&scroll_enter)?scroll_enter(context):0;
    g_rf_render_target_orig(context,target,list,rect,flag,matrix);
    if(scroll_root&&scroll_exit)scroll_exit(prev_scroll);
    if(!prior&&cleanup)cleanup();
    g_ld_icon_rect_witness=prior;
}
static void ld_rf_render_target(void *context,void *target,void *list,
        struct ld_rf_hfa4 rect,unsigned flag,const float *matrix) {
    uintptr_t lr=(uintptr_t)__builtin_return_address(0);
    struct ld_rf_root_draw root={0};
    struct ld_rf_root_draw *prior=g_rf_root_draw;
    if (!prior && (!ld_rf_renderer_ready() || !ld_rf_source_ready() || !ld_rf_tracking())) {
        g_rf_last_root_rejection=-1;
        ld_rf_render_target_scoped(context,target,list,rect,flag,matrix,lr);
        return;
    }
    if (!prior && ld_rf_renderer_ready() && ld_rf_source_ready() && ld_rf_tracking() &&
        ld_rf_is_root_return(lr)) {
        root.screen=atomic_load_explicit(&g_ld_screen_state,memory_order_acquire);
        float r[4]={rect.x,rect.y,rect.r,rect.b};
        unsigned w,h;
        enum ld_rf_root_map_result map_result;
        uint64_t render_ns=ld_rf_render_now();
        if(!ld_rf_target_extent(target,g_rf_engine_base+g_rf_tex_extent_va,&w,&h))
            ld_rf_root_note(LD_RF_ROOT_TEXTURE,"root rejected: verified texture extent unavailable");
        else if((map_result=ld_rf_root_map_validate(root.screen,r,matrix,w,h,
                    g_rf_rotated_root_ready && lr==g_rf_engine_base+g_rf_root_ret_va[2],&root.map))!=LD_RF_MAP_OK) {
            if(map_result==LD_RF_MAP_INVALID)
                ld_rf_root_note(LD_RF_ROOT_VIEWPORT,"root rejected: origin, logical viewport or unknown rotation");
            else if(map_result==LD_RF_MAP_DISPLAY)
                ld_rf_root_note(LD_RF_ROOT_DISPLAY,"root rejected: known framework display disagrees with logical viewport");
            else if(map_result==LD_RF_MAP_EXTENT)
                ld_rf_root_note(LD_RF_ROOT_EXTENT,"root rejected: logical viewport cannot cover texture with admitted rotations");
            else ld_rf_root_note(LD_RF_ROOT_MATRIX,"root rejected: no exact admitted root matrix");
        }
        else if(!ld_rf_read_root(&root.flight,render_ns,root.screen,
                                 root.map.width,root.map.height))
            ld_rf_root_note(LD_RF_ROOT_FLIGHT,"root rejected: fresh fullscreen return not available");
        else {
            g_rf_last_root_rejection=-1;
            root.valid=1;
            if(g_rf_donor_epoch!=root.flight.epoch) {
                g_rf_donor_epoch=root.flight.epoch;
                g_rf_prev_eligible_donors=0;
            }
            root.target_donor_idx=g_rf_prev_eligible_donors>0 ? (g_rf_prev_eligible_donors-1u) : 0u;
            if(root.flight.phase==LD_RF_FLYING) {
                if(root.flight.has_rect) {
                    ld_rf_predict_pose(&root.flight,render_ns,&root.fly_pose);
                    struct ld_rf_flight pred_f=root.flight;
                    pred_f.now=root.fly_pose;
                    root.fly_alpha=ld_rf_fly_step(root.flight.epoch,ld_rf_fly_alpha(&pred_f));
                } else {
                    root.fly_alpha=0.0f;
                }
            } else if(root.flight.phase==LD_RF_HANDOFF) {
                root.fly_pose=root.flight.end;
                root.fly_alpha=1.0f;
            }
            ld_rf_render_begin(&g_rf_root_guard,root.flight.epoch);
        }
    }
    else if(!prior) ld_rf_root_note(LD_RF_ROOT_CALLER,"root rejected: unverified present-frame caller");
    /* Unknown/nested targets must not inherit an outer canvas. */
    g_rf_root_draw=&root;
    ld_rf_render_target_scoped(context,target,list,rect,flag,matrix,lr);
    g_rf_root_draw=prior;
    if (root.valid) {
        ld_rf_render_end(&g_rf_root_guard);
        if (root.flight.phase==LD_RF_HANDOFF && root.confirmed_draws>0)
            ld_rf_complete_handoff(root.flight.epoch);
        if (root.eligible_donors>0) g_rf_prev_eligible_donors=root.eligible_donors;
        /* Small, opt-in persistent breadcrumbs for test devices. No per-icon
         * logging, frame capture, names, pointers or coordinates. */
        if (__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)) {
            static __thread uint64_t last_epoch,last_ns;
            static __thread unsigned reports;
            uint64_t now=ld_rf_render_now();
            if(last_epoch!=root.flight.epoch) {last_epoch=root.flight.epoch;last_ns=0;reports=0;}
            int report_now=(root.flight.phase==LD_RF_LANDING || root.flight.phase==LD_RF_HANDOFF)
                ? (reports<20u)
                : (reports<24u && (!last_ns || now-last_ns>=UINT64_C(50000000)));
            if(report_now) {
                ++reports;last_ns=now;
                ld_blog("icon SF return root epoch=%llu phase=%d canvas=%d quarter=%u matches=%u confirmed=%u ambiguous=%u fly=%d donors=%u fly_a=%.4f alpha=%.4f",
                    (unsigned long long)root.flight.epoch,root.flight.phase,root.canvas!=NULL,root.map.quarter,
                    root.candidate_matches,root.confirmed_draws,g_rf_root_guard.ambiguous,
                    root.flying_drawn,root.eligible_donors,(double)root.fly_alpha,
                    root.flight.phase==LD_RF_LANDING ? -1.0 : (double)ld_rf_tail_alpha(&root.flight));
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
    if (root->flight.phase==LD_RF_FLYING) {
        return 0.0f;
    }
    if (root->flight.phase==LD_RF_HANDOFF) {
        return root->flying_drawn ? 0.0f : 1.0f;
    }
    if (root->flight.phase==LD_RF_LANDING) {
        float a=ld_rf_landing_step(root->flight.epoch,ld_rf_render_now());
        if (__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)) {
            ld_blog("icon SF landing fade epoch=%llu alpha=%.4f",(unsigned long long)root->flight.epoch,(double)a);
        }
        return a;
    }
    return ld_rf_tail_alpha(&root->flight);
}
static inline void ld_rf_pump_frame_ui(void *engine) {
    ld_rf_schedule_frame_fn sched=__atomic_load_n(&g_rf_schedule_frame,__ATOMIC_ACQUIRE);
    if (!engine || !sched) return;
    uint64_t now=ld_rf_render_now();
    int (*ramp_need)(uint64_t)=__atomic_load_n(&g_scroll_ramp_needs_frame_fn,__ATOMIC_ACQUIRE);
    if (ld_rf_needs_frame(now,
            atomic_load_explicit(&g_ld_screen_state,memory_order_acquire)) ||
        (ramp_need && ramp_need(now))) {
        sched(engine, false);
    }
}
static void ld_rf_on_engine_render_ui(void *engine) {
    if (!engine) return;
    __atomic_store_n(&g_rf_last_engine,(uintptr_t)engine,__ATOMIC_RELEASE);
    ld_rf_pump_frame_ui(engine);
}
static void ld_rf_ui_kick(void) {
    void *engine=(void*)__atomic_load_n(&g_rf_last_engine,__ATOMIC_ACQUIRE);
    ld_rf_pump_frame_ui(engine);
}
static void ld_rf_on_draw_last_layer_trees(void *shell, void *recorder_uptr) {
    g_rf_draw_last_orig(shell, recorder_uptr);
    void *engine=NULL;
    if (shell) memcpy(&engine,(const uint8_t*)shell+0x790u,sizeof engine);
    if (engine) {
        __atomic_store_n(&g_rf_last_engine,(uintptr_t)engine,__ATOMIC_RELEASE);
        ld_rf_pump_frame_ui(engine);
    }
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
/* The exact FillRect geometry is the sole exception to the no-GPU
 * ancestor rule. Observe the native append, not merely a matching AABB. */
typedef void (*ld_icon_clip_geometry_fn)(void*,const void*,unsigned,bool,bool,unsigned);
static ld_icon_clip_geometry_fn g_ld_icon_clip_geometry_orig;
static uintptr_t g_ld_icon_clip_ret0_va = 0xc50c9cu;
static uintptr_t g_ld_icon_clip_ret1_va = 0xc5127cu;
static uintptr_t g_ld_icon_fill_rect_vt_va = 0x119b280u;
static inline int ld_icon_clip_subpass_count(const void *canvas,unsigned *count){
    uintptr_t sub=0;
    return ld_icon_clip_vector(canvas,0xf8,0x30,8,&sub,count)&&*count;
}
static inline int ld_icon_current_replay(const void *canvas,uintptr_t *replay,unsigned *nr,
                                        unsigned *depth,float origin[2]){
    uintptr_t sub=0,origins=0;unsigned ns=0,no=0;
    if(!ld_icon_clip_vector(canvas,0xf8,0x30,8,&sub,&ns)||!ns||
       !ld_icon_clip_vector(canvas,0x178,0x138,7,&origins,&no)||no+1!=ns)return 0;
    *depth=ns-1u;origin[0]=origin[1]=0;
    if(no)memcpy(origin,(const void*)(origins+(no-1u)*0x138u+0x128u),8);
    return isfinite(origin[0])&&isfinite(origin[1])&&
        ld_icon_clip_vector((const void*)(sub+*depth*0x30u),0,0x120,64,replay,nr);
}
static inline int ld_icon_read_clip_matrix(const void *canvas,float m[16]){
    uint64_t start=ld_icon_clip_u64(canvas,0x138),count=ld_icon_clip_u64(canvas,0x140);
    uintptr_t pages=ld_icon_clip_ptr(canvas,0x120),end=ld_icon_clip_ptr(canvas,0x128);
    if(!pages||pages<4096||end<pages||(end-pages)%8||!count||count>0x10000||
       start>0x100000||start+count>0x100000)return 0;
    uint64_t i=start+count-1;
    if((i>>4)>=(end-pages)/8)return 0;
    uintptr_t p=ld_icon_clip_ptr((void*)pages,(unsigned)(i>>4)*8u);
    if(p<4096)return 0;
    memcpy(m,(void*)(p+(i&15u)*0x260u),64);
    return ld_icon_affine(m);
}
/* PushSubpass(optional<Rect>, height) receives the option by pointer in x1.
 * The native object is Canvas+0xf8. Observe the actual clip stack lifecycle
 * instead of assuming that replay buffer addresses identify a mask lifetime. */
static void (*g_ld_icon_push_subpass_orig)(void*,const void*,uint64_t);
static void (*g_ld_icon_pop_subpass_orig)(void*);
static inline struct ld_icon_rect_witness_scope *ld_icon_subpass_witness(void *self){
    struct ld_icon_rect_witness_scope *s=g_ld_icon_rect_witness;
    return s&&s->nested_ready&&s->canvas&&(uint8_t*)s->canvas+0xf8u==self?s:NULL;
}
static inline void ld_icon_nested_witness_disable(struct ld_icon_rect_witness_scope *s){
    if(s){s->nested_ready=0;s->nested_valid=0;}
}
static void ld_icon_push_subpass(void *self,const void *bounds,uint64_t height){
    struct ld_icon_rect_witness_scope *s=ld_icon_subpass_witness(self);
    unsigned before=0,after=0;
    if(s){if(ld_icon_clip_subpass_count(s->canvas,&before)&&before<8)ld_icon_rect_witness_invalidate_from(s,before);
          else ld_icon_nested_witness_disable(s);}
    g_ld_icon_push_subpass_orig(self,bounds,height);
    if(s&&s==g_ld_icon_rect_witness&&s->nested_ready&&
       (!ld_icon_clip_subpass_count(s->canvas,&after)||after!=before+1u))ld_icon_nested_witness_disable(s);
}
static void ld_icon_pop_subpass(void *self){
    struct ld_icon_rect_witness_scope *s=ld_icon_subpass_witness(self);
    unsigned before=0,after=0;
    if(s){if(ld_icon_clip_subpass_count(s->canvas,&before)&&before>1)ld_icon_rect_witness_invalidate_from(s,before-1u);
          else ld_icon_nested_witness_disable(s);}
    g_ld_icon_pop_subpass_orig(self);
    if(s&&s==g_ld_icon_rect_witness&&s->nested_ready&&
       (!ld_icon_clip_subpass_count(s->canvas,&after)||after+1u!=before))ld_icon_nested_witness_disable(s);
}
static void ld_icon_clip_geometry(void *canvas,const void *geometry,unsigned op,bool aa,bool special,unsigned aa_mode){
    uintptr_t lr=(uintptr_t)__builtin_return_address(0);
    uintptr_t base=__atomic_load_n(&g_ld_icon_rect_witness_base,__ATOMIC_ACQUIRE);
    struct ld_icon_rect_witness_scope *s=g_ld_icon_rect_witness;
    uintptr_t replay=0;unsigned nr=0,depth=0;
    float m[16],expected[16],origin[2];struct ld_icon_clip_rect raw={0};int candidate=0;
    if(base&&s&&s->canvas==canvas&&ld_icon_current_replay(canvas,&replay,&nr,&depth,origin)&&
       (!depth||s->nested_ready)){
        /* Restore can trim this replay vector within the same subpass. A
         * later ClipGeometry append at the same index must never reuse a tag. */
        ld_icon_rect_witness_prune_depth(s,depth,nr);
        if(nr<64&&geometry&&op==1&&!special&&
           (lr==base+g_ld_icon_clip_ret0_va||lr==base+g_ld_icon_clip_ret1_va)&&
           ld_icon_clip_ptr(geometry,0)==base+g_ld_icon_fill_rect_vt_va&&ld_icon_read_clip_matrix(canvas,m)&&
           ld_icon_clip_local_matrix(m,origin[0],origin[1],expected)){
            struct ld_icon_clip_rect r=ld_icon_clip_read_rect(geometry,8);
            candidate=ld_icon_bounds(m,r.l,r.t,r.r,r.b,&raw);
        }
    }
    g_ld_icon_clip_geometry_orig(canvas,geometry,op,aa,special,aa_mode);
    unsigned after=0,after_depth=0;float after_origin[2];
    if(!candidate||g_ld_icon_rect_witness!=s||(!s->nested_ready&&depth)||
       !ld_icon_current_replay(canvas,&replay,&after,&after_depth,after_origin)||
       after!=nr+1u||after_depth!=depth||memcmp(origin,after_origin,sizeof origin))return;
    const uint8_t *e=(const uint8_t*)(replay+nr*0x120u);
    float frozen[16];memcpy(frozen,e+0xc8,64);
    if(!ld_icon_affine(frozen))return;
    for(unsigned k=0;k<16;k++)if(fabsf(frozen[k]-expected[k])>.001f)return;
    ld_icon_rect_witness_record_depth(s,depth,nr,e,raw);
}
static void ld_icon_rect_witness_install(const struct native_api *api,const struct ld_hyper_engine_info *eng){
    if(g_ld_icon_clip_geometry_orig||!api||!api->hook)return;
    int is_pad=ld_engine_1383_match(eng,LD_ENGINE_1383_FILL_RECT,"icon FillRect witness");
    int is_phone=!is_pad&&ld_phone_fill_rect_regions_verified(eng);
    if(!is_pad&&!is_phone)return;
    uintptr_t base=eng->elf_base;
    uintptr_t cg_va=is_phone?LD_PHONE_CLIP_GEOMETRY_VA:0xc394ecu;
    uintptr_t push_va=is_phone?LD_PHONE_PUSH_SUBPASS_VA:0xd7b700u;
    uintptr_t pop_va=is_phone?LD_PHONE_POP_SUBPASS_VA:0xd7b8d4u;
    g_ld_icon_clip_ret0_va=is_phone?LD_PHONE_CLIP_RECT_RET_VA:0xc50c9cu;
    g_ld_icon_clip_ret1_va=is_phone?LD_PHONE_CLIP_RRECT_RET_VA:0xc5127cu;
    g_ld_icon_fill_rect_vt_va=is_phone?LD_PHONE_FILL_RECT_VT_VA:0x119b280u;
    if(api->hook((void*)(base+cg_va),(void*)ld_icon_clip_geometry,(void**)&g_ld_icon_clip_geometry_orig)==0&&g_ld_icon_clip_geometry_orig){
        int nested_ok=is_phone
            ? ld_phone_nested_rect_regions_verified(eng)
            : ld_engine_1383_match(eng,LD_ENGINE_1383_NESTED_RECT_SCOPE,"icon nested FillRect lifecycle");
        if(nested_ok&&
           api->hook((void*)(base+push_va),(void*)ld_icon_push_subpass,(void**)&g_ld_icon_push_subpass_orig)==0&&g_ld_icon_push_subpass_orig&&
           api->hook((void*)(base+pop_va),(void*)ld_icon_pop_subpass,(void**)&g_ld_icon_pop_subpass_orig)==0&&g_ld_icon_pop_subpass_orig){
            __atomic_store_n(&g_ld_icon_nested_rect_witness_ready,1,__ATOMIC_RELEASE);
            ld_blog("icon exterior nested FillRect lifecycle witness ready");
        }
        __atomic_store_n(&g_ld_icon_rect_witness_base,base,__ATOMIC_RELEASE);
        ld_blog("icon exterior FillRect replay producer witness installed");
    }
}
static void ld_rf_renderer_install(const struct native_api *api,int enabled) {
    static int attempted;
    if(!enabled||attempted||!api||!api->hook) return;
    struct ld_hyper_engine_info eng;
    if(!ld_hyper_engine_locate(&eng)) return;
    attempted=1;
    /* Full bodies + exact leaf clip producer and three caller instructions.
     * No version-dependent fallback: unknown build retains legacy fallback. */
    int is_pad1383 = ld_engine_1383_match(&eng,LD_ENGINE_1383_ROOT_RENDER,"icon SF root renderer");
    int is_phone = !is_pad1383 && ld_phone_root_render_regions_verified(&eng);
    if(!is_pad1383 && !is_phone) return;
    uintptr_t sites[3];
    uintptr_t render_va, ctor_va, dhm_va, dispatch_ret_va, tex_extent_va;
    if (is_phone) {
        sites[0]=LD_PHONE_ROOT_CALLSITE_0; sites[1]=LD_PHONE_ROOT_CALLSITE_1; sites[2]=LD_PHONE_ROOT_CALLSITE_2;
        render_va=LD_PHONE_ROOT_RENDER_VA;
        ctor_va=LD_PHONE_DISPATCH_CTOR_VA;
        dhm_va=LD_PHONE_DHM_VA;
        dispatch_ret_va=LD_PHONE_DISPATCH_CTOR_RET_VA;
        tex_extent_va=LD_PHONE_TEXTURE_VK_EXTENT_VA;
    } else {
        sites[0]=0xf4881cu; sites[1]=0xf4bb88u; sites[2]=0xf4d2ccu;
        render_va=0xc621dcu;
        ctor_va=0xc5cc9cu;
        dhm_va=0xc3c20cu;
        dispatch_ret_va=0xc63218u;
        tex_extent_va=0xdb2860u;
    }
    for(unsigned i=0;i<3;i++) {
        uint32_t ins=0;uintptr_t p=eng.elf_base+sites[i];
        if(p<eng.text_start||p>eng.text_end-4u) return;
        memcpy(&ins,(void*)p,4);
        uint32_t expected=UINT32_C(0x94000000)|((uint32_t)(((int64_t)render_va-(int64_t)sites[i])/4)&0x03ffffffu);
        if(ins!=expected) {ld_blog("icon SF return renderer skipped: caller mismatch");return;}
    }
    /* Pre-rotation only: attest the producers of captured logical extent
     * and angle, plus the out-of-line 90-degree matrix constant-load thunk.
     * On mismatch the previously proven identity-only path remains available. */
    g_rf_rotated_root_ready=is_pad1383 && ld_engine_1383_match(&eng,LD_ENGINE_1383_PRE_ROTATION,"icon SF pre-rotation");
    ld_blog("icon SF return verified Vulkan pre-rotation=%u",g_rf_rotated_root_ready);
    /* Probe-only attestation is independent of the functional renderer.
     * Acquire's chain and Consume's pending/texture fields are checked
     * before their own hooks install; nothing is called by the probe. */
    int probe_verified=is_pad1383 && __atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)&&
        ld_engine_1383_match(&eng,LD_ENGINE_1383_RETURN_PROBE,"icon SF source probe");
    g_rf_engine_base=eng.elf_base;
    g_rf_exact_dhm=eng.elf_base+dhm_va;
    g_rf_dispatch_ret_va=dispatch_ret_va;
    g_rf_root_ret_va[0]=sites[0]+4u;
    g_rf_root_ret_va[1]=sites[1]+4u;
    g_rf_root_ret_va[2]=sites[2]+4u;
    g_rf_tex_extent_va=tex_extent_va;
    void *ctor=(void*)(eng.elf_base+ctor_va),*render=(void*)(eng.elf_base+render_va);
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
    int pump_verified = is_phone
        ? ld_phone_return_pump_regions_verified(&eng)
        : ld_engine_1383_match(&eng,LD_ENGINE_1383_RETURN_PUMP,"icon SF landing pump");
    if (pump_verified) {
        uintptr_t draw_last_va = is_phone ? LD_PHONE_DRAW_LAST_VA : 0xe51aacu;
        uintptr_t sched_va = is_phone ? LD_PHONE_SCHEDULE_FRAME_VA : 0xe2c91cu;
        void *draw_last=(void*)(eng.elf_base+draw_last_va);
        if (api->hook(draw_last,(void*)ld_rf_on_draw_last_layer_trees,(void**)&g_rf_draw_last_orig)==0 && g_rf_draw_last_orig) {
            __atomic_store_n(&g_rf_schedule_frame,(ld_rf_schedule_frame_fn)(eng.elf_base+sched_va),__ATOMIC_RELEASE);
            __atomic_store_n(&g_rf_engine_render_hook,ld_rf_on_engine_render_ui,__ATOMIC_RELEASE);
            __atomic_store_n(&g_rf_ui_kick_fn,ld_rf_ui_kick,__ATOMIC_RELEASE);
            ld_blog("icon SF return landing VSync pump installed=1");
        } else {
            ld_blog("icon SF return landing VSync pump skipped: draw_last hook failed");
        }
    }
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
