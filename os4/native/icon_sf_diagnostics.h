#ifndef LD_ICON_SF_DIAGNOSTICS_H
#define LD_ICON_SF_DIAGNOSTICS_H
/* Persistent, opt-in stage breadcrumbs. Each reason has its own bounded
 * process-lifetime budget; launch rejection cannot hide return acceptance. */
enum ld_rf_note_code {
    LD_RF_CLAIM_CALLER, LD_RF_CLAIM_DRIVER, LD_RF_CLAIM_DIRECTION,
    LD_RF_CLAIM_STACK, LD_RF_CLAIM_TARGET, LD_RF_CLAIM_MODEL, LD_RF_CLAIM_OK,
    LD_RF_START_CALLER, LD_RF_START_OWNER, LD_RF_START_CONFIG, LD_RF_START_TYPE,
    LD_RF_START_SESSION, LD_RF_START_SPRINGS, LD_RF_START_CLAIM, LD_RF_START_GEOMETRY,
    LD_RF_START_PENDING, LD_RF_START_OK,
    LD_RF_RECT_CALLER, LD_RF_RECT_DATA, LD_RF_RECT_FIRST, LD_RF_RECT_INVALID,
    LD_RF_END_RESET, LD_RF_END_CANCEL, LD_RF_END_OFFSET, LD_RF_END_STATUS,
    LD_RF_ROOT_CALLER, LD_RF_ROOT_TEXTURE, LD_RF_ROOT_VIEWPORT, LD_RF_ROOT_DISPLAY, LD_RF_ROOT_EXTENT,
    LD_RF_ROOT_MATRIX, LD_RF_ROOT_FLIGHT,
    LD_RF_LOCAL_START_OK, LD_RF_LOCAL_START_REJECT, LD_RF_LOCAL_RECT_FIRST, LD_RF_LOCAL_COMPLETE,
    LD_RF_NOTE_COUNT
};
#ifndef LD_RF_SOURCE_TEST
static inline void ld_rf_note(enum ld_rf_note_code code,const char *reason) {
    static unsigned reports[LD_RF_NOTE_COUNT];
    if(!__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)) return;
    unsigned n=__atomic_load_n(&reports[code],__ATOMIC_RELAXED);
    while(n<12) {
        if(__atomic_compare_exchange_n(&reports[code],&n,n+1,0,
                                      __ATOMIC_RELAXED,__ATOMIC_RELAXED)) {
            ld_blog("icon SF return stage: %s",reason);
            return;
        }
    }
}
#else
static inline void ld_rf_note(enum ld_rf_note_code code,const char *reason) {
    (void)code;(void)reason;
}
#endif
#endif
