#ifndef LD_HOOK_REHEAL_H
#define LD_HOOK_REHEAL_H

#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <linux/futex.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <ucontext.h>
#include <unistd.h>

#include "hook_page_pin.h"

#ifndef LD_QUIESCE_MAX_THREADS
#define LD_QUIESCE_MAX_THREADS 256u
#endif

static volatile uint32_t g_ld_reheal_hint = 0u;

static pthread_mutex_t g_reheal_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_quiesce_sig = 0;
static int g_quiesce_active = 0;
static unsigned g_quiesce_parked = 0u;
static unsigned g_quiesce_pc_count = 0u;
static uintptr_t g_quiesce_pcs[LD_QUIESCE_MAX_THREADS];

struct ld_reheal_candidate {
    uintptr_t site;
    uint32_t orig_words[4];
    uint32_t words[4];
    uint8_t n_words;
    uint8_t healed;
    uint8_t pin_state;
    uint8_t _pad;
};

static struct ld_reheal_candidate g_reheal_cands[LD_PIN_MAX_SITES];

static inline pid_t ld_reheal_gettid(void) {
    return (pid_t)syscall(__NR_gettid);
}

/* 100% async-signal-safe quiesce handler: no libc calls, no locks, no logging.
 * Returning from this handler executes rt_sigreturn -> eret/ISB on every core,
 * guaranteeing instruction-fetch synchronization after text patching. */
static void ld_quiesce_sig_handler(int sig, siginfo_t *info, void *uc) {
    (void)sig;
    (void)info;
    uintptr_t pc = 0u;
    if (uc) {
#if defined(__aarch64__)
        pc = (uintptr_t)((const ucontext_t *)uc)->uc_mcontext.pc;
#elif defined(__x86_64__)
        pc = (uintptr_t)((const ucontext_t *)uc)->uc_mcontext.gregs[REG_RIP];
#endif
    }
    unsigned idx = __atomic_fetch_add(&g_quiesce_pc_count, 1u, __ATOMIC_RELAXED);
    if (idx < LD_QUIESCE_MAX_THREADS) {
        g_quiesce_pcs[idx] = pc;
    }
    __atomic_fetch_add(&g_quiesce_parked, 1u, __ATOMIC_RELEASE);
    /* Sleep in kernel futex instead of spinning on yield (which is a NOP on ARM64
     * and starves peer threads when 100+ threads share 8 CPU cores). */
    while (__atomic_load_n(&g_quiesce_active, __ATOMIC_ACQUIRE) != 0) {
        (void)syscall(__NR_futex, &g_quiesce_active, FUTEX_WAIT_PRIVATE, 1, NULL, NULL, 0);
    }
    __atomic_fetch_sub(&g_quiesce_parked, 1u, __ATOMIC_RELEASE);
}

static int ld_ensure_quiesce_signal(void) {
    if (g_quiesce_sig > 0) return g_quiesce_sig;
    int lo = SIGRTMIN + 10;
    int hi = SIGRTMAX - 1;
    if (lo > hi) lo = SIGRTMIN;
    sigset_t cur_mask;
    int have_mask = (pthread_sigmask(SIG_SETMASK, NULL, &cur_mask) == 0);
    for (int sig = lo; sig <= hi; ++sig) {
        if (have_mask && sigismember(&cur_mask, sig)) continue;
        struct sigaction cur;
        if (sigaction(sig, NULL, &cur) != 0) continue;
        if (cur.sa_handler != SIG_DFL || (cur.sa_flags & SA_SIGINFO) != 0) continue;
        struct sigaction act;
        memset(&act, 0, sizeof(act));
        act.sa_sigaction = ld_quiesce_sig_handler;
        act.sa_flags = SA_SIGINFO | SA_RESTART;
        sigemptyset(&act.sa_mask);
        if (sigaction(sig, &act, NULL) == 0) {
            g_quiesce_sig = sig;
            return sig;
        }
    }
    return 0;
}

static int ld_thread_should_signal(pid_t tid) {
    char path[64];
    snprintf(path, sizeof(path), "/proc/self/task/%d/stat", (int)tid);
    FILE *sf = fopen(path, "r");
    if (!sf) return 0;
    char buf[256];
    size_t n = fread(buf, 1, sizeof(buf) - 1, sf);
    fclose(sf);
    if (!n) return 0;
    buf[n] = '\0';
    const char *rp = strrchr(buf, ')');
    if (!rp || rp[1] != ' ' || rp[2] == '\0') return 0;
    char state = rp[2];
    if (state == 'Z' || state == 'X' || state == 't') return 0;
    return 1;
}

