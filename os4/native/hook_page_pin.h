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

enum ld_pin_site_state {
    LD_PIN_SITE_UNKNOWN = 0,
    LD_PIN_SITE_LOCKED  = 1,
    LD_PIN_SITE_ENOMEM  = 2,
    LD_PIN_SITE_FAILED  = 3,
};

#define LD_PIN_MAX_SITES 1024u

struct ld_pin_patch_site {
    uintptr_t site;
    uint32_t orig_words[4];
    uint32_t words[4];
    uint8_t n_words;
    uint8_t has_orig;
    uint8_t pin_state;
    uint8_t _pad;
};

static unsigned g_pin_locked_count = 0;
static unsigned g_pin_enomem_count = 0;
static unsigned g_pin_failed_count = 0;
static unsigned g_pin_rehook_count __attribute__((unused)) = 0;
static pthread_mutex_t g_pin_sites_lock = PTHREAD_MUTEX_INITIALIZER;
static struct ld_pin_patch_site g_pin_sites[LD_PIN_MAX_SITES];
static unsigned g_pin_site_count = 0;

static inline uint8_t ld_pin_status_to_site_state(int pin_rc) {
    if (pin_rc == LD_PIN_LOCKED) return LD_PIN_SITE_LOCKED;
    if (pin_rc == LD_PIN_UNLOCKED_ENOMEM) return LD_PIN_SITE_ENOMEM;
    return LD_PIN_SITE_FAILED;
}

static inline void ld_recompute_pin_counts_locked(void) {
    unsigned locked = 0u, enomem = 0u, failed = 0u;
    unsigned cnt = g_pin_site_count;
    for (unsigned i = 0; i < cnt; ++i) {
        switch (g_pin_sites[i].pin_state) {
            case LD_PIN_SITE_LOCKED: ++locked; break;
            case LD_PIN_SITE_ENOMEM: ++enomem; break;
            case LD_PIN_SITE_FAILED: ++failed; break;
            default: break;
        }
    }
    __atomic_store_n(&g_pin_locked_count, locked, __ATOMIC_RELEASE);
    __atomic_store_n(&g_pin_enomem_count, enomem, __ATOMIC_RELEASE);
    __atomic_store_n(&g_pin_failed_count, failed, __ATOMIC_RELEASE);
}

/* Inline hooks modify MAP_PRIVATE file-backed executable pages. Discarding
 * those pages restores the APK bytes and silently removes the hooks. Keep only
 * the pages containing each 16-byte entry patch resident for this process.
 * Linux rejects MADV_DONTNEED on VM_LOCKED pages; normal unmapping at process
 * exit releases the lock. */
static inline int ld_pin_code_pages(uintptr_t address, size_t size) {
    long raw = sysconf(_SC_PAGESIZE);
    if (raw <= 0 || !size || address > UINTPTR_MAX - size) return 0;
    uintptr_t page = (uintptr_t)raw;
    if (page & (page - 1)) return 0;
    uintptr_t start = address & ~(page - 1), last = (address + size - 1) | (page - 1);
    if (last == UINTPTR_MAX) return 0;
    return mlock((void *)start, (size_t)(last + 1 - start)) == 0;
}

static inline int ld_pin_code_pages_status(uintptr_t address, size_t size) {
    if (ld_pin_code_pages(address, size)) {
        return LD_PIN_LOCKED;
    }
    if (errno == ENOMEM) {
        return LD_PIN_UNLOCKED_ENOMEM;
    }
    return LD_PIN_FAILED;
}

/* Launcher processes on this platform cap RLIMIT_MEMLOCK at 64 KiB at cold boot,
 * far below the hook set. Returns LD_PIN_LOCKED (1) or LD_PIN_UNLOCKED_ENOMEM (2)
 * on allowable outcomes, and LD_PIN_FAILED (0) on other errors. */
static inline int ld_pin_code_pages_soft(uintptr_t address, size_t size) {
    return ld_pin_code_pages_status(address, size);
}

static inline void ld_record_hook_site_full(uintptr_t site, const uint32_t *orig_words,
                                            uint8_t n_words, uint8_t pin_state) {
    if (!site || (site & 3u)) return;
    if (n_words < 1u) n_words = 1u;
    if (n_words > 4u) n_words = 4u;
    const uint32_t *words = (const uint32_t *)site;
    uint32_t cur[4] = {0, 0, 0, 0};
    for (uint8_t k = 0; k < n_words; ++k) cur[k] = words[k];

    pthread_mutex_lock(&g_pin_sites_lock);
    unsigned cnt = g_pin_site_count;
    for (unsigned i = 0; i < cnt; ++i) {
        if (g_pin_sites[i].site == site) {
            g_pin_sites[i].n_words = n_words;
            for (uint8_t k = 0; k < n_words; ++k) g_pin_sites[i].words[k] = cur[k];
            if (orig_words != NULL) {
                for (uint8_t k = 0; k < n_words; ++k) g_pin_sites[i].orig_words[k] = orig_words[k];
                g_pin_sites[i].has_orig = 1u;
            }
            if (pin_state != LD_PIN_SITE_UNKNOWN) {
                if (pin_state == LD_PIN_SITE_LOCKED || g_pin_sites[i].pin_state != LD_PIN_SITE_LOCKED) {
                    g_pin_sites[i].pin_state = pin_state;
                }
            }
            ld_recompute_pin_counts_locked();
            pthread_mutex_unlock(&g_pin_sites_lock);
            return;
        }
    }
    if (cnt < LD_PIN_MAX_SITES) {
        struct ld_pin_patch_site rec;
        rec.site = site;
        rec.n_words = n_words;
        rec.has_orig = 0u;
        rec.pin_state = pin_state;
        rec._pad = 0u;
        for (uint8_t k = 0; k < 4u; ++k) {
            rec.orig_words[k] = 0u;
            rec.words[k] = 0u;
        }
        for (uint8_t k = 0; k < n_words; ++k) {
            rec.words[k] = cur[k];
            if (orig_words != NULL) rec.orig_words[k] = orig_words[k];
        }
        if (orig_words != NULL) rec.has_orig = 1u;
        g_pin_sites[cnt] = rec;
        __atomic_store_n(&g_pin_site_count, cnt + 1u, __ATOMIC_RELEASE);
        ld_recompute_pin_counts_locked();
    }
    pthread_mutex_unlock(&g_pin_sites_lock);
}

