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
#include <time.h>
static int64_t test_monotonic_ns;
static int render_test_clock(clockid_t clk, struct timespec *ts) {
    if (clk != CLOCK_MONOTONIC || !test_monotonic_ns) return clock_gettime(clk, ts);
    ts->tv_sec = (time_t)(test_monotonic_ns / 1000000000LL);
    ts->tv_nsec = (long)(test_monotonic_ns % 1000000000LL);
    return 0;
}
#define clock_gettime render_test_clock
#include "prismal_glass.h"
#undef clock_gettime
#include "engine_region_attestation.h"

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
/* An ordinary draw must not calculate fade-specific entity/UBO state
 * while the very same published material snapshot has fade disabled. */
static int fade_enabled_expected;
static int fade_nested_depth;
static const float fade_inner_matrix[16] = {
    0.6f,0,0,0, 0,0.6f,0,0, 0,0,1,0, 25,35,0,1
};
static uint8_t fade_render_fixture(void *self, const void *ctx, const void *entity, void *pass) {
    (void)entity;
    assert(g_tls_is_small_icon);
    if (fade_enabled_expected) {
        float expected_tx = fade_nested_depth ? 25.0f : 100.0f;
        assert(g_tls_entity_tx == expected_tx);
        if (!fade_nested_depth) {
            fade_nested_depth++;
            assert(repl_glass_contents_render(self, ctx, fade_inner_matrix, pass));
            fade_nested_depth--;
            assert(g_tls_entity_tx == expected_tx);
        }
    } else {
        assert(g_tls_entity_tx == 0.0f && g_tls_entity_ty == 0.0f);
    }
    memset(draw_ubo, 0, sizeof draw_ubo);
    ld_write_vec2(draw_ubo, 0x00u, 17.0f, 19.0f);
    ld_write_vec3(draw_ubo, 0x10u, 160.0f, 160.0f, 30.0f);
    ld_write_f32(draw_ubo, 0x7cu, 0.75f);
    bind_test_ubo();
    assert(read_f32(draw_ubo, 0x7cu) == 0.75f);
    if (fade_enabled_expected) {
        assert(g_tls_ubo_orig_ox == 17.0f && g_tls_ubo_orig_oy == 19.0f);
    } else {
        assert(g_tls_ubo_orig_ox == 0.0f && g_tls_ubo_orig_oy == 0.0f);
    }
    return 1;
}

static void test_fade_work_is_scoped(void) {
    _Alignas(16) uint8_t contents[0x200] = {0};
    _Alignas(16) float matrix[16] = {
        0.8f,0,0,0, 0,0.8f,0,0, 0,0,1,0, 100,200,0,1
    };
    ld_write_vec2(contents, 0x1c8u, 160.0f, 160.0f);
    ld_write_vec4(contents, 0x1d8u, 0, 0, 60.0f, 60.0f);
    struct ld_prismal_options o;
    ld_prismal_options_defaults(&o);
    g_prismal_glass_active = 1;
    g_orig_glass_contents_render = fade_render_fixture;
    g_fn_devbuf_get_contents = map_ubo;
    g_orig_bind_ubo = bind_ok;
    for (int enabled = 0; enabled <= 1; ++enabled) {
        o.icon_return_fade = enabled;
        fade_enabled_expected = enabled;
        ld_prismal_publish_scoped_opts(&o, NULL);
        g_tls_entity_tx = 9.0f; g_tls_entity_ty = 10.0f;
        g_tls_ubo_orig_ox = 11.0f; g_tls_ubo_orig_oy = 12.0f;
        /* Keep the old fade detector disarmed; this tests state computation,
         * not a synthetic animation or changed visual calibration. */
        g_tls_fade_armed_until_ns = 0;
        for (int i = 0; i < LD_ICON_FADE_MAX; ++i) g_tls_icon_fades[i].active = 0;
        assert(repl_glass_contents_render(contents, NULL, matrix, NULL));
        assert(g_tls_entity_tx == 9.0f && g_tls_entity_ty == 10.0f);
        assert(g_tls_ubo_orig_ox == 11.0f && g_tls_ubo_orig_oy == 12.0f);
    }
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
    ld_glass_sampling_publish(1, 1, 1.0);
    g_tls_glass_sampling_policy = ld_glass_sampling_snapshot();
    assert(ld_compose_should_upscale()); /* source isolation is not a quality change */
    g_tls_in_glass_acquire = LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON;
    assert(ld_compose_resolve_wp(&context, &snap, &empty) == &empty);
    assert(!ld_compose_should_upscale());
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
    ld_glass_sampling_publish(0, 1, 1.0);
}