static unsigned ld_enumerate_peer_tids(pid_t self_tid, pid_t *out_tids, unsigned max_tids) {
    DIR *dir = opendir("/proc/self/task");
    if (!dir) return 0u;
    unsigned count = 0u;
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL && count < max_tids) {
        if (ent->d_name[0] < '0' || ent->d_name[0] > '9') continue;
        char *end = NULL;
        long val = strtol(ent->d_name, &end, 10);
        if (!end || *end != '\0' || val <= 0) continue;
        pid_t tid = (pid_t)val;
        if (tid == self_tid) continue;
        if (!ld_thread_should_signal(tid)) continue;
        out_tids[count++] = tid;
    }
    closedir(dir);
    return count;
}

static int ld_reheal_wait_parked(unsigned target, unsigned max_iters) {
    for (unsigned i = 0; i < max_iters; ++i) {
        if (__atomic_load_n(&g_quiesce_parked, __ATOMIC_ACQUIRE) >= target) {
            return 1;
        }
        usleep(200);
    }
    return (__atomic_load_n(&g_quiesce_parked, __ATOMIC_ACQUIRE) >= target);
}

static void ld_reheal_wait_released(void) {
    for (unsigned i = 0; i < 1000u; ++i) {
        if (__atomic_load_n(&g_quiesce_parked, __ATOMIC_ACQUIRE) == 0u) return;
        usleep(200);
    }
}

/* Safely restore any recorded hook/patch sites whose file-backed COW pages were
 * reverted back to exact orig_words. Quiesces peer threads via an async-signal-safe
 * realtime signal, verifies no peer PC sits near a patch site, writes words in
 * reverse order with a release fence and icache flush, pins the page, and resumes
 * all threads. Fails closed on unknown bytes or quiesce timeout. */
