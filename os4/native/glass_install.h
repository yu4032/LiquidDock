#pragma once
/* OS4 Recents blur and glass pipeline hook installation (included by native_entry.c). */

static void ld_install_os4_recents_blur_one(const struct native_api *api,
        const ld_lib_info *lib, uint64_t v, uint64_t len, void *repl, void **orig,
        const char *label)
{
    uintptr_t target = 0;
    if (!ld_vaddr_to_runtime(lib, (uintptr_t)v, &target) ||
            !executable_range(target, (size_t)len) ||
            *(const uint32_t *)target != 0xa9bf79fdu) {
        ld_blog("OS4 Recents %s skipped: target invalid or prologue mismatch", label);
        return;
    }
    if (g_home_options.hook_safety_enabled) {
        char apk[256];
        uint8_t file_bytes[2048];
        bool match = false;
        if (len <= sizeof(file_bytes) && ld_apk_real_path(ld_launcher_apk_substr(), apk, sizeof apk)) {
            int fd = open(apk, O_RDONLY | O_CLOEXEC);
            if (fd >= 0) {
                for (uint16_t j = 0; j < lib->phnum; j++) {
                    uint64_t off, base, sz, mem;
                    if (!ld_phdr_load(lib, j, &off, &base, &sz, &mem)) continue;
                    if (v < base || v - base > sz || len > sz - (v - base)) continue;
                    uint64_t at = lib->entry_off + off + (v - base);
                    ssize_t rd = pread(fd, file_bytes, (size_t)len, (off_t)at);
                    if (rd == (ssize_t)len && memcmp((const void *)target, file_bytes, (size_t)len) == 0) {
                        match = true;
                    }
                    break;
                }
                close(fd);
            }
        }
        if (!match) {
            ld_blog("OS4 Recents %s skipped: strict ELF body mismatch", label);
            return;
        }
    }
    int rc = api->hook((void *)target, repl, orig);
    if (rc == 0 && *orig && ld_pin_code_pages_soft(target, 16)) {
        g_recents_blur_installed = true;
        ld_blog("OS4 Recents %s installed: percent=%u", label,
                (unsigned)__atomic_load_n(&g_os4_recents_blur_percent, __ATOMIC_RELAXED));
    } else {
        ld_blog("OS4 Recents %s install failed rc=%d backup=%d", label, rc, *orig != NULL);
    }
}

