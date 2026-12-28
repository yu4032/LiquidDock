/* OS4 v2.7.9 Prismal Liquid Glass:
 * Replaces Impeller's MiGlassV13F16 fragment pipeline with the composed v2.7.9
 * Prismal optical shader, bypasses OS4 soft-glass backdrop tinting, provides both
 * sharp (unblurred) and optional Gaussian-blurred untinted backdrops, and injects
 * live GUI parameters (Page.Liquid*) straight into the UBO every draw.
 */
#ifndef LD_PRISMAL_GLASS_H
#define LD_PRISMAL_GLASS_H

#include <dlfcn.h>
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#ifdef __ANDROID__
#include <sys/system_properties.h>
#endif
#include "bootlog.h"
#include "grid_conf.h"
#include "glass_sampling_policy.h"
#include "ws_glass_motion.h"
#include "prismal_blur_resolve.h"
#include "preview_style.h"
#include "icon_exterior_clip.h"
#include "icon_shadow_diag.h"
static struct ld_icon_shadow_diag g_icon_shadow_diag;
#include "hyper_engine_resolver.h"
#include "phone_engine_sampling.h"
#include "native_api.h"
#include "prismal_os4_spv.h"
#include "soft_glass_se_spv.h"

#define LD_PRISMAL_MARKER \
    "/data/user_de/0/com.miui.home/files/liquiddock-prismal-glass"
#define LD_PRISMAL_CONF_PRIMARY \
    "/data/user/0/com.miui.home/files/liquiddock-native.conf"
#define LD_PRISMAL_CONF_EARLY \
    "/data/user_de/0/com.miui.home/files/liquiddock-native-early.conf"

/* 快速路径 hint vaddr；跨版本时自动通过 hyper_engine_resolver 全 .text 掩码扫描解析。 */
#define LD_HINT_MAKE_BASE_BLUR            0xc835b8u
#define LD_HINT_MAKE_REFLECT_BLUR         0xc83b58u
#define LD_HINT_MAKE_TINTED_FROM_BASE     0xc84188u
#define LD_HINT_COMPOSE_TEXTURES          0xc76290u
#define LD_HINT_GLASS_CONTENTS_RENDER     0xd69e00u
#define LD_HINT_BIND_U_MASK_TEX           0xd6c1b8u
#define LD_HINT_BIND_UBO                  0xd6c260u
#define LD_HINT_DEVICE_BUF_GET_CONTENTS   0xdec528u
#define LD_HINT_DEVICE_BUF_FLUSH          0xdec594u
#define LD_HINT_PIPELINE_VK_CREATE        0xdf6028u
#define LD_HINT_RENDER_PASS_SET_SCISSOR   0xe01148u
#define LD_HINT_CANVAS_SAVE_LAYER         0xc34d58u

static const uint32_t ld_pg_pat_make_blur[8] = {
    0x6dba23e9u, 0xf9000bfdu, 0xa90267feu, 0xa9035ff8u,
    0xa90457f6u, 0xa9054ff4u, 0xd10e03ffu, 0x1e204028u,
};
static const uint32_t ld_pg_pat_make_tinted[8] = {
    0xfc1b0fe8u, 0xf90007fdu, 0xa90167feu, 0xa9025ff8u,
    0xa90357f6u, 0xa9044ff4u, 0xd10d43ffu, 0xf9400048u,
};
static const uint32_t ld_pg_pat_compose_textures[8] = {
    0xa9ba7bfdu, 0xa9016ffcu, 0xa90267fau, 0xa9035ff8u,
    0xa90457f6u, 0xa9054ff4u, 0xd10d03ffu, 0xd53bd048u,
};
static const uint32_t ld_pg_pat_canvas_savelayer[8] = {
    0x6db733edu, 0x6d012bebu, 0x6d0223e9u, 0xa9037bfdu,
    0xa9046ffcu, 0xa90567fau, 0xa9065ff8u, 0xa90757f6u,
};
static const uint32_t ld_pg_pat_glass_render[16] = {
    0x6db63befu, 0x6d0133edu, 0x6d022bebu, 0x6d0323e9u,
    0xa9047bfdu, 0xa9056ffcu, 0xa90667fau, 0xa9075ff8u,
    0xa90857f6u, 0xa9094ff4u, 0xd11303ffu, 0xd53bd05bu,
    0xaa0303f3u, 0xaa0103f4u, 0xf9401768u, 0xaa0003f5u,
};
static const uint32_t ld_pg_pat_bind_mask_tex[8] = {
    0xd100c3ffu, 0xf9000bfeu, 0xa9024ff4u, 0x3dc00020u,
    0xa9007c3fu, 0xaa0203e6u, 0xf9400008u, 0xd0002163u,
};
static const uint32_t ld_pg_msk_bind_mask_tex[8] = {
    0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xffffffffu, 0xffffffffu, 0xffffffffu, 0x9f00001fu,
};
static const uint32_t ld_pg_pat_bind_ubo[8] = {
    0xd10143ffu, 0xf9001bfeu, 0xa9044ff4u, 0xad400420u,
    0xd0002163u, 0x910de063u, 0xa9007c3fu, 0xf9401028u,
};
static const uint32_t ld_pg_msk_bind_ubo[8] = {
    0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0x9f00001fu, 0xffc003ffu, 0xffffffffu, 0xffffffffu,
};
static const uint32_t ld_pg_pat_devbuf_get[8] = {
    0xd10503ffu, 0xf90093fdu, 0xa9134ffeu, 0xf9402008u,
    0xb5000248u, 0xaa0003f3u, 0xf0ff97c2u, 0x91366c42u,
};
static const uint32_t ld_pg_msk_devbuf_get[8] = {
    0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xffffffffu, 0xffffffffu, 0x9f00001fu, 0xffc003ffu,
};
static const uint32_t ld_pg_pat_devbuf_flush[8] = {
    0x39412008u, 0x37000668u, 0xd10543ffu, 0xf90093fdu,
    0xa91357feu, 0xa9144ff4u, 0x39404028u, 0x7100051fu,
};
static const uint32_t ld_pg_pat_pipeline_vk_create[8] = {
    0xfc190fe8u, 0xa9017bfdu, 0xa9026ffcu, 0xa90367fau,
    0xa9045ff8u, 0xa90557f6u, 0xa9064ff4u, 0xd11d43ffu,
};
static const uint32_t ld_pg_pat_set_scissor[8] = {
    0xd360fc28u, 0xd360fc49u, 0x37f800e2u, 0x36f80281u,
    0x12b0000au, 0x0b0a002bu, 0x6b02017fu, 0x5400010bu,
};

static volatile int g_prismal_glass_active __attribute__((used));
static volatile int g_soft_glass_se_active __attribute__((used));
static volatile int g_soft_glass_corner_active __attribute__((used));
static volatile int g_prismal_motion_downsample __attribute__((used)) = 1;
static volatile int g_prismal_icon_fixed_wallpaper __attribute__((used));

typedef struct {
    void *ptr;
    uint8_t *ctrl;
} ld_sp_t;

typedef struct {
    uint32_t sType;
    const void *pNext;
    uint32_t flags;
    size_t codeSize;
    const uint32_t *pCode;
} ld_vk_shader_module_ci_t;

typedef int32_t (*ld_vk_create_sm_fn)(uint64_t device, const ld_vk_shader_module_ci_t *ci,
                                      const void *alloc, uint64_t *out_module);

typedef struct {
    uint64_t offset;
    uint64_t length;
    uint8_t has_value;
    uint8_t pad[7];
} ld_opt_range_t;

static void *(*g_orig_pipeline_vk_create)(void *sret, const void *desc, const void *dev_holder,
                                          const void *lib, int64_t category, const void *sampler);
static void (*g_orig_make_base_blur)(ld_sp_t *sret, void *ctx, const ld_sp_t *src_tex,
                                     ld_sp_t *out_opt, const void *cmd_buf, float blur, float scale);
static void (*g_orig_make_reflect_blur)(ld_sp_t *sret, void *ctx, const ld_sp_t *src_tex,
                                        ld_sp_t *out_opt, const void *cmd_buf, float blur, float scale);
static void (*g_orig_make_tinted_from_base)(ld_sp_t *sret, void *ctx, const ld_sp_t *base_tex,
                                            const ld_sp_t *refract_tex, const void *tint_cfg,
                                            const void *size, const void *cmd_buf, float blur);
static uint8_t (*g_orig_glass_contents_render)(void *self, const void *ctx, const void *entity, void *pass);
static uint8_t (*g_orig_bind_mask_tex)(void *binder, ld_sp_t *tex_sp, void *sampler);
static uint8_t (*g_orig_bind_ubo)(void *binder, void *buffer_view);
static void (*g_orig_set_scissor)(void *pass, uint64_t lt, uint64_t rb);
static void *g_orig_compose_textures __attribute__((used));
static void *g_orig_canvas_savelayer __attribute__((used));

static uint8_t *(*g_fn_devbuf_get_contents)(void *dev_buf);
static void (*g_fn_devbuf_flush)(void *dev_buf, const ld_opt_range_t *opt_range);

static uint64_t g_prismal_vk_module;
static uint64_t g_prismal_vk_device;
/* ShaderLibraryVK returns a shared ShaderFunction. The async pipeline job
 * and synchronous RenderPass specialization both read its module inside
 * Create. Serialize the complete temporary substitution/restore transaction. */
static pthread_mutex_t g_prismal_pipeline_lock=PTHREAD_MUTEX_INITIALIZER;
static __thread unsigned g_prismal_pipeline_depth;

static pthread_mutex_t g_prismal_conf_lock = PTHREAD_MUTEX_INITIALIZER;
struct ld_prismal_baked_ubo {
    float scale[2];              /* 0x08..0x0f */
    uint8_t blk1[16];            /* 0x1c..0x2b: refraction_inset, smin, falloff, ior */
    uint8_t blk2[76];            /* 0x30..0x7b: lightPrimary .. dome */
    uint8_t blk3[20];            /* 0x98..0xab: fresnel, r0, lxy, parallax */
    uint8_t tail_norm[144];      /* 0xb0..0x13f (small_icon == 0) */
    uint8_t tail_icon[144];      /* 0xb0..0x13f (small_icon == 1) */
    float lens_raw;
    float pad_dp, icon_shadow_pad_dp, blur_dp, blur_px;
    uint32_t flags_base;         /* bit0 contCorners | bit1 useBlur | bit2 showNormals */
    float target_corner_px[8];   /* indexed by enum ld_glass_kind */
    int small_folder_corner_active;
    float small_folder_corner_px;
    int icon_return_fade;
};
/* All data needed by geometry, scoped blur and UBO binding, baked once
 * per config publication. Shared storage is accessed only under conf_lock. */
struct ld_prismal_snapshot {
    struct ld_prismal_baked_ubo scope[LD_GLASS_SCOPE_COUNT];
};
static struct ld_prismal_snapshot g_prismal_published;
static uint64_t g_prismal_generation;
static __thread struct ld_prismal_snapshot g_tls_prismal_snapshot;
static __thread uint64_t g_tls_prismal_generation;
static __thread unsigned g_tls_prismal_depth;
static volatile int g_prismal_in_motion __attribute__((used));
static __thread int g_tls_render_scope;
static __thread int g_tls_render_kind;
static __thread int g_tls_render_kind_known;

static volatile float g_prismal_lf_bg_off_2x1_x;
static volatile float g_prismal_lf_bg_off_2x1_y;
static volatile float g_prismal_lf_bg_off_2x2_x;
static volatile float g_prismal_lf_bg_off_2x2_y;
static volatile float g_prismal_lf_bg_off_1x2_x;
static volatile float g_prismal_lf_bg_off_1x2_y;
static volatile float g_prismal_lf_bg_off_4x2_x;
static volatile float g_prismal_lf_bg_off_4x2_y;
static volatile float g_prismal_wg_bg_off_2x2_x;
static volatile float g_prismal_wg_bg_off_2x2_y;
static volatile float g_prismal_wg_bg_off_4x2_x;
static volatile float g_prismal_wg_bg_off_4x2_y;
static volatile float g_prismal_wg_bg_off_4x4_x;
static volatile float g_prismal_wg_bg_off_4x4_y;

static inline void ld_prismal_set_large_folder_bg_offsets(double o2x1_x, double o2x1_y,
                                                          double o2x2_x, double o2x2_y,
                                                          double o1x2_x, double o1x2_y,
                                                          double o4x2_x, double o4x2_y)
{
    g_prismal_lf_bg_off_2x1_x = isfinite(o2x1_x) ? (float)o2x1_x : 0.0f;
    g_prismal_lf_bg_off_2x1_y = isfinite(o2x1_y) ? (float)o2x1_y : 0.0f;
    g_prismal_lf_bg_off_2x2_x = isfinite(o2x2_x) ? (float)o2x2_x : 0.0f;
    g_prismal_lf_bg_off_2x2_y = isfinite(o2x2_y) ? (float)o2x2_y : 0.0f;
    g_prismal_lf_bg_off_1x2_x = isfinite(o1x2_x) ? (float)o1x2_x : 0.0f;
    g_prismal_lf_bg_off_1x2_y = isfinite(o1x2_y) ? (float)o1x2_y : 0.0f;
    g_prismal_lf_bg_off_4x2_x = isfinite(o4x2_x) ? (float)o4x2_x : 0.0f;
    g_prismal_lf_bg_off_4x2_y = isfinite(o4x2_y) ? (float)o4x2_y : 0.0f;
}

static inline void ld_prismal_set_widget_bg_offsets(double o2x2_x, double o2x2_y,
                                                    double o4x2_x, double o4x2_y,
                                                    double o4x4_x, double o4x4_y)
{
    g_prismal_wg_bg_off_2x2_x = isfinite(o2x2_x) ? (float)o2x2_x : 0.0f;
    g_prismal_wg_bg_off_2x2_y = isfinite(o2x2_y) ? (float)o2x2_y : 0.0f;
    g_prismal_wg_bg_off_4x2_x = isfinite(o4x2_x) ? (float)o4x2_x : 0.0f;
    g_prismal_wg_bg_off_4x2_y = isfinite(o4x2_y) ? (float)o4x2_y : 0.0f;
    g_prismal_wg_bg_off_4x4_x = isfinite(o4x4_x) ? (float)o4x4_x : 0.0f;
    g_prismal_wg_bg_off_4x4_y = isfinite(o4x4_y) ? (float)o4x4_y : 0.0f;
}

static void (*g_scroll_motion_publish_fn)(int enabled, double scale);
static void (*g_scroll_motion_init_fn)(int enabled, double scale);
static float (*g_scroll_motion_compose_cap_fn)(float scale);
static int (*g_scroll_motion_remove_install_fn)(const struct native_api *api, const struct ld_hyper_engine_info *eng) __attribute__((unused));
static void (*g_scroll_motion_debug_acq_fn)(int is_scroll_tx, int ok) __attribute__((unused));

static void ld_prismal_maybe_reload_ns(int64_t now_ns);

static void ld_prismal_update_motion(void *pass)
{
    static __thread void *last_pass;
    static __thread int64_t last_frame_ns;
    static __thread int consec_fast;
    if (pass && pass == last_pass) return;
    last_pass = pass;

    struct timespec now = {0, 0};
    clock_gettime(CLOCK_MONOTONIC, &now);
    int64_t now_ns = (int64_t)now.tv_sec * 1000000000LL + (int64_t)now.tv_nsec;
    ld_prismal_maybe_reload_ns(now_ns);
    int64_t dt_ns = now_ns - last_frame_ns;
    if (last_frame_ns == 0) {
        last_frame_ns = now_ns;
        return;
    }
    if (dt_ns < 4000000LL) return; /* same frame (multiple RenderPasses within 4ms) */
    last_frame_ns = now_ns;
    if (dt_ns < 40000000LL) {
        if (consec_fast < 4) consec_fast++;
        if (consec_fast >= 2) {
            __atomic_store_n(&g_prismal_in_motion, 1, __ATOMIC_RELEASE);
        }
    } else if (dt_ns >= 80000000LL) {
        consec_fast = 0;
        __atomic_store_n(&g_prismal_in_motion, 0, __ATOMIC_RELEASE);
    }
}

static __thread uintptr_t g_tls_glass_contents;
static __thread int g_tls_bound_sharp_tex;
static __thread float g_tls_expand_pad_px;
static __thread float g_tls_entity_tx;
static __thread float g_tls_entity_ty;
static __thread float g_tls_ubo_orig_ox;
static __thread float g_tls_ubo_orig_oy;
static __thread int g_tls_is_small_icon;
static __thread int g_tls_icon_shadow_draw;
static __thread int g_tls_rf_flying_draw;
static __thread float g_tls_rf_fly_alpha;
static __thread float g_tls_rf_fly_cr;
static __thread void *g_tls_scissor_pass;
static __thread uint64_t g_tls_scissor_lt;
static __thread uint64_t g_tls_scissor_rb;
static __thread uintptr_t g_tls_scissor_cmd;
static uintptr_t g_icon_clip_engine_base;
static uintptr_t g_icon_clip_pass_vt_va __attribute__((unused)) = 0x119e938u;
static uintptr_t g_icon_clip_set_scissor_va __attribute__((unused)) = 0xe01148u;
static size_t g_icon_clip_scissor_cmd_off __attribute__((unused)) = 0x2d0u;
static size_t g_icon_clip_viewport_off __attribute__((unused)) = 0x1958u;

/* Raster-only fallback for an individual workspace icon reappearing after idle.
 * This is not the animation clock for an SF-owned moving bitmap. */
enum { LD_ICON_TRACK_MAX = 64, LD_ICON_FADE_MAX = 8 };
struct ld_icon_pos { float x, y; };
struct ld_icon_fade { float x, y; int64_t start_ns; int active; };
static __thread struct ld_icon_pos g_tls_prev_icons[LD_ICON_TRACK_MAX];
static __thread int g_tls_prev_icon_n;
static __thread struct ld_icon_pos g_tls_cur_icons[LD_ICON_TRACK_MAX];
static __thread int g_tls_cur_icon_n;
static __thread struct ld_icon_fade g_tls_icon_fades[LD_ICON_FADE_MAX];
static __thread int64_t g_tls_fade_frame_ns;
static __thread int64_t g_tls_fade_armed_until_ns;
static __thread int g_tls_fade_consec_frames;
static __thread int g_tls_fade_scroll_detected;

static void ld_prismal_fade_begin_frame(int64_t now_ns, int64_t dt_ns)
{
    if (dt_ns >= 80000000LL) {
        if (dt_ns >= 250000000LL) {
            /* Launcher just resumed from background / app: arm close-to-home fade detector. */
            g_tls_fade_armed_until_ns = now_ns + 1800000000LL;
        }
        g_tls_fade_consec_frames = 0;
        g_tls_prev_icon_n = 0;
        g_tls_cur_icon_n = 0;
        g_tls_fade_scroll_detected = 0;
        for (int i = 0; i < LD_ICON_FADE_MAX; i++) g_tls_icon_fades[i].active = 0;
    } else {
        if (g_tls_fade_consec_frames < 1000) g_tls_fade_consec_frames++;
        g_tls_prev_icon_n = g_tls_cur_icon_n;
        if (g_tls_prev_icon_n > 0) {
            memcpy(g_tls_prev_icons, g_tls_cur_icons,
                   (size_t)g_tls_prev_icon_n * sizeof(struct ld_icon_pos));
        }
        g_tls_cur_icon_n = 0;
        g_tls_fade_scroll_detected = 0;
    }
    g_tls_fade_frame_ns = now_ns;
}

