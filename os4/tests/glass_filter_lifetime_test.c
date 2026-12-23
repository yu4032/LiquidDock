/* Host checks of the UI filter callbacks. Fixtures stay live throughout the
 * test: a widget address is not a lease to access it from a later callback. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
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
static int g_prismal_no_downsample, g_prismal_icon_downsample, g_tls_in_glass_acquire;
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
}
static void test_scope(void) {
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
    _Alignas(8) uint8_t temp_filter[8];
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
    g_prismal_no_downsample = 0;
    g_home_options.prismal.disable_stationary_downsample = 0;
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

int main(int argc, char **argv) {
    (void)ld_glass_filter_hook_install;
    (void)ld_glass_superellipse_install;
    (void)ld_he_resolve_near;
    (void)ld_prepare_native_glass;
    (void)ld_resolve_so;
    (void)ld_find_aot_pattern;
    if (argc == 1 || !strcmp(argv[1], "widget")) test_widget();
    if (argc == 1 || !strcmp(argv[1], "scope")) test_scope();
    if (argc == 1 || !strcmp(argv[1], "draw")) test_draw_scope();
    if (argc == 1 || !strcmp(argv[1], "popup")) test_popup();
    if (argc == 1 || !strcmp(argv[1], "capture")) test_capture_scope();
    puts("PASS glass_filter_lifetime_test");
}
