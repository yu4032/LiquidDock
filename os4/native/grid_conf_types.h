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
#ifndef LIQUIDDOCK_GRID_CONF_TYPES_H
#define LIQUIDDOCK_GRID_CONF_TYPES_H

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
    int ws_allapps_pause_glass;
    int icon_fixed_wallpaper;
    int icon_backlit_enabled;
    int icon_outer_shadow_enabled;
    double stationary_sampling_scale; /* 0.25..1.0; only used with stationary override */
    int scroll_sampling_cap;          /* 1 = lower Compose scale while desktop scrolls */
    double scroll_sampling_scale;     /* 0.25..1.0; motion cap ceiling */
};

static inline void ld_prismal_options_defaults(struct ld_prismal_options *p)
{
    if (!p) return;
    memset(p, 0, sizeof(*p));
    p->continuous_corners = 1;
    p->backlit_enabled = 1;
    p->blur = 7.2;
    p->thickness = 18.0;
    p->lens_refraction = 1.3;
    p->refraction_inset = 20.0;
    p->htw = 8.0;
    p->smin_smoothing = 1.8;
    p->backlit_width = 0.4;
    p->ior = 1.55;
    p->normal_strength = 1.15;
    p->dome = 1.30;
    p->depth_effect = 0.0;
    p->chromatic = 9.0;
    p->brightness = 1.08;
    p->caustics = 0.0;
    p->highlight_width = 1.0;
    p->tint_r = 0.0; p->tint_g = 0.0; p->tint_b = 0.0; p->tint_a = 0.0;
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
    p->os4_directional_intensity = 0.36;
    p->os4_directional_opposite_intensity = 0.23;
    p->light_dir_x = 0.0;
    p->light_dir_y = -0.80;
    p->shadow_r = 0.0; p->shadow_g = 0.0; p->shadow_b = 0.0; p->shadow_a = 35.0;
    p->shadow_softness = 10.0;
    p->transmittance = 1.0;
    p->backdrop_scale_x = 1.0; p->backdrop_scale_y = 1.0;
    p->parallax_scale = 1.0;
    p->backlit_strength = 0.20;
    p->backlit_extent = 1.0;
    p->backlit_softness = 0.68;
    p->outer_shadow_enabled = 1;
    p->outer_shadow_radius = 5.0;
    p->outer_shadow_offset_y = 0.0;
    p->outer_shadow_r = 0.0; p->outer_shadow_g = 0.0; p->outer_shadow_b = 0.0; p->outer_shadow_a = 8.0;
    p->outer_shadow_light_follow = 0.65;
    p->disable_stationary_downsample = 0;
    p->stationary_sampling_scale = 1.0;
    p->scroll_sampling_cap = 1;
    p->scroll_sampling_scale = 0.50;
    p->motion_downsample = 1;
    p->icon_downsample = 1;
    p->icon_return_fade = 0;
    p->ws_allapps_pause_glass = 1;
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
    int glass_icons, glass_widgets, widget_overrides, widget_force_dark_mode;
    int hide_mirror_shortcut;
    uint64_t mirror_dock_visible_vaddr;
    size_t mirror_dock_visible_size;
    int large_folder_glass, large_folder_native_outline;
    double glass_icon_size, glass_icon_corner, large_folder_corner, large_folder_2x1_corner;
    double large_folder_2x1_bg_offset_x, large_folder_2x1_bg_offset_y;
    double large_folder_2x2_bg_offset_x, large_folder_2x2_bg_offset_y;
    double large_folder_1x2_bg_offset_x, large_folder_1x2_bg_offset_y;
    double large_folder_4x2_bg_offset_x, large_folder_4x2_bg_offset_y;
    double widget_2x2_bg_offset_x, widget_2x2_bg_offset_y;
    double widget_4x2_bg_offset_x, widget_4x2_bg_offset_y;
    double widget_4x4_bg_offset_x, widget_4x4_bg_offset_y;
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
    int shortcut_popup_glass;
    int shortcut_popup_dark_mode;
    size_t shortcut_blur_target_count;
    uint64_t shortcut_blur_vaddr[8];
    size_t shortcut_blur_size[8];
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
    int folder_swipe_page_enabled;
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
    int offset_probe_present;
    uint64_t offset_probe_vaddr[3];
    size_t offset_probe_size[3];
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
    int begin_frame_target_present;
    uint64_t begin_frame_vaddr;
    size_t begin_frame_size;
    int draw_frame_target_present;
    uint64_t draw_frame_vaddr;
    size_t draw_frame_size;
    int getx_find_target_present;
    uint64_t getx_find_vaddr;
    size_t getx_find_size;
    int ws_dock_scale_target_present;
    uint64_t ws_dock_scale_vaddr;
    size_t ws_dock_scale_size;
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
    int folder_swipe_page_present;
    uint64_t folder_swipe_page_vaddr[23];
    size_t folder_swipe_page_size[23];
    int widget_dark_mode_present;
    uint64_t widget_dark_mode_vaddr[5];
    size_t widget_dark_mode_size[5];
    int preview_owner_present;
    uint64_t preview_owner_vaddr[6];
    size_t preview_owner_size[6];
    int dock_hide_recent_tasks;
    char dock_recent_blacklist[4096];
    int dock_recents_targets_present;
    uint64_t dock_recents_vaddr[4];
    size_t dock_recents_size[4];
    int dock_disable_in_app_gesture;
    int dock_inapp_gesture_present;
    uint64_t dock_inapp_gesture_vaddr[4];
    size_t dock_inapp_gesture_size[4];
    char launcher_apk_path[256];
};

static volatile int g_ws_is_laptop_mode __attribute__((used));
static volatile int g_ws_mode_hint_value __attribute__((used)) = -1; /* unobserved, normal, workstation */
static volatile int g_ws_mode_hint_pending __attribute__((used));
static volatile int g_ws_seen_dock_light __attribute__((used));


#endif /* LIQUIDDOCK_GRID_CONF_TYPES_H */