static float ld_prismal_icon_return_fade(float sx, float sy)
{
    /* RenderPass addresses are pooled and can repeat across hundreds of ms on
     * 1383. Only enabled icon binds read the clock. Coalesce position history
     * in 4-ms buckets as before, but never key animation age to pass identity. */
    struct timespec ts;
    if (!isfinite(sx) || !isfinite(sy) || clock_gettime(CLOCK_MONOTONIC, &ts))
        return 1.0f;
    int64_t now_ns = (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
    if (now_ns <= 0 || now_ns < g_tls_fade_frame_ns) return 1.0f;
    int64_t dt_ns = now_ns - g_tls_fade_frame_ns;
    if (!g_tls_fade_frame_ns || dt_ns >= 4000000LL)
        ld_prismal_fade_begin_frame(now_ns, g_tls_fade_frame_ns ? dt_ns : 100000000LL);
    now_ns = g_tls_fade_frame_ns;

    if (g_tls_cur_icon_n < LD_ICON_TRACK_MAX) {
        g_tls_cur_icons[g_tls_cur_icon_n].x = sx;
        g_tls_cur_icons[g_tls_cur_icon_n].y = sy;
        g_tls_cur_icon_n++;
    }

    /* A zoomed workspace is also drawn while OPENING an app. Never apply
     * an idle + scale trigger (or its timer) to the whole icon grid. */
    /* 1. Continue an active per-icon fade matching this icon's position. */
    for (int i = 0; i < LD_ICON_FADE_MAX; i++) {
        if (!g_tls_icon_fades[i].active) continue;
        float dx = sx - g_tls_icon_fades[i].x;
        float dy = sy - g_tls_icon_fades[i].y;
        if (dx * dx + dy * dy <= 48.0f * 48.0f) {
            g_tls_icon_fades[i].x = sx;
            g_tls_icon_fades[i].y = sy;
            int64_t elapsed = now_ns - g_tls_icon_fades[i].start_ns;
            if (elapsed >= 120000000LL) {
                g_tls_icon_fades[i].active = 0;
                return 1.0f;
            }
            float phase = elapsed > 0 ? (float)elapsed / 120000000.0f : 0.0f;
            float a = phase * phase * (3.0f - 2.0f * phase);
            return a;
        }
    }

    /* Legacy one-shot idle/reappearance heuristic, only used when the
     * attested return source is unavailable. It does not prove an SF flight. */
    if (now_ns <= g_tls_fade_armed_until_ns &&
        !g_tls_fade_scroll_detected &&
        g_tls_fade_consec_frames >= 4 && g_tls_prev_icon_n >= 3) {
        float best_d2 = 1e9f;
        float best_dx = 0.0f;
        for (int i = 0; i < g_tls_prev_icon_n; i++) {
            float dx = sx - g_tls_prev_icons[i].x;
            float dy = sy - g_tls_prev_icons[i].y;
            float d2 = dx * dx + dy * dy;
            if (d2 < best_d2) {
                best_d2 = d2;
                best_dx = fabsf(dx);
            }
        }
        if (best_d2 <= 72.0f * 72.0f) {
            if (best_dx > 8.0f) g_tls_fade_scroll_detected = 1;
            return 1.0f;
        }
        /* The first admitted candidate consumes the arm below. */
        for (int i = 0; i < LD_ICON_FADE_MAX; i++) {
            if (!g_tls_icon_fades[i].active) {
                g_tls_icon_fades[i].x = sx;
                g_tls_icon_fades[i].y = sy;
                g_tls_icon_fades[i].start_ns = now_ns;
                g_tls_icon_fades[i].active = 1;
                g_tls_fade_armed_until_ns = 0;
                return 0.0f;
            }
        }
    }
    return 1.0f;
}

static void repl_set_scissor(void *pass, uint64_t lt, uint64_t rb)
{
    g_tls_scissor_pass = pass;
    g_tls_scissor_lt = lt;
    g_tls_scissor_rb = rb;
    g_tls_scissor_cmd = g_icon_clip_engine_base && pass ? ld_icon_clip_ptr(pass,g_icon_clip_scissor_cmd_off) : 0;
    if (g_orig_set_scissor) g_orig_set_scissor(pass, lt, rb);
}

static inline float ld_clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static float ld_prismal_get_density(void)
{
    static uint32_t cached_bits;
    uint32_t b = __atomic_load_n(&cached_bits, __ATOMIC_RELAXED);
    if (b) {
        float d = 0.0f;
        memcpy(&d, &b, sizeof d);
        if (d > 0.1f) return d;
    }
    float d = 2.75f;
#ifdef __ANDROID__
    char prop[92] = {0};
    int n = __system_property_get("ro.sf.lcd_density", prop);
    if (n <= 0) n = __system_property_get("persist.sys.miui_density", prop);
    if (n > 0) {
        long dpi = strtol(prop, NULL, 10);
        if (dpi >= 120 && dpi <= 960) d = (float)dpi / 160.0f;
    }
#endif
    memcpy(&b, &d, sizeof b);
    __atomic_store_n(&cached_bits, b, __ATOMIC_RELAXED);
    return d;
}

static inline void ld_write_f32(uint8_t *base, size_t off, float v) {
    memcpy(base + off, &v, 4);
}
static inline void ld_write_u32(uint8_t *base, size_t off, uint32_t v) {
    memcpy(base + off, &v, 4);
}
static inline void ld_write_vec2(uint8_t *base, size_t off, float x, float y) {
    ld_write_f32(base, off, x);
    ld_write_f32(base, off + 4u, y);
}
static inline void ld_write_vec3(uint8_t *base, size_t off, float x, float y, float z) {
    ld_write_f32(base, off, x);
    ld_write_f32(base, off + 4u, y);
    ld_write_f32(base, off + 8u, z);
}
static inline void ld_write_vec4(uint8_t *base, size_t off, float x, float y, float z, float w) {
    ld_write_f32(base, off, x);
    ld_write_f32(base, off + 4u, y);
    ld_write_f32(base, off + 8u, z);
    ld_write_f32(base, off + 12u, w);
}

static void ld_prismal_bake_ubo(struct ld_prismal_baked_ubo *out,
                                const struct ld_prismal_options *opt,
                                float density)
{
    memset(out, 0, sizeof *out);
    float d = density > 0.1f ? density : 2.75f;
    float pad_dp = 0.0f;
    if (opt->outer_shadow_enabled && opt->outer_shadow_radius > 0.0 && opt->outer_shadow_a > 0.0) {
        float sh = (float)opt->outer_shadow_radius * 2.0f + fabsf((float)opt->outer_shadow_offset_y) + 2.0f;
        if (sh > pad_dp) pad_dp = fminf(sh, 36.0f);
    }
    if (opt->backlit_enabled && opt->backlit_strength > 0.0 && opt->backlit_width > 0.0) {
        float st = (float)opt->backlit_width + 2.0f;
        if (st > pad_dp) pad_dp = fminf(st, 10.0f);
    }
    out->pad_dp = pad_dp;
    /* The icon pad is deliberately independent of the large-component cap.
     * The shader halo extends 2*radius plus its directional projection and
     * Y offset. Never emit a partially padded exterior icon shadow. */
    int icon_shadow_on = (opt->icon_outer_shadow_enabled >= 0)
        ? opt->icon_outer_shadow_enabled : opt->outer_shadow_enabled;
    int icon_backlit_on = (opt->icon_backlit_enabled >= 0)
        ? opt->icon_backlit_enabled : opt->backlit_enabled;
    if (icon_shadow_on && opt->outer_shadow_radius > 0.0 && opt->outer_shadow_a > 0.0) {
        out->icon_shadow_pad_dp = (float)(opt->outer_shadow_radius *
            (2.0 + 0.42 * ld_clampf((float)opt->outer_shadow_light_follow, 0.0f, 1.0f))
            + fabs(opt->outer_shadow_offset_y) + 2.0);
    }
    /* An exterior outline needs its own padding even with cast shadow off.
     * Use the same resolved icon override as the icon UBO below. */
    if (icon_backlit_on && opt->backlit_strength > 0.0 && opt->backlit_width > 0.0)
        out->icon_shadow_pad_dp = fmaxf(out->icon_shadow_pad_dp, (float)opt->backlit_width + 2.0f);
    out->blur_dp = (float)opt->blur;
    out->blur_px = fmaxf(0.0f, out->blur_dp * d);
    float ior = ld_clampf((float)opt->ior, 1.0f, 3.0f);
    float dome = ld_clampf((float)opt->dome, 0.0f, 2.0f);
    float htw_px = fmaxf(1.0f, (float)opt->htw * d);
    float refraction_height = htw_px * (1.0f + 0.55f * dome);
    float rel_bend = ld_clampf((1.0f - 1.0f / fmaxf(1.0f, ior)) / (1.0f - 1.0f / 1.55f), 0.0f, 1.5f);
    out->lens_raw = refraction_height * 2.0f * (float)opt->displacement_scale * (float)opt->lens_refraction * rel_bend;
    float lens_depth = opt->depth_effect > 0.0 ? ld_clampf((float)opt->depth_effect, 0.0f, 1.0f) : 0.0f;

    float lx = (float)opt->light_dir_x;
    float ly = (float)opt->light_dir_y;
    float l1_len = sqrtf(lx * lx + ly * ly + 1.45f * 1.45f);
    if (l1_len < 1e-6f) l1_len = 1.0f;

    float lx2 = lx + 1e-5f, ly2 = ly + 1e-5f;
    float l2_len = sqrtf(lx2 * lx2 + ly2 * ly2);
    float lxy_x = l2_len > 0.0f ? (lx2 / l2_len) : 0.0f;
    float lxy_y = l2_len > 0.0f ? (ly2 / l2_len) : 0.0f;

    float l3_len = sqrtf(lxy_x * lxy_x + lxy_y * lxy_y + 1.0f);
    if (l3_len < 1e-6f) l3_len = 1.0f;

    float ratio = (1.0f - ior) / (1.0f + ior);
    float r0 = ratio * ratio;

    float shadow_t = ld_clampf((float)opt->shadow_softness / 20.0f, 0.0f, 1.0f);
    float shadow_ext = 0.15f + (0.60f - 0.15f) * shadow_t;
    float blur_px = fmaxf(0.0f, (float)opt->blur * d);

    out->flags_base = (opt->continuous_corners ? 1u : 0u)
                    | ((blur_px >= 0.5f) ? 2u : 0u)
                    | (opt->show_normals ? 4u : 0u);
    out->scale[0] = (float)opt->backdrop_scale_x;
    out->scale[1] = (float)opt->backdrop_scale_y;

    /* blk1 covers 0x1c..0x2b (16 bytes) */
    ld_write_f32(out->blk1, 0x00u, fmaxf(0.0f, (float)opt->refraction_inset));
    ld_write_f32(out->blk1, 0x04u, fmaxf(0.0f, (float)opt->smin_smoothing));
    ld_write_f32(out->blk1, 0x08u, fmaxf(0.05f, (float)opt->edge_falloff));
    ld_write_f32(out->blk1, 0x0cu, ior);

    /* blk2 covers 0x30..0x7b (76 bytes) */
    ld_write_vec3(out->blk2, 0x00u, lx / l1_len, ly / l1_len, 1.45f / l1_len);
    ld_write_f32(out->blk2, 0x0cu, fmaxf(0.0f, (float)opt->thickness * d));
    ld_write_f32(out->blk2, 0x10u, (float)opt->normal_strength);
    ld_write_f32(out->blk2, 0x14u, (float)opt->displacement_scale);
    ld_write_f32(out->blk2, 0x18u, htw_px);
    ld_write_f32(out->blk2, 0x1cu, 0.0f); /* 0x4c lens_px overwritten per draw */
    ld_write_f32(out->blk2, 0x20u, lens_depth);
    ld_write_f32(out->blk2, 0x24u, fmaxf(0.0f, (float)opt->chromatic));
    ld_write_f32(out->blk2, 0x28u, (float)opt->dispersion_r);
    ld_write_f32(out->blk2, 0x2cu, (float)opt->dispersion_b);
    ld_write_vec4(out->blk2, 0x30u,
                  (float)opt->tint_r / 255.0f,
                  (float)opt->tint_g / 255.0f,
                  (float)opt->tint_b / 255.0f,
                  (float)opt->tint_a / 255.0f);
    ld_write_f32(out->blk2, 0x40u, (float)opt->vibrancy);
    ld_write_f32(out->blk2, 0x44u, (float)opt->brightness);
    ld_write_f32(out->blk2, 0x48u, dome);

    /* blk3 covers 0x98..0xab (20 bytes) */
    ld_write_f32(out->blk3, 0x00u, (float)opt->fresnel_reflect);
    ld_write_f32(out->blk3, 0x04u, r0);
    ld_write_vec2(out->blk3, 0x08u, lxy_x, lxy_y);
    ld_write_f32(out->blk3, 0x10u, (float)opt->parallax_scale);

    /* tail_norm covers 0xb0..0x13f (144 bytes) */
    uint8_t *tn = out->tail_norm;
    ld_write_vec3(tn, 0x00u, lxy_x / l3_len, lxy_y / l3_len, 1.0f / l3_len);
    ld_write_f32(tn, 0x0cu, fmaxf(0.0f, (float)opt->caustics));
    ld_write_vec4(tn, 0x10u,
                  (float)opt->os4_edge_width_px,
                  (float)opt->os4_reflect_offset_px,
                  (float)opt->os4_reflection_strength,
                  (float)opt->os4_reflection_lighten);
    ld_write_vec4(tn, 0x20u,
                  (float)opt->os4_directional_angle_range,
                  (float)opt->os4_directional_intensity,
                  (float)opt->os4_directional_opposite_intensity,
                  (float)opt->highlight_width);
    ld_write_vec4(tn, 0x30u,
                  (float)opt->base_r / 255.0f,
                  (float)opt->base_g / 255.0f,
                  (float)opt->base_b / 255.0f,
                  (float)opt->base_a / 255.0f);
    ld_write_vec4(tn, 0x40u,
                  (float)opt->shadow_r / 255.0f,
                  (float)opt->shadow_g / 255.0f,
                  (float)opt->shadow_b / 255.0f,
                  (float)opt->shadow_a / 255.0f);
    ld_write_vec4(tn, 0x50u, shadow_ext,
                  ld_clampf((float)opt->transmittance, 0.0f, 1.0f),
                  fmaxf(0.0f, (float)opt->lens_refraction), 0.0f);

    float backlit_ext = ld_clampf((float)opt->backlit_extent, 0.0f, 1.0f);
    float backlit_soft = ld_clampf((float)opt->backlit_softness, 0.05f, 2.0f);
    float side_start = (backlit_ext <= 0.0f) ? 2.0f : ld_clampf(0.65f - 0.55f * backlit_ext, 0.10f, 0.65f);
    float side_span = ld_clampf(0.19f + 0.60f * fminf(1.0f, backlit_soft * 0.5f), 0.12f, 0.78f);

    memcpy(out->tail_icon, tn, sizeof out->tail_icon);

    /* Non-small-icon tail */
    ld_write_vec4(tn, 0x60u,
                  (float)opt->backlit_width * d,
                  opt->backlit_enabled ? (float)opt->backlit_strength : 0.0f,
                  side_start, side_span);
    ld_write_vec4(tn, 0x70u,
                  (float)opt->outer_shadow_r / 255.0f,
                  (float)opt->outer_shadow_g / 255.0f,
                  (float)opt->outer_shadow_b / 255.0f,
                  opt->outer_shadow_enabled ? (float)opt->outer_shadow_a / 255.0f : 0.0f);
    ld_write_vec4(tn, 0x80u,
                  opt->outer_shadow_enabled ? (float)opt->outer_shadow_radius * d : 0.0f,
                  (float)opt->outer_shadow_offset_y * d,
                  ld_clampf((float)opt->outer_shadow_light_follow, 0.0f, 1.0f),
                  0.0f);

    /* Small-icon tail */
    uint8_t *ti = out->tail_icon;
    ld_write_vec4(ti, 0x60u,
                  (float)opt->backlit_width * d,
                  icon_backlit_on ? (float)opt->backlit_strength : 0.0f,
                  side_start, side_span);
    ld_write_vec4(ti, 0x70u,
                  (float)opt->outer_shadow_r / 255.0f,
                  (float)opt->outer_shadow_g / 255.0f,
                  (float)opt->outer_shadow_b / 255.0f,
                  icon_shadow_on ? (float)opt->outer_shadow_a / 255.0f : 0.0f);
    ld_write_vec4(ti, 0x80u,
                  icon_shadow_on ? (float)opt->outer_shadow_radius * d : 0.0f,
                  (float)opt->outer_shadow_offset_y * d,
                  ld_clampf((float)opt->outer_shadow_light_follow, 0.0f, 1.0f),
                  0.0f);

#ifdef LD_GLASS_SUPERELLIPSE_H
    double lf_2x1 = opt->large_folder_2x1_corner > 0.0
        ? opt->large_folder_2x1_corner : opt->large_folder_corner;
    if (lf_2x1 > 0.0) out->target_corner_px[LD_GLASS_KIND_LARGE_FOLDER_2X1] = (float)lf_2x1 * d;
    if (opt->large_folder_corner > 0.0) out->target_corner_px[LD_GLASS_KIND_LARGE_FOLDER] = (float)opt->large_folder_corner * d;
    if (opt->widget_corner > 0.0) out->target_corner_px[LD_GLASS_KIND_WIDGET] = (float)opt->widget_corner * d;
    if (opt->small_folder_corner > 0.0) {
        out->small_folder_corner_active = 1;
        out->small_folder_corner_px = (float)opt->small_folder_corner * d;
    }
#endif
    out->icon_return_fade = opt->icon_return_fade ? 1 : 0;
}

#include "icon_sf_return.h"

static void ld_prismal_publish_opts_locked(const struct ld_prismal_options *src,
                                           const struct ld_prismal_options *scopes)
{
    float d = ld_prismal_get_density();
    for (int s = 0; s < LD_GLASS_SCOPE_COUNT; ++s)
        ld_prismal_bake_ubo(&g_prismal_published.scope[s], scopes ? &scopes[s] : src, d);
    ld_rf_live_update(g_prismal_published.scope[LD_GLASS_SCOPE_ICON].icon_return_fade);
    ld_ws_glass_pause_publish(src->ws_allapps_pause_glass);
    __atomic_add_fetch(&g_prismal_generation, UINT64_C(1), __ATOMIC_RELEASE);
}

static inline void ld_prismal_publish_scoped_opts(const struct ld_prismal_options *global,
                                                  const struct ld_prismal_options *scopes)
{
    if (!global) return;
    pthread_mutex_lock(&g_prismal_conf_lock);
    ld_prismal_publish_opts_locked(global, scopes);
    pthread_mutex_unlock(&g_prismal_conf_lock);
}

/* The returned data belongs to this thread until the outermost leave.
 * Nested binds (including reentrant renders) see the exact material used
 * for geometry. Unchanged config: no mutex, copying, allocation or refcount. */
static inline const struct ld_prismal_snapshot *ld_prismal_snapshot_enter(void)
{
    if (g_tls_prismal_depth++ == 0) {
        uint64_t generation = __atomic_load_n(&g_prismal_generation, __ATOMIC_ACQUIRE);
        if (!generation || generation != g_tls_prismal_generation) {
            pthread_mutex_lock(&g_prismal_conf_lock);
            if (!__atomic_load_n(&g_prismal_generation, __ATOMIC_RELAXED)) {
                struct ld_prismal_options def;
                ld_prismal_options_defaults(&def);
                ld_prismal_publish_opts_locked(&def, NULL);
            }
            g_tls_prismal_snapshot = g_prismal_published;
            g_tls_prismal_generation = __atomic_load_n(&g_prismal_generation, __ATOMIC_RELAXED);
            pthread_mutex_unlock(&g_prismal_conf_lock);
        }
    }
    return &g_tls_prismal_snapshot;
}

static inline void ld_prismal_snapshot_leave(void)
{
    --g_tls_prismal_depth;
}

static void ld_prismal_maybe_reload_ns(int64_t now_ns)
{
    static pthread_mutex_t reload_lock = PTHREAD_MUTEX_INITIALIZER;
    static int64_t last_check_ns;
    static uint32_t last_inotify_gen;
    static time_t last_mtime;
    static long last_mtimensec;
    static off_t last_size;

    int inotify_on = (__atomic_load_n(&g_ld_conf_inotify_active, __ATOMIC_ACQUIRE) != 0u);
    uint32_t cur_gen = inotify_on ? __atomic_load_n(&g_ld_conf_inotify_gen, __ATOMIC_ACQUIRE) : 0u;
    if (inotify_on) {
        if (cur_gen == __atomic_load_n(&last_inotify_gen, __ATOMIC_RELAXED)) return;
    } else {
        int64_t prev_ns = __atomic_load_n(&last_check_ns, __ATOMIC_RELAXED);
        if (prev_ns != 0 && (now_ns - prev_ns) < 500000000LL) return;
    }

    if (pthread_mutex_trylock(&reload_lock) != 0) return;
    if (inotify_on) {
        __atomic_store_n(&last_inotify_gen, cur_gen, __ATOMIC_RELAXED);
    } else {
        __atomic_store_n(&last_check_ns, now_ns, __ATOMIC_RELAXED);
    }

    struct stat st;
    const char *path = LD_PRISMAL_CONF_PRIMARY;
    if (stat(path, &st) != 0) {
        path = LD_PRISMAL_CONF_EARLY;
        if (stat(path, &st) != 0) {
            pthread_mutex_unlock(&reload_lock);
            return;
        }
    }
    if (st.st_mtime != last_mtime || st.st_mtim.tv_nsec != last_mtimensec || st.st_size != last_size) {
        struct ld_grid_conf conf;
        if (ld_grid_conf_parse_file(path, &conf)) {
            pthread_mutex_lock(&g_prismal_conf_lock);
            ld_prismal_publish_opts_locked(&conf.prismal, conf.prismal_scopes);
            ld_glass_sampling_publish(conf.prismal.disable_stationary_downsample,
                 conf.prismal.icon_downsample, conf.prismal.stationary_sampling_scale);
            if (g_scroll_motion_publish_fn)
                g_scroll_motion_publish_fn(conf.prismal.scroll_sampling_cap,
                                           conf.prismal.scroll_sampling_scale);
            pthread_mutex_unlock(&g_prismal_conf_lock);
            __atomic_store_n(&g_home_options.prismal.disable_stationary_downsample,
                             conf.prismal.disable_stationary_downsample ? 1 : 0,
                             __ATOMIC_RELEASE);
            __atomic_store_n(&g_prismal_motion_downsample,
                             conf.prismal.motion_downsample ? 1 : 0,
                             __ATOMIC_RELEASE);
            __atomic_store_n(&g_prismal_icon_fixed_wallpaper,
                             conf.prismal.icon_fixed_wallpaper ? 1 : 0,
                             __ATOMIC_RELEASE);
#ifdef LD_GLASS_SUPERELLIPSE_H
            g_ld_gse_large_folder_corner = (float)conf.large_folder_corner;
            g_ld_gse_large_folder_2x1_corner = (float)conf.large_folder_2x1_corner;
            g_ld_gse_widget_corner = (float)conf.prismal.widget_corner;
#endif
            g_home_options.large_folder_2x1_bg_offset_x = conf.large_folder_2x1_bg_offset_x;
            g_home_options.large_folder_2x1_bg_offset_y = conf.large_folder_2x1_bg_offset_y;
            g_home_options.large_folder_2x2_bg_offset_x = conf.large_folder_2x2_bg_offset_x;
            g_home_options.large_folder_2x2_bg_offset_y = conf.large_folder_2x2_bg_offset_y;
            g_home_options.large_folder_1x2_bg_offset_x = conf.large_folder_1x2_bg_offset_x;
            g_home_options.large_folder_1x2_bg_offset_y = conf.large_folder_1x2_bg_offset_y;
            g_home_options.large_folder_4x2_bg_offset_x = conf.large_folder_4x2_bg_offset_x;
            g_home_options.large_folder_4x2_bg_offset_y = conf.large_folder_4x2_bg_offset_y;
            ld_prismal_set_large_folder_bg_offsets(
                conf.large_folder_2x1_bg_offset_x, conf.large_folder_2x1_bg_offset_y,
                conf.large_folder_2x2_bg_offset_x, conf.large_folder_2x2_bg_offset_y,
                conf.large_folder_1x2_bg_offset_x, conf.large_folder_1x2_bg_offset_y,
                conf.large_folder_4x2_bg_offset_x, conf.large_folder_4x2_bg_offset_y);
            ld_prismal_set_widget_bg_offsets(
                conf.widget_2x2_bg_offset_x, conf.widget_2x2_bg_offset_y,
                conf.widget_4x2_bg_offset_x, conf.widget_4x2_bg_offset_y,
                conf.widget_4x4_bg_offset_x, conf.widget_4x4_bg_offset_y);
#ifdef LIQUIDDOCK_WIDGET_DARK_MODE_H
            ld_wdm_set_enabled(conf.widget_force_dark_mode);
#endif
            if (g_icon_glass_radius_installed && conf.glass_icon_corner > 0.0 &&
                fabs(conf.glass_icon_corner - g_home_options.glass_icon_corner) > 0.05) {
                g_home_options.glass_icon_corner = conf.glass_icon_corner;
#ifdef LD_ICON_GLASS_H
                ld_icon_mark_refresh_needed(1u);
#else
                __atomic_store_n(&g_dock_size_dirty, 1u, __ATOMIC_RELEASE);
#endif
            }
#ifdef LD_OS4_GLASS_GATES_H
            g_widget_enforced_radius_override = conf.prismal.widget_corner > 0.0 ? conf.prismal.widget_corner : 0.0;
            __atomic_store_n(&g_os4_recents_blur_percent,
                    (uint32_t)(conf.recents_blur_percent >= 0 && conf.recents_blur_percent <= 100 ? conf.recents_blur_percent : 100),
                    __ATOMIC_RELEASE);
            __atomic_store_n(&g_os4_allapps_blur_percent,
                    (uint32_t)(conf.allapps_blur_percent >= 0 && conf.allapps_blur_percent <= 100 ? conf.allapps_blur_percent : 100),
                    __ATOMIC_RELEASE);
            __atomic_store_n(&g_os4_ws_allapps_blur_percent,
                    (uint32_t)(conf.ws_allapps_blur_percent >= 0 && conf.ws_allapps_blur_percent <= 100 ? conf.ws_allapps_blur_percent : 100),
                    __ATOMIC_RELEASE);
            __atomic_store_n(&g_os4_folder_blur_percent,
                    (uint32_t)(conf.folder_blur_percent >= 0 && conf.folder_blur_percent <= 100 ? conf.folder_blur_percent : 100),
                    __ATOMIC_RELEASE);
            __atomic_store_n(&g_os4_shortcut_blur_percent,
                    (uint32_t)(conf.shortcut_blur_percent >= 0 && conf.shortcut_blur_percent <= 100 ? conf.shortcut_blur_percent : 100),
                    __ATOMIC_RELEASE);
            __atomic_store_n(&g_os4_shortcut_popup_glass_enabled,
                    conf.shortcut_popup_glass ? 1u : 0u, __ATOMIC_RELEASE);
            __atomic_store_n(&g_os4_shortcut_popup_dark_mode,
                    conf.shortcut_popup_dark_mode ? 1u : 0u, __ATOMIC_RELEASE);
#endif
            last_mtime = st.st_mtime;
            last_mtimensec = st.st_mtim.tv_nsec;
            last_size = st.st_size;
        }
    }
    pthread_mutex_unlock(&reload_lock);
}

static void ld_prismal_inotify_reload_cb(void)
{
    ld_prismal_maybe_reload_ns(0);
}

static inline float ld_prismal_current_blur_px_for_scope(int scope)
{
    if (scope < 0 || scope >= LD_GLASS_SCOPE_COUNT) scope = LD_GLASS_SCOPE_GLOBAL;
    const struct ld_prismal_snapshot *snapshot = ld_prismal_snapshot_enter();
    float v = snapshot->scope[scope].blur_px;
    ld_prismal_snapshot_leave();
    return v;
}

static inline float ld_prismal_current_blur_px(void)
{
    return ld_prismal_current_blur_px_for_scope(LD_GLASS_SCOPE_GLOBAL);
}

#ifdef LD_GLASS_SUPERELLIPSE_H
static inline int ld_prismal_scope_for_kind(enum ld_glass_kind kind)
{
    switch (kind) {
    case LD_GLASS_KIND_DOCK:
        return LD_GLASS_SCOPE_DOCK;
    case LD_GLASS_KIND_SMALL_ICON:
        return LD_GLASS_SCOPE_ICON;
    case LD_GLASS_KIND_LARGE_FOLDER:
    case LD_GLASS_KIND_LARGE_FOLDER_2X1:
        return LD_GLASS_SCOPE_LARGE_FOLDER;
    case LD_GLASS_KIND_WIDGET:
    case LD_GLASS_KIND_CIRCULAR:
        return LD_GLASS_SCOPE_WIDGET;
    case LD_GLASS_KIND_POPUP:
        return LD_GLASS_SCOPE_POPUP;
    default:
        return LD_GLASS_SCOPE_GLOBAL;
    }
}
#endif

static inline void ld_sp_add_shared(uint8_t *ctrl)
{
    if (ctrl) {
        __atomic_fetch_add((int64_t *)(ctrl + 8), 1, __ATOMIC_RELAXED);
    }
}

static inline void ld_sp_release_shared(uint8_t *ctrl)
{
    if (!ctrl) return;
    if (__atomic_fetch_sub((int64_t *)(ctrl + 8), 1, __ATOMIC_ACQ_REL) == 0) {
        void **vt = *(void ***)ctrl;
        ((void (*)(void *))vt[2])(ctrl);
        if (__atomic_fetch_sub((int64_t *)(ctrl + 16), 1, __ATOMIC_ACQ_REL) == 0) {
            ((void (*)(void *))vt[4])(ctrl);
        }
    }
}

#ifdef LD_ICON_SF_RENDERER_H
#include "drawer_parent_capture.h"
#include "drawer_parent_pass_reuse.h"
/* The native operation provenance installer is later in native_entry.c.
 * Keep the callback optional so partial attestation cannot change drawing. */
static int (*g_prismal_drawer_replay_query)(void*,uintptr_t);
static int g_prismal_drawer_capture_ready;
static inline int ld_prismal_drawer_live_draw(void){
    struct ld_gse_draw_kind *d=g_ld_gse_draw_kind;
    return __atomic_load_n(&g_prismal_drawer_capture_ready,__ATOMIC_ACQUIRE)&&
        !__atomic_load_n(&g_ws_is_laptop_mode,__ATOMIC_ACQUIRE)&&
        !__atomic_load_n(&g_prismal_icon_fixed_wallpaper,__ATOMIC_ACQUIRE)&&
        g_home_options.glass_enabled&&g_home_options.glass_icons&&
        d&&d->known&&d->kind==LD_GLASS_KIND_SMALL_ICON&&d->icon_identity==1&&
        d->drawer_identity==1&&g_ld_icon_rect_witness&&g_ld_icon_rect_witness->canvas==d->canvas;
}
static inline int ld_prismal_drawer_live_context(void *ctx){
    return ctx&&ld_prismal_drawer_live_draw()&&
        ld_drawer_parent_ptr(g_ld_gse_draw_kind->canvas,0)==ctx;
}
#include "drawer_cache_route.h"
static void ld_prismal_drawer_after_save(void *canvas){
    if(__atomic_load_n(&g_prismal_drawer_capture_ready,__ATOMIC_ACQUIRE))
        (void)ld_drawer_parent_after(canvas);
}
static void ld_prismal_drawer_after_restore(void *canvas){
    if(__atomic_load_n(&g_prismal_drawer_capture_ready,__ATOMIC_ACQUIRE))
        ld_drawer_parent_restore(canvas);
}
#endif

#if defined(LD_PREVIEW_LATTICE_H) && defined(LD_GLASS_SUPERELLIPSE_H)
static inline float ld_preview_baked_float(const uint8_t *p,unsigned off) {
    float v;memcpy(&v,p+off,sizeof v);return v;
}
static inline int ld_prismal_write_preview_style(uint8_t *ubo,
         const struct ld_prismal_baked_ubo *icon,float child_px,float ref_px,float density,
         uint32_t *flags) {
    if(!icon)return 0;
    float dome=ld_preview_style_clamp(ld_preview_baked_float(icon->blk2,0x48u),0,2);
    struct ld_preview_icon_material m={
        .radius=(float)g_home_options.glass_icon_corner*density,
        .edge=ld_preview_baked_float(icon->tail_icon,0x10u),
        .highlight=ld_preview_baked_float(icon->tail_icon,0x2cu),
        .lens=icon->lens_raw,
        .reach=ld_preview_baked_float(icon->blk2,0x18u)*(1.0f+.55f*dome),
        .front=ld_preview_baked_float(icon->tail_icon,0x24u),
        .opposite=ld_preview_baked_float(icon->tail_icon,0x28u),
        .outline=ld_preview_baked_float(icon->tail_icon,0x60u),
        .backlit=ld_preview_baked_float(icon->tail_icon,0x64u),
        .lx=ld_preview_baked_float(icon->blk3,0x08u),
        .ly=ld_preview_baked_float(icon->blk3,0x0cu),
        .shadow_radius=ld_preview_baked_float(icon->tail_icon,0x80u),
        .shadow_offset=ld_preview_baked_float(icon->tail_icon,0x84u),
        .shadow_follow=ld_preview_baked_float(icon->tail_icon,0x88u),
        .shadow_rgba={ld_preview_baked_float(icon->tail_icon,0x70u),
                      ld_preview_baked_float(icon->tail_icon,0x74u),
                      ld_preview_baked_float(icon->tail_icon,0x78u),
                      ld_preview_baked_float(icon->tail_icon,0x7cu)},
        .continuous=(icon->flags_base&1u)!=0};
    struct ld_preview_icon_style style;
    if(!ld_preview_style_make(child_px,ref_px,&m,&style))return 0;
    _Static_assert(0x164u+sizeof style==0x180u,"child style within original UBO");
    memcpy(ubo+0x164u,&style,sizeof style);
    if(m.continuous)*flags|=LD_PREVIEW_STYLE_CONTINUOUS;
    return 1;
}
#endif

static void ld_prismal_fill_ubo_baked(uint8_t *ubo, const struct ld_prismal_baked_ubo *b,
                                      float density, int has_sharp_tex,
                                      int known_kind, int has_known_kind,
                                      int is_small_icon)
{
    float gx = 0.0f, gy = 0.0f, gz = 0.0f, orig_edge_px = 18.0f;
    memcpy(&gx, ubo + 0x10u, 4);
    memcpy(&gy, ubo + 0x14u, 4);
    memcpy(&gz, ubo + 0x18u, 4);
    memcpy(&orig_edge_px, ubo + 0x1cu, 4);
    if (!(orig_edge_px > 0.0f && orig_edge_px < 2000.0f)) orig_edge_px = 18.0f;

    float d = density > 0.1f ? density : 2.75f;
    float pad_px = g_tls_expand_pad_px > 0.0f ? g_tls_expand_pad_px : 0.0f;
    float eff_gx = fmaxf(gx - 2.0f * pad_px, 2.0f);
    float eff_gy = fmaxf(gy - 2.0f * pad_px, 2.0f);
    float min_glass_dim = (eff_gx > 1.0f && eff_gy > 1.0f) ? fminf(eff_gx, eff_gy) : 100.0f;
    float max_glass_dim = (eff_gx > 1.0f && eff_gy > 1.0f) ? fmaxf(eff_gx, eff_gy) : 100.0f;
#ifdef LD_GLASS_SUPERELLIPSE_H
    enum ld_glass_kind kind = has_known_kind ? (enum ld_glass_kind)known_kind : g_ld_gse_tls_kind;
    if (!has_known_kind && !g_ld_gse_tls_kind_known && kind == LD_GLASS_KIND_NONE) {
        kind = ld_gse_classify_rect(eff_gx / d, eff_gy / d, gz / d, gz / d, 0,
                                    g_ld_gse_widget_corner);
    }
    float target_corner_px = 0.0f;
    if ((int)kind >= 0 && (int)kind < 8) {
        target_corner_px = b->target_corner_px[(int)kind];
    }
    if (kind == LD_GLASS_KIND_SMALL_ICON && b->small_folder_corner_active &&
        min_glass_dim >= 80.0f && max_glass_dim <= 340.0f && fabsf(eff_gx - eff_gy) < 12.0f) {
        target_corner_px = b->small_folder_corner_px;
    }
    if (target_corner_px > 0.0f &&
        !(kind == LD_GLASS_KIND_WIDGET && gz >= min_glass_dim * 0.45f)) {
        float cr_px = fminf(target_corner_px, min_glass_dim * 0.5f);
        ld_write_f32(ubo, 0x18u, cr_px);
    }
#else
    (void)known_kind;
    (void)has_known_kind;
    (void)min_glass_dim;
    (void)max_glass_dim;
    (void)d;
#endif
    if (g_tls_rf_flying_draw) {
        float cr_px = fminf(fmaxf(g_tls_rf_fly_cr, 1.0f), min_glass_dim * 0.5f);
        ld_write_f32(ubo, 0x18u, cr_px);
    }
    (void)gz;

    float lens_px = ld_clampf(b->lens_raw, 0.0f, fmaxf(4.0f, min_glass_dim * 0.85f));
    uint32_t flags = b->flags_base
                   | (has_sharp_tex ? 8u : 0u)
                   | ((__atomic_load_n(&g_prismal_motion_downsample, __ATOMIC_RELAXED) &&
                       __atomic_load_n(&g_prismal_in_motion, __ATOMIC_RELAXED)) ? 16u : 0u);

    memcpy(ubo + 0x08u, b->scale, sizeof b->scale);
    memcpy(ubo + 0x1cu, b->blk1, sizeof b->blk1);
    memcpy(ubo + 0x30u, b->blk2, sizeof b->blk2);
    ld_write_f32(ubo, 0x4cu, lens_px);

    if (g_tls_rf_flying_draw) {
        ld_write_f32(ubo, 0x7cu, ld_clampf(g_tls_rf_fly_alpha, 0.0f, 1.0f));
    } else if (is_small_icon && b->icon_return_fade) {
        float fade_a=1.0f;
#ifdef LD_ICON_SF_RENDERER_H
        if (ld_rf_renderer_ready() && ld_rf_source_ready()) {
            /* A verified SF session owns the decision. Missing evidence
             * retains the ordinary alpha, never the idle/reappearance guess. */
            struct ld_gse_draw_kind *draw=g_ld_gse_draw_kind;
            if (draw && draw->rf_match && draw->rf_identity==1 &&
                kind==LD_GLASS_KIND_SMALL_ICON) {
                if (!draw->rf_decided) {
                    draw->rf_alpha=ld_rf_draw_alpha();
                    draw->rf_decided=1;
                }
                fade_a=draw->rf_alpha;
            }
        } else
#endif
        {
            fade_a=ld_prismal_icon_return_fade(
                g_tls_ubo_orig_ox + g_tls_entity_tx,
                g_tls_ubo_orig_oy + g_tls_entity_ty);
        }
        if (fade_a < 0.999f) {
            float cur_alpha = 1.0f;
            memcpy(&cur_alpha, ubo + 0x7cu, sizeof cur_alpha);
            if (!isfinite(cur_alpha)) cur_alpha = 1.0f;
            ld_write_f32(ubo, 0x7cu, cur_alpha * ld_clampf(fade_a, 0.0f, 1.0f));
        }
    }
#if defined(LD_PREVIEW_LATTICE_H) && defined(LD_GLASS_SUPERELLIPSE_H)
    /* A real linked parent draw and a complete current occupied child
     * lattice are necessary. The grid is a uniform extension to this
     * parent's existing pass, never a second capture or a child filter. */
    if (ld_gse_preview_active() && g_home_options.glass_enabled &&
        g_home_options.glass_icons && g_home_options.large_folder_glass &&
        !is_small_icon && (kind==LD_GLASS_KIND_LARGE_FOLDER||kind==LD_GLASS_KIND_LARGE_FOLDER_2X1)) {
        const struct ld_gse_draw_kind *draw=g_ld_gse_draw_kind;
        if (draw && draw->known && (draw->kind==LD_GLASS_KIND_LARGE_FOLDER||draw->kind==LD_GLASS_KIND_LARGE_FOLDER_2X1) &&
            draw->folder.seen && draw->folder.model>0) {
            const float *rect=draw->folder.observed_rect;
            float rw=rect[2]-rect[0],rh=rect[3]-rect[1];
            int moving=0;
#ifdef LD_FOLDER_SWIPE_PAGE_H
            uint64_t until=__atomic_load_n(&g_fsp_clip_until_ms,__ATOMIC_ACQUIRE);
            moving=until && __atomic_load_n(&g_fsp_clip_folder_id,__ATOMIC_RELAXED)==draw->folder.model &&
                ld_fsp_now_ms()<=until;
#endif
#ifdef LD_PREVIEW_MOTION_H
            /* Legacy clip lease bounds stock RenderStack; once exact motion is
             * enabled it cannot override actual submitted settled state. */
            if(__atomic_load_n(&g_preview_motion_enabled,__ATOMIC_ACQUIRE))moving=ld_preview_motion_is_tracked(draw->folder.model);
#endif
            struct ld_preview_lattice l;
            struct ld_preview_mini mini={0};
            float ref_dp=0;
            int status=0, pose=0, have_lattice=0;
            if (!(isfinite(rw)&&isfinite(rh)&&rw>1.f&&rh>1.f&&
                       eff_gx>1.f&&eff_gy>1.f&&
                       fabsf(eff_gx*rh-eff_gy*rw)<=.035f*eff_gy*rw)) status=2;
#ifdef LD_PREVIEW_MOTION_H
            if(!status && __atomic_load_n(&g_preview_motion_enabled,__ATOMIC_ACQUIRE)) {
                struct ld_preview_motion_item item;
                enum ld_preview_motion_status m=ld_preview_clone_lookup(draw->folder.filter,draw->folder.model,&item);
                if(m==LD_PREVIEW_MOTION_VALID) {
                    /* This geometry+alpha belongs to the actual operation clone,
                     * not a newer UI page or gesture target. */
                    if(fabs(rw-item.fw)<=.75 && fabs(rh-item.fh)<=.75) {
                        l=item.lattice;mini=item.mini;ref_dp=item.reference_dp;pose=1;have_lattice=1;
                    } else status=2;
                } else if(m==LD_PREVIEW_MOTION_INVALID)status=1;
            }
#endif
            if(!status&&!have_lattice) {
                if(moving) status=1; /* Unknown scene: do not show a stale page. */
#ifdef LD_PREVIEW_REFERENCE_DP
                else if (!ld_preview_lattice_get_full(draw->folder.model,rw,rh,&l,&ref_dp,&mini)) status=3;
#else
                else if (!ld_preview_lattice_get(draw->folder.model,rw,rh,&l)) status=3;
#endif
                else have_lattice=1;
            }
            if(!status&&have_lattice) {
#ifdef LD_ICON_SF_RENDERER_H
                if (ld_rf_flying_in_root() &&
                    g_rf_root_draw->flight.folder_id == draw->folder.model &&
                    g_rf_root_draw->flight.item_id > 0) {
                    uint32_t hide_bit = ld_preview_lattice_child_bit(
                        g_rf_root_draw->flight.folder_id, g_rf_root_draw->flight.item_id, &l);
                    if (hide_bit) l.mask &= ~hide_bit;
                }
#endif
                if (!l.mask && !mini.mask) {
                    status = 1;
                } else {
                    _Static_assert(sizeof(struct ld_preview_lattice)==32u,"Preview UBO ABI");
                    /* The material snapshot entered by BindUBO already includes
                     * ICON and parent scopes from the same config generation.
                     * Child geometry comes from the verified parent lattice; no
                     * guessed normal icon size or parent-size ratio. */
                    const struct ld_prismal_baked_ubo *icon=g_tls_prismal_depth?
                        &g_tls_prismal_snapshot.scope[LD_GLASS_SCOPE_ICON]:NULL;
                    float child_px=fminf(l.size[0]*eff_gx,l.size[1]*eff_gy);
                    float ref_px=0.0f;
#ifdef LD_PREVIEW_REFERENCE_DP
                    if(isfinite(ref_dp)&&ref_dp>=5&&ref_dp<=256) {
                        /* GridConfig is the unscaled launcher icon baseline.
                         * Workspace dimensions are later multiplied by this ratio
                         * (non-Dock branch), and native glass adds twice its
                         * size offset to the background's width/height. */
                        ref_px=ld_preview_style_reference_px(ref_dp,d,
                            g_home_options.icon_size_enabled,g_home_options.icon_size_percent,
#ifdef LD_ICON_GLASS_H
                            ld_icon_glass_effective_offset());
#else
                            (float)g_home_options.glass_icon_size);
#endif
                    }
#else
                    (void)ref_dp;
#endif
                    if(ld_prismal_write_preview_style(ubo,icon,child_px,ref_px,d,&flags)) {
                        uint32_t packed[8];
                        if(l.mask && mini.mask && ld_preview_pack_compact(&l,&mini,packed)) {
                            memcpy(ubo+0x140u,packed,sizeof packed);flags|=256u;
                        } else if(l.mask) {
                            memcpy(ubo+0x140u,&l,sizeof l);
                        }
                        if(l.mask) { flags|=32u|(pose?128u:0u);status=4; }
                        else status=1;
                    } else status=5;
                }
            }
            if (g_home_options.debug_logging) {
                static __thread int64_t last_model[8];
                static __thread int last_status[8];
                static unsigned reports;
                unsigned i=(unsigned)draw->folder.model&7u;
                if ((last_model[i]!=draw->folder.model || last_status[i]!=status) &&
                    __atomic_load_n(&reports,__ATOMIC_RELAXED)<64u) {
                    last_model[i]=draw->folder.model;last_status[i]=status;
                    if (__atomic_fetch_add(&reports,1u,__ATOMIC_RELAXED)<64u)
                        ld_blog("preview grid UBO model=%lld status=%d cells=%u mask=%08x motion=%d mini=%x",
                            (long long)draw->folder.model,status,status==4?(l.dims&0xffffu):0,
                            status==4?l.mask:0,pose,status==4&&(flags&256u)?mini.mask:0);
                }
            }
        }
    }
#endif
    ld_write_u32(ubo, 0x94u, flags);
    memcpy(ubo + 0x98u, b->blk3, sizeof b->blk3);
    ld_write_f32(ubo, 0xacu, orig_edge_px);
    int icon_tail = is_small_icon;
#ifdef LD_GLASS_SUPERELLIPSE_H
    icon_tail |= has_known_kind && known_kind == LD_GLASS_KIND_SMALL_ICON;
#endif
    memcpy(ubo + 0xb0u, icon_tail ? b->tail_icon : b->tail_norm, 144u);
    if (icon_tail && !g_tls_icon_shadow_draw) {
        /* The same render invocation must have admitted the complete quad.
         * A tight/unknown clip retains the original in-quad contour. */
        ld_write_f32(ubo, 0x12cu, 0.0f);
        ld_write_f32(ubo, 0x130u, 0.0f);
    }
    ld_write_f32(ubo, 0x13cu, pad_px);
}

