#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static void ld_blog(const char *fmt, ...) { (void)fmt; }
#include "grid_conf.h"
#include "hook_page_pin.h"
static struct ld_grid_conf g_home_options;
static unsigned g_ld_conf_inotify_active, g_ld_conf_inotify_gen, g_dock_size_dirty;
static int g_icon_glass_radius_installed;
#include "prismal_glass.h"

static float read_f32(const uint8_t *buf, size_t off) {
    float v = 0.0f;
    memcpy(&v, buf + off, 4);
    return v;
}

static uint32_t read_u32(const uint8_t *buf, size_t off) {
    uint32_t v = 0;
    memcpy(&v, buf + off, 4);
    return v;
}

/* Publish twice during a live render. A nested UBO bind must still see the
 * original material; the following top-level bind must see the new material. */
static _Alignas(16) uint8_t draw_ubo[0x180];
static uint8_t *map_ubo(void *buffer) { return buffer; }
static uint8_t bind_ok(void *binder, void *view) { (void)binder; (void)view; return 1; }
static void bind_test_ubo(void) {
    struct { void *data, *pad, *fallback; uint64_t off, len; } view =
        {draw_ubo, NULL, NULL, 0, sizeof(draw_ubo)};
    assert(repl_bind_ubo(NULL, &view));
}
static void *reload_options(void *unused) {
    (void)unused;
    struct ld_prismal_options o;
    ld_prismal_options_defaults(&o);
    o.show_normals = 1;
    ld_prismal_publish_scoped_opts(&o, NULL);
    ld_prismal_publish_scoped_opts(&o, NULL);
    return NULL;
}
static uint8_t bind_after_reload(void *self, const void *ctx, const void *entity, void *pass) {
    (void)self; (void)ctx; (void)entity; (void)pass;
    pthread_t reloader;
    assert(!pthread_create(&reloader, NULL, reload_options, NULL));
    assert(!pthread_join(reloader, NULL));
    bind_test_ubo();
    assert(!(read_u32(draw_ubo, 0x94u) & 4u));
    return 1;
}
static void test_reload_during_render(void) {
    _Alignas(16) uint8_t contents[0x200] = {0};
    struct ld_prismal_options o;
    ld_prismal_options_defaults(&o);
    o.show_normals = 0;
    ld_prismal_publish_scoped_opts(&o, NULL);
    g_prismal_glass_active = 1;
    g_orig_glass_contents_render = bind_after_reload;
    g_fn_devbuf_get_contents = map_ubo;
    g_orig_bind_ubo = bind_ok;
    assert(repl_glass_contents_render(contents, NULL, NULL, NULL));
    bind_test_ubo();
    assert(read_u32(draw_ubo, 0x94u) & 4u);
}


/* A normal folder must not consume the fallback installed for live desktop menus.
 * Producers can still seed it so the next popup does not lose its wallpaper. */
static void test_popup_compose_isolation(void) {
    int context = 1, other = 2, texture = 3, snap_tex = 4;
    struct { void *vt; int64_t strong, weak; } ctrl = {NULL, 1, 0};
    ld_sp_t wp = { &texture, (uint8_t *)&ctrl }, snap = { &snap_tex, NULL }, empty = {0};
    g_prismal_glass_active = 1;
    g_tls_in_glass_acquire = LD_GLASS_ACQUIRE_NATIVE;
    assert(ld_compose_resolve_wp(&context, &snap, &wp) == &wp);
    assert(ctrl.strong == 2); /* cache holds exactly one reference */
    assert(ld_compose_resolve_wp(&context, &snap, &empty) == &empty);
    g_tls_in_glass_acquire = LD_GLASS_ACQUIRE_FOLDER;
    assert(ld_compose_resolve_wp(&context, &snap, &empty) == &empty);
    g_prismal_no_downsample = 1;
    assert(ld_compose_should_upscale()); /* source isolation is not a quality change */
    g_tls_in_glass_acquire = LD_GLASS_ACQUIRE_LIVE_POPUP;
    const ld_sp_t *cached = ld_compose_resolve_wp(&context, &snap, &empty);
    assert(cached != &empty && cached->ptr == wp.ptr);
    assert(ld_compose_resolve_wp(&other, &snap, &empty) == &empty);
    assert(ld_compose_resolve_wp(&context, &empty, &empty) == &empty);
    assert(ld_compose_resolve_wp(&context, &snap, &wp) == &wp);
    g_tls_in_glass_acquire = LD_GLASS_ACQUIRE_OUTSIDE;
    assert(ld_compose_resolve_wp(&context, &snap, &empty) == &empty);
    assert(!ld_compose_should_upscale());
    assert(ctrl.strong == 2);
    ld_sp_release_shared(g_tls_cached_wp_tex.ctrl);
    assert(ctrl.strong == 1);
    g_tls_cached_wp_tex = (ld_sp_t){0};
    g_tls_cached_wp_ctx = NULL;
    g_prismal_glass_active = 0;
    g_prismal_no_downsample = 0;
}