static void ld_install_os4_recents_blur(const struct native_api *api, const ld_lib_info *lib)
{
    if (g_recents_blur_installed || g_recents_blur_attempted) return;
    g_recents_blur_attempted = true;
    int r_pct = g_home_options.recents_blur_percent;
    if (r_pct < 0 || r_pct > 100) r_pct = 100;
    int a_pct = g_home_options.allapps_blur_percent;
    if (a_pct < 0 || a_pct > 100) a_pct = 100;
    int wa_pct = g_home_options.ws_allapps_blur_percent;
    if (wa_pct < 0 || wa_pct > 100) wa_pct = 100;
    int f_pct = g_home_options.folder_blur_percent;
    if (f_pct < 0 || f_pct > 100) f_pct = 100;
    int s_pct = g_home_options.shortcut_blur_percent;
    if (s_pct < 0 || s_pct > 100) s_pct = 100;
    __atomic_store_n(&g_os4_recents_blur_percent, (uint32_t)r_pct, __ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_allapps_blur_percent, (uint32_t)a_pct, __ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_ws_allapps_blur_percent, (uint32_t)wa_pct, __ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_folder_blur_percent, (uint32_t)f_pct, __ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_shortcut_blur_percent, (uint32_t)s_pct, __ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_shortcut_popup_glass_enabled,
            g_home_options.shortcut_popup_glass ? 1u : 0u, __ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_shortcut_popup_dark_mode,
            g_home_options.shortcut_popup_dark_mode ? 1u : 0u, __ATOMIC_RELEASE);
    if (g_home_options.recents_blur_target_present && g_home_options.recents_blur_target_count > 0) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.recents_blur_vaddr[0], g_home_options.recents_blur_size[0],
                (void *)repl_os4_recents_blur_radius, &g_orig_recents_blur_radius, "blur gate");
        if (g_home_options.recents_blur_target_count >= 2) {
            ld_install_os4_recents_blur_one(api, lib,
                    g_home_options.recents_blur_vaddr[1], g_home_options.recents_blur_size[1],
                    (void *)repl_os4_recents_home_hold, &g_orig_recents_home_hold, "home-hold gate");
        }
    }
    if (g_home_options.allapps_blur_vaddr) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.allapps_blur_vaddr, g_home_options.allapps_blur_size,
                (void *)repl_os4_allapps_blur_radius, &g_orig_allapps_blur_radius, "allapps blur gate");
    }
    if (g_home_options.ws_allapps_blur_target_count >= 1) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.ws_allapps_blur_vaddr[0], g_home_options.ws_allapps_blur_size[0],
                (void *)repl_os4_ws_allapps_blur_build, &g_orig_ws_allapps_blur_build, "ws allapps blur gate");
    }
    if (g_home_options.ws_allapps_blur_target_count >= 2) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.ws_allapps_blur_vaddr[1], g_home_options.ws_allapps_blur_size[1],
                (void *)repl_os4_ws_allapps_fast_blur, &g_orig_ws_allapps_fast_blur, "ws allapps fast blur gate");
    }
    if (g_home_options.ws_allapps_blur_target_count >= 3) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.ws_allapps_blur_vaddr[2], g_home_options.ws_allapps_blur_size[2],
                (void *)repl_os4_ws_fast_blur, &g_orig_ws_fast_blur, "ws fast blur gate");
    }
    if (g_home_options.folder_blur_vaddr) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.folder_blur_vaddr, g_home_options.folder_blur_size,
                (void *)repl_os4_folder_blur_radius, &g_orig_folder_blur_radius, "folder blur gate");
    }
    if (g_home_options.shortcut_blur_target_count >= 1 && !g_orig_shortcut_blur_params) {
        int ep_installed = 0;
        uintptr_t fn = 0;
        size_t sz = g_home_options.shortcut_blur_size[0];
        if (ld_vaddr_to_runtime(lib, g_home_options.shortcut_blur_vaddr[0], &fn) &&
            fn && sz >= 0x20u && sz <= 0x400u && executable_range(fn, sz)) {
            uint32_t words[256];
            size_t n = sz / 4u;
            if (n > 256u) n = 256u;
            if (ld_read_heap(fn, words, n * 4u)) {
                for (size_t i = 1u; i + 2u < n; i++) {
                    if (words[i] == 0xaa1d03efu &&
                        words[i + 1u] == 0xa8c179fdu &&
                        words[i + 2u] == 0xd65f03c0u) {
                        uintptr_t site = fn + (uintptr_t)(i - 1u) * 4u;
                        if (ld_hook_site_safe(site, "shortcut_blur_params_ep")) {
                            int rc = api->hook((void *)site,
                                               (void *)repl_os4_shortcut_blur_params_ep,
                                               &g_orig_shortcut_blur_params);
                            if (rc == 0 && g_orig_shortcut_blur_params &&
                                ld_pin_code_pages_soft(site, 16u)) {
                                ep_installed = 1;
                                ld_blog("OS4 shortcut params blur epilogue gate installed at %p (+0x%zx)",
                                        (void *)site, (size_t)(site - fn));
                            }
                        }
                        break;
                    }
                }
            }
        }
        if (!ep_installed) {
            ld_install_os4_recents_blur_one(api, lib,
                    g_home_options.shortcut_blur_vaddr[0], g_home_options.shortcut_blur_size[0],
                    (void *)repl_os4_shortcut_blur_params, &g_orig_shortcut_blur_params, "shortcut params blur gate");
        }
    }
    if (g_home_options.shortcut_blur_target_count >= 2) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.shortcut_blur_vaddr[1], g_home_options.shortcut_blur_size[1],
                (void *)repl_os4_shortcut_blur_radius, &g_orig_shortcut_blur_radius, "shortcut radius blur gate");
    }
    if (g_home_options.shortcut_blur_target_count >= 3 && !g_orig_popup_blur_v2) {
        uintptr_t fn = 0;
        size_t sz = g_home_options.shortcut_blur_size[2];
        if (ld_vaddr_to_runtime(lib, g_home_options.shortcut_blur_vaddr[2], &fn) &&
            fn && sz >= 0x80u && sz <= 0x1000u && executable_range(fn, sz)) {
            uint32_t words[512];
            size_t n = sz / 4u;
            if (n > 512u) n = 512u;
            if (ld_read_heap(fn, words, n * 4u)) {
                int off_d0 = 0, off_d1 = 0, off_holder = 0, ep_idx = -1;
                for (size_t i = 0; i < n; i++) {
                    uint32_t w = words[i];
                    if (!off_d0 && (w & 0xffe00fffu) == 0xfc0003a0u) {
                        int v = (int)((w >> 12) & 0x1ffu);
                        off_d0 = (v >= 256) ? (v - 512) : v;
                    }
                    if (!off_d1 && (w & 0xffe00fffu) == 0xfc0003a1u) {
                        int v = (int)((w >> 12) & 0x1ffu);
                        off_d1 = (v >= 256) ? (v - 512) : v;
                    }
                    if (!off_holder && i + 1u < n && w == 0xf84072e8u &&
                        (words[i + 1u] & 0xffe00fffu) == 0xf80003a8u) {
                        int v = (int)((words[i + 1u] >> 12) & 0x1ffu);
                        off_holder = (v >= 256) ? (v - 512) : v;
                    }
                    if (ep_idx < 0 && i + 3u < n &&
                        words[i] == 0xaa1603e0u && words[i + 1u] == 0xaa1d03efu &&
                        words[i + 2u] == 0xa8c179fdu && words[i + 3u] == 0xd65f03c0u) {
                        ep_idx = (int)i;
                    }
                }
                if (off_d0 < 0 && off_d1 < 0 && off_holder < 0 && ep_idx > 0) {
                    uintptr_t ep_addr = fn + (uintptr_t)ep_idx * 4u;
                    g_popup_blur_v2_off_d0 = off_d0;
                    g_popup_blur_v2_off_d1 = off_d1;
                    g_popup_blur_v2_off_holder = off_holder;
                    g_popup_blur_v2_decoded = 1;
                    if (ld_hook_site_safe(ep_addr, "popup_blur_v2")) {
                        int rc = api->hook((void *)ep_addr, (void *)repl_os4_popup_blur_v2, &g_orig_popup_blur_v2);
                        if (rc == 0 && g_orig_popup_blur_v2 && ld_pin_code_pages_soft(ep_addr, 16)) {
                            ld_blog("OS4 popup glass hook installed: ep=0x%lx d0=%d d1=%d holder=%d",
                                    (unsigned long)(ep_addr - lib->elf_base), off_d0, off_d1, off_holder);
                        } else {
                            ld_blog("OS4 popup glass hook install failed rc=%d", rc);
                        }
                    }
                } else {
                    ld_blog("OS4 popup glass decode incomplete: d0=%d d1=%d holder=%d ep=%d",
                            off_d0, off_d1, off_holder, ep_idx);
                }
            }
        }
    }
    if (g_home_options.shortcut_blur_target_count >= 4) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.shortcut_blur_vaddr[3], g_home_options.shortcut_blur_size[3],
                (void *)repl_os4_shortcut_is_dark, &g_orig_shortcut_is_dark, "shortcut dark mode gate");
    }
    if (g_home_options.shortcut_blur_target_count >= 5) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.shortcut_blur_vaddr[4], g_home_options.shortcut_blur_size[4],
                (void *)repl_os4_shortcut_show_overlay, &g_orig_shortcut_show_overlay, "shortcut show overlay");
    }
    if (g_home_options.shortcut_blur_target_count >= 6) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.shortcut_blur_vaddr[5], g_home_options.shortcut_blur_size[5],
                (void *)repl_os4_shortcut_hide_overlay, &g_orig_shortcut_hide_overlay, "shortcut hide overlay");
    }
    for (size_t di = 0; di < 2; di++) {
        size_t idx = 6 + di;
        void **orig_slot = (di == 0) ? &g_orig_shortcut_divider_stacked : &g_orig_shortcut_divider_mirror;
        void *repl_fn = (di == 0) ? (void *)repl_os4_shortcut_divider_stacked : (void *)repl_os4_shortcut_divider_mirror;
        if (*orig_slot || g_home_options.shortcut_blur_target_count <= idx) continue;
        uintptr_t fn_rt = 0;
        size_t fn_sz = g_home_options.shortcut_blur_size[idx];
        if (!g_home_options.shortcut_blur_vaddr[idx] || fn_sz < 0x40u ||
            !ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.shortcut_blur_vaddr[idx], &fn_rt) ||
            !executable_range(fn_rt, fn_sz)) {
            continue;
        }
        const uint32_t *w = (const uint32_t *)fn_rt;
        size_t nw = fn_sz / 4u;
        for (size_t i = 0; i + 1 < nw; i++) {
            if (w[i] == 0x6b10001fu && (w[i + 1] & 0xff00001fu) == 0x54000001u) {
                uintptr_t site = fn_rt + i * 4u;
                if (api->hook((void *)site, repl_fn, orig_slot) == 0 && *orig_slot) {
                    ld_pin_code_pages_soft(site, 16u);
                    ld_blog("OS4 shortcut divider dark gate[%zu] installed at %p (+0x%zx)",
                            di, (void *)site, i * 4u);
                }
                break;
            }
        }
    }
    __atomic_store_n(&g_ld_conf_inotify_cb, ld_prismal_inotify_reload_cb, __ATOMIC_RELEASE);
}