static float blur_scale;
static void record_blur_scale(ld_sp_t *out, void *ctx, const ld_sp_t *src,
                              ld_sp_t *opt, const void *cmd, float blur, float scale) {
    (void)out; (void)ctx; (void)src; (void)opt; (void)cmd; (void)blur;
    blur_scale = scale;
}

static void test_unverified_sampling_keeps_native_scale(void) {
    g_orig_make_base_blur = record_blur_scale;
    g_orig_make_reflect_blur = record_blur_scale;
    g_prismal_glass_active = 1;
    g_ld_compose_scale_verified = 0;
    g_ld_prismal_sampling_required = 1;
    g_ld_compose_sampling_capability = LD_SAMPLING_UNSUPPORTED;
    ld_glass_sampling_publish(1, 1, 0.5);
    /* Outside Acquire, a vendor blur may still execute. */
    g_tls_in_glass_acquire = LD_GLASS_ACQUIRE_OUTSIDE;
    repl_make_base_blur(NULL, NULL, NULL, NULL, NULL, 4.f, 0.25f);
    assert(blur_scale == 0.25f);
    /* Compose must not reinterpret unknown ABI scale as full resolution. */
    g_tls_in_glass_acquire = LD_GLASS_ACQUIRE_NATIVE;
    g_tls_glass_sampling_policy = ld_glass_sampling_snapshot();
    assert(ld_compose_sampling_scale(0.25f, 0) == 0.25f);
    assert(ld_compose_sampling_scale(0.75f, 0) == 0.75f);
    g_tls_in_glass_acquire = LD_GLASS_ACQUIRE_OUTSIDE;
    ld_glass_sampling_publish(0, 1, 1.0);
}

