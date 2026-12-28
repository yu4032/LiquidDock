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

enum {
    LD_SCROLL_MODE_OFF = 0,
    LD_SCROLL_MODE_SCROLL = 1,
    LD_SCROLL_MODE_RAMP = 2,
    LD_SCROLL_MODE_FINISHING = 3,
};

#define LD_SCROLL_RAMP_MIN_GAP 0.08f
#define LD_SCROLL_RAMP_BASE_NS UINT64_C(200000000)     /* 200ms base recovery */
#define LD_SCROLL_RAMP_EXTRA_NS UINT64_C(220000000)    /* +220ms for full 0.25->1.00 gap (420ms) */
#define LD_SCROLL_RAMP_HARD_CAP_NS UINT64_C(900000000) /* 900ms hard safety expiry */
#define LD_SCROLL_ENTRY_BASE_NS UINT64_C(60000000)     /* 60ms base entry ramp-down */
#define LD_SCROLL_ENTRY_EXTRA_NS UINT64_C(60000000)    /* +60ms for full 1.00->0.25 gap (120ms) */

enum {
    LD_SCROLL_UI_IDLE = 0,
    LD_SCROLL_UI_ACTIVE = 1,
    LD_SCROLL_UI_START_RAMP = 2,
    LD_SCROLL_UI_RAMPING = 3,
};

struct ld_scroll_ui_tracker {
    int in_scroll;
    int early_ramped;
    double peak_dist;
    double prev_dist;
};

struct ld_scroll_ramp {
    int active;
    int awaiting_final;
    uint64_t start_ns, dur_ns;
    uint64_t rf_armed_epoch;
    float from_scale, to_scale;
    unsigned steps;
    unsigned admitted_limit;
};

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
static struct ld_scroll_ramp g_ld_scroll_ramp;
static pthread_mutex_t g_ld_scroll_scene_lock = PTHREAD_MUTEX_INITIALIZER;
static struct ld_scroll_ui_tracker g_ld_scroll_ui_tracker __attribute__((unused));
static float g_ld_scroll_ui_last_scale __attribute__((unused));

static __thread int g_tls_scroll_pending_valid __attribute__((unused));
static __thread uint8_t g_tls_scroll_pending_state __attribute__((unused));
static __thread int g_tls_scroll_pending_raster_valid __attribute__((unused));
static __thread int g_tls_scroll_pending_raster_active __attribute__((unused));
static __thread int g_tls_scroll_motion_active;
static __thread float g_tls_scroll_motion_cap;
static __thread int g_tls_scroll_ramp_from_shared;
static __thread unsigned g_tls_scroll_ramp_admit_limit;
static __thread unsigned g_tls_scroll_ramp_draw_idx;
static __thread const void *g_tls_scroll_ramp_last_filter;
static __thread int g_tls_scroll_ramp_last_shared;
static __thread int g_tls_scroll_ramp_cur_deferred;
static __thread int g_tls_scroll_ramp_prev_deferred;
static __thread struct {
    int started;
    int active;
    uint64_t start_ns, dur_ns;
    float from_scale, to_scale;
    unsigned steps;
} g_tls_scroll_entry;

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
    if (g_tls_scroll_motion_active != LD_SCROLL_MODE_SCROLL) return 0;
    return ld_scroll_sampling_use_shared_cache(sampling_policy, ld_scroll_sampling_snapshot());
}

static inline int ld_scroll_motion_shared_eligible_for(uint64_t sampling_policy, const void *filter) {
    if (g_tls_scroll_motion_active == LD_SCROLL_MODE_SCROLL) {
        return ld_scroll_sampling_use_shared_cache(sampling_policy, ld_scroll_sampling_snapshot());
    }
    if ((g_tls_scroll_motion_active == LD_SCROLL_MODE_RAMP ||
         g_tls_scroll_motion_active == LD_SCROLL_MODE_FINISHING) &&
        g_tls_scroll_ramp_from_shared && g_tls_scroll_ramp_admit_limit > 0u) {
        if (!(sampling_policy & LD_SAMPLING_OVERRIDE_ENABLED)) return 0;
        if (filter && filter == g_tls_scroll_ramp_last_filter) {
            return g_tls_scroll_ramp_last_shared;
        }
        unsigned idx = g_tls_scroll_ramp_draw_idx++;
        int use_shared = (idx >= g_tls_scroll_ramp_admit_limit) ? 1 : 0;
        if (use_shared) g_tls_scroll_ramp_cur_deferred = 1;
        if (filter) {
            g_tls_scroll_ramp_last_filter = filter;
            g_tls_scroll_ramp_last_shared = use_shared;
        }
        return use_shared;
    }
    return 0;
}

