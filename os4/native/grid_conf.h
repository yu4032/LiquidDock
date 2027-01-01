#ifndef LIQUIDDOCK_GRID_CONF_H
#define LIQUIDDOCK_GRID_CONF_H

#include "grid_conf_types.h"
#include "grid_conf_prismal.h"
#include "grid_conf_targets.h"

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
                } else if (strcmp(key, "shortcut_popup_glass") == 0) {
                    if (!ld_grid_parse_bool01(val, &c.shortcut_popup_glass)) {
                        bad=1; break;
                    }
                } else if (strcmp(key, "shortcut_popup_dark_mode") == 0) {
                    if (!ld_grid_parse_bool01(val, &c.shortcut_popup_dark_mode)) {
                        bad=1; break;
                    }
                } else if (strcmp(key, "shortcut_blur_targets") == 0) {
                    size_t n = 1;
                    for (const char *p = val; *p; ++p) if (*p == ',') n++;
                    if (n > 8) { bad=1; break; }
                    if (ld_grid_parse_aot_targets_max(val, c.shortcut_blur_vaddr, c.shortcut_blur_size, n, 65536)) {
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
                } else if (strcmp(key, "dock_hide_recent_tasks") == 0) {
                    if ((mirror_seen & 4u) || !ld_grid_parse_bool01(val, &c.dock_hide_recent_tasks)) {
                        bad=1; break;
                    }
                    mirror_seen |= 4u;
                } else if (strcmp(key, "dock_recent_blacklist") == 0) {
                    if (mirror_seen & 8u) { bad=1; break; }
                    size_t bl_len = strlen(val);
                    if (bl_len >= sizeof c.dock_recent_blacklist) bl_len = sizeof c.dock_recent_blacklist - 1u;
                    memcpy(c.dock_recent_blacklist, val, bl_len);
                    c.dock_recent_blacklist[bl_len] = '\0';
                    mirror_seen |= 8u;
                } else if (strcmp(key, "dock_disable_in_app_gesture") == 0) {
                    if ((mirror_seen & 16u) || !ld_grid_parse_bool01(val, &c.dock_disable_in_app_gesture)) {
                        bad=1; break;
                    }
                    mirror_seen |= 16u;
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
                } else if (strcmp(key, "folder_swipe_page_enabled") == 0) {
                    if (!ld_grid_parse_bool01(val, &c.folder_swipe_page_enabled)) {
                        bad=1; break;
                    }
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
                            val, c.folder_size_vaddr, c.folder_size_size, 5, 65536);
                    if (!c.folder_size_targets_present)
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
                } else {
                    int tgt_rc = ld_grid_conf_parse_ext_targets(key, val, &c, &seen, &ws_seen, &extra_seen);
                    if (tgt_rc < 0) { bad = 1; break; }
                    if (tgt_rc == 0) {
                    if (strcmp(key, "dock_icon_size_percent") == 0 ||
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
                    } else if (strcmp(key, "large_folder_2x1_bg_offset_x") == 0) {
                        if (!ld_grid_parse_bounded_decimal(val, -40, 40, &c.large_folder_2x1_bg_offset_x)) {
                            bad = 1; break;
                        }
                    } else if (strcmp(key, "large_folder_2x1_bg_offset_y") == 0) {
                        if (!ld_grid_parse_bounded_decimal(val, -40, 40, &c.large_folder_2x1_bg_offset_y)) {
                            bad = 1; break;
                        }
                    } else if (strcmp(key, "large_folder_2x2_bg_offset_x") == 0) {
                        if (!ld_grid_parse_bounded_decimal(val, -40, 40, &c.large_folder_2x2_bg_offset_x)) {
                            bad = 1; break;
                        }
                    } else if (strcmp(key, "large_folder_2x2_bg_offset_y") == 0) {
                        if (!ld_grid_parse_bounded_decimal(val, -40, 40, &c.large_folder_2x2_bg_offset_y)) {
                            bad = 1; break;
                        }
                    } else if (strcmp(key, "large_folder_1x2_bg_offset_x") == 0) {
                        if (!ld_grid_parse_bounded_decimal(val, -40, 40, &c.large_folder_1x2_bg_offset_x)) {
                            bad = 1; break;
                        }
                    } else if (strcmp(key, "large_folder_1x2_bg_offset_y") == 0) {
                        if (!ld_grid_parse_bounded_decimal(val, -40, 40, &c.large_folder_1x2_bg_offset_y)) {
                            bad = 1; break;
                        }
                    } else if (strcmp(key, "large_folder_4x2_bg_offset_x") == 0) {
                        if (!ld_grid_parse_bounded_decimal(val, -40, 40, &c.large_folder_4x2_bg_offset_x)) {
                            bad = 1; break;
                        }
                    } else if (strcmp(key, "large_folder_4x2_bg_offset_y") == 0) {
                        if (!ld_grid_parse_bounded_decimal(val, -40, 40, &c.large_folder_4x2_bg_offset_y)) {
                            bad = 1; break;
                        }
                    } else if (strcmp(key, "widget_2x2_bg_offset_x") == 0) {
                        if (!ld_grid_parse_bounded_decimal(val, -40, 40, &c.widget_2x2_bg_offset_x)) {
                            bad = 1; break;
                        }
                    } else if (strcmp(key, "widget_2x2_bg_offset_y") == 0) {
                        if (!ld_grid_parse_bounded_decimal(val, -40, 40, &c.widget_2x2_bg_offset_y)) {
                            bad = 1; break;
                        }
                    } else if (strcmp(key, "widget_4x2_bg_offset_x") == 0) {
                        if (!ld_grid_parse_bounded_decimal(val, -40, 40, &c.widget_4x2_bg_offset_x)) {
                            bad = 1; break;
                        }
                    } else if (strcmp(key, "widget_4x2_bg_offset_y") == 0) {
                        if (!ld_grid_parse_bounded_decimal(val, -40, 40, &c.widget_4x2_bg_offset_y)) {
                            bad = 1; break;
                        }
                    } else if (strcmp(key, "widget_4x4_bg_offset_x") == 0) {
                        if (!ld_grid_parse_bounded_decimal(val, -40, 40, &c.widget_4x4_bg_offset_x)) {
                            bad = 1; break;
                        }
                    } else if (strcmp(key, "widget_4x4_bg_offset_y") == 0) {
                        if (!ld_grid_parse_bounded_decimal(val, -40, 40, &c.widget_4x4_bg_offset_y)) {
                            bad = 1; break;
                        }
                    } else if (strcmp(key, "widget_force_dark_mode") == 0) {
                        if (!ld_grid_parse_bool01(val, &c.widget_force_dark_mode)) { bad = 1; break; }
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
                        } else if (strncmp(sub, "popup_", 6) == 0) {
                            dst = &c.scoped_glass[LD_GLASS_SCOPE_POPUP]; sub += 6;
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
                        else if (strncmp(sub, "popup_", 6) == 0) { scope = LD_GLASS_SCOPE_POPUP; sub += 6; }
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
            }
        }
        if (!bad && done && p == end && ((seen & 48u) == 0 || (seen & 48u) == 48u)) {
            c.prismal_scopes[LD_GLASS_SCOPE_GLOBAL] = c.prismal;
            for (int s = 1; s < LD_GLASS_SCOPE_COUNT; ++s) {
                ld_prismal_inherit_unset(&c.prismal_scopes[s], &c.prismal, prismal_scope_seen[s]);
            }
            ld_prismal_normalize_icon_switches(c.prismal_scopes, &c.prismal,
                                               prismal_scope_seen[LD_GLASS_SCOPE_ICON]);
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
