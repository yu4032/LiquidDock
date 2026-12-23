#ifndef LIQUIDDOCK_GLASS_FILTER_HOOK_H
#define LIQUIDDOCK_GLASS_FILTER_HOOK_H
/* Applies native_glass customization to every DlGlassImageFilter unwrapped by
 * MiGlassFilterHelper in Canvas::DrawHyperMaterial (icons, folders, dock, widgets). */
static void *(*g_orig_unwrap_glass)(void *filter, int depth);
static bool (*g_orig_acquire_blur)(void *canvas, void *filter, void *a2, void *a3, void *a4, void *a5, int w6, float s0);
static void (*g_orig_glass_emplace_destroy)(void *ctrl);
static void (*g_orig_glass_dtor_d2)(void *self);
static void (*g_orig_glass_dtor_d0)(void *self);
static uintptr_t g_glass_vt_expect;
static uintptr_t g_glass_eng_base;

static int ld_glass_fast_read(uintptr_t addr, void *buf, size_t n)
{
    if (addr < 4096u) return 0;
    memcpy(buf, (const void *)addr, n);
    return 1;
}

static int ld_glass_fast_write(const uintptr_t *addrs, const float *vals, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (addrs[i] < 4096u) return 0;
        memcpy((void *)addrs[i], &vals[i], sizeof(float));
    }
    return 1;
}

static enum ld_glass_acquire_mode ld_glass_apply_obj(void *obj, int from_unwrap)
{
    if ((uintptr_t)obj < 4096u) return LD_GLASS_ACQUIRE_NATIVE;
    uintptr_t vt = 0;
    uintptr_t expect = __atomic_load_n(&g_glass_vt_expect, __ATOMIC_ACQUIRE);
    if (!expect) {
        if (!ld_read_heap((uintptr_t)obj, &vt, 8) || !vt) return LD_GLASS_ACQUIRE_NATIVE;
        /* Learn DlGlassImageFilter vtable dynamically from the first Unwrap or
         * AcquireGlassBlurTextures call (both pass a DlGlassImageFilter*), so
         * the very first shared-cache pass (e.g. large folder) is never skipped. */
        if (g_glass_eng_base && vt > g_glass_eng_base && vt < g_glass_eng_base + 0x4000000u) {
            __atomic_store_n(&g_glass_vt_expect, vt, __ATOMIC_RELEASE);
            expect = vt;
            ld_blog("glass filter vtable learned dynamically: %p (off=0x%lx from_unwrap=%d)",
                    (void *)vt, (unsigned long)(vt - g_glass_eng_base), from_unwrap);
        } else {
            return LD_GLASS_ACQUIRE_NATIVE;
        }
    } else {
        memcpy(&vt, obj, sizeof(vt));
    }
    if (vt != expect) return LD_GLASS_ACQUIRE_NATIVE;
    int prismal_active = __atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE);
    int raw_scope = ld_glass_filter_scope_lookup((uintptr_t)obj);
    int scope = raw_scope;
    uint8_t window_blur;
    memcpy(&window_blur, (const uint8_t *)obj + 0x38u, sizeof window_blur);
#ifdef LD_GLASS_SUPERELLIPSE_H
    ld_gse_set_filter_popup(scope == LD_GLASS_SCOPE_POPUP);
    if (scope == LD_GLASS_SCOPE_GLOBAL)
        scope = ld_prismal_scope_for_kind(g_ld_gse_tls_kind);
    if (g_home_options.debug_logging && scope == LD_GLASS_SCOPE_LARGE_FOLDER) {
        int32_t rate, group;
        memcpy(&rate, (const uint8_t *)obj + 0x34u, sizeof rate);
        memcpy(&group, (const uint8_t *)obj + 0x12cu, sizeof group);
        ld_gse_note_folder_filter((uintptr_t)obj, raw_scope, rate, window_blur, group, from_unwrap);
    }
