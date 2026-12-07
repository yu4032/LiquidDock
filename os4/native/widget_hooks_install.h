#pragma once
/* OS4 widget scope, RemoteViews, and widget container glass hook installation (included by native_entry.c). */

/* Widget scope, RemoteViews component hiding, and widget container glass hooks
 * use AOT / rv_targets resolution and must stay decoupled from glass_targets. */
static bool g_rv_hook_installed = false;
static bool g_pad_widget_glass_installed = false;

/* Probe a Dart field offset from a small getter/setter function, supporting both
 * unscaled ldur (offset < 0x100) and movz x?, #imm16 (offset >= 0x100). */
static size_t ld_probe_dart_field_off(uintptr_t fn, size_t max_bytes,
                                      size_t min_off, size_t max_off, int skip) {
    if (!fn || !executable_range(fn, max_bytes)) return 0;
    int seen = 0;
    for (size_t off = 0; off < max_bytes; off += 4u) {
        uint32_t insn = *(const uint32_t *)(fn + off);
        size_t cand = 0;
        if ((insn & 0xffe00c00u) == 0xb8400000u) {
            int32_t imm9 = (int32_t)((insn >> 12) & 0x1ffu);
            if (!(imm9 & 0x100)) cand = (size_t)imm9;
        } else if ((insn & 0xffe00000u) == 0xd2800000u) {
            cand = (size_t)((insn >> 5) & 0xffffu);
        }
        if (cand >= min_off && cand <= max_off) {
            if (seen == skip) return cand;
            seen++;
        }
    }
    return 0;
}

