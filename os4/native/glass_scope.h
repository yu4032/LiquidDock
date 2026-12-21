#ifndef LD_OS4_GLASS_SCOPE_H
#define LD_OS4_GLASS_SCOPE_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "aot_scanner.h"
#include "dart_observer.h"
#include "dart_heap.h"
#include "native_api.h"
#include "native_glass_schema.h"

/* Scope ranges resolved dynamically in libapp.so */
static uintptr_t g_scope_dock_dark_start, g_scope_dock_dark_end;
static uintptr_t g_scope_dock_light_start, g_scope_dock_light_end;
static uintptr_t g_scope_recents_start, g_scope_recents_end;
static uintptr_t g_scope_folder_light_start, g_scope_folder_light_end;
static uintptr_t g_scope_sysa_start, g_scope_sysa_end;
static uintptr_t g_scope_sysb_start, g_scope_sysb_end;
static uintptr_t g_scope_build_folder_glass;

static __thread int g_ld_pending_glass_scope;

static void *g_orig_glass_v7_entry __attribute__((used));
static void *g_orig_glass_widget_build_filter __attribute__((used));
static void *g_orig_build_folder_glass __attribute__((used));
static void *g_orig_folder_light_gate __attribute__((used));
static void *g_orig_recents_glass_entry __attribute__((used));
static void *g_orig_hyper_glass_build __attribute__((used));
static void *g_orig_glass_factory __attribute__((used));
static void *g_orig_to_native_glass_filter __attribute__((used));
static int64_t g_glass_factory_ret_off __attribute__((used));

#define LD_GLASS_FILTER_OBJ_MAGIC UINT64_C(0xa5c0)
#define LD_GLASS_FILTER_OBJ_MASK  UINT64_C(0xfff8)

static inline void ld_glass_scope_set_pending(int scope) {
    g_ld_pending_glass_scope = scope;
}

static int g_glass_scope_installed;

#define LD_GLASS_WIDGET_SCOPE_MAGIC UINT64_C(0x3e00534300000000)
#define LD_GLASS_WIDGET_SCOPE_MASK  UINT64_C(0xffffffffffffff00)
static size_t g_glass_widget_tag_off __attribute__((used));

static inline int ld_in_range(uintptr_t addr, uintptr_t start, uintptr_t end) {
    return start != 0 && addr >= start && addr < end;
}

__attribute__((used)) static void ld_on_glass_v7_entry(struct ld_dart_context *c) {
    (void)c;
    int top = ld_glass_scope_top();
    int pending = g_ld_pending_glass_scope;
    g_ld_pending_glass_scope = 0;
    if (top >= LD_GLASS_SCOPE_DOCK && top < LD_GLASS_SCOPE_COUNT) {
        g_ld_active_glass_scope = top;
    } else if (!g_orig_to_native_glass_filter &&
               pending >= LD_GLASS_SCOPE_DOCK && pending < LD_GLASS_SCOPE_COUNT) {
        g_ld_active_glass_scope = pending;
    } else {
        g_ld_active_glass_scope = LD_GLASS_SCOPE_GLOBAL;
    }
}

static inline void ld_glass_scope_on_image_filter_entry(struct ld_dart_context *c) {
    int top = ld_glass_scope_top();
    if (top >= LD_GLASS_SCOPE_DOCK && top < LD_GLASS_SCOPE_COUNT) {
        g_ld_pending_glass_scope = top;
        return;
    }
    uintptr_t lr = (uintptr_t)c->x[30];
    int scope = LD_GLASS_SCOPE_GLOBAL;
    if (ld_in_range(lr, g_scope_dock_dark_start, g_scope_dock_dark_end) ||
        ld_in_range(lr, g_scope_dock_light_start, g_scope_dock_light_end)) {
        scope = LD_GLASS_SCOPE_DOCK;
    } else if (ld_in_range(lr, g_scope_recents_start, g_scope_recents_end)) {
        scope = LD_GLASS_SCOPE_RECENTS;
    } else if (ld_in_range(lr, g_scope_folder_light_start, g_scope_folder_light_end)) {
        scope = LD_GLASS_SCOPE_LARGE_FOLDER;
    } else if (ld_in_range(lr, g_scope_sysa_start, g_scope_sysa_end) ||
               ld_in_range(lr, g_scope_sysb_start, g_scope_sysb_end)) {
        scope = LD_GLASS_SCOPE_ICON;
    }
    if (scope != LD_GLASS_SCOPE_GLOBAL) {
        g_ld_pending_glass_scope = scope;
    }
}