static inline unsigned ld_reheal_reverted_hook_sites(const char *reason,
                                                     unsigned *out_healed,
                                                     unsigned *out_failed) {
    if (out_healed) *out_healed = 0u;
    if (out_failed) *out_failed = 0u;
    if (ld_count_reverted_hook_sites_lockfree() == 0u) return 0u;

    pthread_mutex_lock(&g_reheal_lock);

    /* Phase 1: snapshot reverted candidates and immediately release g_pin_sites_lock
     * BEFORE signaling any thread to prevent lock-inversion deadlocks. */
    unsigned cand_count = 0u;
    pthread_mutex_lock(&g_pin_sites_lock);
    unsigned total = g_pin_site_count;
    for (unsigned i = 0; i < total && cand_count < LD_PIN_MAX_SITES; ++i) {
        uintptr_t site = g_pin_sites[i].site;
        uint8_t n = g_pin_sites[i].n_words;
        if (!site || n == 0u || n > 4u) continue;
        const volatile uint32_t *cur = (const volatile uint32_t *)site;
        int mismatch = 0;
        for (uint8_t k = 0; k < n; ++k) {
            if (cur[k] != g_pin_sites[i].words[k]) {
                mismatch = 1;
                break;
            }
        }
        if (!mismatch) continue;
        struct ld_reheal_candidate c;
        memset(&c, 0, sizeof(c));
        c.site = site;
        c.n_words = n;
        for (uint8_t k = 0; k < n; ++k) {
            c.orig_words[k] = g_pin_sites[i].orig_words[k];
            c.words[k] = g_pin_sites[i].words[k];
        }
        c.pin_state = g_pin_sites[i].pin_state;
        c.healed = 0u;
        /* Encode has_orig temporarily in _pad for Phase 2 filtering. */
        c._pad = g_pin_sites[i].has_orig;
        g_reheal_cands[cand_count++] = c;
    }
    pthread_mutex_unlock(&g_pin_sites_lock);

    if (cand_count == 0u) {
        pthread_mutex_unlock(&g_reheal_lock);
        return 0u;
    }

    long raw_page = sysconf(_SC_PAGESIZE);
    uintptr_t page = (raw_page > 0 && (raw_page & (raw_page - 1)) == 0)
                         ? (uintptr_t)raw_page : 4096u;
    uintptr_t mask = ~(page - 1u);

    /* Phase 2: filter strictly to mapped pages whose bytes EXACTLY match orig_words. */
    unsigned eligible_count = 0u;
    unsigned anomalies = 0u;
    unsigned failed = 0u;
    for (unsigned i = 0; i < cand_count; ++i) {
        struct ld_reheal_candidate *c = &g_reheal_cands[i];
        size_t byte_len = (size_t)c->n_words * 4u;
        uintptr_t page_start = c->site & mask;
        uintptr_t page_end = (c->site + byte_len + page - 1u) & mask;
        size_t span = (size_t)(page_end - page_start);
        if (msync((void *)page_start, span, MS_ASYNC) != 0 && errno == ENOMEM) {
            ++failed;
            continue;
        }
        if (!c->_pad) {
            ++anomalies;
            continue;
        }
        const volatile uint32_t *cur = (const volatile uint32_t *)c->site;
        int match_orig = 1;
        for (uint8_t k = 0; k < c->n_words; ++k) {
            if (cur[k] != c->orig_words[k]) {
                match_orig = 0;
                break;
            }
        }
        if (!match_orig) {
            ++anomalies;
            continue;
        }
        if (eligible_count != i) {
            g_reheal_cands[eligible_count] = *c;
        }
        ++eligible_count;
    }

    if (eligible_count == 0u) {
        ld_blog("OS4 auto-rehook (%s): no eligible sites (cand=%u anomalies=%u failed=%u)",
                reason ? reason : "check", cand_count, anomalies, failed);
        if (out_failed) *out_failed = failed;
        pthread_mutex_unlock(&g_reheal_lock);
        return 0u;
    }

    /* Phase 3: install free realtime signal & quiesce peer threads. */
    int sig = ld_ensure_quiesce_signal();
    if (sig <= 0) {
        ld_blog("OS4 auto-rehook (%s): no free realtime signal; failing closed",
                reason ? reason : "check");
        if (out_failed) *out_failed = failed + eligible_count;
        pthread_mutex_unlock(&g_reheal_lock);
        return 0u;
    }

    pid_t pid = getpid();
    pid_t self_tid = ld_reheal_gettid();
    pid_t tids[LD_QUIESCE_MAX_THREADS];
    unsigned n_tids = ld_enumerate_peer_tids(self_tid, tids, LD_QUIESCE_MAX_THREADS);

    __atomic_store_n(&g_quiesce_pc_count, 0u, __ATOMIC_RELAXED);
    __atomic_store_n(&g_quiesce_parked, 0u, __ATOMIC_RELAXED);
    __atomic_store_n(&g_quiesce_active, 1, __ATOMIC_RELEASE);

    unsigned sent = 0u;
    for (unsigned i = 0; i < n_tids; ++i) {
        if (syscall(__NR_tgkill, pid, tids[i], sig) == 0) {
            ++sent;
        } else if (errno != ESRCH) {
            /* Unexpected tgkill failure; abort cleanly below. */
            sent = n_tids + 1u;
            break;
        }
    }

    int parked_ok = (sent == 0u) ? 1 : (sent <= n_tids && ld_reheal_wait_parked(sent, 500u));
    if (!parked_ok) {
        unsigned got = __atomic_load_n(&g_quiesce_parked, __ATOMIC_ACQUIRE);
        __atomic_store_n(&g_quiesce_active, 0, __ATOMIC_RELEASE);
        (void)syscall(__NR_futex, &g_quiesce_active, FUTEX_WAKE_PRIVATE, INT_MAX, NULL, NULL, 0);
        ld_reheal_wait_released();
        ld_blog("OS4 auto-rehook (%s): quiesce timeout (%u/%u parked); will retry",
                reason ? reason : "check", got, sent);
        if (out_failed) *out_failed = failed;
        pthread_mutex_unlock(&g_reheal_lock);
        return 0u;
    }

    /* Phase 4: all peer threads parked. NO malloc, NO stdio, NO mutexes. */
    unsigned pc_n = __atomic_load_n(&g_quiesce_pc_count, __ATOMIC_ACQUIRE);
    if (pc_n > LD_QUIESCE_MAX_THREADS) pc_n = LD_QUIESCE_MAX_THREADS;

    unsigned healed = 0u;
    unsigned skipped_pc = 0u;
    for (unsigned i = 0; i < eligible_count; ++i) {
        struct ld_reheal_candidate *c = &g_reheal_cands[i];
        uintptr_t site = c->site;
        uint8_t n = c->n_words;
        size_t byte_len = (size_t)n * 4u;
        uintptr_t guard_lo = (site >= 16u) ? (site - 16u) : 0u;
        uintptr_t guard_hi = site + byte_len + 16u;

        int pc_conflict = 0;
        for (unsigned j = 0; j < pc_n; ++j) {
            uintptr_t pc = g_quiesce_pcs[j];
            if (pc >= guard_lo && pc < guard_hi) {
                pc_conflict = 1;
                break;
            }
        }
        if (pc_conflict) {
            ++skipped_pc;
            continue;
        }

        const volatile uint32_t *cur = (const volatile uint32_t *)site;
        int match_orig = 1;
        for (uint8_t k = 0; k < n; ++k) {
            if (cur[k] != c->orig_words[k]) {
                match_orig = 0;
                break;
            }
        }
        if (!match_orig) {
            ++anomalies;
            continue;
        }

        uintptr_t page_start = site & mask;
        uintptr_t page_end = (site + byte_len + page - 1u) & mask;
        size_t span = (size_t)(page_end - page_start);
        if (mprotect((void *)page_start, span, PROT_READ | PROT_WRITE | PROT_EXEC) != 0 &&
            mprotect((void *)page_start, span, PROT_READ | PROT_WRITE) != 0) {
            ++failed;
            continue;
        }
        for (int k = (int)n - 1; k >= 0; --k) {
            if (k == 0 && n > 1u) {
                __atomic_thread_fence(__ATOMIC_RELEASE);
            }
            __atomic_store_n((uint32_t *)(site + (uintptr_t)k * 4u),
                             c->words[k], __ATOMIC_RELAXED);
        }
        __builtin___clear_cache((char *)site, (char *)(site + byte_len));
        (void)mprotect((void *)page_start, span, PROT_READ | PROT_EXEC);
        int pin_rc;
        if (mlock((void *)page_start, span) == 0) {
            pin_rc = LD_PIN_LOCKED;
        } else if (errno == ENOMEM) {
            pin_rc = LD_PIN_UNLOCKED_ENOMEM;
        } else {
            pin_rc = LD_PIN_FAILED;
        }
        c->pin_state = ld_pin_status_to_site_state(pin_rc);
        c->healed = 1u;
        ++healed;
    }

    /* Phase 5: resume all peer threads before acquiring any lock or logging. */
    __atomic_store_n(&g_quiesce_active, 0, __ATOMIC_RELEASE);
    (void)syscall(__NR_futex, &g_quiesce_active, FUTEX_WAKE_PRIVATE, INT_MAX, NULL, NULL, 0);
    ld_reheal_wait_released();

    /* Phase 6: persist updated pin states and counters. */
    if (healed > 0u) {
        pthread_mutex_lock(&g_pin_sites_lock);
        unsigned cnt = g_pin_site_count;
        for (unsigned i = 0; i < eligible_count; ++i) {
            if (!g_reheal_cands[i].healed) continue;
            uintptr_t s = g_reheal_cands[i].site;
            for (unsigned j = 0; j < cnt; ++j) {
                if (g_pin_sites[j].site == s) {
                    g_pin_sites[j].pin_state = g_reheal_cands[i].pin_state;
                    break;
                }
            }
        }
        ld_recompute_pin_counts_locked();
        pthread_mutex_unlock(&g_pin_sites_lock);
        __atomic_fetch_add(&g_pin_rehook_count, healed, __ATOMIC_RELAXED);
    }

    unsigned cur_locked = __atomic_load_n(&g_pin_locked_count, __ATOMIC_RELAXED);
    unsigned cur_enomem = __atomic_load_n(&g_pin_enomem_count, __ATOMIC_RELAXED);
    ld_blog("OS4 auto-rehook (%s): restored %u/%u site(s) (skipped_pc=%u anomalies=%u failed=%u pin_locked=%u pin_enomem=%u)",
            reason ? reason : "check", healed, eligible_count, skipped_pc, anomalies, failed,
            cur_locked, cur_enomem);

    if (out_healed) *out_healed = healed;
    if (out_failed) *out_failed = failed;
    pthread_mutex_unlock(&g_reheal_lock);
    return healed;
}

#endif /* LD_HOOK_REHEAL_H */
