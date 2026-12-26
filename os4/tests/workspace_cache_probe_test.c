#include <assert.h>
#include <stdio.h>
#define LD_WORKSPACE_CACHE_PROBE_HOST_TEST 1
#include "workspace_cache_probe.h"
static void draw(int eligible,int capture){
    struct ld_ws_cache_scope d={0};
    struct ld_ws_cache_scope *old=ld_ws_cache_probe_draw_begin(&d,1);
    ld_ws_cache_probe_mark(16,eligible);
    ld_ws_cache_probe_try(0xc3e82c,1,1);
    ld_ws_cache_probe_try(0x1234,1,1);
    ld_ws_cache_probe_query(0xc3eea4,1);
    if(capture){
        ld_ws_cache_probe_acquire(0,0);ld_ws_cache_probe_query(0xc45c04,0);
        ld_ws_cache_probe_compose(1.0);ld_ws_cache_probe_reflect();ld_ws_cache_probe_acquire(1,1);
    }
    ld_ws_cache_probe_draw_end(&d,old,1);
}
int main(void){
    struct ld_ws_cache_counts c={0};int phase=-1;
    ld_ws_cache_probe_frame_begin(-1);draw(1,1);assert(!ld_ws_cache_probe_frame_finish(&c,&phase));
    for(unsigned f=0;f<60;f++){
        ld_ws_cache_probe_frame_begin(0);draw(1,1);draw(1,0);draw(0,1);
        /* Nested roots must not borrow the outer scene. */
        ld_ws_cache_probe_frame_begin(1);draw(1,1);assert(!ld_ws_cache_probe_frame_finish(&c,&phase));
        /* Same draw with wrong second filter is contradictory. */
        struct ld_ws_cache_scope d={0};struct ld_ws_cache_scope *old=ld_ws_cache_probe_draw_begin(&d,1);
        ld_ws_cache_probe_mark(16,1);ld_ws_cache_probe_mark(24,1);ld_ws_cache_probe_compose(.25);
        ld_ws_cache_probe_draw_end(&d,old,1);
        int result=ld_ws_cache_probe_frame_finish(&c,&phase);assert(result==(f==59));
    }
    assert(phase==0&&c.frames==60&&c.draws==120&&c.handled_no_acquire==60);
    assert(c.pre_try==120&&c.pre_try_hit==120&&c.pre_try_pair==120);
    assert(c.pre_query==120&&c.pre_query_hit==120&&c.acquire==60&&c.acquire_ok==60);
    assert(c.acquire_query==60&&!c.acquire_query_hit&&c.compose==60&&c.reflect==60&&c.scale_full==60&&!c.scale_native);
    for(unsigned f=0;f<60;f++){
        ld_ws_cache_probe_frame_begin(1);draw(1,0);
        assert(ld_ws_cache_probe_frame_finish(&c,&phase)==(f==59));
    }
    assert(phase==1&&c.frames==60&&c.draws==60&&c.handled_no_acquire==60&&!c.acquire&&!c.compose);
    /* 2 motion roots and then exact single settled root: flush motion
     * before aggregation hides the terminal. Root logger emits both. */
    for(int f=0;f<2;f++){
        ld_ws_cache_probe_frame_begin(1);draw(1,1);assert(!ld_ws_cache_probe_frame_finish(&c,&phase));
    }
    ld_ws_cache_probe_frame_begin(0);draw(1,0);
    assert(ld_ws_cache_probe_frame_finish(&c,&phase)&&phase==1&&c.frames==2&&c.draws==2);
    assert(g_ws_cache_batches[0].frames==1&&g_ws_cache_batches[0].draws==1);
    memset(&g_ws_cache_batches[0],0,sizeof g_ws_cache_batches[0]); /* logger consumed terminal */
    ld_ws_cache_probe_frame_begin(-1);draw(1,1);assert(!ld_ws_cache_probe_frame_finish(&c,&phase));
    ld_ws_cache_probe_frame_begin(1);draw(1,1);assert(!ld_ws_cache_probe_frame_finish(&c,&phase));
    puts("workspace_cache_probe_test: pass");
}
