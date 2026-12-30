#ifndef LIQUIDDOCK_WIDGET_DARK_MODE_H
#define LIQUIDDOCK_WIDGET_DARK_MODE_H

#include <dlfcn.h>
#include <link.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "bootlog.h"
#include "dart_observer.h"
#include "executable_range.h"
#include "grid_conf_types.h"
#include "hook_page_pin.h"
#include "native_api.h"

/* Widget-only forced dark mode for HyperOS 4:
 *   1. MAML widgets (librust_maml_sdk.so): hooks Configuration_get_ui_mode in
 *      libhyper_os_app_public.so and forces UI_MODE_NIGHT_YES (0x20) ONLY when
 *      the caller return address falls inside librust_maml_sdk.so.
 *   2. Android AppWidgets / RemoteViews (libapp.so): hooks
 *      resolveAppWidgetHostApplyBrightness to return Brightness.dark (object
 *      pool slot decoded dynamically from _RemoteComposeViewState._applyHostTheme).
 *   3. RemoteCompose widgets (libapp.so): hooks _RemoteComposeViewState._applyHostTheme
 *      after its brightness branch to force theme id -2 (dark). */

static volatile int g_wdm_enabled __attribute__((used));
static volatile size_t g_wdm_brightness_dark_pp_off __attribute__((used));
static void *g_orig_wdm_resolve_brightness __attribute__((used));
static void *g_orig_wdm_rc_theme __attribute__((used));
static void *g_orig_wdm_mat_pad __attribute__((used));
static void *g_orig_wdm_mat_phone __attribute__((used));
static void *g_orig_wdm_mat_carousel __attribute__((used));
static void *g_orig_wdm_res_gen_pkg __attribute__((used));
static void *g_orig_wdm_res_with_cfg __attribute__((used));
static int (*g_orig_wdm_cfg_get_ui_mode)(void *cfg);
static void (*g_wdm_cfg_set_ui_mode)(void *cfg, int ui_mode);
static volatile uintptr_t g_wdm_maml_start;
static volatile uintptr_t g_wdm_maml_end;
static volatile uintptr_t g_wdm_res_start;
static volatile uintptr_t g_wdm_res_end;
static int g_wdm_hooks_count;
static unsigned g_wdm_component_mask;
static int g_wdm_mat_expected;

struct ld_wdm_phdr_ctx {
    uintptr_t maml_start;
    uintptr_t maml_end;
    uintptr_t res_start;
    uintptr_t res_end;
};

static int ld_wdm_find_ranges_cb(struct dl_phdr_info *info, size_t size, void *data)
{
    (void)size;
    if (!info || !info->dlpi_name) return 0;
    int is_maml = strstr(info->dlpi_name, "librust_maml_sdk.so") != NULL;
    int is_res = !is_maml && strstr(info->dlpi_name, "libresources_frb.so") != NULL;
    if (!is_maml && !is_res) return 0;
    struct ld_wdm_phdr_ctx *ctx = (struct ld_wdm_phdr_ctx *)data;
    uintptr_t lo = UINTPTR_MAX, hi = 0;
    for (int i = 0; i < info->dlpi_phnum; i++) {
        if (info->dlpi_phdr[i].p_type != PT_LOAD) continue;
        if (!(info->dlpi_phdr[i].p_flags & PF_X)) continue;
        uintptr_t s = info->dlpi_addr + info->dlpi_phdr[i].p_vaddr;
        uintptr_t e = s + info->dlpi_phdr[i].p_memsz;
        if (s < lo) lo = s;
        if (e > hi) hi = e;
    }
    if (lo < hi) {
        if (is_maml) { ctx->maml_start = lo; ctx->maml_end = hi; }
        else { ctx->res_start = lo; ctx->res_end = hi; }
    }
    return (ctx->maml_start && ctx->res_start) ? 1 : 0;
}

static void ld_wdm_refresh_maml_range(void)
{
    struct ld_wdm_phdr_ctx ctx = {0, 0, 0, 0};
    dl_iterate_phdr(ld_wdm_find_ranges_cb, &ctx);
    if (ctx.maml_start && ctx.maml_end > ctx.maml_start) {
        __atomic_store_n(&g_wdm_maml_start, ctx.maml_start, __ATOMIC_RELEASE);
        __atomic_store_n(&g_wdm_maml_end, ctx.maml_end, __ATOMIC_RELEASE);
    }
    if (ctx.res_start && ctx.res_end > ctx.res_start) {
        __atomic_store_n(&g_wdm_res_start, ctx.res_start, __ATOMIC_RELEASE);
        __atomic_store_n(&g_wdm_res_end, ctx.res_end, __ATOMIC_RELEASE);
    }
}

