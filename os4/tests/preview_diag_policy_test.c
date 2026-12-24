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
    return 0;
}
