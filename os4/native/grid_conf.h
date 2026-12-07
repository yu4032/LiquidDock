/* grid_conf.h — liquiddock-native.conf 的纯 C fail-closed 解析（网格扩展键）
 *
 * 为什么要单独一份解析（而不是用 hooks_dock.c 里的）：
 *   hooks_dock.c 的解析器是编译单元私有的，且本特性不得改它（他人维护）。
 *   这里做**全键集**解析（dock_* / glass / icons / grid_cols / grid_rows / end），
 *   校验规则与 hooks_dock.c 逐条对齐（含未知键/重复键/截断/超长全部拒绝），
 *   并提取网格、图标大小和全屏布局偏移。这样任一侧发现配置损坏时，
 *   两侧都会 fail-closed（整份作废），不会出现「一边开一边关」。
 *
 * ⚠ 协议同步：hooks_dock.c 的已知键集目前**不含** grid_cols / grid_rows，
 *   含网格键的配置会被它整体作废（fail-closed）。hooks_dock.c 的键集需要由其
 *   维护者同步加位（见 native/os4/README.md 配置协议一节的注）。
 *
 * 协议（README「配置协议」为准，此处必须一致）：
 *   dock_offset_y=<float px, 有限值>
 *   dock_offset_x=<float px, 有限值>
 *   glass=0|1
 *   icons=0|1
 *   grid_cols=<2..10>     桌面网格列数（缺省 = 不改）
 *   grid_rows=<2..10>     桌面网格行数（缺省 = 不改）
 *   widget_prevent_stretch=0|1  保持 MAML 小组件声明的宽高比（缺省关闭）
 *   icon_size_enabled=0|1; icon_size_percent=80..120 (缺省100)
 *   debug_logging=0|1 (缺省0；设置里的日志开关)
 *   glass_enabled=0|1
 *   glass_native_<field>=decimal (逐项原生参数，缺键保留系统值)
 *   grid_{landscape,portrait}_{horizontal_distance,top_distance,bottom_distance}=-600..600 dp
 *   grid_{landscape,portrait}_row_gap=-200..400 dp
 *   indicator_{landscape,portrait}_y=-160..160 dp
 *   end=1                 终止行，必须是最后一行
 * grid_cols/grid_rows 必须成对出现；无计数键支持独立的图标大小设置。
 * 每行 LF 结尾的 key=value；行序任意；缺键 = 该特性不生效。
 *
 * fail-closed 规则（任一触发 = 整份配置作废，网格不改，绝不沿用旧值）：
 *   空 / 超 4096B / 无 end=1（截断）/ end=1 后仍有内容 /
 *   未知键 / 重复键 / 值非法 / 行不以 LF 结尾 / 单行超长。
 *
 * 纯 C、无 Android 依赖：hooks_grid.c 与 tools/test_grid_config.c 共用，
 * 测试可在无真机环境直接编译运行。
 */
#ifndef LIQUIDDOCK_GRID_CONF_H
#define LIQUIDDOCK_GRID_CONF_H

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <errno.h>
#include "native_glass_schema.h"
#include "divider_conf.h"

#define LD_GRID_CONF_MAX_BYTES 32768
#define LD_GRID_LINE_MAX       1024  /* 含 LF；支持多目标列表如 widget_resize_targets */

#define LD_GRID_COLS_MIN 2            /* 与 app 层 ConfigSchema.Grid.COLUMNS 一致 */
#define LD_GRID_COLS_MAX 10
#define LD_GRID_ROWS_MIN 2            /* 与 app 层 ConfigSchema.Grid.ROWS 一致 */
#define LD_GRID_ROWS_MAX 10

struct ld_grid_offsets {
    double horizontal, top, bottom, row_gap, indicator_y;
};

struct ld_dock_conf {
    int enabled;
    double width, height, spacing, bottom, corner;
};

struct ld_prismal_options {
    int continuous_corners;
    int show_normals;
    int backlit_enabled;
    double blur;
    double thickness;
    double lens_refraction;
    double refraction_inset;
    double htw;
    double smin_smoothing;
    double backlit_width;
    double ior;
    double normal_strength;
    double dome;
    double depth_effect;
    double chromatic;
    double brightness;
    double caustics;
    double highlight_width;
    double tint_r, tint_g, tint_b, tint_a;
    double base_r, base_g, base_b, base_a;
    double displacement_scale;
    double edge_falloff;
    double fresnel_reflect;
    double dispersion_r, dispersion_b;
    double vibrancy;
    double os4_edge_width_px;
    double os4_reflect_offset_px;
    double os4_reflection_strength;
    double os4_reflection_lighten;
    double os4_directional_angle_range;
    double os4_directional_intensity;
    double os4_directional_opposite_intensity;
    double light_dir_x, light_dir_y;
    double shadow_r, shadow_g, shadow_b, shadow_a;
    double shadow_softness;
    double transmittance;
    double backdrop_scale_x, backdrop_scale_y;
    double parallax_scale;
    double backlit_strength;
    double backlit_extent;
    double backlit_softness;
    double widget_corner;
    double small_folder_corner;
    double large_folder_corner;
    double large_folder_2x1_corner;
    int outer_shadow_enabled;
    double outer_shadow_radius;
    double outer_shadow_offset_y;
    double outer_shadow_r, outer_shadow_g, outer_shadow_b, outer_shadow_a;
    double outer_shadow_light_follow;
    int disable_stationary_downsample;
    int motion_downsample;
    int icon_downsample;
    int icon_return_fade;
    int icon_fixed_wallpaper;
    int icon_backlit_enabled;
    int icon_outer_shadow_enabled;
};

static inline void ld_prismal_options_defaults(struct ld_prismal_options *p)
{
    if (!p) return;
    memset(p, 0, sizeof(*p));
    p->blur = 2.0;
    p->thickness = 18.0;
    p->lens_refraction = 1.3;
    p->refraction_inset = 20.0;
    p->htw = 19.0;
    p->smin_smoothing = 1.8;
    p->backlit_width = 0.4;
    p->ior = 1.55;
    p->normal_strength = 1.15;
    p->dome = 1.30;
    p->depth_effect = 0.0;
    p->chromatic = 26.0;
    p->brightness = 1.08;
    p->caustics = 0.28;
    p->highlight_width = 1.0;
    p->tint_r = 0.0; p->tint_g = 0.0; p->tint_b = 255.0; p->tint_a = 35.0;
    p->base_r = 255.0; p->base_g = 255.0; p->base_b = 255.0; p->base_a = 0.0;
    p->displacement_scale = 1.15;
    p->edge_falloff = 4.0;
    p->fresnel_reflect = 1.98;
    p->dispersion_r = 1.0; p->dispersion_b = 1.0;
    p->vibrancy = 1.28;
    p->os4_edge_width_px = 6.0;
    p->os4_reflect_offset_px = 0.0;
    p->os4_reflection_strength = 0.28;
    p->os4_reflection_lighten = 0.16;
    p->os4_directional_angle_range = 0.52;
    p->os4_directional_intensity = 0.42;
    p->os4_directional_opposite_intensity = 0.14;
    p->light_dir_x = -0.50;
    p->light_dir_y = -0.80;
    p->shadow_r = 255.0; p->shadow_g = 255.0; p->shadow_b = 255.0; p->shadow_a = 35.0;
    p->shadow_softness = 10.0;
    p->transmittance = 1.0;
    p->backdrop_scale_x = 1.0; p->backdrop_scale_y = 1.0;
    p->parallax_scale = 1.0;
    p->backlit_strength = 0.20;
    p->backlit_extent = 1.0;
    p->backlit_softness = 0.68;
    p->outer_shadow_enabled = 0;
    p->outer_shadow_radius = 5.0;
    p->outer_shadow_offset_y = 0.0;
    p->outer_shadow_r = 0.0; p->outer_shadow_g = 0.0; p->outer_shadow_b = 0.0; p->outer_shadow_a = 8.0;
    p->outer_shadow_light_follow = 0.65;
    p->disable_stationary_downsample = 1;
    p->motion_downsample = 1;
    p->icon_downsample = 1;
    p->icon_return_fade = 0;
    p->icon_fixed_wallpaper = 0;
    p->icon_backlit_enabled = -1;
    p->icon_outer_shadow_enabled = -1;
}