__attribute__((used)) static void ld_prismal_fill_ubo(uint8_t *ubo, const struct ld_prismal_options *opt,
                                float density, int has_sharp_tex)
{
    struct ld_prismal_baked_ubo b;
    ld_prismal_bake_ubo(&b, opt, density);
    ld_prismal_fill_ubo_baked(ubo, &b, density, has_sharp_tex, 0, 0, g_tls_is_small_icon);
}

/* A positively tagged ShaderMask saveLayer must never be elided.
 * Capture the current parent using the native resolve path, but do not
 * modify what the child layer draws or the stock shader mask itself. */
__attribute__((used)) static int ld_drawer_before_save_layer(void *canvas,uintptr_t caller){
#ifdef LD_ICON_SF_RENDERER_H
    int (*query)(void*,uintptr_t)=__atomic_load_n(&g_prismal_drawer_replay_query,__ATOMIC_ACQUIRE);
    if(!query||!query(canvas,caller))return 0;
    if(__atomic_load_n(&g_prismal_drawer_capture_ready,__ATOMIC_ACQUIRE)&&
       g_ld_icon_rect_witness&&g_ld_icon_rect_witness->canvas==canvas&&
       !__atomic_load_n(&g_ws_is_laptop_mode,__ATOMIC_ACQUIRE)&&
       g_home_options.glass_enabled&&g_home_options.glass_icons&&
       __atomic_load_n(&g_prismal_glass_active,__ATOMIC_ACQUIRE))
        (void)ld_drawer_parent_begin(canvas);
    return 1;
#else
    (void)canvas;(void)caller;return 0;
#endif
}

