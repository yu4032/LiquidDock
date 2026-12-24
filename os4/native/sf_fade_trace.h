#ifndef LD_SF_FADE_TRACE_H
#define LD_SF_FADE_TRACE_H
/* Observe only, never control Prismal. Time buckets are wall-monotonic groups
 * of actual render/bind invocations, not claims about display frame boundaries. */
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <string.h>
#include <time.h>

#define LD_RF_BUCKET_NS UINT64_C(20000000)
#define LD_RF_BASELINE_NS UINT64_C(1000000000)
#define LD_RF_SF_WINDOW_NS UINT64_C(2000000000)
#define LD_RF_CAPACITY 512u

struct ld_rf_sample {
    uint64_t first_ns,last_ns,inferred_ns,max_inferred_age_ns;
    int64_t arm_remaining_ns;
    unsigned inferred_changes, renders, small_renders, enabled_small_renders, icon_kind_renders;
    unsigned binds, small_binds, enabled_small_binds, icon_kind_binds;
    unsigned bind_scope_mismatches,bind_flag_mismatches;
    unsigned render_scopes, bind_scopes, small_render_scopes, small_bind_scopes;
    unsigned decisions,fade_below_one,armed_decisions,close_decisions,alpha_changed;
    unsigned max_consec,max_prev,max_new,scroll_seen,armed_seen,close_seen;
    unsigned scale_values,alpha_values,multiplier_values;
    float min_scale,max_scale,min_alpha_before,min_alpha_after,min_multiplier;
};

static inline unsigned ld_rf_scope_bit(int scope) {
    return scope>=0&&scope<32 ? 1u<<(unsigned)scope : 0;
}
static inline void ld_rf_render(struct ld_rf_sample *s,int small,int enabled,int scope,
                               int known_icon,float scale) {
    ++s->renders;
    s->render_scopes|=ld_rf_scope_bit(scope);
    if (known_icon) ++s->icon_kind_renders;
    if (!small) return;
    ++s->small_renders;
    s->small_render_scopes|=ld_rf_scope_bit(scope);
    if (enabled) ++s->enabled_small_renders;
    if (isfinite(scale)) {
        if (!s->scale_values++ || scale<s->min_scale) s->min_scale=scale;
        if (s->scale_values==1 || scale>s->max_scale) s->max_scale=scale;
    }
}
static inline void ld_rf_bind(struct ld_rf_sample *s,int small,int enabled,int scope,
                             float before,float after) {
    ++s->binds;
    s->bind_scopes|=ld_rf_scope_bit(scope);
    if (!small) return;
    ++s->small_binds;
    s->small_bind_scopes|=ld_rf_scope_bit(scope);
    if (enabled) ++s->enabled_small_binds;
    if (isfinite(before)&&isfinite(after)) {
        if (!s->alpha_values || before<s->min_alpha_before) s->min_alpha_before=before;
        if (!s->alpha_values++ || after<s->min_alpha_after) s->min_alpha_after=after;
        if (fabsf(after-before)>0.0005f) ++s->alpha_changed;
    }
}
static inline void ld_rf_decision(struct ld_rf_sample *s,float multiplier,int armed,int close) {
    ++s->decisions;
    if (armed) ++s->armed_decisions;
    if (close) ++s->close_decisions;
    if (isfinite(multiplier)) {
        if (multiplier<0.999f) ++s->fade_below_one;
        if (!s->multiplier_values++ || multiplier<s->min_multiplier) s->min_multiplier=multiplier;
    }
}
static inline bool ld_rf_should_sample(uint64_t now,uint64_t sf_ns,uint64_t prev,int interesting) {
    if (interesting) return true;
    if (sf_ns && now>=sf_ns && now-sf_ns<LD_RF_SF_WINDOW_NS) return true;
    return !prev || (now>=prev && now-prev>=LD_RF_BASELINE_NS);
}

