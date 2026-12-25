#include <assert.h>
#include <stdio.h>
#include "../native/ws_glass_motion.h"
int main(void){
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
    puts("PASS workstation motion hides only exact AllApps glass; terminal and unknown states remain visible");
}
