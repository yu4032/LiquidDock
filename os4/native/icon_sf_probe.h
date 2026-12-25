#ifndef LD_ICON_SF_PROBE_H
#define LD_ICON_SF_PROBE_H
/* Read-only, bounded inspection of the exact 1383 root PassBlurState.
 * The caller attests all layout-producing bodies, current root and epoch.
 * All reads use a failure-returning reader (never an unchecked dereference),
 * including the vtable slot; no native method or pointer is retained. */
#include <stdint.h>
#include <stdatomic.h>
#include <string.h>
#include <math.h>
#define LD_RF_PROBE_LOG_MAX 48u
enum ld_rf_probe_code {
    LD_RF_PROBE_OK,LD_RF_PROBE_CANVAS_READ,LD_RF_PROBE_CONTEXT_READ,
    LD_RF_PROBE_CONTEXT_TYPE,LD_RF_PROBE_STATE_READ,LD_RF_PROBE_NO_STATE,
    LD_RF_PROBE_NO_TEXTURE,LD_RF_PROBE_TEXTURE_TYPE,LD_RF_PROBE_TEXTURE_EXTENT,
    LD_RF_PROBE_UNSTABLE
};
struct ld_rf_probe_layout {
    uintptr_t context_vk,context_gles,texture_vk,texture_gles,getsize;
};
struct ld_rf_probe_sample {
    unsigned texture_present,texture_extent,width,height;
    unsigned pending,pending_extent,pending_a,pending_b;
};
typedef int (*ld_rf_probe_reader)(uintptr_t,void*,size_t);
static inline uintptr_t ld_rf_probe_address(uintptr_t p) {
#if UINTPTR_MAX > UINT32_MAX
    /* Android heap pointers may carry a top-byte tag. The process reader
     * uses untagged addresses; pointer values are never logged. */
    p&=UINT64_C(0x00ffffffffffffff);
#endif
    return p;
}
static inline int ld_rf_probe_plausible(uintptr_t p) {
    p=ld_rf_probe_address(p);
    return p>=4096 && !(p&7u) && p<UINTPTR_MAX-0x1000u;
}
static inline int ld_rf_probe_read(ld_rf_probe_reader read,uintptr_t p,
                                   unsigned off,void *out,size_t size) {
    if(!read||!out||!size||size>0x80u||!ld_rf_probe_plausible(p)||
       off>0x200u) return 0;
    uintptr_t a=ld_rf_probe_address(p);
    return a<=UINTPTR_MAX-off && a+off<=UINTPTR_MAX-size &&
           read(a+off,out,size);
}
static inline enum ld_rf_probe_code ld_rf_probe_inspect(
        uintptr_t canvas,const struct ld_rf_probe_layout *layout,
        ld_rf_probe_reader read,struct ld_rf_probe_sample *s) {
    if(!s)return LD_RF_PROBE_CANVAS_READ;
    memset(s,0,sizeof *s);
    uintptr_t c=0,ctx[2],vt=0,holder=0,state[2],state_again[2];
    if(!layout||!ld_rf_probe_read(read,canvas,0,&c,sizeof c))
        return LD_RF_PROBE_CANVAS_READ;
    if(!ld_rf_probe_read(read,c,0,ctx,sizeof ctx) ||
       !ld_rf_probe_plausible(ctx[1]) ||
       !ld_rf_probe_read(read,ctx[0],0,&vt,sizeof vt))
        return LD_RF_PROBE_CONTEXT_READ;
    if(vt!=layout->context_vk && vt!=layout->context_gles)
        return LD_RF_PROBE_CONTEXT_TYPE;
    if(!ld_rf_probe_read(read,ctx[0],8,&holder,sizeof holder))
        return LD_RF_PROBE_CONTEXT_READ;
    if(!holder) return LD_RF_PROBE_NO_STATE;
    if(!ld_rf_probe_read(read,holder,0x10,state,sizeof state))
        return LD_RF_PROBE_STATE_READ;
    if(!state[0]) return LD_RF_PROBE_NO_STATE;
    if(!ld_rf_probe_plausible(state[1])) return LD_RF_PROBE_STATE_READ;
    /* state+0 is current imported shared_ptr<Texture>; +0x28 is pending AHB
     * (never dereference it); +0x30,+0x34 are the raw pending dimension
     * pair passed to the importer. +0x60 is the importer, not pending. */
    unsigned char data[0x40],again[0x40];
    if(!ld_rf_probe_read(read,state[0],0,data,sizeof data))
        return LD_RF_PROBE_STATE_READ;
    uintptr_t tex[2],pending;
    uint32_t a,b;
    memcpy(tex,data,sizeof tex);
    memcpy(&pending,data+0x28,sizeof pending);
    memcpy(&a,data+0x30,sizeof a);memcpy(&b,data+0x34,sizeof b);
    s->texture_present=tex[0]!=0;
    s->pending=pending!=0;
    if(s->pending && a>0&&a<=65535&&b>0&&b<=65535) {
        s->pending_extent=1;s->pending_a=a;s->pending_b=b;
    }
    enum ld_rf_probe_code result=LD_RF_PROBE_NO_TEXTURE;
    if(s->texture_present) {
        uintptr_t tv=0,fn=0;
        int64_t dims[2];
        if(!ld_rf_probe_plausible(tex[1]) ||
           !ld_rf_probe_read(read,tex[0],0,&tv,sizeof tv) ||
           (tv!=layout->texture_vk && tv!=layout->texture_gles) ||
           !ld_rf_probe_read(read,tv,0x28,&fn,sizeof fn) || fn!=layout->getsize)
            result=LD_RF_PROBE_TEXTURE_TYPE;
        else if(!ld_rf_probe_read(read,tex[0],0x20,dims,sizeof dims) ||
                dims[0]<=0||dims[0]>65535||dims[1]<=0||dims[1]>65535)
            result=LD_RF_PROBE_TEXTURE_EXTENT;
        else {
            s->texture_extent=1;s->width=(unsigned)dims[0];s->height=(unsigned)dims[1];
            result=LD_RF_PROBE_OK;
        }
    }
    /* A concurrent publication can change pending/texture fields. Report it
     * as unstable rather than certifying old fields. No raw object is held
     * or used after the checked reader returns. */
    if(!ld_rf_probe_read(read,holder,0x10,state_again,sizeof state_again) ||
        memcmp(state,state_again,sizeof state) ||
       !ld_rf_probe_read(read,state[0],0,again,sizeof again) ||
       memcmp(data,again,0x10) || memcmp(data+0x28,again+0x28,0x14)) {
        memset(s,0,sizeof *s);return LD_RF_PROBE_UNSTABLE;
    }
    return result;
}
static inline int ld_rf_probe_gate(int enabled,int active,int valid,
        uintptr_t root_canvas,uintptr_t actual_canvas,uintptr_t caller,uintptr_t verified_caller,
        uint64_t root_screen,uint64_t current_screen,uint64_t epoch) {
    return enabled && active && valid && epoch && root_canvas && root_canvas==actual_canvas &&
        verified_caller && caller==verified_caller && root_screen==current_screen;
}
static inline unsigned ld_rf_probe_phase(float alpha) {
    return !isfinite(alpha)||alpha<=0?0u:(alpha<.999f?1u:2u);
}
/* Global atomic phase claims: each epoch reports at most once for each of
 * pre-fade, tail, full; stale epochs fail. Also cap the entire process. */
