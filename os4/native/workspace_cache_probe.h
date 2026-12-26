#ifndef LD_WORKSPACE_CACHE_PROBE_H
#define LD_WORKSPACE_CACHE_PROBE_H
/* Read-only diagnostics for exact ordinary workspace raster scenes. No native
 * pointer, cache key, or texture is retained. One bounded POD batch per
 * phase; no per-draw clocks or logs. Caller admits exact scene, owner, and
 * engine before publishing observations. This is not a sampling override. */
#include <stdint.h>
#include <string.h>
#include <math.h>
struct ld_ws_cache_counts {
    uint64_t frames, draws, handled_no_acquire, acquire, acquire_ok, pre_try, pre_try_hit,
        pre_try_pair, pre_query, pre_query_hit, acquire_query, acquire_query_hit,
        compose, reflect, scale_native, scale_full, scale_other;
};
struct ld_ws_cache_scope { struct ld_ws_cache_counts count; uintptr_t filter; int eligible; };
static int g_ws_cache_probe_ready __attribute__((unused));
static __thread struct ld_ws_cache_scope *g_ws_cache_scope __attribute__((unused));
static __thread struct ld_ws_cache_counts g_ws_cache_frame;
static __thread struct ld_ws_cache_counts g_ws_cache_batches[2];
static __thread unsigned g_ws_cache_depth;
static __thread int g_ws_cache_phase;
static __thread int g_ws_cache_last_phase=-1;
static inline void ld_ws_cache_add(struct ld_ws_cache_counts *a,const struct ld_ws_cache_counts *b){
#define LD_WS_CACHE_ADD(name) a->name+=b->name;
    LD_WS_CACHE_ADD(frames) LD_WS_CACHE_ADD(draws) LD_WS_CACHE_ADD(handled_no_acquire)
    LD_WS_CACHE_ADD(acquire) LD_WS_CACHE_ADD(acquire_ok) LD_WS_CACHE_ADD(pre_try)
    LD_WS_CACHE_ADD(pre_try_hit) LD_WS_CACHE_ADD(pre_try_pair) LD_WS_CACHE_ADD(pre_query)
    LD_WS_CACHE_ADD(pre_query_hit) LD_WS_CACHE_ADD(acquire_query) LD_WS_CACHE_ADD(acquire_query_hit)
    LD_WS_CACHE_ADD(compose) LD_WS_CACHE_ADD(reflect) LD_WS_CACHE_ADD(scale_native)
    LD_WS_CACHE_ADD(scale_full) LD_WS_CACHE_ADD(scale_other)
#undef LD_WS_CACHE_ADD
}
/* Pass -1 for unknown phase or disabled diagnostics. Nested root observations
 * are excluded without losing the outer scope; no global latest-phase latch. */
static inline void ld_ws_cache_probe_frame_begin(int moving){
    if(g_ws_cache_depth++==0){
        memset(&g_ws_cache_frame,0,sizeof g_ws_cache_frame);
        g_ws_cache_phase=(moving==0||moving==1)?moving:-1;
#ifndef LD_WORKSPACE_CACHE_PROBE_HOST_TEST
        if(!__atomic_load_n(&g_ws_cache_probe_ready,__ATOMIC_ACQUIRE)||
           !__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED))g_ws_cache_phase=-1;
#endif
        g_ws_cache_scope=NULL;
    }
}
static inline int ld_ws_cache_probe_frame_active(void){return g_ws_cache_depth==1u&&g_ws_cache_phase>=0;}
/* Instrument exact phase and root once. This function returns one complete
 * batch every 60 observed roots of the same phase (independent of wall time).
 * No partial/unknown nested frame can become evidence for a motion cap. */
