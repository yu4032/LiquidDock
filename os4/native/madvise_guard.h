#pragma once
/* OS4 madvise code-page guard, guarded hook wrapper, Dart site hook helper, and mirror Dock suppression (included by native_entry.c). */

static void ld_widget_inventory_reset_once(void)
{
    if(g_widget_inventory_reset) return;
    int fd=open(LD_WIDGET_INVENTORY,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC|O_NOFOLLOW,0600);
    if(fd<0) return;
    struct stat st; int ok=fstat(fd,&st)==0 && S_ISREG(st.st_mode);
    if(close(fd)!=0) ok=0;
    if(ok) g_widget_inventory_reset=1;
}

static int (*g_orig_madvise)(void *addr, size_t length, int advice) = NULL;
static int (*g_orig_posix_madvise)(void *addr, size_t length, int advice) = NULL;
static uint64_t g_madvise_guard_hits = 0;

#ifndef MADV_FREE
#define MADV_FREE 8
#endif
#ifndef MADV_COLD
#define MADV_COLD 20
#endif
#ifndef MADV_PAGEOUT
#define MADV_PAGEOUT 21
#endif
#ifndef POSIX_MADV_DONTNEED
#define POSIX_MADV_DONTNEED 4
#endif

static int ld_madvise_filter_protected(void *addr, size_t length, int advice,
                                       int (*orig_fn)(void *, size_t, int),
                                       int is_posix)
{
    static uintptr_t cached_page = 0;
    uintptr_t page = __atomic_load_n(&cached_page, __ATOMIC_RELAXED);
    if (!page) {
        long raw = sysconf(_SC_PAGESIZE);
        page = (raw > 0 && (raw & (raw - 1)) == 0) ? (uintptr_t)raw : 4096u;
        __atomic_store_n(&cached_page, page, __ATOMIC_RELAXED);
    }
    uintptr_t mask = ~(page - 1u);
    uintptr_t raw_start = (uintptr_t)addr;
    if (raw_start > UINTPTR_MAX - length - page) {
        return orig_fn(addr, length, advice);
    }
    uintptr_t start = raw_start & mask;
    uintptr_t end = (raw_start + length + page - 1u) & mask;
    if (end <= start || !ld_range_has_protected_page_lockfree(start, end, mask)) {
        return orig_fn(addr, length, advice);
    }

    size_t skipped = 0;
    int rc = 0;
    uintptr_t run_start = 0;
    for (uintptr_t cur = start; cur < end; cur += page) {
        if (ld_is_page_protected_lockfree(cur, mask)) {
            if (run_start) {
                int r = orig_fn((void *)run_start, cur - run_start, advice);
                if (r != 0) rc = r;
                run_start = 0;
            }
            skipped++;
        } else if (!run_start) {
            run_start = cur;
        }
    }
    if (run_start) {
        int r = orig_fn((void *)run_start, end - run_start, advice);
        if (r != 0) rc = r;
    }
    if (skipped > 0) {
        __atomic_store_n(&g_ld_reheal_hint, 1u, __ATOMIC_RELEASE);
        uint64_t hit = __atomic_add_fetch(&g_madvise_guard_hits, 1u, __ATOMIC_RELAXED);
        if (hit <= 16 || (hit & (hit - 1u)) == 0) {
            ld_blog("OS4 %smadvise guard #%llu: skipped %zu protected page(s) advice=%d range=%p+0x%zx",
                    is_posix ? "posix_" : "", (unsigned long long)hit, skipped, advice, addr, length);
        }
    }
    return rc;
}

static int repl_madvise(void *addr, size_t length, int advice)
{
    if (!g_orig_madvise) return 0;
    int is_reclaim = (advice == MADV_DONTNEED
                      || advice == MADV_FREE
                      || advice == MADV_COLD
                      || advice == MADV_PAGEOUT
#ifdef MADV_REMOVE
                      || advice == MADV_REMOVE
#endif
                     );
    if (!is_reclaim || length == 0 || !addr) {
        return g_orig_madvise(addr, length, advice);
    }
    return ld_madvise_filter_protected(addr, length, advice, g_orig_madvise, 0);
}

