#ifndef LD_SCROLL_MOTION_CAP_H
#define LD_SCROLL_MOTION_CAP_H

/* Route B: Motion-only capture resolution cap with isolated private cache
 * namespace and guaranteed stationary full-quality cleanup.
 *
 * Exact 1383 contract:
 *  - UI state: WorkspaceGetxController (+0x3200 in [Thread+0x78]) ->
 *    PageController (+0x2b normal, +0x1c3 Rx laptop) -> positions (+0x3b, len==1)
 *    -> _PagePosition (CID 0x1af1) -> isScrollingNotifier (+0x63, CID 0x1afe, +0x27 bool)
 *    + physical alignment check (pixels +0x3f, viewport +0x43, fraction +0x87 / pctrl +0x4b|+0x53).
 *  - Transport: FlutterView.render -> Engine::Render ({tree, root}) -> ScopedFrame::Raster.
 *  - Private rate: 0x804c4420 (negative, disjoint from drawer 0x804c4402..0x804c440a).
 *  - Preferred hybrid: stock prelookups (qP/TryGet) stay untouched so valid full-res hits
 *    are reused free; only Acquire misses enter the private motion-cap transaction.
 *  - Cleanup: stationary root ingress (and scale change) retires owned private keys via
 *    native Remove for the exact matching ContentContext only. SaveLayer stock rate==-1
 *    Remove mirrors invalidation to matching {id, window, r1, r2} private entries.
 */

#include <math.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define LD_SCROLL_MOTION_PRIVATE_RATE_BITS UINT32_C(0x804c4420)
#define LD_SCROLL_MOTION_SCENES 32u
#define LD_SCROLL_KEY_CAPACITY 256u

#define LD_SCROLL_POLICY_ENABLED (UINT64_C(1) << 32)
#define LD_SCROLL_DEFAULT_SCALE_BITS UINT64_C(0x3f000000) /* 0.50f */

struct ld_scroll_scene_entry {
    uintptr_t tree, root;
    uint64_t generation;
    uint8_t scrolling;
};

struct ld_scroll_key_record {
    void *ctx; /* identity only; never dereferenced unless equal to current root ctx */
    struct ld_drawer_parent_key key;
    uint32_t scale_bits;
};

struct ld_scroll_motion_tx {
    struct ld_drawer_parent_key key;
    void *filter, *canvas, *ctx;
    unsigned index, active, prior_valid;
    int32_t original_rate;
    float cap_scale;
    uint32_t cap_scale_bits;
};

static uint64_t g_ld_scroll_sampling_policy; /* 0 until first config publication */
static int g_ld_scroll_motion_native_ready __attribute__((unused));
static int g_ld_scroll_motion_ui_ready __attribute__((unused));
static uint64_t g_ld_scroll_scene_serial;
static struct ld_scroll_scene_entry g_ld_scroll_scenes[LD_SCROLL_MOTION_SCENES];
static pthread_mutex_t g_ld_scroll_scene_lock = PTHREAD_MUTEX_INITIALIZER;

static __thread int g_tls_scroll_pending_valid __attribute__((unused));
static __thread uint8_t g_tls_scroll_pending_state __attribute__((unused));
static __thread int g_tls_scroll_pending_raster_valid __attribute__((unused));
static __thread int g_tls_scroll_pending_raster_active __attribute__((unused));
static __thread int g_tls_scroll_motion_active;

static __thread struct {
    struct ld_scroll_key_record records[LD_SCROLL_KEY_CAPACITY];
    unsigned count;
    unsigned disabled;
    struct ld_scroll_motion_tx *tx;
} g_tls_scroll_keys;

static inline uint32_t ld_scroll_float_bits(float v) {
    uint32_t b = 0;
    memcpy(&b, &v, sizeof b);
    return b;
}

static inline float ld_scroll_bits_float(uint32_t b) {
    float v = 0.0f;
    memcpy(&v, &b, sizeof v);
    return v;
}

static inline uint64_t ld_scroll_sampling_pack(int enabled, double scale) {
    if (!(scale >= 0.25 && scale <= 1.0)) scale = 0.50;
    float f = (float)scale;
    return (uint64_t)ld_scroll_float_bits(f) | (enabled ? LD_SCROLL_POLICY_ENABLED : 0u);
}

