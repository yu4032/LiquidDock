#include "sf_fade_trace.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    struct ld_rf_sample s={0};
    ld_rf_render(&s,1,1,2,1,0.72f);
    ld_rf_render(&s,1,0,4,1,1.f);
    ld_rf_render(&s,0,1,3,0,1.f);
    assert(s.renders==3&&s.small_renders==2&&s.enabled_small_renders==1);
    assert(s.render_scopes==((1u<<2)|(1u<<4)|(1u<<3)));
    assert(s.min_scale==0.72f && s.max_scale==1.f);
    ld_rf_bind(&s,1,1,2,1.f,0.25f);
    ld_rf_bind(&s,1,0,4,1.f,1.f);
    assert(s.small_binds==2&&s.enabled_small_binds==1&&s.alpha_changed==1);
    assert(s.min_alpha_before==1.f&&s.min_alpha_after==0.25f);
    ld_rf_decision(&s,0.25f,1,0);
    ld_rf_decision(&s,1.f,0,1);
    assert(s.decisions==2&&s.fade_below_one==1&&s.min_multiplier==0.25f);
    assert(s.armed_decisions==1&&s.close_decisions==1);
    assert(!ld_rf_should_sample(1000000000ULL,0,900000000ULL,0));
    assert(ld_rf_should_sample(1900000000ULL,0,900000000ULL,0));
    assert(ld_rf_should_sample(1100000000ULL,1050000000ULL,900000000ULL,0));
    assert(ld_rf_should_sample(1100000000ULL,0,900000000ULL,1));
    for (unsigned i=0;i<LD_RF_CAPACITY+10;++i) ld_rf_trace_publish(&s);
    assert(__atomic_load_n(&g_rf_diag_count,__ATOMIC_RELAXED)==LD_RF_CAPACITY);
    for (unsigned i=0;i<LD_RF_CAPACITY;++i) assert(__atomic_load_n(&g_rf_diag_records[i].ready,__ATOMIC_ACQUIRE));
    puts("PASS: return fade diagnostic aggregates gates, scopes, scale, multiplier and alpha");
}
