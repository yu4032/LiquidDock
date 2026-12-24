#ifndef LD_PREVIEW_OPEN_POLICY_H
#define LD_PREVIEW_OPEN_POLICY_H
#include <stdint.h>
/* Only a verified stock opening transition publishes a scalar model ID.
 * Completion/abort for another folder cannot clear the current handoff. */
static int64_t g_preview_opening_model;
static inline int64_t ld_preview_opening_id(void){return __atomic_load_n(&g_preview_opening_model,__ATOMIC_ACQUIRE);}
static inline void ld_preview_open_begin(int64_t id){__atomic_store_n(&g_preview_opening_model,id>0?id:0,__ATOMIC_RELEASE);}
static inline void ld_preview_open_end(int64_t id){
    if(id>0)(void)__atomic_compare_exchange_n(&g_preview_opening_model,&id,0,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
}
#endif
