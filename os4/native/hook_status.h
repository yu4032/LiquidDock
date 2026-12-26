#pragma once
/* OS4 runtime hook status snapshot writer (included by native_entry.c). */

static void ld_read_proc_starttime(char *out, size_t cap) {
    if (!out || !cap) return;
    snprintf(out, cap, "0");
    FILE *sf = fopen("/proc/self/stat", "r");
    if (!sf) return;
    char buf[512];
    size_t n = fread(buf, 1, sizeof(buf) - 1, sf);
    fclose(sf);
    if (!n) return;
    buf[n] = '\0';
    const char *rp = strrchr(buf, ')');
    if (!rp) return;
    const char *p = rp + 1;
    int field = 0;
    while (*p) {
        while (*p == ' ') ++p;
        if (!*p) break;
        ++field;
        const char *start = p;
        while (*p && *p != ' ') ++p;
        if (field == 20) {
            size_t len = (size_t)(p - start);
            if (len >= cap) len = cap - 1;
            memcpy(out, start, len);
            out[len] = '\0';
            return;
        }
    }
}

static pthread_mutex_t g_hook_status_lock = PTHREAD_MUTEX_INITIALIZER;

static void ld_write_hook_status(void) {
    pthread_mutex_lock(&g_hook_status_lock);
    mkdir(LD_SM_EXT_DIR, 0770);
    const char *tmp = LD_SM_EXT_DIR "/hook_status.conf.tmp";
    const char *dst = LD_SM_EXT_DIR "/hook_status.conf";
    FILE *fp = fopen(tmp, "w");
    if (!fp) {
        pthread_mutex_unlock(&g_hook_status_lock);
        return;
    }
    char starttime[32];
    ld_read_proc_starttime(starttime, sizeof(starttime));
    unsigned patch_total = 0, patch_intact = 0;
    ld_verify_hook_sites(&patch_total, &patch_intact);
    unsigned pin_locked = __atomic_load_n(&g_pin_locked_count, __ATOMIC_RELAXED);
    unsigned pin_enomem = __atomic_load_n(&g_pin_enomem_count, __ATOMIC_RELAXED);
    unsigned pin_failed = __atomic_load_n(&g_pin_failed_count, __ATOMIC_RELAXED);
    unsigned rehook_count = __atomic_load_n(&g_pin_rehook_count, __ATOMIC_RELAXED);
    int glass_ok = g_os4_glass_installed ? 1 : 0;
    int icons_ok = g_icon_glass_installed ? 1 : 0;
    int radius_ok = (g_icon_glass_radius_installed && g_getstream_add_rt != 0) ? 1 : 0;
    int widgets_ok = (g_widget_init_miui_attr_installed && g_rv_hook_installed
            && g_pad_widget_glass_installed) ? 1 : 0;
    int grid_ok = g_layout_hooks_ready ? 1 : 0;
    int dock_ok = ((g_orig_dock_background != NULL || g_orig_dock_bg_sync != NULL)
            && g_orig_dock_spacing != NULL) ? 1 : 0;
    int divider_ok = (g_dp_inner_orig != NULL && g_dp_bg_orig != NULL) ? 1 : 0;
    int recents_ok = g_recents_blur_installed ? 1 : 0;
    int home_icons_ok = (g_home_options.icon_size_enabled && g_orig_home_pipeline != NULL) ? 1 : 0;
    int home_margins_ok = g_hm_cc_orig != NULL ? 1 : 0;
    int home_margins_state = __atomic_load_n(&g_hm_status, __ATOMIC_RELAXED);
    unsigned home_margins_hits = __atomic_load_n(&g_hm_context_hits, __ATOMIC_RELAXED);
    unsigned home_margins_scopes = __atomic_load_n(&g_hm_scope_mask, __ATOMIC_RELAXED);
    unsigned home_margins_dirs = __atomic_load_n(&g_hm_dir_mask, __ATOMIC_RELAXED);
    int big_folder_ok = g_folder_corner_drag_installed ? 1 : 0;
    int widget_1x1_ok = g_w1x1_menu_installed ? 1 : 0;
    int folder_cols_ready = (g_home_options.folder_grid_cols > 0 && g_folder_grid_cols > 0) ? 1 : 0;
    int folder_rows_ready = (g_home_options.folder_grid_rows > 0 && g_folder_grid_rows > 0) ? 1 : 0;
    int folder_grid_ok = ((g_home_options.folder_grid_cols <= 0 || folder_cols_ready)
            && (g_home_options.folder_grid_rows <= 0 || folder_rows_ready)
            && (folder_cols_ready || folder_rows_ready)) ? 1 : 0;
    int ws_hooks = __atomic_load_n(&g_ws_hooks_installed_count, __ATOMIC_ACQUIRE);
    int workstation_ok = ws_hooks > 0 ? 1 : 0;
    int folder_swipe_ok = (g_fsp_installed && g_fsp_core_ok) ? 1 : 0;
    unsigned widget_dark_mask = g_wdm_component_mask;
    int widget_dark_ok = (widget_dark_mask != 0) ? 1 : 0;

    int boot_glass = (g_home_options.glass_enabled || g_home_options.soft_glass_enabled) ? 1 : 0;
    int boot_glass_icons = (boot_glass && g_home_options.glass_icons) ? 1 : 0;
    int boot_glass_icon_radius = (boot_glass_icons && g_home_options.glass_icon_corner > 0.0) ? 1 : 0;
    int boot_glass_widgets = (boot_glass && g_home_options.glass_widgets) ? 1 : 0;
    int boot_grid = (g_grid_cols > 0 && g_grid_rows > 0) ? 1 : 0;
    int boot_dock = g_home_options.dock.enabled ? 1 : 0;
    int boot_divider = 1;
    int boot_recents = (g_home_options.recents_blur_percent != 100
            || g_home_options.allapps_blur_percent != 100
            || g_home_options.ws_allapps_blur_percent != 100
            || g_home_options.folder_blur_percent != 100
            || g_home_options.shortcut_blur_percent != 100) ? 1 : 0;
    int boot_home_icons = g_home_options.icon_size_enabled ? 1 : 0;
    int boot_home_margins = ld_hm_has_any_offsets() ? 1 : 0;
    int boot_big_folder = g_home_options.big_folder_enabled ? 1 : 0;
    int boot_widget_1x1 = g_home_options.widget_1x1_to_2x2_enabled ? 1 : 0;
    int boot_folder_grid = (g_home_options.folder_grid_cols > 0
            || g_home_options.folder_grid_rows > 0) ? 1 : 0;
    int boot_workstation = g_home_options.ws.dock_custom ? 1 : 0;
    int boot_folder_swipe = g_home_options.folder_swipe_page_enabled ? 1 : 0;
    int boot_widget_dark = g_home_options.widget_force_dark_mode ? 1 : 0;

    fprintf(fp,
            "pid=%d\n"
            "proc_starttime=%s\n"
            "pin_locked=%u\n"
            "pin_enomem=%u\n"
            "pin_failed=%u\n"
            "patch_total=%u\n"
            "patch_intact=%u\n"
            "rehook_count=%u\n"
            "glass=%d\n"
            "glass_icons=%d\n"
            "glass_icon_radius=%d\n"
            "glass_widgets=%d\n"
            "grid=%d\n"
            "dock=%d\n"
            "divider=%d\n"
            "recents=%d\n"
            "home_icons=%d\n"
            "home_margins=%d\n"
            "home_margins_state=%d\n"
            "home_margins_detail=%s\n"
            "home_margins_context_hits=%u\n"
            "home_margins_scope_mask=%u\n"
            "home_margins_dir_mask=%u\n"
            "big_folder=%d\n"
            "widget_1x1=%d\n"
            "frb_adapter=%d\n"
            "folder_grid=%d\n"
            "folder_cols_ready=%d\n"
            "folder_rows_ready=%d\n"
            "folder_open_fix=%d\n"
            "workstation=%d\n"
            "workstation_hooks=%d\n"
            "folder_swipe_page=%d\n"
            "folder_swipe_hooks=%d\n"
            "widget_dark_mode=%d\n"
            "widget_dark_mode_hooks=%d\n"
            "widget_dark_mode_mask=%u\n"
            "boot_glass=%d\n"
            "boot_glass_icons=%d\n"
            "boot_glass_icon_radius=%d\n"
            "boot_glass_widgets=%d\n"
            "boot_grid=%d\n"
            "boot_dock=%d\n"
            "boot_divider=%d\n"
            "boot_recents=%d\n"
            "boot_home_icons=%d\n"
            "boot_home_margins=%d\n"
            "boot_big_folder=%d\n"
            "boot_widget_1x1=%d\n"
            "boot_folder_grid=%d\n"
            "boot_workstation=%d\n"
            "boot_folder_swipe_page=%d\n"
            "boot_widget_dark_mode=%d\n",
            (int)getpid(), starttime,
            pin_locked, pin_enomem, pin_failed,
            patch_total, patch_intact, rehook_count,
            glass_ok, icons_ok, radius_ok, widgets_ok,
            grid_ok, dock_ok, divider_ok, recents_ok,
            home_icons_ok, home_margins_ok, home_margins_state,
            ld_hm_status_name(home_margins_state), home_margins_hits,
            home_margins_scopes, home_margins_dirs,
            big_folder_ok, widget_1x1_ok, ld_frb_adapter_ready(),
            folder_grid_ok, folder_cols_ready, folder_rows_ready,
            g_fof.installed_count,
            workstation_ok, ws_hooks,
            folder_swipe_ok, g_fsp_hooks_count,
            widget_dark_ok, g_wdm_hooks_count, widget_dark_mask,
            boot_glass, boot_glass_icons, boot_glass_icon_radius, boot_glass_widgets,
            boot_grid, boot_dock, boot_divider, boot_recents,
            boot_home_icons, boot_home_margins, boot_big_folder, boot_widget_1x1,
            boot_folder_grid, boot_workstation,
            boot_folder_swipe, boot_widget_dark);
    int sampling_status = __atomic_load_n(&g_ld_compose_sampling_capability, __ATOMIC_ACQUIRE);
    if (sampling_status == LD_SAMPLING_SUPPORTED &&
        !__atomic_load_n(&g_ld_glass_sampling_path_ready, __ATOMIC_ACQUIRE)) {
        sampling_status = LD_SAMPLING_MATCHED_NOT_READY;
    }
    fprintf(fp, "prismal_sampling_capability=%d\n", sampling_status);
    fclose(fp);
    rename(tmp, dst);
    pthread_mutex_unlock(&g_hook_status_lock);
}
