/* Host checks of the UI filter callbacks. Fixtures stay live throughout the
 * test: a widget address is not a lease to access it from a later callback. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <unistd.h>
#include "grid_conf.h"
static struct ld_grid_conf g_home_options;
static int g_hook_pin_ok = 1, g_prismal_glass_active, g_os4_shortcut_popup_glass_enabled;
static void ld_blog(const char *fmt, ...) { (void)fmt; }
static float ld_prismal_current_blur_px(void) { return 0.f; }
struct ld_dart_context { uintptr_t x[31]; };
static uintptr_t previous_filter;
static int old_filter_reads, popup_reads;
static int ld_read_heap(uintptr_t addr, void *dest, size_t n) {
    if (addr == previous_filter) ++old_filter_reads;
    if (g_os4_shortcut_popup_glass_enabled) ++popup_reads;
    if (addr < 4096u) return 0;
    memcpy(dest, (const void *)addr, n);
    return 1;
}
#define LD_GLASS_FILTER_NO_BRIDGE
#include "glass_filter.h"
#include "glass_superellipse.h"
#include <stdbool.h>
static inline float ld_prismal_current_blur_px_for_scope(int s) { (void)s; return 0; }
static inline int ld_prismal_scope_for_kind(enum ld_glass_kind k) { (void)k; return LD_GLASS_SCOPE_GLOBAL; }
typedef struct { uintptr_t elf_base; } ld_lib_info;
static int ld_resolve_so(const char *name, ld_lib_info *lib) { (void)name; (void)lib; return 0; }
static uintptr_t ld_find_aot_pattern(ld_lib_info *lib, uintptr_t addr, const uint32_t *p, size_t n) {
    (void)lib; (void)addr; (void)p; (void)n; return 0;
}
#include "glass_filter_hook.h"

static void observe(uint8_t *record, int scope) {
    uintptr_t vtable = (uintptr_t)&g_home_options;
    _Alignas(8) uint8_t holder[0x40] = {0};
    memcpy(record, &vtable, sizeof vtable);
    memcpy(holder + 0x30, &record, sizeof record);
    uintptr_t holder_addr = (uintptr_t)holder;
    struct ld_dart_context ctx = {0};
    ctx.x[29] = (uintptr_t)&holder_addr + 0x70u;
    g_ld_active_glass_scope = scope;
    ld_observe_native_glass(&ctx);
}
static void test_widget(void) {
    _Alignas(8) uint8_t widget[0x140] = {0}, icon[0x140] = {0};
    g_native_glass_engine_ready = g_home_options.soft_glass_enabled = 1;
    g_ld_glass_template_ptr = &g_home_options; /* no engine cloning in host tests */
    observe(widget, LD_GLASS_SCOPE_WIDGET);
    previous_filter = (uintptr_t)widget;
    observe(icon, LD_GLASS_SCOPE_ICON);
    assert(g_unified_widget_base.mask && old_filter_reads == 0);
    /* A subsequent live visit to the widget may use the new base. */
    observe(widget, LD_GLASS_SCOPE_WIDGET);
    assert(old_filter_reads > 0);
    // Model destruction of these stack-owned fixtures before their addresses
    // can be reused by a later test.
    ld_glass_filter_scope_erase((uintptr_t)widget);
    ld_glass_filter_scope_erase((uintptr_t)icon);
    previous_filter = 0;
}
static void test_scope(void) {
    /* Unrecorded deeper frames must never inherit the last saved scope.
     * Unwinding restores the exact previous frame, not a guessed identity. */
    for(unsigned i=0;i<LD_GLASS_SCOPE_STACK_MAX;i++)ld_glass_scope_push(LD_GLASS_SCOPE_ICON);
    assert(ld_glass_scope_top()==LD_GLASS_SCOPE_ICON);
    ld_glass_scope_push(LD_GLASS_SCOPE_POPUP);
    assert(ld_glass_scope_top()==LD_GLASS_SCOPE_GLOBAL);
    ld_glass_scope_push(LD_GLASS_SCOPE_WIDGET);
    assert(ld_glass_scope_top()==LD_GLASS_SCOPE_GLOBAL);
    ld_glass_scope_pop();assert(ld_glass_scope_top()==LD_GLASS_SCOPE_GLOBAL);
    ld_glass_scope_pop();assert(ld_glass_scope_top()==LD_GLASS_SCOPE_ICON);
    for(unsigned i=0;i<LD_GLASS_SCOPE_STACK_MAX;i++)ld_glass_scope_pop();
    assert(ld_glass_scope_top()==LD_GLASS_SCOPE_GLOBAL);

    unsigned base_active = __atomic_load_n(&g_ld_filter_scope_active, __ATOMIC_ACQUIRE);
    _Alignas(8) uint8_t filter[8];
    uintptr_t key = (uintptr_t)filter;
    ld_glass_filter_scope_put(key, LD_GLASS_SCOPE_POPUP);
    assert(ld_glass_filter_scope_lookup(key) == LD_GLASS_SCOPE_POPUP);
    assert(__atomic_load_n(&g_ld_filter_scope_active, __ATOMIC_ACQUIRE) == base_active + 1u);
    ld_glass_filter_scope_put(key, LD_GLASS_SCOPE_GLOBAL);
    assert(ld_glass_filter_scope_lookup(key) == LD_GLASS_SCOPE_GLOBAL);
    assert(__atomic_load_n(&g_ld_filter_scope_active, __ATOMIC_ACQUIRE) == base_active);
    ld_glass_filter_scope_put(key, LD_GLASS_SCOPE_WIDGET);
    assert(ld_glass_filter_scope_lookup(key) == LD_GLASS_SCOPE_WIDGET);
    ld_glass_filter_scope_erase(key);
    assert(ld_glass_filter_scope_lookup(key) == LD_GLASS_SCOPE_GLOBAL);
    assert(__atomic_load_n(&g_ld_filter_scope_active, __ATOMIC_ACQUIRE) == base_active);

    /* Repeated put+erase cycles must reuse freed slots without evicting live entries. */
    _Alignas(8) uint8_t live_filter[8];
    _Alignas(8) uint8_t temp_filter[64 * 8]; /* one distinct address per simulated slot */
    uintptr_t live_key = (uintptr_t)live_filter;
    uintptr_t temp_key = (uintptr_t)temp_filter;
    ld_glass_filter_scope_put(live_key, LD_GLASS_SCOPE_DOCK);
    for (int i = 0; i < 300; ++i) {
        ld_glass_filter_scope_put(temp_key + (uintptr_t)(i % 64) * 8u, LD_GLASS_SCOPE_POPUP);
        ld_glass_filter_scope_erase(temp_key + (uintptr_t)(i % 64) * 8u);
    }
    assert(ld_glass_filter_scope_lookup(live_key) == LD_GLASS_SCOPE_DOCK);
    ld_glass_filter_scope_erase(live_key);
    assert(__atomic_load_n(&g_ld_filter_scope_active, __ATOMIC_ACQUIRE) == base_active);
}
/* Exercise recent-hit revalidation across actual table mutations, not
 * just an unchanged pointer: no cached scope survives erasure or reuse. */