static inline int ld_wdm_popup_dark_active(void)
{
    return __atomic_load_n(&g_os4_shortcut_popup_dark_mode, __ATOMIC_ACQUIRE) &&
           __atomic_load_n(&g_ld_shortcut_menu_open, __ATOMIC_ACQUIRE);
}

static int repl_wdm_configuration_get_ui_mode(void *cfg)
{
    int ret = g_orig_wdm_cfg_get_ui_mode ? g_orig_wdm_cfg_get_ui_mode(cfg) : 0;
    int wdm_on = __atomic_load_n(&g_wdm_enabled, __ATOMIC_ACQUIRE);
    int popup_on = ld_wdm_popup_dark_active();
    if (wdm_on || popup_on) {
        uintptr_t ra = (uintptr_t)__builtin_return_address(0);
        uintptr_t ms = __atomic_load_n(&g_wdm_maml_start, __ATOMIC_ACQUIRE);
        uintptr_t me = __atomic_load_n(&g_wdm_maml_end, __ATOMIC_ACQUIRE);
        uintptr_t rs = __atomic_load_n(&g_wdm_res_start, __ATOMIC_ACQUIRE);
        uintptr_t re = __atomic_load_n(&g_wdm_res_end, __ATOMIC_ACQUIRE);
        if (!ms || !rs) {
            ld_wdm_refresh_maml_range();
            ms = __atomic_load_n(&g_wdm_maml_start, __ATOMIC_ACQUIRE);
            me = __atomic_load_n(&g_wdm_maml_end, __ATOMIC_ACQUIRE);
            rs = __atomic_load_n(&g_wdm_res_start, __ATOMIC_ACQUIRE);
            re = __atomic_load_n(&g_wdm_res_end, __ATOMIC_ACQUIRE);
        }
        if ((wdm_on && ms && ra >= ms && ra < me) || (rs && ra >= rs && ra < re)) {
            return (ret & ~0x30) | 0x20; /* UI_MODE_NIGHT_YES */
        }
    }
    return ret;
}

__attribute__((used)) static void ld_wdm_maybe_force_cfg_dark(void *cfg, uintptr_t ra)
{
    if (!cfg || !g_orig_wdm_cfg_get_ui_mode || !g_wdm_cfg_set_ui_mode) return;
    int popup_on = ld_wdm_popup_dark_active();
    int wdm_on = __atomic_load_n(&g_wdm_enabled, __ATOMIC_ACQUIRE);
    if (!wdm_on && !popup_on) return;
    if (popup_on) {
        int cur = g_orig_wdm_cfg_get_ui_mode(cfg);
        if ((cur & 0x30) != 0x20) {
            g_wdm_cfg_set_ui_mode(cfg, (cur & ~0x30) | 0x20);
        }
        return;
    }
    uintptr_t rs = __atomic_load_n(&g_wdm_res_start, __ATOMIC_ACQUIRE);
    uintptr_t re = __atomic_load_n(&g_wdm_res_end, __ATOMIC_ACQUIRE);
    if (!rs) {
        ld_wdm_refresh_maml_range();
        rs = __atomic_load_n(&g_wdm_res_start, __ATOMIC_ACQUIRE);
        re = __atomic_load_n(&g_wdm_res_end, __ATOMIC_ACQUIRE);
    }
    if (rs && ra >= rs && ra < re) {
        int cur = g_orig_wdm_cfg_get_ui_mode(cfg);
        if ((cur & 0x30) != 0x20) {
            g_wdm_cfg_set_ui_mode(cfg, (cur & ~0x30) | 0x20);
        }
    }
}