/* Direct Dart AOT gates, resolved by name from the installed Launcher ELF. */
static void ld_install_os4_glass(const struct native_api *api,const ld_lib_info *lib)
{
    if(g_os4_glass_installed || g_os4_glass_attempted) return;
    if(!g_home_options.glass_targets_present) {
        ld_blog("OS4 glass gate unavailable: glass_targets not published; requesting auto-sync");
        ld_request_os4_sync_async();
        return;
    }
    g_os4_glass_attempted=true;
    const char *symbols[3]={
        "BlurUtilities.isGlassMaterialSupported",
        "BlurUtilities.isHyperMaterialSupported",
        "BlurUtilities.isMaterialDisabled",
    };
    const char *render_symbols[9]={
        "BlurUtilities.isBlurSupported",
        "BlurUtilities.isMamlBlurSupported",
        "BlurUtilities.isAnyMaterialActive",
        "BlurUtilities.isWidgetMaterialActive",
        "BlurUtilities.isThreeLayerBlurSupported",
        "BlurUtilities.isFolderBlurSupported",
        "WidgetMaterialUtils.isGlassOs4SupportedSync",
        "GlassPressHighlightWidget.isSupported",
        "_HyperMaterialWidgetState._computeEffective",
    };
    void *replacements[3]={
        (void *)repl_os4_glass_supported,
        (void *)repl_os4_hyper_supported,
        (void *)repl_os4_material_enabled,
    };
    void *render_replacements[9]={
        (void *)repl_os4_blur_supported,
        (void *)repl_os4_maml_blur_supported,
        (void *)repl_os4_any_material_active,
        (void *)repl_os4_widget_material_active,
        (void *)repl_os4_three_layer_blur_supported,
        (void *)repl_os4_folder_blur_supported,
        (void *)repl_os4_widget_glass_supported,
        (void *)repl_os4_press_light_supported,
        (void *)repl_os4_hyper_material_effective,
    };
    uintptr_t targets[3]={0};
    uintptr_t render_targets[9]={0};
    bool render_ready[9]={0};
    uintptr_t pipeline[4]={0};
    bool pipeline_verified[4]={0};
    uintptr_t passblur_target=0;
    bool passblur_ready=false;
    bool strict=g_home_options.hook_safety_enabled;
    char path[256];
    struct stat st={0};
    void *mapping=MAP_FAILED;
    const unsigned char *apk=NULL;
    int ready=1;
    if(strict) {
        if(!ld_apk_real_path(ld_launcher_apk_substr(),path,sizeof path)) {
            ld_blog("OS4 glass safety check unavailable: APK path"); return;
        }
        int fd=open(path,O_RDONLY|O_CLOEXEC);
        if(fd<0) { ld_blog("OS4 glass safety check unavailable: APK read"); return; }
        if(fstat(fd,&st)==0 && st.st_size>0 && st.st_size<128*1024*1024)
            mapping=mmap(NULL,(size_t)st.st_size,PROT_READ,MAP_PRIVATE,fd,0);
        close(fd);
        if(mapping==MAP_FAILED) { ld_blog("OS4 glass safety check unavailable: mmap"); return; }
        apk=mapping;
        ready=lib->entry_off<(size_t)st.st_size;
    }
    for(size_t i=0;i<3 && ready;i++) {
        uint64_t vaddr=g_home_options.glass_vaddr[i];
        uint64_t len=g_home_options.glass_size[i];
        if(!ld_vaddr_to_runtime(lib,(uintptr_t)vaddr,&targets[i])
                || !executable_range(targets[i],(size_t)len)) {
            ld_blog("OS4 glass gate unavailable: target %s unmapped at %llx",
                    symbols[i],(unsigned long long)vaddr);
            ready=0; break;
        }
        /* Verify target function prologue; in strict mode compare to APK bytes. */
        int found = (*(const uint32_t *)targets[i] == 0xa9bf79fdu);
        if(strict) {
            found=0;
            for(uint16_t k=0;k<lib->phnum;k++) {
                uint64_t po,pv,pfs,pms;
                if(!ld_phdr_load(lib,k,&po,&pv,&pfs,&pms)) continue;
                if(vaddr<pv || vaddr-pv>pfs || len>pfs-(vaddr-pv)) continue;
                uint64_t off=lib->entry_off+po+(vaddr-pv);
                if(off>(uint64_t)st.st_size || len>(uint64_t)st.st_size-off) continue;
                if(memcmp((const void *)targets[i],apk+off,(size_t)len)==0
                        && *(const uint32_t *)targets[i]==0xa9bf79fdu) found=1;
                break;
            }
        }
        if(!found) {
            ld_blog("OS4 glass gate unavailable: function %s changed",symbols[i]);
            ready=0;
        }
    }
    if(ready && g_home_options.render_targets_present) {
        for(size_t i=0;i<9;i++) {
            uint64_t v=g_home_options.render_vaddr[i];
            uint64_t len=g_home_options.render_size[i];
            if(!ld_vaddr_to_runtime(lib,(uintptr_t)v,&render_targets[i])
                    || !executable_range(render_targets[i],(size_t)len)) {
                ld_blog("OS4 render gate skipped: %s unmapped at %llx",
                        render_symbols[i],(unsigned long long)v);
                continue;
            }
            render_ready[i] = (*(const uint32_t *)render_targets[i] == 0xa9bf79fdu);
            if(strict) {
                for(uint16_t j=0;j<lib->phnum;j++) {
                    uint64_t off,base,sz,mem;
                    if(!ld_phdr_load(lib,j,&off,&base,&sz,&mem)) continue;
                    if(v<base || v-base>sz || len>sz-(v-base)) continue;
                    uint64_t at=lib->entry_off+off+(v-base);
                    if(at<=(uint64_t)st.st_size && len<=(uint64_t)st.st_size-at) {
                        render_ready[i]=!memcmp((const void *)render_targets[i],apk+at,(size_t)len)
                            && *(const uint32_t *)render_targets[i]==0xa9bf79fdu;
                    }
                    break;
                }
            }
            if(!render_ready[i]) ld_blog("OS4 render gate skipped: %s body mismatch",render_symbols[i]);
        }
    } else if(ready) {
        ld_blog("OS4 extended render gates unavailable: render_targets was not published");
    }
    if(ready && g_home_options.passblur_target_present
            ) {
        uint64_t v=g_home_options.passblur_vaddr;
        uint64_t len=g_home_options.passblur_size;
        if(ld_vaddr_to_runtime(lib,(uintptr_t)v,&passblur_target)
                && executable_range(passblur_target,(size_t)len)) {
            passblur_ready = (*(const uint32_t *)passblur_target == 0xa9bf79fdu);
            if(strict) {
                for(uint16_t j=0;j<lib->phnum;j++) {
                    uint64_t off,base,sz,mem;
                    if(!ld_phdr_load(lib,j,&off,&base,&sz,&mem)) continue;
                    if(v<base || v-base>sz || len>sz-(v-base)) continue;
                    uint64_t at=lib->entry_off+off+(v-base);
                    if(at<=(uint64_t)st.st_size && len<=(uint64_t)st.st_size-at) {
                        passblur_ready=!memcmp((const void *)passblur_target,apk+at,(size_t)len)
                            && *(const uint32_t *)passblur_target==0xa9bf79fdu;
                    }
                    break;
                }
            }
            if(!passblur_ready) ld_blog("OS4 PassBlur gate skipped: target body mismatch");
        } else {
            ld_blog("OS4 PassBlur gate skipped: target unmapped at %llx",(unsigned long long)v);
        }
    } else if(ready) {
        ld_blog("OS4 PassBlur gate unavailable: passblur_target was not published");
    }
    if(ready && g_home_options.glass_observers_present) {
        for(size_t i=0;i<3;i++) {
            uint64_t v=g_home_options.glass_obs_vaddr[i];
            uint64_t len=g_home_options.glass_obs_size[i];
            if(!ld_vaddr_to_runtime(lib,(uintptr_t)v,&pipeline[i])
                    || !executable_range(pipeline[i],(size_t)len)) continue;
            if(!strict) {
                pipeline_verified[i] = (*(const uint32_t *)pipeline[i] == 0xa9bf79fdu);
                continue;
            }
            for(uint16_t j=0;j<lib->phnum;j++) {
                uint64_t off,base,sz,mem;
                if(!ld_phdr_load(lib,j,&off,&base,&sz,&mem)) continue;
                if(v<base || v-base>sz || len>sz-(v-base)) continue;
                uint64_t at=lib->entry_off+off+(v-base);
                if(at>(uint64_t)st.st_size || len>(uint64_t)st.st_size-at) continue;
                pipeline_verified[i]=!strict ||
                    (!memcmp((const void *)pipeline[i],apk+at,(size_t)len)
                    && *(const uint32_t *)pipeline[i]==0xa9bf79fdu);
                break;
            }
        }
    }
    if(mapping!=MAP_FAILED) munmap(mapping,(size_t)st.st_size);
    if(!ready) {
        ld_request_os4_sync_async();
        return;
    }
    for(size_t i=0;i<3;i++) {
        int rc=api->hook((void *)targets[i],replacements[i],&g_os4_glass_original[i]);
        if(rc!=0 || !g_os4_glass_original[i]
                || !ld_pin_code_pages_soft(targets[i],16)) {
            /* Any previously installed hooks still tail-call the original. */
            ld_blog("OS4 glass gate unavailable: hook/pin %zu rc=%d",i,rc);
            return;
        }
    }
    int any_glass_on = g_home_options.glass_enabled || g_home_options.soft_glass_enabled;
    __atomic_store_n(&g_os4_glass_override,
            any_glass_on ? 1u : 0u,__ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_widget_glass_override,
            (any_glass_on && g_home_options.glass_widgets) ? 1u : 0u,
            __ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_large_folder_glass_override,
            (any_glass_on && g_home_options.large_folder_glass) ? 1u : 0u,
            __ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_big_folder_enabled,
            g_home_options.big_folder_enabled ? 1u : 0u,__ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_widget_1x1_to_2x2_enabled,
            g_home_options.widget_1x1_to_2x2_enabled ? 1u : 0u,__ATOMIC_RELEASE);
    g_os4_glass_installed=true;
    ld_blog("OS4 glass gates installed: 3 vendor predicates enabled=%d",
            g_home_options.glass_enabled);
    unsigned render_mask=0;
    for(size_t i=0;i<9;i++) {
        if(!render_ready[i]) continue;
        int rc=api->hook((void *)render_targets[i],render_replacements[i],
                &g_os4_render_gate_original[i]);
        if(rc==0 && g_os4_render_gate_original[i]
                && ld_pin_code_pages_soft(render_targets[i],16)) {
            g_os4_render_gate_mask|=(uint16_t)(1u<<i);
            render_mask|=1u<<i;
            ld_blog("OS4 render gate installed: %s enabled=%d",
                    render_symbols[i],g_home_options.glass_enabled);
        } else {
            ld_blog("OS4 render gate install failed: %s rc=%d backup=%d",
                    render_symbols[i],rc,g_os4_render_gate_original[i]!=NULL);
        }
    }
    g_os4_render_gates_installed=render_mask==((1u<<9)-1u);
    if(passblur_ready && !g_passblur_supported_installed) {
        int rc=api->hook((void *)passblur_target,(void *)repl_os4_passblur_supported,
                &g_orig_passblur_supported);
        if(rc==0 && g_orig_passblur_supported && ld_pin_code_pages_soft(passblur_target,16)) {
            g_passblur_supported_installed=true;
            ld_blog("OS4 PassBlur support gate installed: enabled=%d",
                    g_home_options.glass_enabled);
        } else {
            ld_blog("OS4 PassBlur gate install failed rc=%d backup=%d",rc,
                    g_orig_passblur_supported!=NULL);
        }
    }
    if(g_home_options.folder_target_present && g_home_options.big_folder_enabled && !g_folder_corner_drag_installed) {
        uintptr_t folder_target=0;
        if(ld_vaddr_to_runtime(lib,(uintptr_t)g_home_options.folder_target_vaddr,&folder_target)
                && executable_range(folder_target,(size_t)g_home_options.folder_target_size)) {
            int rc=api->hook((void *)folder_target,(void *)repl_os4_folder_corner_drag,
                    &g_orig_folder_corner_drag);
            if(rc==0 && g_orig_folder_corner_drag && ld_pin_code_pages_soft(folder_target,16)) {
                g_folder_corner_drag_installed=true;
                ld_blog("OS4 big folder gate installed: target=%p", (void *)folder_target);
            } else {
                ld_blog("OS4 big folder gate install failed rc=%d", rc);
            }
        } else {
            ld_blog("OS4 big folder gate unmapped at %llx",
                    (unsigned long long)g_home_options.folder_target_vaddr);
        }
    }
    if(g_home_options.folder_pad_targets_present && g_home_options.big_folder_enabled) {
        static bool g_folder_pad_bypass_installed = false;
        if(!g_folder_pad_bypass_installed) {
            int32_t pad_imm = -1;
            if (g_home_options.folder_pad_target_count >= 5) {
                uintptr_t fn_y = 0, fn_x = 0;
                size_t sz_y = g_home_options.folder_pad_size[3], sz_x = g_home_options.folder_pad_size[4];
                if (sz_y >= 8 && sz_x >= 8 &&
                        ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.folder_pad_vaddr[3], &fn_y) &&
                        ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.folder_pad_vaddr[4], &fn_x) &&
                        executable_range(fn_y, sz_y) && executable_range(fn_x, sz_x)) {
                    for (size_t oy = 0; oy + 8 <= sz_y && pad_imm < 0; oy += 4) {
                        uint32_t y0 = *(volatile uint32_t *)(fn_y + oy);
                        if ((y0 & 0xffe00c00u) != 0xb8400000u) continue;
                        uint32_t yrt = y0 & 0x1fu;
                        uint32_t y1 = *(volatile uint32_t *)(fn_y + oy + 4);
                        if (y1 != (0x8b1c8000u | (yrt << 5) | yrt)) continue;
                        int32_t cand = (int32_t)((y0 >> 12) & 0x1ffu);
                        for (size_t ox = 0; ox + 8 <= sz_x; ox += 4) {
                            uint32_t x0 = *(volatile uint32_t *)(fn_x + ox);
                            if ((x0 & 0xfffffc00u) != (0xb8400000u | ((uint32_t)cand << 12))) continue;
                            uint32_t xrt = x0 & 0x1fu;
                            uint32_t x1 = *(volatile uint32_t *)(fn_x + ox + 4);
                            if (x1 == (0x8b1c8000u | (xrt << 5) | xrt)) {
                                pad_imm = cand;
                                break;
                            }
                        }
                    }
                }
            }
            if (pad_imm < 0) pad_imm = 0xe7;
            uint32_t pad_ldur_mask = 0xb8400000u | ((uint32_t)(pad_imm & 0x1ff) << 12);
            size_t patched = 0;
            for(size_t i = 0; i < g_home_options.folder_pad_target_count && i < 16; i++) {
                uintptr_t fn_rt = 0;
                size_t fn_sz = g_home_options.folder_pad_size[i];
                if(fn_sz < 8 || !ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.folder_pad_vaddr[i], &fn_rt)
                        || !executable_range(fn_rt, fn_sz)) {
                    continue;
                }
                for(size_t off = 0; off + 8 <= fn_sz; off += 4) {
                    uintptr_t site = fn_rt + off;
                    uint32_t w0 = *(volatile uint32_t *)site;
                    if((w0 & 0xfffffc00u) != pad_ldur_mask) continue; /* ldur wRt, [xRn, #pad_imm] */
                    uint32_t rt_reg = w0 & 0x1fu;
                    uint32_t w1 = *(volatile uint32_t *)(site + 4);
                    if(w1 != (0x8b1c8000u | (rt_reg << 5) | rt_reg)) continue; /* add xRt, xRt, x28, lsl #32 */
                    uint32_t patch = 0x1100c2c0u | rt_reg; /* add wRt, w22, #0x30 (Dart false) */
                    if(ld_patch_text_word(site, w0, patch) == 0) {
                        ld_pin_code_pages_soft(site, 4);
                        ld_record_hook_site_words(site, 1u);
                        patched++;
                    }
                }
            }
            g_folder_pad_bypass_installed = true;
            ld_blog("OS4 big folder Pad bypass installed: patched=%zu targets=%zu pad_imm=0x%x",
                    patched, g_home_options.folder_pad_target_count, (unsigned)pad_imm);
        }
    }
    if (g_home_options.use_drag_material || g_home_options.prismal.disable_stationary_downsample) {
        static bool g_blur_degrade_hook_installed = false;
        if (!g_blur_degrade_hook_installed) {
            uintptr_t deg_rt = 0, bet_rt = 0;
            if (g_home_options.blur_degrade_vaddr &&
                ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.blur_degrade_vaddr, &deg_rt) &&
                executable_range(deg_rt, 16) && *(const uint32_t *)deg_rt == 0xa9bf79fdu) {
                void *bak = NULL;
                if (api->hook((void *)deg_rt, (void *)repl_ws_skip_blur_degrade, &bak) == 0 && bak) {
                    ld_pin_code_pages_soft(deg_rt, 16);
                    ld_blog("OS4 skip blur degrade installed at %p", (void *)deg_rt);
                }
            }
            if (g_home_options.blur_better_down_vaddr &&
                ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.blur_better_down_vaddr, &bet_rt) &&
                executable_range(bet_rt, 16) && *(const uint32_t *)bet_rt == 0xa9bf79fdu) {
                void *bak = NULL;
                if (api->hook((void *)bet_rt, (void *)repl_ws_skip_blur_degrade, &bak) == 0 && bak) {
                    ld_pin_code_pages_soft(bet_rt, 16);
                    ld_blog("OS4 skip blur better down installed at %p", (void *)bet_rt);
                }
            }
            g_blur_degrade_hook_installed = true;
        }
    }
    g_widget_enforced_radius_override = g_home_options.prismal.widget_corner > 0.0
        ? g_home_options.prismal.widget_corner : 0.0;
    {
        static bool g_widget_corner_hook_installed = false;
        if (!g_widget_corner_hook_installed && g_home_options.widget_corner_vaddr) {
            uintptr_t wc_rt = 0;
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.widget_corner_vaddr, &wc_rt) &&
                executable_range(wc_rt, 16) && *(const uint32_t *)wc_rt == 0xa9bf79fdu) {
                void *bak = NULL;
                if (api->hook((void *)wc_rt, (void *)repl_widget_enforced_radius, &bak) == 0 && bak) {
                    g_orig_widget_enforced_radius = bak;
                    ld_pin_code_pages_soft(wc_rt, 16);
                    ld_blog("OS4 widget enforced radius hook installed at %p (override=%.1f)",
                            (void *)wc_rt, g_widget_enforced_radius_override);
                }
            }
            g_widget_corner_hook_installed = true;
        }
    }
    const char *label[3]={"Dock.light","Dock.dark","ImageFilter.glass"};
    void *wrapper[3]={(void *)repl_os4_trace_light,(void *)repl_os4_trace_dark,
        (void *)repl_os4_trace_filter};
    void **original[3]={&g_os4_trace_light_original,&g_os4_trace_dark_original,
        &g_os4_trace_filter_original};
    if(!g_home_options.glass_observers_present)
        ld_blog("OS4 glass pipeline unavailable: observer addresses not published");
    for(size_t i=0;i<3 && g_home_options.glass_observers_present;i++) {
        if(!pipeline_verified[i]) {
            ld_blog("OS4 glass pipeline skipped %s: complete AOT body mismatch",label[i]);
            continue;
        }
        int rc=api->hook((void *)pipeline[i],wrapper[i],original[i]);
        if(rc==0 && *original[i] && ld_pin_code_pages_soft(pipeline[i],16)) {
            g_os4_pipeline_mask|=1u<<i;
            ld_blog("OS4 glass pipeline installed %s",label[i]);
        } else ld_blog("OS4 glass pipeline skipped %s: hook/pin rc=%d",label[i],rc);
    }
}
