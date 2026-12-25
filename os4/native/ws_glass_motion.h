#ifndef LD_WS_GLASS_MOTION_H
#define LD_WS_GLASS_MOTION_H
#include <stdint.h>
#include <math.h>
enum { LD_WS_MOTION_TRANSITION=1u, LD_WS_MOTION_SCROLL=2u };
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
static uintptr_t g_ws_glass_motion_engine __attribute__((unused));
#endif