__attribute__((used)) static void ld_pre_glass_widget_build_filter(struct ld_ws_ctx *c) {
    int top = ld_glass_scope_top();
    int scope = LD_GLASS_SCOPE_WIDGET;
    if (top == LD_GLASS_SCOPE_LARGE_FOLDER || top == LD_GLASS_SCOPE_ICON) {
        scope = top;
    } else if (c && g_glass_widget_tag_off) {
        uintptr_t this_state = (uintptr_t)c->x[1];
        if ((this_state & 1u) && this_state != c->x[22]) {
            uint32_t w = 0;
            if (ld_read_heap(this_state + 0xbu, &w, sizeof(w)) && (w & 1u)) {
                uintptr_t widget = (uintptr_t)w + ((uintptr_t)c->x[28] << 32);
                uint64_t tag = 0;
                if (widget != c->x[22] &&
                    ld_read_heap(widget + g_glass_widget_tag_off, &tag, sizeof(tag)) &&
                    (tag & LD_GLASS_WIDGET_SCOPE_MASK) == LD_GLASS_WIDGET_SCOPE_MAGIC) {
                    int tagged = (int)(tag & 0xffu);
                    if (tagged >= LD_GLASS_SCOPE_DOCK && tagged < LD_GLASS_SCOPE_COUNT) {
                        scope = tagged;
                    }
                }
            }
        }
    }
    ld_glass_scope_push(scope);
}

__attribute__((used)) static void ld_pre_recents_glass_entry(struct ld_ws_ctx *c) {
    (void)c;
    ld_glass_scope_push(LD_GLASS_SCOPE_RECENTS);
}

__attribute__((used)) static void ld_pre_hyper_glass_build(struct ld_ws_ctx *c) {
    (void)c;
    int top = ld_glass_scope_top();
    int scope = (top == LD_GLASS_SCOPE_LARGE_FOLDER || top == LD_GLASS_SCOPE_ICON)
                    ? top
                    : LD_GLASS_SCOPE_WIDGET;
    ld_glass_scope_push(scope);
}

__attribute__((used)) static void ld_on_build_folder_glass_epilogue(
    uintptr_t widget, uintptr_t caller_lr, uintptr_t null_obj)
{
    int top = ld_glass_scope_top();
    int scope = LD_GLASS_SCOPE_WIDGET;
    if (top == LD_GLASS_SCOPE_LARGE_FOLDER || top == LD_GLASS_SCOPE_ICON) {
        scope = top;
    } else if (ld_in_range(caller_lr, g_scope_folder_light_start, g_scope_folder_light_end)) {
        scope = LD_GLASS_SCOPE_LARGE_FOLDER;
    } else if (ld_in_range(caller_lr, g_scope_sysa_start, g_scope_sysa_end) ||
               ld_in_range(caller_lr, g_scope_sysb_start, g_scope_sysb_end)) {
        scope = LD_GLASS_SCOPE_ICON;
    }
    if ((widget & 1u) && widget != null_obj && !ld_dart_is_ro_addr(widget) &&
        g_glass_widget_tag_off) {
        uint64_t tag = LD_GLASS_WIDGET_SCOPE_MAGIC | (uint64_t)(unsigned)scope;
        memcpy((void *)(widget + g_glass_widget_tag_off), &tag, sizeof(tag));
    }
}

#if defined(__aarch64__)
__attribute__((used, naked)) static void repl_build_folder_glass_epilogue(void)
{
    __asm__ volatile(
        "mov x16, sp\n"
        "sub x17, x15, #256\n"
        "and x17, x17, #0xfffffffffffffff0\n"
        "mov sp, x17\n"
        "stp x0, x15, [sp, #0]\n"
        "stp x29, x30, [sp, #16]\n"
        "stp x16, xzr, [sp, #32]\n"
        "ldr x1, [x29, #8]\n"
        "mov x2, x22\n"
        "bl ld_on_build_folder_glass_epilogue\n"
        "ldp x0, x15, [sp, #0]\n"
        "ldp x29, x30, [sp, #16]\n"
        "ldr x16, [sp, #32]\n"
        "mov sp, x16\n"
        "mov x15, x29\n"
        "ldp x29, x30, [x15], #0x10\n"
        "ret\n"
    );
}
#else
static void repl_build_folder_glass_epilogue(void) {}
#endif