/* Resources_generate_from_pkg_name(pkg_name, flags, cfg, dm) -> sret in x8; cfg in x2 */
__attribute__((naked)) static void repl_wdm_res_gen_pkg(void)
{
    __asm__ volatile(
        "stp x0, x1, [sp, #-0x60]!\n"
        "stp x2, x3, [sp, #0x10]\n"
        "stp x4, x5, [sp, #0x20]\n"
        "stp x6, x7, [sp, #0x30]\n"
        "stp x8, x30, [sp, #0x40]\n"
        "mov x0, x2\n"
        "mov x1, x30\n"
        "bl ld_wdm_maybe_force_cfg_dark\n"
        "ldp x8, x30, [sp, #0x40]\n"
        "ldp x6, x7, [sp, #0x30]\n"
        "ldp x4, x5, [sp, #0x20]\n"
        "ldp x2, x3, [sp, #0x10]\n"
        "ldp x0, x1, [sp], #0x60\n"
        "adrp x16, g_orig_wdm_res_gen_pkg\n"
        "add  x16, x16, :lo12:g_orig_wdm_res_gen_pkg\n"
        "ldr  x16, [x16]\n"
        "br   x16\n"
    );
}

/* Resources_with_configuration(res, cfg, dm) -> sret in x8; cfg in x1 */
__attribute__((naked)) static void repl_wdm_res_with_cfg(void)
{
    __asm__ volatile(
        "stp x0, x1, [sp, #-0x60]!\n"
        "stp x2, x3, [sp, #0x10]\n"
        "stp x4, x5, [sp, #0x20]\n"
        "stp x6, x7, [sp, #0x30]\n"
        "stp x8, x30, [sp, #0x40]\n"
        "mov x0, x1\n"
        "mov x1, x30\n"
        "bl ld_wdm_maybe_force_cfg_dark\n"
        "ldp x8, x30, [sp, #0x40]\n"
        "ldp x6, x7, [sp, #0x30]\n"
        "ldp x4, x5, [sp, #0x20]\n"
        "ldp x2, x3, [sp, #0x10]\n"
        "ldp x0, x1, [sp], #0x60\n"
        "adrp x16, g_orig_wdm_res_with_cfg\n"
        "add  x16, x16, :lo12:g_orig_wdm_res_with_cfg\n"
        "ldr  x16, [x16]\n"
        "br   x16\n"
    );
}

__attribute__((naked)) static void repl_wdm_resolve_brightness(void)
{
    __asm__ volatile(
        "adrp x16, g_wdm_enabled\n"
        "add  x16, x16, :lo12:g_wdm_enabled\n"
        "ldar w17, [x16]\n"
        "cbz  w17, 1f\n"
        "adrp x16, g_wdm_brightness_dark_pp_off\n"
        "add  x16, x16, :lo12:g_wdm_brightness_dark_pp_off\n"
        "ldr  x17, [x16]\n"
        "cbz  x17, 1f\n"
        "ldr  x0, [x27, x17]\n"
        "ret\n"
        "1:\n"
        "adrp x16, g_orig_wdm_resolve_brightness\n"
        "add  x16, x16, :lo12:g_orig_wdm_resolve_brightness\n"
        "ldr  x16, [x16]\n"
        "br   x16\n"
    );
}

__attribute__((used)) static void ld_wdm_observe_rc_theme(struct ld_dart_context *c)
{
    c->reserved = (uintptr_t)g_orig_wdm_rc_theme;
    if (__atomic_load_n(&g_wdm_enabled, __ATOMIC_ACQUIRE)) {
        c->x[3] = (uintptr_t)(int64_t)-2;
    }
}

LD_DART_ROUTED_OBSERVER(repl_wdm_rc_theme, ld_wdm_observe_rc_theme)

static uint8_t g_wdm_mat_pad_rn __attribute__((used));
static uint8_t g_wdm_mat_phone_rn __attribute__((used));
static uint8_t g_wdm_mat_carousel_rn __attribute__((used));

static inline void ld_wdm_force_reg_dark(struct ld_dart_context *c, uint8_t rn)
{
    size_t pp_off = __atomic_load_n(&g_wdm_brightness_dark_pp_off, __ATOMIC_ACQUIRE);
    if (__atomic_load_n(&g_wdm_enabled, __ATOMIC_ACQUIRE) && pp_off && c->x[27] && rn < 29u) {
        uint64_t dark = 0;
        if (ld_read_heap((uintptr_t)c->x[27] + pp_off, &dark, sizeof dark) && dark) {
            c->x[rn] = dark;
        }
    }
}

