#include <assert.h>
#include <stdio.h>
#include "../native/ws_glass_motion.h"
int main(void){
    assert(ld_ws_glass_owner_allowed(3u,0));
    assert(!ld_ws_glass_owner_allowed(1u,0)); /* ordinary or unknown page */
    assert(!ld_ws_glass_owner_allowed(4u,0)); /* conflicting scope */
    assert(!ld_ws_glass_owner_allowed(3u,117)); /* exact folder owner wins */
    /* Exact AllApps icon: real animation can suppress even at opacity 1. */
    assert(ld_ws_glass_suppress(1,1,LD_WS_MOTION_TRANSITION,1,1.f));
    assert(ld_ws_glass_suppress(1,1,LD_WS_MOTION_SCROLL,1,1.f));
    assert(ld_ws_glass_suppress(1,1,0,1,.5f));
    /* Every terminal draw re-evaluates the current state, including after
     * cancelled animations or an unavailable controller. */
    assert(!ld_ws_glass_suppress(1,1,0,1,1.f));
    assert(!ld_ws_glass_suppress(1,1,0,0,0.f));
    assert(!ld_ws_glass_suppress(1,0,LD_WS_MOTION_SCROLL,1,.5f));
    assert(!ld_ws_glass_suppress(0,1,LD_WS_MOTION_TRANSITION,1,.5f));
    assert(ld_ws_glass_page_moving(119.9,400.,1.));
    assert(!ld_ws_glass_page_moving(400.,400.,1.));
    assert(!ld_ws_glass_page_moving(399.99,400.,1.));
    assert(!ld_ws_glass_page_moving(40.,400.,1.2));
    assert(ld_ws_glass_page_moving(150.,400.,1.2));
    assert(!ld_ws_glass_page_moving(NAN,400.,1.));
    assert(ld_ws_glass_pause_enabled());
    __atomic_store_n(&g_ws_glass_motion,LD_WS_MOTION_SCROLL,__ATOMIC_RELEASE);
    ld_ws_glass_pause_publish(0);
    assert(!ld_ws_glass_pause_enabled());
    assert(!__atomic_load_n(&g_ws_glass_motion,__ATOMIC_ACQUIRE));
    assert(!ld_ws_glass_suppress(ld_ws_glass_pause_enabled(),1,LD_WS_MOTION_SCROLL,1,.5f));
    ld_ws_glass_pause_publish(1);
    assert(ld_ws_glass_pause_enabled());
    assert(ld_ws_glass_suppress(ld_ws_glass_pause_enabled(),1,LD_WS_MOTION_TRANSITION,1,1.f));
    puts("PASS workstation motion hides only exact AllApps glass; terminal and unknown states remain visible");
}