/* ---- Pure-C perceptual geometric recovery ramp (no libm) ---- */

static inline double ld_scroll_ln(double x) {
    static const double ln2 = 0.69314718055994530942;
    if (!(x > 0.0) || !isfinite(x)) return 0.0;
    double k = 0.0;
    while (x > 1.4142135623730951) { x *= 0.5; k += 1.0; }
    while (x < 0.7071067811865476) { x *= 2.0; k -= 1.0; }
    double t = (x - 1.0) / (x + 1.0), t2 = t * t;
    double poly = t * (1.0 + t2 * (1.0 / 3.0 + t2 * (1.0 / 5.0 + t2 * (1.0 / 7.0 + t2 * (1.0 / 9.0)))));
    return k * ln2 + 2.0 * poly;
}

static inline double ld_scroll_exp(double x) {
    if (!isfinite(x)) return 1.0;
    if (x < -4.0) x = -4.0;
    if (x > 4.0) x = 4.0;
    double s = x * 0.5;
    double r = 1.0 + s * (1.0 + s * (0.5 + s * ((1.0 / 6.0) + s * ((1.0 / 24.0) + s * (1.0 / 120.0)))));
    return r * r;
}

static inline float ld_scroll_ramp_step_scale(float from, float to, unsigned steps,
                                              uint64_t elapsed_ns, uint64_t dur_ns) {
    if (!dur_ns || elapsed_ns >= dur_ns || steps == 0u || !(to > from) || !(from > 0.0f)) return to;
    unsigned k = (unsigned)((elapsed_ns * (uint64_t)steps) / dur_ns);
    if (k >= steps) k = steps - 1u;
    double q = (double)(k + 1u) / (double)(steps + 1u);
    double s = (double)from * ld_scroll_exp(q * ld_scroll_ln((double)to / (double)from));
    float rounded = floorf((float)s * 100.0f + 0.5f) * 0.01f;
    float lo = from + 0.02f;
    if (lo < 0.27f) lo = 0.27f;
    float hi = to - 0.02f;
    if (hi < lo) return to;
    if (rounded < lo) rounded = lo;
    if (rounded > hi) rounded = hi;
    return rounded;
}

static inline float ld_scroll_entry_step_scale(float from, float to, unsigned steps,
                                               uint64_t elapsed_ns, uint64_t dur_ns) {
    if (!dur_ns || elapsed_ns >= dur_ns || steps == 0u || !(from > to) || !(to > 0.0f)) return to;
    unsigned k = (unsigned)((elapsed_ns * (uint64_t)steps) / dur_ns);
    if (k >= steps) k = steps - 1u;
    double q = (double)(k + 1u) / (double)(steps + 1u);
    double s = (double)from * ld_scroll_exp(q * ld_scroll_ln((double)to / (double)from));
    float rounded = floorf((float)s * 100.0f + 0.5f) * 0.01f;
    float lo = to + 0.02f;
    if (lo < 0.27f) lo = 0.27f;
    float hi = from - 0.02f;
    if (hi < lo) return to;
    if (rounded < lo) rounded = lo;
    if (rounded > hi) rounded = hi;
    return rounded;
}