/* SaveLayer's promotion flags and paint byte offsets are a native ABI,
 * not a size-only promise. Unknown engines keep their stock layer. */
static int g_ld_savelayer_elision_verified;
__attribute__((used)) static int ld_should_elide_icon_savelayer(
    const void *paint, const void *bounds_opt, const void *backdrop, int bounds_prom, int can_elide)
{
    if (!__atomic_load_n(&g_ld_savelayer_elision_verified, __ATOMIC_ACQUIRE)) return 0;
    if (backdrop != NULL || !paint || !bounds_opt) return 0;
    if (can_elide && bounds_prom != 2) return 0;
    if (!__atomic_load_n(&g_prismal_glass_active, __ATOMIC_RELAXED)) return 0;
    const uint8_t *p = (const uint8_t *)paint;
    if (p[0x3cu] != 3u || p[0x3du] != 0u || (p[0x8cu] & 1u) != 0u) return 0;
    if (*(void *const *)(p + 0x20u) != NULL || *(void *const *)(p + 0x18u) != NULL) return 0;
    float alpha = 1.0f;
    memcpy(&alpha, p + 0x0cu, sizeof alpha);
    if (!(alpha >= 0.99f)) return 0;

    const uint8_t *bo = (const uint8_t *)bounds_opt;
    if (bo[16] == 0u) return 0;
    float r[4];
    memcpy(r, bo, sizeof r);
    if (!isfinite(r[0]) || !isfinite(r[1]) || !isfinite(r[2]) || !isfinite(r[3])) return 0;
    float w = fabsf(r[2] - r[0]);
    float h = fabsf(r[3] - r[1]);
    /* Match 1x1 icon EntityPass Clip SaveLayer (58.1dp..85.3dp or 167px square; never 2x2 folder/widget). */
    int is_icon_dp = (w >= 40.0f && w <= 110.0f && h >= 40.0f && h <= 110.0f && fabsf(w - h) <= 10.0f);
    int is_icon_px = (w >= 120.0f && w <= 210.0f && h >= 120.0f && h <= 210.0f && fabsf(w - h) <= 12.0f);
    if (!is_icon_dp && !is_icon_px) return 0;
#ifdef LD_GLASS_SUPERELLIPSE_H
    /* The raw bounds can be local dp OR pixels. A recorded 2x2 folder
     * (e.g. 183dp, including its drag/edit scale) overlaps the 120..210px
     * icon range. Never remove a layer if either interpretation can be
     * a known large folder; preserve isolation rather than guess the unit. */
    float density = ld_prismal_get_density();
    if (ld_gse_matches_recorded_large_folder(w, h) ||
        (density > 0.1f && ld_gse_matches_recorded_large_folder(w / density, h / density))) {
        if (g_home_options.debug_logging) {
            static unsigned preserved_logs;
            if (__atomic_fetch_add(&preserved_logs, 1u, __ATOMIC_RELAXED) < 16u)
                ld_blog("prismal SaveLayer preserved folder-compatible bounds: %.1fx%.1f",
                        (double)w, (double)h);
        }
        return 0;
    }
#endif

    static volatile unsigned elided_logs;
    if (__atomic_fetch_add(&elided_logs, 1u, __ATOMIC_RELAXED) < 6u) {
        ld_blog("prismal SaveLayer elided 1x1 icon EntityPass Clip: wh=%.1fx%.1f prom=%d can=%d",
                (double)w, (double)h, bounds_prom, can_elide);
    }
    return 1;
}

#if defined(__aarch64__)
__attribute__((naked)) static void repl_canvas_savelayer(void)
{
    __asm__ volatile(
        "cbnz x3, 1f\n"
        "stp x29, x30, [sp, #-0x60]!\n"
        "stp x0, x1, [sp, #0x10]\n"
        "stp x2, x3, [sp, #0x20]\n"
        "stp x4, x5, [sp, #0x30]\n"
        "stp x6, x7, [sp, #0x40]\n"
        "mov x1, x30\n"
        "bl ld_drawer_before_save_layer\n"
        "cbnz w0, 2f\n"
        "ldp x0, x1, [sp, #0x10]\n"
        "ldp x2, x3, [sp, #0x20]\n"
        "ldp x4, x5, [sp, #0x30]\n"
        "ldp x6, x7, [sp, #0x40]\n"
        "mov x0, x1\n"
        "mov x1, x2\n"
        "mov x2, x3\n"
        "mov w3, w4\n"
        "mov w4, w6\n"
        "bl ld_should_elide_icon_savelayer\n"
        "mov w9, w0\n"
        "b 3f\n"
        "2: mov w9, wzr\n"
        "3:\n"
        "ldp x0, x1, [sp, #0x10]\n"
        "ldp x2, x3, [sp, #0x20]\n"
        "ldp x4, x5, [sp, #0x30]\n"
        "ldp x6, x7, [sp, #0x40]\n"
        "ldp x29, x30, [sp], #0x60\n"
        "cbz w9, 1f\n"
        "mov w4, #0\n"
        "mov w6, #1\n"
        "1:\n"
        "adrp x16, g_orig_canvas_savelayer\n"
        "ldr x16, [x16, :lo12:g_orig_canvas_savelayer]\n"
        "br x16\n"
    );
}

#endif /* __aarch64__: SaveLayer trampoline */

static __thread ld_sp_t g_tls_cached_wp_tex;
static __thread void *g_tls_cached_wp_ctx;

static int g_ld_compose_scale_verified;
static uintptr_t g_ld_phone_compose_return_pc;

static int ld_compose_should_upscale(void)
{
#ifdef LD_ICON_SF_RENDERER_H
    /* Drawer source and sampling quality are independent. The icon
     * optimization may request native quarter-res without using wallpaper-only cache. */
    if(ld_prismal_drawer_live_draw()&&(ld_glass_sampling_current()&LD_SAMPLING_ICON_ENABLED))return 0;
#endif
    return g_tls_in_glass_acquire &&
           g_tls_in_glass_acquire != LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON &&
           g_tls_in_glass_acquire != LD_GLASS_ACQUIRE_SCROLL_SHARED &&
           (ld_glass_sampling_current() & LD_SAMPLING_OVERRIDE_ENABLED);
}

/* Target 1383 ComposeTextures: s0 is stored at +0x54 and used to
 * scale the 2D output texture dimensions at +0x320. Other arguments
 * (Acquire s0, MakeBlur s1) are not this spatial multiplier. */
__attribute__((used)) static float ld_compose_sampling_scale(float vendor, uintptr_t caller)
{
    if(g_tls_ws_icon_capture_sample)++g_tls_ws_icon_capture_sample->compose;
    if (!ld_compose_should_upscale()) return vendor;
    /* An unsupported engine must not expand a quarter-resolution texture
     * to full resolution. Only the attested native sampling path is mutable. */
    if (!__atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE) ||
        !__atomic_load_n(&g_ld_compose_scale_verified, __ATOMIC_ACQUIRE) ||
        !ld_glass_sampling_override_supported()) return vendor;
    if (ld_glass_phone_sampling_profile()) {
        /* Only the attested Acquire call; ExecuteBlur retains native scale.
         * The motion callback lowers scale only inside a private key transaction. */
        uintptr_t expected = __atomic_load_n(&g_ld_phone_compose_return_pc, __ATOMIC_ACQUIRE);
        if (!expected || caller!=expected || vendor!=0.25f) return vendor;
        float target=ld_glass_sampling_target(ld_glass_sampling_current());
        float (*cap)(float)=__atomic_load_n(&g_scroll_motion_compose_cap_fn,__ATOMIC_ACQUIRE);
        if(ld_glass_phone_motion_ready()&&cap) target=cap(target);
        static unsigned reports;
        if(__atomic_fetch_add(&reports,1u,__ATOMIC_RELAXED)<8u)
            ld_blog("phone Compose sampling %.2f->%.2f",(double)vendor,(double)target);
        return target;
    }
    if (vendor != 0.25f) return 1.0f; /* retain legacy behavior on the verified ABI */
    float s = ld_glass_sampling_target(ld_glass_sampling_current());
    float (*cap_fn)(float) = __atomic_load_n(&g_scroll_motion_compose_cap_fn, __ATOMIC_ACQUIRE);
    if (cap_fn) s = cap_fn(s);
    return s;
}

/* Remember a native wallpaper input, but only an explicitly identified live
 * popup may consume the fallback. Ordinary folders, icons, and other glass
 * must use the inputs the engine selected, even within the same ContentContext.
 * Note: in ComposeTextures, x0 is stack-allocated sret; x7 is ContentContext*. */
__attribute__((used)) static const ld_sp_t *ld_compose_resolve_wp(void *ctx, const ld_sp_t *snap, const ld_sp_t *wp)
{
    if (!g_tls_in_glass_acquire) return wp;
#ifdef LD_GLASS_SUPERELLIPSE_H
    if (g_tls_in_glass_acquire == LD_GLASS_ACQUIRE_FOLDER && g_home_options.debug_logging)
        ld_gse_note_folder_compose((uintptr_t)ctx, snap && snap->ptr, wp && wp->ptr);
#endif
    if (wp && wp->ptr) {
        if (wp->ptr != g_tls_cached_wp_tex.ptr || ctx != g_tls_cached_wp_ctx) {
            ld_sp_t old = g_tls_cached_wp_tex;
            g_tls_cached_wp_tex = *wp;
            g_tls_cached_wp_ctx = ctx;
            ld_sp_add_shared(g_tls_cached_wp_tex.ctrl);
            ld_sp_release_shared(old.ctrl);
        }
        return wp;
    }
    if (g_tls_in_glass_acquire == LD_GLASS_ACQUIRE_LIVE_POPUP &&
        ctx && ctx == g_tls_cached_wp_ctx && snap && snap->ptr && g_tls_cached_wp_tex.ptr) {
        return &g_tls_cached_wp_tex;
    }
    return wp;
}

struct ld_prismal_compose_sources { const ld_sp_t *snap;const float *origin; };
__attribute__((used)) static const ld_sp_t *ld_prismal_compose_sources(
        void *ctx,const ld_sp_t *snap,const ld_sp_t *wp,const float *crop,const float *origin,
        struct ld_prismal_compose_sources *out,uintptr_t caller){
    out->snap=snap;out->origin=origin;
#if defined(LD_ICON_SF_RENDERER_H) && defined(LD_GSE_ICON_IDENTITY)
    struct ld_gse_draw_kind *draw=g_ld_gse_draw_kind;
    /* A skipped native resolve must never feed an unfinished child texture
     * to Compose. Complete the already-attested transaction even if a live
     * settings publication arrived between EndPass and Compose. */
    int reuse=ld_drawer_pass_reuse_compose(ctx,crop,caller),parent=0,root=0;
    if(reuse){
        struct ld_drawer_parent_key_tx *tx=g_tls_ld_drawer_parent_keys.tx;
        if(reuse>0&&tx)parent=ld_drawer_parent_remap(tx->canvas,ctx,snap,wp,crop,&out->snap,&out->origin);
        if(!parent&&!ld_drawer_pass_recover_current()){
            static const ld_sp_t empty={0};out->snap=&empty;return &empty;
        }
    }
    if(!parent&&caller==g_ld_drawer_parent_engine_base+0xc46ef8u&&
       g_tls_in_glass_acquire==LD_GLASS_ACQUIRE_NATIVE&&
       draw&&ld_prismal_drawer_live_context(ctx)){
        parent=ld_drawer_parent_remap(draw->canvas,ctx,snap,wp,crop,&out->snap,&out->origin);
        root=parent?0:ld_drawer_root_observe_compose(draw->canvas,ctx,snap,crop);
    }
    if((parent||root)&&g_home_options.debug_logging){
        static __thread uint64_t last;
        struct timespec now;
        if(!clock_gettime(CLOCK_MONOTONIC,&now)){
            uint64_t ms=(uint64_t)now.tv_sec*1000u+now.tv_nsec/1000000u;
            if(ms-last>=500u){last=ms;ld_blog("drawer glass live capture source=%s",parent?"mask-parent":"direct-root");}
        }
    }
#else
    (void)crop;(void)caller;
#endif
    return ld_compose_resolve_wp(ctx,snap,wp);
}

#if defined(__aarch64__)
__attribute__((naked)) static void repl_compose_textures(void)
{
    __asm__ volatile(
        "stp x29, x30, [sp, #-0x80]!\n"
        "mov x29, sp\n"
        "stp x0, x1, [sp, #0x10]\n"
        "stp x2, x3, [sp, #0x20]\n"
        "stp x4, x5, [sp, #0x30]\n"
        "stp x6, x7, [sp, #0x40]\n"
        "str x8, [sp, #0x50]\n"
        "stp s0, s1, [sp, #0x58]\n"
        "mov x0, x7\n"
        "add x5, sp, #0x68\n"
        "ldr x6, [sp, #8]\n"
        "bl ld_prismal_compose_sources\n"
        "mov x9, x0\n"
        "str x9, [sp, #0x60]\n"
        "ldr s0, [sp, #0x58]\n"
        "ldr x0, [sp, #8]\n" /* saved original LR; original stack arguments untouched */
        "bl ld_compose_sampling_scale\n"
        "str s0, [sp, #0x58]\n"
        "ldr x9, [sp, #0x60]\n"
        "ldp x0, x1, [sp, #0x10]\n"
        "ldp x2, x3, [sp, #0x20]\n"
        "ldp x4, x5, [sp, #0x30]\n"
        "ldp x6, x7, [sp, #0x40]\n"
        "ldr x1, [sp, #0x68]\n"
        "ldr x4, [sp, #0x70]\n"
        "ldr x8, [sp, #0x50]\n"
        "ldp s0, s1, [sp, #0x58]\n"
        "ldp x29, x30, [sp], #0x80\n"
        "mov x2, x9\n"
        "adrp x16, g_orig_compose_textures\n"
        "ldr x16, [x16, :lo12:g_orig_compose_textures]\n"
        "br x16\n"
    );
}
#endif

/* Match the native output-assignment contract. The sret pair is fresh
 * return storage, while out_opt may own a previous shared texture. */
static inline void ld_prismal_empty_blur(ld_sp_t *sret,ld_sp_t *out_opt){
    if(out_opt){
        ld_sp_t old=*out_opt;
        *out_opt=(ld_sp_t){0};
        ld_sp_release_shared(old.ctrl);
    }
    if(sret)*sret=(ld_sp_t){0};
}
static void repl_make_base_blur(ld_sp_t *sret, void *ctx, const ld_sp_t *src_tex,
                                ld_sp_t *out_opt, const void *cmd_buf, float blur, float scale)
{
    if (__atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE) && blur < 0.5f) {
        ld_prismal_empty_blur(sret,out_opt);
        return;
    }
    if (g_tls_in_glass_acquire != LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON &&
        g_tls_in_glass_acquire != LD_GLASS_ACQUIRE_SCROLL_SHARED &&
        (ld_glass_sampling_current() & LD_SAMPLING_OVERRIDE_ENABLED) &&
        ld_glass_legacy_sampling_supported() &&
        scale > 0.0f && scale < 1.0f) {
        scale = 1.0f;
    }
    g_orig_make_base_blur(sret, ctx, src_tex, out_opt, cmd_buf, blur, scale);
}

static void repl_make_reflect_blur(ld_sp_t *sret, void *ctx, const ld_sp_t *src_tex,
                                   ld_sp_t *out_opt, const void *cmd_buf, float blur, float scale)
{
    if (__atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE) && blur < 0.5f) {
        ld_prismal_empty_blur(sret,out_opt);
        return;
    }
    if (g_tls_in_glass_acquire != LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON &&
        g_tls_in_glass_acquire != LD_GLASS_ACQUIRE_SCROLL_SHARED &&
        (ld_glass_sampling_current() & LD_SAMPLING_OVERRIDE_ENABLED) &&
        ld_glass_legacy_sampling_supported() &&
        scale > 0.0f && scale < 1.0f) {
        scale = 1.0f;
    }
    if(g_tls_ws_icon_capture_sample)++g_tls_ws_icon_capture_sample->reflect;
    g_orig_make_reflect_blur(sret, ctx, src_tex, out_opt, cmd_buf, blur, scale);
}

static void repl_make_tinted_from_base(ld_sp_t *sret, void *ctx, const ld_sp_t *base_tex,
                                       const ld_sp_t *refract_tex, const void *tint_cfg,
                                       const void *size, const void *cmd_buf, float blur)
{
    if (__atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE)) {
        const ld_sp_t *pick = (base_tex && base_tex->ptr) ? base_tex
                            : ((refract_tex && refract_tex->ptr) ? refract_tex : NULL);
        if (sret) {
            if (pick) {
                *sret = *pick;
                ld_sp_add_shared(sret->ctrl);
            } else {
                sret->ptr = NULL;
                sret->ctrl = NULL;
            }
        }
        return;
    }
    g_orig_make_tinted_from_base(sret, ctx, base_tex, refract_tex, tint_cfg, size, cmd_buf, blur);
}

/* Verified local native ClipRRect only. Active pass and command-buffer
 * identity, exact current clip, and every previous rectangular clip must
 * admit the complete padded quad. Never infer permission from size alone. */
