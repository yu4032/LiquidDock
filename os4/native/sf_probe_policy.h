#ifndef LD_SF_PROBE_POLICY_H
#define LD_SF_PROBE_POLICY_H
#include <stdbool.h>
#include <stdint.h>
#include <math.h>

#define LD_SF_PROBE_CAPACITY 256u
#define LD_SF_PROBE_WINDOW_MS 120000u
#define LD_SF_PROBE_ACTIVE_MS 30000u
struct ld_sf_probe_budget { unsigned reserved; uint64_t arm_ms, start_ms; };
struct ld_sf_probe_rect { double left, top, right, bottom; };

/* Arm once, after all diagnostic observers installed. The absolute deadline
 * starts now; the shorter sampling window begins at the first event. */
static inline void ld_sf_probe_arm(struct ld_sf_probe_budget *b, uint64_t ms) {
    __atomic_store_n(&b->reserved, 0u, __ATOMIC_RELAXED);
    __atomic_store_n(&b->start_ms, 0, __ATOMIC_RELAXED);
    __atomic_store_n(&b->arm_ms, ms, __ATOMIC_RELEASE);
}
static inline void ld_sf_probe_disarm(struct ld_sf_probe_budget *b) {
    __atomic_store_n(&b->arm_ms, 0, __ATOMIC_RELEASE);
}
static inline bool ld_sf_probe_expired(struct ld_sf_probe_budget *b, uint64_t ms) {
    uint64_t arm = __atomic_load_n(&b->arm_ms, __ATOMIC_ACQUIRE);
    uint64_t start = __atomic_load_n(&b->start_ms, __ATOMIC_ACQUIRE);
    return !arm || ms < arm || ms-arm>=LD_SF_PROBE_WINDOW_MS ||
           (start && ms >= start && ms-start>=LD_SF_PROBE_ACTIVE_MS);
}
static inline bool ld_sf_probe_reserve(struct ld_sf_probe_budget *b, uint64_t ms, unsigned *slot) {
    if (ld_sf_probe_expired(b, ms)) return false;
    uint64_t start=0;
    (void)__atomic_compare_exchange_n(&b->start_ms,&start,ms,false,__ATOMIC_RELEASE,__ATOMIC_RELAXED);
    if (ld_sf_probe_expired(b,ms)) return false;
    unsigned n = __atomic_load_n(&b->reserved, __ATOMIC_RELAXED);
    while (n < LD_SF_PROBE_CAPACITY) {
        if (__atomic_compare_exchange_n(&b->reserved, &n, n + 1u, false,
                                       __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {
            *slot = n;
            return true;
        }
    }
    return false;
}
static inline bool ld_sf_probe_decode_rect(const double raw[8], struct ld_sf_probe_rect *r) {
    const double x=raw[0], y=raw[2], w=raw[4], h=raw[6];
    if (!isfinite(x) || !isfinite(y) || !isfinite(w) || !isfinite(h) || w<0 || h<0) return false;
    const struct ld_sf_probe_rect v = {x-w*.5, y-h*.5, x+w*.5, y+h*.5};
    if (!isfinite(v.left) || !isfinite(v.top) || !isfinite(v.right) || !isfinite(v.bottom)) return false;
    *r=v;
    return true;
}
#endif