#endif
    if (!prismal_active && g_home_options.soft_glass_enabled) {
        if (g_home_options.native_glass.mask) {
            ld_native_glass_apply((uintptr_t)obj, &g_home_options.native_glass, ld_glass_fast_read, ld_glass_fast_write);
        }
        if (scope > LD_GLASS_SCOPE_GLOBAL && scope < LD_GLASS_SCOPE_COUNT &&
            g_home_options.scoped_glass[scope].mask) {
            ld_native_glass_apply((uintptr_t)obj, &g_home_options.scoped_glass[scope], ld_glass_fast_read, ld_glass_fast_write);
        }
    }
    if (g_home_options.prismal.disable_stationary_downsample ||
        __atomic_load_n(&g_prismal_no_downsample, __ATOMIC_RELAXED)) {
        /* Set pass_blur_rate = -1 in BOTH UnwrapGlassFilter and AcquireGlassBlurTextures
         * (matching abae314f) so DrawHyperMaterial sees rate = -1 before choosing
         * the shared pass_blur cache path. Only use shared cache (rate = 0) for 1x1
         * icons when the user explicitly enables icon_downsample == 1. */
        int is_small_icon = 0;
#ifdef LD_GLASS_SUPERELLIPSE_H
        is_small_icon = (g_ld_gse_tls_kind == LD_GLASS_KIND_SMALL_ICON);
#endif
        int downsample_icon = is_small_icon &&
            __atomic_load_n(&g_prismal_icon_downsample, __ATOMIC_RELAXED);
        int32_t rate_i = 0;
        uint8_t *rate_ptr = (uint8_t *)obj + 0x34u;
        memcpy(&rate_i, rate_ptr, sizeof(rate_i));
        if (!downsample_icon && rate_i >= 0) {
            int32_t live_rate = -1;
            memcpy(rate_ptr, &live_rate, sizeof(live_rate));
        } else if (downsample_icon && rate_i < 0) {
            int32_t shared_rate = 0;
            memcpy(rate_ptr, &shared_rate, sizeof(shared_rate));
        }
    }
    if (__atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE)) {
        uint8_t *base = (uint8_t *)obj;
        float blur_px = ld_prismal_current_blur_px_for_scope(scope);
        float br = blur_px >= 0.5f ? blur_px : 0.01f;
        float bg = 0.01f; /* always triggers MakeBaseBlurImage sharp bypass for +0x148 */
        static const unsigned zero_idx[] = { 24, 28, 30, 31, 32, 33 }; /* darker, bg_brightness, brightness, inner_white, inner_mix, luminance_amount */
        static const unsigned one_idx[] = { 27, 29, 38 }; /* bg_saturation, saturation, burn */
        const float z = 0.0f, o = 1.0f;
        memcpy(base + ld_native_glass_fields[22].offset, &br, sizeof(float));
        memcpy(base + ld_native_glass_fields[23].offset, &bg, sizeof(float));
        for (size_t i = 0; i < sizeof(zero_idx) / sizeof(zero_idx[0]); i++) {
            memcpy(base + ld_native_glass_fields[zero_idx[i]].offset, &z, sizeof(float));
        }
        for (size_t i = 0; i < sizeof(one_idx) / sizeof(one_idx[0]); i++) {
            memcpy(base + ld_native_glass_fields[one_idx[i]].offset, &o, sizeof(float));
        }
    }
    if (prismal_active && raw_scope == LD_GLASS_SCOPE_POPUP && window_blur == 0)
        return LD_GLASS_ACQUIRE_LIVE_POPUP;
    if (scope == LD_GLASS_SCOPE_LARGE_FOLDER)
        return LD_GLASS_ACQUIRE_FOLDER;
    return LD_GLASS_ACQUIRE_NATIVE;
}

/* Canvas::AcquireGlassBlurTextures reads blur_refract/blur_background straight from the
 * filter; apply the customization right before it so icon/folder blur follows it. */
static bool ld_acquire_blur_hook(void *canvas, void *filter, void *a2, void *a3, void *a4, void *a5, int w6, float s0)
{
    enum ld_glass_acquire_mode mode = LD_GLASS_ACQUIRE_NATIVE;
    if (filter && (g_home_options.soft_glass_enabled ||
                   __atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE))) {
        mode = ld_glass_apply_obj(filter, 0);
        static unsigned calls;
        unsigned n = __atomic_fetch_add(&calls, 1u, __ATOMIC_RELAXED);
        float orig_s0 = s0;
        if ((g_home_options.prismal.disable_stationary_downsample ||
             __atomic_load_n(&g_prismal_no_downsample, __ATOMIC_ACQUIRE)) &&
            s0 > 0.0f && s0 < 1.0f) {
            s0 = 1.0f;
        }
        if (n < 8u || (orig_s0 > 0.0f && orig_s0 < 0.99f && n < 32u)) {
            ld_blog("glass AcquireBlur hook active f=%p s0=%.3f->%.3f", filter, (double)orig_s0, (double)s0);
        }
    }
    int prev_acq = g_tls_in_glass_acquire;
    g_tls_in_glass_acquire = mode;
    bool ok = g_orig_acquire_blur(canvas, filter, a2, a3, a4, a5, w6, s0);
    g_tls_in_glass_acquire = prev_acq;
    return ok;
}

static void *ld_unwrap_glass_hook(void *filter, int depth)
{
    void *res = g_orig_unwrap_glass(filter, depth);
    if (res && (g_home_options.soft_glass_enabled ||
                __atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE))) {
        ld_glass_apply_obj(res, 1);
        static unsigned calls;
        unsigned n = __atomic_fetch_add(&calls, 1u, __ATOMIC_RELAXED);
        if (n == 0) ld_blog("glass Unwrap hook active res=%p", res);
    }
    return res;
}

static void ld_glass_emplace_destroy_hook(void *ctrl)
{
    if (ctrl) {
        ptrdiff_t off = __atomic_load_n(&g_ld_glass_emplace_offset, __ATOMIC_ACQUIRE);
        ld_glass_filter_scope_erase((uintptr_t)ctrl + (uintptr_t)off);
    }
    g_orig_glass_emplace_destroy(ctrl);
}

