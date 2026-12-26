#ifndef LD_ICON_RX_CACHE_H
#define LD_ICON_RX_CACHE_H
#include <stdint.h>

struct ld_hotseat_rx_entry {
    uintptr_t rx;
    uint32_t rx_cid;
    uint32_t subj_cid;
};

/* Same observed key (including address reuse): update both type witnesses.
 * An unrelated entry's header is needed only to admit a NEW key. Defer
 * probing stale slots until after confirming the observed key is absent;
 * refresh/use still validates the Rx and subject as before. */
static inline void ld_icon_cache_rx_into(struct ld_hotseat_rx_entry *table, int max_n,
        uintptr_t rx, uint32_t rx_cid, uint32_t subj_cid, uint32_t (*class_id)(uintptr_t))
{
    for (int i = 0; i < max_n; ++i) {
        if (table[i].rx == rx) {
            table[i].rx_cid = rx_cid;
            table[i].subj_cid = subj_cid;
            return;
        }
    }
    for (int i = 0; i < max_n; ++i) {
        uintptr_t cur = table[i].rx;
        if (!cur || class_id(cur) != table[i].rx_cid) {
            table[i] = (struct ld_hotseat_rx_entry){ rx, rx_cid, subj_cid };
            return;
        }
    }
}
#endif