static inline int ld_ws_cache_probe_frame_finish(struct ld_ws_cache_counts *out,int *phase){
    if(!g_ws_cache_depth||--g_ws_cache_depth!=0)return 0;
    g_ws_cache_scope=NULL;
    if(g_ws_cache_phase<0){g_ws_cache_last_phase=-1;return 0;}
    int p=g_ws_cache_phase,previous=g_ws_cache_last_phase;g_ws_cache_phase=-1;
    g_ws_cache_last_phase=p;
    g_ws_cache_frame.frames=1;
    /* Flush the previous phase immediately at a verified transition; this
     * makes a single terminal settled frame report at the next transition.
     * Unknown scenes break adjacency, so cannot manufacture a transition. */
    ld_ws_cache_add(&g_ws_cache_batches[p],&g_ws_cache_frame);
    if(!out||!phase)return 0;
    int emit=-1;
    if(previous>=0&&previous!=p&&g_ws_cache_batches[previous].frames)emit=previous;
    else if(g_ws_cache_batches[p].frames>=60)emit=p;
    else if(previous==1&&p==0)emit=p; /* first terminal frame, even if no old batch remains */
    if(emit<0)return 0;
    *out=g_ws_cache_batches[emit];*phase=emit;
    memset(&g_ws_cache_batches[emit],0,sizeof g_ws_cache_batches[emit]);return 1;
}
#ifndef LD_WORKSPACE_CACHE_PROBE_HOST_TEST
static inline void ld_ws_cache_probe_log(struct ld_ws_cache_counts c,int phase){
    ld_blog("workspace cache observation phase=%s frames=%llu draws=%llu handled_no_acquire=%llu acquire=%llu acquire_ok=%llu pre_try=%llu pre_try_hit=%llu pre_try_pair=%llu pre_query=%llu pre_query_hit=%llu acquire_query=%llu acquire_query_hit=%llu compose=%llu reflect=%llu scale_native=%llu scale_full=%llu scale_other=%llu",
        phase?"moving":"settled",(unsigned long long)c.frames,(unsigned long long)c.draws,
        (unsigned long long)c.handled_no_acquire,(unsigned long long)c.acquire,(unsigned long long)c.acquire_ok,
        (unsigned long long)c.pre_try,(unsigned long long)c.pre_try_hit,(unsigned long long)c.pre_try_pair,
        (unsigned long long)c.pre_query,(unsigned long long)c.pre_query_hit,(unsigned long long)c.acquire_query,
        (unsigned long long)c.acquire_query_hit,(unsigned long long)c.compose,(unsigned long long)c.reflect,
        (unsigned long long)c.scale_native,(unsigned long long)c.scale_full,(unsigned long long)c.scale_other);
}
static inline void ld_ws_cache_probe_frame_end(void){
    struct ld_ws_cache_counts c;int phase;
    if(ld_ws_cache_probe_frame_finish(&c,&phase)){
        ld_ws_cache_probe_log(c,phase);
        /* A short moving batch and first settled terminal may both be
         * available at the transition. Do not wait 60 idle roots. */
        if(phase==1&&g_ws_cache_last_phase==0&&g_ws_cache_batches[0].frames){
            c=g_ws_cache_batches[0];memset(&g_ws_cache_batches[0],0,sizeof g_ws_cache_batches[0]);
            ld_ws_cache_probe_log(c,0);
        }
    }
}
#endif
static inline struct ld_ws_cache_scope *ld_ws_cache_probe_draw_begin(struct ld_ws_cache_scope *s,int outermost){
    struct ld_ws_cache_scope *old=g_ws_cache_scope;
    g_ws_cache_scope=ld_ws_cache_probe_frame_active()&&!old&&outermost?s:NULL;
    if(old)old->eligible=-1; /* nested draw can invalidate exact identity */
    return old;
}
static inline void ld_ws_cache_probe_draw_end(struct ld_ws_cache_scope *s,struct ld_ws_cache_scope *old,int handled){
    if(ld_ws_cache_probe_frame_active()&&g_ws_cache_scope==s&&s->eligible==1){
        s->count.draws=1;
        s->count.handled_no_acquire=handled&&!s->count.acquire;
        ld_ws_cache_add(&g_ws_cache_frame,&s->count);
    }
    g_ws_cache_scope=old;
}
static inline void ld_ws_cache_probe_mark(uintptr_t filter,int eligible){
    struct ld_ws_cache_scope *s=g_ws_cache_scope;
    if(!s||!ld_ws_cache_probe_frame_active())return;
    if(!eligible||!filter||(s->filter&&s->filter!=filter))s->eligible=-1;
    else if(!s->eligible){s->filter=filter;s->eligible=1;}
}
static inline struct ld_ws_cache_counts *ld_ws_cache_probe_counts(void){
    return ld_ws_cache_probe_frame_active()&&g_ws_cache_scope?&g_ws_cache_scope->count:NULL;
}
static inline void ld_ws_cache_probe_try(uintptr_t offset,int hit,int pair){
    struct ld_ws_cache_counts *s=ld_ws_cache_probe_counts();
    if(s&&(offset==0xc3e82cu||offset==0xc3e9dcu)){
        ++s->pre_try;s->pre_try_hit+=!!hit;s->pre_try_pair+=!!pair;
    }
}
static inline void ld_ws_cache_probe_query(uintptr_t offset,int hit){
    struct ld_ws_cache_counts *s=ld_ws_cache_probe_counts();if(!s)return;
    if(offset==0xc3eea4u){++s->pre_query;s->pre_query_hit+=!!hit;}
    else if(offset==0xc45c04u){++s->acquire_query;s->acquire_query_hit+=!!hit;}
}
static inline void ld_ws_cache_probe_acquire(int done,int ok){
    struct ld_ws_cache_counts *s=ld_ws_cache_probe_counts();if(!s)return;
    if(done)s->acquire_ok+=!!ok;else ++s->acquire;
}
static inline void ld_ws_cache_probe_compose(float scale){
    struct ld_ws_cache_counts *s=ld_ws_cache_probe_counts();if(!s)return;
    ++s->compose;if(scale==.25f)++s->scale_native;else if(scale==1.f)++s->scale_full;else ++s->scale_other;
}
static inline void ld_ws_cache_probe_reflect(void){struct ld_ws_cache_counts *s=ld_ws_cache_probe_counts();if(s)++s->reflect;}
#endif
