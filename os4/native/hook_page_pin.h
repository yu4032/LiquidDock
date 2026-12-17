#ifndef LD_HOOK_PAGE_PIN_H
#define LD_HOOK_PAGE_PIN_H
#include <stdint.h>
#include <stddef.h>
#include <sys/mman.h>
#include <unistd.h>
#include <errno.h>
#include <pthread.h>

enum ld_pin_status {
    LD_PIN_FAILED = 0,
    LD_PIN_LOCKED = 1,
    LD_PIN_UNLOCKED_ENOMEM = 2,
};

struct ld_pin_patch_site {
    uintptr_t site;
    uint32_t words[4];
    uint8_t n_words;
};

static unsigned g_pin_locked_count = 0;
static unsigned g_pin_enomem_count = 0;
static unsigned g_pin_failed_count = 0;
static unsigned g_pin_heal_count = 0;
static pthread_mutex_t g_pin_sites_lock = PTHREAD_MUTEX_INITIALIZER;
static struct ld_pin_patch_site g_pin_sites[512];
static unsigned g_pin_site_count = 0;

/* Inline hooks modify MAP_PRIVATE file-backed executable pages. Discarding
 * those pages restores the APK bytes and silently removes the hooks. Keep only
 * the pages containing each 16-byte entry patch resident for this process.
 * Linux rejects MADV_DONTNEED on VM_LOCKED pages; normal unmapping at process
 * exit releases the lock. */
static inline int ld_pin_code_pages(uintptr_t address,size_t size) {
    long raw=sysconf(_SC_PAGESIZE);
    if(raw<=0 || !size || address>UINTPTR_MAX-size) return 0;
    uintptr_t page=(uintptr_t)raw;
    if(page&(page-1)) return 0;
    uintptr_t start=address&~(page-1),last=(address+size-1)|(page-1);
    if(last==UINTPTR_MAX) return 0;
    return mlock((void *)start,(size_t)(last+1-start))==0;
}

static inline int ld_pin_code_pages_status(uintptr_t address, size_t size) {
    if (ld_pin_code_pages(address, size)) {
        __atomic_fetch_add(&g_pin_locked_count, 1u, __ATOMIC_RELAXED);
        return LD_PIN_LOCKED;
    }
    if (errno == ENOMEM) {
        __atomic_fetch_add(&g_pin_enomem_count, 1u, __ATOMIC_RELAXED);
        return LD_PIN_UNLOCKED_ENOMEM;
    }
    __atomic_fetch_add(&g_pin_failed_count, 1u, __ATOMIC_RELAXED);
    return LD_PIN_FAILED;
}

/* Launcher processes on this platform cap RLIMIT_MEMLOCK at 64 KiB, far below
 * the hook set. Returns LD_PIN_LOCKED (1) or LD_PIN_UNLOCKED_ENOMEM (2) on
 * allowable outcomes, and LD_PIN_FAILED (0) on other errors. */
static inline int ld_pin_code_pages_soft(uintptr_t address,size_t size) {
    return ld_pin_code_pages_status(address, size);
}