struct ld_grid_conf {
    int cols;   /* 0 = 不改（缺键）；否则 [LD_GRID_COLS_MIN, LD_GRID_COLS_MAX] */
    int rows;   /* 0 = 不改（缺键）；否则 [LD_GRID_ROWS_MIN, LD_GRID_ROWS_MAX] */
    int icon_size_enabled, icon_size_percent;
    int dock_icon_size_percent;
    int ws_icon_size_percent;
    int ws_dock_icon_size_percent;
    int folder_icon_size_2x2;
    int folder_icon_size_2x2_9;
    int folder_icon_size_1x2;
    int folder_icon_size_2x1;
    int folder_icon_size_4x2;
    int folder_icon_size_4x2_6x3;
    struct ld_grid_offsets landscape, portrait;
    struct ld_dock_conf dock;
    int glass_enabled;
    int soft_glass_enabled;
    struct ld_prismal_options prismal;
    struct ld_prismal_options prismal_scopes[LD_GLASS_SCOPE_COUNT];
    int debug_logging;  /* settings log switch; gates optional diagnostics */
    int glass_icons, glass_widgets, widget_overrides;
    int hide_mirror_shortcut;
    uint64_t mirror_dock_visible_vaddr;
    size_t mirror_dock_visible_size;
    int large_folder_glass, large_folder_native_outline;
    double glass_icon_size, glass_icon_corner, large_folder_corner, large_folder_2x1_corner;
    struct ld_native_glass_options native_glass;
    struct ld_native_glass_options scoped_glass[LD_GLASS_SCOPE_COUNT];
    int glass_targets_present;
    int hook_safety_enabled;
    uint64_t glass_vaddr[3];
    size_t glass_size[3];
    int passblur_target_present;
    uint64_t passblur_vaddr;
    size_t passblur_size;
    int render_targets_present;
    uint64_t render_vaddr[9];
    size_t render_size[9];
    int glass_observers_present;
    uint64_t glass_obs_vaddr[4];
    size_t glass_obs_size[4];
    int recents_blur_percent;
    int recents_blur_target_present;
    size_t recents_blur_target_count;
    uint64_t recents_blur_vaddr[2];
    size_t recents_blur_size[2];
    int allapps_blur_percent;
    uint64_t allapps_blur_vaddr;
    size_t allapps_blur_size;
    int ws_allapps_blur_percent;
    size_t ws_allapps_blur_target_count;
    uint64_t ws_allapps_blur_vaddr[3];
    size_t ws_allapps_blur_size[3];
    int folder_blur_percent;
    uint64_t folder_blur_vaddr;
    size_t folder_blur_size;
    int shortcut_blur_percent;
    size_t shortcut_blur_target_count;
    uint64_t shortcut_blur_vaddr[2];
    size_t shortcut_blur_size[2];
    int layout_targets_present;
    uint64_t layout_vaddr[2];
    size_t layout_size[2];
    int home_margin_target_present;
    uint64_t home_margin_vaddr;
    size_t home_margin_size;
    int rv_targets_present;
    uint64_t rv_vaddr[2];
    size_t rv_size[2];
    int rv_extra_targets_present;
    size_t rv_extra_target_count;
    uint64_t rv_extra_vaddr[16];
    size_t rv_extra_size[16];
    int big_folder_enabled;
    int big_folder_align_icon;
    int big_folder_title_enabled;
    int folder_preview_inset;
    int folder_grid_cols;
    int folder_grid_rows;
    int folder_target_present;
    uint64_t folder_target_vaddr;
    size_t folder_target_size;
    int folder_pad_targets_present;
    size_t folder_pad_target_count;
    uint64_t folder_pad_vaddr[16];
    size_t folder_pad_size[16];
    int folder_size_targets_present;
    uint64_t folder_size_vaddr[5];
    size_t folder_size_size[5];
    int widget_1x1_to_2x2_enabled;
    int use_drag_material;
    uint64_t blur_degrade_vaddr;
    size_t blur_degrade_size;
    uint64_t blur_better_down_vaddr;
    size_t blur_better_down_size;
    uint64_t widget_corner_vaddr;
    size_t widget_corner_size;
    int widget_prevent_stretch_enabled;
    int widget_geometry_targets_present;
    uint64_t widget_geometry_vaddr[3];
    size_t widget_geometry_size[3];
    int widget_resize_targets_present;
    size_t widget_resize_target_count;
    uint64_t widget_resize_vaddr[21];
    size_t widget_resize_size[21];
    int widget_scale_targets_present;
    size_t widget_scale_target_count;
    uint64_t widget_scale_vaddr[16];
    size_t widget_scale_size[16];
    int folder_grid_targets_present;
    uint64_t folder_grid_vaddr[5];
    size_t folder_grid_size[5];
    int getstream_add_target_present;
    uint64_t getstream_add_vaddr;
    size_t getstream_add_size;
    int glass_scope_targets_present;
    uint64_t glass_scope_vaddr[5];
    size_t glass_scope_size[5];
    int widget_glass_targets_present;
    uint64_t widget_glass_vaddr[3];
    size_t widget_glass_size[3];
    int icon_glass_targets_present;
    uint64_t icon_glass_vaddr[6];
    size_t icon_glass_size[6];
    int divider_targets_present;
    uint64_t divider_vaddr[2];
    size_t divider_size[2];
    int home_opt_targets_present;
    uint64_t home_opt_vaddr[16];
    size_t home_opt_size[16];
    int dock_execute_tx_present;
    uint64_t dock_execute_tx_vaddr;
    size_t dock_execute_tx_size;
    int layout_extra_targets_present;
    uint64_t layout_extra_vaddr[7];
    size_t layout_extra_size[7];
    int widget_resize_clear_target_present;
    uint64_t widget_resize_clear_vaddr;
    size_t widget_resize_clear_size;
    struct ld_ws_conf {
        int dock_custom;
        int taskbar_mode;
        double dock_icon_corner;
        double dock_height;
        double dock_v_offset;
        double dock_icon_land_v_offset;
        double dock_icon_port_v_offset;
        double apps_land_h_offset, apps_land_top, apps_land_bottom, apps_land_ind_y;
        double apps_port_h_offset, apps_port_top, apps_port_bottom, apps_port_ind_y;
        int desktop_sync_normal;
        struct ld_grid_offsets desktop_landscape, desktop_portrait;
    } ws;
    int workstation_targets_present;
    uint64_t workstation_vaddr[9];
    size_t workstation_size[9];
    uint64_t ws_allapps_ind_vaddr;
    size_t ws_allapps_ind_size;
    uint64_t ws_hotseat_bottom_vaddr;
    size_t ws_hotseat_bottom_size;
    uint64_t ws_cal_offset_vaddr;
    size_t ws_cal_offset_size;
    uint64_t ws_allapps_state_vaddr;
    size_t ws_allapps_state_size;
    uint64_t ws_allapps_update_state_vaddr;
    size_t ws_allapps_update_state_size;
    uint64_t ws_page_changed_vaddr;
    size_t ws_page_changed_size;
    uint64_t ws_jump_to_page_vaddr;
    size_t ws_jump_to_page_size;
    uint64_t ws_page_field_vaddr[4];
    size_t ws_page_field_size[4];
    int folder_layout_sync_present;
    uint64_t folder_layout_sync_vaddr[5];
    size_t folder_layout_sync_size[5];
    int folder_open_fix_present;
    uint64_t folder_open_fix_vaddr[6];
    size_t folder_open_fix_size[6];
    int dock_icon_size_target_present;
    size_t dock_icon_size_target_count;
    uint64_t dock_icon_size_vaddr[12];
    size_t dock_icon_size_size[12];
    int folder_preview_dim_present;
    uint64_t folder_preview_dim_vaddr[2];
    size_t folder_preview_dim_size[2];
    int folder_title_anim_present;
    uint64_t folder_title_anim_vaddr[5];
    size_t folder_title_anim_size[5];
    char launcher_apk_path[256];
};

static volatile int g_ws_is_laptop_mode __attribute__((used));
static volatile int g_ws_mode_hint_value __attribute__((used));
static volatile int g_ws_mode_hint_pending __attribute__((used));
static volatile int g_ws_seen_dock_light __attribute__((used));

/* 纯十进制整数（无符号、无空格、无前导零、无多余字符），范围 [lo,hi]；出格 = 非法 */
static inline int ld_grid_parse_int(const char *s, int lo, int hi, int *outv)
{
    int v = 0;
    if (!s || !*s) return 0;
    if (s[0] == '0' && s[1] != '\0') return 0;  /* 非规范写法一律拒绝 */
    for (const char *p = s; *p; p++) {
        if (*p < '0' || *p > '9') return 0;
        if (v > 1000000) return 0;              /* 防溢出（远超合法上限） */
        v = v * 10 + (*p - '0');
    }
    if (v < lo || v > hi) return 0;
    *outv = v;
    return 1;
}

static inline int ld_grid_parse_signed_int(const char *s, int lo, int hi, int *outv)
{
    if (!s || !*s) return 0;
    int sign = 1;
    if (*s == '-') {
        sign = -1;
        ++s;
        if (!*s || *s == '0') return 0;
    }
    int abs_v = 0;
    if (!ld_grid_parse_int(s, 0, 1000000, &abs_v)) return 0;
    int v = sign * abs_v;
    if (v < lo || v > hi) return 0;
    *outv = v;
    return 1;
}

/* 0/1 开关（与 hooks_dock.c 相同：首字节 '0'/'1' 且恰好 2 字节） */
static inline int ld_grid_parse_bool01(const char *s, int *outv)
{
    if (!s || (s[0] != '0' && s[0] != '1') || s[1] != '\0') return 0;
    *outv = s[0] - '0';
    return 1;
}

/* 有限浮点，整串消费（与 hooks_dock.c 相同） */
static inline int ld_grid_parse_double(const char *s, double *outv)
{
    char *end = NULL;
    double v;
    if (!s || !*s) return 0;
    v = strtod(s, &end);
    if (end == s || *end != '\0' || !isfinite(v)) return 0;
    *outv = v;
    return 1;
}

/* Signed decimal accepted by Kotlin Double.toString; hex, whitespace, NaN and infinity rejected. */
static inline int ld_grid_parse_bounded_decimal(const char *s, double lo, double hi, double *outv)
{
    const char *q = s;
    int digits = 0, dots = 0;
    double v;
    if (!q || !*q) return 0;
    if (*q == '-' || *q == '+') ++q;
    for (; *q && *q != 'e' && *q != 'E'; ++q) {
        if (*q >= '0' && *q <= '9') ++digits;
        else if (*q == '.') ++dots;
        else return 0;
    }
    if (digits == 0 || dots > 1) return 0;
    if (*q == 'e' || *q == 'E') {
        int exponent_digits = 0;
        ++q;
        if (*q == '-' || *q == '+') ++q;
        for (; *q >= '0' && *q <= '9'; ++q) ++exponent_digits;
        if (exponent_digits == 0) return 0;
    }
    if (*q != '\0' || !ld_grid_parse_double(s, &v) || v < lo || v > hi) return 0;
    *outv = v;
    return 1;
}

struct ld_prismal_conf_entry {
    const char *name;
    size_t off;
    int is_bool;
    double lo, hi;
};