static int repl_posix_madvise(void *addr, size_t length, int advice)
{
    if (!g_orig_posix_madvise) return 0;
    if (advice != POSIX_MADV_DONTNEED || length == 0 || !addr) {
        return g_orig_posix_madvise(addr, length, advice);
    }
    return ld_madvise_filter_protected(addr, length, advice, g_orig_posix_madvise, 1);
}

static void ld_madvise_guard_install(const struct native_api *api)
{
    if (!api || !api->hook) return;
    void *libc = NULL;
    if (!g_orig_madvise) {
        void *sym = dlsym(RTLD_DEFAULT, "madvise");
        if (!sym) {
            libc = dlopen("libc.so", RTLD_NOLOAD);
            if (libc) sym = dlsym(libc, "madvise");
        }
        if (!sym || !executable_range((uintptr_t)sym, 16)) {
            ld_blog("OS4 madvise guard unavailable sym=%p", sym);
        } else {
            int rc = api->hook(sym, (void *)repl_madvise, (void **)&g_orig_madvise);
            if (rc == 0 && g_orig_madvise) {
                pin_installed_hook((uintptr_t)sym);
            }
            ld_blog("OS4 madvise guard installed sym=%p rc=%d orig=%p", sym, rc, (void *)g_orig_madvise);
        }
    }
    if (!g_orig_posix_madvise) {
        void *psym = dlsym(RTLD_DEFAULT, "posix_madvise");
        if (!psym) {
            if (!libc) libc = dlopen("libc.so", RTLD_NOLOAD);
            if (libc) psym = dlsym(libc, "posix_madvise");
        }
        if (!psym || !executable_range((uintptr_t)psym, 16)) {
            ld_blog("OS4 posix_madvise guard unavailable sym=%p", psym);
        } else {
            int rc = api->hook(psym, (void *)repl_posix_madvise, (void **)&g_orig_posix_madvise);
            if (rc == 0 && g_orig_posix_madvise) {
                pin_installed_hook((uintptr_t)psym);
            }
            ld_blog("OS4 posix_madvise guard installed sym=%p rc=%d orig=%p",
                    psym, rc, (void *)g_orig_posix_madvise);
        }
    }
}

static int (*g_real_hook)(void *target, void *replace, void **original) = NULL;
static struct native_api g_guarded_api;

static int ld_guarded_hook(void *target, void *replace, void **original)
{
    if (!g_real_hook) return -1;
    uint32_t orig_w[4] = {0, 0, 0, 0};
    int have_orig = 0;
    if (target && !(((uintptr_t)target) & 3u) && executable_range((uintptr_t)target, 16u)) {
        const uint32_t *p = (const uint32_t *)target;
        for (size_t k = 0; k < 4u; ++k) orig_w[k] = p[k];
        have_orig = 1;
    }
    int rc = g_real_hook(target, replace, original);
    if (rc == 0 && target) {
        int pin_rc = ld_pin_code_pages_status((uintptr_t)target, 16u);
        ld_record_hook_site_full((uintptr_t)target, have_orig ? orig_w : NULL, 4u,
                                 ld_pin_status_to_site_state(pin_rc));
    }
    return rc;
}

static void ld_install_dart_site_hook(const struct native_api *api, uintptr_t fn,
        uintptr_t start, uintptr_t site_vaddr, const uint32_t *words, size_t size,
        void *replace, void **orig)
{
    if (!fn || !orig || *orig || size < 16) return;
    uintptr_t site = 0;
    int had_pat = 0;
    if (site_vaddr >= start) {
        uintptr_t orig_delta = site_vaddr - start;
        if (orig_delta + 16 <= size) {
            had_pat = 1;
            const uint32_t *site_pat = (const uint32_t *)((const char *)words + orig_delta);
            for (size_t off = 0; off < 0x1000 && executable_range(fn + off, 16); off += 4) {
                if (ld_aot_match_words((const uint32_t *)(fn + off), site_pat, 4)) {
                    site = fn + off;
                    break;
                }
            }
        }
    }
    if (!site) {
        if (had_pat) {
            ld_blog("home options observer %lx skipped: site pattern not found in %p",
                    (unsigned long)site_vaddr, (void *)fn);
            return;
        }
        site = fn + (site_vaddr - start);
    }
    if (!executable_range(site, 16)) return;
    int status = api->hook((void *)site, replace, orig);
    if (status == 0 && *orig) pin_installed_hook(site);
    ld_blog("home options observer %lx installed at %p result=%d", (unsigned long)site_vaddr, (void *)site, status);
}

