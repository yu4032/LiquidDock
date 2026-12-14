#ifndef LD_GLASS_FILTER_H
#define LD_GLASS_FILTER_H
#include <math.h>
#include <string.h>
#include <dlfcn.h>
#include "hyper_engine_resolver.h"
#include "native_glass_apply.h"
#include "native_glass_fingerprints.h"
static void *g_orig_glass_filter __attribute__((used));
static int g_native_glass_engine_ready;
static __thread int g_ld_active_glass_scope;

#define LD_GLASS_SCOPE_STACK_MAX 16u
static __thread int g_ld_scope_stack[LD_GLASS_SCOPE_STACK_MAX];
static __thread uint32_t g_ld_scope_depth;

static inline void ld_glass_scope_push(int scope) {
    if (g_ld_scope_depth < LD_GLASS_SCOPE_STACK_MAX) {
        g_ld_scope_stack[g_ld_scope_depth] = scope;
    }
    g_ld_scope_depth++;
}

static inline void ld_glass_scope_pop(void) {
    if (g_ld_scope_depth > 0u) g_ld_scope_depth--;
}

static inline int ld_glass_scope_top(void) {
    if (g_ld_scope_depth == 0u) return LD_GLASS_SCOPE_GLOBAL;
    uint32_t idx = g_ld_scope_depth - 1u;
    if (idx >= LD_GLASS_SCOPE_STACK_MAX) idx = LD_GLASS_SCOPE_STACK_MAX - 1u;
    return g_ld_scope_stack[idx];
}

/* Lock-free ring table propagating authoritative Dart-side glass scope from the
 * UI thread (ld_observe_native_glass) to the Flutter Raster thread (glass_filter_hook.h). */
#define LD_GLASS_FILTER_SCOPE_SLOTS 256u
static uint64_t g_ld_filter_scope_ptr[LD_GLASS_FILTER_SCOPE_SLOTS];
static uint32_t g_ld_filter_scope_val[LD_GLASS_FILTER_SCOPE_SLOTS];
static uint32_t g_ld_filter_scope_next;

static inline void ld_glass_filter_scope_put(uintptr_t filter, int scope)
{
    if (!filter || scope <= LD_GLASS_SCOPE_GLOBAL || scope >= LD_GLASS_SCOPE_COUNT) return;
    uint64_t key = (uint64_t)filter;
    for (uint32_t i = 0; i < LD_GLASS_FILTER_SCOPE_SLOTS; i++) {
        if (__atomic_load_n(&g_ld_filter_scope_ptr[i], __ATOMIC_RELAXED) == key) {
            __atomic_store_n(&g_ld_filter_scope_val[i], (uint32_t)scope, __ATOMIC_RELEASE);
            return;
        }
    }
    uint32_t slot = __atomic_fetch_add(&g_ld_filter_scope_next, 1u, __ATOMIC_RELAXED)
                    & (LD_GLASS_FILTER_SCOPE_SLOTS - 1u);
    __atomic_store_n(&g_ld_filter_scope_val[slot], (uint32_t)scope, __ATOMIC_RELAXED);
    __atomic_store_n(&g_ld_filter_scope_ptr[slot], key, __ATOMIC_RELEASE);
}

static inline int ld_glass_filter_scope_lookup(uintptr_t filter)
{
    if (!filter) return LD_GLASS_SCOPE_GLOBAL;
    uint64_t key = (uint64_t)filter;
    for (uint32_t i = 0; i < LD_GLASS_FILTER_SCOPE_SLOTS; i++) {
        if (__atomic_load_n(&g_ld_filter_scope_ptr[i], __ATOMIC_ACQUIRE) == key) {
            uint32_t v = __atomic_load_n(&g_ld_filter_scope_val[i], __ATOMIC_RELAXED);
            if (v > (uint32_t)LD_GLASS_SCOPE_GLOBAL && v < (uint32_t)LD_GLASS_SCOPE_COUNT) {
                return (int)v;
            }
        }
    }
    return LD_GLASS_SCOPE_GLOBAL;
}

