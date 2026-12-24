#ifndef LD_ICON_SF_RETURN_H
#define LD_ICON_SF_RETURN_H
/* UI -> raster: copied physical-pixel scalars only. A stale/missing/retargeted
 * SF flight is not an invitation to estimate progress from elapsed time. */
#include <math.h>
#include <stdint.h>
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>
struct ld_rf_rect { double cx,cy,w,h; };
struct ld_rf_flight {
    int64_t id;
    uint64_t epoch;
    struct ld_rf_rect start,end,now;
    uint64_t ns,screen;
    int has_rect;
};
static pthread_mutex_t g_ld_rf_lock=PTHREAD_MUTEX_INITIALIZER;
static struct ld_rf_flight g_ld_rf;
static uint64_t g_ld_rf_epoch, g_ld_rf_born;
static atomic_int g_ld_rf_tracking=ATOMIC_VAR_INIT(0);
static atomic_int g_ld_rf_ready=ATOMIC_VAR_INIT(0);
/* The disabled AOT path reads only this word before jumping to the original. */
static atomic_int g_ld_rf_live __attribute__((used))=ATOMIC_VAR_INIT(0);
static atomic_uint g_ld_rf_live_epoch=ATOMIC_VAR_INIT(0);
static inline int ld_rf_source_ready(void) {
    return atomic_load_explicit(&g_ld_rf_ready,memory_order_acquire);
}
static inline int ld_rf_tracking(void) {
    return atomic_load_explicit(&g_ld_rf_tracking,memory_order_acquire);
}
static inline int ld_rf_finite(struct ld_rf_rect r) {
    return isfinite(r.cx)&&isfinite(r.cy)&&isfinite(r.w)&&isfinite(r.h)&&r.w>0&&r.h>0;
}
static inline void ld_rf_drop_locked(void) {
    atomic_store_explicit(&g_ld_rf_tracking,0,memory_order_release);
    memset(&g_ld_rf,0,sizeof g_ld_rf);
    g_ld_rf.id=-1;
}
static inline int ld_rf_end(int64_t id) {
    pthread_mutex_lock(&g_ld_rf_lock);
    int ended=ld_rf_tracking() && (id<0 || g_ld_rf.id==id);
    if (id<0 || g_ld_rf.id==id) ld_rf_drop_locked();
    pthread_mutex_unlock(&g_ld_rf_lock);
    return ended;
}
static inline void ld_rf_live_update(int on) {
    on=!!on;
    if(atomic_exchange(&g_ld_rf_live,on)!=on) {
        atomic_fetch_add(&g_ld_rf_live_epoch,1);
        ld_rf_end(-1);
    }
}
/* Fullscreen validation is deferred when framework size is unavailable.
 * A pending source is never rendered without a matching real texture extent. */
static inline int ld_rf_fullscreen_pair(struct ld_rf_rect a,struct ld_rf_rect b,
                                       unsigned w,unsigned h) {
    return w>0 && h>0 && w<=65535u && h<=65535u &&
        fabs(a.w-w)<=w/8.0 && fabs(a.h-h)<=h/8.0 &&
        fabs(a.cx-w/2.0)<=w/8.0 && fabs(a.cy-h/2.0)<=h/8.0 &&
        b.cx-b.w/2>=-1 && b.cy-b.h/2>=-1 &&
        b.cx+b.w/2<=w+1.0 && b.cy+b.h/2<=h+1.0;
}
static inline void ld_rf_begin_locked(int64_t id, int type, struct ld_rf_rect a, struct ld_rf_rect b,
                               uint64_t screen,uint64_t ns) {
    unsigned w=(unsigned)((screen>>16)&65535u),h=(unsigned)((screen>>32)&65535u);
    ld_rf_drop_locked();
    if(id>=0 && type==2 && ns && (screen&255u)>=1 && (screen&255u)<=4 &&
       ld_rf_finite(a) && ld_rf_finite(b) &&
       a.w<=65535 && a.h<=65535 && b.w>=16 && b.w<=512 && b.h>=16 && b.h<=512 &&
       a.w>2*b.w && a.h>2*b.h && fabs(b.w-b.h)<=2 &&
       ((!w&&!h) || ld_rf_fullscreen_pair(a,b,w,h))) {
        g_ld_rf=(struct ld_rf_flight){.id=id,.epoch=++g_ld_rf_epoch,.start=a,.end=b,.screen=screen};
        g_ld_rf_born=ns;
        atomic_store_explicit(&g_ld_rf_tracking,1,memory_order_release);
    }
}
static inline void ld_rf_begin(int64_t id,int type,struct ld_rf_rect a,struct ld_rf_rect b,
                               uint64_t screen,uint64_t ns) {
    pthread_mutex_lock(&g_ld_rf_lock);
    ld_rf_begin_locked(id,type,a,b,screen,ns);
    pthread_mutex_unlock(&g_ld_rf_lock);
}
/* -1: invalidated, 1: first accepted rect, 0: unchanged/subsequent. */
static inline int ld_rf_update(int64_t id,struct ld_rf_rect r,uint64_t ns) {
    if(!ld_rf_tracking()) return 0;
    int event=0;
    pthread_mutex_lock(&g_ld_rf_lock);
    if(g_ld_rf.id==id && ns>=g_ld_rf_born && ns>g_ld_rf.ns) {
        if(!ld_rf_finite(r)||ns-g_ld_rf_born>UINT64_C(2000000000)) {
            ld_rf_drop_locked(); event=-1;
        } else {
            event=!g_ld_rf.has_rect;
            g_ld_rf.now=r; g_ld_rf.ns=ns; g_ld_rf.has_rect=1;
        }
    }
    pthread_mutex_unlock(&g_ld_rf_lock);
    return event;
}
static inline int ld_rf_read(struct ld_rf_flight *out,uint64_t ns,uint64_t screen) {
    if(!ld_rf_tracking() || pthread_mutex_trylock(&g_ld_rf_lock)) return 0;
    int ok=g_ld_rf.has_rect && g_ld_rf.screen==screen && ns>=g_ld_rf.ns &&
        ns-g_ld_rf.ns<=UINT64_C(50000000);
    if(ok) *out=g_ld_rf;
    pthread_mutex_unlock(&g_ld_rf_lock);
    return ok;
}
static inline int ld_rf_read_root(struct ld_rf_flight *out,uint64_t ns,uint64_t screen,
                                  unsigned width,unsigned height) {
    unsigned fw=(unsigned)((screen>>16)&65535u),fh=(unsigned)((screen>>32)&65535u);
    return ((!fw&&!fh)||(fw==width&&fh==height)) &&
        ld_rf_read(out,ns,screen) &&
        ld_rf_fullscreen_pair(out->start,out->end,width,height);
}
static inline float ld_rf_tail_alpha(const struct ld_rf_flight *f) {
    double p=(f->start.w-f->now.w)/(f->start.w-f->end.w);
    if(!isfinite(p)||p>=1) return 1;
    if(p<=0.90) return 0;
    double q=(p-0.90)*10.0;
    return (float)(q*q*(3-2*q));
}
#endif
