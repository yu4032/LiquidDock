#include <assert.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static unsigned g_test_logs = 0;
static inline void ld_blog(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    (void)fmt;
    va_end(ap);
    g_test_logs++;
}

#include "hook_reheal.h"

static volatile int g_spin_run = 1;
static volatile unsigned g_spin_ready = 0;

static void *spinner_thread(void *arg) {
    (void)arg;
    __atomic_fetch_add(&g_spin_ready, 1u, __ATOMIC_RELEASE);
    while (__atomic_load_n(&g_spin_run, __ATOMIC_ACQUIRE)) {
        __asm__ volatile("" ::: "memory");
    }
    return NULL;
}

static void reset_registry(void) {
    pthread_mutex_lock(&g_pin_sites_lock);
    memset(g_pin_sites, 0, sizeof(g_pin_sites));
    g_pin_site_count = 0u;
    g_pin_locked_count = 0u;
    g_pin_enomem_count = 0u;
    g_pin_failed_count = 0u;
    g_pin_rehook_count = 0u;
    pthread_mutex_unlock(&g_pin_sites_lock);
}

static void test_dedup_and_capacity(void) {
    reset_registry();
    static uint32_t buf[LD_PIN_MAX_SITES * 4];
    for (unsigned i = 0; i < 600u; ++i) {
        uintptr_t site = (uintptr_t)&buf[i * 4u];
        uint32_t orig[4] = {0x11110000u + i, 0x22220000u + i, 0x33330000u + i, 0x44440000u + i};
        buf[i * 4u + 0] = 0xaaaa0000u + i;
        buf[i * 4u + 1] = 0xbbbb0000u + i;
        buf[i * 4u + 2] = 0xcccc0000u + i;
        buf[i * 4u + 3] = 0xdddd0000u + i;
        ld_record_hook_site_full(site, orig, 4u, LD_PIN_SITE_LOCKED);
        /* Re-recording same site must NOT double-count or wipe orig_words */
        ld_record_hook_site(site);
        ld_record_hook_site_full(site, NULL, 4u, LD_PIN_SITE_ENOMEM);
    }
    assert(g_pin_site_count == 600u);
    assert(g_pin_locked_count == 600u);
    assert(g_pin_enomem_count == 0u);
    assert(g_pin_failed_count == 0u);
    assert(g_pin_sites[123].has_orig == 1u);
    assert(g_pin_sites[123].orig_words[0] == 0x11110000u + 123u);
    assert(g_pin_sites[123].words[0] == 0xaaaa0000u + 123u);

    /* Single-word patch update preserves exact expected word. */
    uintptr_t wsite = (uintptr_t)&buf[700u * 4u];
    uint32_t orig1 = 0x12345678u;
    buf[700u * 4u] = 0xdeadbeefu;
    ld_record_hook_site_full(wsite, &orig1, 1u, LD_PIN_SITE_ENOMEM);
    assert(g_pin_site_count == 601u);
    assert(g_pin_locked_count == 600u);
    assert(g_pin_enomem_count == 1u);
    printf("PASS: test_dedup_and_capacity\n");
}