__attribute__((used)) static void ld_pre_folder_light_gate(struct ld_ws_ctx *c) {
    (void)c;
    ld_glass_scope_push(LD_GLASS_SCOPE_LARGE_FOLDER);
}

__attribute__((used)) static void ld_on_glass_factory_epilogue(
    uintptr_t filter_obj, uintptr_t caller_lr, uintptr_t null_obj)
{
    int top = ld_glass_scope_top();
    int scope = LD_GLASS_SCOPE_GLOBAL;
    if (top >= LD_GLASS_SCOPE_DOCK && top < LD_GLASS_SCOPE_COUNT) {
        scope = top;
    } else if (ld_in_range(caller_lr, g_scope_dock_dark_start, g_scope_dock_dark_end) ||
               ld_in_range(caller_lr, g_scope_dock_light_start, g_scope_dock_light_end)) {
        scope = LD_GLASS_SCOPE_DOCK;
    } else if (ld_in_range(caller_lr, g_scope_recents_start, g_scope_recents_end)) {
        scope = LD_GLASS_SCOPE_RECENTS;
    } else if (ld_in_range(caller_lr, g_scope_folder_light_start, g_scope_folder_light_end)) {
        scope = LD_GLASS_SCOPE_LARGE_FOLDER;
    } else if (ld_in_range(caller_lr, g_scope_sysa_start, g_scope_sysa_end) ||
               ld_in_range(caller_lr, g_scope_sysb_start, g_scope_sysb_end)) {
        scope = LD_GLASS_SCOPE_ICON;
    } else if (g_ld_pending_glass_scope >= LD_GLASS_SCOPE_DOCK &&
               g_ld_pending_glass_scope < LD_GLASS_SCOPE_COUNT) {
        scope = g_ld_pending_glass_scope;
        g_ld_pending_glass_scope = 0;
    }
    if (scope >= LD_GLASS_SCOPE_DOCK && scope < LD_GLASS_SCOPE_COUNT &&
        (filter_obj & 1u) && filter_obj != null_obj && !ld_dart_is_ro_addr(filter_obj)) {
        uint64_t bits = 0;
        if (ld_read_heap(filter_obj + 7u, &bits, sizeof(bits)) &&
            ((bits >> 52) & 0x7ffu) != 0x7ffu) {
            uint64_t tagged = (bits & ~UINT64_C(0xffff)) |
                              LD_GLASS_FILTER_OBJ_MAGIC |
                              (uint64_t)(unsigned)(scope & 7);
            memcpy((void *)(filter_obj + 7u), &tagged, sizeof(tagged));
        }
    }
}

#if defined(__aarch64__)
__attribute__((used, naked)) static void repl_glass_factory_epilogue(void)
{
    __asm__ volatile(
        "adrp x9, g_glass_factory_ret_off\n"
        "ldr x9, [x9, :lo12:g_glass_factory_ret_off]\n"
        "ldr x0, [x29, x9]\n"
        "mov x16, sp\n"
        "sub x17, x15, #256\n"
        "and x17, x17, #0xfffffffffffffff0\n"
        "mov sp, x17\n"
        "stp x0, x15, [sp, #0]\n"
        "stp x29, x30, [sp, #16]\n"
        "stp x16, xzr, [sp, #32]\n"
        "ldr x1, [x29, #8]\n"
        "mov x2, x22\n"
        "bl ld_on_glass_factory_epilogue\n"
        "ldp x0, x15, [sp, #0]\n"
        "ldp x29, x30, [sp, #16]\n"
        "ldr x16, [sp, #32]\n"
        "mov sp, x16\n"
        "mov x15, x29\n"
        "ldp x29, x30, [x15], #0x10\n"
        "ret\n"
    );
}
#else
static void repl_glass_factory_epilogue(void) {}
#endif

