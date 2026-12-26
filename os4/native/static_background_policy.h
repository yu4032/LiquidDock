#ifndef LD_STATIC_BACKGROUND_POLICY_H
#define LD_STATIC_BACKGROUND_POLICY_H
#include <stdint.h>
#include <string.h>
#include "native_glass_schema.h"

/* The stock engine owns the shared window-background texture and cache.
 * Only a verified ordinary desktop root can authorize changing the source;
 * the rate is borrowed for the current DrawHyperMaterial, never retained. */
#define LD_SCENE_SCROLLING 1u
#define LD_SCENE_STATIC_BACKGROUND 2u
#define LD_SCENE_FLAGS (LD_SCENE_SCROLLING | LD_SCENE_STATIC_BACKGROUND)
static inline int ld_static_bg_select(int enabled,int root,int window,int scope,
                                      int exact_icon,int exact_folder){
    if(!enabled||!root||window!=1)return 0;
    switch(scope){
    case LD_GLASS_SCOPE_ICON: return exact_icon;
    case LD_GLASS_SCOPE_WIDGET: return 1;
    case LD_GLASS_SCOPE_LARGE_FOLDER: return exact_folder;
    default: return 0;
    }
}
/* Prior native prelookup keys may have been built for another source.
 * Only reject the exact rate-zero vs ordinary live mismatch. */
static inline int ld_static_bg_rate_mismatch(int32_t rate,int32_t key){
    return (rate==0&&key!=0)||(rate==-1&&key==0);
}
struct ld_static_bg_tx { void *rate; int32_t saved; };
static inline int ld_static_bg_set_rate(struct ld_static_bg_tx *tx,void *rate,int32_t value){
    if(!tx||!rate||(tx->rate&&tx->rate!=rate))return 0;
    if(!tx->rate){tx->rate=rate;memcpy(&tx->saved,rate,4);}
    memcpy(rate,&value,4);return 1;
}
static inline void ld_static_bg_restore(struct ld_static_bg_tx *tx){
    if(tx&&tx->rate){memcpy(tx->rate,&tx->saved,4);tx->rate=NULL;}
}

/* Startup mode: a restart changes both the source policy and native cache
 * generation. Avoid live toggles that would leave an incompatible rate-zero
 * entry in MiGlassCache. Flags are never pointers across threads. */
static int g_ld_static_bg_requested __attribute__((unused)) = -1;
static int g_ld_static_bg_native_ready __attribute__((unused));
static int g_ld_static_bg_reader_ready __attribute__((unused));
static int g_ld_static_bg_transport_ready __attribute__((unused));
static __thread int g_ld_static_bg_root __attribute__((unused));
static __thread int g_ld_static_bg_wp __attribute__((unused)) = -1;
static inline void ld_static_bg_initialize(int enabled){
    int expected=-1;
    __atomic_compare_exchange_n(&g_ld_static_bg_requested,&expected,!!enabled,0,__ATOMIC_RELEASE,__ATOMIC_RELAXED);
}
static inline int ld_static_bg_requested(void){
    return __atomic_load_n(&g_ld_static_bg_requested,__ATOMIC_ACQUIRE)==1;
}
static inline int ld_static_bg_ready(void){
    return ld_static_bg_requested()&&
       __atomic_load_n(&g_ld_static_bg_native_ready,__ATOMIC_ACQUIRE)&&
       __atomic_load_n(&g_ld_static_bg_reader_ready,__ATOMIC_ACQUIRE)&&
       __atomic_load_n(&g_ld_static_bg_transport_ready,__ATOMIC_ACQUIRE);
}
#endif