static inline void ld_record_hook_site_words(uintptr_t site, uint8_t n_words) {
    if (!site || (site & 3u)) return;
    if (n_words < 1u) n_words = 1u;
    if (n_words > 4u) n_words = 4u;
    const uint32_t *words = (const uint32_t *)site;
    struct ld_pin_patch_site rec = {0};
    rec.site = site;
    rec.n_words = n_words;
    for (uint8_t k = 0; k < n_words; ++k) rec.words[k] = words[k];
    pthread_mutex_lock(&g_pin_sites_lock);
    unsigned cnt = __atomic_load_n(&g_pin_site_count, __ATOMIC_RELAXED);
    for (unsigned i = 0; i < cnt; ++i) {
        if (g_pin_sites[i].site == site) {
            g_pin_sites[i] = rec;
            pthread_mutex_unlock(&g_pin_sites_lock);
            return;
        }
    }
    if (cnt < (unsigned)(sizeof(g_pin_sites) / sizeof(g_pin_sites[0]))) {
        g_pin_sites[cnt] = rec;
        __atomic_store_n(&g_pin_site_count, cnt + 1u, __ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&g_pin_sites_lock);
}

static inline void ld_record_hook_site(uintptr_t site) {
    ld_record_hook_site_words(site, 4u);
}

static inline int ld_is_page_protected_lockfree(uintptr_t page_start, uintptr_t page_mask) {
    unsigned cnt = __atomic_load_n(&g_pin_site_count, __ATOMIC_ACQUIRE);
    for (unsigned i = 0; i < cnt; ++i) {
        uintptr_t s = g_pin_sites[i].site;
        uintptr_t e = s + (uintptr_t)g_pin_sites[i].n_words * 4u - 1u;
        if ((s & page_mask) == page_start || (e & page_mask) == page_start) {
            return 1;
        }
    }
    return 0;
}

static inline int ld_range_has_protected_page_lockfree(uintptr_t start, uintptr_t end, uintptr_t page_mask) {
    unsigned cnt = __atomic_load_n(&g_pin_site_count, __ATOMIC_ACQUIRE);
    for (unsigned i = 0; i < cnt; ++i) {
        uintptr_t s = g_pin_sites[i].site;
        uintptr_t e = s + (uintptr_t)g_pin_sites[i].n_words * 4u - 1u;
        uintptr_t p0 = s & page_mask;
        uintptr_t p1 = e & page_mask;
        if ((p0 >= start && p0 < end) || (p1 >= start && p1 < end)) {
            return 1;
        }
    }
    return 0;
}

static inline void ld_verify_hook_sites(unsigned *out_total, unsigned *out_intact) {
    unsigned total = 0, intact = 0;
    pthread_mutex_lock(&g_pin_sites_lock);
    total = g_pin_site_count;
    for (unsigned i = 0; i < g_pin_site_count; ++i) {
        const uint32_t *words = (const uint32_t *)g_pin_sites[i].site;
        int ok = 1;
        for (uint8_t k = 0; k < g_pin_sites[i].n_words; ++k) {
            if (words[k] != g_pin_sites[i].words[k]) {
                ok = 0;
                break;
            }
        }
        if (ok) ++intact;
    }
    pthread_mutex_unlock(&g_pin_sites_lock);
    if (out_total) *out_total = total;
    if (out_intact) *out_intact = intact;
}

/* Lock-free fast check: returns 1 if every recorded hook/patch site still matches
 * its installed machine words, 0 if at least one site was reverted (e.g. by
 * external process_madvise(MADV_DONTNEED) / mimd / /proc/pid/reclaim). */
static inline int ld_all_hook_sites_intact_lockfree(void) {
    unsigned cnt = __atomic_load_n(&g_pin_site_count, __ATOMIC_ACQUIRE);
    for (unsigned i = 0; i < cnt; ++i) {
        uintptr_t site = g_pin_sites[i].site;
        uint8_t n = g_pin_sites[i].n_words;
        if (!site || n == 0 || n > 4u) continue;
        const volatile uint32_t *words = (const volatile uint32_t *)site;
        for (uint8_t k = 0; k < n; ++k) {
            if (words[k] != g_pin_sites[i].words[k]) {
                return 0;
            }
        }
    }
    return 1;
}

/* Re-apply any recorded hook/patch sites whose file-backed COW code page was
 * discarded back to stock APK bytes. Trampolines live in anonymous RWX memory
 * and remain intact, so restoring the 4..16-byte entry patch immediately
 * re-attaches the hook. Writes words in reverse order (n-1 down to 0) so on
 * AArch64 the 64-bit target literal is committed before the entry branch. */
static inline unsigned ld_heal_hook_sites(unsigned *out_total, unsigned *out_failed) {
    if (ld_all_hook_sites_intact_lockfree()) {
        if (out_total) *out_total = __atomic_load_n(&g_pin_site_count, __ATOMIC_ACQUIRE);
        if (out_failed) *out_failed = 0;
        return 0;
    }
    long raw_page = sysconf(_SC_PAGESIZE);
    uintptr_t page = (raw_page > 0 && (raw_page & (raw_page - 1)) == 0)
                         ? (uintptr_t)raw_page : 4096u;
    uintptr_t mask = ~(page - 1u);

    unsigned healed = 0, failed = 0, total = 0;
    pthread_mutex_lock(&g_pin_sites_lock);
    total = g_pin_site_count;
    for (unsigned i = 0; i < g_pin_site_count; ++i) {
        uintptr_t site = g_pin_sites[i].site;
        uint8_t n = g_pin_sites[i].n_words;
        if (!site || n == 0 || n > 4u) continue;
        volatile uint32_t *words = (volatile uint32_t *)site;
        int mismatch = 0;
        for (uint8_t k = 0; k < n; ++k) {
            if (words[k] != g_pin_sites[i].words[k]) {
                mismatch = 1;
                break;
            }
        }
        if (!mismatch) continue;

        size_t byte_len = (size_t)n * 4u;
        uintptr_t page_start = site & mask;
        uintptr_t page_end = (site + byte_len + page - 1u) & mask;
        size_t span = (size_t)(page_end - page_start);
        if (msync((void *)page_start, span, MS_ASYNC) != 0 && errno == ENOMEM) {
            ++failed;
            continue;
        }
        if (mprotect((void *)page_start, span, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
            ++failed;
            continue;
        }
        for (int k = (int)n - 1; k >= 0; --k) {
            if (k == 0 && n > 1u) {
                __atomic_thread_fence(__ATOMIC_RELEASE);
            }
            __atomic_store_n((uint32_t *)(site + (uintptr_t)k * 4u),
                             g_pin_sites[i].words[k], __ATOMIC_RELAXED);
        }
        __builtin___clear_cache((char *)site, (char *)(site + byte_len));
        (void)mprotect((void *)page_start, span, PROT_READ | PROT_EXEC);
        ++healed;
    }
    pthread_mutex_unlock(&g_pin_sites_lock);
    if (healed > 0) {
        __atomic_fetch_add(&g_pin_heal_count, healed, __ATOMIC_RELAXED);
    }
    if (out_total) *out_total = total;
    if (out_failed) *out_failed = failed;
    return healed;
}
#endif
