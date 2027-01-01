#ifndef LIQUIDDOCK_GRID_CONF_TARGETS_H
#define LIQUIDDOCK_GRID_CONF_TARGETS_H

#include "grid_conf_prismal.h"

/* Returns: 1 = handled, 0 = key not in this table, -1 = invalid/duplicate (fail-closed). */
static inline int ld_grid_conf_parse_ext_targets(
    const char *key, const char *val,
    struct ld_grid_conf *c, uint64_t *seen, uint32_t *ws_seen, uint32_t *extra_seen)
{
    if (strcmp(key, "blur_degrade_target") == 0) {
        uint64_t va=0; size_t sz=0;
        if (ld_grid_parse_aot_targets(val, &va, &sz, 1)) {
            c->blur_degrade_vaddr=va; c->blur_degrade_size=sz;
        }
    } else if (strcmp(key, "blur_better_down_target") == 0) {
        uint64_t va=0; size_t sz=0;
        if (ld_grid_parse_aot_targets(val, &va, &sz, 1)) {
            c->blur_better_down_vaddr=va; c->blur_better_down_size=sz;
        }
    } else if (strcmp(key, "widget_corner_target") == 0) {
        uint64_t va=0; size_t sz=0;
        if (ld_grid_parse_aot_targets(val, &va, &sz, 1)) {
            c->widget_corner_vaddr=va; c->widget_corner_size=sz;
        }
    } else if (strcmp(key, "widget_geometry_targets") == 0) {
        if (ld_grid_parse_aot_targets_max(val, c->widget_geometry_vaddr,
                c->widget_geometry_size, 3, 65536)) {
            c->widget_geometry_targets_present = 1;
        }
    } else if (strcmp(key, "widget_resize_targets") == 0) {
        if ((*seen) & (1ull << 46)) {
            return -1;
        }
        if (ld_grid_parse_aot_targets_max(val, c->widget_resize_vaddr, c->widget_resize_size, 21, 65536)) {
            c->widget_resize_target_count=21;
        } else if (ld_grid_parse_aot_targets_max(val, c->widget_resize_vaddr, c->widget_resize_size, 20, 65536)) {
            c->widget_resize_target_count=20;
        } else {
            return -1;
        }
        c->widget_resize_targets_present=1;
        (*seen) |= 1ull << 46;
    } else if (strcmp(key, "widget_scale_targets") == 0) {
        if ((*extra_seen) & (1u << 16)) {
            return -1;
        }
        if (ld_grid_parse_aot_targets_ex(val, c->widget_scale_vaddr, c->widget_scale_size, 16, 65536, 1)) {
            c->widget_scale_target_count=16;
        } else if (ld_grid_parse_aot_targets_ex(val, c->widget_scale_vaddr, c->widget_scale_size, 15, 65536, 1)) {
            c->widget_scale_target_count=15;
        } else if (ld_grid_parse_aot_targets_ex(val, c->widget_scale_vaddr, c->widget_scale_size, 14, 65536, 1)) {
            c->widget_scale_target_count=14;
        } else if (ld_grid_parse_aot_targets_ex(val, c->widget_scale_vaddr, c->widget_scale_size, 13, 65536, 1)) {
            c->widget_scale_target_count=13;
        } else {
            return -1;
        }
        c->widget_scale_targets_present=1;
        (*extra_seen) |= 1u << 16;
    } else if (strcmp(key, "folder_grid_targets") == 0) {
        if (((*seen) & (1ull << 47)) ||
            !ld_grid_parse_aot_targets_max(val, c->folder_grid_vaddr, c->folder_grid_size, 5, 65536)) {
            return -1;
        }
        c->folder_grid_targets_present=1;
        (*seen) |= 1ull << 47;
    } else if (strcmp(key, "getstream_add_target") == 0) {
        if (((*seen) & (1ull << 48)) ||
            !ld_grid_parse_aot_targets(val, &c->getstream_add_vaddr, &c->getstream_add_size, 1)) {
            return -1;
        }
        c->getstream_add_target_present=1;
        (*seen) |= 1ull << 48;
    } else if (strcmp(key, "begin_frame_target") == 0) {
        uint64_t tv = 0;
        size_t ts = 0;
        if (!c->begin_frame_target_present &&
            ld_grid_parse_aot_targets_max(val, &tv, &ts, 1, 65536)) {
            c->begin_frame_vaddr = tv;
            c->begin_frame_size = ts;
            c->begin_frame_target_present = 1;
        }
    } else if (strcmp(key, "draw_frame_target") == 0) {
        uint64_t tv = 0;
        size_t ts = 0;
        if (!c->draw_frame_target_present &&
            ld_grid_parse_aot_targets_max(val, &tv, &ts, 1, 65536)) {
            c->draw_frame_vaddr = tv;
            c->draw_frame_size = ts;
            c->draw_frame_target_present = 1;
        }
    } else if (strcmp(key, "getx_find_target") == 0) {
        uint64_t tv = 0;
        size_t ts = 0;
        if (!c->getx_find_target_present &&
            ld_grid_parse_aot_targets_max(val, &tv, &ts, 1, 65536)) {
            c->getx_find_vaddr = tv;
            c->getx_find_size = ts;
            c->getx_find_target_present = 1;
        }
    } else if (strcmp(key, "ws_dock_scale_target") == 0) {
        uint64_t tv = 0;
        size_t ts = 0;
        if (!c->ws_dock_scale_target_present &&
            ld_grid_parse_aot_targets_max(val, &tv, &ts, 1, 65536)) {
            c->ws_dock_scale_vaddr = tv;
            c->ws_dock_scale_size = ts;
            c->ws_dock_scale_target_present = 1;
        }
    } else if (strcmp(key, "glass_scope_targets") == 0) {
        if (((*seen) & (1ull << 49)) ||
            !ld_grid_parse_aot_targets_max(val, c->glass_scope_vaddr, c->glass_scope_size, 5, 65536)) {
            return -1;
        }
        c->glass_scope_targets_present=1;
        (*seen) |= 1ull << 49;
    } else if (strcmp(key, "widget_glass_targets") == 0) {
        if (((*seen) & (1ull << 50)) ||
            !ld_grid_parse_aot_targets_max(val, c->widget_glass_vaddr, c->widget_glass_size, 3, 65536)) {
            return -1;
        }
        c->widget_glass_targets_present=1;
        (*seen) |= 1ull << 50;
    } else if (strcmp(key, "icon_glass_targets") == 0) {
        if (((*seen) & (1ull << 51)) ||
            !ld_grid_parse_aot_targets_max(val, c->icon_glass_vaddr, c->icon_glass_size, 6, 65536)) {
            return -1;
        }
        c->icon_glass_targets_present=1;
        (*seen) |= 1ull << 51;
    } else if (strcmp(key, "divider_targets") == 0) {
        if (((*seen) & (1ull << 52)) ||
            !ld_grid_parse_aot_targets_max(val, c->divider_vaddr, c->divider_size, 2, 65536)) {
            return -1;
        }
        c->divider_targets_present=1;
        (*seen) |= 1ull << 52;
    } else if (strcmp(key, "launcher_apk_path") == 0) {
        size_t len = strlen(val);
        if (len == 0 || len >= sizeof c->launcher_apk_path || val[0] != '/') {
            return -1;
        }
        memcpy(c->launcher_apk_path, val, len + 1);
    } else if (strcmp(key, "home_opt_targets") == 0) {
        if (((*seen) & (1ull << 53)) ||
            (!ld_grid_parse_aot_targets_max(val, c->home_opt_vaddr, c->home_opt_size, 16, 65536) &&
             !ld_grid_parse_aot_targets_max(val, c->home_opt_vaddr, c->home_opt_size, 13, 65536) &&
             !ld_grid_parse_aot_targets_max(val, c->home_opt_vaddr, c->home_opt_size, 11, 65536))) {
            return -1;
        }
        c->home_opt_targets_present=1;
        (*seen) |= 1ull << 53;
    } else if (strcmp(key, "dock_execute_tx_target") == 0) {
        uint64_t tv = 0;
        size_t ts = 0;
        if (!c->dock_execute_tx_present &&
            ld_grid_parse_aot_targets_max(val, &tv, &ts, 1, 65536)) {
            c->dock_execute_tx_vaddr = tv;
            c->dock_execute_tx_size = ts;
            c->dock_execute_tx_present = 1;
        }
        /* Optional single target: ignore duplicate or malformed value rather than failing closed. */
    } else if (strcmp(key, "layout_extra_targets") == 0) {
        if (((*seen) & (1ull << 54)) ||
            !ld_grid_parse_aot_targets_max(val, c->layout_extra_vaddr, c->layout_extra_size, 7, 65536)) {
            return -1;
        }
        c->layout_extra_targets_present=1;
        (*seen) |= 1ull << 54;
    } else if (strcmp(key, "widget_resize_clear_target") == 0) {
        if (((*seen) & (1ull << 55)) ||
            !ld_grid_parse_aot_targets(val, &c->widget_resize_clear_vaddr, &c->widget_resize_clear_size, 1)) {
            return -1;
        }
        c->widget_resize_clear_target_present=1;
        (*seen) |= 1ull << 55;
    } else if (strcmp(key, "workstation_targets") == 0) {
        size_t n = 1;
        for (const char *p = val; *p; p++) if (*p == ',') n++;
        if (n > 9) n = 9;
        if (((*ws_seen) & (1u << 15)) ||
            !ld_grid_parse_aot_targets_max(val, c->workstation_vaddr, c->workstation_size, n, 65536)) {
            return -1;
        }
        c->workstation_targets_present=(int)n;
        (*ws_seen) |= 1u << 15;
    } else if (strcmp(key, "workstation_allapps_ind_target") == 0) {
        if (!ld_grid_parse_aot_targets_max(val, &c->ws_allapps_ind_vaddr, &c->ws_allapps_ind_size, 1, 65536)) {
            return -1;
        }
    } else if (strcmp(key, "workstation_hotseat_bottom_target") == 0) {
        if (!ld_grid_parse_aot_targets_max(val, &c->ws_hotseat_bottom_vaddr, &c->ws_hotseat_bottom_size, 1, 65536)) {
            return -1;
        }
    } else if (strcmp(key, "workstation_cal_offset_target") == 0) {
        if (!ld_grid_parse_aot_targets_max(val, &c->ws_cal_offset_vaddr, &c->ws_cal_offset_size, 1, 65536)) {
            return -1;
        }
    } else if (strcmp(key, "workstation_allapps_state_target") == 0) {
        if (((*ws_seen) & (1u << 25)) ||
            !ld_grid_parse_aot_targets(val, &c->ws_allapps_state_vaddr, &c->ws_allapps_state_size, 1)) {
            return -1;
        }
        (*ws_seen) |= 1u << 25;
    } else if (strcmp(key, "workstation_allapps_update_state_target") == 0) {
        if (((*ws_seen) & (1u << 26)) ||
            !ld_grid_parse_aot_targets(val, &c->ws_allapps_update_state_vaddr,
                                       &c->ws_allapps_update_state_size, 1)) {
            return -1;
        }
        (*ws_seen) |= 1u << 26;
    } else if (strcmp(key, "workstation_allapps_list_padding_target") == 0) {
        /* [LEGACY-COMPAT] 旧版配置键兼容：原 app-drawer 列表 padding hook 已废弃，
         * 接受并丢弃该键以防旧配置在升级后整份失效。 */
        uint64_t ignored_vaddr = 0;
        size_t ignored_size = 0;
        if (((*ws_seen) & (1u << 27)) ||
            !ld_grid_parse_aot_targets(val, &ignored_vaddr, &ignored_size, 1)) {
            return -1;
        }
        (*ws_seen) |= 1u << 27;
    } else if (strcmp(key, "workstation_page_changed_target") == 0) {
        if (((*ws_seen) & (1u << 28)) ||
            !ld_grid_parse_aot_targets(val, &c->ws_page_changed_vaddr,
                                       &c->ws_page_changed_size, 1)) {
            return -1;
        }
        (*ws_seen) |= 1u << 28;
    } else if (strcmp(key, "workstation_jump_to_page_target") == 0) {
        if (((*ws_seen) & (1u << 29)) ||
            !ld_grid_parse_aot_targets(val, &c->ws_jump_to_page_vaddr,
                                       &c->ws_jump_to_page_size, 1)) {
            return -1;
        }
        (*ws_seen) |= 1u << 29;
    } else if (strcmp(key, "workstation_page_field_targets") == 0) {
        if (((*ws_seen) & (1u << 30)) ||
            !ld_grid_parse_aot_targets_max(val, c->ws_page_field_vaddr,
                                           c->ws_page_field_size, 4, 65536)) {
            return -1;
        }
        (*ws_seen) |= 1u << 30;
    } else if (strcmp(key, "folder_layout_sync_targets") == 0) {
        if (((*ws_seen) & (1u << 31)) ||
            !ld_grid_parse_aot_targets_max(val, c->folder_layout_sync_vaddr,
                                           c->folder_layout_sync_size, 5, 65536)) {
            return -1;
        }
        c->folder_layout_sync_present = 1;
        (*ws_seen) |= 1u << 31;
    } else if (strcmp(key, "folder_open_fix_targets") == 0) {
        if (((*extra_seen) & (1u << 0)) ||
            !ld_grid_parse_aot_targets_max(val, c->folder_open_fix_vaddr,
                                           c->folder_open_fix_size, 6, 65536)) {
            return -1;
        }
        c->folder_open_fix_present = 1;
        (*extra_seen) |= 1u << 0;
    } else if (strcmp(key, "dock_icon_size_target") == 0) {
        size_t n = 1;
        for (const char *q = val; *q; q++) if (*q == ',') n++;
        if (n > 12 || ((*extra_seen) & (1u << 1)) ||
            !ld_grid_parse_aot_targets_max(val, c->dock_icon_size_vaddr,
                                           c->dock_icon_size_size, n, 65536)) {
            return -1;
        }
        c->dock_icon_size_target_present = 1;
        c->dock_icon_size_target_count = n;
        (*extra_seen) |= 1u << 1;
    } else if (strcmp(key, "folder_preview_dim_targets") == 0) {
        if (((*extra_seen) & (1u << 11)) ||
            !ld_grid_parse_aot_targets_max(val, c->folder_preview_dim_vaddr,
                                           c->folder_preview_dim_size, 2, 65536)) {
            return -1;
        }
        c->folder_preview_dim_present = 1;
        (*extra_seen) |= 1u << 11;
    } else if (strcmp(key, "folder_title_anim_targets") == 0) {
        if (((*extra_seen) & (1u << 15)) ||
            !ld_grid_parse_aot_targets_max(val, c->folder_title_anim_vaddr,
                                           c->folder_title_anim_size, 5, 65536)) {
            return -1;
        }
        c->folder_title_anim_present = 1;
        (*extra_seen) |= 1u << 15;
    } else if (strcmp(key, "folder_swipe_page_targets") == 0) {
        if (((*extra_seen) & (1u << 17)) ||
            !ld_grid_parse_aot_targets_max(val, c->folder_swipe_page_vaddr,
                                           c->folder_swipe_page_size, 23, 65536)) {
            return -1;
        }
        c->folder_swipe_page_present = 1;
        (*extra_seen) |= 1u << 17;
    } else if (strcmp(key, "widget_dark_mode_targets") == 0) {
        size_t n = 1;
        for (const char *q = val; *q; q++) if (*q == ',') n++;
        if (n < 3 || n > 5 || ((*extra_seen) & (1u << 18)) ||
            !ld_grid_parse_aot_targets_max(val, c->widget_dark_mode_vaddr,
                                           c->widget_dark_mode_size, n, 65536)) {
            return -1;
        }
        c->widget_dark_mode_present = 1;
        (*extra_seen) |= 1u << 18;
    } else if (strcmp(key, "offset_probe_targets") == 0) {
        if (((*extra_seen) & (1u << 19)) ||
            !ld_grid_parse_aot_targets_max(val, c->offset_probe_vaddr,
                                           c->offset_probe_size, 3, 65536)) {
            return -1;
        }
        c->offset_probe_present = 1;
        (*extra_seen) |= 1u << 19;
    } else if (strcmp(key, "preview_owner_targets") == 0) {
        if (((*extra_seen) & (1u << 20)) ||
            !ld_grid_parse_aot_targets_max(val, c->preview_owner_vaddr,
                                           c->preview_owner_size, 6, 65536)) {
            return -1;
        }
        c->preview_owner_present = 1;
        (*extra_seen) |= 1u << 20;
    } else if (strcmp(key, "dock_recents_targets") == 0) {
        if (((*extra_seen) & (1u << 21)) ||
            !ld_grid_parse_aot_targets_ex(val, c->dock_recents_vaddr,
                                          c->dock_recents_size, 4, 65536, 1)) {
            return -1;
        }
        c->dock_recents_targets_present = 1;
        (*extra_seen) |= 1u << 21;
    } else if (strcmp(key, "dock_inapp_gesture_target") == 0) {
        size_t n = 1;
        for (const char *p = val; *p; p++) if (*p == ',') n++;
        if (n > 4) return -1;
        if (((*extra_seen) & (1u << 22)) ||
            !ld_grid_parse_aot_targets_max(val, c->dock_inapp_gesture_vaddr,
                                           c->dock_inapp_gesture_size, n, 65536)) {
            return -1;
        }
        c->dock_inapp_gesture_present = (int)n;
        (*extra_seen) |= 1u << 22;
    } else {
        return 0;
    }
    return 1;
}

#endif /* LIQUIDDOCK_GRID_CONF_TARGETS_H */