static inline void ld_scroll_sampling_publish(int enabled, double scale) {
    __atomic_store_n(&g_ld_scroll_sampling_policy,
                     ld_scroll_sampling_pack(enabled, scale), __ATOMIC_RELEASE);
}

static inline void ld_scroll_sampling_initialize(int enabled, double scale) {
    uint64_t expected = 0;
    __atomic_compare_exchange_n(&g_ld_scroll_sampling_policy, &expected,
                                ld_scroll_sampling_pack(enabled, scale),
                                0, __ATOMIC_RELEASE, __ATOMIC_RELAXED);
}

static inline uint64_t ld_scroll_sampling_snapshot(void) {
    uint64_t p = __atomic_load_n(&g_ld_scroll_sampling_policy, __ATOMIC_ACQUIRE);
    return p ? p : (LD_SCROLL_POLICY_ENABLED | LD_SCROLL_DEFAULT_SCALE_BITS);
}

static inline float ld_scroll_sampling_scale(uint64_t scroll_policy) {
    float f = ld_scroll_bits_float((uint32_t)scroll_policy);
    return (f >= 0.25f && f <= 1.0f) ? f : 0.50f;
}

/* Returns 1 iff motion cap should lower Compose scale below normal effective scale. */
static inline int ld_scroll_sampling_effective_cap(uint64_t sampling_policy,
                                                   uint64_t scroll_policy,
                                                   float *out_cap) {
    if (!(scroll_policy & LD_SCROLL_POLICY_ENABLED)) return 0;
    if (!(sampling_policy & LD_SAMPLING_OVERRIDE_ENABLED)) return 0;
    float normal_scale = ld_glass_sampling_target(sampling_policy);
    if (!(normal_scale >= 0.25f && normal_scale <= 1.0f)) normal_scale = 1.0f;
    float cap = ld_scroll_sampling_scale(scroll_policy);
    if (cap >= 1.0f || !(cap < normal_scale - 0.001f)) return 0;
    if (out_cap) *out_cap = cap;
    return 1;
}

/* Returns 1 iff motion cap targets <= 0.25x so stock PassBlurState (rate=0)
 * matches the requested scroll resolution without per-element EndPass/Compose. */
static inline int ld_scroll_sampling_use_shared_cache(uint64_t sampling_policy,
                                                      uint64_t scroll_policy) {
    float cap = 1.0f;
    return ld_scroll_sampling_effective_cap(sampling_policy, scroll_policy, &cap) &&
           cap <= 0.251f;
}

static inline int ld_scroll_motion_shared_eligible(uint64_t sampling_policy) {
    if (!g_tls_scroll_motion_active) return 0;
    return ld_scroll_sampling_use_shared_cache(sampling_policy, ld_scroll_sampling_snapshot());
}

/* ---- Bounded scene transport (UI thread -> Engine::Render -> ScopedFrame::Raster) ---- */

static inline int ld_scroll_scene_store(uintptr_t tree, uintptr_t root, uint8_t scrolling) {
    if (!tree) return 0;
    uint64_t gen = 0;
    if (root) {
        gen = __atomic_add_fetch(&g_ld_scroll_scene_serial, 1u, __ATOMIC_RELAXED);
        if (!gen) gen = __atomic_add_fetch(&g_ld_scroll_scene_serial, 1u, __ATOMIC_RELAXED);
    }
    pthread_mutex_lock(&g_ld_scroll_scene_lock);
    unsigned empty = LD_SCROLL_MOTION_SCENES, oldest = 0;
    for (unsigned i = 0; i < LD_SCROLL_MOTION_SCENES; i++) {
        struct ld_scroll_scene_entry *e = &g_ld_scroll_scenes[i];
        if (e->tree == tree) memset(e, 0, sizeof *e);
        if (!e->tree) {
            if (empty == LD_SCROLL_MOTION_SCENES) empty = i;
        } else if (e->generation < g_ld_scroll_scenes[oldest].generation) {
            oldest = i;
        }
    }
    if (root) {
        struct ld_scroll_scene_entry *e = &g_ld_scroll_scenes[empty < LD_SCROLL_MOTION_SCENES ? empty : oldest];
        e->tree = tree;
        e->root = root;
        e->generation = gen;
        e->scrolling = scrolling ? 1u : 0u;
    }
    pthread_mutex_unlock(&g_ld_scroll_scene_lock);
    return root != 0;
}

