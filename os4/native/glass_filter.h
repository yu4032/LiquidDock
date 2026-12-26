#ifndef LD_GLASS_FILTER_H
#define LD_GLASS_FILTER_H
#include <math.h>
#include "preview_owner_table.h"
#include <stdbool.h>
#include <pthread.h>
#include <stddef.h>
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
    /* Keep balancing overflowed frames, but never claim the identity of
     * an older recorded frame while the actual top was not recorded. */
    if (!g_ld_scope_depth || g_ld_scope_depth>LD_GLASS_SCOPE_STACK_MAX) return LD_GLASS_SCOPE_GLOBAL;
    return g_ld_scope_stack[g_ld_scope_depth-1u];
}

/* Each entry is one atomic value: raster cannot pair a replaced key with
 * another filter's scope. DlGlassImageFilter contains pointers (>=8-byte
 * alignment on arm64). Keep the full pointer, including any top-byte tag.
 * Serializing infrequent insertions also prevents duplicate keys. */
#define LD_GLASS_FILTER_SCOPE_SLOTS 256u
#define LD_FILTER_SCOPE_MASK ((uintptr_t)7u)
_Static_assert(LD_GLASS_SCOPE_COUNT <= 8, "scope must fit filter alignment");
static uintptr_t g_ld_filter_scope[LD_GLASS_FILTER_SCOPE_SLOTS];
static unsigned g_ld_filter_scope_next;
static unsigned g_ld_filter_scope_active;
static ptrdiff_t g_ld_glass_emplace_offset = 0x18;
static pthread_mutex_t g_ld_filter_scope_lock = PTHREAD_MUTEX_INITIALIZER;

static inline void ld_glass_filter_icon_clone_erase(uintptr_t ptr);

/* Bounded exact index over the existing global slot pool. Hash collisions
 * share a set of candidate slots, never capacity or a cached material. A
 * packed entry remains the sole authority (including the pointer's tag). */
enum { LD_SCOPE_BUCKETS = 64, LD_SCOPE_WORDS = LD_GLASS_FILTER_SCOPE_SLOTS / 64 };
_Static_assert(LD_SCOPE_WORDS * 64 == LD_GLASS_FILTER_SCOPE_SLOTS, "scope index width");
static uint64_t g_ld_scope_candidates[LD_SCOPE_BUCKETS][LD_SCOPE_WORDS];
static uint64_t g_ld_scope_occupied[LD_SCOPE_WORDS]; /* writers only, under lock */

static inline unsigned ld_filter_scope_bucket(uintptr_t filter)
{
    uintptr_t key = filter >> 3;
    return (unsigned)(key ^ (key >> 9) ^ (key >> 18)) & (LD_SCOPE_BUCKETS - 1u);
}

/* No key/result lifetime cached. A raster reader may cross a mutation but
 * cannot claim a scope without re-reading the matching live packed entry. */
static inline unsigned ld_filter_scope_find(uintptr_t filter, int *scope)
{
    const uint64_t *candidates = g_ld_scope_candidates[ld_filter_scope_bucket(filter)];
    for (unsigned w = 0; w < LD_SCOPE_WORDS; ++w) {
        uint64_t bits = __atomic_load_n(&candidates[w], __ATOMIC_ACQUIRE);
        while (bits) {
            unsigned slot = w * 64u + (unsigned)__builtin_ctzll(bits);
            uintptr_t entry = __atomic_load_n(&g_ld_filter_scope[slot], __ATOMIC_ACQUIRE);
            if ((entry & ~LD_FILTER_SCOPE_MASK) == filter) {
                if (scope) *scope = (int)(entry & LD_FILTER_SCOPE_MASK);
                return slot;
            }
            bits &= bits - 1u;
        }
    }
    return LD_GLASS_FILTER_SCOPE_SLOTS;
}

static inline unsigned ld_filter_scope_allocate_locked(void)
{
    for (unsigned w = 0; w < LD_SCOPE_WORDS; ++w) {
        uint64_t free_bits = ~g_ld_scope_occupied[w];
        if (free_bits) return w * 64u + (unsigned)__builtin_ctzll(free_bits);
    }
    return g_ld_filter_scope_next++ % LD_GLASS_FILTER_SCOPE_SLOTS;
}

/* Publish the new candidate before publishing the new entry, then retire
 * the old candidate. Writers serialize; readers never lock. No transient
 * hole on same-bucket replacement, no stale scope on address reuse. */