static void ld_glass_dtor_d2_hook(void *self)
{
    if (self) ld_glass_filter_scope_erase((uintptr_t)self);
    g_orig_glass_dtor_d2(self);
}

static void ld_glass_dtor_d0_hook(void *self)
{
    if (self) ld_glass_filter_scope_erase((uintptr_t)self);
    g_orig_glass_dtor_d0(self);
}

static void ld_glass_filter_hook_install(const struct native_api *api)
{
    static bool unwrap_installed;
    static bool acq_installed;
    static bool destroy_attempted;
    if ((unwrap_installed && acq_installed && destroy_attempted) || !api || !api->hook ||
        (!g_home_options.glass_enabled && !g_home_options.soft_glass_enabled &&
         !__atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE))) return;
    struct ld_hyper_engine_info eng;
    if (!ld_hyper_engine_locate(&eng)) return;
    g_glass_eng_base = eng.elf_base;
    if (!unwrap_installed) {
        static const uint32_t pat[8] = {
            0xa9bd5ffeu, 0xa90157f6u, 0xa9024ff4u, 0x2a0103f3u,
            0xaa0003f4u, 0xaa1f03e0u, 0xb4000ad4u, 0x7100427fu,
        };
        uintptr_t target = ld_he_resolve_sym_or_unique(&eng, "_ZN8impeller6Canvas15FindGlassFilterE",
                                                       0xc42840u, pat, NULL, 8);
        if (!target) {
            ld_blog("glass Unwrap pattern not found");
        } else {
            void *backup = NULL;
            if (api->hook((void *)target, (void *)ld_unwrap_glass_hook, &backup) == 0 && backup) {
                g_orig_unwrap_glass = (void *(*)(void *, int))backup;
                unwrap_installed = true;
                ld_blog("glass Unwrap hook installed at %p (off=0x%lx)",
                        (void *)target, (unsigned long)(target - eng.elf_base));
            } else {
                ld_blog("glass Unwrap hook failed");
            }
        }
    }
    if (!acq_installed) {
        static const uint32_t pat_acq[8] = {
            0x6db63befu, 0x6d0133edu, 0x6d022bebu, 0x6d0323e9u,
            0xa9047bfdu, 0xa9056ffcu, 0xa90667fau, 0xa9075ff8u,
        };
        uintptr_t acq = ld_he_resolve_sym_or_unique(&eng, "_ZN8impeller6Canvas24AcquireGlassBlurTexturesE",
                                                    0xc45964u, pat_acq, NULL, 8);
        if (!acq) {
            ld_blog("glass AcquireBlur pattern not found");
        } else {
            void *abak = NULL;
            if (api->hook((void *)acq, (void *)ld_acquire_blur_hook, &abak) == 0 && abak) {
                g_orig_acquire_blur = (bool (*)(void *, void *, void *, void *, void *, void *, int, float))abak;
                acq_installed = true;
                ld_blog("glass AcquireBlur hook installed at %p (off=0x%lx)",
                        (void *)acq, (unsigned long)(acq - eng.elf_base));
            } else {
                ld_blog("glass AcquireBlur hook failed");
            }
        }
    }
    if (!destroy_attempted) {
        destroy_attempted = true;
        int e_rc = -1, d2_rc = -1, d0_rc = -1;
        uintptr_t emplace_addr = ld_he_resolve_sym_prefix(
            &eng, "_ZNSt3_fl20__shared_ptr_emplaceIN7flutter18DlGlassImageFilterENS_9allocatorIS2_EEE16__on_zero_sharedEv");
        uintptr_t d2_addr = ld_he_resolve_sym_prefix(&eng, "_ZN7flutter18DlGlassImageFilterD2Ev");
        uintptr_t d0_addr = ld_he_resolve_sym_prefix(&eng, "_ZN7flutter18DlGlassImageFilterD0Ev");
        if (emplace_addr) {
            void *bak = NULL;
            if (api->hook((void *)emplace_addr, (void *)ld_glass_emplace_destroy_hook, &bak) == 0 && bak) {
                g_orig_glass_emplace_destroy = (void (*)(void *))bak;
                e_rc = 0;
            }
        }
        if (d2_addr) {
            void *bak = NULL;
            if (api->hook((void *)d2_addr, (void *)ld_glass_dtor_d2_hook, &bak) == 0 && bak) {
                g_orig_glass_dtor_d2 = (void (*)(void *))bak;
                d2_rc = 0;
            }
        }
        if (d0_addr) {
            void *bak = NULL;
            if (api->hook((void *)d0_addr, (void *)ld_glass_dtor_d0_hook, &bak) == 0 && bak) {
                g_orig_glass_dtor_d0 = (void (*)(void *))bak;
                d0_rc = 0;
            }
        }
        ld_blog("glass destroy hooks installed: emplace=%d d2=%d d0=%d", e_rc, d2_rc, d0_rc);
    }
}
#endif