static inline int ld_scroll_scene_lookup(uintptr_t tree, uintptr_t root, uint8_t *out_scrolling) {
    if (!tree || !root || !out_scrolling) return 0;
    int found = 0;
    pthread_mutex_lock(&g_ld_scroll_scene_lock);
    for (unsigned i = 0; i < LD_SCROLL_MOTION_SCENES; i++) {
        if (g_ld_scroll_scenes[i].tree == tree && g_ld_scroll_scenes[i].root == root) {
            *out_scrolling = g_ld_scroll_scenes[i].scrolling;
            found = 1;
            break;
        }
    }
    pthread_mutex_unlock(&g_ld_scroll_scene_lock);
    return found;
}

/* ---- Private key lifecycle & invalidation mirroring (Raster thread only) ---- */

static inline int ld_scroll_key_fields_match(const struct ld_drawer_parent_key *a,
                                             const struct ld_drawer_parent_key *b) {
    return a->id == b->id && a->window == b->window && a->r1 == b->r1 && a->r2 == b->r2;
}

static inline int ld_scroll_key_equal(const struct ld_drawer_parent_key *a,
                                      const struct ld_drawer_parent_key *b) {
    return a->rate == b->rate && ld_scroll_key_fields_match(a, b);
}

static inline void ld_scroll_motion_retire_context(void *ctx,
                                                   ld_drawer_parent_remove_fn orig_remove,
                                                   int only_mismatched_scale,
                                                   uint32_t expected_scale_bits) {
    if (!ctx || !orig_remove || g_tls_scroll_keys.tx || !g_tls_scroll_keys.count) return;
    unsigned keep = 0, removed = 0;
    for (unsigned i = 0; i < g_tls_scroll_keys.count; i++) {
        struct ld_scroll_key_record *r = &g_tls_scroll_keys.records[i];
        int match_ctx = (r->ctx == ctx);
        int retire = match_ctx && (!only_mismatched_scale || r->scale_bits != expected_scale_bits);
        if (retire) {
            orig_remove((uint8_t *)ctx + 872u, &r->key);
            removed++;
        } else {
            if (keep != i) g_tls_scroll_keys.records[keep] = *r;
            keep++;
        }
    }
    g_tls_scroll_keys.count = keep;
#ifndef LD_SCROLL_MOTION_CAP_HOST_TEST
    if (removed && __atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED)) {
        static unsigned retire_logs;
        if (retire_logs < 32u) {
            retire_logs++;
            ld_blog("scroll cap retired %u private keys (remaining=%u scale_mismatch=%d)",
                    removed, keep, only_mismatched_scale);
        }
    }
#else
    (void)removed;
#endif
}

/* Mirror stock SaveLayer/Query rate==-1 invalidations to matching private entries.
 * Never recurse into the Remove hook; never evict an active in-flight transaction. */
static inline void ld_scroll_motion_mirror_remove(void *cache,
                                                  const struct ld_drawer_parent_key *key,
                                                  ld_drawer_parent_remove_fn orig_remove) {
    if (!cache || !key || !orig_remove || key->rate != -1 || !g_tls_scroll_keys.count) return;
    const struct ld_scroll_motion_tx *tx = g_tls_scroll_keys.tx;
    unsigned keep = 0, removed = 0;
    for (unsigned i = 0; i < g_tls_scroll_keys.count; i++) {
        struct ld_scroll_key_record *r = &g_tls_scroll_keys.records[i];
        int same_cache = ((uint8_t *)r->ctx + 872u == (uint8_t *)cache);
        int in_flight = tx && tx->active && tx->ctx == r->ctx &&
                        ld_scroll_key_fields_match(&tx->key, &r->key);
        if (same_cache && !in_flight && ld_scroll_key_fields_match(key, &r->key)) {
            orig_remove(cache, &r->key);
            removed++;
        } else {
            if (keep != i) g_tls_scroll_keys.records[keep] = *r;
            keep++;
        }
    }
    g_tls_scroll_keys.count = keep;
#ifndef LD_SCROLL_MOTION_CAP_HOST_TEST
    if (removed && __atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED)) {
        static unsigned mlogs;
        if (mlogs < 8u) {
            mlogs++;
            ld_blog("scroll cap mirror_remove id=%lu rem=%u", (unsigned long)key->id, removed);
        }
    }