static inline const struct ld_prismal_conf_entry *ld_prismal_conf_table(size_t *out_n)
{
    static const struct ld_prismal_conf_entry tbl[] = {
        {"prismal_continuous_corners", offsetof(struct ld_prismal_options, continuous_corners), 1, 0, 1},
        {"prismal_show_normals", offsetof(struct ld_prismal_options, show_normals), 1, 0, 1},
        {"prismal_backlit_enabled", offsetof(struct ld_prismal_options, backlit_enabled), 1, 0, 1},
        {"prismal_blur", offsetof(struct ld_prismal_options, blur), 0, 0.0, 60.0},
        {"prismal_thickness", offsetof(struct ld_prismal_options, thickness), 0, 1.0, 60.0},
        {"prismal_lens_refraction", offsetof(struct ld_prismal_options, lens_refraction), 0, 0.0, 8.0},
        {"prismal_refraction_inset", offsetof(struct ld_prismal_options, refraction_inset), 0, 0.0, 80.0},
        {"prismal_htw", offsetof(struct ld_prismal_options, htw), 0, 1.0, 120.0},
        {"prismal_smin_smoothing", offsetof(struct ld_prismal_options, smin_smoothing), 0, 0.0, 24.0},
        {"prismal_backlit_width", offsetof(struct ld_prismal_options, backlit_width), 0, 0.0, 5.0},
        {"prismal_ior", offsetof(struct ld_prismal_options, ior), 0, 1.0, 2.0},
        {"prismal_normal_strength", offsetof(struct ld_prismal_options, normal_strength), 0, 0.0, 3.0},
        {"prismal_dome", offsetof(struct ld_prismal_options, dome), 0, 0.0, 2.0},
        {"prismal_depth_effect", offsetof(struct ld_prismal_options, depth_effect), 0, 0.0, 1.0},
        {"prismal_chromatic", offsetof(struct ld_prismal_options, chromatic), 0, 0.0, 40.0},
        {"prismal_brightness", offsetof(struct ld_prismal_options, brightness), 0, 0.5, 2.0},
        {"prismal_caustics", offsetof(struct ld_prismal_options, caustics), 0, 0.0, 1.0},
        {"prismal_highlight_width", offsetof(struct ld_prismal_options, highlight_width), 0, 0.5, 3.0},
        {"prismal_tint_r", offsetof(struct ld_prismal_options, tint_r), 0, 0.0, 255.0},
        {"prismal_tint_g", offsetof(struct ld_prismal_options, tint_g), 0, 0.0, 255.0},
        {"prismal_tint_b", offsetof(struct ld_prismal_options, tint_b), 0, 0.0, 255.0},
        {"prismal_tint_a", offsetof(struct ld_prismal_options, tint_a), 0, 0.0, 255.0},
        {"prismal_base_r", offsetof(struct ld_prismal_options, base_r), 0, 0.0, 255.0},
        {"prismal_base_g", offsetof(struct ld_prismal_options, base_g), 0, 0.0, 255.0},
        {"prismal_base_b", offsetof(struct ld_prismal_options, base_b), 0, 0.0, 255.0},
        {"prismal_base_a", offsetof(struct ld_prismal_options, base_a), 0, 0.0, 255.0},
        {"prismal_displacement_scale", offsetof(struct ld_prismal_options, displacement_scale), 0, 0.0, 4.0},
        {"prismal_edge_falloff", offsetof(struct ld_prismal_options, edge_falloff), 0, 0.0, 20.0},
        {"prismal_fresnel_reflect", offsetof(struct ld_prismal_options, fresnel_reflect), 0, 0.0, 5.0},
        {"prismal_dispersion_r", offsetof(struct ld_prismal_options, dispersion_r), 0, 0.0, 4.0},
        {"prismal_dispersion_b", offsetof(struct ld_prismal_options, dispersion_b), 0, 0.0, 4.0},
        {"prismal_vibrancy", offsetof(struct ld_prismal_options, vibrancy), 0, 0.0, 3.0},
        {"prismal_os4_edge_width_px", offsetof(struct ld_prismal_options, os4_edge_width_px), 0, 3.0, 64.0},
        {"prismal_os4_reflect_offset_px", offsetof(struct ld_prismal_options, os4_reflect_offset_px), 0, 0.0, 40.0},
        {"prismal_os4_reflection_strength", offsetof(struct ld_prismal_options, os4_reflection_strength), 0, 0.0, 2.0},
        {"prismal_os4_reflection_lighten", offsetof(struct ld_prismal_options, os4_reflection_lighten), 0, 0.0, 1.0},
        {"prismal_os4_directional_angle_range", offsetof(struct ld_prismal_options, os4_directional_angle_range), 0, 0.05, 1.50},
        {"prismal_os4_directional_intensity", offsetof(struct ld_prismal_options, os4_directional_intensity), 0, 0.0, 2.0},
        {"prismal_os4_directional_opposite_intensity", offsetof(struct ld_prismal_options, os4_directional_opposite_intensity), 0, 0.0, 2.0},
        {"prismal_light_dir_x", offsetof(struct ld_prismal_options, light_dir_x), 0, -2.0, 2.0},
        {"prismal_light_dir_y", offsetof(struct ld_prismal_options, light_dir_y), 0, -2.0, 2.0},
        {"prismal_shadow_r", offsetof(struct ld_prismal_options, shadow_r), 0, 0.0, 255.0},
        {"prismal_shadow_g", offsetof(struct ld_prismal_options, shadow_g), 0, 0.0, 255.0},
        {"prismal_shadow_b", offsetof(struct ld_prismal_options, shadow_b), 0, 0.0, 255.0},
        {"prismal_shadow_a", offsetof(struct ld_prismal_options, shadow_a), 0, 0.0, 255.0},
        {"prismal_shadow_softness", offsetof(struct ld_prismal_options, shadow_softness), 0, 0.0, 20.0},
        {"prismal_transmittance", offsetof(struct ld_prismal_options, transmittance), 0, 0.0, 1.0},
        {"prismal_backdrop_scale_x", offsetof(struct ld_prismal_options, backdrop_scale_x), 0, 0.25, 4.0},
        {"prismal_backdrop_scale_y", offsetof(struct ld_prismal_options, backdrop_scale_y), 0, 0.25, 4.0},
        {"prismal_parallax_scale", offsetof(struct ld_prismal_options, parallax_scale), 0, 0.0, 4.0},
        {"prismal_backlit_strength", offsetof(struct ld_prismal_options, backlit_strength), 0, 0.0, 1.0},
        {"prismal_backlit_extent", offsetof(struct ld_prismal_options, backlit_extent), 0, 0.0, 1.0},
        {"prismal_backlit_softness", offsetof(struct ld_prismal_options, backlit_softness), 0, 0.05, 2.0},
        {"prismal_disable_stationary_downsample", offsetof(struct ld_prismal_options, disable_stationary_downsample), 1, 0, 1},
        {"prismal_icon_downsample", offsetof(struct ld_prismal_options, icon_downsample), 1, 0, 1},
        {"prismal_icon_fixed_wallpaper", offsetof(struct ld_prismal_options, icon_fixed_wallpaper), 1, 0, 1},
        {"prismal_widget_corner", offsetof(struct ld_prismal_options, widget_corner), 0, 0.0, 128.0},
        {"prismal_small_folder_corner", offsetof(struct ld_prismal_options, small_folder_corner), 0, 0.0, 128.0},
        {"prismal_outer_shadow_enabled", offsetof(struct ld_prismal_options, outer_shadow_enabled), 1, 0, 1},
        {"prismal_outer_shadow_radius", offsetof(struct ld_prismal_options, outer_shadow_radius), 0, 0.0, 24.0},
        {"prismal_outer_shadow_offset_y", offsetof(struct ld_prismal_options, outer_shadow_offset_y), 0, -16.0, 16.0},
        {"prismal_outer_shadow_r", offsetof(struct ld_prismal_options, outer_shadow_r), 0, 0.0, 255.0},
        {"prismal_outer_shadow_g", offsetof(struct ld_prismal_options, outer_shadow_g), 0, 0.0, 255.0},
        {"prismal_outer_shadow_b", offsetof(struct ld_prismal_options, outer_shadow_b), 0, 0.0, 255.0},
        {"prismal_outer_shadow_a", offsetof(struct ld_prismal_options, outer_shadow_a), 0, 0.0, 255.0},
        {"prismal_outer_shadow_light_follow", offsetof(struct ld_prismal_options, outer_shadow_light_follow), 0, 0.0, 1.0},
        {"prismal_icon_backlit_enabled", offsetof(struct ld_prismal_options, icon_backlit_enabled), 1, 0, 1},
        {"prismal_icon_outer_shadow_enabled", offsetof(struct ld_prismal_options, icon_outer_shadow_enabled), 1, 0, 1},
        {"prismal_motion_downsample", offsetof(struct ld_prismal_options, motion_downsample), 1, 0, 1},
        {"prismal_icon_return_fade", offsetof(struct ld_prismal_options, icon_return_fade), 1, 0, 1},
    };
    *out_n = sizeof(tbl) / sizeof(tbl[0]);
    return tbl;
}

/* Match `suffix` against `tbl[i].name + 8` (after "prismal_"). */
static inline int ld_prismal_conf_kv_suffix(const char *suffix, const char *val,
                                            struct ld_prismal_options *p, uint64_t seen[2])
{
    size_t n = 0;
    const struct ld_prismal_conf_entry *tbl = ld_prismal_conf_table(&n);
    for (size_t i = 0; i < n; ++i) {
        if (strcmp(suffix, tbl[i].name + 8) != 0) continue;
        size_t word = i >> 6;
        uint64_t bit = 1ull << (i & 63u);
        if (word >= 2u || (seen[word] & bit)) return -1;
        seen[word] |= bit;
        if (tbl[i].is_bool) {
            if (strcmp(val, "0") != 0 && strcmp(val, "1") != 0) return -1;
            *(int *)((uint8_t *)p + tbl[i].off) = (val[0] == '1') ? 1 : 0;
            return 1;
        } else {
            double v = 0;
            const char *q = val;
            int digits = 0, frac = 0, dot = 0;
            if (!q || !*q) return -1;
            if (*q == '-' || *q == '+') ++q;
            for (; *q; ++q) {
                if (*q >= '0' && *q <= '9') { ++digits; if (dot) ++frac; }
                else if (*q == '.' && !dot) dot = 1;
                else return -1;
            }
            if (digits == 0 || (dot && frac == 0)) return -1;
            char *endp = NULL;
            errno = 0;
            v = strtod(val, &endp);
            if (errno || !endp || *endp != '\0' || !isfinite(v) || v < tbl[i].lo || v > tbl[i].hi) return -1;
            *(double *)((uint8_t *)p + tbl[i].off) = v;
            return 1;
        }
    }
    return 0;
}

static inline int ld_prismal_conf_kv(const char *key, const char *val,
                                     struct ld_prismal_options *p, uint64_t seen[2])
{
    if (!key || strncmp(key, "prismal_", 8) != 0) return 0;
    return ld_prismal_conf_kv_suffix(key + 8, val, p, seen);
}