static inline void ld_filter_scope_store_locked(unsigned slot, uintptr_t next)
{
    unsigned w = slot / 64u;
    uint64_t bit = UINT64_C(1) << (slot % 64u);
    uintptr_t old = __atomic_load_n(&g_ld_filter_scope[slot], __ATOMIC_RELAXED);
    unsigned ob = ld_filter_scope_bucket(old), nb = ld_filter_scope_bucket(next);
    if (next && (!old || nb != ob)) {
        uint64_t bits = __atomic_load_n(&g_ld_scope_candidates[nb][w], __ATOMIC_RELAXED);
        __atomic_store_n(&g_ld_scope_candidates[nb][w], bits | bit, __ATOMIC_RELEASE);
    }
    __atomic_store_n(&g_ld_filter_scope[slot], next, __ATOMIC_RELEASE);
    if (old && (!next || ob != nb)) {
        uint64_t bits = __atomic_load_n(&g_ld_scope_candidates[ob][w], __ATOMIC_RELAXED);
        __atomic_store_n(&g_ld_scope_candidates[ob][w], bits & ~bit, __ATOMIC_RELEASE);
    }
    if (!old && next) {
        g_ld_scope_occupied[w] |= bit;
        __atomic_fetch_add(&g_ld_filter_scope_active, 1u, __ATOMIC_RELEASE);
    } else if (old && !next) {
        g_ld_scope_occupied[w] &= ~bit;
        __atomic_fetch_sub(&g_ld_filter_scope_active, 1u, __ATOMIC_RELEASE);
    }
}

static inline void ld_glass_filter_scope_put(uintptr_t filter, int scope)
{
    if (!filter || (filter & LD_FILTER_SCOPE_MASK) ||
        scope < LD_GLASS_SCOPE_GLOBAL || scope >= LD_GLASS_SCOPE_COUNT) return;
    if (scope != LD_GLASS_SCOPE_ICON) ld_glass_filter_icon_clone_erase(filter);
    pthread_mutex_lock(&g_ld_filter_scope_lock);
    unsigned slot = ld_filter_scope_find(filter, NULL);
    if (slot == LD_GLASS_FILTER_SCOPE_SLOTS && scope != LD_GLASS_SCOPE_GLOBAL)
        slot = ld_filter_scope_allocate_locked();
    if (slot < LD_GLASS_FILTER_SCOPE_SLOTS)
        ld_filter_scope_store_locked(slot, scope != LD_GLASS_SCOPE_GLOBAL ? filter | (uintptr_t)scope : 0u);
    pthread_mutex_unlock(&g_ld_filter_scope_lock);
}

static inline void ld_glass_filter_scope_erase(uintptr_t filter)
{
    if (!filter || (filter & LD_FILTER_SCOPE_MASK)) return;
    ld_glass_filter_icon_clone_erase(filter);
    ld_icon_bg_owner_erase(filter);
    ld_preview_owner_erase(filter);
#ifdef LD_PREVIEW_MOTION_NATIVE_H
    ld_preview_clone_erase(filter);
#endif
    if (__atomic_load_n(&g_ld_filter_scope_active, __ATOMIC_ACQUIRE) == 0u) return;
    unsigned slot = ld_filter_scope_find(filter, NULL);
    if (slot == LD_GLASS_FILTER_SCOPE_SLOTS) return;
    pthread_mutex_lock(&g_ld_filter_scope_lock);
    /* A writer may have moved this key while we waited for the lock. */
    uintptr_t entry = __atomic_load_n(&g_ld_filter_scope[slot], __ATOMIC_RELAXED);
    if ((entry & ~LD_FILTER_SCOPE_MASK) != filter) slot = ld_filter_scope_find(filter, NULL);
    if (slot < LD_GLASS_FILTER_SCOPE_SLOTS) ld_filter_scope_store_locked(slot, 0u);
    pthread_mutex_unlock(&g_ld_filter_scope_lock);
}

static inline int ld_glass_filter_scope_lookup(uintptr_t filter)
{
    static __thread unsigned recent = LD_GLASS_FILTER_SCOPE_SLOTS;
    if (!filter || (filter & LD_FILTER_SCOPE_MASK)) return LD_GLASS_SCOPE_GLOBAL;
    if (__atomic_load_n(&g_ld_filter_scope_active, __ATOMIC_ACQUIRE) == 0u) return LD_GLASS_SCOPE_GLOBAL;
    if (recent < LD_GLASS_FILTER_SCOPE_SLOTS) {
        uintptr_t entry = __atomic_load_n(&g_ld_filter_scope[recent], __ATOMIC_ACQUIRE);
        if ((entry & ~LD_FILTER_SCOPE_MASK) == filter) return (int)(entry & LD_FILTER_SCOPE_MASK);
    }
    int scope = LD_GLASS_SCOPE_GLOBAL;
    unsigned slot = ld_filter_scope_find(filter, &scope);
    if (slot < LD_GLASS_FILTER_SCOPE_SLOTS) recent = slot;
    return scope;
}