static void ld_install_os4_glass_filter_and_scope(const struct native_api *api, const ld_lib_info *lib)
{
    if (!api || !api->hook || !lib) return;
    if (g_orig_glass_filter && g_glass_scope_installed) return;
    uintptr_t v7_entry = ld_resolve_sym_or_aot(
        lib, g_home_options.glass_scope_targets_present,
        g_home_options.glass_scope_vaddr[4], g_home_options.glass_scope_size[4],
        LD_GLASS_FILTER_START, ld_glass_filter_words,
        sizeof ld_glass_filter_words / sizeof(uint32_t), "home_opt glass_v7");
    if (v7_entry && !g_orig_glass_filter) {
        ld_install_dart_site_hook(api, v7_entry, LD_GLASS_FILTER_START, LD_GLASS_FILTER_SITE,
                ld_glass_filter_words, sizeof ld_glass_filter_words,
                (void *)repl_glass_filter, &g_orig_glass_filter);
    }
    if ((g_home_options.glass_enabled || g_home_options.soft_glass_enabled) && !g_glass_scope_installed) {
        uintptr_t dock_light_start = 0, dock_light_end = 0;
        uintptr_t dock_dark_start = 0, dock_dark_end = 0;
        if (g_home_options.glass_observers_present) {
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.glass_obs_vaddr[0], &dock_light_start)) {
                dock_light_end = dock_light_start + (uintptr_t)g_home_options.glass_obs_size[0];
            }
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.glass_obs_vaddr[1], &dock_dark_start)) {
                dock_dark_end = dock_dark_start + (uintptr_t)g_home_options.glass_obs_size[1];
            }
        }
        ld_glass_scope_install(api, lib, v7_entry, g_scope_build_folder_glass,
                g_scope_sysa_start, g_scope_sysb_start,
                dock_light_start, dock_light_end, dock_dark_start, dock_dark_end);
    }
}

/* Mirror registration is scoped to the Dock manager, not the device/relay
 * service. Install only at restart when the feature is requested. Resolve
 * the named Dart method for the installed APK, without a pinned fallback. */
static void *g_orig_mirror_dock_visible __attribute__((used));
__attribute__((naked, used)) static void repl_mirror_dock_visible(void)
{
    __asm__ volatile("mov x0, x22\nret\n");
}

static void ld_install_mirror_shortcut(const struct native_api *api, const ld_lib_info *lib)
{
    if (!g_home_options.hide_mirror_shortcut || g_orig_mirror_dock_visible) return;
    uintptr_t target=0;
    size_t len=g_home_options.mirror_dock_visible_size;
    if (!g_home_options.mirror_dock_visible_vaddr || len<16 ||
        !ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.mirror_dock_visible_vaddr, &target) ||
        !executable_range(target, len) ||
        *(const uint32_t *)target != 0xa9bf79fdu) {
        ld_blog("OS4 mirror Dock callback unresolved; keeping stock behavior");
        return;
    }
    if (!ld_pin_code_pages_soft(target,16)) return;
    int rc=api->hook((void *)target,(void *)repl_mirror_dock_visible,&g_orig_mirror_dock_visible);
    if (rc==0 && g_orig_mirror_dock_visible) ld_blog("OS4 mirror Dock callback suppressed at %p",(void *)target);
    else ld_blog("OS4 mirror Dock callback hook failed rc=%d",rc);
}