static inline void ld_record_hook_site_words(uintptr_t site, uint8_t n_words) {
    ld_record_hook_site_full(site, NULL, n_words, LD_PIN_SITE_UNKNOWN);
}

static inline void ld_record_hook_site(uintptr_t site) {
    ld_record_hook_site_full(site, NULL, 4u, LD_PIN_SITE_UNKNOWN);
}

static inline int ld_get_hook_site_pin_state(uintptr_t site, uint8_t *out_state) {
    int found = 0;
    uint8_t st = LD_PIN_SITE_UNKNOWN;
    pthread_mutex_lock(&g_pin_sites_lock);
    unsigned cnt = g_pin_site_count;
    for (unsigned i = 0; i < cnt; ++i) {
        if (g_pin_sites[i].site == site) {
            st = g_pin_sites[i].pin_state;
            found = 1;
            break;
        }
    }
    pthread_mutex_unlock(&g_pin_sites_lock);
    if (out_state) *out_state = st;
    return found;
}

static inline void ld_update_hook_site_pin(uintptr_t site, uint8_t pin_state) {
    if (!site || pin_state == LD_PIN_SITE_UNKNOWN) return;
    pthread_mutex_lock(&g_pin_sites_lock);
    unsigned cnt = g_pin_site_count;
    for (unsigned i = 0; i < cnt; ++i) {
        if (g_pin_sites[i].site == site) {
            g_pin_sites[i].pin_state = pin_state;
            ld_recompute_pin_counts_locked();
            break;
        }
    }
    pthread_mutex_unlock(&g_pin_sites_lock);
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

/* Lock-free fast scan for reverted hook/patch sites. */
static inline unsigned ld_count_reverted_hook_sites_lockfree(void) {
    unsigned reverted = 0u;
    unsigned cnt = __atomic_load_n(&g_pin_site_count, __ATOMIC_ACQUIRE);
    for (unsigned i = 0; i < cnt; ++i) {
        uintptr_t site = g_pin_sites[i].site;
        uint8_t n = g_pin_sites[i].n_words;
        if (!site || n == 0u || n > 4u) continue;
        const volatile uint32_t *words = (const volatile uint32_t *)site;
        for (uint8_t k = 0; k < n; ++k) {
            if (words[k] != g_pin_sites[i].words[k]) {
                ++reverted;
                break;
            }
        }
    }
    return reverted;
}

/* Re-attempt mlock() on unpinned recorded hook sites after RLIMIT_MEMLOCK has been raised.
 * Skips any site whose current memory no longer matches its patched words so we never lock
 * reverted stock APK bytes; auto-rehook must restore and pin those first.
 * Returns the number of sites newly locked. */
static inline unsigned ld_repin_unpinned_hook_sites(void) {
    unsigned newly_locked = 0u;
    int changed = 0;
    pthread_mutex_lock(&g_pin_sites_lock);
    unsigned cnt = g_pin_site_count;
    for (unsigned i = 0; i < cnt; ++i) {
        if (g_pin_sites[i].pin_state == LD_PIN_SITE_LOCKED) continue;
        uintptr_t s = g_pin_sites[i].site;
        uint8_t n = g_pin_sites[i].n_words;
        size_t sz = (size_t)n * 4u;
        if (!s || n == 0u || n > 4u) continue;
        const volatile uint32_t *words = (const volatile uint32_t *)s;
        int intact = 1;
        for (uint8_t k = 0; k < n; ++k) {
            if (words[k] != g_pin_sites[i].words[k]) {
                intact = 0;
                break;
            }
        }
        if (!intact) continue;
        uint8_t prev = g_pin_sites[i].pin_state;
        uint8_t next;
        if (ld_pin_code_pages(s, sz)) {
            next = LD_PIN_SITE_LOCKED;
            ++newly_locked;
        } else if (errno == ENOMEM) {
            next = LD_PIN_SITE_ENOMEM;
        } else {
            next = LD_PIN_SITE_FAILED;
        }
        if (next != prev) {
            g_pin_sites[i].pin_state = next;
            changed = 1;
        }
    }
    if (changed) {
        ld_recompute_pin_counts_locked();
    }
    pthread_mutex_unlock(&g_pin_sites_lock);
    return newly_locked;
}
#endif