struct ld_rf_record {
    struct ld_rf_sample value;
    unsigned ready;
};
static struct ld_rf_record g_rf_diag_records[LD_RF_CAPACITY];
static unsigned g_rf_diag_count;
static unsigned g_rf_diag_active;
static uint64_t g_rf_diag_last_sf;
static __thread struct ld_rf_sample g_rf_diag_bucket;
static __thread uint64_t g_rf_diag_last_sample;

static inline bool ld_rf_trace_active(void) {
    return __atomic_load_n(&g_rf_diag_active,__ATOMIC_RELAXED)!=0;
}
static inline void ld_rf_trace_sf_event(uint64_t now) {
    if (!ld_rf_trace_active()) return;
    uint64_t old=__atomic_load_n(&g_rf_diag_last_sf,__ATOMIC_RELAXED);
    while (now>old&&!__atomic_compare_exchange_n(&g_rf_diag_last_sf,&old,now,false,
                                                 __ATOMIC_RELAXED,__ATOMIC_RELAXED)) {}
}
static inline void ld_rf_trace_publish(const struct ld_rf_sample *s) {
    unsigned n=__atomic_load_n(&g_rf_diag_count,__ATOMIC_RELAXED);
    while (n<LD_RF_CAPACITY) {
        if (__atomic_compare_exchange_n(&g_rf_diag_count,&n,n+1u,false,
                                        __ATOMIC_RELAXED,__ATOMIC_RELAXED)) {
            g_rf_diag_records[n].value=*s;
            __atomic_store_n(&g_rf_diag_records[n].ready,1u,__ATOMIC_RELEASE);
            if (n+1u==LD_RF_CAPACITY) __atomic_store_n(&g_rf_diag_active,0u,__ATOMIC_RELAXED);
            return;
        }
    }
}
/* Called only for opt-in diagnostic. Bucket timing is independent of the
 * original detector's pass-pointer/frame clock, so stale frame state remains visible. */
static inline struct ld_rf_sample *ld_rf_trace_touch(int64_t inferred_ns,
        int64_t armed_until,int64_t close_start,int consec,int prev,int new_count,int scrolling) {
    struct timespec ts;
    if (!ld_rf_trace_active()||clock_gettime(CLOCK_MONOTONIC,&ts)!=0) return NULL;
    uint64_t now=(uint64_t)ts.tv_sec*UINT64_C(1000000000)+(uint64_t)ts.tv_nsec;
    if (!now) return NULL;
    struct ld_rf_sample *s=&g_rf_diag_bucket;
    if (s->first_ns && now-s->first_ns>=LD_RF_BUCKET_NS) {
        uint64_t sf=__atomic_load_n(&g_rf_diag_last_sf,__ATOMIC_RELAXED);
        int interesting=s->armed_seen||s->close_seen||s->fade_below_one||s->alpha_changed;
        if (ld_rf_should_sample(now,sf,g_rf_diag_last_sample,interesting)) {
            ld_rf_trace_publish(s);
            g_rf_diag_last_sample=now;
        }
        memset(s,0,sizeof *s);
    }
    if (!s->first_ns) s->first_ns=now;
    s->last_ns=now;
    if (inferred_ns>0) {
        uint64_t inf=(uint64_t)inferred_ns;
        if (inf!=s->inferred_ns) ++s->inferred_changes;
        s->inferred_ns=inf;
        if (now>=inf&&now-inf>s->max_inferred_age_ns) s->max_inferred_age_ns=now-inf;
        if (armed_until>=inferred_ns) {
            s->armed_seen=1;
            if (armed_until-inferred_ns>s->arm_remaining_ns)
                s->arm_remaining_ns=armed_until-inferred_ns;
        }
    }
    if (close_start>0) s->close_seen=1;
    if (consec>0&&(unsigned)consec>s->max_consec) s->max_consec=(unsigned)consec;
    if (prev>0&&(unsigned)prev>s->max_prev) s->max_prev=(unsigned)prev;
    if (new_count>0&&(unsigned)new_count>s->max_new) s->max_new=(unsigned)new_count;
    if (scrolling) s->scroll_seen=1;
    return s;
}
#endif
