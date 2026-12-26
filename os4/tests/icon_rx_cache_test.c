#include <assert.h>
#include <stdio.h>
#include "icon_rx_cache.h"

static uint32_t cids[256];
static unsigned reads;
static uint32_t class_id(uintptr_t rx) { ++reads; return cids[rx]; }

int main(void)
{
    enum { N = 192 };
    struct ld_hotseat_rx_entry table[N] = {{0}};
    for (unsigned i = 1; i <= N; ++i) {
        cids[i] = 53u;
        ld_icon_cache_rx_into(table, N, i, cids[i], 12u, class_id);
    }
    /* A whole workspace rebuild revisits all keys in order. The old single
     * loop checked N*(N-1)/2 unrelated heap headers before finding them. */
    reads = 0;
    for (unsigned i = 1; i <= N; ++i)
        ld_icon_cache_rx_into(table, N, i, 53u, 19u, class_id);
    assert(reads == 0);
    for (unsigned i = 0; i < N; ++i)
        assert(table[i].rx == i+1u && table[i].rx_cid == 53u && table[i].subj_cid == 19u);
    /* Stale prefix must not be overwritten or create a duplicate on a hit.
     * Update the new type witness even when the same address was recycled. */
    cids[2] = UINT32_MAX; cids[N] = 77u; reads = 0;
    ld_icon_cache_rx_into(table, N, N, 77u, 23u, class_id);
    assert(reads == 0 && table[1].rx == 2 && table[N-1].rx_cid == 77u && table[N-1].subj_cid == 23u);
    /* First stale-or-empty remains the policy; no eviction if all live. */
    cids[220] = 55u; reads = 0;
    ld_icon_cache_rx_into(table, N, 220u, 55u, 23u, class_id);
    assert(reads == 2u && table[1].rx == 220u);
    reads = 0;
    ld_icon_cache_rx_into(table, N, 221u, 55u, 23u, class_id);
    assert(reads == N);
    for (unsigned i = 0; i < N; ++i) assert(table[i].rx != 221u);
    table[0].rx = 0; reads = 0;
    ld_icon_cache_rx_into(table, N, 221u, 55u, 23u, class_id);
    assert(reads == 0 && table[0].rx == 221u);
    puts("PASS icon_rx_cache_test");
}