__attribute__((used)) static void ld_wdm_observe_mat_pad(struct ld_dart_context *c)
{
    c->reserved = (uintptr_t)g_orig_wdm_mat_pad;
    ld_wdm_force_reg_dark(c, g_wdm_mat_pad_rn);
}
__attribute__((used)) static void ld_wdm_observe_mat_phone(struct ld_dart_context *c)
{
    c->reserved = (uintptr_t)g_orig_wdm_mat_phone;
    ld_wdm_force_reg_dark(c, g_wdm_mat_phone_rn);
}
__attribute__((used)) static void ld_wdm_observe_mat_carousel(struct ld_dart_context *c)
{
    c->reserved = (uintptr_t)g_orig_wdm_mat_carousel;
    ld_wdm_force_reg_dark(c, g_wdm_mat_carousel_rn);
}

LD_DART_ROUTED_OBSERVER(repl_wdm_mat_pad, ld_wdm_observe_mat_pad)
LD_DART_ROUTED_OBSERVER(repl_wdm_mat_phone, ld_wdm_observe_mat_phone)
LD_DART_ROUTED_OBSERVER(repl_wdm_mat_carousel, ld_wdm_observe_mat_carousel)

/* Register-agnostic scan for the Brightness.dark PP load (matching pp_off)
 * followed by `cmp wRn, wRm` (or `cmp wRm, wRn`) and a conditional branch/select.
 * Returns the address of the PP load instruction (before xRm is loaded) and
 * records `out_rn` (the register holding the runtime Brightness value). */
static uintptr_t ld_wdm_find_dark_cmp_site(uintptr_t fn, size_t max_bytes,
                                           size_t pp_off, uint8_t *out_rn)
{
    if (!fn || !pp_off || max_bytes < 16u || !out_rn) return 0;
    size_t n = max_bytes / 4u;
    const uint32_t *code = (const uint32_t *)fn;
    for (size_t i = 0; i + 4u < n; i++) {
        if (!executable_range((uintptr_t)(code + i), 16u)) break;
        uint32_t cmp = code[i];
        /* subs wzr, wRn, wRm (unshifted): 0x6b00001f */
        if ((cmp & 0xffe0fc1fu) != 0x6b00001fu) continue;
        uint32_t rn = (cmp >> 5) & 31u;
        uint32_t rm = (cmp >> 16) & 31u;
        if (rn >= 29u || rm >= 29u) continue;
        /* Verify followed within 4 insns by b.eq/b.ne or csel (real brightness branch). */
        int has_br = 0;
        for (size_t k = 1u; k <= 4u && i + k < n; k++) {
            uint32_t wk = code[i + k];
            if ((wk & 0xff00001eu) == 0x54000000u || /* b.eq / b.ne */
                (wk & 0xffe00c00u) == 0x9a800000u) { /* csel */
                has_br = 1;
                break;
            }
        }
        if (!has_br) continue;
        /* Check if w1 = code[i-1] loads Brightness.dark into reg `rt` (either rm or rn). */
        if (i >= 1u) {
            uint32_t w1 = code[i - 1u];
            uint32_t rt = w1 & 31u;
            if (rt == rm || rt == rn) {
                uint8_t other = (uint8_t)((rt == rm) ? rn : rm);
                /* Direct: ldr xRt, [x27, #imm12*8] */
                if ((w1 & 0xffc003e0u) == 0xf9400360u) {
                    size_t off = (size_t)((w1 >> 10) & 0xfffu) * 8u;
                    if (off == pp_off) {
                        *out_rn = other;
                        return (uintptr_t)(code + i - 1u);
                    }
                }
                /* Split: add xRt, x27, #hi, lsl #12 ; ldr xRt, [xRt, #lo*8] */
                if ((w1 & 0xffc00000u) == 0xf9400000u && ((w1 >> 5) & 31u) == rt && i >= 2u) {
                    uint32_t w0 = code[i - 2u];
                    if ((w0 & 0xffc003e0u) == 0x91400360u && (w0 & 31u) == rt) {
                        size_t off = (((size_t)((w0 >> 10) & 0xfffu)) << 12)
                                   + (size_t)((w1 >> 10) & 0xfffu) * 8u;
                        if (off == pp_off) {
                            *out_rn = other;
                            return (uintptr_t)(code + i - 2u);
                        }
                    }
                }
            }
        }
    }
    return 0;
}

