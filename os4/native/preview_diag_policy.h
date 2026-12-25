#ifndef LD_PREVIEW_DIAG_POLICY_H
#define LD_PREVIEW_DIAG_POLICY_H
#include <stdint.h>
#include <string.h>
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
/* Dart Smi lengths must be nonnegative, even, and small enough to be a
 * preview layout. Validate both logical length and backing array capacity. */
static inline int ld_preview_diag_index_bounds(uint32_t logical_smi, uint32_t backing_smi,
                                                int64_t index, unsigned *logical, unsigned *backing)
{
    *logical = 0;
    *backing = 0;
    if ((logical_smi & 1u) || (backing_smi & 1u) ||
        logical_smi > 256u || backing_smi > 1024u) return 0;
    *logical = logical_smi >> 1;
    *backing = backing_smi >> 1;
    return *logical <= *backing && index >= 0 && (uint64_t)index < *logical;
}
#define LD_PREVIEW_DIAG_SEEN_MAX 128u
struct ld_preview_diag_sample {
    int64_t id, sx, sy, index;
    unsigned status, length, capacity, cid;
    uint64_t values[4];
};
struct ld_preview_diag_seen {
    int valid;
    struct ld_preview_diag_sample sample;
};
static inline int ld_preview_diag_new_sample(struct ld_preview_diag_seen seen[LD_PREVIEW_DIAG_SEEN_MAX],
                                             const struct ld_preview_diag_sample *s)
{
    unsigned start = (unsigned)((uint64_t)s->id * UINT64_C(0x9e3779b1) ^
                                (uint64_t)s->index) & (LD_PREVIEW_DIAG_SEEN_MAX - 1u);
    struct ld_preview_diag_seen *slot = &seen[start];
    for (unsigned i=0; i<LD_PREVIEW_DIAG_SEEN_MAX; ++i) {
        struct ld_preview_diag_seen *e = &seen[(start+i)&(LD_PREVIEW_DIAG_SEEN_MAX-1u)];
        if (!e->valid || (e->sample.id == s->id && e->sample.index == s->index)) {
            slot=e;
            break;
        }
    }
    const struct ld_preview_diag_sample *prev=&slot->sample;
    if (slot->valid && prev->id==s->id && prev->index==s->index &&
        prev->sx==s->sx && prev->sy==s->sy && prev->status==s->status &&
        prev->length==s->length && prev->capacity==s->capacity && prev->cid==s->cid &&
        !memcmp(prev->values,s->values,sizeof s->values)) return 0;
    slot->sample=*s;
    slot->valid=1;
    return 1;
}
#endif