static inline int ld_scroll_ui_classify_motion(int scrolling_moving, int overscrolled,
                                               double dist_frac,
                                               struct ld_scroll_ui_tracker *st) {
    if (!scrolling_moving) {
        int fallback = (st->in_scroll && !st->early_ramped);
        *st = (struct ld_scroll_ui_tracker){0};
        return fallback ? LD_SCROLL_UI_START_RAMP : LD_SCROLL_UI_IDLE;
    }
    if (overscrolled) {
        st->in_scroll = 1;
        st->early_ramped = 0;
        st->peak_dist = 0.5;
        st->prev_dist = dist_frac;
        return LD_SCROLL_UI_ACTIVE;
    }
    if (st->early_ramped) {
        if (dist_frac > 0.10 || dist_frac > st->prev_dist + 0.006) {
            st->early_ramped = 0;
            st->in_scroll = 1;
            st->peak_dist = dist_frac;
            st->prev_dist = dist_frac;
            return LD_SCROLL_UI_ACTIVE;
        }
        st->prev_dist = dist_frac;
        return LD_SCROLL_UI_RAMPING;
    }
    if (dist_frac > st->peak_dist) st->peak_dist = dist_frac;
    if (st->in_scroll && st->peak_dist >= 0.18 &&
        dist_frac <= 0.06 && dist_frac <= st->prev_dist + 0.001 &&
        (st->prev_dist - dist_frac) <= 0.008) {
        st->early_ramped = 1;
        st->in_scroll = 0;
        st->prev_dist = dist_frac;
        return LD_SCROLL_UI_START_RAMP;
    }
    st->in_scroll = 1;
    st->prev_dist = dist_frac;
    return LD_SCROLL_UI_ACTIVE;
}

static inline void ld_scroll_ramp_cancel(void) {
    pthread_mutex_lock(&g_ld_scroll_scene_lock);
    g_ld_scroll_ramp.active = 0;
    g_ld_scroll_ramp.awaiting_final = 0;
    g_ld_scroll_ramp.rf_armed_epoch = 0;
    g_ld_scroll_ramp.admitted_limit = 0;
    pthread_mutex_unlock(&g_ld_scroll_scene_lock);
}

static inline int ld_scroll_ramp_arm_locked(float from_scale, float to_scale,
                                            uint64_t now_ns, uint64_t rf_epoch) {
    if (!now_ns || !isfinite(from_scale) || !isfinite(to_scale) ||
        from_scale < 0.25f || to_scale > 1.0f) return 0;
    float gap = to_scale - from_scale;
    if (gap < LD_SCROLL_RAMP_MIN_GAP) return 0;
    float frac = gap / 0.75f;
    if (frac > 1.0f) frac = 1.0f;
    uint64_t dur_ns = LD_SCROLL_RAMP_BASE_NS + (uint64_t)(frac * (float)LD_SCROLL_RAMP_EXTRA_NS);
    int si = (int)roundf(gap * 10.0f);
    if (si < 4) si = 4;
    if (si > 7) si = 7;
    unsigned steps = (unsigned)si;
    g_ld_scroll_ramp = (struct ld_scroll_ramp){
        .active = 1,
        .awaiting_final = 0,
        .start_ns = now_ns,
        .dur_ns = dur_ns,
        .rf_armed_epoch = rf_epoch,
        .from_scale = from_scale,
        .to_scale = to_scale,
        .steps = steps,
    };
#ifndef LD_SCROLL_MOTION_CAP_HOST_TEST
    if (__atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED)) {
        ld_blog("scroll ramp armed: %.2f -> %.2f steps=%u dur_ms=%llu epoch=%llu",
                (double)from_scale, (double)to_scale, steps,
                (unsigned long long)(dur_ns / UINT64_C(1000000)),
                (unsigned long long)rf_epoch);
    }
#endif
    return 1;
}

static inline int ld_scroll_ramp_arm_at(float from_scale, float to_scale, uint64_t now_ns) {
    pthread_mutex_lock(&g_ld_scroll_scene_lock);
    int armed = ld_scroll_ramp_arm_locked(from_scale, to_scale, now_ns, 0u);
    pthread_mutex_unlock(&g_ld_scroll_scene_lock);
    return armed;
}

static inline int ld_scroll_ramp_arm_rf_epoch_at(uint64_t epoch, float to_scale, uint64_t now_ns) {
    pthread_mutex_lock(&g_ld_scroll_scene_lock);
    int armed = 0;
    if (!(epoch && g_ld_scroll_ramp.rf_armed_epoch == epoch)) {
        armed = ld_scroll_ramp_arm_locked(0.25f, to_scale, now_ns, epoch);
    }
    pthread_mutex_unlock(&g_ld_scroll_scene_lock);
    return armed;
}

