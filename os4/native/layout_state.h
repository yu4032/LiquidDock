#ifndef LD_LAYOUT_STATE_H
#define LD_LAYOUT_STATE_H

#include <pthread.h>
#include "layout_memory.h"
#include "layout_recovery_checkpoint.h"

#ifndef LD_LAYOUT_FILE
#define LD_LAYOUT_FILE "/data/user_de/0/com.miui.home/files/liquiddock-layout-v3.bin"
#endif
#ifndef LD_WS_LAYOUT_FILE
#define LD_WS_LAYOUT_FILE "/data/user_de/0/com.miui.home/files/liquiddock-ws-layout-v3.bin"
#endif
#ifndef LD_WS_DESK_LAYOUT_FILE
#define LD_WS_DESK_LAYOUT_FILE "/data/user_de/0/com.miui.home/files/liquiddock-ws-desk-v3.bin"
#endif

enum {
    LD_SLOT_NORMAL_HOME = 0,
    LD_SLOT_WS_DESK     = 1,
    LD_SLOT_WS_ALLAPPS  = 2,
    LD_SLOT_COUNT       = 3,
};

static inline const char *ld_layout_slot_path(int slot) {
    if (slot == LD_SLOT_WS_ALLAPPS) return LD_WS_LAYOUT_FILE;
    if (slot == LD_SLOT_WS_DESK) return LD_WS_DESK_LAYOUT_FILE;
    return LD_LAYOUT_FILE;
}

static pthread_mutex_t g_layout_io_lock = PTHREAD_MUTEX_INITIALIZER;
static struct ld_layout_memory g_pending_layout_mem[LD_SLOT_COUNT] __attribute__((unused));
static int g_pending_layout_valid[LD_SLOT_COUNT];
/* Protected by g_layout_io_lock. A rejected startup batch is not proof
 * of deletion. Preserve this slot until a complete startup load succeeds.
 * A new FRB start_load or a successful load of another slot is not evidence. */
static int g_layout_startup_rejected[LD_SLOT_COUNT];

static inline void ld_layout_quarantine_slot_locked(int slot) {
    g_layout_startup_rejected[slot] = 1;
}

static inline int ld_layout_startup_covers_locked(int slot,
        const struct ld_layout_memory *memory, int have, int cols, int rows,
        const int64_t *ids, size_t n) {
    if (!have || ld_layout_batch_covers(memory, ids, n)) return 1;
    if (memory->columns == cols && memory->rows == rows)
        ld_layout_quarantine_slot_locked(slot);
    return 0;
}

static inline int ld_layout_startup_rejected_locked(int slot) {
    return g_layout_startup_rejected[slot];
}

static inline void ld_layout_clear_quarantine_locked(int slot) {
    g_layout_startup_rejected[slot] = 0;
}
/* 0: no stock-repage signature, 1: new checkpoint, 2: existing valid
 * checkpoint retained, -1: cannot preserve; keep the live snapshot intact.
 * Call before modifying memory on a known-grid HOME load. */
static inline int ld_layout_checkpoint_stock_repage_locked(int slot,
        const char *path, const struct ld_layout_memory *memory,
        const struct ld_layout_item *source, size_t n, int direction,
        int cols, int rows) {
    if (slot != LD_SLOT_NORMAL_HOME ||
        !ld_layout_suspect_stock_repage(memory,source,n,direction,cols,rows))
        return 0;
    int rc = ld_layout_preserve_recovery_checkpoint(path,memory);
    if (rc < 0) { ld_layout_quarantine_slot_locked(slot); return -1; }
    return rc ? 1 : 2;
}
/* The caller has observed an actual stock start_load on normal HOME
 * before the custom layout pipeline was ready. Preserve the old snapshot
 * before the vendor sees that request; no placement or database edits. */
static inline int ld_layout_checkpoint_before_stock_load_locked(int direction,
        int cols, int rows, int stock_cols, int stock_rows) {
    if(direction!=0 && direction!=1) return 0;
    struct ld_layout_memory *old=malloc(sizeof *old);
    if(!old) { ld_layout_quarantine_slot_locked(LD_SLOT_NORMAL_HOME); return -1; }
    int rc=0;
    if(ld_layout_load(LD_LAYOUT_FILE,old) && old->columns==cols &&
       old->rows==rows && old->active_direction==direction &&
       !ld_layout_valid(old->items[direction],old->count[direction],stock_cols,stock_rows)) {
        int saved=ld_layout_preserve_recovery_checkpoint(LD_LAYOUT_FILE,old);
        if(saved<0) { ld_layout_quarantine_slot_locked(LD_SLOT_NORMAL_HOME); rc=-1; }
        else rc=saved?1:2;
    }
    free(old);
    return rc;
}
static volatile int g_initial_restore_mask;
static volatile int g_loaded_is_ws;
static volatile int g_loaded_ws_known;

static inline void ld_layout_invalidate_pending_locked(int slot) {
    if (slot >= 0 && slot < LD_SLOT_COUNT) {
        g_pending_layout_valid[slot] = 0;
    }
}

static inline void ld_layout_invalidate_all_pending(void) {
    pthread_mutex_lock(&g_layout_io_lock);
    for (int i = 0; i < LD_SLOT_COUNT; i++) {
        g_pending_layout_valid[i] = 0;
    }
    pthread_mutex_unlock(&g_layout_io_lock);
}

static inline int ld_is_workstation_layout_active(void) {
    if (__atomic_load_n(&g_loaded_ws_known, __ATOMIC_ACQUIRE)) {
        return __atomic_load_n(&g_loaded_is_ws, __ATOMIC_ACQUIRE) ? 1 : 0;
    }
    return __atomic_load_n(&g_ws_is_laptop_mode, __ATOMIC_ACQUIRE) ? 1 : 0;
}

#endif /* LD_LAYOUT_STATE_H */