static void *replace_scope_from_other_thread(void *key) {
    ld_glass_filter_scope_put(*(const uintptr_t *)key, LD_GLASS_SCOPE_WIDGET);
    return NULL;
}
static void test_recent_scope_lifetime(void) {
    uintptr_t a = (uintptr_t)UINT64_C(0xab00000000010000);
    const uintptr_t b = (uintptr_t)UINT64_C(0xcd00000000010000);
    assert(__atomic_load_n(&g_ld_filter_scope_active, __ATOMIC_ACQUIRE) == 0u);
    ld_glass_filter_scope_put(a, LD_GLASS_SCOPE_POPUP);
    assert(ld_glass_filter_scope_lookup(a) == LD_GLASS_SCOPE_POPUP);
    assert(ld_glass_filter_scope_lookup(a) == LD_GLASS_SCOPE_POPUP);
    pthread_t writer;
    assert(pthread_create(&writer, NULL, replace_scope_from_other_thread, &a) == 0);
    assert(pthread_join(writer, NULL) == 0);
    assert(ld_glass_filter_scope_lookup(a) == LD_GLASS_SCOPE_WIDGET);
    ld_glass_filter_scope_erase(a);
    ld_glass_filter_scope_put(b, LD_GLASS_SCOPE_DOCK);
    /* Same low address; distinct top-byte tag. */
    assert(ld_glass_filter_scope_lookup(a) == LD_GLASS_SCOPE_GLOBAL);
    assert(ld_glass_filter_scope_lookup(b) == LD_GLASS_SCOPE_DOCK);
    ld_glass_filter_scope_put(b, LD_GLASS_SCOPE_GLOBAL);
    assert(ld_glass_filter_scope_lookup(b) == LD_GLASS_SCOPE_GLOBAL);

    const uintptr_t base = 0x10000u;
    for (unsigned i = 0; i < LD_GLASS_FILTER_SCOPE_SLOTS; ++i)
        ld_glass_filter_scope_put(base + i * 8u, LD_GLASS_SCOPE_ICON);
    assert(__atomic_load_n(&g_ld_filter_scope_active, __ATOMIC_ACQUIRE) == LD_GLASS_FILTER_SCOPE_SLOTS);
    unsigned victim_slot = g_ld_filter_scope_next % LD_GLASS_FILTER_SCOPE_SLOTS;
    uintptr_t victim = __atomic_load_n(&g_ld_filter_scope[victim_slot], __ATOMIC_ACQUIRE)
                     & ~LD_FILTER_SCOPE_MASK;
    assert(ld_glass_filter_scope_lookup(victim) == LD_GLASS_SCOPE_ICON);
    const uintptr_t replacement = 0x20000u;
    ld_glass_filter_scope_put(replacement, LD_GLASS_SCOPE_POPUP);
    assert(ld_glass_filter_scope_lookup(victim) == LD_GLASS_SCOPE_GLOBAL);
    assert(ld_glass_filter_scope_lookup(replacement) == LD_GLASS_SCOPE_POPUP);
    /* A formerly evicted pointer may now live at a different slot. */
    ld_glass_filter_scope_put(victim, LD_GLASS_SCOPE_WIDGET);
    assert(ld_glass_filter_scope_lookup(victim) == LD_GLASS_SCOPE_WIDGET);
    assert(ld_glass_filter_scope_lookup(replacement) == LD_GLASS_SCOPE_POPUP);
    for (unsigned i = 0; i < LD_GLASS_FILTER_SCOPE_SLOTS; ++i)
        ld_glass_filter_scope_erase(base + i * 8u);
    ld_glass_filter_scope_erase(replacement);
    assert(__atomic_load_n(&g_ld_filter_scope_active, __ATOMIC_ACQUIRE) == 0u);
    assert(ld_glass_filter_scope_lookup(victim) == LD_GLASS_SCOPE_GLOBAL);
}
static double scope_elapsed_ms(const struct timespec *a, const struct timespec *b) {
    return (b->tv_sec - a->tv_sec) * 1000.0 + (b->tv_nsec - a->tv_nsec) * 1e-6;
}
/* Optional host microbenchmark, not a timing assertion in CI. It measures a
 * hot repeated late-table hit like unwrap/acquire on the same filter. */