#else
    (void)removed;
#endif
}

static inline int ld_scroll_motion_key_before(void *canvas, void *filter,
                                              uintptr_t id, uintptr_t optional_engaged,
                                              float cap_scale,
                                              struct ld_scroll_motion_tx *tx) {
    if (!tx || tx->active || g_tls_scroll_keys.tx || g_tls_scroll_keys.disabled ||
        !canvas || !filter || !(cap_scale >= 0.25f && cap_scale < 1.0f)) return 0;
    void *ctx = NULL;
    memcpy(&ctx, canvas, sizeof ctx);
    if ((uintptr_t)ctx < 4096u || ((uintptr_t)ctx & 7u)) return 0;

    int32_t rate = 0;
    float r1 = 0.0f, r2 = 0.0f;
    uint8_t window = *((const uint8_t *)filter + 0x38u);
    memcpy(&rate, (const uint8_t *)filter + 0x34u, 4);
    memcpy(&r1, (const uint8_t *)filter + 0x28u, 4);
    memcpy(&r2, (const uint8_t *)filter + 0x2cu, 4);
    if (rate != -1 || window > 1u || !isfinite(r1) || !isfinite(r2)) {
#ifndef LD_SCROLL_MOTION_CAP_HOST_TEST
        if (__atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED)) {
            static unsigned slogs;
            if (slogs < 4u) {
                slogs++;
                ld_blog("scroll cap acq_before skip reason=filter rate=%d win=%u", rate, window);
            }
        }
#endif
        return 0;
    }

    uint32_t bits = LD_SCROLL_MOTION_PRIVATE_RATE_BITS;
    struct ld_drawer_parent_key key = {
        .id = (optional_engaged & 1u) ? id : 0u,
        .window = window,
        .r1 = (int32_t)roundf(fminf(fmaxf(r1, 0.0f), 1000.0f)),
        .r2 = (int32_t)roundf(fminf(fmaxf(r2, 0.0f), 1000.0f)),
    };
    memcpy(&key.rate, &bits, 4);

    uint32_t scale_bits = ld_scroll_float_bits(cap_scale);
    unsigned idx;
    for (idx = 0; idx < g_tls_scroll_keys.count; idx++) {
        const struct ld_scroll_key_record *r = &g_tls_scroll_keys.records[idx];
        if (r->ctx == ctx && ld_scroll_key_equal(&key, &r->key)) break;
    }
    unsigned fresh = (idx == g_tls_scroll_keys.count);
    if (fresh) {
        if (idx >= LD_SCROLL_KEY_CAPACITY) {
#ifndef LD_SCROLL_MOTION_CAP_HOST_TEST
            if (__atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED)) {
                static unsigned clogs;
                if (clogs < 4u) {
                    clogs++;
                    ld_blog("scroll cap acq_before skip reason=full rate=%d", rate);
                }
            }
#endif
            return 0;
        }
        g_tls_scroll_keys.records[idx] = (struct ld_scroll_key_record){
            .ctx = ctx, .key = key, .scale_bits = scale_bits
        };
        g_tls_scroll_keys.count++;
    } else {
        /* Refuse reusing an entry stamped with a different scale; wait for root-ingress retire. */
        if (g_tls_scroll_keys.records[idx].scale_bits != scale_bits) {
#ifndef LD_SCROLL_MOTION_CAP_HOST_TEST
            if (__atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED)) {
                static unsigned mlogs;
                if (mlogs < 4u) {
                    mlogs++;
                    ld_blog("scroll cap acq_before skip reason=scale_mismatch rate=%d", rate);
                }
            }
#endif
            return 0;
        }
    }

    *tx = (struct ld_scroll_motion_tx){
        .key = key,
        .filter = filter,
        .canvas = canvas,
        .ctx = ctx,
        .index = idx,
        .active = 1,
        .prior_valid = !fresh,
        .original_rate = rate,
        .cap_scale = cap_scale,
        .cap_scale_bits = scale_bits,
    };
    g_tls_scroll_keys.tx = tx;
    memcpy((uint8_t *)filter + 0x34u, &bits, 4);