static void ld_prepare_native_glass(void)
{
    struct ld_hyper_engine_info eng;
    g_native_glass_engine_ready = !g_home_options.hook_safety_enabled ||
        (ld_hyper_engine_locate(&eng) && eng.elf_base != 0);
    ld_blog("native glass engine ready=%d safety=%d; sparse overrides=%llx; stock shaders/capture",
        g_native_glass_engine_ready,g_home_options.hook_safety_enabled,(unsigned long long)g_home_options.native_glass.mask);
}
static int ld_native_glass_write(const uintptr_t *addresses,const float *values,size_t count)
{
    struct iovec local[LD_NATIVE_GLASS_COUNT],remote[LD_NATIVE_GLASS_COUNT];
    for(size_t i=0;i<count;i++){local[i]=(struct iovec){(void *)(values+i),4};remote[i]=(struct iovec){(void *)addresses[i],4};}
    return syscall(SYS_process_vm_writev,getpid(),local,count,remote,count,0)==(ssize_t)(count*4);
}
static struct ld_native_glass_options g_unified_widget_base;
static int g_unified_widget_base_state; /* 0=none, 1=fallback, 2=icon */
static uintptr_t g_early_widget_filters[16];
static unsigned g_early_widget_count;
static void ld_native_glass_capture(uintptr_t filter,struct ld_native_glass_options *out)
{
    unsigned char record[0x140];
    if(!ld_read_heap(filter,record,sizeof record)) return;
    struct ld_native_glass_options cap={0};
    for(unsigned i=0;i<LD_NATIVE_GLASS_COUNT;i++) {
        const struct ld_native_glass_field *f=ld_native_glass_fields+i;
        float val=0.0f;
        if(f->count) {
            uintptr_t vec[3];memcpy(vec,record+f->offset,sizeof vec);
            if(vec[0]<4096 || (vec[0]&3) || vec[1]<vec[0] || vec[2]<vec[1]
                    || vec[1]-vec[0]!=f->count*4 || vec[2]-vec[0]>4096) continue;
            if(!ld_read_heap(vec[0]+f->component*4,&val,4)) continue;
        } else {
            memcpy(&val,record+f->offset,4);
        }
        double d=(double)val;
        if(!isfinite(d)) continue;
        if(d<f->min) d=f->min;
        if(d>f->max) d=f->max;
        cap.values[i]=d;
        cap.mask|=(1ull<<i);
    }
    if(cap.mask) *out=cap;
}
__attribute__((used)) static void ld_observe_native_glass(struct ld_dart_context *c)
{
    int scope = g_ld_active_glass_scope;
    g_ld_active_glass_scope = LD_GLASS_SCOPE_GLOBAL;
    if (scope == LD_GLASS_SCOPE_GLOBAL) {
        int top = ld_glass_scope_top();
        if (top >= LD_GLASS_SCOPE_DOCK && top < LD_GLASS_SCOPE_COUNT) {
            scope = top;
        }
    }
    if(!g_hook_pin_ok || !(g_home_options.glass_enabled || g_home_options.soft_glass_enabled) || !g_native_glass_engine_ready) return;
    const struct ld_native_glass_options *opts = &g_home_options.native_glass;
    int strict=g_home_options.hook_safety_enabled;
    uintptr_t holder=0,filter=0,vt=0;
    if(!ld_read_heap(c->x[29]-0x70,&holder,8) || !ld_read_heap(holder+0x30,&filter,8) || !ld_read_heap(filter,&vt,8)) return;
    Dl_info info={0};
    if(!dladdr((void *)vt,&info) || !info.dli_fbase || vt<(uintptr_t)info.dli_fbase) return;
    if(strict && (!info.dli_fname || !strstr(info.dli_fname,"libhyper_os_flutter.so"))) return;
    ld_glass_filter_scope_put(filter, scope);
    static uintptr_t verified_base;
    uintptr_t base=(uintptr_t)info.dli_fbase;
    if(strict && __atomic_load_n(&verified_base,__ATOMIC_ACQUIRE)!=base) {
        struct ld_hyper_engine_info eng;
        uintptr_t hit=0;
        if(ld_hyper_engine_locate(&eng) && eng.elf_base==base) {
            uint32_t pat[8];
            memcpy(pat,ld_native_glass_engine_words,sizeof pat);
            hit=ld_he_resolve_unique(&eng,LD_NATIVE_GLASS_ENGINE_VADDR,pat,NULL,8);
        }
        if(!hit) return;
        __atomic_store_n(&verified_base,base,__ATOMIC_RELEASE);
    }
    if((scope==LD_GLASS_SCOPE_ICON || scope==LD_GLASS_SCOPE_GLOBAL || scope==LD_GLASS_SCOPE_LARGE_FOLDER)
            && g_unified_widget_base_state<2 && (scope==LD_GLASS_SCOPE_ICON || g_unified_widget_base_state==0)) {
        ld_native_glass_capture(filter,&g_unified_widget_base);
        if(g_unified_widget_base.mask) {
            g_unified_widget_base_state=(scope==LD_GLASS_SCOPE_ICON)?2:1;
            ld_blog("native glass unified widget base captured scope=%d mask=%llx",
                    scope,(unsigned long long)g_unified_widget_base.mask);
            for(unsigned i=0;i<g_early_widget_count;i++) {
                uintptr_t wf=g_early_widget_filters[i];
                if(wf) {
                    ld_native_glass_apply(wf,&g_unified_widget_base,ld_read_heap,ld_native_glass_write);
                    if(opts->mask) ld_native_glass_apply(wf,opts,ld_read_heap,ld_native_glass_write);
                }
            }
            if(g_unified_widget_base_state==2) g_early_widget_count=0;
        }
    }
    int prismal_active = __atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE);
    int base_applied=0;
    int result=0;
    if(!prismal_active && g_home_options.soft_glass_enabled) {
        if(scope==LD_GLASS_SCOPE_WIDGET) {
            if(g_unified_widget_base_state>0 && g_unified_widget_base.mask) {
                base_applied=ld_native_glass_apply(filter,&g_unified_widget_base,ld_read_heap,ld_native_glass_write);
            } else if(g_early_widget_count<16) {
                g_early_widget_filters[g_early_widget_count++]=filter;
            }
        }
        result=opts->mask?ld_native_glass_apply(filter,opts,ld_read_heap,ld_native_glass_write):0;
        if(scope>LD_GLASS_SCOPE_GLOBAL && scope<LD_GLASS_SCOPE_COUNT && g_home_options.scoped_glass[scope].mask) {
            result+=ld_native_glass_apply(filter,&g_home_options.scoped_glass[scope],ld_read_heap,ld_native_glass_write);
        }
    }
    if(prismal_active) {
        float blur_px=ld_prismal_current_blur_px();
        float br=blur_px>=0.5f?blur_px:0.01f;
        float bg=0.01f;
        uintptr_t br_addr=filter+ld_native_glass_fields[22].offset;
        uintptr_t bg_addr=filter+ld_native_glass_fields[23].offset;
        ld_native_glass_write(&br_addr,&br,1);
        ld_native_glass_write(&bg_addr,&bg,1);
    }
    static unsigned reported;
    if(__atomic_fetch_add(&reported,1u,__ATOMIC_RELAXED)<12)
        ld_blog("native glass configured scope=%d fields=%d unified_base=%d",scope,result,base_applied);
}
#ifndef LD_GLASS_FILTER_NO_BRIDGE
LD_DART_OBSERVER(repl_glass_filter,ld_observe_native_glass,g_orig_glass_filter)
#endif
#endif