static inline int ld_prismal_icon_local_clip(const void *entity, void *pass,float x,float y,float w,float h,float gx,float gy,float pad,uint64_t *lt,uint64_t *rb,int *reason) {
    if(reason)*reason=0;
#define LD_ICON_DRAW_DENY(n) do { if(reason)*reason=(n); return 0; } while(0)
#ifdef LD_GLASS_SUPERELLIPSE_H
    struct ld_gse_draw_kind *draw=g_ld_gse_draw_kind;
    if(!g_icon_clip_engine_base)LD_ICON_DRAW_DENY(1);
    if(!draw||!draw->known||draw->kind!=LD_GLASS_KIND_SMALL_ICON||draw->icon_identity!=1||!draw->canvas){
        if(g_home_options.debug_logging){
            static unsigned misses[5];unsigned why=!draw?0:!draw->known?1:draw->kind!=LD_GLASS_KIND_SMALL_ICON?2:draw->icon_identity!=1?3:4;
            if(__atomic_fetch_add(&misses[why],1u,__ATOMIC_RELAXED)==0)
                ld_blog("icon exterior draw owner rejected: why=%u kind=%d identity=%d",why,draw?(int)draw->kind:-1,draw?draw->icon_identity:-1);
        }
        LD_ICON_DRAW_DENY(2);
    }
    if(!entity||!pass||!g_orig_set_scissor||g_tls_scissor_pass!=pass||!g_tls_scissor_cmd||ld_icon_clip_ptr(pass,g_icon_clip_scissor_cmd_off)!=g_tls_scissor_cmd)LD_ICON_DRAW_DENY(3);
    uintptr_t vt=ld_icon_clip_ptr(pass,0);if(vt!=g_icon_clip_engine_base+g_icon_clip_pass_vt_va||ld_icon_clip_ptr((void*)vt,0x58)!=g_icon_clip_engine_base+g_icon_clip_set_scissor_va)LD_ICON_DRAW_DENY(4);
    uintptr_t contexts=0;unsigned n=0;
    if(!ld_icon_clip_vector(draw->canvas,0x160,0x18,8,&contexts,&n)||!n)LD_ICON_DRAW_DENY(5);
    /* LazyRenderingConfig::push_back and Restore attest a 24-byte record;
     * DrawHyperMaterial reads the last word, not the vector head. */
    uintptr_t ctx=ld_icon_clip_ptr((void*)(contexts+(n-1u)*0x18u),0x10);if(ctx<4096||ld_icon_clip_ptr((void*)ctx,0x20)!=(uintptr_t)pass)LD_ICON_DRAW_DENY(6);
    int64_t pw=(int64_t)ld_icon_clip_u64(pass,0x20),ph=(int64_t)ld_icon_clip_u64(pass,0x28);
    if(pw<1||ph<1||pw>32768||ph>32768)LD_ICON_DRAW_DENY(7);
    /* Stock full negative-height VkViewport; reject rotated/custom viewport
     * or projection. Entity coordinates are pass-local against this exact P. */
    float vp[6];memcpy(vp,(const uint8_t*)pass+g_icon_clip_viewport_off,sizeof vp);
    if(vp[0]!=0||vp[2]!=(float)pw||!((vp[1]==(float)ph&&vp[3]==0)||(vp[1]==0&&vp[3]==(float)ph))||vp[4]!=0||vp[5]!=1)LD_ICON_DRAW_DENY(8);
    float P[16];memcpy(P,(const uint8_t*)pass+0x178,64);
    for(unsigned i=0;i<16;i++)if(!isfinite(P[i]))LD_ICON_DRAW_DENY(9);
    if(fabsf(P[0]*(float)pw-2.f)>1e-6f||fabsf(P[5]*(float)ph+2.f)>1e-6f||fabsf(P[12]+1.f)>1e-5f||fabsf(P[13]-1.f)>1e-5f||fabsf(P[15]-1.f)>1e-5f||fabsf(P[1])+fabsf(P[3])+fabsf(P[4])+fabsf(P[7])+fabsf(P[8])+fabsf(P[9])+fabsf(P[11])>1e-6f)LD_ICON_DRAW_DENY(10);
    struct ld_icon_clip_proof proof={0};
    int snapshot_ok=ld_icon_clip_snapshot_depth_checked(draw->canvas,n,&proof,reason);
    int admitted=snapshot_ok&&ld_icon_clip_scissor_checked(&proof,(const float*)entity,x,y,w,h,gx,gy,pad,pw,ph,g_tls_scissor_lt,g_tls_scissor_rb,lt,rb,reason);
    if(g_home_options.debug_logging){
        /* One sample per outcome: actual native geometry, no heap addresses.
         * A future rejection can be separated from shader/visibility problems. */
        static unsigned samples[LD_ICON_SHADOW_ROTATIONS][64];
        unsigned code=admitted?0u:(reason&&*reason>0&&*reason<64?(unsigned)*reason:63u);
        int rotation=-1;
#ifdef LD_SCREEN_ROTATION_H
        rotation=ld_screen_rotation();
#endif
        unsigned rot=rotation>=0&&rotation<=3?(unsigned)rotation+1u:0u;
        unsigned expected=0;
        if(__atomic_compare_exchange_n(&samples[rot][code],&expected,1u,0,__ATOMIC_RELAXED,__ATOMIC_RELAXED)){
            if(code==29u){
                const float *m=proof.matrix;
                ld_blog("icon exterior rejected clip matrix rotation=%d depth=%u m=[%.5g,%.5g,%.5g,%.5g;%.5g,%.5g,%.5g,%.5g;%.5g,%.5g,%.5g,%.5g;%.5g,%.5g,%.5g,%.5g]",
                    rotation,n,(double)m[0],(double)m[1],(double)m[2],(double)m[3],(double)m[4],(double)m[5],(double)m[6],(double)m[7],
                    (double)m[8],(double)m[9],(double)m[10],(double)m[11],(double)m[12],(double)m[13],(double)m[14],(double)m[15]);
            }
            const float *em=(const float*)entity;
            ld_blog("icon exterior proof: stage=%u rotation=%d depth=%u target=%lldx%lld origin=%.2f,%.2f clipM=[%.4f %.4f %.4f %.4f;%.2f %.2f] drawM=[%.4f %.4f %.4f %.4f;%.2f %.2f] base=[%.2f %.2f %.2f %.2f] parent=[%.2f %.2f %.2f %.2f] leaf=[%.2f %.2f %.2f %.2f] body=[%.2f %.2f %.2f %.2f] scissor=[%d %d %d %d]",
                code,rotation,n,(long long)pw,(long long)ph,(double)proof.ox,(double)proof.oy,
                (double)proof.matrix[0],(double)proof.matrix[1],(double)proof.matrix[4],(double)proof.matrix[5],(double)proof.matrix[12],(double)proof.matrix[13],
                (double)em[0],(double)em[1],(double)em[4],(double)em[5],(double)em[12],(double)em[13],
                (double)proof.base.l,(double)proof.base.t,(double)proof.base.r,(double)proof.base.b,
                (double)proof.parent.l,(double)proof.parent.t,(double)proof.parent.r,(double)proof.parent.b,
                (double)proof.leaf.l,(double)proof.leaf.t,(double)proof.leaf.r,(double)proof.leaf.b,
                (double)x,(double)y,(double)w,(double)h,(int32_t)g_tls_scissor_lt,(int32_t)(g_tls_scissor_lt>>32),(int32_t)g_tls_scissor_rb,(int32_t)(g_tls_scissor_rb>>32));
        }
    }
    return admitted;
#else
    (void)entity;(void)pass;(void)x;(void)y;(void)w;(void)h;(void)gx;(void)gy;(void)pad;(void)lt;(void)rb;return 0;
#endif
}
#undef LD_ICON_DRAW_DENY

static uint8_t repl_glass_contents_render(void *self, const void *ctx, const void *entity, void *pass)
{
    uintptr_t prev = g_tls_glass_contents;
    int prev_sharp = g_tls_bound_sharp_tex;
    float prev_pad_px = g_tls_expand_pad_px;
    float prev_tx = g_tls_entity_tx, prev_ty = g_tls_entity_ty;
    float prev_ox = g_tls_ubo_orig_ox, prev_oy = g_tls_ubo_orig_oy;
    int prev_small = g_tls_is_small_icon;
    int prev_icon_shadow = g_tls_icon_shadow_draw;
    int prev_scope = g_tls_render_scope;
    int prev_kind = g_tls_render_kind;
    int prev_kind_known = g_tls_render_kind_known;
    g_tls_glass_contents = (uintptr_t)self;
    g_tls_bound_sharp_tex = 0;
    g_tls_expand_pad_px = 0.0f;
    g_tls_entity_tx = 0.0f;
    g_tls_entity_ty = 0.0f;
    g_tls_ubo_orig_ox = 0.0f;
    g_tls_ubo_orig_oy = 0.0f;
    g_tls_is_small_icon = 0;
    g_tls_icon_shadow_draw = 0;
    g_tls_render_scope = LD_GLASS_SCOPE_GLOBAL;
    g_tls_render_kind = 0;
    g_tls_render_kind_known = 0;

    const struct ld_prismal_snapshot *snapshot = NULL;
    int expanded_rect = 0, expanded_alt = 0, expanded_geo = 0, expanded_geo_origin = 0;
    int icon_scissor_expand=0,icon_clip_reason=0;uint64_t icon_scissor_lt=0,icon_scissor_rb=0;
    float orig_rect[4] = {0, 0, 0, 0};
    float orig_alt[4] = {0, 0, 0, 0};
    float orig_geo[2] = {0, 0};
    float orig_geo_origin[2] = {0, 0};
    if (self && __atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE)) {
        ld_prismal_update_motion(pass);
        float d = ld_prismal_get_density();
        memcpy(orig_rect, (const uint8_t *)self + 0x28u, sizeof orig_rect);
        memcpy(orig_alt, (const uint8_t *)self + 0x1d8u, sizeof orig_alt);
        memcpy(orig_geo, (const uint8_t *)self + 0x1c8u, sizeof orig_geo);
        int use_alt = (isfinite(orig_alt[2]) && isfinite(orig_alt[3]) &&
                       orig_alt[2] > 8.0f && orig_alt[3] > 8.0f &&
                       orig_alt[2] < 4000.0f && orig_alt[3] < 4000.0f);
        g_tls_is_small_icon = (isfinite(orig_geo[0]) && isfinite(orig_geo[1]) &&
                               orig_geo[0] > 8.0f && orig_geo[1] > 8.0f &&
                               fmaxf(orig_geo[0], orig_geo[1]) < 115.0f * d &&
                               fabsf(orig_geo[0] - orig_geo[1]) < 16.0f * d);
#ifdef LD_GLASS_SUPERELLIPSE_H
        {
            enum ld_glass_kind rkind = g_ld_gse_tls_kind;
            int rkind_known = (g_ld_gse_tls_kind_known || rkind != LD_GLASS_KIND_NONE);
            if (!rkind_known && isfinite(orig_geo[0]) && isfinite(orig_geo[1]) &&
                orig_geo[0] > 8.0f && orig_geo[1] > 8.0f) {
                float cw = use_alt ? orig_alt[2] : (orig_rect[2] - orig_rect[0]);
                float qscale = (isfinite(cw) && cw > 8.0f) ? (orig_geo[0] / cw) : d;
                if (!(qscale > 0.25f && qscale < 8.0f)) qscale = d;
                float s = qscale / d;
                float r_dp[4] = {
                    (use_alt ? orig_alt[0] : orig_rect[0]) * s,
                    (use_alt ? orig_alt[1] : orig_rect[1]) * s,
                    (use_alt ? (orig_alt[0] + orig_alt[2]) : orig_rect[2]) * s,
                    (use_alt ? (orig_alt[1] + orig_alt[3]) : orig_rect[3]) * s,
                };
                float w_dp = 0.0f, h_dp = 0.0f;
                int is_dock = ld_gse_rect_is_dock(r_dp, &w_dp, &h_dp);
                float cr_px = 0.0f;
                memcpy(&cr_px, (const uint8_t *)self + 0x188u, sizeof cr_px);
                float cr_dp = isfinite(cr_px) ? (cr_px / d) : 0.0f;
                rkind = ld_gse_classify_rect(orig_geo[0] / d, orig_geo[1] / d, cr_dp, cr_dp,
                                             is_dock, g_ld_gse_widget_corner);
                rkind_known = 1;
            }
            g_tls_render_kind = (int)rkind;
            g_tls_render_kind_known = rkind_known;
            g_tls_render_scope = ld_prismal_scope_for_kind(rkind);
        }
#endif
        snapshot = ld_prismal_snapshot_enter();
        const struct ld_prismal_baked_ubo *material = &snapshot->scope[g_tls_render_scope];
        /* Only the per-icon raster fallback consumes translation; workspace
         * scale cannot distinguish launching from returning. */
        if (g_tls_is_small_icon && material->icon_return_fade && entity) {
            float tx, ty, w;
            memcpy(&tx, (const uint8_t *)entity + 12 * sizeof(float), sizeof tx);
            memcpy(&ty, (const uint8_t *)entity + 13 * sizeof(float), sizeof ty);
            memcpy(&w,  (const uint8_t *)entity + 15 * sizeof(float), sizeof w);
            if (isfinite(tx) && isfinite(ty) && fabsf(w - 1.0f) < 0.05f) {
                g_tls_entity_tx = tx;
                g_tls_entity_ty = ty;
            }
        }
        float pad_dp = material->pad_dp;
        int icon_scope = g_tls_render_kind_known && g_tls_render_scope == LD_GLASS_SCOPE_ICON;
        if (icon_scope) pad_dp = material->icon_shadow_pad_dp;
        float taskbar_lr_ov_dp = 0.0f;
        float taskbar_b_ov_dp = 0.0f;
        float lf_bg_off_x_dp = 0.0f;
        float lf_bg_off_y_dp = 0.0f;
#ifdef LD_GLASS_SUPERELLIPSE_H
        if (g_tls_render_scope == LD_GLASS_SCOPE_LARGE_FOLDER &&
            isfinite(orig_geo[0]) && isfinite(orig_geo[1]) &&
            orig_geo[0] > 8.0f && orig_geo[1] > 8.0f) {
            int sx = 0, sy = 0;
            float lf_scale = 1.0f;
            if (ld_gse_match_large_folder_span(orig_geo[0] / d, orig_geo[1] / d,
                                               &sx, &sy, &lf_scale)) {
                if (sx == 2 && sy == 1) {
                    lf_bg_off_x_dp = g_prismal_lf_bg_off_2x1_x * lf_scale;
                    lf_bg_off_y_dp = g_prismal_lf_bg_off_2x1_y * lf_scale;
                } else if (sx == 1 && sy == 2) {
                    lf_bg_off_x_dp = g_prismal_lf_bg_off_1x2_x * lf_scale;
                    lf_bg_off_y_dp = g_prismal_lf_bg_off_1x2_y * lf_scale;
                } else if (sx == 2 && sy == 2) {
                    lf_bg_off_x_dp = g_prismal_lf_bg_off_2x2_x * lf_scale;
                    lf_bg_off_y_dp = g_prismal_lf_bg_off_2x2_y * lf_scale;
                } else if (sx == 4 && sy == 2) {
                    lf_bg_off_x_dp = g_prismal_lf_bg_off_4x2_x * lf_scale;
                    lf_bg_off_y_dp = g_prismal_lf_bg_off_4x2_y * lf_scale;
                }
            } else if (ld_cd_is_dragging_now()) {
                lf_bg_off_x_dp = g_ld_cd_active_off_x;
                lf_bg_off_y_dp = g_ld_cd_active_off_y;
            }
        } else if (g_tls_render_scope == LD_GLASS_SCOPE_WIDGET &&
                   isfinite(orig_geo[0]) && isfinite(orig_geo[1]) &&
                   orig_geo[0] > 8.0f && orig_geo[1] > 8.0f) {
            float w_dp = orig_geo[0] / d;
            float h_dp = orig_geo[1] / d;
            int is_pad = 0;
#ifdef LD_WORKSTATION_H
            if (ld_ws_device_width() >= 600.0) is_pad = 1;
#endif
            float cw = is_pad ? 125.0f : 85.0f;
            float ch = is_pad ? 125.0f : 85.0f;
#ifdef LD_HOME_MARGINS_H
            if (g_hm_active_cw > 20.0 && g_hm_active_cw < 400.0) cw = (float)g_hm_active_cw;
            if (g_hm_active_ch > 20.0 && g_hm_active_ch < 400.0) ch = (float)g_hm_active_ch;
#endif
            if (cw >= 105.0f) is_pad = 1;
            float cx = w_dp / cw;
            float cy = h_dp / ch;
            int wx = 0, wy = 0;
            if (is_pad) {
                wx = (cx >= 0.45f && cx < 1.18f) ? 2 : ((cx >= 1.18f && cx < 2.60f) ? 4 : 0);
                wy = (cy >= 0.45f && cy < 1.18f) ? 2 : ((cy >= 1.18f && cy < 2.60f) ? 4 : 0);
            } else {
                wx = (cx >= 1.10f && cx < 2.60f) ? 2 : ((cx >= 2.60f && cx < 4.60f) ? 4 : 0);
                wy = (cy >= 1.10f && cy < 2.60f) ? 2 : ((cy >= 2.60f && cy < 4.60f) ? 4 : 0);
            }
            if (wx == 2 && wy == 2) {
                lf_bg_off_x_dp = g_prismal_wg_bg_off_2x2_x;
                lf_bg_off_y_dp = g_prismal_wg_bg_off_2x2_y;
            } else if (wx == 4 && wy == 2) {
                lf_bg_off_x_dp = g_prismal_wg_bg_off_4x2_x;
                lf_bg_off_y_dp = g_prismal_wg_bg_off_4x2_y;
            } else if (wx == 4 && wy == 4) {
                lf_bg_off_x_dp = g_prismal_wg_bg_off_4x4_x;
                lf_bg_off_y_dp = g_prismal_wg_bg_off_4x4_y;
            }
        }
        if (lf_bg_off_x_dp != 0.0f) {
            float min_half_x = orig_geo[0] / (2.0f * d) - 12.0f;
            if (min_half_x < 0.0f) min_half_x = 0.0f;
            if (lf_bg_off_x_dp < -min_half_x) lf_bg_off_x_dp = -min_half_x;
            if (lf_bg_off_x_dp > 40.0f) lf_bg_off_x_dp = 40.0f;
        }
        if (lf_bg_off_y_dp != 0.0f) {
            float min_half_y = orig_geo[1] / (2.0f * d) - 12.0f;
            if (min_half_y < 0.0f) min_half_y = 0.0f;
            if (lf_bg_off_y_dp < -min_half_y) lf_bg_off_y_dp = -min_half_y;
            if (lf_bg_off_y_dp > 40.0f) lf_bg_off_y_dp = 40.0f;
        }
#endif
#ifdef LD_WORKSTATION_H
        if (__atomic_load_n(&g_ws_is_laptop_mode, __ATOMIC_RELAXED) &&
            g_home_options.ws.dock_custom && g_home_options.ws.taskbar_mode &&
            isfinite(orig_geo[0]) && isfinite(orig_geo[1]) &&
            orig_geo[1] >= 24.0f * d && orig_geo[1] <= 240.0f * d) {
            float rect_max = fmaxf(fabsf(orig_rect[2] - orig_rect[0]), fabsf(orig_rect[3] - orig_rect[1]));
            double dw = ld_ws_device_width();
            float vp_w = (dw > 100.0) ? (float)(dw * d) : 0.0f;
            if (isfinite(rect_max) && rect_max > vp_w && rect_max < 8192.0f) vp_w = rect_max;
            /* In Workstation taskbar mode, always extend the bottom off-screen
             * (hiding the bottom glass bevel/corners) on both Desktop and AllApps.
             * In AllApps, where horizontal bounds are clipped to [0, vp_w], also
             * extend left and right off-screen. */
            if (vp_w > 300.0f && orig_geo[0] >= vp_w - 40.0f * d) {
                taskbar_b_ov_dp = 24.0f;
                if (orig_geo[0] <= vp_w + 16.0f * d) {
                    taskbar_lr_ov_dp = 24.0f;
                }
            }
        }
#endif
        if (pad_dp > 0.0f || taskbar_lr_ov_dp > 0.0f || taskbar_b_ov_dp > 0.0f ||
            lf_bg_off_x_dp != 0.0f || lf_bg_off_y_dp != 0.0f) {
            float w = use_alt ? orig_alt[2] : (orig_rect[2] - orig_rect[0]);
            float h = use_alt ? orig_alt[3] : (orig_rect[3] - orig_rect[1]);
            if (isfinite(w) && isfinite(h) && w > 8.0f && h > 8.0f && w < 4000.0f && h < 4000.0f &&
                isfinite(orig_geo[0]) && isfinite(orig_geo[1]) && orig_geo[0] > 8.0f && orig_geo[1] > 8.0f) {
                float eff_pad_dp = pad_dp;
                if (g_tls_is_small_icon || icon_scope) {
                    int admit = icon_scope && g_tls_is_small_icon && eff_pad_dp > 0.0f &&
                        taskbar_lr_ov_dp == 0.0f && taskbar_b_ov_dp == 0.0f &&
                        lf_bg_off_x_dp == 0.0f && lf_bg_off_y_dp == 0.0f;
#ifdef LD_GLASS_SUPERELLIPSE_H
                    if (admit && ld_gse_matches_recorded_large_folder(orig_geo[0] / d, orig_geo[1] / d))
                        admit = 0;
#endif
                    if (admit && !use_alt) {
                        /* 1383 Render uses self+1d0 as the physical shape
                         * origin when the alternative extent is absent.
                         * Refuse ambiguous or invalid fallback geometry. */
                        memcpy(orig_geo_origin,(const uint8_t*)self+0x1d0u,sizeof orig_geo_origin);
                        if(!isfinite(orig_geo_origin[0])||!isfinite(orig_geo_origin[1])||
                           !isfinite(orig_alt[2])||!isfinite(orig_alt[3])||
                           (orig_alt[2]>0.0f&&orig_alt[3]>0.0f))admit=0;
                    }
                    if (admit) {
                        float x=use_alt?orig_alt[0]:orig_rect[0],y=use_alt?orig_alt[1]:orig_rect[1];
                        /* A roomy scissor is not evidence of an independent
                         * icon owner, current pass or safe ancestor clips.
                         * Ordinary exterior geometry always needs the same
                         * live native leaf proof, even with spare space. */
                        icon_scissor_expand=ld_prismal_icon_local_clip(entity,pass,x,y,w,h,orig_geo[0],orig_geo[1],eff_pad_dp*d,&icon_scissor_lt,&icon_scissor_rb,&icon_clip_reason);
                        admit=icon_scissor_expand;
                    }
                    if (!admit) { eff_pad_dp = 0.0f; if(!icon_clip_reason)icon_clip_reason=11; }
                    g_tls_icon_shadow_draw = admit;
                    if (icon_scope && material->icon_shadow_pad_dp > 0.0f && g_home_options.debug_logging) {
                        int rotation=-1,identity=0;
                        unsigned diagnostic_reason=(unsigned)icon_clip_reason;
#ifdef LD_SCREEN_ROTATION_H
                        rotation=ld_screen_rotation();
#endif
#ifdef LD_GLASS_SUPERELLIPSE_H
                        if(g_ld_gse_draw_kind)identity=g_ld_gse_draw_kind->icon_identity;
                        if(diagnostic_reason==2u){
                            struct ld_gse_draw_kind *draw=g_ld_gse_draw_kind;
                            diagnostic_reason=!draw?48u:(!draw->known||draw->kind!=LD_GLASS_KIND_SMALL_ICON)?49u:
                                ld_icon_shadow_owner_reason(identity,draw->icon_identity_reasons);
                        }
#endif
                        enum ld_icon_shadow_outcome outcome=!admit?LD_ICON_SHADOW_DENIED:
                            (icon_scissor_expand?LD_ICON_SHADOW_EXPANDED:LD_ICON_SHADOW_FITS);
                        ld_icon_shadow_record(&g_icon_shadow_diag,rotation,outcome,diagnostic_reason,identity,1);
                        /* One example per outcome/reason and raw rotation. The
                         * durable aggregate is exported separately even after log rotation. */
                        static unsigned accepted[LD_ICON_SHADOW_ROTATIONS][2], rejected[LD_ICON_SHADOW_ROTATIONS][64];
                        unsigned r=diagnostic_reason<64u?diagnostic_reason:63u;
                        unsigned rot=(rotation>=0&&rotation<=3)?(unsigned)rotation+1u:0u;
                        unsigned *counter=admit?&accepted[rot][!!icon_scissor_expand]:&rejected[rot][r];
                        unsigned count=__atomic_load_n(counter,__ATOMIC_RELAXED);
                        if(!count&&__atomic_compare_exchange_n(counter,&count,1u,0,__ATOMIC_RELAXED,__ATOMIC_RELAXED))
                            ld_blog("prismal icon exterior shadow %s: rotation=%d identity=%d geo=%.1fx%.1f pad=%.1f current_scissor=%d clip_reason=%d",
                                admit?(icon_scissor_expand?"local-leaf-expanded":"admitted"):"clip-limited",rotation,identity,
                                (double)orig_geo[0],(double)orig_geo[1],(double)material->icon_shadow_pad_dp,g_tls_scissor_pass==pass,(int)diagnostic_reason);
                    }
                }
                if (eff_pad_dp > 0.0f || taskbar_lr_ov_dp > 0.0f || taskbar_b_ov_dp > 0.0f ||
                    lf_bg_off_x_dp != 0.0f || lf_bg_off_y_dp != 0.0f) {
                    float pad_px = eff_pad_dp * d;
                    float lr_px = taskbar_lr_ov_dp * d;
                    float b_px = taskbar_b_ov_dp * d;
                    float lf_x_px = lf_bg_off_x_dp * d;
                    float lf_y_px = lf_bg_off_y_dp * d;
                    float qscale = orig_geo[0] / w;
                    if (!(qscale > 0.25f && qscale < 8.0f)) qscale = d;
                    float pad_q = pad_px / qscale;
                    float lr_q = lr_px / qscale;
                    float b_q = b_px / qscale;
                    float lf_x_q = lf_x_px / qscale;
                    float lf_y_q = lf_y_px / qscale;
                    if (use_alt) {
                        float exp_alt[4] = {
                            orig_alt[0] - pad_q - lr_q - lf_x_q,
                            orig_alt[1] - pad_q - lf_y_q,
                            orig_alt[2] + 2.0f * (pad_q + lr_q + lf_x_q),
                            orig_alt[3] + 2.0f * (pad_q + lf_y_q) + b_q
                        };
                        memcpy((uint8_t *)self + 0x1d8u, exp_alt, sizeof exp_alt);
                        expanded_alt = 1;
                    } else {
                        float exp_rect[4] = {
                            orig_rect[0] - pad_q - lr_q - lf_x_q,
                            orig_rect[1] - pad_q - lf_y_q,
                            orig_rect[2] + pad_q + lr_q + lf_x_q,
                            orig_rect[3] + pad_q + lf_y_q + b_q
                        };
                        memcpy((uint8_t *)self + 0x28u, exp_rect, sizeof exp_rect);
                        expanded_rect = 1;
                        if (g_tls_icon_shadow_draw) {
                            /* Keep the physical rounded shape centered as
                             * well as the fallback draw rect. Only the
                             * exact admitted icon path changes this field. */
                            float expanded_origin[2]={
                                orig_geo_origin[0]-pad_px,
                                orig_geo_origin[1]-pad_px};
                            memcpy((uint8_t*)self+0x1d0u,expanded_origin,sizeof expanded_origin);
                            expanded_geo_origin=1;
                        }
                    }
                    float exp_geo[2] = {
                        orig_geo[0] + 2.0f * (pad_px + lr_px + lf_x_px),
                        orig_geo[1] + 2.0f * (pad_px + lf_y_px) + b_px
                    };
                    memcpy((uint8_t *)self + 0x1c8u, exp_geo, sizeof exp_geo);
                    expanded_geo = 1;
                    g_tls_expand_pad_px = pad_px;
                }
            }
        }
    } else if (self && __atomic_load_n(&g_soft_glass_corner_active, __ATOMIC_ACQUIRE)) {
#ifdef LD_GLASS_SUPERELLIPSE_H
        float d = ld_prismal_get_density();
        memcpy(orig_rect, (const uint8_t *)self + 0x28u, sizeof orig_rect);
        memcpy(orig_alt, (const uint8_t *)self + 0x1d8u, sizeof orig_alt);
        memcpy(orig_geo, (const uint8_t *)self + 0x1c8u, sizeof orig_geo);
        float soft_orig_cr = 0.0f;
        memcpy(&soft_orig_cr, (const uint8_t *)self + 0x188u, sizeof soft_orig_cr);
        if (isfinite(orig_geo[0]) && isfinite(orig_geo[1]) &&
            orig_geo[0] > 8.0f && orig_geo[1] > 8.0f) {
            int use_alt = (isfinite(orig_alt[2]) && isfinite(orig_alt[3]) &&
                           orig_alt[2] > 8.0f && orig_alt[3] > 8.0f &&
                           orig_alt[2] < 4000.0f && orig_alt[3] < 4000.0f);
            enum ld_glass_kind rkind = g_ld_gse_tls_kind;
            int rkind_known = (g_ld_gse_tls_kind_known || rkind != LD_GLASS_KIND_NONE);
            if (!rkind_known) {
                float cw = use_alt ? orig_alt[2] : (orig_rect[2] - orig_rect[0]);
                float qscale = (isfinite(cw) && cw > 8.0f) ? (orig_geo[0] / cw) : d;
                if (!(qscale > 0.25f && qscale < 8.0f)) qscale = d;
                float s = qscale / d;
                float r_dp[4] = {
                    (use_alt ? orig_alt[0] : orig_rect[0]) * s,
                    (use_alt ? orig_alt[1] : orig_rect[1]) * s,
                    (use_alt ? (orig_alt[0] + orig_alt[2]) : orig_rect[2]) * s,
                    (use_alt ? (orig_alt[1] + orig_alt[3]) : orig_rect[3]) * s,
                };
                float w_dp = 0.0f, h_dp = 0.0f;
                int is_dock = ld_gse_rect_is_dock(r_dp, &w_dp, &h_dp);
                float cr_dp = isfinite(soft_orig_cr) ? (soft_orig_cr / d) : 0.0f;
                rkind = ld_gse_classify_rect(orig_geo[0] / d, orig_geo[1] / d, cr_dp, cr_dp,
                                             is_dock, g_ld_gse_widget_corner);
            }
            g_tls_render_kind = (int)rkind;
            g_tls_render_kind_known = 1;
        }
#endif
    }

    _Static_assert(LD_GLASS_SCOPE_COUNT==LD_SHADOW_COMPONENT_SCOPES,"component scope diagnostic ABI");
    int scissor_widened = 0,scissor_restored=0;
    int component_candidate=expanded_geo&&!g_tls_is_small_icon&&g_tls_render_scope!=LD_GLASS_SCOPE_ICON;
    int component_has_tracker=pass&&g_orig_set_scissor&&g_tls_scissor_pass==pass;
    uint64_t saved_sc_lt = 0, saved_sc_rb = 0;
    uintptr_t saved_sc_cmd=0;
    if (expanded_geo && pass && g_orig_set_scissor && g_tls_scissor_pass==pass) {
        uint64_t next_lt=0,next_rb=0;
        int tracked=1;
        if(g_icon_clip_engine_base){
            /* Exact RenderPassVK::SetScissor does not clamp to the target.
             * Verify the same command buffer and its real extent before
             * recording any temporary override, including non-icon draws. */
            uintptr_t vt=ld_icon_clip_ptr(pass,0);
            tracked=vt==g_icon_clip_engine_base+g_icon_clip_pass_vt_va&&
                ld_icon_clip_ptr((void*)vt,0x58)==g_icon_clip_engine_base+g_icon_clip_set_scissor_va&&
                g_tls_scissor_cmd&&ld_icon_clip_ptr(pass,g_icon_clip_scissor_cmd_off)==g_tls_scissor_cmd;
            if(tracked){
                uint64_t pw=ld_icon_clip_u64(pass,0x20),ph=ld_icon_clip_u64(pass,0x28);
                tracked=pw>0&&pw<=32768&&ph>0&&ph<=32768;
                if(tracked)next_rb=ld_icon_scissor_xy((int32_t)pw,(int32_t)ph);
            }
        } else {
            /* Legacy engine: preserve the prior bounded, balanced behavior
             * only if the same pass has a known scissor to restore. */
            next_rb=ld_icon_scissor_xy(4096,4096);
        }
        if(tracked&&(icon_scissor_expand||
           (!g_tls_is_small_icon&&g_tls_render_scope!=LD_GLASS_SCOPE_ICON))){
            if(icon_scissor_expand){next_lt=icon_scissor_lt;next_rb=icon_scissor_rb;}
            saved_sc_lt=g_tls_scissor_lt;saved_sc_rb=g_tls_scissor_rb;
            saved_sc_cmd=g_tls_scissor_cmd;scissor_widened=1;
            g_orig_set_scissor(pass,next_lt,next_rb);
        }
    }

    uint8_t ret = g_orig_glass_contents_render(self, ctx, entity, pass);

    if (scissor_widened && g_orig_set_scissor &&
        (!g_icon_clip_engine_base||ld_icon_clip_ptr(pass,g_icon_clip_scissor_cmd_off)==saved_sc_cmd)) {
        g_orig_set_scissor(pass,saved_sc_lt,saved_sc_rb);
        scissor_restored=1;
        /* Nested render contexts may update the tracker. Its last actual
         * call is now this restored outer pass, not the nested state. */
        g_tls_scissor_pass=pass;g_tls_scissor_cmd=saved_sc_cmd;
        g_tls_scissor_lt=saved_sc_lt;g_tls_scissor_rb=saved_sc_rb;
    }

    if(component_candidate&&g_home_options.debug_logging){
        int rotation=-1;
#ifdef LD_SCREEN_ROTATION_H
        rotation=ld_screen_rotation();
#endif
        enum ld_component_scissor_outcome outcome=scissor_restored?LD_COMPONENT_BALANCED:
            scissor_widened?LD_COMPONENT_CMD_CHANGED:component_has_tracker?LD_COMPONENT_BAD_TARGET:LD_COMPONENT_NO_TRACKER;
        ld_component_scissor_record(&g_icon_shadow_diag,rotation,(unsigned)g_tls_render_scope,outcome);
    }

    if (expanded_alt)  memcpy((uint8_t *)self + 0x1d8u, orig_alt, sizeof orig_alt);
    if (expanded_rect) memcpy((uint8_t *)self + 0x28u, orig_rect, sizeof orig_rect);
    if (expanded_geo)  memcpy((uint8_t *)self + 0x1c8u, orig_geo, sizeof orig_geo);
    if (expanded_geo_origin) memcpy((uint8_t*)self+0x1d0u,orig_geo_origin,sizeof orig_geo_origin);