static float test_phone_motion_cap(float s) { return s > 0.25f ? 0.25f : s; }
static void test_phone_compose_only_sampling(void) {
    g_prismal_glass_active = 1;
    g_ld_prismal_sampling_required = 1;
    g_ld_compose_scale_verified = 1;
    g_ld_compose_sampling_capability = LD_SAMPLING_PHONE_COMPOSE_ONLY;
    ld_glass_sampling_publish(1, 1, 0.5);
    g_ld_phone_sampling_boot_policy = ld_glass_sampling_snapshot();
    g_ld_phone_compose_return_pc = 0x10000000u + LD_PHONE_COMPOSE_ACQUIRE_RETURN_VA;
    assert(ld_glass_sampling_override_supported());
    assert(!ld_glass_legacy_sampling_supported());
    g_tls_in_glass_acquire = LD_GLASS_ACQUIRE_NATIVE;
    g_tls_glass_sampling_policy = g_ld_phone_sampling_boot_policy & ~LD_SAMPLING_ICON_ENABLED;
    assert(ld_compose_sampling_scale(0.25f, g_ld_phone_compose_return_pc) == 0.5f);
    assert(ld_compose_sampling_scale(0.25f, g_ld_phone_compose_return_pc + 4) == 0.25f);
    assert(ld_compose_sampling_scale(0.75f, g_ld_phone_compose_return_pc) == 0.75f);
    g_scroll_motion_compose_cap_fn = test_phone_motion_cap;
    assert(ld_compose_sampling_scale(0.25f, g_ld_phone_compose_return_pc) == 0.5f);
    g_ld_compose_sampling_capability = LD_SAMPLING_PHONE_MOTION;
    assert(ld_glass_phone_sampling_profile());
    assert(ld_compose_sampling_scale(0.25f, g_ld_phone_compose_return_pc) == 0.25f);
    g_scroll_motion_compose_cap_fn = NULL;
    repl_make_base_blur(NULL, NULL, NULL, NULL, NULL, 4.f, 0.25f);
    assert(blur_scale == 0.25f);
    g_tls_in_glass_acquire = LD_GLASS_ACQUIRE_OUTSIDE;
    ld_glass_sampling_publish(1, 1, 0.75);
    assert(ld_glass_sampling_target(ld_glass_sampling_effective_snapshot()) == 0.5f);
    assert(ld_glass_sampling_effective_snapshot() & LD_SAMPLING_ICON_ENABLED);
    g_ld_compose_sampling_capability = LD_SAMPLING_PHONE_COMPOSE_ONLY;
    assert(!(ld_glass_sampling_effective_snapshot() & LD_SAMPLING_ICON_ENABLED));
    ld_glass_sampling_publish(0, 1, 1.0);
}
static void test_icon_sampling_quality(void) {
    g_orig_make_base_blur = record_blur_scale;
    g_orig_make_reflect_blur = record_blur_scale;
    g_ld_compose_scale_verified = 1;
    g_ld_compose_sampling_capability = LD_SAMPLING_SUPPORTED;
    g_prismal_glass_active = 1;
    const float targets[] = {0.25f, 0.5f, 0.75f, 1.f};
    for (unsigned t = 0; t < sizeof targets / sizeof targets[0]; ++t) {
        for (int enabled = 0; enabled <= 1; ++enabled) {
            ld_glass_sampling_publish(enabled, 1, targets[t]);
            for (int mode = LD_GLASS_ACQUIRE_OUTSIDE; mode <= LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON; ++mode) {
                g_tls_in_glass_acquire = mode;
                g_tls_glass_sampling_policy = ld_glass_sampling_snapshot();
                int exempt = mode == LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON;
                int compose_override = enabled && mode != LD_GLASS_ACQUIRE_OUTSIDE && !exempt;
                assert(ld_compose_should_upscale() == compose_override);
                assert(ld_compose_sampling_scale(0.25f, 0) == (compose_override ? targets[t] : 0.25f));
                repl_make_base_blur(NULL, NULL, NULL, NULL, NULL, 4.f, 0.25f);
                assert(blur_scale == (enabled && !exempt ? 1.f : 0.25f));
                repl_make_reflect_blur(NULL, NULL, NULL, NULL, NULL, 4.f, 2.f);
                assert(blur_scale == 2.f); /* real blur-radius adaptation is not the slider */
            }
        }
    }
    ld_glass_sampling_publish(1, 1, 0.5);
    g_tls_in_glass_acquire = LD_GLASS_ACQUIRE_NATIVE;
    g_tls_glass_sampling_policy = ld_glass_sampling_snapshot();
    g_ld_compose_scale_verified = 0;
    assert(ld_compose_sampling_scale(0.25f, 0) == 0.25f); /* unknown engine preserves native scale */
    g_ld_compose_scale_verified = 1;
    ld_glass_sampling_publish(1, 1, 0.75);
    ld_glass_sampling_initialize(1, 0, 1.0); /* late install must not reset live selection */
    assert(ld_glass_sampling_target(ld_glass_sampling_snapshot()) == 0.75f);
    assert(ld_compose_sampling_scale(0.25f, 0) == 0.5f); /* snapshot wins until Acquire returns */
    assert(ld_compose_sampling_scale(0.625f, 0) == 1.f); /* unverified vendor path keeps prior override */
    g_prismal_glass_active = 0;
    assert(ld_compose_sampling_scale(0.25f, 0) == 0.25f); /* partial renderer install preserves native scale */
    g_tls_in_glass_acquire = LD_GLASS_ACQUIRE_OUTSIDE;
    ld_glass_sampling_publish(0, 1, 1.0);
}

/* Actual render entry: driver reuses one pass address over multiple draws.
 * Static workspace zoom during an opening flight is not a home-return signal. */