#ifndef LD_SCROLL_MOTION_CAP_HOST_TEST
    if (__atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED)) {
        static unsigned ok_logs;
        if (ok_logs < 8u) {
            ok_logs++;
            ld_blog("scroll cap acq_before ok id=%lu win=%u r1=%d r2=%d cap=%.2f count=%u",
                    (unsigned long)key.id, key.window, key.r1, key.r2, (double)cap_scale, g_tls_scroll_keys.count);
        }
    }
#endif
    return 1;
}

/* Always restores original_rate on filter+0x34u. Returns:
 *   1 = private motion-cap call succeeded and key matched
 *  -1 = mismatch or failure; caller should retry once with original restored filter */
static inline int ld_scroll_motion_key_after(struct ld_scroll_motion_tx *tx,
                                             bool ok, const void *result) {
    if (!tx || !tx->active) return 0;
    memcpy((uint8_t *)tx->filter + 0x34u, &tx->original_rate, 4);
    tx->active = 0;
    if (g_tls_scroll_keys.tx != tx) {
        g_tls_scroll_keys.disabled = 1;
#ifndef LD_SCROLL_MOTION_CAP_HOST_TEST
        ld_blog("scroll cap disabled: tx pointer mismatch");
#endif
        return -1;
    }
    g_tls_scroll_keys.tx = NULL;
    if (!ok || !result) return -1;
    struct ld_drawer_parent_key returned;
    memcpy(&returned, (const uint8_t *)result + 88u, sizeof returned);
    if (!ld_scroll_key_equal(&tx->key, &returned)) {
        g_tls_scroll_keys.disabled = 1;
#ifndef LD_SCROLL_MOTION_CAP_HOST_TEST
        ld_blog("scroll cap disabled: key mismatch ok=%d exp=(id=%lu,w=%u,r1=%d,r2=%d,rate=0x%x) ret=(id=%lu,w=%u,r1=%d,r2=%d,rate=0x%x)",
                (int)ok, (unsigned long)tx->key.id, tx->key.window, tx->key.r1, tx->key.r2, (unsigned)tx->key.rate,
                (unsigned long)returned.id, returned.window, returned.r1, returned.r2, (unsigned)returned.rate);
#endif
        return -1;
    }
#ifndef LD_SCROLL_MOTION_CAP_HOST_TEST
    if (__atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED)) {
        static unsigned after_logs;
        if (after_logs < 8u) {
            after_logs++;
            ld_blog("scroll cap acq_after ok=1 id=%lu", (unsigned long)tx->key.id);
        }
    }
#endif
    return 1;
}

static inline float ld_scroll_motion_compose_cap(float current_scale) {
    const struct ld_scroll_motion_tx *tx = g_tls_scroll_keys.tx;
    if (!tx || !tx->active) return current_scale;
    float next = current_scale > tx->cap_scale ? tx->cap_scale : current_scale;
#ifndef LD_SCROLL_MOTION_CAP_HOST_TEST
    if (next < current_scale && __atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED)) {
        static unsigned cap_logs;
        if (cap_logs < 8u) {
            cap_logs++;
            ld_blog("scroll cap compose %.3f -> %.3f", (double)current_scale, (double)next);
        }
    }
#endif
    return next;
}

/* Hook wrapper installed on MiGlassCache::Remove@0xd63cd0 after SHA-256 attestation. */
static ld_drawer_parent_remove_fn g_orig_scroll_cache_remove;
static inline void ld_scroll_cache_remove_hook(void *cache, const struct ld_drawer_parent_key *key) {
    if (g_orig_scroll_cache_remove) {
        ld_scroll_motion_mirror_remove(cache, key, g_orig_scroll_cache_remove);
        g_orig_scroll_cache_remove(cache, key);
    }
}