#ifdef LD_ICON_SF_RENDERER_H
    if (self && entity && pass && snapshot &&
        __atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE) &&
        !g_tls_rf_flying_draw &&
        ld_rf_renderer_ready() && ld_rf_source_ready() && ld_rf_synthetic_in_root() &&
        g_tls_render_scope == LD_GLASS_SCOPE_ICON && g_tls_is_small_icon &&
        snapshot->scope[LD_GLASS_SCOPE_ICON].icon_return_fade) {
        struct ld_rf_root_draw *rf_root = g_rf_root_draw;
        int donor_ok = 1;
        int donor_why = 0;
        int64_t pw = 0, ph = 0;
        if (!rf_root || !g_ld_gse_draw_kind || g_ld_gse_draw_kind->canvas != rf_root->canvas) {
            donor_ok = 0; donor_why = 1;
        } else if (!g_orig_set_scissor || g_tls_scissor_pass != pass) {
            donor_ok = 0; donor_why = 2;
        } else if (g_icon_clip_engine_base) {
            uintptr_t vt = ld_icon_clip_ptr(pass, 0);
            if (vt != g_icon_clip_engine_base + g_icon_clip_pass_vt_va ||
                ld_icon_clip_ptr((void *)vt, 0x58) != g_icon_clip_engine_base + g_icon_clip_set_scissor_va ||
                !g_tls_scissor_cmd || ld_icon_clip_ptr(pass, g_icon_clip_scissor_cmd_off) != g_tls_scissor_cmd) {
                donor_ok = 0; donor_why = 3;
            } else {
                pw = (int64_t)ld_icon_clip_u64(pass, 0x20);
                ph = (int64_t)ld_icon_clip_u64(pass, 0x28);
                unsigned exp_pw = (rf_root->map.quarter & 1u) ? rf_root->map.height : rf_root->map.width;
                unsigned exp_ph = (rf_root->map.quarter & 1u) ? rf_root->map.width : rf_root->map.height;
                if (pw <= 0 || ph <= 0 || (uint64_t)pw != exp_pw || (uint64_t)ph != exp_ph) {
                    donor_ok = 0; donor_why = 4;
                } else {
                    float vp[6]; memcpy(vp, (const uint8_t *)pass + g_icon_clip_viewport_off, sizeof vp);
                    if (vp[0] != 0 || vp[2] != (float)pw ||
                        !((vp[1] == (float)ph && vp[3] == 0) || (vp[1] == 0 && vp[3] == (float)ph)) ||
                        vp[4] != 0 || vp[5] != 1) {
                        donor_ok = 0; donor_why = 5;
                    } else {
                        float P[16]; memcpy(P, (const uint8_t *)pass + 0x178, 64);
                        for (unsigned i = 0; i < 16; i++) if (!isfinite(P[i])) { donor_ok = 0; donor_why = 6; break; }
                        if (donor_ok &&
                            (fabsf(P[0]*(float)pw - 2.f) > 1e-6f || fabsf(P[5]*(float)ph + 2.f) > 1e-6f ||
                             fabsf(P[12] + 1.f) > 1e-5f || fabsf(P[13] - 1.f) > 1e-5f ||
                             fabsf(P[15] - 1.f) > 1e-5f ||
                             fabsf(P[1]) + fabsf(P[3]) + fabsf(P[4]) + fabsf(P[7]) +
                             fabsf(P[8]) + fabsf(P[9]) + fabsf(P[11]) > 1e-6f)) {
                            donor_ok = 0; donor_why = 7;
                        }
                    }
                }
            }
        } else {
            pw = (rf_root->map.quarter & 1u) ? (int64_t)rf_root->map.height : (int64_t)rf_root->map.width;
            ph = (rf_root->map.quarter & 1u) ? (int64_t)rf_root->map.width : (int64_t)rf_root->map.height;
        }
        float bd[4] = {0};
        if (donor_ok) {
            memcpy(bd, (const uint8_t *)self + 0x158u, sizeof bd);
            if (!isfinite(bd[0]) || !isfinite(bd[1]) || !isfinite(bd[2]) || !isfinite(bd[3]) ||
                bd[0] > 1.0f || bd[1] > 1.0f ||
                bd[2] < (float)pw - 1.0f || bd[3] < (float)ph - 1.0f) {
                donor_ok = 0; donor_why = 8;
            }
        }
        if (donor_ok) {
            void *tex_refract = *(void *const *)((const uint8_t *)self + 0x138u);
            void *tex_sharp   = *(void *const *)((const uint8_t *)self + 0x148u);
            if (!tex_refract || !tex_sharp ||
                !(isfinite(orig_rect[0]) && isfinite(orig_rect[1]) &&
                  isfinite(orig_rect[2]) && isfinite(orig_rect[3]) &&
                  orig_rect[0] < orig_rect[2] && orig_rect[1] < orig_rect[3])) {
                donor_ok = 0; donor_why = 9;
            }
        }
        if (!donor_ok && g_home_options.debug_logging) {
            static uint64_t last_why_epoch;
            static unsigned why_mask;
            if (last_why_epoch != rf_root->flight.epoch) { last_why_epoch = rf_root->flight.epoch; why_mask = 0; }
            unsigned bit = 1u << (unsigned)(donor_why & 15);
            if (!(why_mask & bit)) {
                why_mask |= bit;
                ld_blog("icon SF flying donor rejected: epoch=%llu why=%d pw=%lld ph=%lld bd=[%.1f %.1f %.1f %.1f]",
                        (unsigned long long)rf_root->flight.epoch, donor_why,
                        (long long)pw, (long long)ph,
                        (double)bd[0], (double)bd[1], (double)bd[2], (double)bd[3]);
            }
        }
        if (donor_ok) {
            unsigned donor_idx = rf_root->eligible_donors++;
            if (!rf_root->flying_drawn && rf_root->fly_alpha > 0.001f &&
                !(rf_root->flight.phase == LD_RF_HANDOFF && rf_root->confirmed_draws > 0) &&
                donor_idx >= rf_root->target_donor_idx) {
                float d = ld_prismal_get_density();
#ifdef LD_ICON_GLASS_H
                float raw_off = ld_icon_glass_effective_offset();
#else
                float raw_off = (float)g_home_options.glass_icon_size;
#endif
                float icon_off_px = (rf_root->flight.folder_id > 0)
                    ? 0.0f
                    : ld_clampf(isfinite(raw_off) ? raw_off * d : 0.0f, -24.0f * d, 24.0f * d);
                float donor_cr = 0.0f;
                memcpy(&donor_cr, (const uint8_t *)self + 0x68u, sizeof donor_cr);
                const struct ld_prismal_baked_ubo *icon_mat = &snapshot->scope[LD_GLASS_SCOPE_ICON];
                float cfg_icon_cr = 0.0f;
#ifdef LD_GLASS_SUPERELLIPSE_H
                cfg_icon_cr = icon_mat->target_corner_px[LD_GLASS_KIND_SMALL_ICON];
#else
                (void)icon_mat;
#endif
                if (!(isfinite(cfg_icon_cr) && cfg_icon_cr > 0.0f) && g_home_options.glass_icon_corner > 0.0) {
                    cfg_icon_cr = (float)g_home_options.glass_icon_corner * d;
                }
                if (!isfinite(donor_cr) || donor_cr <= 0.0f) {
                    donor_cr = (isfinite(cfg_icon_cr) && cfg_icon_cr > 0.0f)
                        ? cfg_icon_cr
                        : fminf((float)rf_root->flight.end.w, (float)rf_root->flight.end.h) * 0.22f;
                }
                float donor_dim = fminf(orig_geo[0], orig_geo[1]);
                float end_dim = fminf((float)rf_root->flight.end.w, (float)rf_root->flight.end.h);
                float end_cr = 0.0f;
                if (rf_root->flight.folder_id == 0) {
                    if (isfinite(cfg_icon_cr) && cfg_icon_cr > 0.0f) {
                        end_cr = cfg_icon_cr;
                    } else if (isfinite(donor_dim) && donor_dim > 16.0f &&
                               isfinite(end_dim) && end_dim > 16.0f) {
                        end_cr = donor_cr * (end_dim / donor_dim);
                    } else {
                        end_cr = donor_cr;
                    }
                } else {
                    float base_cr = (isfinite(cfg_icon_cr) && cfg_icon_cr > 0.0f) ? cfg_icon_cr : donor_cr;
                    end_cr = (isfinite(donor_dim) && donor_dim > 16.0f &&
                              isfinite(end_dim) && end_dim > 16.0f)
                        ? (base_cr * (end_dim / donor_dim))
                        : base_cr;
                }
                if (isfinite(end_dim) && end_dim > 0.0f) {
                    end_cr = fminf(end_cr, end_dim * 0.5f);
                }
                float fly_pad_px = snapshot->scope[LD_GLASS_SCOPE_ICON].icon_shadow_pad_dp * d;
                struct ld_rf_flying_draw fly;
                if (ld_rf_compute_flying_draw(
                        &rf_root->map,
                        rf_root->fly_pose.cx, rf_root->fly_pose.cy,
                        rf_root->fly_pose.w,  rf_root->fly_pose.h,
                        rf_root->flight.end.w,  rf_root->flight.end.h,
                        icon_off_px, fly_pad_px, end_cr, pw, ph, &fly)) {
                    float orig_screen_mat[16];
                    memcpy(orig_screen_mat, (const uint8_t *)self + 0x188u, sizeof orig_screen_mat);
                    uint64_t fly_saved_lt = g_tls_scissor_lt;
                    uint64_t fly_saved_rb = g_tls_scissor_rb;
                    uintptr_t fly_saved_cmd = g_tls_scissor_cmd;
                    _Alignas(16) uint8_t fake_entity[128];
                    memcpy(fake_entity, entity, sizeof fake_entity);
                    memcpy(fake_entity, fly.R, sizeof fly.R);
                    memcpy((uint8_t *)self + 0x188u, fly.R, sizeof fly.R);
                    memcpy((uint8_t *)self + 0x1d8u, fly.quad_alt, sizeof fly.quad_alt);
                    memcpy((uint8_t *)self + 0x1c8u, fly.geo, sizeof fly.geo);
                    g_tls_expand_pad_px = fly_pad_px;
                    g_tls_icon_shadow_draw = (fly_pad_px > 0.0f);
                    g_tls_render_scope = LD_GLASS_SCOPE_ICON;
                    g_tls_render_kind = LD_GLASS_KIND_SMALL_ICON;
                    g_tls_render_kind_known = 1;
                    g_tls_is_small_icon = 1;
                    g_tls_rf_flying_draw = 1;
                    g_tls_rf_fly_alpha = rf_root->fly_alpha;
                    g_tls_rf_fly_cr = fly.cr_px;
                    g_orig_set_scissor(pass, fly.sc_lt, fly.sc_rb);
                    g_tls_scissor_pass = pass;
                    g_tls_scissor_lt = fly.sc_lt;
                    g_tls_scissor_rb = fly.sc_rb;
                    (void)g_orig_glass_contents_render(self, ctx, fake_entity, pass);
                    g_tls_rf_flying_draw = 0;
                    if (!g_icon_clip_engine_base || ld_icon_clip_ptr(pass, g_icon_clip_scissor_cmd_off) == fly_saved_cmd) {
                        g_orig_set_scissor(pass, fly_saved_lt, fly_saved_rb);
                        g_tls_scissor_pass = pass;
                        g_tls_scissor_cmd = fly_saved_cmd;
                        g_tls_scissor_lt = fly_saved_lt;
                        g_tls_scissor_rb = fly_saved_rb;
                    }
                    memcpy((uint8_t *)self + 0x188u, orig_screen_mat, sizeof orig_screen_mat);
                    memcpy((uint8_t *)self + 0x1d8u, orig_alt, sizeof orig_alt);
                    memcpy((uint8_t *)self + 0x1c8u, orig_geo, sizeof orig_geo);
                    rf_root->flying_drawn = 1;
                    if (g_home_options.debug_logging) {
                        static uint64_t last_fly_log_ns;
                        uint64_t tnow = ld_rf_render_now();
                        if (!last_fly_log_ns || tnow - last_fly_log_ns >= UINT64_C(80000000)) {
                            last_fly_log_ns = tnow;
                            ld_blog("icon SF flying draw: epoch=%llu q=%u alpha=%.3f now=(%.1f,%.1f %.1fx%.1f) pred=(%.1f,%.1f %.1fx%.1f) quad=(%.1f,%.1f %.1fx%.1f) cr=%.1f pad=%.1f sc=[%d,%d,%d,%d]",
                                    (unsigned long long)rf_root->flight.epoch, rf_root->map.quarter,
                                    (double)rf_root->fly_alpha,
                                    rf_root->flight.now.cx, rf_root->flight.now.cy,
                                    rf_root->flight.now.w, rf_root->flight.now.h,
                                    rf_root->fly_pose.cx, rf_root->fly_pose.cy,
                                    rf_root->fly_pose.w, rf_root->fly_pose.h,
                                    (double)fly.quad_alt[0], (double)fly.quad_alt[1],
                                    (double)fly.quad_alt[2], (double)fly.quad_alt[3],
                                    (double)fly.cr_px, (double)fly_pad_px,
                                    (int32_t)fly.sc_lt, (int32_t)(fly.sc_lt >> 32),
                                    (int32_t)fly.sc_rb, (int32_t)(fly.sc_rb >> 32));
                        }
                    }
                }
            }
        }
    }