/* Decode Brightness.dark PP offset and post-branch hook site from
 * _RemoteComposeViewState._applyHostTheme:
 *   [add x16, x27, #hi, lsl #12]
 *   ldr x16, [x16|x27, #lo]
 *   cmp w0, w16
 *   b.ne +12
 *   mov x3, #-2        ; 0x92800023
 *   b +8               ; 0x14000002
 *   mov x3, #-3        ; 0x92800043
 *   <rc_hook_addr>
 */
static int ld_wdm_decode_rc_theme(uintptr_t fn, size_t sz,
                                  size_t *out_pp_off, uintptr_t *out_rc_hook)
{
    if (!fn || sz < 32u) return 0;
    size_t n = sz / 4u;
    if (n > 256u) n = 256u;
    const uint32_t *code = (const uint32_t *)fn;
    for (size_t i = 0; i + 4u < n; i++) {
        int is_m2 = (code[i] == 0xb27ffbe3u || code[i] == 0x92800023u);
        int is_b2 = (code[i + 1] == 0x14000002u);
        int is_m3 = (code[i + 2] == 0xb27efbe3u || code[i + 2] == 0x92800043u);
        if (!is_m2 || !is_b2 || !is_m3) {
            continue;
        }
        *out_rc_hook = (uintptr_t)(code + i + 3u);
        size_t lo_idx = (i >= 6u) ? (i - 6u) : 0u;
        for (size_t j = i; j-- > lo_idx;) {
            uint32_t w = code[j];
            /* ldr x16, [x27, #imm12*8] */
            if ((w & 0xffc003ffu) == 0xf9400370u) {
                *out_pp_off = (size_t)((w >> 10) & 0xfffu) * 8u;
                return 1;
            }
            /* ldr x16, [x16, #imm12*8] preceded by add x16, x27, #hi, lsl #12 */
            if ((w & 0xffc003ffu) == 0xf9400210u && j > 0u) {
                uint32_t prev = code[j - 1u];
                if ((prev & 0xffc003ffu) == 0x91400370u) {
                    size_t hi = (size_t)((prev >> 10) & 0xfffu) << 12;
                    size_t lo = (size_t)((w >> 10) & 0xfffu) * 8u;
                    *out_pp_off = hi + lo;
                    return 1;
                }
            }
        }
        return 1;
    }
    return 0;
}

static void ld_wdm_set_enabled(int enabled)
{
    __atomic_store_n(&g_wdm_enabled, enabled ? 1 : 0, __ATOMIC_RELEASE);
}

struct ld_wdm_dynsym_ctx {
    const char *soname;
    const char *sym_name;
    void *result;
};

static int ld_wdm_find_dynsym_cb(struct dl_phdr_info *info, size_t size, void *data)
{
    (void)size;
    struct ld_wdm_dynsym_ctx *ctx = (struct ld_wdm_dynsym_ctx *)data;
    if (!info || !info->dlpi_name || !strstr(info->dlpi_name, ctx->soname)) return 0;
    const ElfW(Dyn) *dyn = NULL;
    for (int i = 0; i < info->dlpi_phnum; i++) {
        if (info->dlpi_phdr[i].p_type == PT_DYNAMIC) {
            dyn = (const ElfW(Dyn) *)(info->dlpi_addr + info->dlpi_phdr[i].p_vaddr);
            break;
        }
    }
    if (!dyn) return 0;
    const ElfW(Sym) *symtab = NULL;
    const char *strtab = NULL;
    size_t strsz = 0;
    const uint32_t *hash = NULL;
    const uint32_t *gnu_hash = NULL;
    uintptr_t base = (uintptr_t)info->dlpi_addr;
    for (const ElfW(Dyn) *d = dyn; d->d_tag != DT_NULL; d++) {
        uintptr_t p = (uintptr_t)d->d_un.d_ptr;
        uintptr_t adj = (p && p < base) ? (base + p) : p;
        if (d->d_tag == DT_SYMTAB) symtab = (const ElfW(Sym) *)adj;
        else if (d->d_tag == DT_STRTAB) strtab = (const char *)adj;
        else if (d->d_tag == DT_STRSZ) strsz = (size_t)d->d_un.d_val;
        else if (d->d_tag == DT_HASH) hash = (const uint32_t *)adj;
        else if (d->d_tag == DT_GNU_HASH) gnu_hash = (const uint32_t *)adj;
    }
    if (!symtab || !strtab) return 0;
    size_t nsyms = 0;
    if (hash) {
        nsyms = hash[1];
    } else if (gnu_hash) {
        uint32_t nbuckets = gnu_hash[0];
        uint32_t symbias = gnu_hash[1];
        uint32_t bloom_size = gnu_hash[2];
        const uint32_t *buckets = (const uint32_t *)((const uint64_t *)(gnu_hash + 4) + bloom_size);
        const uint32_t *chains = buckets + nbuckets;
        uint32_t max_idx = symbias;
        for (uint32_t b = 0; b < nbuckets; b++) {
            if (buckets[b] > max_idx) max_idx = buckets[b];
        }
        if (max_idx >= symbias) {
            while ((chains[max_idx - symbias] & 1u) == 0u) max_idx++;
            nsyms = max_idx + 1u;
        }
    }
    if (!nsyms || nsyms > 200000u) return 0;
    for (size_t i = 0; i < nsyms; i++) {
        if (symtab[i].st_shndx == SHN_UNDEF || !symtab[i].st_value) continue;
        if (strsz && symtab[i].st_name >= strsz) continue;
        if (strcmp(strtab + symtab[i].st_name, ctx->sym_name) == 0) {
            ctx->result = (void *)(info->dlpi_addr + symtab[i].st_value);
            return 1;
        }
    }
    return 0;
}

