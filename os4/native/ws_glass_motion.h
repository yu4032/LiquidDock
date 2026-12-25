#ifndef LD_WS_GLASS_MOTION_H
#define LD_WS_GLASS_MOTION_H
#include <stdint.h>
#include <math.h>
enum { LD_WS_MOTION_TRANSITION=1u, LD_WS_MOTION_SCROLL=2u };
/* Only the exact verified AllApps owner, never an ordinary desktop
 * icon or any independently associated folder backdrop. */
static inline int ld_ws_glass_owner_allowed(unsigned state,int64_t folder_owner){
    return state==3u&&folder_owner==0;
}
static inline int ld_ws_glass_suppress(int enabled,int allapps,unsigned motion,int alpha_known,float alpha){
    return enabled && allapps && ((motion&(LD_WS_MOTION_TRANSITION|LD_WS_MOTION_SCROLL)) ||
           (alpha_known && alpha>=0.f && alpha<1.f));
}
static inline int ld_ws_glass_page_moving(double pixels,double viewport,double fraction){
    if(!isfinite(pixels)||!isfinite(viewport)||!isfinite(fraction)||viewport<=0.||fraction<=0.)return 0;
    double step=viewport*fraction,offset=pixels-fmax(0.,viewport*(fraction-1.)*.5);
    if(!isfinite(step)||step<=0.||!isfinite(offset))return 0;
    return fabs(offset-nearbyint(offset/step)*step)>.05;
}
static unsigned g_ws_glass_motion __attribute__((unused));
static int g_ws_allapps_pause_glass __attribute__((unused))=1;
static inline int ld_ws_glass_pause_enabled(void){
    return __atomic_load_n(&g_ws_allapps_pause_glass,__ATOMIC_ACQUIRE);
}
static inline void ld_ws_glass_pause_publish(int enabled){
    __atomic_store_n(&g_ws_allapps_pause_glass,!!enabled,__ATOMIC_RELEASE);
    if(!enabled)__atomic_store_n(&g_ws_glass_motion,0u,__ATOMIC_RELEASE);
}
static uintptr_t g_ws_glass_motion_engine __attribute__((unused));
#endif