static uint8_t sample_reused_pass(void *self,const void *ctx,const void *entity,void *pass) {
    (void)self;(void)ctx;(void)entity;(void)pass;
    memset(draw_ubo, 0, sizeof draw_ubo);
    ld_write_vec2(draw_ubo,0x00u,17,19);
    ld_write_vec3(draw_ubo,0x10u,160,160,30);
    ld_write_f32(draw_ubo,0x7cu,0.75f);
    bind_test_ubo();
    return 1;
}
static void test_reused_pass_and_app_open(void) {
    _Alignas(16) uint8_t contents[0x200] = {0};
    _Alignas(16) float matrix[16] = {0.8f,0,0,0, 0,0.8f,0,0, 0,0,1,0, 100,200,0,1};
    int pass, next;
    ld_write_vec2(contents,0x1c8u,160,160);
    ld_write_vec4(contents,0x1d8u,0,0,60,60);
    struct ld_prismal_options o;
    ld_prismal_options_defaults(&o);
    o.icon_return_fade=1;
    ld_prismal_publish_scoped_opts(&o,NULL);
    g_prismal_glass_active=1;
    g_orig_glass_contents_render=sample_reused_pass;
    g_fn_devbuf_get_contents=map_ubo;
    g_orig_bind_ubo=bind_ok;
    test_monotonic_ns=1000000000;
    assert(repl_glass_contents_render(contents,NULL,matrix,&pass));
    assert(g_tls_fade_frame_ns==test_monotonic_ns);
    test_monotonic_ns+=16700000; /* next 60 Hz frame; exactly same address */
    assert(repl_glass_contents_render(contents,NULL,matrix,&pass));
    assert(g_tls_fade_frame_ns==test_monotonic_ns);
    assert(!g_prismal_in_motion); /* do not change pass-based downsampling */
    /* A single fallback already started at this screen position: its age
     * must progress even if all subsequent frames share the pass address. */
    g_tls_icon_fades[0]=(struct ld_icon_fade){117.0f,219.0f,test_monotonic_ns,1};
    test_monotonic_ns+=60000000;
    assert(repl_glass_contents_render(contents,NULL,matrix,&pass));
    assert(fabsf(read_f32(draw_ubo,0x7cu)-0.375f)<1e-5f);
    test_monotonic_ns+=60000000;
    assert(repl_glass_contents_render(contents,NULL,matrix,&pass));
    assert(read_f32(draw_ubo,0x7cu)==0.75f);
    test_monotonic_ns+=300000000; /* genuinely new pass + workspace zoom on launch */
    assert(repl_glass_contents_render(contents,NULL,matrix,&next));
    assert(read_f32(draw_ubo,0x7cu)==0.75f);
    test_monotonic_ns=0;
}
static void test_icon_outline_pad_independent(void) {
    struct ld_prismal_options o;
    struct ld_prismal_baked_ubo b;
    ld_prismal_options_defaults(&o);
    o.outer_shadow_enabled=0; o.icon_outer_shadow_enabled=0;
    o.backlit_enabled=0; o.icon_backlit_enabled=1;
    o.backlit_strength=.5; o.backlit_width=1.5;
    ld_prismal_bake_ubo(&b,&o,3.f);
    assert(fabsf(b.icon_shadow_pad_dp-3.5f)<1e-5f);
    assert(read_f32(b.tail_icon,0x60u)==4.5f);
    assert(read_f32(b.tail_icon,0x64u)==.5f);
    assert(b.pad_dp==0);
    o.backlit_enabled=1; o.icon_backlit_enabled=0;
    ld_prismal_bake_ubo(&b,&o,3.f);
    assert(b.icon_shadow_pad_dp==0 && fabsf(b.pad_dp-3.5f)<1e-5f);
    o.icon_backlit_enabled=-1;
    ld_prismal_bake_ubo(&b,&o,3.f);
    assert(fabsf(b.icon_shadow_pad_dp-3.5f)<1e-5f);
    o.icon_outer_shadow_enabled=1; o.outer_shadow_a=128; o.outer_shadow_radius=4;
    o.outer_shadow_offset_y=-2; o.outer_shadow_light_follow=.75; o.icon_backlit_enabled=0;
    float sh=4.f*(2.f+.42f*.75f)+2.f+2.f;
    ld_prismal_bake_ubo(&b,&o,3.f);
    assert(fabsf(b.icon_shadow_pad_dp-sh)<1e-5f);
    o.icon_backlit_enabled=1; o.backlit_width=20;
    ld_prismal_bake_ubo(&b,&o,3.f);
    assert(fabsf(b.icon_shadow_pad_dp-22.f)<1e-5f);
}

