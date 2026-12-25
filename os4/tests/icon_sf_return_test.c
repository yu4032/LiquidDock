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
    assert(!ld_rf_read(&s,t+2000,screen));
    ld_rf_update(32,cur,t+2000);
    assert(ld_rf_read(&s,t+2000,screen)&&ld_rf_tail_alpha(&s)==0.0f);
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
    puts("PASS icon SF return replay, scope, progress, staleness, cancellation");
}