__attribute__((used)) static void ld_pre_to_native_glass_filter(struct ld_ws_ctx *c) {
    /* initFromGlassFilter (2nd BL of _GlassImageFilter.nativeFilter) receives
     * this _GlassImageFilter* in x2 and target _ImageFilter* in x1. */
    uintptr_t this_filter = c ? (uintptr_t)c->x[2] : 0;
    int scope = LD_GLASS_SCOPE_GLOBAL;
    if (c && (this_filter & 1u) && this_filter != c->x[22]) {
        uint64_t bits = 0;
        if (ld_read_heap(this_filter + 7u, &bits, sizeof(bits)) &&
            (bits & LD_GLASS_FILTER_OBJ_MASK) == LD_GLASS_FILTER_OBJ_MAGIC) {
            int tagged = (int)(bits & 7u);
            if (tagged >= LD_GLASS_SCOPE_DOCK && tagged < LD_GLASS_SCOPE_COUNT) {
                scope = tagged;
            }
        }
    }
    ld_glass_scope_push(scope);
}

__attribute__((used)) static void ld_post_glass_scope_pop(struct ld_ws_ctx *c) {
    (void)c;
    ld_glass_scope_pop();
}

LD_DART_OBSERVER(repl_glass_v7_entry, ld_on_glass_v7_entry, g_orig_glass_v7_entry)
LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_glass_widget_build_filter, ld_pre_glass_widget_build_filter, ld_post_glass_scope_pop, g_orig_glass_widget_build_filter)
LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_folder_light_gate, ld_pre_folder_light_gate, ld_post_glass_scope_pop, g_orig_folder_light_gate)
LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_recents_glass_entry, ld_pre_recents_glass_entry, ld_post_glass_scope_pop, g_orig_recents_glass_entry)
LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_hyper_glass_build, ld_pre_hyper_glass_build, ld_post_glass_scope_pop, g_orig_hyper_glass_build)
LD_WS_PRE_POST_OBSERVER_GC_SAFE(repl_to_native_glass_filter, ld_pre_to_native_glass_filter, ld_post_glass_scope_pop, g_orig_to_native_glass_filter)

static const uint32_t ld_pat_hyper_glass_build[] = {
    0xa9bf79fdu, 0xaa0f03fdu, 0xd10821efu, 0xaa0103e0u, 0xf81d03a1u, 0xb840b001u,
    0x8b1c8021u, 0x6b16003fu, 0x54002d80u, 0xfc413020u, 0xfc1a03a0u, 0xfc41b021u,
    0xfc1a83a1u, 0xfc423025u, 0xfc1b03a5u, 0xf842b026u,
};

static const uint32_t ld_pat_glass_widget_build_filter[] = {
    0xa9bf79fdu, 0xaa0f03fdu, 0xd107e1efu, 0xaa0103e2u, 0xf81f03a1u, 0xb840b040u,
    0x8b1c8000u, 0x6b16001fu, 0x540030e0u, 0xb840b003u, 0x8b1c8063u, 0xf81f83a3u,
    0xb8427060u, 0x8b1c8000u, 0xf8407004u, 0x937f7880u, 0xeb80049fu, 0x54000060u,
    0x9423d6c4u, 0xf8007004u,
};
static const uint32_t ld_pat_recents_glass_build[] = {
    0xa9bf79fdu, 0xaa0f03fdu, 0xd10521efu, 0xd2800100u, 0xaa0103e3u, 0xf81e03a1u,
    0xb840b064u, 0x8b1c8084u, 0xf81e83a4u, 0x6b16009fu, 0x54001b40u, 0xf8417086u,
    0xf81f03a6u, 0xfc40f085u, 0xfc1b83a5u, 0xb840b085u,
};
static const uint32_t ld_pat_folder_light_build[] = {
    0xa9bf79fdu, 0xaa0f03fdu, 0xd10081efu, 0xaa0103e0u, 0xf81f83a1u, 0xb840b001u,
    0x8b1c8021u, 0x6b16003fu, 0x54000520u, 0xb8417022u, 0x8b1c8042u, 0x36200102u,
    0xb8413022u, 0x8b1c8042u, 0xd2802471u, 0xb8716841u, 0x8b1c8021u, 0x97f212abu,
    0x37200060u, 0x92800001u,
};