static void test_reheal_quiesce_failclosed_and_repin(void) {
    reset_registry();
    long raw_page = sysconf(_SC_PAGESIZE);
    assert(raw_page > 0);
    size_t page = (size_t)raw_page;

    char tmpl[] = "/tmp/ld_reheal_test_XXXXXX";
    int fd = mkstemp(tmpl);
    assert(fd >= 0);
    unlink(tmpl);

    size_t map_sz = page * 2u;
    assert(ftruncate(fd, (off_t)map_sz) == 0);

    uint32_t orig4[4] = {0xa9bf79fdu, 0xaa0f03fdu, 0xd10081efu, 0xf9400ba0u};
    uint32_t patch4[4] = {0x58000050u, 0xd61f0200u, 0x12345678u, 0x0000007fu};
    uint32_t orig1 = 0x37200320u;
    uint32_t patch1 = 0xd503201fu;
    uint32_t orig_bad[4] = {0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u};
    uint32_t patch_bad[4] = {0x55555555u, 0x66666666u, 0x77777777u, 0x88888888u};

    assert(pwrite(fd, orig4, sizeof(orig4), 0) == (ssize_t)sizeof(orig4));
    assert(pwrite(fd, &orig1, sizeof(orig1), 0x80) == (ssize_t)sizeof(orig1));
    assert(pwrite(fd, orig_bad, sizeof(orig_bad), (off_t)page) == (ssize_t)sizeof(orig_bad));

    uint8_t *mem = (uint8_t *)mmap(NULL, map_sz, PROT_READ | PROT_EXEC, MAP_PRIVATE, fd, 0);
    close(fd);
    assert(mem != MAP_FAILED);

    uintptr_t site4 = (uintptr_t)(mem + 0);
    uintptr_t site1 = (uintptr_t)(mem + 0x80);
    uintptr_t site_bad = (uintptr_t)(mem + page);

    /* Apply initial patches directly like inline hook / ld_patch_text_word */
    assert(mprotect(mem, map_sz, PROT_READ | PROT_WRITE) == 0);
    memcpy((void *)site4, patch4, sizeof(patch4));
    memcpy((void *)site1, &patch1, sizeof(patch1));
    memcpy((void *)site_bad, patch_bad, sizeof(patch_bad));
    assert(mprotect(mem, map_sz, PROT_READ | PROT_EXEC) == 0);

    ld_record_hook_site_full(site4, orig4, 4u, LD_PIN_SITE_ENOMEM);
    ld_record_hook_site_full(site1, &orig1, 1u, LD_PIN_SITE_ENOMEM);
    ld_record_hook_site_full(site_bad, orig_bad, 4u, LD_PIN_SITE_ENOMEM);

    assert(ld_count_reverted_hook_sites_lockfree() == 0u);

    /* Simulate file-page revert on page 0 back to exact orig bytes, and unknown corruption on page 1. */
    assert(mprotect(mem, map_sz, PROT_READ | PROT_WRITE) == 0);
    memcpy((void *)site4, orig4, sizeof(orig4));
    memcpy((void *)site1, &orig1, sizeof(orig1));
    uint32_t unknown[4] = {0x99999999u, 0x99999999u, 0x99999999u, 0x99999999u};
    memcpy((void *)site_bad, unknown, sizeof(unknown));
    assert(mprotect(mem, map_sz, PROT_READ | PROT_EXEC) == 0);

    assert(ld_count_reverted_hook_sites_lockfree() == 3u);

    /* repin MUST NOT lock reverted sites. */
    unsigned repinned = ld_repin_unpinned_hook_sites();
    assert(repinned == 0u);

    /* Spin 2 peer threads while quiesced auto-rehook runs. */
    g_spin_run = 1;
    g_spin_ready = 0;
    pthread_t t1, t2;
    assert(pthread_create(&t1, NULL, spinner_thread, NULL) == 0);
    assert(pthread_create(&t2, NULL, spinner_thread, NULL) == 0);
    while (__atomic_load_n(&g_spin_ready, __ATOMIC_ACQUIRE) < 2u) {
        usleep(100);
    }

    unsigned healed = 0u, failed = 0u;
    unsigned rc = ld_reheal_reverted_hook_sites("unit_test", &healed, &failed);
    assert(rc == 2u);
    assert(healed == 2u);
    assert(failed == 0u);
    assert(g_pin_rehook_count == 2u);

    __atomic_store_n(&g_spin_run, 0, __ATOMIC_RELEASE);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);

    /* Verify site4 and site1 restored exactly, site_bad left untouched (fail closed). */
    assert(memcmp((const void *)site4, patch4, sizeof(patch4)) == 0);
    assert(memcmp((const void *)site1, &patch1, sizeof(patch1)) == 0);
    assert(memcmp((const void *)site_bad, unknown, sizeof(unknown)) == 0);
    assert(ld_count_reverted_hook_sites_lockfree() == 1u);

    /* Restore site_bad manually to patch_bad -> now repin should lock it if memlock permits. */
    assert(mprotect(mem + page, page, PROT_READ | PROT_WRITE) == 0);
    memcpy((void *)site_bad, patch_bad, sizeof(patch_bad));
    assert(mprotect(mem + page, page, PROT_READ | PROT_EXEC) == 0);
    assert(ld_count_reverted_hook_sites_lockfree() == 0u);
    assert(ld_verify_hook_sites != NULL);
    unsigned vt = 0u, vi = 0u;
    ld_verify_hook_sites(&vt, &vi);
    assert(vt == 3u && vi == 3u);

    munmap(mem, map_sz);
    printf("PASS: test_reheal_quiesce_failclosed_and_repin\n");
}

int main(void) {
    test_dedup_and_capacity();
    test_reheal_quiesce_failclosed_and_repin();
    printf("hook_reheal_test: PASS\n");
    return 0;
}