static inline void ld_prismal_inherit_unset(struct ld_prismal_options *dst,
                                            const struct ld_prismal_options *base,
                                            const uint64_t seen[2])
{
    size_t n = 0;
    const struct ld_prismal_conf_entry *tbl = ld_prismal_conf_table(&n);
    for (size_t i = 0; i < n; ++i) {
        size_t word = i >> 6;
        uint64_t bit = 1ull << (i & 63u);
        if (word < 2u && (seen[word] & bit)) continue;
        size_t sz = tbl[i].is_bool ? sizeof(int) : sizeof(double);
        memcpy((uint8_t *)dst + tbl[i].off, (const uint8_t *)base + tbl[i].off, sz);
    }
    dst->large_folder_corner = base->large_folder_corner;
    dst->large_folder_2x1_corner = base->large_folder_2x1_corner;
}

/* Plain decimal only (no exponent, whitespace, NaN or infinity). */
static inline int ld_grid_parse_plain_decimal(const char *s, double lo, double hi, double *outv)
{
    const char *p=s;
    int digits=0, fraction_digits=0, dot=0;
    double v;
    if(!p || !*p) return 0;
    if(*p=='-' || *p=='+') ++p;
    for(;*p;++p) {
        if(*p>='0' && *p<='9') { ++digits; if(dot) ++fraction_digits; }
        else if(*p=='.' && !dot) dot=1;
        else return 0;
    }
    if(digits==0 || (dot && fraction_digits==0) || !ld_grid_parse_double(s,&v)
            || v<lo || v>hi) return 0;
    *outv=v;
    return 1;
}



/* AOT addresses extracted from the installed Launcher .gnu_debugdata by the
 * module app. Address bounds are checked against mapped executable segments;
 * optional exact-build checks are controlled by hook_safety_enabled. */
static inline int ld_grid_parse_aot_targets_ex(const char *s,uint64_t *vaddr,size_t *bytes,size_t count,size_t max_bytes,int allow_zero)
{
    if(!s || !*s) return 0;
    const char *p=s;
    if(count<1 || count>32) return 0;
    for(size_t i=0;i<count;i++) {
        if(p[0]!='0' || p[1]!='x') return 0;
        p+=2;
        if(!((*p>='0' && *p<='9') || (*p>='a' && *p<='f'))) return 0;
        const char *start=p;
        errno=0;
        char *end=NULL;
        unsigned long long address=strtoull(p,&end,16);
        if(errno || end==p || *end!=':' || (size_t)(end-start)>12) return 0;
        p=end+1;
        size_t length=0;
        const char *last=p;
        while(*p>='0' && *p<='9') {
            if(length>max_bytes) return 0;
            length=length*10+(size_t)(*p-'0');
            p++;
        }
        if(p==last || (*last=='0' && p-last>1)) return 0;
        if(allow_zero && address==0 && length==0) {
            vaddr[i]=0;
            bytes[i]=0;
        } else {
            if(address<0x4000 || address%4 || length<8 || length>max_bytes
                    || address>UINTPTR_MAX
                    || (uintptr_t)length>UINTPTR_MAX-(uintptr_t)address)
                return 0;
            vaddr[i]=(uint64_t)address;
            bytes[i]=length;
        }
        if(i+1<count) {
            if(*p!=',') return 0;
            p++;
        } else if(*p!='\0') return 0;
    }
    for(size_t i=0;i<count;i++)
        for(size_t j=i+1;j<count;j++)
            if(vaddr[i]!=0 && vaddr[i]==vaddr[j]) return 0;
    return 1;
}
static inline int ld_grid_parse_aot_targets_max(const char *s,uint64_t *vaddr,size_t *bytes,size_t count,size_t max_bytes)
{
    return ld_grid_parse_aot_targets_ex(s,vaddr,bytes,count,max_bytes,0);
}
static inline int ld_grid_parse_aot_targets(const char *s,uint64_t *vaddr,size_t *bytes,size_t count)
{
    return ld_grid_parse_aot_targets_max(s,vaddr,bytes,count,2048);
}

/* 解析整份配置文本（内存版）。成功 = 1 并写 *out；任何违规 = 0 且 *out 清零。
 * len 含全部字节；文本中每行必须以 LF 结尾（含最后一行）。 */
