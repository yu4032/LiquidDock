#ifndef LD_PREVIEW_DIAG_POLICY_H
#define LD_PREVIEW_DIAG_POLICY_H
#include <stdint.h>
/* Saturating per-process budget, independent of redraw frequency. */
static inline int ld_preview_diag_claim(unsigned *count, int enabled, unsigned limit)
{
    if (!enabled) return 0;
    unsigned cur = __atomic_load_n(count, __ATOMIC_RELAXED);
    while (cur < limit) {
        if (__atomic_compare_exchange_n(count, &cur, cur + 1, 1,
                                        __ATOMIC_RELAXED, __ATOMIC_RELAXED))
            return 1;
    }
    return 0;
}
/* Compare IEEE-754 magnitudes as integer bits so the Dart observer never
 * executes floating-point comparisons or changes the thread's FPSR. */
static inline int ld_preview_diag_values_valid(const uint64_t values[4])
{
    for (unsigned i = 0; i < 4; ++i)
        if ((values[i] & UINT64_C(0x7fffffffffffffff)) > UINT64_C(0x40f0000000000000))
            return 0;
    return 1;
}
#endif