static inline void ld_scroll_motion_root_ingress(void *ctx) {
    if (!ctx || !g_orig_scroll_cache_remove || !g_tls_scroll_keys.count) return;
    if (!g_tls_scroll_motion_active) {
        ld_scroll_motion_retire_context(ctx, g_orig_scroll_cache_remove, 0, 0);
        return;
    }
    uint64_t sp = ld_scroll_sampling_snapshot();
    uint64_t gp = ld_glass_sampling_effective_snapshot();
    float cap = 1.0f;
    if (!ld_scroll_sampling_effective_cap(gp, sp, &cap)) {
        ld_scroll_motion_retire_context(ctx, g_orig_scroll_cache_remove, 0, 0);
    } else {
        ld_scroll_motion_retire_context(ctx, g_orig_scroll_cache_remove, 1, ld_scroll_float_bits(cap));
    }
}

static inline int ld_scroll_motion_root_enter(void *ctx) {
    int prev = g_tls_scroll_motion_active;
    int active = g_tls_scroll_pending_raster_valid ? g_tls_scroll_pending_raster_active : 0;
    g_tls_scroll_pending_raster_valid = 0;
    g_tls_scroll_pending_raster_active = 0;
    g_tls_scroll_motion_active = active;
    ld_scroll_motion_root_ingress(ctx);
    return prev;
}

static inline void ld_scroll_motion_root_exit(int prev) {
    g_tls_scroll_motion_active = prev;
}

#ifndef LD_SCROLL_MOTION_CAP_HOST_TEST
/* ---- Synchronous UI reader (called from FlutterView.render pre observer) ---- */