static inline int ld_scroll_ramp_needs_frame_at(uint64_t now_ns) {
    int need = 0;
    pthread_mutex_lock(&g_ld_scroll_scene_lock);
    if (g_ld_scroll_ramp.active) {
        if (now_ns < g_ld_scroll_ramp.start_ns) {
            need = 1;
        } else if (now_ns - g_ld_scroll_ramp.start_ns > LD_SCROLL_RAMP_HARD_CAP_NS) {
            g_ld_scroll_ramp.active = 0;
            g_ld_scroll_ramp.awaiting_final = 0;
            g_ld_scroll_ramp.admitted_limit = 0;
            need = 0;
        } else {
            need = 1;
        }
    }
    pthread_mutex_unlock(&g_ld_scroll_scene_lock);
    return need;
}

static inline unsigned ld_scroll_ramp_advance_admit(unsigned max_limit) {
    unsigned lim = 0u;
    pthread_mutex_lock(&g_ld_scroll_scene_lock);
    if (g_ld_scroll_ramp.active && g_ld_scroll_ramp.admitted_limit < max_limit) {
        g_ld_scroll_ramp.admitted_limit++;
    }
    lim = g_ld_scroll_ramp.admitted_limit;
    pthread_mutex_unlock(&g_ld_scroll_scene_lock);
    return lim;
}

static inline void ld_scroll_ramp_finish_complete(void) {
    pthread_mutex_lock(&g_ld_scroll_scene_lock);
    if (g_ld_scroll_ramp.active && g_ld_scroll_ramp.awaiting_final) {
        g_ld_scroll_ramp.active = 0;
        g_ld_scroll_ramp.awaiting_final = 0;
        g_ld_scroll_ramp.admitted_limit = 0;
    }
    pthread_mutex_unlock(&g_ld_scroll_scene_lock);
}

static inline int ld_scroll_ramp_eval_raster_ex_at(uint64_t now_ns, uint64_t gp,
                                                   float *out_cap,
                                                   int *out_from_shared,
                                                   unsigned *out_admit_limit) {
    int mode = LD_SCROLL_MODE_OFF;
    float s = 1.0f;
    int from_shared = 0;
    unsigned admit_limit = 0u;
    pthread_mutex_lock(&g_ld_scroll_scene_lock);
    if (g_ld_scroll_ramp.active) {
        if (!(gp & LD_SAMPLING_OVERRIDE_ENABLED)) {
            g_ld_scroll_ramp.active = 0;
            g_ld_scroll_ramp.awaiting_final = 0;
            g_ld_scroll_ramp.admitted_limit = 0;
        } else {
            float normal = ld_glass_sampling_target(gp);
            if (!(normal >= 0.25f && normal <= 1.0f)) normal = 1.0f;
            if (normal < g_ld_scroll_ramp.from_scale + 0.04f) {
                g_ld_scroll_ramp.active = 0;
                g_ld_scroll_ramp.awaiting_final = 0;
                g_ld_scroll_ramp.admitted_limit = 0;
            } else if (g_ld_scroll_ramp.awaiting_final) {
                mode = LD_SCROLL_MODE_FINISHING;
                from_shared = (g_ld_scroll_ramp.from_scale <= 0.251f) ? 1 : 0;
                admit_limit = g_ld_scroll_ramp.admitted_limit;
            } else {
                uint64_t elapsed = (now_ns > g_ld_scroll_ramp.start_ns)
                    ? (now_ns - g_ld_scroll_ramp.start_ns) : 0u;
                if (elapsed >= g_ld_scroll_ramp.dur_ns) {
                    /* Ramp steps complete: stagger-retire remaining private keys before OFF. */
                    g_ld_scroll_ramp.awaiting_final = 1;
                    mode = LD_SCROLL_MODE_FINISHING;
                    from_shared = (g_ld_scroll_ramp.from_scale <= 0.251f) ? 1 : 0;
                    admit_limit = g_ld_scroll_ramp.admitted_limit;
                } else {
                    s = ld_scroll_ramp_step_scale(g_ld_scroll_ramp.from_scale, normal,
                                                  g_ld_scroll_ramp.steps, elapsed,
                                                  g_ld_scroll_ramp.dur_ns);
                    if (s >= normal - 0.01f) {
                        g_ld_scroll_ramp.awaiting_final = 1;
                        mode = LD_SCROLL_MODE_FINISHING;
                    } else {
                        mode = LD_SCROLL_MODE_RAMP;
                    }
                    from_shared = (g_ld_scroll_ramp.from_scale <= 0.251f) ? 1 : 0;
                    admit_limit = g_ld_scroll_ramp.admitted_limit;
                }
            }
        }
    }
    pthread_mutex_unlock(&g_ld_scroll_scene_lock);
    if (mode == LD_SCROLL_MODE_RAMP && out_cap) *out_cap = s;
    if (out_from_shared) *out_from_shared = from_shared;
    if (out_admit_limit) *out_admit_limit = admit_limit;
    return mode;
}