int main(void) {
    test_popup_compose_isolation();
    assert(sizeof(g_prismal_os4_spv) > 0);
    assert((sizeof(g_prismal_os4_spv) & 3u) == 0);
    assert(g_prismal_os4_spv[0] == 0x07230203u);

    /* Test ld_prismal_fill_ubo preserves Impeller slots & injects v2.7.9 Prismal uniforms */
    uint8_t ubo[0x180];
    memset(ubo, 0, sizeof(ubo));
    ld_write_vec2(ubo, 0x00u, 100.0f, 200.0f);         /* uResolution */
    ld_write_vec3(ubo, 0x10u, 400.0f, 180.0f, 32.0f);  /* uGeoPxSize */
    ld_write_f32(ubo, 0x1cu, 24.0f);                   /* orig uShapeEdgePx */
    ld_write_f32(ubo, 0x7cu, 0.95f);                   /* uAlpha */
    ld_write_vec2(ubo, 0x80u, 1.0f / 2560.0f, 1.0f / 1600.0f); /* uInvResolution */
    ld_write_vec2(ubo, 0x88u, 3.0f, 3.0f);             /* uScale */
    ld_write_u32(ubo, 0x90u, 0u);                      /* uUseMaskTex */
    uint32_t cs = 1u;
    memcpy(ubo + 0x160u, &cs, 4);                      /* colorSpaceConvertMode */

    struct ld_prismal_options opts;
    ld_prismal_options_defaults(&opts);
    opts.continuous_corners = 1;
    opts.show_normals = 1;
    opts.backlit_enabled = 1;

    ld_prismal_fill_ubo(ubo, &opts, 3.0f, 1);

    /* Impeller fields untouched */
    assert(fabsf(read_f32(ubo, 0x00u) - 100.0f) < 1e-5f);
    assert(fabsf(read_f32(ubo, 0x10u) - 400.0f) < 1e-5f);
    assert(fabsf(read_f32(ubo, 0x14u) - 180.0f) < 1e-5f);
    assert(fabsf(read_f32(ubo, 0x18u) - 32.0f) < 1e-5f);
    assert(fabsf(read_f32(ubo, 0x7cu) - 0.95f) < 1e-5f);
    assert(read_u32(ubo, 0x160u) == 1u);

    /* orig_edge_px preserved at 0xac; parallax at 0xa8 */
    assert(fabsf(read_f32(ubo, 0xa8u) - 1.0f) < 1e-5f);
    assert(fabsf(read_f32(ubo, 0xacu) - 24.0f) < 1e-5f);

    /* refraction_inset and smin_smoothing match Miuix307PrismalMaterial (not density-scaled) */
    assert(fabsf(read_f32(ubo, 0x1cu) - 20.0f) < 1e-5f);
    assert(fabsf(read_f32(ubo, 0x20u) - 1.8f) < 1e-5f);

    /* PrismalRenderer.java u_lensRefractionPx = min((8*3*(1+0.55*1.3))*2*1.15*1.30*1.0, 180*0.85) = 123.0684 */
    assert(fabsf(read_f32(ubo, 0x48u) - 24.0f) < 1e-4f);
    assert(fabsf(read_f32(ubo, 0x4cu) - 123.0684f) < 1e-3f);

    /* Optics fields forwarded for unified bevel+dome Snell refraction */
    assert(fabsf(read_f32(ubo, 0x24u) - (float)opts.edge_falloff) < 1e-5f);
    assert(fabsf(read_f32(ubo, 0x28u) - (float)opts.ior) < 1e-5f);
    assert(fabsf(read_f32(ubo, 0x44u) - (float)opts.displacement_scale) < 1e-5f);
    assert(fabsf(read_f32(ubo, 0x108u) - (float)opts.lens_refraction) < 1e-5f);

    /* PrismalOs4InvariantShader Fresnel R0 at ior=1.55 */
    float exp_r0 = ((1.0f - 1.55f) / (1.0f + 1.55f)) * ((1.0f - 1.55f) / (1.0f + 1.55f));
    assert(fabsf(read_f32(ubo, 0x9cu) - exp_r0) < 1e-5f);

    /* flags bits: bit0=cont(1), bit1=blur>=0.5(2), bit2=show_normals(4), bit3=has_sharp(8) */
    assert(read_u32(ubo, 0x94u) == 15u);

    /* p_backlitParams (0x110..0x11c): widthPx, strength, side_start, side_span */
    assert(fabsf(read_f32(ubo, 0x110u) - 1.2f) < 1e-5f);
    assert(fabsf(read_f32(ubo, 0x114u) - 0.20f) < 1e-5f);
    assert(fabsf(read_f32(ubo, 0x118u) - 0.10f) < 1e-5f);
    assert(fabsf(read_f32(ubo, 0x11cu) - (0.19f + 0.60f * 0.34f)) < 1e-5f);

    /* blur=0 clears bit1 */
    opts.blur = 0.0;
    opts.continuous_corners = 0;
    opts.show_normals = 0;
    ld_prismal_fill_ubo(ubo, &opts, 3.0f, 1);
    assert(read_u32(ubo, 0x94u) == 8u);

    /* Cross-version dynamic resolver test: verify masked ADRP/ADD resolution with zero hints */
    uint32_t fake_text[256];
    memset(fake_text, 0x1fu, sizeof fake_text);
    /* Place BindUMaskTex at index 32 with a shifted ADRP page, and BindUBO at index 80 with shifted ADRP+ADD */
    memcpy(&fake_text[32], ld_pg_pat_bind_mask_tex, sizeof ld_pg_pat_bind_mask_tex);
    fake_text[32 + 7] = (ld_pg_pat_bind_mask_tex[7] & 0x9f00001fu) | 0x00123400u;
    memcpy(&fake_text[80], ld_pg_pat_bind_ubo, sizeof ld_pg_pat_bind_ubo);
    fake_text[80 + 4] = (ld_pg_pat_bind_ubo[4] & 0x9f00001fu) | 0x00456000u;
    fake_text[80 + 5] = (ld_pg_pat_bind_ubo[5] & 0xffc003ffu) | (0x321u << 10);

    struct ld_hyper_engine_info fake_eng;
    fake_eng.elf_base = (uintptr_t)fake_text;
    fake_eng.text_start = (uintptr_t)fake_text;
    fake_eng.text_end = (uintptr_t)(fake_text + 256);

    uintptr_t ubo_r = ld_he_resolve_unique(&fake_eng, 0, ld_pg_pat_bind_ubo, ld_pg_msk_bind_ubo, 8);
    assert(ubo_r == (uintptr_t)&fake_text[80]);
    uintptr_t mask_r = ld_he_resolve_near(&fake_eng, 0, ubo_r, 0x200u, 0x100u,
                                          ld_pg_pat_bind_mask_tex, ld_pg_msk_bind_mask_tex, 8);
    assert(mask_r == (uintptr_t)&fake_text[32]);

    (void)ld_soft_glass_corner_install;
    (void)ld_soft_glass_se_install;
    (void)ld_prismal_inotify_reload_cb;
    (void)ld_prismal_glass_install;
    (void)ld_prismal_current_blur_px;
    test_reload_during_render();
    puts("PASS prismal_glass_test");
    return 0;
}
