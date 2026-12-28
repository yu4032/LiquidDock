#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "icon_sf_return.h"
int main(void) {
    const uint64_t screen=(UINT64_C(1880)<<32)|(UINT64_C(3008)<<16)|0x202u;
    const uint64_t t=UINT64_C(33688000000000);
    struct ld_rf_rect home={2500,1200,183,183},full={1504,940,2984,1860};
    struct ld_rf_flight s;
    /* Log: a real launch (183 -> 2984) preceded a shrinking return. */
    ld_rf_begin(31,1,home,full,screen,t);
    ld_rf_update(31,full,t+1);
    assert(!ld_rf_read(&s,t+1,screen));
    ld_rf_begin(32,2,full,home,screen,t+1000);
    struct ld_rf_rect cur=full;
    cur.w=2644; cur.h=1630;
    ld_rf_update(31,cur,t+1999); /* delayed previous owner */
    /* Pre-flight hide is readable with !has_rect, but delayed owner 31 must not supply rect */
    assert(ld_rf_read(&s,t+2000,screen)&&!s.has_rect&&s.id==32);
    ld_rf_update(32,cur,t+2000);
    assert(ld_rf_read(&s,t+2000,screen)&&s.has_rect&&ld_rf_tail_alpha(&s)==0.0f);
    cur.w=335; cur.h=274;
    ld_rf_update(32,cur,t+3000);
    assert(ld_rf_read(&s,t+3000,screen));
    float p=(float)((2984.-335)/(2984.-183)),q=(p-.90f)/.10f;
    assert(fabsf(ld_rf_tail_alpha(&s)-q*q*(3-2*q))<1e-5f);
    assert(!ld_rf_read(&s,t+UINT64_C(200000000),screen));
    assert(!ld_rf_read(&s,t+3000,screen+1));
    ld_rf_end(31);
    assert(ld_rf_read(&s,t+3000,screen)); /* stale completion */
    ld_rf_end(32);
    assert(!ld_rf_read(&s,t+3000,screen));
    /* RotationHelper reported rotation=3 and size=0x0 for every
       display publication on the actual 1383 device. */
    const uint64_t unknown_size=4;
    ld_rf_begin(33,2,full,home,unknown_size,t);
    ld_rf_update(33,cur,t+3000);
    assert(ld_rf_read_root(&s,t+3000,unknown_size,3008,1880));
    assert(ld_rf_tail_alpha(&s)>0 && ld_rf_tail_alpha(&s)<1);
    assert(!ld_rf_read_root(&s,t+3000,unknown_size,1880,3008)); /* rotated */
    assert(!ld_rf_read_root(&s,t+3000,unknown_size,1504,940)); /* partial target */
    assert(!ld_rf_read_root(&s,t+3000,unknown_size-1,3008,1880)); /* changed rotation */
    assert(!ld_rf_read_root(&s,t+3000,unknown_size,0,0)); /* no actual extent */
    ld_rf_end(33);
    /* Post-SF landing fade state machine: FLYING -> LANDING -> DONE */
    ld_rf_live_update(1);
    ld_rf_begin(34,2,full,home,unknown_size,t);
    ld_rf_update(34,cur,t+3000);
    assert(ld_rf_land(34,t+4000));
    /* End-flying (used by SfAnim._resetLifecycleLatches) must preserve LANDING. */
    assert(!ld_rf_end_flying());
    assert(ld_rf_read_root(&s,t+100000,unknown_size,3008,1880));
    assert(s.phase==LD_RF_LANDING);
    assert(ld_rf_landing_needs_frame(t+100000,unknown_size));
    /* First landing raster frame starts fade at alpha 0.0 */
    assert(ld_rf_landing_step(s.epoch,t+200000)==0.0f);
    /* Midpoint (80ms / 160ms): smoothstep(0.5) == 0.5 */
    float mid=ld_rf_landing_step(s.epoch,t+200000+UINT64_C(80000000));
    assert(fabsf(mid-0.5f)<1e-5f);
    assert(ld_rf_landing_needs_frame(t+200000+UINT64_C(80000000),unknown_size));
    /* Final frame (>=160ms): returns 1.0 and drops state */
    assert(ld_rf_landing_step(s.epoch,t+200000+LD_RF_LAND_FADE_NS)==1.0f);
    assert(!ld_rf_tracking());
    assert(!ld_rf_landing_needs_frame(t+200000+LD_RF_LAND_FADE_NS+1,unknown_size));
    /* Arm timeout expiry drops stale LANDING if icon never unhid */
    ld_rf_begin(35,2,full,home,unknown_size,t);
    ld_rf_update(35,cur,t+3000);
    assert(ld_rf_land(35,t+4000));
    assert(!ld_rf_landing_needs_frame(t+4000+LD_RF_LAND_ARM_TIMEOUT_NS+1,unknown_size));
    assert(!ld_rf_tracking());
    /* Mid-flight fade curve: 0 at fullscreen, smooth monotonic ramp, 1 near destination */
    ld_rf_begin(36,2,full,home,unknown_size,t);
    struct ld_rf_rect mid_fly={2000,1000,500,500};
    ld_rf_update(36,full,t+1000);
    assert(ld_rf_read(&s,t+1000,unknown_size));
    assert(ld_rf_fly_alpha(&s)==0.0f);
    assert(ld_rf_needs_frame(t+1000,unknown_size));
    assert(!ld_rf_needs_frame(t+1000+LD_RF_FLY_FRESH_NS+1,unknown_size));
    ld_rf_update(36,mid_fly,t+2000);
    assert(ld_rf_read(&s,t+2000,unknown_size));
    float fa1=ld_rf_fly_alpha(&s);
    assert(fa1>0.0f && fa1<1.0f);
    float fs1=ld_rf_fly_step(s.epoch,fa1);
    assert(fabsf(fs1-fa1)<1e-5f);
    /* Overshoot / bounce larger must NOT decrease max_fly_alpha */
    assert(ld_rf_fly_step(s.epoch,fa1*0.5f)==fs1);
    /* Landing from partial mid-flight alpha continues smoothly from max_fly_alpha -> 1.0 */
    assert(ld_rf_land(36,t+3000));
    assert(ld_rf_read(&s,t+3000,unknown_size));
    assert(s.phase==LD_RF_LANDING && fabsf(s.land_start_alpha-fs1)<1e-5f);
    assert(fabsf(ld_rf_landing_step(s.epoch,t+4000)-fs1)<1e-5f);
    assert(ld_rf_landing_step(s.epoch,t+4000+LD_RF_LAND_FADE_NS)==1.0f);
    assert(!ld_rf_tracking());
    /* If mid-flight fade already reached >=0.999, ld_rf_land enters LD_RF_HANDOFF
       (not immediate drop) to hold synthetic glass until static icon unhides. */
    ld_rf_begin(37,2,full,home,unknown_size,t);
    ld_rf_update(37,home,t+1000);
    assert(ld_rf_read(&s,t+1000,unknown_size));
    assert(ld_rf_fly_alpha(&s)==1.0f);
    assert(ld_rf_fly_step(s.epoch,1.0f)==1.0f);
    assert(ld_rf_land(37,t+2000));
    assert(ld_rf_read(&s,t+2500,unknown_size));
    assert(s.phase==LD_RF_HANDOFF && !ld_rf_needs_frame(t+2500,unknown_size));
    assert(s.now.cx==home.cx && s.now.cy==home.cy && s.now.w==home.w && s.now.h==home.h);
    ld_rf_complete_handoff(s.epoch+1); /* wrong epoch ignored */
    assert(ld_rf_tracking());
    ld_rf_complete_handoff(s.epoch);
    assert(!ld_rf_tracking());
    /* Handoff timeout drops stale hold if static icon never confirms draw */
    ld_rf_begin(37,2,full,home,unknown_size,t);
    ld_rf_update(37,home,t+1000);
    assert(ld_rf_fly_step(g_ld_rf.epoch,1.0f)==1.0f);
    assert(ld_rf_land(37,t+2000));
    assert(ld_rf_read(&s,t+2000+LD_RF_HANDOFF_TIMEOUT_NS,unknown_size));
    assert(!ld_rf_read(&s,t+2000+LD_RF_HANDOFF_TIMEOUT_NS+1,unknown_size));
    assert(!ld_rf_tracking());
    /* SF pre-flight hide (!has_rect): readable within window, expires on timeout,
       and promotes cleanly to full SF flight. */
    pthread_mutex_lock(&g_ld_rf_lock);
    ld_rf_begin_preflight_sf_locked(full,home,unknown_size,t,131,983);
    pthread_mutex_unlock(&g_ld_rf_lock);
    assert(ld_rf_read(&s,t+UINT64_C(50000000),unknown_size));
    assert(s.phase==LD_RF_FLYING && !s.has_rect && !s.is_local && s.folder_id==131 && s.item_id==983);
    assert(!ld_rf_needs_frame(t+UINT64_C(50000000),unknown_size));
    assert(!ld_rf_read(&s,t+LD_RF_PREFLIGHT_FRESH_NS+1,unknown_size));
    assert(!ld_rf_tracking());
    pthread_mutex_lock(&g_ld_rf_lock);
    ld_rf_begin_preflight_sf_locked(full,home,unknown_size,t,0,983);
    ld_rf_begin_item_locked(41,2,full,home,unknown_size,t+5000,0,983);
    pthread_mutex_unlock(&g_ld_rf_lock);
    assert(ld_rf_update(41,cur,t+6000)==1);
    assert(ld_rf_read(&s,t+6000,unknown_size) && s.id==41 && s.has_rect);
    ld_rf_end(41);
    /* Clock skew tolerance (<=10ms) and exponential-decay pose lead */
    struct ld_rf_rect dock_end={870,1725,183,183};
    ld_rf_begin(38,2,full,dock_end,unknown_size,t);
    struct ld_rf_rect p0={940,1650,360,350};
    struct ld_rf_rect p1={920,1675,320,310};
    ld_rf_update(38,p0,t+UINT64_C(10000000));
    assert(ld_rf_read(&s,t+UINT64_C(5000000),unknown_size)); /* 5ms skew OK */
    assert(ld_rf_needs_frame(t+UINT64_C(5000000),unknown_size));
    assert(!ld_rf_read(&s,t+UINT64_C(10000000)-LD_RF_CLOCK_SKEW_NS-1,unknown_size)); /* >10ms skew rejected */
    ld_rf_update(38,p1,t+UINT64_C(18000000)); /* 8ms later */
    assert(ld_rf_read(&s,t+UINT64_C(20000000),unknown_size));
    assert(s.has_vel);
    struct ld_rf_rect pred={0};
    ld_rf_predict_pose(&s,t+UINT64_C(20000000),&pred);
    /* Moves monotonically toward dock_end (870,1725,183,183) without overshooting */
    assert(pred.w < p1.w && pred.w >= dock_end.w*0.85);
    assert(pred.h < p1.h && pred.h >= dock_end.h*0.85);
    assert(pred.cx < p1.cx && pred.cx >= dock_end.cx);
    assert(pred.cy > p1.cy && pred.cy <= dock_end.cy);
    /* Large sample gap (>50ms) resets velocity so stale slope isn't applied */
    ld_rf_update(38,dock_end,t+UINT64_C(100000000));
    assert(ld_rf_read(&s,t+UINT64_C(100000000),unknown_size));
    assert(!s.has_vel);
    ld_rf_end(38);
    /* Gesture-dragged swipe-up return (shrunk/off-center start card) is accepted
       for the real display extent, while rotated/partial targets stay rejected. */
    struct ld_rf_rect dragged={1400,700,1400,880};
    ld_rf_begin(39,2,dragged,home,unknown_size,t);
    ld_rf_update(39,cur,t+3000);
    assert(ld_rf_read_root(&s,t+3000,unknown_size,3008,1880));
    assert(!ld_rf_read_root(&s,t+3000,unknown_size,1880,3008)); /* rotated */
    assert(!ld_rf_read_root(&s,t+3000,unknown_size,1504,940)); /* partial target */
    ld_rf_end(39);
    /* Large-folder exposed icon drops immediately on ld_rf_land (no post-SF landing fade). */
    pthread_mutex_lock(&g_ld_rf_lock);
    ld_rf_begin_item_locked(40,2,full,home,unknown_size,t,131,983);
    pthread_mutex_unlock(&g_ld_rf_lock);
    ld_rf_update(40,cur,t+3000);
    assert(ld_rf_read(&s,t+3000,unknown_size));
    assert(s.folder_id==131 && s.item_id==983);
    assert(!ld_rf_land(40,t+4000));
    assert(!ld_rf_tracking());
    /* DPR storage validation */
    assert(ld_rf_get_dpr()==0.0f);
    ld_rf_set_dpr(0.1f);
    assert(ld_rf_get_dpr()==0.0f);
    ld_rf_set_dpr(12.0f);
    assert(ld_rf_get_dpr()==0.0f);
    ld_rf_set_dpr(NAN);
    assert(ld_rf_get_dpr()==0.0f);
    ld_rf_set_dpr(2.86875f);
    assert(fabsf(ld_rf_get_dpr()-2.86875f)<1e-6f);
    /* Local flight (AnimRenderMode.local): zero lead during FLYING, no frame pump
       while flying (Folme ticker drives frames), landing still pumps if needed. */
    pthread_mutex_lock(&g_ld_rf_lock);
    ld_rf_begin_local_locked(full,dock_end,unknown_size,t,0,9);
    pthread_mutex_unlock(&g_ld_rf_lock);
    assert(ld_rf_read(&s,t+1000,unknown_size) && !s.has_rect && s.is_local==1);
    assert(ld_rf_update_local(p0,t+UINT64_C(10000000))==1);
    assert(ld_rf_update_local(p1,t+UINT64_C(18000000))==0);
    assert(ld_rf_read(&s,t+UINT64_C(20000000),unknown_size));
    assert(s.is_local==1 && s.has_vel);
    ld_rf_predict_pose(&s,t+UINT64_C(20000000),&pred);
    assert(pred.cx==p1.cx && pred.cy==p1.cy && pred.w==p1.w && pred.h==p1.h);
    assert(!ld_rf_needs_frame(t+UINT64_C(20000000),unknown_size));
    assert(ld_rf_land_local(t+UINT64_C(21000000)));
    assert(ld_rf_needs_frame(t+UINT64_C(21000000),unknown_size));
    ld_rf_end(-1);
    /* Local flight handoff (max_fly_alpha>=0.999) and ld_rf_end_local */
    pthread_mutex_lock(&g_ld_rf_lock);
    ld_rf_begin_local_locked(full,dock_end,unknown_size,t,0,9);
    pthread_mutex_unlock(&g_ld_rf_lock);
    assert(ld_rf_update_local(dock_end,t+UINT64_C(10000000))==1);
    assert(ld_rf_read(&s,t+UINT64_C(10000000),unknown_size));
    assert(ld_rf_fly_step(s.epoch,1.0f)==1.0f);
    assert(ld_rf_land_local(t+UINT64_C(11000000)));
    assert(ld_rf_read(&s,t+UINT64_C(12000000),unknown_size) && s.phase==LD_RF_HANDOFF);
    assert(ld_rf_end_local());
    assert(!ld_rf_tracking());
    puts("PASS icon SF return replay, scope, progress, staleness, cancellation, pre-flight + handoff + mid-flight + landing fade + pose lead + swipe-up + folder child + local dynamic flight");
}