/* The engine shares a ShaderFunctionVK across asynchronous and
 * synchronous pipeline creation. The native module must remain substituted
 * for the complete original Create and return to stock exactly once. */
static _Alignas(8) uint8_t pipe_fn[0x60],pipe_desc[2][0x100],pipe_node[2][0x40];
static pthread_mutex_t pipe_test_lock=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t pipe_test_cv=PTHREAD_COND_INITIALIZER;
static int pipe_entered[2],pipe_release[2];
static uint64_t pipe_read_module(void){uint64_t v;memcpy(&v,pipe_fn+0x48,8);return v;}
static void pipe_write64(void *p,unsigned offset,uint64_t v){memcpy((uint8_t*)p+offset,&v,8);}
static void *pipe_original(void *sret,const void *desc,const void *dev,const void *lib,int64_t category,const void *sampler){
    (void)desc;(void)dev;(void)lib;(void)sampler;
    unsigned n=(unsigned)category;
    pthread_mutex_lock(&pipe_test_lock);
    assert(pipe_read_module()==0xCAFEu);
    pipe_entered[n]=1;pthread_cond_broadcast(&pipe_test_cv);
    while(!pipe_release[n])pthread_cond_wait(&pipe_test_cv,&pipe_test_lock);
    /* A concurrent restoration must not replace the live custom module. */
    assert(pipe_read_module()==0xCAFEu);
    pthread_mutex_unlock(&pipe_test_lock);
    return sret;
}
static void *pipe_worker(void *arg){
    unsigned n=(unsigned)(uintptr_t)arg;
    return repl_pipeline_vk_create(NULL,pipe_desc[n],NULL,NULL,n,NULL);
}
static void test_pipeline_shared_module_serialization(void){
    memset(pipe_fn,0,sizeof pipe_fn);memset(pipe_desc,0,sizeof pipe_desc);memset(pipe_node,0,sizeof pipe_node);
    static const char name[]="mi_glass_v13_f16";
    pipe_fn[0x10]=(sizeof name-1)*2;memcpy(pipe_fn+0x11,name,sizeof name);
    pipe_write64(pipe_fn,0x30,0x1234);pipe_write64(pipe_fn,0x48,0xBEEFu);
    for(unsigned i=0;i<2;i++){
        pipe_write64(pipe_desc[i],0x30,(uintptr_t)pipe_node[i]);
        pipe_write64(pipe_node[i],0x28,(uintptr_t)pipe_fn);
        ld_write_u32(pipe_node[i],0x20,2);
        pipe_desc[i][0x74]=pipe_desc[i][0x84]=pipe_desc[i][0x94]=1;
    }
    g_prismal_vk_module=0xCAFEu;g_prismal_vk_device=0x1234;
    g_orig_pipeline_vk_create=pipe_original;g_prismal_glass_active=1;
    pthread_t a,b;
    assert(!pthread_create(&a,NULL,pipe_worker,(void*)0));
    pthread_mutex_lock(&pipe_test_lock);
    while(!pipe_entered[0])pthread_cond_wait(&pipe_test_cv,&pipe_test_lock);
    pthread_mutex_unlock(&pipe_test_lock);
    assert(!pthread_create(&b,NULL,pipe_worker,(void*)1));
    struct timespec until;clock_gettime(CLOCK_REALTIME,&until);
    until.tv_nsec+=200000000;
    if(until.tv_nsec>=1000000000){until.tv_sec++;until.tv_nsec-=1000000000;}
    pthread_mutex_lock(&pipe_test_lock);
    while(!pipe_entered[1]&&pthread_cond_timedwait(&pipe_test_cv,&pipe_test_lock,&until)==0){}
    /* With the intended serialization B cannot enter until A restored. */
    assert(!pipe_entered[1]);
    pipe_release[0]=1;pthread_cond_broadcast(&pipe_test_cv);pthread_mutex_unlock(&pipe_test_lock);
    assert(!pthread_join(a,NULL));
    pthread_mutex_lock(&pipe_test_lock);while(!pipe_entered[1])pthread_cond_wait(&pipe_test_cv,&pipe_test_lock);
    pipe_release[1]=1;pthread_cond_broadcast(&pipe_test_cv);pthread_mutex_unlock(&pipe_test_lock);
    assert(!pthread_join(b,NULL));
    assert(pipe_read_module()==0xBEEFu);
    for(unsigned i=0;i<2;i++)assert(pipe_desc[i][0x74]==1&&pipe_desc[i][0x84]==1&&pipe_desc[i][0x94]==1);
    g_prismal_vk_module=g_prismal_vk_device=0;
    g_prismal_glass_active=0;g_orig_pipeline_vk_create=NULL;
}
/* libc++ std::map traversal must ascend from left child to parent.
 * The native fragment stage can be the root, not only a right subtree. */