static void bench_scope(void) {
    const uintptr_t base = 0x40000u;
    for (unsigned i = 0; i < LD_GLASS_FILTER_SCOPE_SLOTS; ++i)
        ld_glass_filter_scope_put(base + i * 8u, LD_GLASS_SCOPE_ICON);
    const uintptr_t last = base + (LD_GLASS_FILTER_SCOPE_SLOTS - 1u) * 8u;
    const unsigned iterations = 3000000u;
    struct timespec start, end;
    unsigned sum = 0;
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (unsigned i = 0; i < iterations; ++i)
        sum += (unsigned)ld_glass_filter_scope_lookup(last);
    clock_gettime(CLOCK_MONOTONIC, &end);
    assert(sum == iterations * LD_GLASS_SCOPE_ICON);
    printf("scope repeated late hit: %.2f ms / %u lookups\n",
           scope_elapsed_ms(&start, &end), iterations);

    sum = 0;
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (unsigned i = 0; i < iterations / 2u; ++i) {
        uintptr_t key = base + (i % LD_GLASS_FILTER_SCOPE_SLOTS) * 8u;
        sum += (unsigned)ld_glass_filter_scope_lookup(key);
        sum += (unsigned)ld_glass_filter_scope_lookup(key);
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    assert(sum == iterations * LD_GLASS_SCOPE_ICON);
    printf("scope paired cyclic hits: %.2f ms / %u lookups\n",
           scope_elapsed_ms(&start, &end), iterations);
}
static int noop_destroy_calls;
static void noop_destroy(void *p) { (void)p; ++noop_destroy_calls; }
static _Alignas(8) struct { uint8_t ctrl[0x18]; uintptr_t filter[0x140 / sizeof(uintptr_t)]; } render_emplace;
#define render_filter (render_emplace.filter)
static void *test_popup_draw(void *self, void *a, void *b, void *c, void *d, void *e,
                             void *f, void *g, float h) {
    (void)self; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h;
    uintptr_t key = (uintptr_t)render_filter;
    ld_glass_filter_scope_put(key, LD_GLASS_SCOPE_POPUP);
    ld_glass_apply_obj(render_filter, 0);
    assert(g_ld_gse_tls_kind == LD_GLASS_KIND_POPUP);
    ld_glass_filter_scope_put(key, LD_GLASS_SCOPE_GLOBAL);
    ld_glass_apply_obj(render_filter, 0);
    assert(g_ld_gse_tls_kind == LD_GLASS_KIND_NONE);

    /* Freed emplace control block must erase embedded DlGlassImageFilter before reuse. */
    ld_glass_filter_scope_put(key, LD_GLASS_SCOPE_POPUP);
    g_orig_glass_emplace_destroy = noop_destroy;
    ld_glass_emplace_destroy_hook(render_emplace.ctrl);
    assert(noop_destroy_calls == 1);
    ld_glass_apply_obj(render_filter, 0);
    assert(g_ld_gse_tls_kind == LD_GLASS_KIND_NONE);
    return NULL;
}
static void test_draw_scope(void) {
    render_filter[0] = g_glass_vt_expect = (uintptr_t)&g_home_options;
    g_ld_gse_orig_dhm = test_popup_draw;
    ld_gse_draw_hyper_material(NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 0);
    ld_glass_filter_scope_put((uintptr_t)render_filter, LD_GLASS_SCOPE_POPUP);
    ld_glass_apply_obj(render_filter, 1);
    assert(g_ld_gse_tls_kind == LD_GLASS_KIND_NONE); /* no owner to pop an override */
}
static void test_popup(void) {
    struct { double sigma; uintptr_t holder; } frame = {3.37109375, 0};
    struct ld_dart_context ctx = {0};
    ctx.x[29] = (uintptr_t)&frame;
    g_popup_blur_v2_off_holder = (int)sizeof(double);
    g_prismal_glass_active = g_os4_shortcut_popup_glass_enabled = g_popup_blur_v2_decoded = 1;
    g_ld_glass_template_ptr = &g_home_options;
    ld_observe_popup_blur_v2(&ctx);
    assert(popup_reads > 0); /* missing workstation symbols must not disable popup creation */
    for (uint8_t stock = 0; stock <= 1; ++stock) {
        uint8_t flag = stock;
        ld_popup_set_window_mode(&flag, -1);
        assert(flag == stock);
        ld_popup_set_window_mode(&flag, 1);
        assert(flag == 1);
        ld_popup_set_window_mode(&flag, 0);
        assert(flag == 0);
    }
    for (int mode = 0; mode <= 1; ++mode) {
        g_ws_mode_hint_value = mode;
        popup_reads = 0;
        ld_observe_popup_blur_v2(&ctx);
        assert(popup_reads > 0);
    }
}

static _Alignas(8) uint8_t trace_folder_filter[0x140];
static _Alignas(8) uint8_t trace_popup_filter[0x140];
static int nested_depth;
static bool test_capture_acquire(void *canvas, void *filter, void *a2, void *a3,
                                 void *a4, void *a5, int w6, float s0) {
    (void)canvas; (void)a2; (void)a3; (void)a4; (void)a5; (void)w6; (void)s0;
    if (filter == trace_popup_filter) {
        assert(g_tls_in_glass_acquire == LD_GLASS_ACQUIRE_LIVE_POPUP);
        ++nested_depth;
        assert(ld_acquire_blur_hook(NULL, trace_folder_filter, NULL, NULL, NULL, NULL, 0, 1.f));
        --nested_depth;
        assert(g_tls_in_glass_acquire == LD_GLASS_ACQUIRE_LIVE_POPUP);
    } else {
        assert(filter == trace_folder_filter);
        assert(nested_depth == 1);
        assert(g_tls_in_glass_acquire == LD_GLASS_ACQUIRE_FOLDER);
    }
    return true;
}

static void test_capture_scope(void) {
    uintptr_t vt = (uintptr_t)&g_home_options;
    memcpy(trace_folder_filter, &vt, sizeof vt);
    memcpy(trace_popup_filter, &vt, sizeof vt);
    g_glass_vt_expect = vt;
    g_prismal_glass_active = 1;
    ld_glass_sampling_publish(0, 1, 1.0);
    ld_glass_filter_scope_put((uintptr_t)trace_folder_filter, LD_GLASS_SCOPE_LARGE_FOLDER);
    ld_glass_filter_scope_put((uintptr_t)trace_popup_filter, LD_GLASS_SCOPE_POPUP);
    trace_folder_filter[0x38] = 1;
    trace_popup_filter[0x38] = 1;
    assert(ld_glass_apply_obj(trace_folder_filter, 1) == LD_GLASS_ACQUIRE_FOLDER);
    assert(ld_glass_apply_obj(trace_popup_filter, 0) == LD_GLASS_ACQUIRE_NATIVE); /* Workstation */
    trace_popup_filter[0x38] = 0;
    assert(ld_glass_apply_obj(trace_popup_filter, 0) == LD_GLASS_ACQUIRE_LIVE_POPUP);

    g_orig_acquire_blur = test_capture_acquire;
    assert(g_tls_in_glass_acquire == LD_GLASS_ACQUIRE_OUTSIDE);
    assert(ld_acquire_blur_hook(NULL, trace_popup_filter, NULL, NULL, NULL, NULL, 0, 1.f));
    assert(g_tls_in_glass_acquire == LD_GLASS_ACQUIRE_OUTSIDE);

    /* Pointer reuse must not allow a freed popup to supply wallpaper to a new filter. */
    ld_glass_filter_scope_erase((uintptr_t)trace_popup_filter);
    assert(ld_glass_apply_obj(trace_popup_filter, 0) == LD_GLASS_ACQUIRE_NATIVE);
    ld_glass_filter_scope_erase((uintptr_t)trace_folder_filter);
}

static _Alignas(8) uint8_t sampling_icon[0x140], sampling_other[0x140];

static void set_sampling_rate(void *f, int32_t rate) {
    memcpy((uint8_t *)f + 0x34, &rate, sizeof rate);
}
static int32_t get_sampling_rate(void *f) {
    int32_t rate;
    memcpy(&rate, (uint8_t *)f + 0x34, sizeof rate);
    return rate;
}
static int sampling_nested_depth;
static bool test_sampling_acquire(void *canvas, void *filter, void *a2, void *a3,
                                  void *a4, void *a5, int w6, float scale) {
    (void)canvas; (void)a2; (void)a3; (void)a4; (void)a5; (void)w6;
    if (filter == sampling_icon && (ld_glass_sampling_current() & LD_SAMPLING_ICON_ENABLED)) {
        assert(scale == 0.25f);
        assert(g_tls_in_glass_acquire == LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON);
        const int outer_mode = g_tls_in_glass_acquire;
        ++sampling_nested_depth;
        assert(ld_acquire_blur_hook(NULL, sampling_other, NULL, NULL, NULL, NULL, 0, 0.25f));
        --sampling_nested_depth;
        assert(g_tls_in_glass_acquire == outer_mode);
    } else {
        assert(scale == 1.0f);
        assert(g_tls_in_glass_acquire != LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON);
        if (sampling_nested_depth) assert(filter == sampling_other);
    }
    return true;
}
static void test_icon_sampling_policy(void) {
    uintptr_t vt = (uintptr_t)&g_home_options;
    memcpy(sampling_icon, &vt, sizeof vt);
    memcpy(sampling_other, &vt, sizeof vt);
    g_glass_vt_expect = vt;
    g_prismal_glass_active = 1;
    ld_glass_sampling_publish(1, 1, 0.5);
    g_orig_acquire_blur = test_sampling_acquire;
    struct ld_gse_draw_kind *previous = g_ld_gse_draw_kind;
    struct ld_gse_draw_kind mutable_draw = {.kind = LD_GLASS_KIND_SMALL_ICON, .known = 1};
    g_ld_gse_draw_kind = &mutable_draw;
    g_ld_gse_tls_kind = LD_GLASS_KIND_SMALL_ICON;
    g_ld_gse_tls_kind_known = 1;
    ld_glass_filter_scope_put((uintptr_t)sampling_icon, LD_GLASS_SCOPE_ICON);

    const int excluded[] = {LD_GLASS_SCOPE_GLOBAL, LD_GLASS_SCOPE_LARGE_FOLDER,
                            LD_GLASS_SCOPE_WIDGET, LD_GLASS_SCOPE_POPUP, LD_GLASS_SCOPE_DOCK,
                            LD_GLASS_SCOPE_RECENTS};
    for (unsigned i = 0; i < sizeof excluded / sizeof excluded[0]; ++i) {
        ld_glass_filter_scope_put((uintptr_t)sampling_other, excluded[i]);
        set_sampling_rate(sampling_icon, -1);
        set_sampling_rate(sampling_other, 0);
        ld_glass_apply_obj(sampling_icon, 1);
        assert(get_sampling_rate(sampling_icon) == 0);
        assert(ld_acquire_blur_hook(NULL, sampling_icon, NULL, NULL, NULL, NULL, 0, 0.25f));
        assert(get_sampling_rate(sampling_other) == -1);
        assert(g_tls_in_glass_acquire == LD_GLASS_ACQUIRE_OUTSIDE);
    }

    ld_glass_filter_scope_put((uintptr_t)sampling_other,LD_GLASS_SCOPE_GLOBAL);
    ld_glass_filter_scope_clone((uintptr_t)sampling_icon,(uintptr_t)sampling_other);
    set_sampling_rate(sampling_other,-1);
    assert(ld_glass_apply_obj(sampling_other,1)==LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON);
    assert(get_sampling_rate(sampling_other)==0);
    ld_glass_filter_scope_put((uintptr_t)sampling_other,LD_GLASS_SCOPE_POPUP);
    assert(ld_glass_apply_obj(sampling_other,1)!=LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON);
    assert(get_sampling_rate(sampling_other)==-1);

    // Explicit full-resolution icon setting wins over any scope classification.
    ld_glass_sampling_publish(1, 0, 0.5);
    set_sampling_rate(sampling_icon, 0);
    assert(ld_acquire_blur_hook(NULL, sampling_icon, NULL, NULL, NULL, NULL, 0, 0.25f));
    assert(get_sampling_rate(sampling_icon) == -1);
    assert(g_tls_in_glass_acquire == LD_GLASS_ACQUIRE_OUTSIDE);

    // A scaled or large icon must not receive the 1x1 exemption based on
    // its registered scope alone.
    ld_glass_sampling_publish(1, 1, 0.5);
    mutable_draw.kind = LD_GLASS_KIND_LARGE_FOLDER;
    set_sampling_rate(sampling_icon, 0);
    assert(ld_glass_apply_obj(sampling_icon, 1) == LD_GLASS_ACQUIRE_NATIVE);
    assert(get_sampling_rate(sampling_icon) == -1);

    g_ld_gse_draw_kind = previous;
    g_ld_gse_tls_kind = LD_GLASS_KIND_NONE;
    g_ld_gse_tls_kind_known = 0;
    ld_glass_filter_scope_erase((uintptr_t)sampling_icon);
    ld_glass_filter_scope_erase((uintptr_t)sampling_other);
    ld_glass_sampling_publish(0, 1, 1.0);
}

/* The lazy native filter is constructed with global scope after the
 * exact ordinary icon Element has already been witnessed. The native
 * clone must qualify for the user's existing shared-background setting. */
static bool exact_icon_sampling_acquire(void *canvas,void *filter,void *a2,void *a3,
                                        void *a4,void *a5,int w6,float scale) {
    (void)canvas;(void)a2;(void)a3;(void)a4;(void)a5;(void)w6;
    assert(filter==sampling_other&&scale==0.25f);
    assert(g_tls_in_glass_acquire==LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON);
    return true;
}
static void test_exact_icon_owner_sampling(void) {
    uintptr_t vt=(uintptr_t)&g_home_options;
    memcpy(sampling_icon,&vt,sizeof vt);memcpy(sampling_other,&vt,sizeof vt);
    g_glass_vt_expect=vt;g_prismal_glass_active=1;
    g_home_options.glass_enabled=1;g_home_options.glass_icons=1;
    ld_glass_sampling_publish(1,1,1.0);
    struct ld_gse_draw_kind draw={.kind=LD_GLASS_KIND_SMALL_ICON,.known=1};
    g_ld_gse_draw_kind=&draw;g_ld_gse_tls_kind=draw.kind;g_ld_gse_tls_kind_known=1;
    const uintptr_t src=(uintptr_t)sampling_icon,dst=(uintptr_t)sampling_other;
    sampling_other[0x38]=1; /* stock window background path */
    ld_glass_filter_scope_put(src,LD_GLASS_SCOPE_GLOBAL);
    ld_glass_filter_scope_put(dst,LD_GLASS_SCOPE_GLOBAL);
    ld_icon_bg_owner_mark(src,1);ld_icon_bg_owner_copy(src,dst);
    assert(ld_icon_bg_owner_get(dst)==1);
    assert(!ld_glass_filter_is_icon(dst,LD_GLASS_SCOPE_GLOBAL));
    set_sampling_rate(sampling_other,-1);
    assert(ld_glass_apply_obj(sampling_other,1)==LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON);
    assert(get_sampling_rate(sampling_other)==0);
    g_orig_acquire_blur=exact_icon_sampling_acquire;
    assert(ld_acquire_blur_hook(NULL,sampling_other,NULL,NULL,NULL,NULL,0,0.25f));
    assert(g_tls_in_glass_acquire==LD_GLASS_ACQUIRE_OUTSIDE);
    draw.icon_identity=0;sampling_other[0x38]=0;set_sampling_rate(sampling_other,0);
    assert(ld_glass_apply_obj(sampling_other,1)!=LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON);
    assert(get_sampling_rate(sampling_other)==-1);
    sampling_other[0x38]=1;
    /* Do not infer the exception from geometry or a contradictory scope. */
    const int excluded[]={LD_GLASS_SCOPE_LARGE_FOLDER,LD_GLASS_SCOPE_DOCK,LD_GLASS_SCOPE_WIDGET,LD_GLASS_SCOPE_POPUP,LD_GLASS_SCOPE_RECENTS};
    for(unsigned i=0;i<sizeof excluded/sizeof excluded[0];i++){
        draw.icon_identity=0;ld_glass_filter_scope_put(dst,excluded[i]);set_sampling_rate(sampling_other,0);
        assert(ld_glass_apply_obj(sampling_other,1)!=LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON);
        assert(get_sampling_rate(sampling_other)==-1);
    }
    draw.icon_identity=0;ld_glass_filter_scope_put(dst,LD_GLASS_SCOPE_GLOBAL);
    ld_glass_sampling_publish(1,0,1.0);set_sampling_rate(sampling_other,0);
    assert(ld_glass_apply_obj(sampling_other,1)!=LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON);
    assert(get_sampling_rate(sampling_other)==-1);
    ld_glass_sampling_publish(1,1,1.0);
    draw.kind=LD_GLASS_KIND_LARGE_FOLDER;g_ld_gse_tls_kind=draw.kind;
    assert(ld_glass_apply_obj(sampling_other,1)!=LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON);
    draw.kind=LD_GLASS_KIND_SMALL_ICON;g_ld_gse_tls_kind=draw.kind;draw.known=0;
    assert(ld_glass_apply_obj(sampling_other,1)!=LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON);
    draw.known=1;draw.icon_identity=0;ld_icon_bg_owner_mark(dst,0);
    assert(ld_icon_bg_owner_get(dst)==-1);
    assert(ld_glass_apply_obj(sampling_other,1)!=LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON);
    ld_glass_filter_scope_erase(src);ld_glass_filter_scope_erase(dst);
    g_ld_gse_draw_kind=NULL;g_ld_gse_tls_kind=LD_GLASS_KIND_NONE;g_ld_gse_tls_kind_known=0;
    g_home_options.glass_enabled=0;g_home_options.glass_icons=0;sampling_other[0x38]=0;
    ld_glass_sampling_publish(0,1,1.0);
}
/* The vendor float argument is compositing opacity, not texture resolution.
 * In animated workstation icon draws a stationary override must not replace
 * the native opacity with 1 or switch to a wallpaper-only cache. */
static float ws_observed_alpha;
static int ws_observed_mode;
static bool ws_sampling_acquire(void *canvas,void *filter,void *a2,void *a3,
                                void *a4,void *a5,int w6,float alpha) {
    (void)canvas;(void)filter;(void)a2;(void)a3;(void)a4;(void)a5;(void)w6;
    ws_observed_alpha=alpha;
    ws_observed_mode=g_tls_in_glass_acquire;
    return true;
}
static void test_ws_fade_preserves_alpha(void) {
    uintptr_t vt=(uintptr_t)&g_home_options;
    memcpy(sampling_other,&vt,sizeof vt);
    g_glass_vt_expect=vt;g_prismal_glass_active=1;
    g_home_options.glass_enabled=1;g_home_options.glass_icons=1;
    g_ws_is_laptop_mode=1;
    g_ld_ws_icon_fade_sampling_ready=1;
    ld_glass_sampling_publish(1,0,1.0);
    struct ld_gse_draw_kind draw={.kind=LD_GLASS_KIND_SMALL_ICON,.known=1,.opacity_known=1,.effective_opacity=0.4f};
    draw.canvas=&draw;g_ld_gse_draw_kind=&draw;g_ld_gse_tls_kind=draw.kind;g_ld_gse_tls_kind_known=1;
    const uintptr_t dst=(uintptr_t)sampling_other;
    sampling_other[0x38]=1;
    ld_glass_filter_scope_put(dst,LD_GLASS_SCOPE_GLOBAL);
    ld_icon_bg_owner_mark(dst,1);
    set_sampling_rate(sampling_other,0);
    g_orig_acquire_blur=ws_sampling_acquire;
    assert(ld_acquire_blur_hook(&draw,sampling_other,NULL,NULL,NULL,NULL,0,0.4f));
    assert(ws_observed_alpha==0.4f);
    assert(ws_observed_mode==LD_GLASS_ACQUIRE_WS_FADE_ICON);
    assert(get_sampling_rate(sampling_other)==-1);
    assert(ld_acquire_blur_hook(NULL,sampling_other,NULL,NULL,NULL,NULL,0,0.4f));
    assert(ws_observed_mode==LD_GLASS_ACQUIRE_NATIVE);
    /* Same per-draw state at the end of the transition: no retained mode. */
    draw.effective_opacity=1.f;
    assert(ld_acquire_blur_hook(&draw,sampling_other,NULL,NULL,NULL,NULL,0,1.f));
    assert(ws_observed_mode==LD_GLASS_ACQUIRE_NATIVE);
    draw.effective_opacity=0.4f;
    assert(ld_acquire_blur_hook(&draw,sampling_other,NULL,NULL,NULL,NULL,0,0.4f));
    assert(ws_observed_alpha==0.4f&&ws_observed_mode==LD_GLASS_ACQUIRE_WS_FADE_ICON);
    /* Shared background remains an explicit independent setting. */
    ld_glass_sampling_publish(1,1,1.0);
    assert(ld_acquire_blur_hook(&draw,sampling_other,NULL,NULL,NULL,NULL,0,0.4f));
    assert(ws_observed_mode==LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON);
    assert(get_sampling_rate(sampling_other)==0);
    ld_glass_sampling_publish(1,0,1.0);
    g_ws_is_laptop_mode=0;
    assert(ld_acquire_blur_hook(&draw,sampling_other,NULL,NULL,NULL,NULL,0,0.4f));
    assert(ws_observed_mode==LD_GLASS_ACQUIRE_NATIVE);
    g_ws_is_laptop_mode=1;
    g_ld_ws_icon_fade_sampling_ready=0;
    assert(ld_acquire_blur_hook(&draw,sampling_other,NULL,NULL,NULL,NULL,0,0.4f));
    assert(ws_observed_mode==LD_GLASS_ACQUIRE_NATIVE);
    g_ld_ws_icon_fade_sampling_ready=1;
    draw.opacity_known=0;
    assert(ld_acquire_blur_hook(&draw,sampling_other,NULL,NULL,NULL,NULL,0,0.4f));
    assert(ws_observed_mode==LD_GLASS_ACQUIRE_NATIVE);
    draw.opacity_known=1;draw.icon_identity=0;
    ld_glass_filter_scope_put(dst,LD_GLASS_SCOPE_WIDGET);
    assert(ld_acquire_blur_hook(&draw,sampling_other,NULL,NULL,NULL,NULL,0,0.4f));
    assert(ws_observed_mode==LD_GLASS_ACQUIRE_NATIVE);
    assert(g_tls_in_glass_acquire==LD_GLASS_ACQUIRE_OUTSIDE);
    ld_glass_filter_scope_erase(dst);
    g_ld_gse_draw_kind=NULL;g_ld_gse_tls_kind=LD_GLASS_KIND_NONE;g_ld_gse_tls_kind_known=0;
    g_home_options.glass_enabled=0;g_home_options.glass_icons=0;sampling_other[0x38]=0;
    g_ws_is_laptop_mode=0;g_ld_ws_icon_fade_sampling_ready=0;
    ld_glass_sampling_publish(0,1,1.0);
}
static void ws_noop_compute(void *dst,const void *rect,const void *radii) {
    (void)dst;(void)rect;(void)radii;
}
static void *ws_test_draw(void *self,void *a1,void *a2,void *a3,void *a4,
                          void *a5,void *a6,void *a7,float alpha) {
    (void)a1;(void)a2;(void)a3;(void)a4;(void)a5;(void)a6;(void)a7;
    assert(g_ld_gse_draw_kind->known&&g_ld_gse_draw_kind->kind==LD_GLASS_KIND_SMALL_ICON);
    assert(g_ld_gse_draw_kind->opacity_known);
    assert(g_ld_gse_draw_kind->effective_opacity==alpha*0.5f);
    assert(ld_acquire_blur_hook(self,sampling_other,NULL,NULL,NULL,NULL,0,alpha));
    assert(ws_observed_mode==LD_GLASS_ACQUIRE_WS_FADE_ICON);
    assert(ws_observed_alpha==alpha);
    return NULL;
}
static void test_ws_fade_native_clip_witness(void) {
    _Alignas(8) uint8_t canvas[0x160]={0},page[2*LD_GSE_REC_SIZE]={0};
    uintptr_t pages[]={ (uintptr_t)page };
    uintptr_t pp=(uintptr_t)pages;
    uint64_t count=2;
    memcpy(canvas+0x120,&pp,sizeof pp);
    memcpy(canvas+0x140,&count,sizeof count);
    const float rect[4]={20.f,20.f,90.f,90.f},rad[2]={12.f,12.f};
    const float ancestor_alpha=1.f,top_alpha=0.5f;
    /* The rounded ancestor is the shape, but alpha comes from the top clip. */
    page[LD_GSE_OFF_KIND]=1;
    memcpy(page+LD_GSE_OFF_RECT,rect,sizeof rect);
    memcpy(page+LD_GSE_OFF_RADII,rad,sizeof rad);
    memcpy(page+0x58,&ancestor_alpha,sizeof ancestor_alpha);
    memcpy(page+LD_GSE_REC_SIZE+0x58,&top_alpha,sizeof top_alpha);
    uintptr_t vt=(uintptr_t)&g_home_options;
    memcpy(sampling_other,&vt,sizeof vt);g_glass_vt_expect=vt;
    g_prismal_glass_active=1;g_home_options.glass_enabled=1;g_home_options.glass_icons=1;
    g_ws_is_laptop_mode=1;g_ld_ws_icon_fade_sampling_ready=1;
    ld_glass_sampling_publish(1,0,1.0);
    uintptr_t dst=(uintptr_t)sampling_other;
    ld_glass_filter_scope_put(dst,LD_GLASS_SCOPE_GLOBAL);ld_icon_bg_owner_mark(dst,1);
    g_orig_acquire_blur=ws_sampling_acquire;g_ld_gse_orig_dhm=ws_test_draw;
    g_ld_gse_compute=ws_noop_compute;g_ld_gse_logonly=1;
    ld_gse_draw_hyper_material(canvas,NULL,NULL,NULL,NULL,NULL,NULL,NULL,0.8f);
    assert(!g_ld_gse_draw_kind&&g_ld_gse_tls_kind==LD_GLASS_KIND_NONE);
    assert(g_tls_in_glass_acquire==LD_GLASS_ACQUIRE_OUTSIDE);
    ld_glass_filter_scope_erase(dst);
    g_ld_gse_compute=NULL;g_ld_gse_logonly=0;g_ld_gse_orig_dhm=NULL;
    g_home_options.glass_enabled=0;g_home_options.glass_icons=0;
    g_ws_is_laptop_mode=0;g_ld_ws_icon_fade_sampling_ready=0;
    ld_glass_sampling_publish(0,1,1.0);
}
static int snapshot_depth;
static bool test_sampling_snapshot_cb(void *canvas, void *filter, void *a2, void *a3,
                                     void *a4, void *a5, int w6, float scale) {
    (void)canvas; (void)a2; (void)a3; (void)a4; (void)a5; (void)w6;
    assert(scale == 1.0f); /* geometry override remains unchanged */
    uint64_t policy = ld_glass_sampling_current();
    assert(policy & LD_SAMPLING_OVERRIDE_ENABLED);
    assert(!(policy & LD_SAMPLING_ICON_ENABLED));
    if (snapshot_depth == 0) {
        assert(filter == sampling_icon);
        assert(ld_glass_sampling_target(policy) == 0.5f);
        ld_glass_sampling_publish(1, 0, 0.75);
        ++snapshot_depth;
        assert(ld_acquire_blur_hook(NULL, sampling_other, NULL, NULL, NULL, NULL, 0, 0.25f));
        --snapshot_depth;
        assert(ld_glass_sampling_current() == policy);
    } else {
        assert(filter == sampling_other);
        assert(ld_glass_sampling_target(policy) == 0.75f);
    }
    return true;
}
static void test_sampling_snapshot(void) {
    uintptr_t vt = (uintptr_t)&g_home_options;
    memcpy(sampling_icon, &vt, sizeof vt);
    memcpy(sampling_other, &vt, sizeof vt);
    g_glass_vt_expect = vt;
    g_prismal_glass_active = 1;
    ld_glass_sampling_publish(1, 0, 0.5);
    g_orig_acquire_blur = test_sampling_snapshot_cb;
    assert(ld_acquire_blur_hook(NULL, sampling_icon, NULL, NULL, NULL, NULL, 0, 0.25f));
    assert(g_tls_in_glass_acquire == LD_GLASS_ACQUIRE_OUTSIDE);
    assert(ld_glass_sampling_target(ld_glass_sampling_current()) == 0.75f);
    ld_glass_sampling_publish(0, 1, 1.0);
}

static void test_clone_scope_lifetime(void) {
    uintptr_t parent=0x101000, child=0x102000, grandchild=0x103000, unknown=0x104000;
    ld_glass_filter_scope_put(parent,LD_GLASS_SCOPE_ICON);
    ld_glass_filter_scope_clone(parent,child);
    assert(ld_glass_filter_icon_clone_lookup(child));
    assert(ld_glass_filter_scope_lookup(child)==LD_GLASS_SCOPE_GLOBAL);
    ld_glass_filter_scope_clone(child,grandchild);
    ld_glass_filter_scope_erase(parent);
    assert(ld_glass_filter_icon_clone_lookup(child));
    g_orig_glass_dtor_d2=noop_destroy;
    ld_glass_dtor_d2_hook((void *)child);
    noop_destroy_calls=0;
    assert(!ld_glass_filter_icon_clone_lookup(child));
    assert(ld_glass_filter_icon_clone_lookup(grandchild));
    ld_glass_filter_scope_clone(unknown,grandchild);
    assert(!ld_glass_filter_icon_clone_lookup(grandchild));
    ld_glass_filter_scope_put(parent,LD_GLASS_SCOPE_ICON);
    ld_glass_filter_scope_clone(parent,child);
    ld_glass_filter_scope_put(parent,LD_GLASS_SCOPE_LARGE_FOLDER);
    ld_glass_filter_scope_clone(parent,child);
    assert(!ld_glass_filter_icon_clone_lookup(child));
    ld_glass_filter_scope_put(parent,LD_GLASS_SCOPE_ICON);
    ld_glass_filter_scope_clone(parent,grandchild);
    ld_glass_filter_scope_put(parent,LD_GLASS_SCOPE_POPUP);
    ld_glass_filter_scope_clone(parent,grandchild);
    assert(!ld_glass_filter_icon_clone_lookup(grandchild));
    ld_glass_filter_scope_put(parent,LD_GLASS_SCOPE_ICON);
    ld_glass_filter_scope_clone(parent,child);
    assert(ld_glass_filter_is_icon(child,LD_GLASS_SCOPE_GLOBAL));
    assert(!ld_glass_filter_is_icon(child,LD_GLASS_SCOPE_POPUP));
    ld_glass_filter_scope_put(child,LD_GLASS_SCOPE_LARGE_FOLDER);
    assert(!ld_glass_filter_icon_clone_lookup(child));
    ld_glass_filter_scope_clone(child,grandchild);
    assert(!ld_glass_filter_icon_clone_lookup(grandchild));
    ld_glass_filter_scope_erase(child);
    ld_glass_filter_scope_put(parent,LD_GLASS_SCOPE_POPUP);
    ld_glass_filter_scope_clone(parent,parent);
    assert(ld_glass_filter_scope_lookup(parent)==LD_GLASS_SCOPE_POPUP);
    ld_glass_filter_scope_erase(parent);
    assert(ld_glass_filter_scope_lookup(parent)==LD_GLASS_SCOPE_GLOBAL);

    /* Independent live sampling clones must not silently lose their
     * downsample exemption when native allocator addresses collide. */
    ld_glass_filter_scope_put(parent,LD_GLASS_SCOPE_ICON);
    ld_glass_filter_scope_put(unknown,LD_GLASS_SCOPE_POPUP);
    uintptr_t same_slot=child+8;
    while(ld_glass_icon_clone_slot(same_slot)!=ld_glass_icon_clone_slot(child))
        same_slot+=8;
    ld_glass_filter_scope_clone(parent,child);
    ld_glass_filter_scope_clone(parent,same_slot);
    assert(ld_glass_filter_icon_clone_lookup(child));
    assert(ld_glass_filter_icon_clone_lookup(same_slot));
    uintptr_t keys[9]={child,same_slot};
    for(unsigned i=2;i<9;i++){keys[i]=keys[i-1]+8;while(ld_glass_icon_clone_slot(keys[i])!=ld_glass_icon_clone_slot(child))keys[i]+=8;}
    for(unsigned i=2;i<8;i++)ld_glass_filter_scope_clone(parent,keys[i]);
    ld_glass_filter_scope_clone(parent,keys[8]);
    for(unsigned i=0;i<8;i++)assert(ld_glass_filter_icon_clone_lookup(keys[i]));
    assert(!ld_glass_filter_icon_clone_lookup(keys[8]));
    ld_glass_filter_icon_clone_erase(keys[4]);
    ld_glass_filter_scope_clone(parent,keys[8]);
    assert(!ld_glass_filter_icon_clone_lookup(keys[4]));
    assert(ld_glass_filter_icon_clone_lookup(keys[8]));
    ld_glass_filter_icon_clone_erase(child);
    assert(ld_glass_filter_icon_clone_lookup(same_slot));
    for(uintptr_t copy=0x200000;copy<0x200000+4096u*8u;copy+=8)
        ld_glass_filter_scope_clone(parent,copy);
    assert(ld_glass_filter_scope_lookup(parent)==LD_GLASS_SCOPE_ICON);
    assert(ld_glass_filter_scope_lookup(unknown)==LD_GLASS_SCOPE_POPUP);
    memset(g_ld_glass_icon_clone,0,sizeof g_ld_glass_icon_clone);
    ld_glass_filter_scope_erase(parent);
    ld_glass_filter_scope_erase(unknown);
}

static void test_shared_lifetime_verified(void) {
    uint32_t code[128+21*3]={0};
    uint32_t *sw=code,*ew=code+128,*dw=ew+21,*zw=dw+21;
    const uint32_t prologue[]={0xa9bc67feu,0xa9015ff8u,0xa90257f6u,
        0xa9034ff4u,0xaa0003f4u,0x52802b00u,0xaa0803f3u,0x94000000u};
    memcpy(sw,prologue,sizeof prologue);
    sw[20]=0xf8018f08u;sw[101]=0xa9005678u;sw[126]=0xd65f03c0u;
    ew[0]=dw[0]=zw[0]=0xa9bf4ffeu;
    ew[1]=dw[1]=zw[1]=0xaa0003f3u;
    ew[2]=0xf9407000u;ew[6]=0xf9406260u;ew[10]=0xf9404a60u;ew[14]=0xf9403660u;
    dw[2]=zw[2]=0xf9406400u;dw[6]=zw[6]=0xf9405660u;
    dw[10]=zw[10]=0xf9403e60u;dw[14]=zw[14]=0xf9402a60u;
    struct ld_hyper_engine_info eng={.text_start=(uintptr_t)code,.text_end=(uintptr_t)(code+191)};
#define VERIFY_SHARED() ld_glass_shared_lifetime_verified(&eng,(uintptr_t)sw,(uintptr_t)ew,(uintptr_t)dw,(uintptr_t)zw)
    assert(VERIFY_SHARED());
    sw[20]=0; assert(!VERIFY_SHARED());sw[20]=0xf8018f08u;
    ew[6]=dw[6];assert(!VERIFY_SHARED());ew[6]=0xf9406260u;
    assert(!ld_glass_shared_lifetime_verified(&eng,(uintptr_t)sw,(uintptr_t)ew,(uintptr_t)dw,(uintptr_t)dw));
    eng.text_end-=4;assert(!VERIFY_SHARED());
#undef VERIFY_SHARED
}
static int fake_scroll_shared_eligible_flag;
static int fake_scroll_shared_eligible(uint64_t sampling) {
    (void)sampling;
    return fake_scroll_shared_eligible_flag;
}
static float scroll_shared_observed_s0;
static int scroll_shared_observed_mode;
static bool scroll_shared_acquire(void *canvas, void *filter, void *a2, void *a3,
                                  void *a4, void *a5, int w6, float s0) {
    (void)canvas; (void)filter; (void)a2; (void)a3; (void)a4; (void)a5; (void)w6;
    scroll_shared_observed_s0 = s0;
    scroll_shared_observed_mode = g_tls_in_glass_acquire;
    return true;
}
static void test_scroll_shared_cache_policy(void) {
    uintptr_t vt = (uintptr_t)&g_home_options;
    memcpy(sampling_other, &vt, sizeof vt);
    g_glass_vt_expect = vt;
    g_prismal_glass_active = 1;
    g_home_options.glass_enabled = 1;
    g_home_options.glass_icons = 1;
    ld_glass_sampling_publish(1, 1, 0.30);
    g_ld_gse_draw_kind = NULL;
    g_ld_gse_tls_kind = LD_GLASS_KIND_LARGE_FOLDER;
    g_ld_gse_tls_kind_known = 1;
    const uintptr_t obj = (uintptr_t)sampling_other;
    sampling_other[0x38] = 1;
    g_scroll_motion_shared_eligible_fn = fake_scroll_shared_eligible;
    fake_scroll_shared_eligible_flag = 1;

    /* Admitted scopes during scroll motion: GLOBAL, LARGE_FOLDER, WIDGET (DOCK stays sharp) */
    const int admitted[] = {
        LD_GLASS_SCOPE_GLOBAL, LD_GLASS_SCOPE_LARGE_FOLDER,
        LD_GLASS_SCOPE_WIDGET,
    };
    for (unsigned i = 0; i < sizeof admitted / sizeof admitted[0]; i++) {
        ld_glass_filter_scope_put(obj, admitted[i]);
        set_sampling_rate(sampling_other, -1);
        assert(ld_glass_apply_obj(sampling_other, 1) == LD_GLASS_ACQUIRE_SCROLL_SHARED);
        assert(get_sampling_rate(sampling_other) == 0);
        g_orig_acquire_blur = scroll_shared_acquire;
        scroll_shared_observed_s0 = -1.0f;
        scroll_shared_observed_mode = -1;
        assert(ld_acquire_blur_hook(NULL, sampling_other, NULL, NULL, NULL, NULL, 0, 0.25f));
        assert(scroll_shared_observed_mode == LD_GLASS_ACQUIRE_SCROLL_SHARED);
        assert(scroll_shared_observed_s0 == 0.25f);
        assert(g_tls_in_glass_acquire == LD_GLASS_ACQUIRE_OUTSIDE);
    }

    /* Excluded scopes: POPUP, RECENTS, DOCK, geometry-classified DOCK, and window_blur == 0 */
    const int excluded[] = { LD_GLASS_SCOPE_POPUP, LD_GLASS_SCOPE_RECENTS, LD_GLASS_SCOPE_DOCK };
    for (unsigned i = 0; i < sizeof excluded / sizeof excluded[0]; i++) {
        ld_glass_filter_scope_put(obj, excluded[i]);
        set_sampling_rate(sampling_other, 0);
        assert(ld_glass_apply_obj(sampling_other, 1) != LD_GLASS_ACQUIRE_SCROLL_SHARED);
        assert(get_sampling_rate(sampling_other) == -1);
    }
    ld_glass_filter_scope_put(obj, LD_GLASS_SCOPE_GLOBAL);
    g_ld_gse_tls_kind = LD_GLASS_KIND_DOCK;
    set_sampling_rate(sampling_other, 0);
    assert(ld_glass_apply_obj(sampling_other, 1) != LD_GLASS_ACQUIRE_SCROLL_SHARED);
    assert(get_sampling_rate(sampling_other) == -1);
    g_ld_gse_tls_kind = LD_GLASS_KIND_LARGE_FOLDER;
    ld_glass_filter_scope_put(obj, LD_GLASS_SCOPE_LARGE_FOLDER);
    sampling_other[0x38] = 0;
    set_sampling_rate(sampling_other, 0);
    assert(ld_glass_apply_obj(sampling_other, 1) == LD_GLASS_ACQUIRE_FOLDER);
    assert(get_sampling_rate(sampling_other) == -1);

    /* Returning stationary immediately restores rate=-1 and normal mode */
    sampling_other[0x38] = 1;
    set_sampling_rate(sampling_other, -1);
    assert(ld_glass_apply_obj(sampling_other, 1) == LD_GLASS_ACQUIRE_SCROLL_SHARED);
    assert(get_sampling_rate(sampling_other) == 0);
    fake_scroll_shared_eligible_flag = 0;
    assert(ld_glass_apply_obj(sampling_other, 1) == LD_GLASS_ACQUIRE_FOLDER);
    assert(get_sampling_rate(sampling_other) == -1);
    ld_glass_filter_scope_put(obj, LD_GLASS_SCOPE_DOCK);
    set_sampling_rate(sampling_other, 0);
    assert(ld_glass_apply_obj(sampling_other, 1) == LD_GLASS_ACQUIRE_NATIVE);
    assert(get_sampling_rate(sampling_other) == -1);

    ld_glass_filter_scope_erase(obj);
    g_scroll_motion_shared_eligible_fn = NULL;
    g_ld_gse_tls_kind = LD_GLASS_KIND_NONE;
    g_ld_gse_tls_kind_known = 0;
    g_home_options.glass_enabled = 0;
    g_home_options.glass_icons = 0;
    g_prismal_glass_active = 0;
    sampling_other[0x38] = 0;
    ld_glass_sampling_publish(0, 1, 1.0);
}

static float phone_acquire_scale;
static bool phone_native_acquire(void *canvas, void *filter, void *a2, void *a3,
                                 void *a4, void *a5, int w6, float scale) {
    (void)canvas; (void)filter; (void)a2; (void)a3; (void)a4; (void)a5; (void)w6;
    phone_acquire_scale = scale;
    uint64_t policy = ld_glass_sampling_current();
    assert(!(policy & LD_SAMPLING_ICON_ENABLED));
    assert(!!(policy & LD_SAMPLING_OVERRIDE_ENABLED) == ld_glass_phone_sampling_profile());
    return true;
}
static void test_phone_unsupported_engine_acquire(void) {
    uintptr_t vt = (uintptr_t)&g_home_options;
    memset(sampling_other, 0, sizeof sampling_other);
    memcpy(sampling_other, &vt, sizeof vt);
    g_glass_vt_expect = vt;
    g_prismal_glass_active = 1;
    g_ld_prismal_sampling_required = 1;
    g_orig_acquire_blur = phone_native_acquire;
    ld_glass_sampling_publish(1, 1, 0.5);
    /* Actual device log witnesses a continuously increasing Acquire input. */
    const float native_scales[] = {0.012f, 0.035f, 0.122f, 0.486f, 0.953f, 1.f};
    const int capability[] = {LD_SAMPLING_NOT_CHECKED, LD_SAMPLING_UNSUPPORTED, LD_SAMPLING_MATCHED_NOT_READY,
                              LD_SAMPLING_PHONE_COMPOSE_ONLY};
    g_ld_phone_sampling_boot_policy = ld_glass_sampling_snapshot();
    for (unsigned c = 0; c < sizeof capability / sizeof capability[0]; ++c) {
        g_ld_compose_sampling_capability = capability[c];
        for (unsigned i = 0; i < sizeof native_scales / sizeof native_scales[0]; ++i) {
            sampling_other[0x38] = 1;
            set_sampling_rate(sampling_other, 0);
            assert(ld_glass_apply_obj(sampling_other, 1) == LD_GLASS_ACQUIRE_NATIVE);
            int want_rate = capability[c] == LD_SAMPLING_PHONE_COMPOSE_ONLY ? -1 : 0;
            assert(get_sampling_rate(sampling_other) == want_rate);
            assert(ld_acquire_blur_hook(NULL, sampling_other, NULL, NULL, NULL, NULL, 0, native_scales[i]));
            assert(phone_acquire_scale == native_scales[i]);
            assert(get_sampling_rate(sampling_other) == want_rate);
        }
    }
    g_ld_phone_sampling_boot_policy = ld_glass_sampling_pack(1, 1, 0.25);
    set_sampling_rate(sampling_other, 0);
    ld_glass_apply_obj(sampling_other, 1);
    assert(get_sampling_rate(sampling_other) == 0);
    g_ld_prismal_sampling_required = 0;
    g_ld_compose_sampling_capability = LD_SAMPLING_NOT_CHECKED;
    g_prismal_glass_active = 0;
    ld_glass_sampling_publish(0, 1, 1.0);
}
int main(int argc, char **argv) {
    test_clone_scope_lifetime();
    test_shared_lifetime_verified();
    (void)ld_glass_filter_hook_install;
    (void)ld_glass_superellipse_install;
    (void)ld_he_resolve_near;
    (void)ld_prepare_native_glass;
    (void)ld_resolve_so;
    (void)ld_find_aot_pattern;
    if (argc == 2 && !strcmp(argv[1], "bench")) { bench_scope(); return 0; }
    if (argc == 1 || !strcmp(argv[1], "recent")) test_recent_scope_lifetime();
    if (argc == 1 || !strcmp(argv[1], "widget")) test_widget();
    if (argc == 1 || !strcmp(argv[1], "scope")) test_scope();
    if (argc == 1 || !strcmp(argv[1], "draw")) test_draw_scope();
    if (argc == 1 || !strcmp(argv[1], "popup")) test_popup();
    if (argc == 1 || !strcmp(argv[1], "capture")) test_capture_scope();
    if (argc == 1 || !strcmp(argv[1], "sampling")) test_icon_sampling_policy();
    if (argc == 1 || !strcmp(argv[1], "sampling")) test_exact_icon_owner_sampling();
    if (argc == 1 || !strcmp(argv[1], "sampling")) test_sampling_snapshot();
    if (argc == 1 || !strcmp(argv[1], "sampling")) test_ws_fade_preserves_alpha();
    if (argc == 1 || !strcmp(argv[1], "sampling")) test_ws_fade_native_clip_witness();
    if (argc == 1 || !strcmp(argv[1], "sampling")) test_scroll_shared_cache_policy();
    if (argc == 1 || !strcmp(argv[1], "sampling")) test_phone_unsupported_engine_acquire();
    puts("PASS glass_filter_lifetime_test");
}