#endif
    g_tls_render_kind_known = prev_kind_known;
    g_tls_render_kind = prev_kind;
    g_tls_render_scope = prev_scope;
    g_tls_is_small_icon = prev_small;
    g_tls_icon_shadow_draw = prev_icon_shadow;
    g_tls_entity_tx = prev_tx;
    g_tls_entity_ty = prev_ty;
    g_tls_ubo_orig_ox = prev_ox;
    g_tls_ubo_orig_oy = prev_oy;
    g_tls_expand_pad_px = prev_pad_px;
    g_tls_bound_sharp_tex = prev_sharp;
    g_tls_glass_contents = prev;
    if (snapshot) ld_prismal_snapshot_leave();
    return ret;
}

static uint8_t repl_bind_mask_tex(void *binder, ld_sp_t *tex_sp, void *sampler)
{
    if (__atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE) && g_tls_glass_contents) {
        void *refract_ptr = *(void **)(g_tls_glass_contents + 0x138u);
        ld_sp_t bg_sp = *(const ld_sp_t *)(g_tls_glass_contents + 0x148u);
        if (tex_sp && tex_sp->ptr == refract_ptr && bg_sp.ptr != NULL) {
            ld_sp_t sharp_sp = bg_sp;
            ld_sp_add_shared(sharp_sp.ctrl);
            g_tls_bound_sharp_tex = 1;
            uint8_t ret = g_orig_bind_mask_tex(binder, &sharp_sp, sampler);
            ld_sp_release_shared(sharp_sp.ctrl);
            return ret;
        }
    }
    g_tls_bound_sharp_tex = 0;
    return g_orig_bind_mask_tex(binder, tex_sp, sampler);
}

static uint8_t repl_bind_ubo(void *binder, void *buffer_view)
{
    if (__atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE) &&
        buffer_view && g_fn_devbuf_get_contents) {
        const uint8_t *bv = (const uint8_t *)buffer_view;
        void *dev_buf = *(void *const *)(bv + 0x00u);
        if (!dev_buf) dev_buf = *(void *const *)(bv + 0x10u);
        uint64_t offset = *(const uint64_t *)(bv + 0x18u);
        uint64_t length = *(const uint64_t *)(bv + 0x20u);
        if (dev_buf && length == 0x180u) {
            uint8_t *mapped = g_fn_devbuf_get_contents(dev_buf);
            if (mapped) {
                uint8_t *ubo = mapped + offset;
                float density = ld_prismal_get_density();
                int scope = g_tls_render_scope;
                int known_kind = g_tls_render_kind;
                int has_known_kind = g_tls_render_kind_known;
#ifdef LD_GLASS_SUPERELLIPSE_H
                if (!has_known_kind) {
                    enum ld_glass_kind k = g_ld_gse_tls_kind;
                    int k_known = (g_ld_gse_tls_kind_known || k != LD_GLASS_KIND_NONE);
                    if (!k_known) {
                        float gx = 0.0f, gy = 0.0f, gz = 0.0f;
                        memcpy(&gx, ubo + 0x10u, 4);
                        memcpy(&gy, ubo + 0x14u, 4);
                        memcpy(&gz, ubo + 0x18u, 4);
                        float pad_px = g_tls_expand_pad_px > 0.0f ? g_tls_expand_pad_px : 0.0f;
                        float eff_gx = fmaxf(gx - 2.0f * pad_px, 2.0f);
                        float eff_gy = fmaxf(gy - 2.0f * pad_px, 2.0f);
                        k = ld_gse_classify_rect(eff_gx / density, eff_gy / density,
                                                 gz / density, gz / density, 0,
                                                 g_ld_gse_widget_corner);
                    }
                    known_kind = (int)k;
                    has_known_kind = 1;
                    scope = ld_prismal_scope_for_kind(k);
                }
#endif
                const struct ld_prismal_snapshot *snapshot = ld_prismal_snapshot_enter();
                const struct ld_prismal_baked_ubo *baked = &snapshot->scope[scope];
                int sharp = g_tls_bound_sharp_tex;

                if (g_tls_is_small_icon && baked->icon_return_fade) {
                    float orig_ox = 0.0f, orig_oy = 0.0f;
                    memcpy(&orig_ox, ubo + 0x00u, sizeof orig_ox);
                    memcpy(&orig_oy, ubo + 0x04u, sizeof orig_oy);
                    g_tls_ubo_orig_ox = isfinite(orig_ox) ? orig_ox : 0.0f;
                    g_tls_ubo_orig_oy = isfinite(orig_oy) ? orig_oy : 0.0f;
                }

                static unsigned logged;
                if (!__atomic_load_n(&logged, __ATOMIC_RELAXED) &&
                    !__atomic_exchange_n(&logged, 1u, __ATOMIC_RELAXED)) {
                    float gx = 0.0f, gy = 0.0f, gz = 0.0f, ix = 0.0f, iy = 0.0f, sx = 0.0f, sy = 0.0f;
                    uint32_t um = 0;
                    int32_t cs = 0;
                    memcpy(&gx, ubo + 0x10u, 4); memcpy(&gy, ubo + 0x14u, 4); memcpy(&gz, ubo + 0x18u, 4);
                    memcpy(&ix, ubo + 0x80u, 4); memcpy(&iy, ubo + 0x84u, 4);
                    memcpy(&sx, ubo + 0x88u, 4); memcpy(&sy, ubo + 0x8cu, 4);
                    memcpy(&um, ubo + 0x90u, 4); memcpy(&cs, ubo + 0x160u, 4);
                    ld_blog("prismal BindUBO first: geo=(%.1f,%.1f,%.1f) invRes=(%.6f,%.6f) scale=(%.2f,%.2f) mask=%u cs=%d density=%.2f sharp=%d blur=%.1f",
                            gx, gy, gz, ix, iy, sx, sy, um, cs, density, sharp, baked->blur_dp);
                }

                ld_prismal_fill_ubo_baked(ubo, baked, density, sharp, known_kind, has_known_kind, g_tls_is_small_icon);
                ld_prismal_snapshot_leave();
                if (g_fn_devbuf_flush) {
                    ld_opt_range_t range = { offset, length, 1u, {0} };
                    g_fn_devbuf_flush(dev_buf, &range);
                }
            }
        }
    } else if (__atomic_load_n(&g_soft_glass_corner_active, __ATOMIC_ACQUIRE) &&
               buffer_view && g_fn_devbuf_get_contents) {
#ifdef LD_GLASS_SUPERELLIPSE_H
        const uint8_t *bv = (const uint8_t *)buffer_view;
        void *dev_buf = *(void *const *)(bv + 0x00u);
        if (!dev_buf) dev_buf = *(void *const *)(bv + 0x10u);
        uint64_t offset = *(const uint64_t *)(bv + 0x18u);
        uint64_t length = *(const uint64_t *)(bv + 0x20u);
        if (dev_buf && length == 0x180u) {
            uint8_t *mapped = g_fn_devbuf_get_contents(dev_buf);
            if (mapped) {
                uint8_t *ubo = mapped + offset;
                float d = ld_prismal_get_density();
                float gx = 0.0f, gy = 0.0f, gz = 0.0f;
                memcpy(&gx, ubo + 0x10u, 4);
                memcpy(&gy, ubo + 0x14u, 4);
                memcpy(&gz, ubo + 0x18u, 4);
                if (isfinite(gx) && isfinite(gy) && gx > 8.0f && gy > 8.0f) {
                    enum ld_glass_kind k = g_tls_render_kind_known
                        ? (enum ld_glass_kind)g_tls_render_kind
                        : (g_ld_gse_tls_kind_known ? g_ld_gse_tls_kind
                           : ld_gse_classify_rect(gx / d, gy / d, gz / d, gz / d, 0,
                                                  g_ld_gse_widget_corner));
                    float min_dim = fminf(gx, gy);
                    float max_dim = fmaxf(gx, gy);
                    float target_dp = 0.0f;
                    if (k == LD_GLASS_KIND_LARGE_FOLDER_2X1) {
                        float c2x1 = g_ld_gse_large_folder_2x1_corner;
                        target_dp = c2x1 > 0.0f ? c2x1 : g_ld_gse_large_folder_corner;
                    } else if (k == LD_GLASS_KIND_LARGE_FOLDER) {
                        target_dp = g_ld_gse_large_folder_corner;
                    } else if (k == LD_GLASS_KIND_WIDGET) {
                        target_dp = g_ld_gse_widget_corner;
                    } else if (k == LD_GLASS_KIND_SMALL_ICON &&
                               min_dim >= 80.0f && max_dim <= 340.0f &&
                               fabsf(gx - gy) < 12.0f) {
                        target_dp = g_ld_gse_small_folder_corner;
                    }
                    if (target_dp > 0.0f &&
                        !(k == LD_GLASS_KIND_WIDGET && gz >= min_dim * 0.45f)) {
                        float cr_px = fminf(target_dp * d, min_dim * 0.5f);
                        ld_write_f32(ubo, 0x18u, cr_px);
                        if (g_fn_devbuf_flush) {
                            ld_opt_range_t range = { offset + 0x18u, 4u, 1u, {0} };
                            g_fn_devbuf_flush(dev_buf, &range);
                        }
                    }
                }
            }
        }
#endif
    }
    return g_orig_bind_ubo(binder, buffer_view);
}

static const char *ld_read_libcxx_str(const uint8_t *s, size_t *out_len) {
    if (!s) return NULL;
    uint8_t tag = s[0];
    if ((tag & 1u) == 0u) {
        if (out_len) *out_len = tag >> 1;
        return (const char *)(s + 1);
    } else {
        size_t len = *(const size_t *)(s + 8);
        const char *ptr = *(const char *const *)(s + 16);
        if (out_len) *out_len = len;
        return ptr;
    }
}

static uintptr_t ld_find_frag_shader_in_desc(uintptr_t desc, const char **out_name, size_t *out_nlen) {
    if (!desc) return 0;
    uintptr_t end_node = desc + 0x38u;
    uintptr_t node = 0;
    memcpy(&node, (const void *)(desc + 0x30u), sizeof node);
    for (unsigned steps = 0; steps < 64 && node && node != end_node; steps++) {
        uint32_t stage = 0;
        memcpy(&stage, (const void *)(node + 0x20u), sizeof stage);
        uintptr_t fn = 0;
        memcpy(&fn, (const void *)(node + 0x28u), sizeof fn);
        if (stage == 2u && fn) {
            if (out_name) *out_name = ld_read_libcxx_str((const uint8_t *)(fn + 0x10u), out_nlen);
            return fn;
        }
        uintptr_t right = 0;
        memcpy(&right, (const void *)(node + 0x08u), sizeof right);
        if (right) {
            node = right;
            for (unsigned s = 0; s < 32; s++) {
                uintptr_t left = 0;
                memcpy(&left, (const void *)(node + 0x00u), sizeof left);
                if (!left) break;
                node = left;
            }
        } else {
            for (unsigned s = 0; s < 32; s++) {
                uintptr_t parent = 0;
                memcpy(&parent, (const void *)(node + 0x10u), sizeof parent);
                if (!parent || parent == end_node) { node = parent; break; }
                /* Save the child before ascending. Comparing the left
                 * child to the already assigned parent skips the actual
                 * in-order successor (including a fragment stage at root). */
                uintptr_t child=node,pleft=0,pright=0;
                memcpy(&pleft, (const void *)(parent + 0x00u), sizeof pleft);
                memcpy(&pright, (const void *)(parent + 0x08u), sizeof pright);
                if(parent==child||(pleft!=child&&pright!=child))return 0;
                node = parent;
                if (pleft == child) break;
            }
        }
    }
    return 0;
}