static void test_pipeline_fragment_tree(void){
    _Alignas(8) uint8_t desc[0x48]={0},nodes[4][0x38]={{0}},frag[0x50]={0};
    uintptr_t end=(uintptr_t)(desc+0x38),l=(uintptr_t)nodes[0],root=(uintptr_t)nodes[1],r=(uintptr_t)nodes[2],rl=(uintptr_t)nodes[3];
    pipe_write64(desc,0x30,l);
    pipe_write64(nodes[0],0x10,root);pipe_write64(nodes[1],0,l);pipe_write64(nodes[1],8,r);
    pipe_write64(nodes[1],0x10,end);pipe_write64(nodes[2],0x10,root);
    ld_write_u32(nodes[0],0x20,1);ld_write_u32(nodes[1],0x20,2);ld_write_u32(nodes[2],0x20,3);
    pipe_write64(nodes[1],0x28,(uintptr_t)frag);
    assert(ld_find_frag_shader_in_desc((uintptr_t)desc,NULL,NULL)==(uintptr_t)frag);
    /* Single-node fragment and successor in the minimum of a right subtree. */
    pipe_write64(desc,0x30,root);assert(ld_find_frag_shader_in_desc((uintptr_t)desc,NULL,NULL)==(uintptr_t)frag);
    pipe_write64(desc,0x30,l);ld_write_u32(nodes[1],0x20,1);
    pipe_write64(nodes[2],0,rl);pipe_write64(nodes[3],0x10,r);
    ld_write_u32(nodes[3],0x20,2);pipe_write64(nodes[3],0x28,(uintptr_t)frag);
    assert(ld_find_frag_shader_in_desc((uintptr_t)desc,NULL,NULL)==(uintptr_t)frag);
    ld_write_u32(nodes[3],0x20,1);assert(!ld_find_frag_shader_in_desc((uintptr_t)desc,NULL,NULL));
}
static int blur_destroy_shared,blur_destroy_ctrl;
static void blur_shared_destroy(void *ctrl){(void)ctrl;++blur_destroy_shared;}
static void blur_ctrl_destroy(void *ctrl){(void)ctrl;++blur_destroy_ctrl;}
static void test_empty_blur_releases_existing_output(void){
    void *vt[5]={0};vt[2]=(void*)(uintptr_t)blur_shared_destroy;vt[4]=(void*)(uintptr_t)blur_ctrl_destroy;
    struct {void **vt;int64_t shared,weak;} ctrl={vt,1,1};
    ld_sp_t out={.ptr=(void*)0x1000,.ctrl=(uint8_t*)&ctrl},ret={0};
    g_prismal_glass_active=1;
    g_orig_make_base_blur=NULL;g_orig_make_reflect_blur=NULL;
    repl_make_base_blur(&ret,NULL,NULL,&out,NULL,0.f,1.f);
    assert(!ret.ptr&&!ret.ctrl&&!out.ptr&&!out.ctrl&&ctrl.shared==0);
    out=(ld_sp_t){.ptr=(void*)0x1000,.ctrl=(uint8_t*)&ctrl};
    ctrl.weak=0;
    repl_make_reflect_blur(&ret,NULL,NULL,&out,NULL,0.f,1.f);
    assert(!ret.ptr&&!ret.ctrl&&!out.ptr&&!out.ctrl&&blur_destroy_shared==1&&blur_destroy_ctrl==1);
    g_prismal_glass_active=0;
}
static void test_distinct_blur_resolution(void){
    uintptr_t pair[2]={0},hits[3]={0x1000,0x2000,0x3000};
    assert(!ld_prismal_blur_pair(pair,hits,1)&&!pair[0]&&!pair[1]);
    assert(!ld_prismal_blur_pair(pair,hits,3)&&!pair[0]&&!pair[1]);
    assert(ld_prismal_blur_pair(pair,hits,2)&&pair[0]==hits[0]&&pair[1]==hits[1]);
    pair[0]=hits[1];pair[1]=0;
    assert(ld_prismal_blur_pair(pair,hits,2)&&pair[1]==hits[0]);
    pair[0]=0;pair[1]=hits[0];
    assert(ld_prismal_blur_pair(pair,hits,2)&&pair[0]==hits[1]);
    pair[0]=hits[2];pair[1]=0;
    assert(!ld_prismal_blur_pair(pair,hits,2)&&!pair[1]);
    pair[0]=pair[1]=hits[0];assert(!ld_prismal_blur_pair(pair,hits,2));
    pair[0]=pair[1]=0;hits[1]=hits[0];assert(!ld_prismal_blur_pair(pair,hits,2));
}
static void test_grouped_engine_attestation(void){
    static unsigned char bytes[6]={'a','b','c','a','b','c'};
    struct ld_hyper_engine_info eng={.elf_base=(uintptr_t)bytes,.text_start=(uintptr_t)bytes,.text_end=(uintptr_t)(bytes+sizeof bytes)};
    static const struct ld_engine_region regions[]={
        {"first",0,3,"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",1u},
        {"shared",3,3,"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",3u}
    };
    assert(ld_engine_regions_match(&eng,regions,2,1,"fixture"));
    assert(ld_engine_regions_match(&eng,regions,2,2,"fixture"));
    bytes[0]='x';
    assert(!ld_engine_regions_match(&eng,regions,2,1,"fixture"));
    assert(ld_engine_regions_match(&eng,regions,2,2,"fixture"));
    bytes[0]='a';bytes[3]='x';
    assert(!ld_engine_regions_match(&eng,regions,2,1,"fixture"));
    assert(!ld_engine_regions_match(&eng,regions,2,2,"fixture"));
    bytes[3]='a';assert(!ld_engine_regions_match(&eng,regions,2,4,"fixture"));
    assert(!ld_engine_region_hash_match(&eng,UINTPTR_MAX,3,regions[0].sha256));
}
int main(void) {
    test_reused_pass_and_app_open();
    test_popup_compose_isolation();
    test_unverified_sampling_keeps_native_scale();
    test_phone_compose_only_sampling();
    test_icon_sampling_quality();
    assert(ld_sampling_capability(0, 0, 0) == LD_SAMPLING_NOT_CHECKED);
    assert(ld_sampling_capability(1, 0, 0) == LD_SAMPLING_UNSUPPORTED);
    assert(ld_sampling_capability(1, 1, 0) == LD_SAMPLING_MATCHED_NOT_READY);
    assert(ld_sampling_capability(1, 1, 1) == LD_SAMPLING_SUPPORTED);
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
    test_icon_outline_pad_independent();
    test_fade_work_is_scoped();
    test_reload_during_render();
    test_pipeline_shared_module_serialization();
    test_pipeline_fragment_tree();
    test_empty_blur_releases_existing_output();
    test_distinct_blur_resolution();
    test_grouped_engine_attestation();
    puts("PASS prismal_glass_test");
    return 0;
}