struct ld_rf_probe_budget { atomic_uint_fast64_t key;atomic_uint total; };
static inline int ld_rf_probe_available(struct ld_rf_probe_budget *b,uint64_t epoch,unsigned phase) {
    if(!epoch||epoch>(UINT64_MAX>>3)||phase>2||
       atomic_load_explicit(&b->total,memory_order_relaxed)>=LD_RF_PROBE_LOG_MAX)return 0;
    uint_fast64_t key=atomic_load_explicit(&b->key,memory_order_relaxed);
    return (key>>3)<epoch || ((key>>3)==epoch && !(key&(UINT64_C(1)<<phase)));
}
static inline int ld_rf_probe_claim(struct ld_rf_probe_budget *b,uint64_t epoch,unsigned phase) {
    if(!ld_rf_probe_available(b,epoch,phase))return 0;
    uint_fast64_t prev=atomic_load_explicit(&b->key,memory_order_relaxed);
    for(;;) {
        if((prev>>3)>epoch || ((prev>>3)==epoch && (prev&(UINT64_C(1)<<phase))))return 0;
        uint_fast64_t next=((uint_fast64_t)epoch<<3)|(UINT64_C(1)<<phase);
        if((prev>>3)==epoch)next|=prev&7u;
        if(atomic_compare_exchange_weak_explicit(&b->key,&prev,next,memory_order_relaxed,memory_order_relaxed))break;
    }
    unsigned n=atomic_load_explicit(&b->total,memory_order_relaxed);
    while(n<LD_RF_PROBE_LOG_MAX)
        if(atomic_compare_exchange_weak_explicit(&b->total,&n,n+1,memory_order_relaxed,memory_order_relaxed))return 1;
    return 0;
}
#endif