static void *repl_pipeline_vk_create(void *sret, const void *desc, const void *dev_holder,
                                     const void *lib, int64_t category, const void *sampler) {
    uintptr_t d = (uintptr_t)desc;
    int swapped = 0, family_locked = 0;
    int clip_test_cleared = 0;
    uint8_t saved_depth = 0, saved_front_stencil = 0, saved_back_stencil = 0;
    uintptr_t frag_fn = 0;
    uint64_t saved_mod = 0;

    if (d) {
        size_t nlen = 0;
        const char *fname = NULL;
        frag_fn = ld_find_frag_shader_in_desc(d, &fname, &nlen);
        if (frag_fn) {
            int prismal_on = __atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE);
            int soft_se_on = !prismal_on && __atomic_load_n(&g_soft_glass_se_active, __ATOMIC_ACQUIRE);
            int is_glass_v13 = (fname && nlen >= 12 && strncmp(fname, "mi_glass_v13", 12) == 0);
            int is_legacy = (fname && nlen >= 23 && memcmp(fname + 12, "_f16_legacy", 11) == 0);
            if(is_glass_v13){
                /* Even stock variants must not read a module while another
                 * thread has temporarily replaced it. No render-time lock. */
                if(g_prismal_pipeline_depth++==0)pthread_mutex_lock(&g_prismal_pipeline_lock);
                family_locked=1;
                if(g_home_options.debug_logging){
                    static unsigned logged_variants[2];
                    if(__atomic_fetch_add(&logged_variants[!!is_legacy],1u,__ATOMIC_RELAXED)<2u)
                        ld_blog("prismal pipeline family frag=%.*s legacy=%d prismal=%d",(int)(nlen<80u?nlen:80u),fname,is_legacy,prismal_on);
                }
            }
            if (is_glass_v13 && (prismal_on || (soft_se_on && !is_legacy))) {
                const uint32_t *spv_code = prismal_on ? g_prismal_os4_spv : k_soft_glass_se_spv;
                size_t spv_bytes = prismal_on ? sizeof g_prismal_os4_spv : sizeof k_soft_glass_se_spv;
                uint64_t vk_dev = 0;
                memcpy(&vk_dev, (const void *)(frag_fn + 0x30u), sizeof vk_dev);
                if (vk_dev) {
                    if (!g_prismal_vk_module || g_prismal_vk_device != vk_dev) {
                        void *vk_lib = dlopen("libvulkan.so", RTLD_NOLOAD | RTLD_NOW);
                        if (!vk_lib) vk_lib = dlopen("libvulkan.so", RTLD_NOW);
                        ld_vk_create_sm_fn create_sm = vk_lib
                            ? (ld_vk_create_sm_fn)dlsym(vk_lib, "vkCreateShaderModule")
                            : NULL;
                        if (create_sm) {
                            ld_vk_shader_module_ci_t ci;
                            ci.sType = 16u;
                            ci.pNext = NULL;
                            ci.flags = 0u;
                            ci.codeSize = spv_bytes;
                            ci.pCode = spv_code;
                            uint64_t mod = 0;
                            int32_t vrc = create_sm(vk_dev, &ci, NULL, &mod);
                            ld_blog("%s: fragment shader module creation rc=%d (%zu bytes)",
                                    prismal_on ? "prismal" : "soft_glass_se",(int)vrc,spv_bytes);
                            if (vrc == 0 && mod) {
                                g_prismal_vk_module = mod;
                                g_prismal_vk_device = vk_dev;
                            }
                        } else {
                            ld_blog("prismal: dlsym vkCreateShaderModule failed");
                        }
                    }
                    if (g_prismal_vk_module && g_prismal_vk_device == vk_dev) {
                        memcpy(&saved_mod, (const void *)(frag_fn + 0x48u), sizeof saved_mod);
                        memcpy((void *)(frag_fn + 0x48u), &g_prismal_vk_module, sizeof g_prismal_vk_module);
                        swapped = 1;
                        if (prismal_on) {
                            /* Disable hardware depth/stencil clip test on mi_glass_v13 (Impeller uses
                             * depth-buffer clipping for ClipRRect/ClipRSuperellipse) so expanded
                             * exterior cast shadow & outer rim stroke render unclipped outside the
                             * container; prismal_os4.frag computes the exact analytical superellipse SDF. */
                            saved_depth = *(const uint8_t *)(d + 0x74u);
                            saved_front_stencil = *(const uint8_t *)(d + 0x84u);
                            saved_back_stencil = *(const uint8_t *)(d + 0x94u);
                            if (saved_depth || saved_front_stencil || saved_back_stencil) {
                                *(uint8_t *)(d + 0x74u) = 0;
                                *(uint8_t *)(d + 0x84u) = 0;
                                *(uint8_t *)(d + 0x94u) = 0;
                                clip_test_cleared = 1;
                                if(g_home_options.debug_logging){
                                    static unsigned clip_reported[2];
                                    if(__atomic_exchange_n(&clip_reported[!!is_legacy],1u,__ATOMIC_RELAXED)==0)
                                        ld_blog("prismal: analytic glass clip pipeline legacy=%d",is_legacy);
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    void *ret = g_orig_pipeline_vk_create(sret, desc, dev_holder, lib, category, sampler);
    if (clip_test_cleared && d) {
        *(uint8_t *)(d + 0x74u) = saved_depth;
        *(uint8_t *)(d + 0x84u) = saved_front_stencil;
        *(uint8_t *)(d + 0x94u) = saved_back_stencil;
    }
    if (swapped && frag_fn) {
        memcpy((void *)(frag_fn + 0x48u), &saved_mod, sizeof saved_mod);
    }
    if(family_locked&&--g_prismal_pipeline_depth==0)pthread_mutex_unlock(&g_prismal_pipeline_lock);
    return ret;
}

static void ld_soft_glass_se_install(const struct native_api *api, int enabled)
{
    static int state;
    if (state || !enabled || !api || !api->hook) return;
    if (__atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE)) { state = 2; return; }
    struct ld_hyper_engine_info eng;
    if (!ld_hyper_engine_locate(&eng)) return;
    uintptr_t pipe_addr = ld_he_resolve_sym_or_unique(&eng, "_ZN8impeller10PipelineVK6CreateE",
                                                      LD_HINT_PIPELINE_VK_CREATE,
                                                      ld_pg_pat_pipeline_vk_create, NULL, 8);
    if (!pipe_addr) {
        state = 2;
        ld_blog("soft_glass_se: PipelineVK::Create not found");
        return;
    }
    void *bak = NULL;
    if (api->hook((void *)pipe_addr, (void *)repl_pipeline_vk_create, &bak) == 0 && bak) {
        g_orig_pipeline_vk_create = (void *(*)(void *, const void *, const void *, const void *, int64_t, const void *))bak;
        __atomic_store_n(&g_soft_glass_se_active, 1, __ATOMIC_RELEASE);
        state = 1;
        ld_blog("soft_glass_se: installed PipelineVK::Create=%p (off=0x%lx)",
                (void *)pipe_addr, (unsigned long)(pipe_addr - eng.elf_base));
    } else {
        state = 2;
        ld_blog("soft_glass_se: hook failed");
    }
}

static void ld_soft_glass_corner_install(const struct native_api *api, int enabled)
{
    static int state;
    if (state || !enabled || !api || !api->hook) return;
    if (__atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE)) { state = 2; return; }
    struct ld_hyper_engine_info eng;
    if (!ld_hyper_engine_locate(&eng)) return;
    uintptr_t render_addr = ld_he_resolve_sym_or_unique(&eng, "_ZNK8impeller15MiGlassContents6RenderE",
                                                        LD_HINT_GLASS_CONTENTS_RENDER,
                                                        ld_pg_pat_glass_render, NULL, 16);
    uintptr_t ubo_addr = ld_he_resolve_sym_or_unique(&eng, "_ZN8impeller27MiGlassV13F16FragmentShader7BindUBOE",
                                                     LD_HINT_BIND_UBO,
                                                     ld_pg_pat_bind_ubo, ld_pg_msk_bind_ubo, 8);
    uintptr_t flush_addr = ld_he_resolve_sym_or_unique(&eng, "_ZNK8impeller14DeviceBufferVK5FlushE",
                                                       LD_HINT_DEVICE_BUF_FLUSH,
                                                       ld_pg_pat_devbuf_flush, NULL, 8);
    uintptr_t getc_addr = ld_he_resolve_sym_or_near(&eng, "_ZNK8impeller14DeviceBufferVK13OnGetContentsE",
                                                    LD_HINT_DEVICE_BUF_GET_CONTENTS,
                                                    flush_addr, 0x400u, 0x200u,
                                                    ld_pg_pat_devbuf_get, ld_pg_msk_devbuf_get, 8);
    if (!render_addr || !ubo_addr || !getc_addr || !flush_addr) {
        state = 2;
        ld_blog("soft_glass_corner: resolve failed render=%p ubo=%p getc=%p flush=%p",
                (void *)render_addr, (void *)ubo_addr, (void *)getc_addr, (void *)flush_addr);
        return;
    }
    g_fn_devbuf_get_contents = (uint8_t *(*)(void *))getc_addr;
    g_fn_devbuf_flush = (void (*)(void *, const ld_opt_range_t *))flush_addr;
    int r1 = -1, u1 = -1;
    if (!g_orig_glass_contents_render) {
        void *rbak = NULL;
        if (api->hook((void *)render_addr, (void *)repl_glass_contents_render, &rbak) == 0 && rbak) {
            g_orig_glass_contents_render = (uint8_t (*)(void *, const void *, const void *, void *))rbak;
            ld_pin_code_pages_soft(render_addr, 16);
            r1 = 0;
        }
    } else {
        r1 = 0;
    }
    if (!g_orig_bind_ubo) {
        void *ubak = NULL;
        if (api->hook((void *)ubo_addr, (void *)repl_bind_ubo, &ubak) == 0 && ubak) {
            g_orig_bind_ubo = (uint8_t (*)(void *, void *))ubak;
            u1 = 0;
        }
    } else {
        u1 = 0;
    }
    if (r1 == 0 && u1 == 0) {
        __atomic_store_n(&g_soft_glass_corner_active, 1, __ATOMIC_RELEASE);
        state = 1;
        ld_blog("soft_glass_corner: installed ubo=%p render=%p", (void *)ubo_addr, (void *)render_addr);
    } else {
        state = 2;
        ld_blog("soft_glass_corner: hook failed ubo=%d render=%d", u1, r1);
    }
}

static void ld_prismal_glass_install_ex(const struct native_api *api, int gui_enabled,
                                        const struct ld_prismal_options *initial_opts)
{
    static int state;
    if (initial_opts) {
        ld_glass_sampling_initialize(initial_opts->disable_stationary_downsample,
            initial_opts->icon_downsample, initial_opts->stationary_sampling_scale);
        if (g_scroll_motion_init_fn)
            g_scroll_motion_init_fn(initial_opts->scroll_sampling_cap,
                                    initial_opts->scroll_sampling_scale);
    }
    if (state) return;
    if (!gui_enabled && access(LD_PRISMAL_MARKER, F_OK) != 0) {
        return;
    }
    __atomic_store_n(&g_ld_prismal_sampling_required, 1, __ATOMIC_RELEASE);
    if (initial_opts && initial_opts->ior >= 1.0) {
        pthread_mutex_lock(&g_prismal_conf_lock);
        ld_prismal_publish_opts_locked(initial_opts, NULL);
        pthread_mutex_unlock(&g_prismal_conf_lock);
        __atomic_store_n(&g_prismal_motion_downsample,
                         initial_opts->motion_downsample ? 1 : 0,
                         __ATOMIC_RELEASE);
        __atomic_store_n(&g_prismal_icon_fixed_wallpaper,
                         initial_opts->icon_fixed_wallpaper ? 1 : 0,
                         __ATOMIC_RELEASE);
    }

    struct ld_hyper_engine_info eng;
    if (!ld_hyper_engine_locate(&eng)) return;
    uintptr_t base = eng.elf_base;
#ifdef LD_ICON_SF_RENDERER_H
    /* Before any of the relevant engine entry points are patched. */
    int ws_fade_verified=ld_engine_1383_match(&eng,LD_ENGINE_1383_WS_FADE_SAMPLING,
        "workstation icon fade sampling");
    int ws_motion_verified=ld_engine_1383_match(&eng,LD_ENGINE_1383_WS_MOTION,
        "workstation animation glass bypass");
    if(g_home_options.glass_enabled&&g_home_options.glass_icons&&ld_drawer_parent_install(&eng)&&
       ld_drawer_cache_route_install(api,&eng)){
        __atomic_store_n(&g_drawer_parent_frame_cleanup,ld_drawer_parent_frame_end,__ATOMIC_RELEASE);
        int (*rm_install)(const struct native_api *, const struct ld_hyper_engine_info *) =
            __atomic_load_n(&g_scroll_motion_remove_install_fn, __ATOMIC_ACQUIRE);
        if (rm_install) (void)rm_install(api, &eng);
    }
#endif

    uintptr_t pipe_addr = ld_he_resolve_sym_or_unique(&eng, "_ZN8impeller10PipelineVK6CreateE",
                                                      LD_HINT_PIPELINE_VK_CREATE,
                                                      ld_pg_pat_pipeline_vk_create, NULL, 8);
    uintptr_t tint_addr = ld_he_resolve_sym_or_unique(&eng, "_ZN8impeller19MiGlassFilterHelper18MakeTintedFromBaseE",
                                                      LD_HINT_MAKE_TINTED_FROM_BASE,
                                                      ld_pg_pat_make_tinted, NULL, 8);
    uintptr_t render_addr = ld_he_resolve_sym_or_unique(&eng, "_ZNK8impeller15MiGlassContents6RenderE",
                                                        LD_HINT_GLASS_CONTENTS_RENDER,
                                                        ld_pg_pat_glass_render, NULL, 16);
    uintptr_t ubo_addr = ld_he_resolve_sym_or_unique(&eng, "_ZN8impeller27MiGlassV13F16FragmentShader7BindUBOE",
                                                     LD_HINT_BIND_UBO,
                                                     ld_pg_pat_bind_ubo, ld_pg_msk_bind_ubo, 8);
    uintptr_t mask_addr = ld_he_resolve_sym_or_near(&eng, "_ZN8impeller27MiGlassV13F16FragmentShader12BindUMaskTexE",
                                                    LD_HINT_BIND_U_MASK_TEX,
                                                    ubo_addr, 0x400u, 0x200u,
                                                    ld_pg_pat_bind_mask_tex, ld_pg_msk_bind_mask_tex, 8);
    uintptr_t flush_addr = ld_he_resolve_sym_or_unique(&eng, "_ZNK8impeller14DeviceBufferVK5FlushE",
                                                       LD_HINT_DEVICE_BUF_FLUSH,
                                                       ld_pg_pat_devbuf_flush, NULL, 8);
    uintptr_t getc_addr = ld_he_resolve_sym_or_near(&eng, "_ZNK8impeller14DeviceBufferVK13OnGetContentsE",
                                                    LD_HINT_DEVICE_BUF_GET_CONTENTS,
                                                    flush_addr, 0x400u, 0x200u,
                                                    ld_pg_pat_devbuf_get, ld_pg_msk_devbuf_get, 8);
    uintptr_t sc_addr = ld_he_resolve_sym_or_unique(&eng, "_ZN8impeller12RenderPassVK10SetScissorE",
                                                    LD_HINT_RENDER_PASS_SET_SCISSOR,
                                                    ld_pg_pat_set_scissor, NULL, 8);
#if defined(__aarch64__)
    uintptr_t ct_addr = ld_he_resolve_sym_or_unique(&eng, "_ZN8impeller21MiHyperMaterialEngine15ComposeTexturesE",
                                                    LD_HINT_COMPOSE_TEXTURES,
                                                    ld_pg_pat_compose_textures, NULL, 8);
    int phone_compose_verified = ld_phone_compose_verified(&eng, ct_addr);
    int phone_motion_verified = phone_compose_verified && ld_phone_motion_regions_verified(&eng);
    if(phone_motion_verified) {
        __atomic_store_n(&g_ld_phone_motion_attested_base,base,__ATOMIC_RELEASE);
        ld_blog("phone scroll engine regions verified");
    }
    uintptr_t sl_addr = ld_he_resolve_sym_or_unique(&eng, "_ZN8impeller6Canvas9SaveLayerE",
                                                    LD_HINT_CANVAS_SAVE_LAYER,
                                                    ld_pg_pat_canvas_savelayer, NULL, 8);
#endif

    /* MakeBaseBlur & MakeReflectBlur share the same 8-word prologue and identical hook logic. */
    uintptr_t blur_addrs[2] = {0, 0};
    blur_addrs[0] = ld_he_resolve_sym_prefix(&eng, "_ZN8impeller19MiGlassFilterHelper17MakeBaseBlurImageE");
    blur_addrs[1] = ld_he_resolve_sym_prefix(&eng, "_ZN8impeller19MiGlassFilterHelper20MakeReflectBlurImageE");
    if (!ld_prismal_blur_pair(blur_addrs,NULL,0)) {
        uintptr_t hints[2]={base+LD_HINT_MAKE_BASE_BLUR,base+LD_HINT_MAKE_REFLECT_BLUR};
        int hints_ok=hints[0]!=hints[1];
        for(unsigned i=0;i<2&&hints_ok;i++)hints_ok=hints[i]>=eng.text_start&&hints[i]<eng.text_end&&
            eng.text_end-hints[i]>=32u&&ld_he_match_masked(hints[i],ld_pg_pat_make_blur,NULL,8);
        if(!hints_ok||!ld_prismal_blur_pair(blur_addrs,hints,2)){
            uintptr_t hits[3]={0};
            const size_t count=ld_he_scan_masked_range(eng.text_start,eng.text_end,
                ld_pg_pat_make_blur,NULL,8,hits,3);
            if(!ld_prismal_blur_pair(blur_addrs,hits,count)){
                state=1;
                __atomic_store_n(&g_ld_compose_sampling_capability,LD_SAMPLING_UNSUPPORTED,__ATOMIC_RELEASE);
                ld_blog("Prismal install skipped: blur functions unresolved or ambiguous");
                return;
            }
        }
    }

    if (getc_addr) g_fn_devbuf_get_contents = (uint8_t *(*)(void *))getc_addr;
    if (flush_addr) g_fn_devbuf_flush = (void (*)(void *, const ld_opt_range_t *))flush_addr;

#ifdef LD_ICON_SF_RENDERER_H
    /* Exact binary layout for the clip proof. This runs before installing
     * Render/SetScissor and the other DrawHyperMaterial observations. */
    if(!g_icon_clip_engine_base&&render_addr==base+0xd69e00u&&sc_addr==base+0xe01148u&&
        ld_engine_1383_match(&eng,LD_ENGINE_1383_ICON_CLIP,"icon exterior clip")){
        g_icon_clip_pass_vt_va=0x119e938u;
        g_icon_clip_set_scissor_va=0xe01148u;
        g_icon_clip_scissor_cmd_off=0x2d0u;
        g_icon_clip_viewport_off=0x1958u;
        g_icon_clip_engine_base=base;ld_blog("prismal icon leaf exterior clip exact engine gate ready");
        ld_icon_rect_witness_install(api,&eng);
    } else if(!g_icon_clip_engine_base&&render_addr==base+LD_PHONE_GLASS_CONTENTS_RENDER_VA&&
        sc_addr==base+LD_PHONE_SET_SCISSOR_VA&&ld_phone_icon_clip_regions_verified(&eng)){
        g_icon_clip_pass_vt_va=LD_PHONE_RENDER_PASS_VK_VT_VA;
        g_icon_clip_set_scissor_va=LD_PHONE_SET_SCISSOR_VA;
        g_icon_clip_scissor_cmd_off=LD_PHONE_RENDER_PASS_SCISSOR_CMD_OFF;
        g_icon_clip_viewport_off=LD_PHONE_RENDER_PASS_VIEWPORT_OFF;
        g_icon_clip_engine_base=base;ld_blog("prismal icon leaf exterior clip exact engine gate ready");
        ld_icon_rect_witness_install(api,&eng);
    }
    /* RestoreClipState is independently hashed by the icon clip installer.
     * Only now may the paired optimization patch its function entry. */
    if(g_icon_clip_engine_base==base&&g_ld_drawer_parent_engine_base==base&&
       __atomic_load_n(&g_drawer_cache_route_ready,__ATOMIC_ACQUIRE))
        (void)ld_drawer_pass_reuse_install(api,&eng);
#endif
    int prc = -1, b1 = -1, b2 = -1, t1 = -1, r1 = -1, m1 = -1, u1 = -1, c1 = -1, s1 = -1, sl1 = -1;
    if (api && api->hook) {
        if (pipe_addr) {
            prc = g_orig_pipeline_vk_create ? 0
                : api->hook((void *)pipe_addr, (void *)repl_pipeline_vk_create,
                            (void **)&g_orig_pipeline_vk_create);
        }
        if (blur_addrs[0]) {
            b1 = g_orig_make_base_blur ? 0
                : api->hook((void *)blur_addrs[0], (void *)repl_make_base_blur,
                            (void **)&g_orig_make_base_blur);
        }
        if (blur_addrs[1]) {
            b2 = g_orig_make_reflect_blur ? 0
                : api->hook((void *)blur_addrs[1], (void *)repl_make_reflect_blur,
                            (void **)&g_orig_make_reflect_blur);
        }
        if (tint_addr) {
            t1 = g_orig_make_tinted_from_base ? 0
                : api->hook((void *)tint_addr, (void *)repl_make_tinted_from_base,
                            (void **)&g_orig_make_tinted_from_base);
        }
        if (render_addr) {
            r1 = g_orig_glass_contents_render ? 0
                : api->hook((void *)render_addr, (void *)repl_glass_contents_render,
                            (void **)&g_orig_glass_contents_render);
            if (r1 == 0) ld_pin_code_pages_soft(render_addr, 16);
        }
        if (mask_addr) {
            m1 = g_orig_bind_mask_tex ? 0
                : api->hook((void *)mask_addr, (void *)repl_bind_mask_tex,
                            (void **)&g_orig_bind_mask_tex);
        }
        if (ubo_addr) {
            u1 = g_orig_bind_ubo ? 0
                : api->hook((void *)ubo_addr, (void *)repl_bind_ubo,
                            (void **)&g_orig_bind_ubo);
        }
        if (sc_addr) {
            s1 = g_orig_set_scissor ? 0
                : api->hook((void *)sc_addr, (void *)repl_set_scissor,
                            (void **)&g_orig_set_scissor);
        }
#if defined(__aarch64__)
        if (ct_addr) {
            /* Verify the actual pixel-dimension multiply, not just a generic
             * C++ prologue. Unknown layouts retain the prior 100% override. */
            static const uint32_t compose_scale_words[] = {
                0xbd41dfe7u, 0xbd018be1u, 0x0f879084u,
                0x0ea18884u, 0x0ea1b884u, 0x0ea66483u,
            };
            static const uint32_t compose_scale_store = 0xbd01dfe0u;
            int verified = ct_addr >= eng.text_start && ct_addr <= eng.text_end &&
                eng.text_end - ct_addr >= 0x330u &&
                ld_he_match_masked(ct_addr + 0x54u, &compose_scale_store, NULL, 1) &&
                ld_he_match_masked(ct_addr + 0x318u, compose_scale_words, NULL, 6);
            verified = verified || phone_compose_verified;
            if (!g_orig_compose_textures) {
                __atomic_store_n(&g_ld_compose_scale_verified, verified, __ATOMIC_RELEASE);
                ld_blog("prismal Compose sampling multiplier verified=%d", verified);
            }
            c1 = g_orig_compose_textures ? 0
                : api->hook((void *)ct_addr, (void *)repl_compose_textures,
                            &g_orig_compose_textures);
        }
        if (sl_addr) {
#ifdef LD_ICON_SF_RENDERER_H
            int elide_verified = (ws_motion_verified && sl_addr == base + LD_HINT_CANVAS_SAVE_LAYER) ||
                (phone_motion_verified && sl_addr == base + LD_PHONE_SAVELAYER_VA);
            __atomic_store_n(&g_ld_savelayer_elision_verified, elide_verified, __ATOMIC_RELEASE);
            if (!elide_verified) ld_blog("prismal icon SaveLayer elision disabled: unverified engine");
#endif
            sl1 = g_orig_canvas_savelayer ? 0
                : api->hook((void *)sl_addr, (void *)repl_canvas_savelayer,
                            &g_orig_canvas_savelayer);
        }
#endif
    }

    state = 1;
    if (prc == 0 && b1 == 0 && b2 == 0 && t1 == 0 && r1 == 0 && m1 == 0 && u1 == 0 &&
        g_fn_devbuf_get_contents && g_fn_devbuf_flush) {
        __atomic_store_n(&g_prismal_glass_active, 1, __ATOMIC_RELEASE);
    }
    /* Only publish after this engine was actually located and examined. */
#if defined(__aarch64__)
    int capability = ld_sampling_capability(api && api->hook,
        __atomic_load_n(&g_ld_compose_scale_verified, __ATOMIC_ACQUIRE),
        c1 == 0 && g_orig_compose_textures != NULL &&
        __atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE));
    if (phone_compose_verified && capability == LD_SAMPLING_SUPPORTED) {
        __atomic_store_n(&g_ld_phone_sampling_boot_policy, ld_glass_sampling_snapshot(), __ATOMIC_RELEASE);
        __atomic_store_n(&g_ld_phone_compose_return_pc, base + LD_PHONE_COMPOSE_ACQUIRE_RETURN_VA, __ATOMIC_RELEASE);
        capability = LD_SAMPLING_PHONE_COMPOSE_ONLY;
        ld_blog("phone Compose sampling ready: boot-fixed quality, native animation; scroll transport pending");
    }
    __atomic_store_n(&g_ld_compose_sampling_capability, capability, __ATOMIC_RELEASE);
#endif
#ifdef LD_ICON_SF_RENDERER_H
    __atomic_store_n(&g_ld_ws_icon_fade_sampling_ready,
        ws_fade_verified && c1==0 && g_orig_compose_textures &&
        __atomic_load_n(&g_ld_compose_scale_verified,__ATOMIC_ACQUIRE) &&
        __atomic_load_n(&g_prismal_glass_active,__ATOMIC_ACQUIRE),__ATOMIC_RELEASE);
    ld_blog("workstation icon fade sampling ready=%d",g_ld_ws_icon_fade_sampling_ready);
    if(ws_motion_verified&&__atomic_load_n(&g_prismal_glass_active,__ATOMIC_ACQUIRE))
        __atomic_store_n(&g_ws_glass_motion_engine,base,__ATOMIC_RELEASE);
#endif
    ld_blog("prismal v2.7.9 hooks: pipe=%d baseBlur=%d reflBlur=%d tint=%d render=%d mask=%d ubo=%d sc=%d compose=%d savelayer=%d spv=%zu",
            prc, b1, b2, t1, r1, m1, u1, s1, c1, sl1, sizeof g_prismal_os4_spv);
}

static inline void ld_prismal_glass_install(const struct native_api *api)
{
    ld_prismal_glass_install_ex(api, 0, NULL);
}

#endif /* LD_PRISMAL_GLASS_H */
