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
    _Alignas(8) uint8_t filter[8];
    uintptr_t key = (uintptr_t)filter;
    ld_glass_filter_scope_put(key, LD_GLASS_SCOPE_POPUP);
    assert(ld_glass_filter_scope_lookup(key) == LD_GLASS_SCOPE_POPUP);
    ld_glass_filter_scope_put(key, LD_GLASS_SCOPE_GLOBAL);
    assert(ld_glass_filter_scope_lookup(key) == LD_GLASS_SCOPE_GLOBAL);
    ld_glass_filter_scope_put(key, LD_GLASS_SCOPE_WIDGET);
    assert(ld_glass_filter_scope_lookup(key) == LD_GLASS_SCOPE_WIDGET);
}
static _Alignas(8) uintptr_t render_filter[0x140 / sizeof(uintptr_t)];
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
static void *mock_unwrap_identity(void *filter, int depth) { (void)depth; return filter; }
static enum ld_glass_kind captured_dhm_kind;
static void *capture_dhm_kind(void *self, void *a, void *b, void *c, void *d, void *e,
                              void *f, void *g, float h) {
    (void)self; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h;
    captured_dhm_kind = g_ld_gse_tls_kind;
    return NULL;
}
static void dummy_compute(void *dest, const void *rect, const void *radii) {
    (void)rect; (void)radii;
    memset(dest, 0, LD_GSE_PARAMS_SIZE);
}
static void test_semantic_corner_decoupling(void) {
    g_ld_gse_lf_dim_count = 0;
    ld_gse_record_large_folder_dim(2, 2, 0, 209.0f);
    ld_gse_record_large_folder_dim(2, 2, 1, 209.0f);
    ld_gse_record_large_folder_dim(2, 1, 0, 209.0f);
    ld_gse_record_large_folder_dim(2, 1, 1, 95.0f);

    /* Semantic scope overrides identical geometry & matching corner radius. */
    assert(ld_gse_classify_rect_scoped(209.0f, 209.0f, 24.0f, 24.0f, 0, 24.0f,
                                       LD_GLASS_SCOPE_WIDGET) == LD_GLASS_KIND_WIDGET);
    assert(ld_gse_classify_rect_scoped(209.0f, 209.0f, 12.0f, 12.0f, 0, 12.0f,
                                       LD_GLASS_SCOPE_LARGE_FOLDER) == LD_GLASS_KIND_LARGE_FOLDER);
    assert(ld_gse_classify_rect_scoped(209.0f, 95.0f, 24.0f, 24.0f, 0, 24.0f,
                                       LD_GLASS_SCOPE_LARGE_FOLDER) == LD_GLASS_KIND_LARGE_FOLDER_2X1);
    assert(ld_gse_classify_rect_scoped(209.0f, 95.0f, 24.0f, 24.0f, 0, 24.0f,
                                       LD_GLASS_SCOPE_WIDGET) == LD_GLASS_KIND_WIDGET);
    /* Circular widget guard and small drawer pill exclusion. */
    assert(ld_gse_classify_rect_scoped(200.0f, 200.0f, 100.0f, 100.0f, 0, 24.0f,
                                       LD_GLASS_SCOPE_WIDGET) == LD_GLASS_KIND_CIRCULAR);
    assert(ld_gse_classify_rect_scoped(200.0f, 44.0f, 22.0f, 22.0f, 0, 24.0f,
                                       LD_GLASS_SCOPE_WIDGET) == LD_GLASS_KIND_NONE);
    /* Fallback (scope=0): Pad 4x8 2x2 large folder with scaled radius <= 15.2dp stays LARGE_FOLDER. */
    ld_gse_record_large_folder_dim(2, 2, 0, 166.0f);
    ld_gse_record_large_folder_dim(2, 2, 1, 166.0f);
    assert(ld_gse_classify_rect_scoped(166.0f, 166.0f, 14.0f, 14.0f, 0, 2.0f,
                                       LD_GLASS_SCOPE_GLOBAL) == LD_GLASS_KIND_LARGE_FOLDER);

    /* End-to-end DrawHyperMaterial uses unwrapped filter scope. */
    _Alignas(16) uint8_t rec[LD_GSE_REC_SIZE] = {0};
    rec[LD_GSE_OFF_KIND] = 1;
    float rect[4] = {10.0f, 10.0f, 219.0f, 219.0f};
    float rad[2] = {24.0f, 24.0f};
    float quad[4] = {24.0f, 24.0f, 24.0f, 24.0f};
    memcpy(rec + LD_GSE_OFF_RECT, rect, sizeof rect);
    memcpy(rec + LD_GSE_OFF_RADII, rad, sizeof rad);
    memcpy(rec + LD_GSE_OFF_QUAD, quad, sizeof quad);
    uint64_t page_ptr = (uint64_t)(uintptr_t)rec;
    uint64_t pages[1] = {(uint64_t)(uintptr_t)&page_ptr};
    uint8_t canvas[0x160] = {0};
    uint64_t base_idx = 0, count = 1;
    memcpy(canvas + 0x120, pages, sizeof pages);
    memcpy(canvas + 0x138, &base_idx, sizeof base_idx);
    memcpy(canvas + 0x140, &count, sizeof count);

    _Alignas(8) uintptr_t wg_filter[2] = {0}, lf_filter[2] = {0};
    ld_glass_filter_scope_put((uintptr_t)wg_filter, LD_GLASS_SCOPE_WIDGET);
    ld_glass_filter_scope_put((uintptr_t)lf_filter, LD_GLASS_SCOPE_LARGE_FOLDER);

    g_orig_unwrap_glass = mock_unwrap_identity;
    g_ld_gse_resolve_filter_scope = ld_glass_resolve_filter_scope_for_dhm;
    g_ld_gse_compute = dummy_compute;
    g_ld_gse_orig_dhm = capture_dhm_kind;
    g_ld_gse_logonly = 1;
    g_ld_gse_widget_corner = 24.0f;

    captured_dhm_kind = LD_GLASS_KIND_NONE;
    ld_gse_draw_hyper_material(canvas, wg_filter, NULL, NULL, NULL, NULL, NULL, NULL, 0);
    assert(captured_dhm_kind == LD_GLASS_KIND_WIDGET);

    captured_dhm_kind = LD_GLASS_KIND_NONE;
    ld_gse_draw_hyper_material(canvas, lf_filter, NULL, NULL, NULL, NULL, NULL, NULL, 0);
    assert(captured_dhm_kind == LD_GLASS_KIND_LARGE_FOLDER);

    g_ld_gse_logonly = 0;
    g_ld_gse_resolve_filter_scope = NULL;
    g_ld_gse_compute = NULL;
    g_ld_gse_orig_dhm = NULL;
    g_orig_unwrap_glass = NULL;
}
static void test_scope_eviction_prefers_icons(void) {
    memset(g_ld_filter_scope, 0, sizeof g_ld_filter_scope);
    memset(g_ld_filter_scope_rr, 0, sizeof g_ld_filter_scope_rr);
    uintptr_t lf_key = 0x7000000000u;
    uintptr_t wg_key = 0x7000000008u;
    ld_glass_filter_scope_put(lf_key, LD_GLASS_SCOPE_LARGE_FOLDER);
    ld_glass_filter_scope_put(wg_key, LD_GLASS_SCOPE_WIDGET);
    for (uintptr_t i = 0; i < 1500u; ++i) {
        ld_glass_filter_scope_put(0x7100000000u + (i << 4), LD_GLASS_SCOPE_ICON);
    }
    assert(ld_glass_filter_scope_lookup(lf_key) == LD_GLASS_SCOPE_LARGE_FOLDER);
    assert(ld_glass_filter_scope_lookup(wg_key) == LD_GLASS_SCOPE_WIDGET);
}
int main(int argc, char **argv) {
    (void)ld_glass_filter_hook_install;
    (void)ld_glass_superellipse_install;
    (void)ld_he_resolve_near;
    (void)ld_prepare_native_glass;
    if (argc == 1 || !strcmp(argv[1], "widget")) test_widget();
    if (argc == 1 || !strcmp(argv[1], "scope")) test_scope();
    if (argc == 1 || !strcmp(argv[1], "draw")) test_draw_scope();
    if (argc == 1 || !strcmp(argv[1], "popup")) test_popup();
    if (argc == 1 || !strcmp(argv[1], "decouple")) test_semantic_corner_decoupling();
    if (argc == 1 || !strcmp(argv[1], "evict")) test_scope_eviction_prefers_icons();
    puts("PASS glass_filter_lifetime_test");
}