static void ld_install_os4_widget_hooks(const struct native_api *api, const ld_lib_info *lib) {
    if (!api || !api->hook || !lib) return;
    if (!g_widget_init_miui_attr_installed) {
        static const uint32_t init_miui_attr_pat[20]={
            0xa9bf79fdu, 0xaa0f03fdu, 0xd10061efu, 0xf81f83b6u,
            0xf81f03a1u, 0xaa0203f0u, 0xaa0103e2u, 0xaa1003e1u,
            0xf81e83a1u, 0xf9402f60u, 0x97fdf66eu, 0xf85e83a1u,
            0x94000040u, 0xaa0003e1u, 0xf81e83a1u, 0x97fdf5dau,
            0xaa0003e2u, 0x6b16005fu, 0x54000700u, 0xf85f03a3u,
        };
        uintptr_t init_fn = ld_resolve_sym_or_aot(
            lib, g_home_options.widget_glass_targets_present,
            g_home_options.widget_glass_vaddr[0], g_home_options.widget_glass_size[0],
            0x19f399cu, init_miui_attr_pat, 20, "widget glass scope");
        if(init_fn) {
            int rc=api->hook((void *)init_fn,(void *)repl_widget_init_miui_attr,
                    &g_orig_widget_init_miui_attr);
            if(rc==0 && g_orig_widget_init_miui_attr && ld_pin_code_pages_soft(init_fn,16)) {
                g_widget_init_miui_attr_installed=true;
                ld_blog("OS4 widget glass scope hook installed at %p",(void *)init_fn);
            } else {
                ld_blog("OS4 widget glass scope hook failed rc=%d",(int)rc);
            }
        } else {
            ld_blog("OS4 widget glass scope target not found");
        }
    }
    if(!g_rv_hook_installed) {
        static const uint32_t flutter_view_pat[16]={
            0xa9bf79fdu, 0xaa0f03fdu, 0xd10581efu, 0xf81f83a1u,
            0xf81f03a2u, 0xd28004e1u, 0x942f9e01u, 0xaa0003e4u,
            0xf85f83a3u, 0xf81e83a4u, 0xb800f083u, 0xf85f03a0u,
            0xb8013080u, 0xb840b060u, 0x8b1c8000u, 0xf9402370u,
        };
        uintptr_t fv_fn = 0;
        if (g_home_options.rv_targets_present && g_home_options.rv_vaddr[0]) {
            uintptr_t sym_fv = 0;
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_vaddr[0], &sym_fv) &&
                executable_range(sym_fv, 16) && *(const uint32_t *)sym_fv == 0xa9bf79fdu) {
                fv_fn = sym_fv;
                ld_blog("OS4 RemoteViews component resolved via symbol at %p (vaddr 0x%lx)",
                        (void *)fv_fn, (unsigned long)g_home_options.rv_vaddr[0]);
            }
        }
        if (!fv_fn) fv_fn=ld_find_aot_pattern(lib,0x1059398u,flutter_view_pat,16);
        if(fv_fn) {
            int rc=api->hook((void *)fv_fn,(void *)repl_flutter_view_apply,
                    &g_orig_flutter_view_apply);
            if(rc==0 && g_orig_flutter_view_apply && ld_pin_code_pages_soft(fv_fn,16)) {
                g_rv_hook_installed=true;
                ld_blog("OS4 RemoteViews component hook installed at %p",(void *)fv_fn);
            } else {
                ld_blog("OS4 RemoteViews component hook failed rc=%d",(int)rc);
            }
        } else {
            ld_blog("OS4 RemoteViews component target not found");
        }
        static const uint32_t flutter_view_bg_pat[16]={
            0xb840b022u, 0x8b1c8042u, 0xf9402370u, 0x6b10005fu,
            0x54000160u, 0xb84eb041u, 0x8b1c8021u, 0x6b16003fu,
            0x540000a1u, 0xb84d7043u, 0x8b1c8063u, 0xaa0303e0u,
            0x14000002u, 0xaa0103e0u, 0xd65f03c0u, 0xa9bf79fdu,
        };
        uintptr_t fv_bg_fn = 0;
        if (g_home_options.rv_targets_present && g_home_options.rv_vaddr[1]) {
            uintptr_t sym_bg = 0;
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_vaddr[1], &sym_bg) &&
                executable_range(sym_bg, 16)) {
                fv_bg_fn = sym_bg;
                ld_blog("OS4 RemoteViews bg resolved via symbol at %p (vaddr 0x%lx)",
                        (void *)fv_bg_fn, (unsigned long)g_home_options.rv_vaddr[1]);
            }
        }
        if (!fv_bg_fn) fv_bg_fn=ld_find_aot_pattern(lib,0x17f5580u,flutter_view_bg_pat,16);
        if(fv_bg_fn && executable_range(fv_bg_fn, 0x60u)) {
            size_t bg_ov = ld_probe_dart_field_off(fv_bg_fn, 0x50u, 0x80u, 0x180u, 0);
            size_t bg_df = ld_probe_dart_field_off(fv_bg_fn, 0x50u, 0x80u, 0x180u, 1);
            if (bg_ov) g_rv_props_bg_override_off = bg_ov;
            if (bg_df) g_rv_props_bg_default_off = bg_df;
            int rc=api->hook((void *)fv_bg_fn,(void *)repl_flutter_view_bg,
                    &g_orig_flutter_view_bg);
            if(rc==0 && g_orig_flutter_view_bg && ld_pin_code_pages_soft(fv_bg_fn,16)) {
                ld_blog("OS4 RemoteViews bg hook installed at %p (bg=0x%zx/0x%zx)",
                        (void *)fv_bg_fn, g_rv_props_bg_override_off, g_rv_props_bg_default_off);
            }
        }
        if (g_home_options.rv_extra_targets_present) {
            /* Probe all FlutterView / TextView / ImageView field offsets dynamically from symbols. */
            uintptr_t probe_vis = 0, probe_tc = 0, probe_stc = 0, probe_ic = 0;
            size_t v = 0;
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[3], &probe_vis) &&
                (v = ld_probe_dart_field_off(probe_vis, 0x38u, 0x20u, 0x180u, 0)) != 0) {
                g_rv_props_visibility_off = v;
            }
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[5], &probe_stc)) {
                if ((v = ld_probe_dart_field_off(probe_stc, 0x58u, 0x40u, 0x400u, 0)) != 0) {
                    g_rv_text_color_off = v;
                }
                if ((v = ld_probe_dart_field_off(probe_stc, 0x58u, 0x40u, 0x400u, 1)) != 0) {
                    g_rv_text_csl_off = v;
                }
            }
            if (!g_rv_text_color_off &&
                ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[4], &probe_tc) &&
                (v = ld_probe_dart_field_off(probe_tc, 0x90u, 0x40u, 0x400u, 0)) != 0) {
                g_rv_text_color_off = v;
            }
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[6], &probe_ic) &&
                (v = ld_probe_dart_field_off(probe_ic, 0x80u, 0x40u, 0x400u, 0)) != 0) {
                g_rv_img_color_off = v;
            }
            if (g_home_options.rv_extra_target_count >= 9u) {
                uintptr_t probe_vid = 0, probe_uid = 0;
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[7], &probe_vid) &&
                    (v = ld_probe_dart_field_off(probe_vid, 0x48u, 0x40u, 0x180u, 0)) != 0) {
                    g_rv_props_view_id_off = v;
                }
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[8], &probe_uid) &&
                    (v = ld_probe_dart_field_off(probe_uid, 0x48u, 0x40u, 0x180u, 0)) != 0) {
                    g_rv_props_unique_id_off = v;
                }
            }
            if (g_home_options.rv_extra_target_count >= 12u) {
                uintptr_t probe_par = 0, probe_lp = 0, probe_el = 0;
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[9], &probe_par) &&
                    (v = ld_probe_dart_field_off(probe_par, 0x38u, 0x20u, 0x180u, 0)) != 0) {
                    g_rv_props_parent_off = v;
                }
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[10], &probe_lp) &&
                    (v = ld_probe_dart_field_off(probe_lp, 0x38u, 0x20u, 0x180u, 0)) != 0) {
                    g_rv_props_lp_off = v;
                }
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[11], &probe_el) &&
                    (v = ld_probe_dart_field_off(probe_el, 0x38u, 0x20u, 0x180u, 0)) != 0) {
                    g_rv_props_elevation_off = v;
                }
            }
            if (g_home_options.rv_extra_target_count >= 13u) {
                uintptr_t probe_awid = 0;
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[12], &probe_awid) &&
                    (v = ld_probe_dart_field_off(probe_awid, 0x48u, 0x40u, 0x180u, 0)) != 0) {
                    g_rv_props_app_widget_off = v;
                }
            }
            uintptr_t fn_txt = 0, fn_clk = 0, fn_img = 0;
            int ok_txt = 0, ok_clk = 0, ok_img = 0;
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[0], &fn_txt) &&
                executable_range(fn_txt, 16) && *(const uint32_t *)fn_txt == 0xa9bf79fdu) {
                int rc = api->hook((void *)fn_txt, (void *)repl_flutter_text_build, &g_orig_flutter_text_build);
                ok_txt = (rc == 0 && g_orig_flutter_text_build && ld_pin_code_pages_soft(fn_txt, 16));
            }
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[1], &fn_clk) &&
                executable_range(fn_clk, 16) && *(const uint32_t *)fn_clk == 0xa9bf79fdu) {
                int rc = api->hook((void *)fn_clk, (void *)repl_flutter_text_clock_build, &g_orig_flutter_text_clock_build);
                ok_clk = (rc == 0 && g_orig_flutter_text_clock_build && ld_pin_code_pages_soft(fn_clk, 16));
            }
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[2], &fn_img) &&
                executable_range(fn_img, 16) && *(const uint32_t *)fn_img == 0xa9bf79fdu) {
                int rc = api->hook((void *)fn_img, (void *)repl_flutter_image_build, &g_orig_flutter_image_build);
                ok_img = (rc == 0 && g_orig_flutter_image_build && ld_pin_code_pages_soft(fn_img, 16));
            }
            ld_blog("OS4 RemoteViews extra hooks txt=%d clk=%d img=%d "
                    "(awid=0x%zx vid=0x%zx uid=0x%zx par=0x%zx lp=0x%zx el=0x%zx vis=0x%zx tc=0x%zx csl=0x%zx ic=0x%zx)",
                    ok_txt, ok_clk, ok_img,
                    g_rv_props_app_widget_off, g_rv_props_view_id_off, g_rv_props_unique_id_off,
                    g_rv_props_parent_off, g_rv_props_lp_off, g_rv_props_elevation_off,
                    g_rv_props_visibility_off, g_rv_text_color_off,
                    g_rv_text_csl_off, g_rv_img_color_off);
        }
    }
    if(!g_pad_widget_glass_installed) {
        static const uint32_t pad_wc_pat[80]={
            0xa9bf79fdu, 0xaa0f03fdu, 0xd10081efu, 0xf81f83a1u,
            0xf81f03a2u, 0xfc1e03a0u, 0xd2800061u, 0x941eb79du,
            0xaa0003e1u, 0xf85f83a0u, 0xf81e83a1u, 0xb800f020u,
            0xf85f03a0u, 0xb8013020u, 0xfc5e03a0u, 0xa9460b40u,
            0x91004000u, 0xeb00005fu, 0x54000289u, 0xf9003340u,
            0xd1003c00u, 0xd29c2b82u, 0xf2a00062u, 0xf81ff002u,
            0xfc007000u, 0xb8017020u, 0x9419190du, 0xf85e83a2u,
            0x9141fb61u, 0xf9451021u, 0xf81f83a0u, 0x941eb876u,
            0xaa0003e1u, 0xf85f83a0u, 0xb800b001u, 0xaa1d03efu,
            0xa8c179fdu, 0xd65f03c0u, 0x3c9f0de0u, 0xf81f8de1u,
            0x941ebb76u, 0xf84085e1u, 0x3cc105e0u, 0x17ffffedu,
            0xa9bf79fdu, 0xaa0f03fdu, 0xd10161efu, 0xf9400ba0u,
            0xb8417001u, 0x8b1c8021u, 0xf81f83a1u, 0xd28000e1u,
            0x941eb770u, 0xaa0003e2u, 0xf85f83a0u, 0xf81f03a2u,
            0xb800b040u, 0xb840f001u, 0x8b1c8021u, 0xb8413023u,
            0x8b1c8063u, 0xaa0303e1u, 0x97fff736u, 0xaa0003e1u,
            0xf85f83a0u, 0xb840f002u, 0x8b1c8042u, 0xb8413043u,
            0x8b1c8063u, 0xaa0103e2u, 0xaa0303e1u, 0x97fabb11u,
            0xaa0003e3u, 0xf85f83a2u, 0xf81d83a3u, 0xb8413041u,
            0x8b1c8021u, 0xfc407021u, 0xfc1b03a1u, 0xa9460344u,
        };
        static const uint32_t phone_wc_pat[80]={
            0xa9bf79fdu, 0xaa0f03fdu, 0xd10081efu, 0xf81f83a1u,
            0xf81f03a2u, 0xfc1e03a0u, 0xd2800061u, 0x941ec468u,
            0xaa0003e1u, 0xf85f83a0u, 0xf81e83a1u, 0xb800f020u,
            0xf85f03a0u, 0xb8013020u, 0xfc5e03a0u, 0xa9460b40u,
            0x91004000u, 0xeb00005fu, 0x54000289u, 0xf9003340u,
            0xd1003c00u, 0xd29c2b82u, 0xf2a00062u, 0xf81ff002u,
            0xfc007000u, 0xb8017020u, 0x941925d8u, 0xf85e83a2u,
            0x9141fb61u, 0xf943a421u, 0xf81f83a0u, 0x941ec541u,
            0xaa0003e1u, 0xf85f83a0u, 0xb800b001u, 0xaa1d03efu,
            0xa8c179fdu, 0xd65f03c0u, 0x3c9f0de0u, 0xf81f8de1u,
            0x941ec841u, 0xf84085e1u, 0x3cc105e0u, 0x17ffffedu,
            0xa9bf79fdu, 0xaa0f03fdu, 0xd10201efu, 0xf9400ba0u,
            0xb8417001u, 0x8b1c8021u, 0xf81f83a1u, 0xd28000a1u,
            0x941ec43bu, 0xaa0003e2u, 0xf85f83a0u, 0xf81f03a2u,
            0xb800b040u, 0xb840f001u, 0x8b1c8021u, 0xb8413023u,
            0x8b1c8063u, 0xaa0303e1u, 0x94000401u, 0xaa0003e1u,
            0xf85f83a0u, 0xb840f002u, 0x8b1c8042u, 0xb8413043u,
            0x8b1c8063u, 0xaa0103e2u, 0xaa0303e1u, 0x97fac7dcu,
            0xaa0003e2u, 0xf85f83a0u, 0xf81e83a2u, 0xb840f001u,
            0x8b1c8021u, 0xb8413023u, 0x8b1c8063u, 0xaa0303e1u,
        };
        uintptr_t wc_fn = ld_resolve_sym_or_aot(
            lib, g_home_options.widget_glass_targets_present,
            g_home_options.widget_glass_vaddr[1], g_home_options.widget_glass_size[1],
            0x1492d24u, pad_wc_pat, 80, "pad widget container");
        if(wc_fn) {
            int rc=api->hook((void *)wc_fn,(void *)repl_pad_widget_container,
                    &g_orig_pad_widget_container);
            if(rc==0 && g_orig_pad_widget_container && ld_pin_code_pages_soft(wc_fn,16)) {
                g_pad_widget_glass_installed=true;
                ld_blog("OS4 Pad widget container glass hook installed at %p",(void *)wc_fn);
            } else {
                ld_blog("OS4 Pad widget container glass hook failed rc=%d",(int)rc);
            }
        } else {
            ld_blog("OS4 Pad widget container glass target not found");
        }
        uintptr_t phone_wc_fn = ld_resolve_sym_or_aot(
            lib, g_home_options.widget_glass_targets_present,
            g_home_options.widget_glass_vaddr[2], g_home_options.widget_glass_size[2],
            0x148f9f8u, phone_wc_pat, 80, "phone widget container");
        if(phone_wc_fn) {
            int rc=api->hook((void *)phone_wc_fn,(void *)repl_phone_widget_container,
                    &g_orig_phone_widget_container);
            if(rc==0 && g_orig_phone_widget_container && ld_pin_code_pages_soft(phone_wc_fn,16)) {
                ld_blog("OS4 Phone widget container glass hook installed at %p",(void *)phone_wc_fn);
            }
        } else {
            ld_blog("OS4 Phone widget container glass target not found");
        }
    }
}