/* Verified shared() copies are tracked independently of original scopes.
 * Keep independent live keys even when their allocator hash collides; a
 * full bounded bucket fails closed without displacing another exemption.
 * Raster readers never lock and recheck the complete tagged pointer. */
#define LD_GLASS_ICON_CLONE_SLOTS 512u
#define LD_GLASS_ICON_CLONE_WAYS 8u
static uintptr_t g_ld_glass_icon_clone[LD_GLASS_ICON_CLONE_SLOTS][LD_GLASS_ICON_CLONE_WAYS];
static pthread_mutex_t g_ld_glass_icon_clone_lock=PTHREAD_MUTEX_INITIALIZER;

static inline unsigned ld_glass_icon_clone_slot(uintptr_t ptr)
{
    uintptr_t key = ptr >> 3;
    return (unsigned)((key ^ (key >> 9) ^ (key >> 18)) &
                      (LD_GLASS_ICON_CLONE_SLOTS-1u));
}

static inline bool ld_glass_filter_icon_clone_lookup(uintptr_t ptr)
{
    if (!ptr || (ptr & LD_FILTER_SCOPE_MASK)) return false;
    const uintptr_t *bucket=g_ld_glass_icon_clone[ld_glass_icon_clone_slot(ptr)];
    for(unsigned i=0;i<LD_GLASS_ICON_CLONE_WAYS;i++)
        if(__atomic_load_n(&bucket[i],__ATOMIC_ACQUIRE)==ptr)return true;
    return false;
}

/* Serialize check/insert/erase: a repeated live key cannot occupy two ways. */
static inline void ld_glass_filter_icon_clone_write_locked(uintptr_t ptr,bool present)
{
    uintptr_t *bucket=g_ld_glass_icon_clone[ld_glass_icon_clone_slot(ptr)];
    unsigned vacant=LD_GLASS_ICON_CLONE_WAYS;
    for(unsigned i=0;i<LD_GLASS_ICON_CLONE_WAYS;i++){
        uintptr_t v=__atomic_load_n(&bucket[i],__ATOMIC_RELAXED);
        if(v==ptr){
            if(!present)__atomic_store_n(&bucket[i],0u,__ATOMIC_RELEASE);
            return;
        }
        if(!v&&vacant==LD_GLASS_ICON_CLONE_WAYS)vacant=i;
    }
    if(present&&vacant<LD_GLASS_ICON_CLONE_WAYS)
        __atomic_store_n(&bucket[vacant],ptr,__ATOMIC_RELEASE);
}

static inline void ld_glass_filter_icon_clone_erase(uintptr_t ptr)
{
    if (!ptr || (ptr & LD_FILTER_SCOPE_MASK)) return;
    pthread_mutex_lock(&g_ld_glass_icon_clone_lock);
    ld_glass_filter_icon_clone_write_locked(ptr,false);
    pthread_mutex_unlock(&g_ld_glass_icon_clone_lock);
}

static inline bool ld_glass_filter_is_icon(uintptr_t ptr, int raw_scope)
{
    return raw_scope == LD_GLASS_SCOPE_ICON ||
        (raw_scope == LD_GLASS_SCOPE_GLOBAL && ld_glass_filter_icon_clone_lookup(ptr));
}

static inline void ld_glass_filter_scope_clone(uintptr_t source, uintptr_t copy)
{
    if (!copy || copy == source || (copy & LD_FILTER_SCOPE_MASK)) return;
    pthread_mutex_lock(&g_ld_glass_icon_clone_lock);
    bool present=ld_glass_filter_is_icon(source,ld_glass_filter_scope_lookup(source));
    ld_glass_filter_icon_clone_write_locked(copy,present);
    pthread_mutex_unlock(&g_ld_glass_icon_clone_lock);
}

