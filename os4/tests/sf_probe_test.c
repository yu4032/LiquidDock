#include "sf_probe_policy.h"
#include <assert.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>

static struct ld_sf_probe_budget budget;
static unsigned successes;
static void *reserve_many(void *unused) {
    (void)unused;
    for (unsigned i = 0; i < 1000; ++i) {
        unsigned slot;
        if (ld_sf_probe_reserve(&budget, 1000, &slot))
            __atomic_add_fetch(&successes, 1u, __ATOMIC_RELAXED);
    }
    return NULL;
}
int main(void) {
    unsigned slot;
    struct ld_sf_probe_rect rect;
    const double raw[8] = {100, 1, 200, 2, 20, 3, 40, 4};
    assert(ld_sf_probe_decode_rect(raw, &rect));
    assert(rect.left == 90 && rect.top == 180 && rect.right == 110 && rect.bottom == 220);
    double bad[8] = {100, 1, 200, 2, -20, 3, 40, 4};
    assert(!ld_sf_probe_decode_rect(bad, &rect));
    bad[4] = NAN;
    assert(!ld_sf_probe_decode_rect(bad, &rect));
    bad[4] = INFINITY;
    assert(!ld_sf_probe_decode_rect(bad, &rect));
    assert(!ld_sf_probe_reserve(&budget, 1000, &slot)); /* not armed */
    ld_sf_probe_arm(&budget, 1000);
    assert(!ld_sf_probe_reserve(&budget, 999, &slot));  /* invalid clock */
    assert(!ld_sf_probe_reserve(&budget, 1000 + LD_SF_PROBE_WINDOW_MS, &slot));
    assert(ld_sf_probe_reserve(&budget, 1000, &slot) && slot == 0);
    assert(!ld_sf_probe_reserve(&budget, 1000 + LD_SF_PROBE_ACTIVE_MS, &slot));
    pthread_t threads[4];
    for (unsigned i=0; i<4; ++i) assert(!pthread_create(&threads[i], NULL, reserve_many, NULL));
    for (unsigned i=0; i<4; ++i) assert(!pthread_join(threads[i], NULL));
    assert(successes == LD_SF_PROBE_CAPACITY - 1);
    assert(!ld_sf_probe_reserve(&budget, 1001, &slot));
    ld_sf_probe_disarm(&budget);
    assert(!ld_sf_probe_reserve(&budget, 1001, &slot));
    struct ld_sf_probe_budget delayed={0};
    ld_sf_probe_arm(&delayed, 1000);
    assert(ld_sf_probe_reserve(&delayed, 1000+LD_SF_PROBE_ACTIVE_MS+5, &slot));
    assert(!ld_sf_probe_reserve(&delayed, 1000+2*LD_SF_PROBE_ACTIVE_MS+5, &slot));
    puts("PASS: SF probe geometry and concurrent bounded budget");
}