static void *ld_wdm_find_dynsym(const char *soname, const char *sym_name)
{
    struct ld_wdm_dynsym_ctx ctx = {soname, sym_name, NULL};
    dl_iterate_phdr(ld_wdm_find_dynsym_cb, &ctx);
    return ctx.result;
}

static void ld_wdm_install(const struct native_api *api, const ld_lib_info *lib,
                           const struct ld_grid_conf *opt)
{
    if (!api || !api->hook || !opt) return;
    ld_wdm_set_enabled(opt->widget_force_dark_mode);
    int need_popup_res = (opt->shortcut_popup_dark_mode || opt->shortcut_popup_glass ||
                          opt->shortcut_blur_target_count >= 4) ? 1 : 0;
    if (!opt->widget_force_dark_mode && !need_popup_res) return;

    /* 1. MAML SDK + AppWidget Resources Configuration_get/set_ui_mode hooks (idempotent via g_orig_wdm_*). */
    ld_wdm_refresh_maml_range();
    int maml_ok = (g_orig_wdm_cfg_get_ui_mode != NULL) ? 1 : 0;
    int res_gen_ok = (g_orig_wdm_res_gen_pkg != NULL) ? 1 : 0;
    int res_cfg_ok = (g_orig_wdm_res_with_cfg != NULL) ? 1 : 0;
    if (!g_wdm_cfg_set_ui_mode) {
        void *set_fn = ld_wdm_find_dynsym("libhyper_os_app_public.so", "Configuration_set_ui_mode");
        if (!set_fn) set_fn = dlsym(RTLD_DEFAULT, "Configuration_set_ui_mode");
        if (set_fn) g_wdm_cfg_set_ui_mode = (void (*)(void *, int))set_fn;
    }
    if (!maml_ok) {
        void *cfg_fn = ld_wdm_find_dynsym("libhyper_os_app_public.so", "Configuration_get_ui_mode");
        if (!cfg_fn) cfg_fn = dlsym(RTLD_DEFAULT, "Configuration_get_ui_mode");
        if (cfg_fn &&
            api->hook(cfg_fn, (void *)repl_wdm_configuration_get_ui_mode,
                      (void **)&g_orig_wdm_cfg_get_ui_mode) == 0 &&
            g_orig_wdm_cfg_get_ui_mode) {
            maml_ok = 1;
        }
    }
    if (maml_ok && g_wdm_cfg_set_ui_mode) {
        if (!res_gen_ok) {
            void *gen_fn = ld_wdm_find_dynsym("libhyper_os_resources_public.so", "Resources_generate_from_pkg_name");
            if (gen_fn && api->hook(gen_fn, (void *)repl_wdm_res_gen_pkg,
                                    &g_orig_wdm_res_gen_pkg) == 0 && g_orig_wdm_res_gen_pkg) {
                res_gen_ok = 1;
            }
        }
        if (!res_cfg_ok) {
            void *wcfg_fn = ld_wdm_find_dynsym("libhyper_os_resources_public.so", "Resources_with_configuration");
            if (wcfg_fn && api->hook(wcfg_fn, (void *)repl_wdm_res_with_cfg,
                                     &g_orig_wdm_res_with_cfg) == 0 && g_orig_wdm_res_with_cfg) {
                res_cfg_ok = 1;
            }
        }
    }
    if (!opt->widget_force_dark_mode) return;

    /* 2, 3, 4. Dart AppWidget, RemoteCompose, and Widget Glass Material hooks (idempotent). */
    int rv_ok = (g_orig_wdm_resolve_brightness != NULL) ? 1 : 0;
    int rc_ok = (g_orig_wdm_rc_theme != NULL) ? 1 : 0;
    int mat_ok = (g_orig_wdm_mat_pad != NULL ? 1 : 0) +
                 (g_orig_wdm_mat_phone != NULL ? 1 : 0) +
                 (g_orig_wdm_mat_carousel != NULL ? 1 : 0);
    int mat_expected = 0;
    size_t pp_off = __atomic_load_n(&g_wdm_brightness_dark_pp_off, __ATOMIC_ACQUIRE);
    uintptr_t rc_hook = 0;
    uintptr_t lib_base = lib ? lib->elf_base : 0;
    if (lib_base && opt->widget_dark_mode_present) {
        uintptr_t resolve_fn = opt->widget_dark_mode_vaddr[0]
            ? (lib_base + (uintptr_t)opt->widget_dark_mode_vaddr[0]) : 0;
        uintptr_t rc_fn = opt->widget_dark_mode_vaddr[1]
            ? (lib_base + (uintptr_t)opt->widget_dark_mode_vaddr[1]) : 0;
        uintptr_t car_fn = opt->widget_dark_mode_vaddr[2]
            ? (lib_base + (uintptr_t)opt->widget_dark_mode_vaddr[2]) : 0;
        if ((!pp_off || !rc_ok) && rc_fn && executable_range(rc_fn, opt->widget_dark_mode_size[1])) {
            ld_wdm_decode_rc_theme(rc_fn, opt->widget_dark_mode_size[1], &pp_off, &rc_hook);
        }
        if (pp_off) {
            __atomic_store_n(&g_wdm_brightness_dark_pp_off, pp_off, __ATOMIC_RELEASE);
        }
        if (!rv_ok && resolve_fn && pp_off && executable_range(resolve_fn, 16u)) {
            if (api->hook((void *)resolve_fn, (void *)repl_wdm_resolve_brightness,
                          &g_orig_wdm_resolve_brightness) == 0 &&
                g_orig_wdm_resolve_brightness) {
                ld_pin_code_pages_soft(resolve_fn, 16u);
                rv_ok = 1;
            }
        }
        if (!rc_ok && rc_hook && executable_range(rc_hook, 16u)) {
            if (api->hook((void *)rc_hook, (void *)repl_wdm_rc_theme,
                          &g_orig_wdm_rc_theme) == 0 &&
                g_orig_wdm_rc_theme) {
                ld_pin_code_pages_soft(rc_hook, 16u);
                rc_ok = 1;
            }
        }
        if (pp_off) {
            uintptr_t pad_mat_fn = opt->widget_dark_mode_vaddr[3]
                ? (lib_base + (uintptr_t)opt->widget_dark_mode_vaddr[3])
                : ((opt->widget_glass_targets_present && opt->widget_glass_vaddr[1])
                   ? (lib_base + (uintptr_t)opt->widget_glass_vaddr[1]) : 0);
            size_t pad_mat_sz = (opt->widget_dark_mode_vaddr[3] && opt->widget_dark_mode_size[3])
                ? opt->widget_dark_mode_size[3] : 0x2000u;
            if (pad_mat_fn) {
                mat_expected++;
                if (!g_orig_wdm_mat_pad) {
                    uint8_t rn = 0;
                    uintptr_t pad_site = ld_wdm_find_dark_cmp_site(pad_mat_fn, pad_mat_sz, pp_off, &rn);
                    if (pad_site) {
                        g_wdm_mat_pad_rn = rn;
                        if (api->hook((void *)pad_site, (void *)repl_wdm_mat_pad,
                                      &g_orig_wdm_mat_pad) == 0 && g_orig_wdm_mat_pad) {
                            ld_pin_code_pages_soft(pad_site, 16u);
                            mat_ok++;
                        }
                    }
                }
            }
            uintptr_t phone_mat_fn = opt->widget_dark_mode_vaddr[4]
                ? (lib_base + (uintptr_t)opt->widget_dark_mode_vaddr[4])
                : ((opt->widget_glass_targets_present && opt->widget_glass_vaddr[2])
                   ? (lib_base + (uintptr_t)opt->widget_glass_vaddr[2]) : 0);
            size_t phone_mat_sz = (opt->widget_dark_mode_vaddr[4] && opt->widget_dark_mode_size[4])
                ? opt->widget_dark_mode_size[4] : 0x2800u;
            if (phone_mat_fn) {
                mat_expected++;
                if (!g_orig_wdm_mat_phone) {
                    uint8_t rn = 0;
                    uintptr_t phone_site = ld_wdm_find_dark_cmp_site(phone_mat_fn, phone_mat_sz, pp_off, &rn);
                    if (phone_site) {
                        g_wdm_mat_phone_rn = rn;
                        if (api->hook((void *)phone_site, (void *)repl_wdm_mat_phone,
                                      &g_orig_wdm_mat_phone) == 0 && g_orig_wdm_mat_phone) {
                            ld_pin_code_pages_soft(phone_site, 16u);
                            mat_ok++;
                        }
                    }
                }
            }
            if (car_fn) {
                mat_expected++;
                if (!g_orig_wdm_mat_carousel) {
                    uint8_t rn = 0;
                    /* Slot [2] is resolved directly to the anonymous material closure (~460B)
                     * via InstructionsTable; only fall back to 0x400u on legacy outer wrapper. */
                    size_t car_sz = opt->widget_dark_mode_size[2] >= 256u
                        ? opt->widget_dark_mode_size[2] : 0x400u;
                    uintptr_t car_site = ld_wdm_find_dark_cmp_site(car_fn, car_sz, pp_off, &rn);
                    if (car_site) {
                        g_wdm_mat_carousel_rn = rn;
                        if (api->hook((void *)car_site, (void *)repl_wdm_mat_carousel,
                                      &g_orig_wdm_mat_carousel) == 0 && g_orig_wdm_mat_carousel) {
                            ld_pin_code_pages_soft(car_site, 16u);
                            mat_ok++;
                        }
                    }
                }
            }
        }
    }

    if (mat_expected > 0) g_wdm_mat_expected = mat_expected;
    unsigned mask = 0;
    if (maml_ok) mask |= 0x01u;
    if (res_gen_ok && res_cfg_ok) mask |= 0x02u;
    if (rv_ok) mask |= 0x04u;
    if (rc_ok) mask |= 0x08u;
    if (g_wdm_mat_expected > 0 && mat_ok == g_wdm_mat_expected) mask |= 0x10u;
    unsigned prev_mask = g_wdm_component_mask;
    int prev_count = g_wdm_hooks_count;
    g_wdm_component_mask = mask;
    g_wdm_hooks_count = maml_ok + res_gen_ok + res_cfg_ok + rv_ok + rc_ok + mat_ok;
    if (mask != prev_mask || g_wdm_hooks_count != prev_count) {
        ld_blog("widget_dark_mode installed: mask=0x%x maml=%d res=%d/%d rv=%d rc=%d mat=%d/%d pp_off=0x%zx maml=[0x%lx,0x%lx) res=[0x%lx,0x%lx)",
                mask, maml_ok, res_gen_ok, res_cfg_ok, rv_ok, rc_ok, mat_ok, g_wdm_mat_expected, pp_off,
                (unsigned long)__atomic_load_n(&g_wdm_maml_start, __ATOMIC_RELAXED),
                (unsigned long)__atomic_load_n(&g_wdm_maml_end, __ATOMIC_RELAXED),
                (unsigned long)__atomic_load_n(&g_wdm_res_start, __ATOMIC_RELAXED),
                (unsigned long)__atomic_load_n(&g_wdm_res_end, __ATOMIC_RELAXED));
    }
}

#endif /* LIQUIDDOCK_WIDGET_DARK_MODE_H */
