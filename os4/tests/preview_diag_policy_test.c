#include <assert.h>
#include "../native/preview_diag_policy.h"
int main(void) {
    unsigned n = 0;
    assert(!ld_preview_diag_claim(&n, 0, 2) && n == 0);
    assert(ld_preview_diag_claim(&n, 1, 2) && n == 1);
    assert(ld_preview_diag_claim(&n, 1, 2) && n == 2);
    assert(!ld_preview_diag_claim(&n, 1, 2) && n == 2);
    assert(!ld_preview_diag_claim(&n, 0, 2) && n == 2);
    uint64_t v[4] = {UINT64_C(0x4024000000000000), UINT64_C(0xc034000000000000),
                     UINT64_C(0x40f0000000000000), UINT64_C(0x4044000000000000)};
    assert(ld_preview_diag_values_valid(v));
    v[2] = UINT64_C(0x7ff0000000000000);
    assert(!ld_preview_diag_values_valid(v));
    v[2] = UINT64_C(0x412e848000000000);
    assert(!ld_preview_diag_values_valid(v));
    v[2] = UINT64_C(0x7ff8000000000000);
    assert(!ld_preview_diag_values_valid(v));
    unsigned len = 0, capacity = 0;
    assert(ld_preview_diag_index_bounds(42, 48, 17, &len, &capacity));
    assert(len == 21 && capacity == 24);
    assert(!ld_preview_diag_index_bounds(42, 40, 17, &len, &capacity));
    assert(!ld_preview_diag_index_bounds(42, 48, 21, &len, &capacity));
    assert(!ld_preview_diag_index_bounds(42, 48, -1, &len, &capacity));
    assert(!ld_preview_diag_index_bounds(43, 48, 17, &len, &capacity));
    assert(!ld_preview_diag_index_bounds(UINT32_C(0xfffffffe), 48, 17, &len, &capacity));
    struct ld_preview_diag_seen seen[LD_PREVIEW_DIAG_SEEN_MAX] = {0};
    struct ld_preview_diag_sample a = {.id=9,.sx=4,.sy=2,.index=17,.status=1,
        .length=21,.capacity=24,.cid=0xa99,.values={1,2,3,4}};
    assert(ld_preview_diag_new_sample(seen,&a));
    assert(!ld_preview_diag_new_sample(seen,&a));
    a.values[3] = 5;
    assert(ld_preview_diag_new_sample(seen,&a));
    assert(!ld_preview_diag_new_sample(seen,&a));
    a.id = 10;
    assert(ld_preview_diag_new_sample(seen,&a));
    return 0;
}