static void ld_glass_scope_install(
    const struct native_api *api,
    const ld_lib_info *lib,
    uintptr_t v7_entry,
    uintptr_t build_folder_glass,
    uintptr_t sysa_rt,
    uintptr_t sysb_rt,
    uintptr_t dock_light_start,
    uintptr_t dock_light_end,
    uintptr_t dock_dark_start,
    uintptr_t dock_dark_end,
    uintptr_t image_filter_glass_fn,
    size_t image_filter_glass_sz
) {
    if (g_glass_scope_installed || !api || !api->hook || !lib) return;

    g_scope_sysa_start = sysa_rt;
    g_scope_sysa_end = sysa_rt ? sysa_rt + 0x400u : 0;
    g_scope_sysb_start = sysb_rt;
    g_scope_sysb_end = sysb_rt ? sysb_rt + 0x400u : 0;
    g_scope_dock_light_start = dock_light_start;
    g_scope_dock_light_end = dock_light_end;
    g_scope_dock_dark_start = dock_dark_start;
    g_scope_dock_dark_end = dock_dark_end;

    uintptr_t recents = g_orig_recents_glass_entry ? 0 : ld_resolve_sym_or_aot(
        lib, g_home_options.glass_scope_targets_present,
        g_home_options.glass_scope_vaddr[0], g_home_options.glass_scope_size[0],
        0x11de554u, ld_pat_recents_glass_build, 16, "glass_scope recents");
    if (recents) {
        uintptr_t span = (g_home_options.glass_scope_targets_present &&
                          g_home_options.glass_scope_size[0] >= 0x500u)
                             ? (uintptr_t)g_home_options.glass_scope_size[0]
                             : 0x500u;
        g_scope_recents_start = recents;
        g_scope_recents_end = recents + span;
    }
    uintptr_t folder_light = g_orig_folder_light_gate ? 0 : ld_resolve_sym_or_aot(
        lib, g_home_options.glass_scope_targets_present,
        g_home_options.glass_scope_vaddr[1], g_home_options.glass_scope_size[1],
        0x11b26c0u, ld_pat_folder_light_build, 20, "glass_scope folder_light");
    if (folder_light) {
        uintptr_t span = (g_home_options.glass_scope_targets_present &&
                          g_home_options.glass_scope_size[1] >= 0x400u)
                             ? (uintptr_t)g_home_options.glass_scope_size[1]
                             : 0x400u;
        g_scope_folder_light_start = folder_light;
        g_scope_folder_light_end = folder_light + span;
    }

    uintptr_t build_filter = g_orig_glass_widget_build_filter ? 0 : ld_resolve_sym_or_aot(
        lib, g_home_options.glass_scope_targets_present,
        g_home_options.glass_scope_vaddr[2], g_home_options.glass_scope_size[2],
        0x12e8730u, ld_pat_glass_widget_build_filter, 20, "glass_scope build_filter");
    uintptr_t hyper_glass = g_orig_hyper_glass_build ? 0 : ld_resolve_sym_or_aot(
        lib, g_home_options.glass_scope_targets_present,
        g_home_options.glass_scope_vaddr[3], g_home_options.glass_scope_size[3],
        0x12d148cu, ld_pat_hyper_glass_build, 16, "glass_scope hyper_glass");

    int ok = 0;
    if (g_orig_glass_v7_entry) {
        ok++;
    } else if (v7_entry && ld_hook_site_safe(v7_entry, "glass_v7")) {
        if (api->hook((void *)v7_entry, (void *)repl_glass_v7_entry, &g_orig_glass_v7_entry) == 0 &&
            g_orig_glass_v7_entry) {
            ld_pin_code_pages_soft(v7_entry, 16);
            ok++;
        }
    }
    if (g_orig_glass_widget_build_filter) {
        ok++;
    } else if (build_filter && ld_hook_site_safe(build_filter, "build_filter")) {
        if (api->hook((void *)build_filter, (void *)repl_glass_widget_build_filter, &g_orig_glass_widget_build_filter) == 0 &&
            g_orig_glass_widget_build_filter) {
            ld_pin_code_pages_soft(build_filter, 16);
            ok++;
        }
    }
    if (!build_folder_glass && g_home_options.glass_scope_targets_present &&
        g_home_options.glass_scope_target_count >= 6u && g_home_options.glass_scope_vaddr[5]) {
        uintptr_t bfg_rt = 0;
        if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.glass_scope_vaddr[5], &bfg_rt) &&
            executable_range(bfg_rt, 16u)) {
            build_folder_glass = bfg_rt;
        }
    }
    if (g_orig_build_folder_glass) {
        ok++;
    } else if (build_folder_glass) {
        size_t bfg_sz = (g_home_options.glass_scope_targets_present &&
                         g_home_options.glass_scope_target_count >= 6u &&
                         g_home_options.glass_scope_size[5] >= 0x40u)
                            ? g_home_options.glass_scope_size[5]
                            : 0x320u;
        size_t bfg_lim = ld_executable_extent(build_folder_glass, bfg_sz);
        uintptr_t ep_site = 0;
        size_t tag_off = 0;
        const uint32_t *bw = (const uint32_t *)build_folder_glass;
        size_t nwords = bfg_lim / 4u;
        for (size_t i = 0; i + 4u <= nwords; i++) {
            if ((bw[i] & 0xffe00fffu) == 0xf800001fu &&
                bw[i + 1u] == 0xaa1d03efu &&
                bw[i + 2u] == 0xa8c179fdu &&
                bw[i + 3u] == 0xd65f03c0u) {
                uint32_t imm9 = (bw[i] >> 12) & 0x1ffu;
                if (imm9 >= 0x40u && imm9 < 0x100u) {
                    ep_site = build_folder_glass + i * 4u;
                    tag_off = (size_t)imm9;
                    break;
                }
            }
        }
        if (ep_site && tag_off && ld_hook_site_safe(ep_site, "build_folder_glass_ep")) {
            g_glass_widget_tag_off = tag_off;
            if (api->hook((void *)ep_site, (void *)repl_build_folder_glass_epilogue,
                          &g_orig_build_folder_glass) == 0 &&
                g_orig_build_folder_glass) {
                ld_pin_code_pages_soft(ep_site, 16);
                ok++;
                ld_blog("OS4 buildFolderGlass epilogue hook installed at %p (tag_off=0x%zx)",
                        (void *)ep_site, tag_off);
            }
        }
    }
    if (g_orig_folder_light_gate) {
        ok++;
    } else if (folder_light && ld_hook_site_safe(folder_light, "folder_light")) {
        uintptr_t gate = folder_light;
        if (api->hook((void *)gate, (void *)repl_folder_light_gate, &g_orig_folder_light_gate) == 0 &&
            g_orig_folder_light_gate) {
            ld_pin_code_pages_soft(gate, 16);
            ok++;
        }
    }
    if (recents && !g_orig_recents_glass_entry && ld_hook_site_safe(recents, "recents_glass")) {
        if (api->hook((void *)recents, (void *)repl_recents_glass_entry, &g_orig_recents_glass_entry) == 0 &&
            g_orig_recents_glass_entry) {
            ld_pin_code_pages_soft(recents, 16);
        }
    }
    if (hyper_glass && !g_orig_hyper_glass_build && ld_hook_site_safe(hyper_glass, "hyper_glass")) {
        if (api->hook((void *)hyper_glass, (void *)repl_hyper_glass_build, &g_orig_hyper_glass_build) == 0 &&
            g_orig_hyper_glass_build) {
            ld_pin_code_pages_soft(hyper_glass, 16);
        }
    }
    if (!g_orig_glass_factory && image_filter_glass_fn && image_filter_glass_sz >= 0x40u) {
        size_t ifc_lim = ld_executable_extent(image_filter_glass_fn, image_filter_glass_sz);
        const uint32_t *iw = (const uint32_t *)image_filter_glass_fn;
        size_t inw = ifc_lim / 4u;
        uintptr_t factory = 0;
        for (size_t i = 0; i + 4u <= inw; i++) {
            if ((iw[i] & 0xfc000000u) == 0x94000000u &&
                iw[i + 1u] == 0xaa1d03efu &&
                iw[i + 2u] == 0xa8c179fdu &&
                iw[i + 3u] == 0xd65f03c0u) {
                int32_t imm26 = (int32_t)(iw[i] & 0x03ffffffu);
                if (imm26 & 0x02000000) imm26 |= (int32_t)0xfc000000;
                uintptr_t bl_pc = image_filter_glass_fn + i * 4u;
                factory = (uintptr_t)((intptr_t)bl_pc + ((intptr_t)imm26 << 2));
                break;
            }
        }
        if (factory && executable_range(factory, 0x100u)) {
            size_t f_lim = ld_executable_extent(factory, 0x1000u);
            const uint32_t *fw = (const uint32_t *)factory;
            size_t fnw = f_lim / 4u;
            uintptr_t ep_site = 0;
            int64_t ret_off = 0;
            for (size_t i = 0; i + 4u <= fnw; i++) {
                if ((fw[i] & 0xffe00fffu) == 0xf84003a0u &&
                    fw[i + 1u] == 0xaa1d03efu &&
                    fw[i + 2u] == 0xa8c179fdu &&
                    fw[i + 3u] == 0xd65f03c0u) {
                    int32_t imm9 = (int32_t)((fw[i] >> 12) & 0x1ffu);
                    if (imm9 & 0x100) imm9 -= 0x200;
                    if (imm9 < 0 && imm9 >= -256) {
                        ep_site = factory + i * 4u;
                        ret_off = (int64_t)imm9;
                        break;
                    }
                }
            }
            if (ep_site && ld_hook_site_safe(ep_site, "glass_factory_ep")) {
                g_glass_factory_ret_off = ret_off;
                if (api->hook((void *)ep_site, (void *)repl_glass_factory_epilogue,
                              &g_orig_glass_factory) == 0 &&
                    g_orig_glass_factory) {
                    ld_pin_code_pages_soft(ep_site, 16);
                    ld_blog("OS4 glass factory epilogue hook installed at %p (ret_off=%lld)",
                            (void *)ep_site, (long long)ret_off);
                }
            } else {
                ld_blog("OS4 glass factory epilogue not found in %p", (void *)factory);
            }
        } else {
            ld_blog("OS4 glass factory target decode failed from ImageFilterCompat.glass=%p",
                    (void *)image_filter_glass_fn);
        }
    }
    if (!g_orig_to_native_glass_filter && g_home_options.glass_scope_targets_present &&
        g_home_options.glass_scope_target_count >= 7u && g_home_options.glass_scope_vaddr[6]) {
        uintptr_t nf_rt = 0;
        size_t nf_sz = g_home_options.glass_scope_size[6];
        if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.glass_scope_vaddr[6], &nf_rt) &&
            nf_sz >= 16u && executable_range(nf_rt, nf_sz)) {
            size_t nf_lim = ld_executable_extent(nf_rt, nf_sz);
            const uint32_t *nw = (const uint32_t *)nf_rt;
            size_t nnw = nf_lim / 4u;
            int bl_count = 0;
            uintptr_t init_rt = 0;
            for (size_t i = 0; i < nnw; i++) {
                if ((nw[i] & 0xfc000000u) == 0x94000000u) {
                    bl_count++;
                    if (bl_count == 2) {
                        int32_t imm26 = (int32_t)(nw[i] & 0x03ffffffu);
                        if (imm26 & 0x02000000) imm26 |= (int32_t)0xfc000000;
                        uintptr_t bl_pc = nf_rt + i * 4u;
                        init_rt = (uintptr_t)((intptr_t)bl_pc + ((intptr_t)imm26 << 2));
                        break;
                    }
                }
            }
            if (init_rt && executable_range(init_rt, 16u) &&
                ld_hook_site_safe(init_rt, "glass_filter_init")) {
                if (api->hook((void *)init_rt, (void *)repl_to_native_glass_filter,
                              &g_orig_to_native_glass_filter) == 0 &&
                    g_orig_to_native_glass_filter) {
                    ld_pin_code_pages_soft(init_rt, 16);
                    ld_blog("OS4 glassFilterInit hook installed at %p (from nativeFilter=%p)",
                            (void *)init_rt, (void *)nf_rt);
                }
            } else {
                ld_blog("OS4 glassFilterInit target decode/check failed from nativeFilter=%p (bl=%d init=%p)",
                        (void *)nf_rt, bl_count, (void *)init_rt);
            }
        }
    }

    g_glass_scope_installed = (ok >= 4);
    ld_blog("OS4 glass scope hooks installed=%d/4 (v7=%d bf=%d bfg=%d fl=%d fac=%d tn=%d)",
            ok, g_orig_glass_v7_entry != NULL, g_orig_glass_widget_build_filter != NULL,
            g_orig_build_folder_glass != NULL, g_orig_folder_light_gate != NULL,
            g_orig_glass_factory != NULL, g_orig_to_native_glass_filter != NULL);
}

#endif