static inline int ld_scroll_ramp_eval_raster_at(uint64_t now_ns, uint64_t gp, float *out_cap) {
    return ld_scroll_ramp_eval_raster_ex_at(now_ns, gp, out_cap, NULL, NULL);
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

static inline unsigned ld_scroll_motion_retire_context(void *ctx,
                                                       ld_drawer_parent_remove_fn orig_remove,
                                                       int only_mismatched_scale,
                                                       uint32_t expected_scale_bits,
                                                       unsigned max_retire,
                                                       unsigned *out_removed) {
    if (out_removed) *out_removed = 0u;
    if (!ctx || !orig_remove || !g_tls_scroll_keys.count) return 0u;
    if (g_tls_scroll_keys.tx) return g_tls_scroll_keys.count;
    unsigned keep = 0, removed = 0, remaining_for_ctx = 0;
    for (unsigned i = 0; i < g_tls_scroll_keys.count; i++) {
        struct ld_scroll_key_record *r = &g_tls_scroll_keys.records[i];
        int match_ctx = (r->ctx == ctx);
        int retire = match_ctx &&
                     (!only_mismatched_scale || r->scale_bits != expected_scale_bits) &&
                     (!max_retire || removed < max_retire);
        if (retire) {
            orig_remove((uint8_t *)ctx + 872u, &r->key);
            removed++;
        } else {
            if (keep != i) g_tls_scroll_keys.records[keep] = *r;
            keep++;
            if (match_ctx) remaining_for_ctx++;
        }
    }
    g_tls_scroll_keys.count = keep;
    if (out_removed) *out_removed = removed;
#ifndef LD_SCROLL_MOTION_CAP_HOST_TEST
    if (removed && __atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED)) {
        static unsigned retire_logs;
        if (retire_logs < 32u) {
            retire_logs++;
            ld_blog("scroll cap retired %u private keys (remaining=%u ctx_rem=%u scale_mismatch=%d max=%u)",
                    removed, keep, remaining_for_ctx, only_mismatched_scale, max_retire);
        }
    }
#endif
    return remaining_for_ctx;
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

static inline int ld_scroll_motion_key_before_mode(void *canvas, void *filter,
                                                   uintptr_t id, uintptr_t optional_engaged,
                                                   float cap_scale,
                                                   struct ld_scroll_motion_tx *tx,
                                                   int mode) {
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
        if (mode == LD_SCROLL_MODE_FINISHING) return 0;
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
        uint32_t existing_bits = g_tls_scroll_keys.records[idx].scale_bits;
        if (mode == LD_SCROLL_MODE_FINISHING ||
            (mode == LD_SCROLL_MODE_RAMP && existing_bits != scale_bits)) {
            /* Staggered retirement: reuse cached private entry instead of jumping to stationary. */
            float existing_scale = ld_scroll_bits_float(existing_bits);
            if (!(existing_scale >= 0.25f && existing_scale < 1.0f)) return 0;
            scale_bits = existing_bits;
            cap_scale = existing_scale;
        } else if (existing_bits != scale_bits) {
            /* Refuse reusing an entry stamped with a different scale; wait for root-ingress retire. */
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

static inline int ld_scroll_motion_key_before(void *canvas, void *filter,
                                              uintptr_t id, uintptr_t optional_engaged,
                                              float cap_scale,
                                              struct ld_scroll_motion_tx *tx) {
    return ld_scroll_motion_key_before_mode(canvas, filter, id, optional_engaged,
                                            cap_scale, tx, LD_SCROLL_MODE_SCROLL);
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
    if (g_tls_scroll_motion_active == LD_SCROLL_MODE_FINISHING) {
        unsigned rem = 0u, removed = 0u;
        if (ctx && g_orig_scroll_cache_remove && g_tls_scroll_keys.count) {
            rem = ld_scroll_motion_retire_context(ctx, g_orig_scroll_cache_remove, 0, 0, 1u, &removed);
        }
        if (rem == 0u) {
            if (g_tls_scroll_ramp_from_shared && removed == 0u &&
                g_tls_scroll_ramp_prev_deferred && g_tls_scroll_ramp_admit_limit < 64u) {
                g_tls_scroll_ramp_admit_limit = ld_scroll_ramp_advance_admit(64u);
            } else {
                ld_scroll_ramp_finish_complete();
            }
        }
        return;
    }
    if (g_tls_scroll_motion_active == LD_SCROLL_MODE_RAMP) {
        unsigned removed = 0u;
        if (ctx && g_orig_scroll_cache_remove && g_tls_scroll_keys.count) {
            float cap = g_tls_scroll_motion_cap;
            if (cap > 0.251f && cap < 1.0f) {
                (void)ld_scroll_motion_retire_context(ctx, g_orig_scroll_cache_remove, 1,
                                                      ld_scroll_float_bits(cap), 1u, &removed);
            } else {
                (void)ld_scroll_motion_retire_context(ctx, g_orig_scroll_cache_remove, 0, 0, 0u, &removed);
            }
        }
        if (g_tls_scroll_ramp_from_shared && removed == 0u && g_tls_scroll_ramp_admit_limit < 64u) {
            g_tls_scroll_ramp_admit_limit = ld_scroll_ramp_advance_admit(64u);
        }
        return;
    }
    if (!ctx || !g_orig_scroll_cache_remove || !g_tls_scroll_keys.count) return;
    if (g_tls_scroll_motion_active == LD_SCROLL_MODE_OFF) {
        (void)ld_scroll_motion_retire_context(ctx, g_orig_scroll_cache_remove, 0, 0, 0u, NULL);
        return;
    }
    uint64_t sp = ld_scroll_sampling_snapshot();
    uint64_t gp = ld_glass_sampling_effective_snapshot();
    float cap = 1.0f;
    if (!ld_scroll_sampling_effective_cap(gp, sp, &cap)) {
        (void)ld_scroll_motion_retire_context(ctx, g_orig_scroll_cache_remove, 0, 0, 0u, NULL);
    } else {
        (void)ld_scroll_motion_retire_context(ctx, g_orig_scroll_cache_remove, 1,
                                              ld_scroll_float_bits(cap), 0u, NULL);
    }
}

static inline int ld_scroll_motion_root_enter_at(void *ctx, uint64_t now_ns, int rf_flying) {
    int prev = g_tls_scroll_motion_active;
    int active = g_tls_scroll_pending_raster_valid ? g_tls_scroll_pending_raster_active : 0;
    g_tls_scroll_pending_raster_valid = 0;
    g_tls_scroll_pending_raster_active = 0;
    g_tls_scroll_ramp_draw_idx = 0u;
    g_tls_scroll_ramp_last_filter = NULL;
    g_tls_scroll_ramp_last_shared = 0;
    g_tls_scroll_ramp_cur_deferred = 0;
    if (active) {
        float resume_from = 0.0f;
        if (now_ns && !g_tls_scroll_entry.started) {
            float prev_rcap = 1.0f;
            int prev_rmode = ld_scroll_ramp_eval_raster_ex_at(
                now_ns, ld_glass_sampling_effective_snapshot(), &prev_rcap, NULL, NULL);
            if (prev_rmode == LD_SCROLL_MODE_RAMP && prev_rcap > 0.25f && prev_rcap < 1.0f) {
                resume_from = prev_rcap;
            }
        }
        ld_scroll_ramp_cancel();
        if (now_ns && !g_tls_scroll_entry.started) {
            g_tls_scroll_entry.started = 1;
            g_tls_scroll_entry.active = 0;
            uint64_t gp = ld_glass_sampling_effective_snapshot();
            uint64_t sp = ld_scroll_sampling_snapshot();
            float target_cap = 1.0f;
            if (ld_scroll_sampling_effective_cap(gp, sp, &target_cap)) {
                float from = resume_from > 0.0f ? resume_from : ld_glass_sampling_target(gp);
                if (!(from >= 0.25f && from <= 1.0f)) from = 1.0f;
                float gap = from - target_cap;
                if (gap >= LD_SCROLL_RAMP_MIN_GAP) {
                    float frac = gap / 0.75f;
                    if (frac > 1.0f) frac = 1.0f;
                    uint64_t dur_ns = LD_SCROLL_ENTRY_BASE_NS +
                        (uint64_t)(frac * (float)LD_SCROLL_ENTRY_EXTRA_NS);
                    int si = (int)roundf(gap * 6.5f);
                    if (si < 3) si = 3;
                    if (si > 5) si = 5;
                    g_tls_scroll_entry.active = 1;
                    g_tls_scroll_entry.start_ns = now_ns;
                    g_tls_scroll_entry.dur_ns = dur_ns;
                    g_tls_scroll_entry.from_scale = from;
                    g_tls_scroll_entry.to_scale = target_cap;
                    g_tls_scroll_entry.steps = (unsigned)si;
                }
            }
        }
        int entry_ramping = 0;
        if (g_tls_scroll_entry.active) {
            uint64_t elapsed = (now_ns > g_tls_scroll_entry.start_ns)
                ? (now_ns - g_tls_scroll_entry.start_ns) : 0u;
            if (elapsed >= g_tls_scroll_entry.dur_ns) {
                g_tls_scroll_entry.active = 0;
            } else {
                float s = ld_scroll_entry_step_scale(
                    g_tls_scroll_entry.from_scale, g_tls_scroll_entry.to_scale,
                    g_tls_scroll_entry.steps, elapsed, g_tls_scroll_entry.dur_ns);
                if (s > g_tls_scroll_entry.to_scale + 0.01f && s > 0.251f) {
                    g_tls_scroll_motion_active = LD_SCROLL_MODE_RAMP;
                    g_tls_scroll_motion_cap = s;
                    g_tls_scroll_ramp_from_shared = 0;
                    g_tls_scroll_ramp_admit_limit = 0u;
                    g_tls_scroll_ramp_prev_deferred = 0;
                    entry_ramping = 1;
                } else {
                    g_tls_scroll_entry.active = 0;
                }
            }
        }
        if (!entry_ramping) {
            g_tls_scroll_motion_active = LD_SCROLL_MODE_SCROLL;
            g_tls_scroll_motion_cap = 0.0f;
            g_tls_scroll_ramp_from_shared = 0;
            g_tls_scroll_ramp_admit_limit = 0u;
            g_tls_scroll_ramp_prev_deferred = 0;
        }
    } else if (rf_flying) {
        memset(&g_tls_scroll_entry, 0, sizeof g_tls_scroll_entry);
        ld_scroll_ramp_cancel();
        g_tls_scroll_motion_active = LD_SCROLL_MODE_OFF;
        g_tls_scroll_motion_cap = 0.0f;
        g_tls_scroll_ramp_from_shared = 0;
        g_tls_scroll_ramp_admit_limit = 0u;
        g_tls_scroll_ramp_prev_deferred = 0;
    } else {
        memset(&g_tls_scroll_entry, 0, sizeof g_tls_scroll_entry);
        float rcap = 1.0f;
        int from_shared = 0;
        unsigned admit_limit = 0u;
        int rmode = now_ns
            ? ld_scroll_ramp_eval_raster_ex_at(now_ns, ld_glass_sampling_snapshot(),
                                               &rcap, &from_shared, &admit_limit)
            : LD_SCROLL_MODE_OFF;
        if (rmode == LD_SCROLL_MODE_RAMP) {
            g_tls_scroll_motion_active = LD_SCROLL_MODE_RAMP;
            g_tls_scroll_motion_cap = rcap;
            g_tls_scroll_ramp_from_shared = from_shared;
            g_tls_scroll_ramp_admit_limit = admit_limit;
        } else if (rmode == LD_SCROLL_MODE_FINISHING) {
            g_tls_scroll_motion_active = LD_SCROLL_MODE_FINISHING;
            g_tls_scroll_motion_cap = 0.0f;
            g_tls_scroll_ramp_from_shared = from_shared;
            g_tls_scroll_ramp_admit_limit = admit_limit;
        } else {
            g_tls_scroll_motion_active = LD_SCROLL_MODE_OFF;
            g_tls_scroll_motion_cap = 0.0f;
            g_tls_scroll_ramp_from_shared = 0;
            g_tls_scroll_ramp_admit_limit = 0u;
            g_tls_scroll_ramp_prev_deferred = 0;
        }
    }
    ld_scroll_motion_root_ingress(ctx);
    return prev;
}

static inline int ld_scroll_motion_root_enter(void *ctx) {
    return ld_scroll_motion_root_enter_at(ctx, 0u, 0);
}

static inline void ld_scroll_motion_root_exit(int prev) {
    if (prev == LD_SCROLL_MODE_OFF &&
        (g_tls_scroll_motion_active == LD_SCROLL_MODE_RAMP ||
         g_tls_scroll_motion_active == LD_SCROLL_MODE_FINISHING)) {
        g_tls_scroll_ramp_prev_deferred = g_tls_scroll_ramp_cur_deferred;
    }
    g_tls_scroll_motion_active = prev;
    if (prev != LD_SCROLL_MODE_RAMP) g_tls_scroll_motion_cap = 0.0f;
    if (prev != LD_SCROLL_MODE_RAMP && prev != LD_SCROLL_MODE_FINISHING) {
        g_tls_scroll_ramp_from_shared = 0;
        g_tls_scroll_ramp_admit_limit = 0u;
    }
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
                        state = ld_scroll_ui_classify_motion(0, 0, 0.0, &g_ld_scroll_ui_tracker);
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
                            int overscrolled = 0;
                            if (ld_ws_motion_double(&h, ld_preview_source_ref(&h, pos, 0x2fu), &mn) &&
                                ld_ws_motion_double(&h, ld_preview_source_ref(&h, pos, 0x33u), &mx) &&
                                (px < mn - 0.05 || px > mx + 0.05)) {
                                overscrolled = 1;
                            }
                            double step = vp * fr;
                            double offset = px - fmax(0.0, vp * (fr - 1.0) * 0.5);
                            double dist_px = (step > 0.0 && isfinite(step) && isfinite(offset))
                                ? fabs(offset - nearbyint(offset / step) * step) : 0.0;
                            double dist_frac = (step > 0.0 && isfinite(dist_px)) ? (dist_px / step) : 0.0;
                            int moving = overscrolled || (dist_px > 0.05);
                            state = ld_scroll_ui_classify_motion(moving, overscrolled, dist_frac,
                                                                 &g_ld_scroll_ui_tracker);
                        } else {
                            /* Could not prove physical alignment; fail closed to stationary. */
                            state = ld_scroll_ui_classify_motion(0, 0, 0.0, &g_ld_scroll_ui_tracker);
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
    g_tls_scroll_pending_state = (uint8_t)s;
    g_tls_scroll_pending_valid = 1;
}

static inline void ld_scroll_motion_ui_post(void) {
    g_tls_scroll_pending_valid = 0;
    g_tls_scroll_pending_state = 0;
}
#endif /* !LD_SCROLL_MOTION_CAP_HOST_TEST */
#endif /* LD_SCROLL_MOTION_CAP_H */