static inline int ld_grid_conf_parse(const char *buf, size_t len, struct ld_grid_conf *out)
{
    struct ld_grid_conf c = {0};
    c.icon_size_percent = 100;
    c.dock_icon_size_percent = 100;
    c.ws_icon_size_percent = 100;
    c.ws_dock_icon_size_percent = 100;
    c.folder_icon_size_2x2 = 100;
    c.folder_icon_size_2x2_9 = 100;
    c.folder_icon_size_1x2 = 100;
    c.folder_icon_size_2x1 = 100;
    c.folder_icon_size_4x2 = 100;
    c.folder_icon_size_4x2_6x3 = 100;
    c.recents_blur_percent = 100;
    c.allapps_blur_percent = 100;
    c.ws_allapps_blur_percent = 100;
    c.folder_blur_percent = 100;
    c.shortcut_blur_percent = 100;
    ld_prismal_options_defaults(&c.prismal);
    for (int s = 0; s < LD_GLASS_SCOPE_COUNT; ++s) ld_prismal_options_defaults(&c.prismal_scopes[s]);
    uint64_t prismal_seen[2] = {0, 0};
    uint64_t prismal_scope_seen[LD_GLASS_SCOPE_COUNT][2];
    memset(prismal_scope_seen, 0, sizeof prismal_scope_seen);
    int soft_glass_seen = 0;
    uint64_t seen = 0;  /* bit0=dock_offset_y bit1=dock_offset_x bit2=glass bit3=icons
                           bit4=grid_cols bit5=grid_rows bit6=end */
    uint32_t divider_seen = 0;   /* 分隔线字段查重（定义见 divider_conf.h） */
    uint32_t ws_seen = 0;        /* 工作台字段查重 */
    unsigned mirror_seen = 0;
    uint32_t extra_seen = 0;     /* 扩展字段查重 */
    int ok = 0;
    c.large_folder_glass = 1;
    c.large_folder_native_outline = 1;
    c.ws.desktop_sync_normal = 1;

    // A binary NUL could make strcmp/strchr accept only a prefix of an
    // otherwise invalid line. The config is a strict LF-delimited text protocol.
    if (buf && len > 0 && len <= LD_GRID_CONF_MAX_BYTES &&
        memchr(buf, '\0', len) == NULL) {
        const char *p = buf, *end = buf + len;
        int done = 0, bad = 0;
        while (p < end && !bad && !done) {
            const char *nl = memchr(p, '\n', (size_t)(end - p));
            size_t linelen;
            if (!nl) { bad = 1; break; }                 /* 行不以 LF 结尾（截断） */
            linelen = (size_t)(nl - p) + 1;
            if (linelen > LD_GRID_LINE_MAX) { bad = 1; break; }   /* 超长行 */
            {
                char line[LD_GRID_LINE_MAX];
                char *eq, *key, *val;
                memcpy(line, p, linelen - 1);
                line[linelen - 1] = '\0';
                p = nl + 1;

                eq = strchr(line, '=');
                if (!eq || eq == line) { bad = 1; break; }
                *eq = '\0';
                key = line;
                val = eq + 1;

                if (strcmp(key, "dock_offset_y") == 0 ||
                    strcmp(key, "dock_offset_x") == 0) {
                    /* 判别字符 'y'/'x' 在下标 12（"dock_offset_" 恰好 12 字符）。
                     * 注：hooks_dock.c 用的是 key[11]，两个 dock 键会撞同一个
                     * 重复键位（同时出现即整份作废）—— 那是它的既有问题，
                     * 本文件不复刻，正确判别放这里。 */
                    unsigned bit = (key[12] == 'y') ? 1u : 2u;
                    double dv;
                    if (seen & bit) { bad = 1; break; }
                    if (!ld_grid_parse_double(val, &dv)) { bad = 1; break; }
                    seen |= bit;
                } else if (strcmp(key, "glass") == 0 || strcmp(key, "icons") == 0) {
                    unsigned bit = (key[0] == 'g') ? 4u : 8u;
                    int bv;
                    if (seen & bit) { bad = 1; break; }
                    if (!ld_grid_parse_bool01(val, &bv)) { bad = 1; break; }
                    seen |= bit;
                } else if (strcmp(key, "grid_cols") == 0) {
                    if (seen & 16u) { bad = 1; break; }
                    if (!ld_grid_parse_int(val, LD_GRID_COLS_MIN, LD_GRID_COLS_MAX,
                                           &c.cols)) { bad = 1; break; }
                    seen |= 16u;
                } else if (strcmp(key, "grid_rows") == 0) {
                    if (seen & 32u) { bad = 1; break; }
                    if (!ld_grid_parse_int(val, LD_GRID_ROWS_MIN, LD_GRID_ROWS_MAX,
                                           &c.rows)) { bad = 1; break; }
                    seen |= 32u;
                } else if (strcmp(key, "glass_observers") == 0) {
                    if ((seen & (1u << 28)) ||
                        !ld_grid_parse_aot_targets(val,c.glass_obs_vaddr,c.glass_obs_size,4)) {
                        bad=1; break;
                    }
                    c.glass_observers_present=1;
                    seen |= 1u << 28;
                } else if (strcmp(key, "glass_targets") == 0) {
                    if ((seen & (1u << 27)) ||
                            !ld_grid_parse_aot_targets(val,c.glass_vaddr,c.glass_size,3)) {
                        bad=1; break;
                    }
                    c.glass_targets_present=1;
                    seen |= 1u << 27;
                } else if (strcmp(key, "passblur_target") == 0) {
                    if ((seen & (1ull << 35)) ||
                        !ld_grid_parse_aot_targets(val,&c.passblur_vaddr,&c.passblur_size,1)) {
                        bad=1; break;
                    }
                    c.passblur_target_present=1;
                    seen |= 1ull << 35;
                } else if (strcmp(key, "render_targets") == 0) {
                    if ((seen & (1ull << 36)) ||
                        !ld_grid_parse_aot_targets(val,c.render_vaddr,c.render_size,9)) {
                        bad=1; break;
                    }
                    c.render_targets_present=1;
                    seen |= 1ull << 36;
                } else if (strcmp(key, "recents_blur_percent") == 0) {
                    int value;
                    if ((seen & (1ull << 37)) || !ld_grid_parse_int(val, 0, 100, &value)) {
                        bad=1; break;
                    }
                    c.recents_blur_percent=value;
                    seen |= 1ull << 37;
                } else if (strcmp(key, "allapps_blur_percent") == 0) {
                    int value;
                    if (!ld_grid_parse_int(val, 0, 100, &value)) {
                        bad=1; break;
                    }
                    c.allapps_blur_percent=value;
                } else if (strcmp(key, "allapps_blur_target") == 0) {
                    uint64_t va=0; size_t sz=0;
                    if (ld_grid_parse_aot_targets(val, &va, &sz, 1)) {
                        c.allapps_blur_vaddr=va; c.allapps_blur_size=sz;
                    }
                } else if (strcmp(key, "ws_allapps_blur_percent") == 0) {
                    int value;
                    if (!ld_grid_parse_int(val, 0, 100, &value)) {
                        bad=1; break;
                    }
                    c.ws_allapps_blur_percent=value;
                } else if (strcmp(key, "ws_allapps_blur_target") == 0) {
                    size_t n = 1;
                    for (const char *p = val; *p; p++) if (*p == ',') n++;
                    if (n <= 3 && ld_grid_parse_aot_targets(val, c.ws_allapps_blur_vaddr, c.ws_allapps_blur_size, n)) {
                        c.ws_allapps_blur_target_count=n;
                    }
                } else if (strcmp(key, "folder_blur_percent") == 0) {
                    int value;
                    if (!ld_grid_parse_int(val, 0, 100, &value)) {
                        bad=1; break;
                    }
                    c.folder_blur_percent=value;
                } else if (strcmp(key, "folder_blur_target") == 0) {
                    uint64_t va=0; size_t sz=0;
                    if (ld_grid_parse_aot_targets(val, &va, &sz, 1)) {
                        c.folder_blur_vaddr=va; c.folder_blur_size=sz;
                    }
                } else if (strcmp(key, "shortcut_blur_percent") == 0) {
                    int value;
                    if (!ld_grid_parse_int(val, 0, 100, &value)) {
                        bad=1; break;
                    }
                    c.shortcut_blur_percent=value;
                } else if (strcmp(key, "shortcut_blur_targets") == 0) {
                    size_t n = strchr(val, ',') ? 2 : 1;
                    if (ld_grid_parse_aot_targets(val, c.shortcut_blur_vaddr, c.shortcut_blur_size, n)) {
                        c.shortcut_blur_target_count=n;
                    }
                } else if (strcmp(key, "recents_blur_target") == 0) {
                    size_t n = strchr(val, ',') ? 2 : 1;
                    if ((seen & (1ull << 38)) ||
                        !ld_grid_parse_aot_targets(val, c.recents_blur_vaddr, c.recents_blur_size, n)) {
                        bad=1; break;
                    }
                    c.recents_blur_target_present=1;
                    c.recents_blur_target_count=n;
                    seen |= 1ull << 38;
                } else if (strcmp(key, "layout_targets") == 0) {
                    if ((seen & (1ull << 39)) ||
                        !ld_grid_parse_aot_targets(val, c.layout_vaddr, c.layout_size, 2)) {
                        bad=1; break;
                    }
                    c.layout_targets_present=1;
                    seen |= 1ull << 39;
                } else if (strcmp(key, "home_margin_target") == 0) {
                    if ((seen & (1ull << 40)) ||
                        !ld_grid_parse_aot_targets(val, &c.home_margin_vaddr, &c.home_margin_size, 1)) {
                        bad=1; break;
                    }
                    c.home_margin_target_present=1;
                    seen |= 1ull << 40;
                } else if (strcmp(key, "hide_mirror_shortcut") == 0) {
                    if ((mirror_seen & 1u) || !ld_grid_parse_bool01(val, &c.hide_mirror_shortcut)) {
                        bad=1; break;
                    }
                    mirror_seen |= 1u;
                } else if (strcmp(key, "mirror_dock_visible_target") == 0) {
                    if ((mirror_seen & 2u) ||
                        !ld_grid_parse_aot_targets(val, &c.mirror_dock_visible_vaddr,
                                                   &c.mirror_dock_visible_size, 1)) {
                        bad=1; break;
                    }
                    mirror_seen |= 2u;
                } else if (strcmp(key, "rv_targets") == 0) {
                    if ((seen & (1ull << 41)) ||
                        !ld_grid_parse_aot_targets_max(val, c.rv_vaddr, c.rv_size, 2, 65536)) {
                        bad=1; break;
                    }
                    c.rv_targets_present=1;
                    seen |= 1ull << 41;
                } else if (strcmp(key, "rv_extra_targets") == 0) {
                    size_t n = 1;
                    for (const char *q = val; *q; q++) if (*q == ',') n++;
                    if (c.rv_extra_targets_present || (n != 7u && n != 9u && n != 12u && n != 13u) ||
                        !ld_grid_parse_aot_targets_max(val, c.rv_extra_vaddr, c.rv_extra_size, n, 65536)) {
                        bad=1; break;
                    }
                    c.rv_extra_targets_present=1;
                    c.rv_extra_target_count=n;
                } else if (strcmp(key, "big_folder_title_enabled") == 0) {
                    if ((seen & (1ull << 58)) ||
                        !ld_grid_parse_bool01(val, &c.big_folder_title_enabled)) {
                        bad=1; break;
                    }
                    seen |= 1ull << 58;
                } else if (strcmp(key, "big_folder_align_icon") == 0) {
                    if ((seen & (1ull << 60)) ||
                        !ld_grid_parse_bool01(val, &c.big_folder_align_icon)) {
                        bad=1; break;
                    }
                    seen |= 1ull << 60;
                } else if (strcmp(key, "folder_preview_inset") == 0) {
                    if ((seen & (1ull << 59)) ||
                        !ld_grid_parse_signed_int(val, -24, 32, &c.folder_preview_inset)) {
                        bad=1; break;
                    }
                    seen |= 1ull << 59;
                } else if (strcmp(key, "big_folder_enabled") == 0) {
                    int value;
                    if ((seen & (1ull << 42)) || !ld_grid_parse_bool01(val,&value)) {
                        bad=1; break;
                    }
                    c.big_folder_enabled=value;
                    seen |= 1ull << 42;
                } else if (strcmp(key, "folder_grid_cols") == 0) {
                    int value;
                    if (!ld_grid_parse_int(val, 2, 8, &value)) {
                        bad=1; break;
                    }
                    c.folder_grid_cols = value;
                } else if (strcmp(key, "folder_grid_rows") == 0) {
                    int value;
                    if (!ld_grid_parse_int(val, 2, 8, &value)) {
                        bad=1; break;
                    }
                    c.folder_grid_rows = value;
                } else if (strcmp(key, "folder_target") == 0) {
                    if ((seen & (1ull << 43)) ||
                        !ld_grid_parse_aot_targets(val, &c.folder_target_vaddr, &c.folder_target_size, 1)) {
                        bad=1; break;
                    }
                    c.folder_target_present=1;
                    seen |= 1ull << 43;
                } else if (strcmp(key, "folder_pad_targets") == 0) {
                    size_t n = 1;
                    for (const char *q = val; *q; q++) {
                        if (*q == ',') n++;
                    }
                    if ((seen & (1ull << 44)) || n == 0 || n > 16 ||
                        !ld_grid_parse_aot_targets_max(val, c.folder_pad_vaddr, c.folder_pad_size, n, 65536)) {
                        bad=1; break;
                    }
                    c.folder_pad_targets_present=1;
                    c.folder_pad_target_count=n;
                    seen |= 1ull << 44;
                } else if (strcmp(key, "folder_size_targets") == 0) {
                    if (seen & (1ull << 57)) { bad=1; break; }
                    c.folder_size_targets_present=ld_grid_parse_aot_targets_max(
                            val, c.folder_size_vaddr, c.folder_size_size, 3, 65536);
                    if (!c.folder_size_targets_present)
                        c.folder_size_targets_present=ld_grid_parse_aot_targets_max(
                                val, c.folder_size_vaddr, c.folder_size_size, 2, 65536);
                    if (!c.folder_size_targets_present) {
                        /* Ignore previous experimental target sets until settings republishes. */
                        int old_count = 1;
                        for (const char *q = val; *q; ++q) if (*q == ',') ++old_count;
                        if (old_count < 3 || old_count > 5
                                || !ld_grid_parse_aot_targets_max(val, c.folder_size_vaddr,
                                                               c.folder_size_size, old_count, 65536)) {
                            bad=1; break;
                        }
                    }
                    seen |= 1ull << 57;
                } else if (strcmp(key, "widget_1x1_to_2x2") == 0) {
                    int value;
                    if ((seen & (1ull << 45)) || !ld_grid_parse_bool01(val,&value)) {
                        bad=1; break;
                    }
                    c.widget_1x1_to_2x2_enabled=value;
                    seen |= 1ull << 45;
                } else if (strcmp(key, "widget_prevent_stretch") == 0) {
                    int value;
                    if ((seen & (1ull << 56)) || !ld_grid_parse_bool01(val,&value)) {
                        bad=1; break;
                    }
                    c.widget_prevent_stretch_enabled=value;
                    seen |= 1ull << 56;
                } else if (strcmp(key, "use_drag_material") == 0) {
                    int value=0;
                    if (!ld_grid_parse_int(val, 0, 1, &value)) { bad=1; break; }
                    c.use_drag_material = value;
                    if (!(prismal_seen[0] & (1ull << 53))) c.prismal.disable_stationary_downsample = value;
                } else if (strcmp(key, "blur_degrade_target") == 0) {
                    uint64_t va=0; size_t sz=0;
                    if (ld_grid_parse_aot_targets(val, &va, &sz, 1)) {
                        c.blur_degrade_vaddr=va; c.blur_degrade_size=sz;
                    }
                } else if (strcmp(key, "blur_better_down_target") == 0) {
                    uint64_t va=0; size_t sz=0;
                    if (ld_grid_parse_aot_targets(val, &va, &sz, 1)) {
                        c.blur_better_down_vaddr=va; c.blur_better_down_size=sz;
                    }
                } else if (strcmp(key, "widget_corner_target") == 0) {
                    uint64_t va=0; size_t sz=0;
                    if (ld_grid_parse_aot_targets(val, &va, &sz, 1)) {
                        c.widget_corner_vaddr=va; c.widget_corner_size=sz;
                    }
                } else if (strcmp(key, "widget_geometry_targets") == 0) {
                    if (ld_grid_parse_aot_targets_max(val, c.widget_geometry_vaddr,
                            c.widget_geometry_size, 3, 65536)) {
                        c.widget_geometry_targets_present = 1;
                    }
                } else if (strcmp(key, "widget_resize_targets") == 0) {
                    if (seen & (1ull << 46)) {
                        bad=1; break;
                    }
                    if (ld_grid_parse_aot_targets_max(val, c.widget_resize_vaddr, c.widget_resize_size, 21, 65536)) {
                        c.widget_resize_target_count=21;
                    } else if (ld_grid_parse_aot_targets_max(val, c.widget_resize_vaddr, c.widget_resize_size, 20, 65536)) {
                        c.widget_resize_target_count=20;
                    } else {
                        bad=1; break;
                    }
                    c.widget_resize_targets_present=1;
                    seen |= 1ull << 46;
                } else if (strcmp(key, "widget_scale_targets") == 0) {
                    if (extra_seen & (1u << 16)) {
                        bad=1; break;
                    }
                    if (ld_grid_parse_aot_targets_ex(val, c.widget_scale_vaddr, c.widget_scale_size, 16, 65536, 1)) {
                        c.widget_scale_target_count=16;
                    } else if (ld_grid_parse_aot_targets_ex(val, c.widget_scale_vaddr, c.widget_scale_size, 15, 65536, 1)) {
                        c.widget_scale_target_count=15;
                    } else if (ld_grid_parse_aot_targets_ex(val, c.widget_scale_vaddr, c.widget_scale_size, 14, 65536, 1)) {
                        c.widget_scale_target_count=14;
                    } else if (ld_grid_parse_aot_targets_ex(val, c.widget_scale_vaddr, c.widget_scale_size, 13, 65536, 1)) {
                        c.widget_scale_target_count=13;
                    } else {
                        bad=1; break;
                    }
                    c.widget_scale_targets_present=1;
                    extra_seen |= 1u << 16;
                } else if (strcmp(key, "folder_grid_targets") == 0) {
                    if ((seen & (1ull << 47)) ||
                        !ld_grid_parse_aot_targets_max(val, c.folder_grid_vaddr, c.folder_grid_size, 5, 65536)) {
                        bad=1; break;
                    }
                    c.folder_grid_targets_present=1;
                    seen |= 1ull << 47;
                } else if (strcmp(key, "getstream_add_target") == 0) {
                    if ((seen & (1ull << 48)) ||
                        !ld_grid_parse_aot_targets(val, &c.getstream_add_vaddr, &c.getstream_add_size, 1)) {
                        bad=1; break;
                    }
                    c.getstream_add_target_present=1;
                    seen |= 1ull << 48;
                } else if (strcmp(key, "glass_scope_targets") == 0) {
                    if ((seen & (1ull << 49)) ||
                        !ld_grid_parse_aot_targets_max(val, c.glass_scope_vaddr, c.glass_scope_size, 5, 65536)) {
                        bad=1; break;
                    }
                    c.glass_scope_targets_present=1;
                    seen |= 1ull << 49;
                } else if (strcmp(key, "widget_glass_targets") == 0) {
                    if ((seen & (1ull << 50)) ||
                        !ld_grid_parse_aot_targets_max(val, c.widget_glass_vaddr, c.widget_glass_size, 3, 65536)) {
                        bad=1; break;
                    }
                    c.widget_glass_targets_present=1;
                    seen |= 1ull << 50;
                } else if (strcmp(key, "icon_glass_targets") == 0) {
                    if ((seen & (1ull << 51)) ||
                        !ld_grid_parse_aot_targets_max(val, c.icon_glass_vaddr, c.icon_glass_size, 6, 65536)) {
                        bad=1; break;
                    }
                    c.icon_glass_targets_present=1;
                    seen |= 1ull << 51;
                } else if (strcmp(key, "divider_targets") == 0) {
                    if ((seen & (1ull << 52)) ||
                        !ld_grid_parse_aot_targets_max(val, c.divider_vaddr, c.divider_size, 2, 65536)) {
                        bad=1; break;
                    }
                    c.divider_targets_present=1;
                    seen |= 1ull << 52;
                } else if (strcmp(key, "launcher_apk_path") == 0) {
                    size_t len = strlen(val);
                    if (len == 0 || len >= sizeof c.launcher_apk_path || val[0] != '/') {
                        bad = 1; break;
                    }
                    memcpy(c.launcher_apk_path, val, len + 1);
                } else if (strcmp(key, "home_opt_targets") == 0) {
                    if ((seen & (1ull << 53)) ||
                        (!ld_grid_parse_aot_targets_max(val, c.home_opt_vaddr, c.home_opt_size, 16, 65536) &&
                         !ld_grid_parse_aot_targets_max(val, c.home_opt_vaddr, c.home_opt_size, 13, 65536) &&
                         !ld_grid_parse_aot_targets_max(val, c.home_opt_vaddr, c.home_opt_size, 11, 65536))) {
                        bad=1; break;
                    }
                    c.home_opt_targets_present=1;
                    seen |= 1ull << 53;
                } else if (strcmp(key, "dock_execute_tx_target") == 0) {
                    uint64_t tv = 0;
                    size_t ts = 0;
                    if (!c.dock_execute_tx_present &&
                        ld_grid_parse_aot_targets_max(val, &tv, &ts, 1, 65536)) {
                        c.dock_execute_tx_vaddr = tv;
                        c.dock_execute_tx_size = ts;
                        c.dock_execute_tx_present = 1;
                    }
                    /* Optional single target: ignore duplicate or malformed value rather than failing closed. */
                } else if (strcmp(key, "layout_extra_targets") == 0) {
                    if ((seen & (1ull << 54)) ||
                        !ld_grid_parse_aot_targets_max(val, c.layout_extra_vaddr, c.layout_extra_size, 7, 65536)) {
                        bad=1; break;
                    }
                    c.layout_extra_targets_present=1;
                    seen |= 1ull << 54;
                } else if (strcmp(key, "widget_resize_clear_target") == 0) {
                    if ((seen & (1ull << 55)) ||
                        !ld_grid_parse_aot_targets(val, &c.widget_resize_clear_vaddr, &c.widget_resize_clear_size, 1)) {
                        bad=1; break;
                    }
                    c.widget_resize_clear_target_present=1;
                    seen |= 1ull << 55;
                } else if (strcmp(key, "workstation_targets") == 0) {
                    size_t n = 1;
                    for (const char *p = val; *p; p++) if (*p == ',') n++;
                    if (n > 9) n = 9;
                    if ((ws_seen & (1u << 15)) ||
                        !ld_grid_parse_aot_targets_max(val, c.workstation_vaddr, c.workstation_size, n, 65536)) {
                        bad=1; break;
                    }
                    c.workstation_targets_present=(int)n;
                    ws_seen |= 1u << 15;
                } else if (strcmp(key, "workstation_allapps_ind_target") == 0) {
                    if (!ld_grid_parse_aot_targets_max(val, &c.ws_allapps_ind_vaddr, &c.ws_allapps_ind_size, 1, 65536)) {
                        bad=1; break;
                    }
                } else if (strcmp(key, "workstation_hotseat_bottom_target") == 0) {
                    if (!ld_grid_parse_aot_targets_max(val, &c.ws_hotseat_bottom_vaddr, &c.ws_hotseat_bottom_size, 1, 65536)) {
                        bad=1; break;
                    }
                } else if (strcmp(key, "workstation_cal_offset_target") == 0) {
                    if (!ld_grid_parse_aot_targets_max(val, &c.ws_cal_offset_vaddr, &c.ws_cal_offset_size, 1, 65536)) {
                        bad=1; break;
                    }
                } else if (strcmp(key, "workstation_allapps_state_target") == 0) {
                    if ((ws_seen & (1u << 25)) ||
                        !ld_grid_parse_aot_targets(val, &c.ws_allapps_state_vaddr, &c.ws_allapps_state_size, 1)) {
                        bad=1; break;
                    }
                    ws_seen |= 1u << 25;
                } else if (strcmp(key, "workstation_allapps_update_state_target") == 0) {
                    if ((ws_seen & (1u << 26)) ||
                        !ld_grid_parse_aot_targets(val, &c.ws_allapps_update_state_vaddr,
                                                   &c.ws_allapps_update_state_size, 1)) {
                        bad=1; break;
                    }
                    ws_seen |= 1u << 26;
                } else if (strcmp(key, "workstation_allapps_list_padding_target") == 0) {
                    /* [LEGACY-COMPAT] 旧版配置键兼容：原 app-drawer 列表 padding hook 已废弃，
                     * 接受并丢弃该键以防旧配置在升级后整份失效。 */
                    uint64_t ignored_vaddr = 0;
                    size_t ignored_size = 0;
                    if ((ws_seen & (1u << 27)) ||
                        !ld_grid_parse_aot_targets(val, &ignored_vaddr, &ignored_size, 1)) {
                        bad=1; break;
                    }
                    ws_seen |= 1u << 27;
                } else if (strcmp(key, "workstation_page_changed_target") == 0) {
                    if ((ws_seen & (1u << 28)) ||
                        !ld_grid_parse_aot_targets(val, &c.ws_page_changed_vaddr,
                                                   &c.ws_page_changed_size, 1)) {
                        bad=1; break;
                    }
                    ws_seen |= 1u << 28;
                } else if (strcmp(key, "workstation_jump_to_page_target") == 0) {
                    if ((ws_seen & (1u << 29)) ||
                        !ld_grid_parse_aot_targets(val, &c.ws_jump_to_page_vaddr,
                                                   &c.ws_jump_to_page_size, 1)) {
                        bad=1; break;
                    }
                    ws_seen |= 1u << 29;
                } else if (strcmp(key, "workstation_page_field_targets") == 0) {
                    if ((ws_seen & (1u << 30)) ||
                        !ld_grid_parse_aot_targets_max(val, c.ws_page_field_vaddr,
                                                       c.ws_page_field_size, 4, 65536)) {
                        bad=1; break;
                    }
                    ws_seen |= 1u << 30;
                } else if (strcmp(key, "folder_layout_sync_targets") == 0) {
                    if ((ws_seen & (1u << 31)) ||
                        !ld_grid_parse_aot_targets_max(val, c.folder_layout_sync_vaddr,
                                                       c.folder_layout_sync_size, 5, 65536)) {
                        bad=1; break;
                    }
                    c.folder_layout_sync_present = 1;
                    ws_seen |= 1u << 31;
                } else if (strcmp(key, "folder_open_fix_targets") == 0) {
                    if ((extra_seen & (1u << 0)) ||
                        !ld_grid_parse_aot_targets_max(val, c.folder_open_fix_vaddr,
                                                       c.folder_open_fix_size, 6, 65536)) {
                        bad=1; break;
                    }
                    c.folder_open_fix_present = 1;
                    extra_seen |= 1u << 0;
                } else if (strcmp(key, "dock_icon_size_target") == 0) {
                    size_t n = 1;
                    for (const char *q = val; *q; q++) if (*q == ',') n++;
                    if (n > 12 || (extra_seen & (1u << 1)) ||
                        !ld_grid_parse_aot_targets_max(val, c.dock_icon_size_vaddr,
                                                       c.dock_icon_size_size, n, 65536)) {
                        bad=1; break;
                    }
                    c.dock_icon_size_target_present = 1;
                    c.dock_icon_size_target_count = n;
                    extra_seen |= 1u << 1;
                } else if (strcmp(key, "folder_preview_dim_targets") == 0) {
                    if ((extra_seen & (1u << 11)) ||
                        !ld_grid_parse_aot_targets_max(val, c.folder_preview_dim_vaddr,
                                                       c.folder_preview_dim_size, 2, 65536)) {
                        bad=1; break;
                    }
                    c.folder_preview_dim_present = 1;
                    extra_seen |= 1u << 11;
                } else if (strcmp(key, "folder_title_anim_targets") == 0) {
                    if ((extra_seen & (1u << 15)) ||
                        !ld_grid_parse_aot_targets_max(val, c.folder_title_anim_vaddr,
                                                       c.folder_title_anim_size, 5, 65536)) {
                        bad=1; break;
                    }
                    c.folder_title_anim_present = 1;
                    extra_seen |= 1u << 15;
                } else if (strcmp(key, "dock_icon_size_percent") == 0 ||
                           strcmp(key, "ws_icon_size_percent") == 0 ||
                           strcmp(key, "ws_dock_icon_size_percent") == 0 ||
                           strcmp(key, "folder_icon_size_2x2") == 0 ||
                           strcmp(key, "folder_icon_size_2x2_9") == 0 ||
                           strcmp(key, "folder_icon_size_1x2") == 0 ||
                           strcmp(key, "folder_icon_size_2x1") == 0 ||
                           strcmp(key, "folder_icon_size_4x2") == 0 ||
                           strcmp(key, "folder_icon_size_4x2_6x3") == 0) {
                    struct { const char *name; uint32_t bit; int *dst; } imap[] = {
                        {"dock_icon_size_percent",    1u << 2, &c.dock_icon_size_percent},
                        {"ws_icon_size_percent",      1u << 3, &c.ws_icon_size_percent},
                        {"ws_dock_icon_size_percent", 1u << 4, &c.ws_dock_icon_size_percent},
                        {"folder_icon_size_2x2",      1u << 5, &c.folder_icon_size_2x2},
                        {"folder_icon_size_1x2",      1u << 6, &c.folder_icon_size_1x2},
                        {"folder_icon_size_2x1",      1u << 7, &c.folder_icon_size_2x1},
                        {"folder_icon_size_4x2",      1u << 8, &c.folder_icon_size_4x2},
                        {"folder_icon_size_4x2_6x3",  1u << 9, &c.folder_icon_size_4x2_6x3},
                        {"folder_icon_size_2x2_9",    1u << 10, &c.folder_icon_size_2x2_9},
                    };
                    for (size_t ii = 0; ii < sizeof(imap)/sizeof(imap[0]); ii++) {
                        if (strcmp(key, imap[ii].name) == 0) {
                            if ((extra_seen & imap[ii].bit) ||
                                !ld_grid_parse_int(val, 70, 130, imap[ii].dst)) {
                                bad = 1;
                            } else {
                                extra_seen |= imap[ii].bit;
                            }
                            break;
                        }
                    }
                    if (bad) break;
                } else if (strcmp(key, "ws_dock_custom") == 0 ||
                           strcmp(key, "ws_taskbar_mode") == 0 ||
                           strcmp(key, "ws_desktop_sync_normal") == 0) {
                    uint32_t bit = !strcmp(key, "ws_dock_custom") ? (1u << 0)
                                 : !strcmp(key, "ws_taskbar_mode") ? (1u << 1) : (1u << 16);
                    int bv = 0;
                    if ((ws_seen & bit) || !ld_grid_parse_bool01(val, &bv)) { bad=1; break; }
                    if (bit == (1u << 0)) c.ws.dock_custom = bv;
                    else if (bit == (1u << 1)) c.ws.taskbar_mode = bv;
                    else c.ws.desktop_sync_normal = bv;
                    ws_seen |= bit;
                } else if (strncmp(key, "ws_", 3) == 0) {
                    struct { const char *name; uint32_t bit; double lo, hi; double *dst; } map[] = {
                        {"ws_dock_icon_corner",       1u<<2,   0.0, 100.0, &c.ws.dock_icon_corner},
                        {"ws_dock_height",            1u<<14,-80.0,  80.0, &c.ws.dock_height},
                        {"ws_dock_v_offset",          1u<<3,-120.0, 120.0, &c.ws.dock_v_offset},
                        {"ws_dock_icon_land_v_offset",1u<<4, -48.0,  48.0, &c.ws.dock_icon_land_v_offset},
                        {"ws_dock_icon_port_v_offset",1u<<5, -48.0,  48.0, &c.ws.dock_icon_port_v_offset},
                        {"ws_apps_land_h_offset",     1u<<6, -240.0, 240.0, &c.ws.apps_land_h_offset},
                        {"ws_apps_land_top",          1u<<7, -240.0, 240.0, &c.ws.apps_land_top},
                        {"ws_apps_land_bottom",       1u<<8, -240.0, 240.0, &c.ws.apps_land_bottom},
                        {"ws_apps_land_ind_y",        1u<<9,-160.0, 160.0, &c.ws.apps_land_ind_y},
                        {"ws_apps_port_h_offset",     1u<<10,-240.0, 240.0, &c.ws.apps_port_h_offset},
                        {"ws_apps_port_top",          1u<<11,-240.0, 240.0, &c.ws.apps_port_top},
                        {"ws_apps_port_bottom",       1u<<12,-240.0, 240.0, &c.ws.apps_port_bottom},
                        {"ws_apps_port_ind_y",        1u<<13,-160.0, 160.0, &c.ws.apps_port_ind_y},
                        {"ws_desktop_land_h_offset",  1u<<17,-240.0, 240.0, &c.ws.desktop_landscape.horizontal},
                        {"ws_desktop_land_top",       1u<<18,-240.0, 240.0, &c.ws.desktop_landscape.top},
                        {"ws_desktop_land_bottom",    1u<<19,-240.0, 240.0, &c.ws.desktop_landscape.bottom},
                        {"ws_desktop_land_ind_y",     1u<<20,-160.0, 160.0, &c.ws.desktop_landscape.indicator_y},
                        {"ws_desktop_port_h_offset",  1u<<21,-240.0, 240.0, &c.ws.desktop_portrait.horizontal},
                        {"ws_desktop_port_top",       1u<<22,-240.0, 240.0, &c.ws.desktop_portrait.top},
                        {"ws_desktop_port_bottom",    1u<<23,-240.0, 240.0, &c.ws.desktop_portrait.bottom},
                        {"ws_desktop_port_ind_y",     1u<<24,-160.0, 160.0, &c.ws.desktop_portrait.indicator_y},
                    };
                    int matched = 0;
                    for (size_t wi = 0; wi < sizeof(map)/sizeof(map[0]); wi++) {
                        if (strcmp(key, map[wi].name) == 0) {
                            if ((ws_seen & map[wi].bit) ||
                                !ld_grid_parse_bounded_decimal(val, map[wi].lo, map[wi].hi, map[wi].dst)) {
                                bad = 1;
                            } else {
                                ws_seen |= map[wi].bit;
                            }
                            matched = 1;
                            break;
                        }
                    }
                    if (!matched || bad) { bad = 1; break; }
                } else if (strcmp(key, "glass_enabled") == 0) {
                    int value;
                    if ((seen & (1u << 26)) || !ld_grid_parse_bool01(val,&value)) {
                        bad=1; break;
                    }
                    c.glass_enabled=value;
                    seen |= 1u << 26;
                } else if (strcmp(key, "debug_logging") == 0) {
                    int value;
                    if ((seen & (1ull << 61)) || !ld_grid_parse_bool01(val,&value)) {
                        bad=1; break;
                    }
                    c.debug_logging=value;
                    seen |= 1ull << 61;
                } else if (strcmp(key, "hook_safety_enabled") == 0) {
                    int value;
                    if ((seen & (1ull << 34)) || !ld_grid_parse_bool01(val,&value)) {
                        bad=1; break;
                    }
                    c.hook_safety_enabled=value;
                    seen |= 1ull << 34;
                } else if (strcmp(key, "glass_icons") == 0 ||
                           strcmp(key, "glass_widgets") == 0 ||
                           strcmp(key, "widget_overrides") == 0) {
                    uint64_t bit = !strcmp(key,"glass_icons") ? (1ull<<29) :
                        (!strcmp(key,"glass_widgets") ? (1ull<<30) : (1ull<<31));
                    int value;
                    if ((seen & bit) || !ld_grid_parse_bool01(val,&value)) {
                        bad=1; break;
                    }
                    if (bit==(1ull<<29)) c.glass_icons=value;
                    else if (bit==(1ull<<30)) c.glass_widgets=value;
                    else c.widget_overrides=value;
                    seen |= bit;
                } else if (strcmp(key, "glass_icon_size") == 0 ||
                           strcmp(key, "glass_icon_corner") == 0) {
                    uint64_t bit = !strcmp(key,"glass_icon_size") ? (1ull<<32) : (1ull<<33);
                    double *target = bit==(1ull<<32) ? &c.glass_icon_size : &c.glass_icon_corner;
                    double lo = bit==(1ull<<32) ? -40.0 : 0.0;
                    double hi = bit==(1ull<<32) ? 40.0 : 128.0;
                    if ((seen & bit) || !ld_grid_parse_bounded_decimal(val,lo,hi,target)) {
                        bad=1; break;
                    }
                    seen |= bit;
                } else if (strcmp(key, "dock_geometry_enabled") == 0) {
                    int bv;
                    if (seen & (1u << 20) || !ld_grid_parse_bool01(val, &bv)) {
                        bad = 1; break;
                    }
                    c.dock.enabled = bv;
                    seen |= 1u << 20;
                } else if (strcmp(key, "dock_geometry_width") == 0 ||
                           strcmp(key, "dock_geometry_height") == 0 ||
                           strcmp(key, "dock_geometry_spacing") == 0 ||
                           strcmp(key, "dock_geometry_bottom") == 0 ||
                           strcmp(key, "dock_geometry_corner") == 0) {
                    unsigned bit;
                    double lo, hi, *target;
                    if (strcmp(key, "dock_geometry_width") == 0) {
                        bit = 1u << 21; lo = -80; hi = 80; target = &c.dock.width;
                    } else if (strcmp(key, "dock_geometry_height") == 0) {
                        bit = 1u << 22; lo = -80; hi = 80; target = &c.dock.height;
                    } else if (strcmp(key, "dock_geometry_spacing") == 0) {
                        bit = 1u << 23; lo = -8; hi = 12; target = &c.dock.spacing;
                    } else if (strcmp(key, "dock_geometry_bottom") == 0) {
                        bit = 1u << 24; lo = -30; hi = 40; target = &c.dock.bottom;
                    } else {
                        bit = 1u << 25; lo = -50; hi = 100; target = &c.dock.corner;
                    }
                    if ((seen & bit) || !ld_grid_parse_bounded_decimal(val, lo, hi, target)) {
                        bad = 1; break;
                    }
                    seen |= bit;
                } else if (strcmp(key, "large_folder_glass") == 0 ||
                           strcmp(key, "large_folder_native_outline") == 0) {
                    int value;
                    if (!ld_grid_parse_bool01(val, &value)) { bad = 1; break; }
                    if (key[13] == 'g') c.large_folder_glass = value;
                    else c.large_folder_native_outline = value;
                } else if (strcmp(key, "large_folder_corner") == 0) {
                    if (!ld_grid_parse_bounded_decimal(val, 0, 128, &c.large_folder_corner)) {
                        bad = 1; break;
                    }
                    c.prismal.large_folder_corner = c.large_folder_corner;
                } else if (strcmp(key, "large_folder_2x1_corner") == 0) {
                    if (!ld_grid_parse_bounded_decimal(val, 0, 128, &c.large_folder_2x1_corner)) {
                        bad = 1; break;
                    }
                    c.prismal.large_folder_2x1_corner = c.large_folder_2x1_corner;
                } else if (strncmp(key,"glass_native_",13)==0) {
                    const char *sub = key + 13;
                    struct ld_native_glass_options *dst = &c.native_glass;
                    if (strncmp(sub, "dock_", 5) == 0) {
                        dst = &c.scoped_glass[LD_GLASS_SCOPE_DOCK]; sub += 5;
                    } else if (strncmp(sub, "icon_", 5) == 0) {
                        dst = &c.scoped_glass[LD_GLASS_SCOPE_ICON]; sub += 5;
                    } else if (strncmp(sub, "widget_", 7) == 0) {
                        dst = &c.scoped_glass[LD_GLASS_SCOPE_WIDGET]; sub += 7;
                    } else if (strncmp(sub, "large_folder_", 13) == 0) {
                        dst = &c.scoped_glass[LD_GLASS_SCOPE_LARGE_FOLDER]; sub += 13;
                    }
                    unsigned index=0;
                    while(index<LD_NATIVE_GLASS_COUNT && strcmp(sub,ld_native_glass_fields[index].name)) index++;
                    if(index==LD_NATIVE_GLASS_COUNT || (dst->mask&(1ull<<index)) ||
                        !ld_grid_parse_plain_decimal(val,ld_native_glass_fields[index].min,ld_native_glass_fields[index].max,&dst->values[index])) {bad=1;break;}
                    dst->mask|=1ull<<index;
                } else if (strncmp(key, "dock_divider_", 13) == 0) {
                    /* 分隔线字段由 divider_conf.h 集中定义并校验：字段名精确匹配、
                     * 值为纯整数、落在该字段上下限内（y_offset 可为负）、同一字段不得重复。
                     * 校验通过的值由 divider_paint.h 直接读文件解析，两侧语义一致。 */
                    if (ld_divider_conf_kv(key, val, &divider_seen) < 0) { bad = 1; break; }
                } else if (strcmp(key, "soft_glass_enabled") == 0) {
                    int value;
                    if (soft_glass_seen || !ld_grid_parse_bool01(val, &value)) { bad = 1; break; }
                    c.soft_glass_enabled = value;
                    soft_glass_seen = 1;
                } else if (strncmp(key, "prismal_scope_", 14) == 0) {
                    const char *sub = key + 14;
                    int scope = -1;
                    if (strncmp(sub, "dock_", 5) == 0) { scope = LD_GLASS_SCOPE_DOCK; sub += 5; }
                    else if (strncmp(sub, "icon_", 5) == 0) { scope = LD_GLASS_SCOPE_ICON; sub += 5; }
                    else if (strncmp(sub, "widget_", 7) == 0) { scope = LD_GLASS_SCOPE_WIDGET; sub += 7; }
                    else if (strncmp(sub, "large_folder_", 13) == 0) { scope = LD_GLASS_SCOPE_LARGE_FOLDER; sub += 13; }
                    if (scope < 0 || ld_prismal_conf_kv_suffix(sub, val, &c.prismal_scopes[scope], prismal_scope_seen[scope]) <= 0) {
                        bad = 1; break;
                    }
                } else if (strncmp(key, "prismal_", 8) == 0) {
                    if (ld_prismal_conf_kv(key, val, &c.prismal, prismal_seen) <= 0) { bad = 1; break; }
                } else if (strcmp(key, "end") == 0) {
                    if (seen & 64u) { bad = 1; break; }
                    if (val[0] != '1' || val[1] != '\0') { bad = 1; break; }
                    seen |= 64u;
                    done = 1;                            /* 必须是最后一行 */
                } else {
                    static const char *const keys[] = {
                        "icon_size_enabled", "icon_size_percent",
                        "grid_landscape_horizontal_distance", "grid_landscape_top_distance",
                        "grid_landscape_bottom_distance", "grid_landscape_row_gap",
                        "grid_portrait_horizontal_distance", "grid_portrait_top_distance",
                        "grid_portrait_bottom_distance", "grid_portrait_row_gap",
                        "indicator_landscape_y", "indicator_portrait_y"
                    };
                    double *offsets[] = {
                        &c.landscape.horizontal, &c.landscape.top, &c.landscape.bottom,
                        &c.landscape.row_gap, &c.portrait.horizontal, &c.portrait.top,
                        &c.portrait.bottom, &c.portrait.row_gap,
                        &c.landscape.indicator_y, &c.portrait.indicator_y
                    };
                    unsigned i;
                    for (i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i)
                        if (strcmp(key, keys[i]) == 0) break;
                    if (i == sizeof(keys) / sizeof(keys[0]) || (seen & (128u << i))) {
                        bad = 1; break;
                    }
                    int valid;
                    if (i == 0) valid = ld_grid_parse_bool01(val, &c.icon_size_enabled);
                    else if (i == 1) valid = ld_grid_parse_int(val, 80, 120, &c.icon_size_percent);
                    else {
                        double v;
                        double lo = -600, hi = 600;
                        if (i == 5 || i == 9) { lo = -200; hi = 400; }
                        if (i >= 10) { lo = -160; hi = 160; }
                        /* Signed decimal (including Double.toString's exponent form).
                         * No whitespace, hex, NaN or infinity. */
                        const char *q = val;
                        if (*q == '-' || *q == '+') ++q;
                        int digits = 0, dots = 0;
                        for (; *q && *q != 'e' && *q != 'E'; ++q) {
                            if (*q >= '0' && *q <= '9') ++digits;
                            else if (*q == '.') ++dots;
                            else { dots = 2; break; }
                        }
                        int syntax = digits > 0 && dots <= 1;
                        if (*q == 'e' || *q == 'E') {
                            ++q;
                            if (*q == '-' || *q == '+') ++q;
                            int exponent_digits = 0;
                            for (; *q >= '0' && *q <= '9'; ++q) ++exponent_digits;
                            syntax = syntax && exponent_digits > 0;
                        }
                        valid = syntax && *q == '\0' && ld_grid_parse_double(val, &v)
                                && v >= lo && v <= hi;
                        if (valid) *offsets[i - 2] = v;
                    }
                    if (!valid) { bad = 1; break; }
                    seen |= 128u << i;
                }
            }
        }
        if (!bad && done && p == end && ((seen & 48u) == 0 || (seen & 48u) == 48u)) {
            c.prismal_scopes[LD_GLASS_SCOPE_GLOBAL] = c.prismal;
            for (int s = 1; s < LD_GLASS_SCOPE_COUNT; ++s) {
                ld_prismal_inherit_unset(&c.prismal_scopes[s], &c.prismal, prismal_scope_seen[s]);
            }
            ok = 1;
        }
        /* done 后仍有内容 / 未见 end=1（截断）/ 末行无 LF —— 全部保持 ok=0 */
    }

    if (ok) { if (out) *out = c; }
    else    { if (out) memset(out, 0, sizeof(*out)); }
    return ok;
}

/* 读文件并解析。缺失 / 空 / 超长 / 读不全 = 拒绝（fail-closed）。 */
static inline int ld_grid_conf_parse_file(const char *path, struct ld_grid_conf *out)
{
    FILE *f;
    long sz;
    char buf[LD_GRID_CONF_MAX_BYTES + 1];
    size_t n;

    if (out) memset(out, 0, sizeof(*out));
    f = fopen(path, "rb");
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    sz = ftell(f);
    if (sz <= 0 || sz > LD_GRID_CONF_MAX_BYTES) { fclose(f); return 0; }
    rewind(f);
    n = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    if (n != (size_t)sz) return 0;
    return ld_grid_conf_parse(buf, n, out);
}

#endif /* LIQUIDDOCK_GRID_CONF_H */