static inline void ld_glass_learn_emplace_offset(const void *ptr, const void *ctrl)
{
    if (!ptr || !ctrl || (uintptr_t)ptr <= (uintptr_t)ctrl) return;
    ptrdiff_t diff = (ptrdiff_t)((uintptr_t)ptr - (uintptr_t)ctrl);
    if (diff >= 0x10 && diff <= 0x40 && (diff & 7) == 0) {
        __atomic_store_n(&g_ld_glass_emplace_offset, diff, __ATOMIC_RELEASE);
    }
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
struct ld_cpp_shared_ptr {
    void *ptr;
    void *ctrl;
};
static void *g_ld_glass_template_ptr;
static void *g_ld_glass_template_ctrl;
static void *g_orig_popup_blur_v2 __attribute__((used));
static int g_popup_blur_v2_off_d0;
static int g_popup_blur_v2_off_d1;
static int g_popup_blur_v2_off_holder;
static int g_popup_blur_v2_decoded;

static inline struct ld_cpp_shared_ptr ld_glass_clone_shared(void *src_glass)
{
    struct ld_cpp_shared_ptr out = {0, 0};
#if defined(__aarch64__)
    if (!src_glass) return out;
    uintptr_t vt = 0;
    if (!ld_read_heap((uintptr_t)src_glass, &vt, sizeof(vt)) || vt < 4096u) return out;
    uintptr_t shared_fn = 0;
    if (!ld_read_heap(vt + 0x10u, &shared_fn, sizeof(shared_fn)) || shared_fn < 4096u) return out;
    register void *x0_arg __asm__("x0") = src_glass;
    register void *x8_ret __asm__("x8") = &out;
    register uintptr_t x16_fn __asm__("x16") = shared_fn;
    __asm__ volatile(
        "blr x16\n"
        : "+r"(x0_arg), "+r"(x8_ret), "+r"(x16_fn)
        :
        : "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x9", "x10", "x11",
          "x12", "x13", "x14", "x15", "x17", "x30",
          "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
          "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23",
          "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31",
          "cc", "memory"
    );
#else
    (void)src_glass;
#endif
    return out;
}

static inline void ld_cpp_shared_ctrl_release(void *ctrl)
{
    if (!ctrl) return;
    long *shared_owners = (long *)((uint8_t *)ctrl + 0x08u);
    if (__atomic_fetch_add(shared_owners, -1L, __ATOMIC_ACQ_REL) == 0L) {
        void **vt = *(void ***)ctrl;
        typedef void (*vfn_t)(void *);
        ((vfn_t)vt[2])(ctrl);
        long *weak_owners = (long *)((uint8_t *)ctrl + 0x10u);
        if (__atomic_load_n(weak_owners, __ATOMIC_ACQUIRE) == 0L ||
            __atomic_fetch_add(weak_owners, -1L, __ATOMIC_ACQ_REL) == 0L) {
            ((vfn_t)vt[4])(ctrl);
        }
    }
}

static struct ld_native_glass_options g_unified_widget_base;
static int g_unified_widget_base_state; /* 0=none, 1=fallback, 2=icon */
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
    if (!__atomic_load_n(&g_ld_glass_template_ptr, __ATOMIC_ACQUIRE)) {
        struct ld_cpp_shared_ptr tmpl = ld_glass_clone_shared((void *)filter);
        if (tmpl.ptr && tmpl.ctrl) {
            ld_glass_learn_emplace_offset(tmpl.ptr, tmpl.ctrl);
            void *expected = NULL;
            if (__atomic_compare_exchange_n(&g_ld_glass_template_ptr, &expected, tmpl.ptr,
                    0, __ATOMIC_RELEASE, __ATOMIC_RELAXED)) {
                g_ld_glass_template_ctrl = tmpl.ctrl;
                ld_blog("popup glass: captured owned DlGlassImageFilter template=%p", tmpl.ptr);
            } else {
                ld_cpp_shared_ctrl_release(tmpl.ctrl);
            }
        }
    }
    static uintptr_t verified_base;
    uintptr_t base=(uintptr_t)info.dli_fbase;
    if(strict && __atomic_load_n(&verified_base,__ATOMIC_ACQUIRE)!=base) {
        struct ld_hyper_engine_info eng;
        uintptr_t hit=0;
        if(ld_hyper_engine_locate(&eng) && eng.elf_base==base) {
            uint32_t pat[8];
            memcpy(pat,ld_native_glass_engine_words,sizeof pat);
            hit=ld_he_resolve_sym_or_unique(&eng,"_ZN8impeller6Canvas17DrawHyperMaterialE",
                                            LD_NATIVE_GLASS_ENGINE_VADDR,pat,NULL,8);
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
        }
    }
    int prismal_active = __atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE);
    int base_applied=0;
    int result=0;
    if(!prismal_active && g_home_options.soft_glass_enabled) {
        if(scope==LD_GLASS_SCOPE_WIDGET) {
            /* If the base is not ready, keep this widget stock until a fresh
             * live callback. Never retain a borrowed filter to retrofit later. */
            if(g_unified_widget_base_state>0 && g_unified_widget_base.mask) {
                base_applied=ld_native_glass_apply(filter,&g_unified_widget_base,ld_read_heap,ld_native_glass_write);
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
/* If isLaptopMode was never observed (e.g. optional symbols unavailable),
 * keep the engine template's own sampling flag; popup material can still run. */
static inline void ld_popup_set_window_mode(uint8_t *pass_window_blur, int mode)
{
    if (mode == 0 || mode == 1) *pass_window_blur = (uint8_t)mode;
}
__attribute__((used)) static void ld_observe_popup_blur_v2(struct ld_dart_context *c)
{
    if (!__atomic_load_n(&g_os4_shortcut_popup_glass_enabled, __ATOMIC_ACQUIRE) ||
        !__atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE) ||
        !g_popup_blur_v2_decoded) return;
    void *tmpl = __atomic_load_n(&g_ld_glass_template_ptr, __ATOMIC_ACQUIRE);
    if (!tmpl) return;
    double sx = 0.0, sy = 0.0;
    if (!ld_read_heap((uintptr_t)((intptr_t)c->x[29] + g_popup_blur_v2_off_d0), &sx, sizeof(sx)) ||
        !ld_read_heap((uintptr_t)((intptr_t)c->x[29] + g_popup_blur_v2_off_d1), &sy, sizeof(sy))) {
        return;
    }
    if (!isfinite(sx) || sx != sy) return;
    double frac = sx - floor(sx);
    if (fabs(frac - 0.37109375) > 1e-6) return;
    uintptr_t holder = 0;
    if (!ld_read_heap((uintptr_t)((intptr_t)c->x[29] + g_popup_blur_v2_off_holder), &holder, sizeof(holder)) ||
        holder < 4096u) return;
    struct ld_cpp_shared_ptr next = ld_glass_clone_shared(tmpl);
    if (!next.ptr || !next.ctrl) return;
    ld_glass_learn_emplace_offset(next.ptr, next.ctrl);
    /* On Normal Desktop (same FlutterView as widgets/icons), disable passWindowBlur (+0x38=0)
     * so DrawHyperMaterial samples the live Flutter scene instead of only the wallpaper.
     * In Workstation mode, Dock Menu Window floats over other app windows (e.g. Gallery),
     * so keep passWindowBlur (+0x38=1) to sample behind-window SurfaceFlinger content. */
    int32_t live_rate = -1;
    memcpy((uint8_t *)next.ptr + 0x34u, &live_rate, sizeof(live_rate));
    ld_popup_set_window_mode((uint8_t *)next.ptr + 0x38u,
            __atomic_load_n(&g_ws_mode_hint_value, __ATOMIC_ACQUIRE));
    int32_t zero_gid = 0;
    memcpy((uint8_t *)next.ptr + 0x12cu, &zero_gid, sizeof(zero_gid));
    ld_glass_filter_scope_put((uintptr_t)next.ptr, LD_GLASS_SCOPE_POPUP);
    void *old_ctrl = NULL;
    memcpy(&old_ctrl, (void *)(holder + 0x38u), sizeof(old_ctrl));
    memcpy((void *)(holder + 0x30u), &next.ptr, sizeof(next.ptr));
    memcpy((void *)(holder + 0x38u), &next.ctrl, sizeof(next.ctrl));
    if (old_ctrl) ld_cpp_shared_ctrl_release(old_ctrl);
    static unsigned swapped;
    if (__atomic_fetch_add(&swapped, 1u, __ATOMIC_RELAXED) < 12u) {
        ld_blog("popup glass: swapped __initBlurV2 holder=%p -> DlGlassImageFilter=%p (sx=%.6f)",
                (void *)holder, next.ptr, sx);
    }
}
#ifndef LD_GLASS_FILTER_NO_BRIDGE
LD_DART_OBSERVER(repl_glass_filter,ld_observe_native_glass,g_orig_glass_filter)
LD_DART_OBSERVER(repl_os4_popup_blur_v2,ld_observe_popup_blur_v2,g_orig_popup_blur_v2)
#endif
#endif