static inline int ld_scroll_motion_read_ui(const struct ld_dart_context *c) {
    if (!c || !__atomic_load_n(&g_ld_scroll_motion_native_ready, __ATOMIC_ACQUIRE)) return 0;
    uint64_t sp = ld_scroll_sampling_snapshot();
    if (!(sp & LD_SCROLL_POLICY_ENABLED)) return 0;
    uint64_t gp = ld_glass_sampling_effective_snapshot();
    if (!ld_scroll_sampling_effective_cap(gp, sp, NULL)) return 0;

    const struct ld_preview_heap h = {
        .base = c->x[28] << 32,
        .null_obj = c->x[22],
        .read = ld_read_heap
    };
    uintptr_t fields = 0, ws = 0, pctrl = 0, arr = 0, pos = 0, noti = 0;
    unsigned pn = 0, pos_cid = 0, noti_cid = 0;
    int scrolling = -1, state = 0, stage = 0, vis = -1;
    uintptr_t raw_ws = 0;

    if (h.read(c->x[26] + 0x78u, &fields, 8) && fields && !(fields & 7u)) {
        stage = 1;
        (void)h.read(fields + 0x3200u, &raw_ws, 8);
        ws = ld_ws_motion_static(&h, fields, 0x3200u);
        if (ws) {
            stage = 2;
            /* Mirror WorkspaceGetxController.getPageController@0xa3a744:
             * vis = ([ws+0x2f or fields+0x4ca0]+0x2b)->+0x13;
             * vis==true -> ws+0x2b, vis==false -> (ws+0x1c3)->+0x13. */
            uintptr_t mode_ctrl = ld_preview_source_ref(&h, ws, 0x2fu);
            if (!mode_ctrl) mode_ctrl = ld_ws_motion_static(&h, fields, 0x4ca0u);
            int vis_val = 0;
            int have_vis = ld_ws_motion_bool(&h, ld_preview_source_ref(&h, mode_ctrl, 0x2bu), 0x13u, &vis_val);
            if (have_vis) vis = vis_val;
            if (!have_vis && ld_glass_phone_sampling_profile()) return 0;
            if (have_vis && vis_val) {
                pctrl = ld_preview_source_ref(&h, ws, 0x2bu);
            } else {
                uintptr_t rx = ld_preview_source_ref(&h, ws, 0x1c3u);
                pctrl = ld_preview_source_ref(&h, rx, 0x13u);
            }
            struct ld_preview_array_probe lp = {0};
            if (ld_preview_source_array(&h, ld_preview_source_ref(&h, pctrl, 0x3bu), &arr, &pn, &lp) && pn == 1u) {
                stage = 3;
                pos = ld_preview_source_ref(&h, arr, 0xfu);
                noti = ld_preview_source_ref(&h, pos, 0x63u);
                pos_cid = ld_preview_source_cid(&h, pos);
                noti_cid = ld_preview_source_cid(&h, noti);
                if (pos_cid == 0x1af1u && noti_cid == 0x1afeu &&
                    ld_ws_motion_bool(&h, noti, 0x27u, &scrolling)) {
                    stage = 4;
                    if (!scrolling) {
                        state = 0;
                    } else {
                        double px = 0.0, vp = 0.0, fr = 0.0;
                        int have_fr = h.read(pos + 0x87u, &fr, 8) && isfinite(fr) && fr > 0.0;
                        if (!have_fr && pctrl) {
                            unsigned pc_cid = ld_preview_source_cid(&h, pctrl);
                            unsigned fr_off = (pc_cid == 0x1ad4u) ? 0x4bu : 0x53u;
                            have_fr = h.read(pctrl + fr_off, &fr, 8) && isfinite(fr) && fr > 0.0;
                        }
                        if (ld_ws_motion_double(&h, ld_preview_source_ref(&h, pos, 0x3fu), &px) &&
                            ld_ws_motion_double(&h, ld_preview_source_ref(&h, pos, 0x43u), &vp) &&
                            have_fr && vp > 0.0) {
                            double mn = 0.0, mx = 0.0;
                            if (ld_ws_motion_double(&h, ld_preview_source_ref(&h, pos, 0x2fu), &mn) &&
                                ld_ws_motion_double(&h, ld_preview_source_ref(&h, pos, 0x33u), &mx) &&
                                (px < mn - 0.05 || px > mx + 0.05)) {
                                state = 1;
                            } else {
                                state = ld_ws_glass_page_moving(px, vp, fr) ? 1 : 0;
                            }
                        } else {
                            /* Could not prove physical alignment; fail closed to stationary. */
                            state = 0;
                        }
                    }
                }
            }
        }
    }

    if (__atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED)) {
        static int last_state = -1;
        static unsigned state_logs;
        static int64_t last_fail_ms;
        if (stage < 4) {
            struct timespec now = {0, 0};
            if (clock_gettime(CLOCK_MONOTONIC, &now) == 0) {
                int64_t ms = (int64_t)now.tv_sec * 1000LL + now.tv_nsec / 1000000LL;
                if (ms - last_fail_ms >= 500LL) {
                    last_fail_ms = ms;
                    ld_blog("scroll cap UI reader stage=%d vis=%d raw_ws=0x%lx ws=0x%lx pctrl=0x%lx pn=%u pos_cid=0x%x noti_cid=0x%x",
                            stage, vis, (unsigned long)raw_ws, (unsigned long)ws, (unsigned long)pctrl, pn, pos_cid, noti_cid);
                }
            }
        } else if (state != last_state && state_logs < 32u) {
            last_state = state;
            state_logs++;
            ld_blog("scroll cap UI state=%d (scrolling=%d)", state, scrolling);
        }
    }
    return state;
}

static inline void ld_scroll_motion_ui_pre(struct ld_ws_ctx *w) {
    g_tls_scroll_pending_valid = 0;
    g_tls_scroll_pending_state = 0;
    if (!w || !__atomic_load_n(&g_ld_scroll_motion_native_ready, __ATOMIC_ACQUIRE)) return;
    struct ld_dart_context c = {0};
    memcpy(c.x, w->x, sizeof c.x);
    uint64_t fpsr = 0;
#if defined(__aarch64__)
    __asm__ volatile("mrs %0,fpsr" : "=r"(fpsr));
#endif
    int s = ld_scroll_motion_read_ui(&c);
#if defined(__aarch64__)
    __asm__ volatile("msr fpsr,%0" :: "r"(fpsr));
#else
    (void)fpsr;
#endif
    g_tls_scroll_pending_state = s ? 1u : 0u;
    g_tls_scroll_pending_valid = 1;
}

static inline void ld_scroll_motion_ui_post(void) {
    g_tls_scroll_pending_valid = 0;
    g_tls_scroll_pending_state = 0;
}
#endif /* !LD_SCROLL_MOTION_CAP_HOST_TEST */
#endif /* LD_SCROLL_MOTION_CAP_H */
