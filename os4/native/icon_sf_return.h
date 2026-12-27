#ifndef LD_ICON_SF_RETURN_H
#define LD_ICON_SF_RETURN_H
/* UI -> raster: copied physical-pixel scalars only. A stale/missing/retargeted
 * SF flight is not an invitation to estimate progress from elapsed time. */
#include <math.h>
#include <stdint.h>
#include <pthread.h>
#include <stdatomic.h>
#include <string.h>
enum ld_rf_phase {
    LD_RF_IDLE = 0,
    LD_RF_FLYING = 1,
    LD_RF_LANDING = 2,
    LD_RF_HANDOFF = 3,
};
enum {
    LD_RF_FLY_FRESH_NS = UINT64_C(120000000),        /* 120ms sample freshness during flight */
    LD_RF_PREFLIGHT_FRESH_NS = UINT64_C(300000000),  /* 300ms pre-flight hide window before first rect */
    LD_RF_HANDOFF_TIMEOUT_NS = UINT64_C(150000000),  /* 150ms max handoff hold waiting for static icon */
    LD_RF_CLOCK_SKEW_NS = UINT64_C(10000000),        /* 10ms UI-vs-Raster clock race tolerance */
    LD_RF_VEL_MIN_DT_NS = UINT64_C(2000000),         /* 2ms min delta for velocity estimate */
    LD_RF_VEL_MAX_DT_NS = UINT64_C(50000000),        /* 50ms max delta for velocity estimate */
    LD_RF_LAND_FADE_NS = UINT64_C(160000000),        /* 160ms smoothstep landing fade-in */
    LD_RF_LAND_MIN_FADE_NS = UINT64_C(40000000),     /* 40ms minimum landing bridge */
    LD_RF_LAND_ARM_TIMEOUT_NS = UINT64_C(400000000), /* 400ms max wait for icon to unhide */
    LD_RF_LAND_HARD_TIMEOUT_NS = UINT64_C(350000000),/* 350ms hard cap after fade starts */
};
#define LD_RF_LEAD_PRESENT_S 0.022
struct ld_rf_rect { double cx,cy,w,h; };
struct ld_rf_flight {
    int64_t id;
    int64_t folder_id, item_id;
    uint64_t epoch;
    struct ld_rf_rect start,end,now,vel;
    uint64_t ns,screen;
    int has_rect, has_vel;
    int is_local;
    int phase;
    uint64_t land_armed_ns, fade_start_ns;
    int fade_complete_raster;
    float max_fly_alpha;
    float land_start_alpha;
};
static pthread_mutex_t g_ld_rf_lock=PTHREAD_MUTEX_INITIALIZER;
static struct ld_rf_flight g_ld_rf;
static uint64_t g_ld_rf_epoch, g_ld_rf_born, g_ld_rf_local_seq;
static atomic_int g_ld_rf_tracking=ATOMIC_VAR_INIT(0);
static atomic_int g_ld_rf_ready=ATOMIC_VAR_INIT(0);
/* The disabled AOT path reads only this word before jumping to the original. */
static atomic_int g_ld_rf_live __attribute__((used))=ATOMIC_VAR_INIT(0);
static atomic_uint g_ld_rf_live_epoch=ATOMIC_VAR_INIT(0);
static atomic_uint g_ld_rf_dpr_bits=ATOMIC_VAR_INIT(0);
static inline void ld_rf_set_dpr(float dpr) {
    if (isfinite(dpr) && dpr >= 0.5f && dpr <= 10.0f) {
        uint32_t bits = 0;
        memcpy(&bits, &dpr, sizeof bits);
        atomic_store_explicit(&g_ld_rf_dpr_bits, bits, memory_order_release);
    }
}
static inline float ld_rf_get_dpr(void) {
    uint32_t bits = atomic_load_explicit(&g_ld_rf_dpr_bits, memory_order_acquire);
    float d = 0.0f;
    memcpy(&d, &bits, sizeof d);
    return (isfinite(d) && d >= 0.5f && d <= 10.0f) ? d : 0.0f;
}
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
static inline int64_t ld_rf_next_local_id_locked(void) {
    ++g_ld_rf_local_seq;
    if (!g_ld_rf_local_seq) ++g_ld_rf_local_seq;
    return (INT64_C(1) << 40) | (int64_t)(g_ld_rf_local_seq & INT64_C(0xffffffffff));
}
static inline int ld_rf_preflight_fresh(uint64_t ns,uint64_t born) {
    return born && ((ns>=born && ns-born<=LD_RF_PREFLIGHT_FRESH_NS) ||
                    (ns<born && born-ns<=LD_RF_CLOCK_SKEW_NS));
}
static inline int ld_rf_handoff_fresh(uint64_t ns,uint64_t armed_ns) {
    return armed_ns && ((ns>=armed_ns && ns-armed_ns<=LD_RF_HANDOFF_TIMEOUT_NS) ||
                        (ns<armed_ns && armed_ns-ns<=LD_RF_CLOCK_SKEW_NS));
}
static inline int ld_rf_end_flying(void) {
    pthread_mutex_lock(&g_ld_rf_lock);
    int ended=ld_rf_tracking() && g_ld_rf.phase==LD_RF_FLYING;
    if (ended) ld_rf_drop_locked();
    pthread_mutex_unlock(&g_ld_rf_lock);
    return ended;
}
static inline int ld_rf_is_flying(void) {
    if (!ld_rf_tracking()) return 0;
    pthread_mutex_lock(&g_ld_rf_lock);
    int flying=ld_rf_tracking() && g_ld_rf.phase==LD_RF_FLYING;
    pthread_mutex_unlock(&g_ld_rf_lock);
    return flying;
}
static inline uint64_t ld_rf_flying_epoch(void) {
    if (!ld_rf_tracking()) return 0u;
    pthread_mutex_lock(&g_ld_rf_lock);
    uint64_t ep=(ld_rf_tracking() && g_ld_rf.phase==LD_RF_FLYING) ? g_ld_rf.epoch : 0u;
    pthread_mutex_unlock(&g_ld_rf_lock);
    return ep;
}
static inline int ld_rf_end_local(void) {
    pthread_mutex_lock(&g_ld_rf_lock);
    int ended=ld_rf_tracking() && g_ld_rf.is_local;
    if (ended) ld_rf_drop_locked();
    pthread_mutex_unlock(&g_ld_rf_lock);
    return ended;
}
static inline float ld_rf_clamp01(float v) {
    if (!isfinite(v) || v <= 0.0f) return 0.0f;
    return v >= 1.0f ? 1.0f : v;
}
static inline int ld_rf_land_locked(uint64_t ns) {
    if (g_ld_rf.has_rect && ns>=g_ld_rf_born) {
        if (g_ld_rf.folder_id>0) {
            ld_rf_drop_locked();
            return 0;
        }
        if (g_ld_rf.max_fly_alpha>=0.999f) {
            g_ld_rf.phase=LD_RF_HANDOFF;
            g_ld_rf.land_armed_ns=ns;
            g_ld_rf.now=g_ld_rf.end;
            g_ld_rf.has_vel=0;
            return 1;
        }
        g_ld_rf.phase=LD_RF_LANDING;
        g_ld_rf.land_start_alpha=ld_rf_clamp01(g_ld_rf.max_fly_alpha);
        g_ld_rf.land_armed_ns=ns;
        g_ld_rf.fade_start_ns=0;
        g_ld_rf.fade_complete_raster=0;
        return 1;
    }
    ld_rf_drop_locked();
    return 0;
}
static inline int ld_rf_land(int64_t id,uint64_t ns) {
    int armed=0;
    pthread_mutex_lock(&g_ld_rf_lock);
    if (ld_rf_tracking() && g_ld_rf.phase==LD_RF_FLYING && g_ld_rf.id==id) {
        armed=ld_rf_land_locked(ns);
    }
    pthread_mutex_unlock(&g_ld_rf_lock);
    return armed;
}
static inline int ld_rf_land_local(uint64_t ns) {
    int armed=0;
    pthread_mutex_lock(&g_ld_rf_lock);
    if (ld_rf_tracking() && g_ld_rf.phase==LD_RF_FLYING && g_ld_rf.is_local) {
        armed=ld_rf_land_locked(ns);
    }
    pthread_mutex_unlock(&g_ld_rf_lock);
    return armed;
}
static inline void ld_rf_complete_handoff(uint64_t epoch) {
    pthread_mutex_lock(&g_ld_rf_lock);
    if (ld_rf_tracking() && g_ld_rf.phase==LD_RF_HANDOFF && g_ld_rf.epoch==epoch) {
        ld_rf_drop_locked();
    }
    pthread_mutex_unlock(&g_ld_rf_lock);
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
        a.w>b.w*1.25 && a.h>b.h*1.25 &&
        a.w<=w*1.5 && a.h<=h*1.5 &&
        a.cx>=-0.5*w && a.cx<=1.5*w &&
        a.cy>=-0.5*h && a.cy<=1.5*h &&
        b.cx-b.w/2>=-2.0 && b.cy-b.h/2>=-2.0 &&
        b.cx+b.w/2<=w+2.0 && b.cy+b.h/2<=h+2.0;
}
static inline void ld_rf_begin_flight_locked(int64_t id, int type, struct ld_rf_rect a, struct ld_rf_rect b,
                               uint64_t screen,uint64_t ns,int64_t folder_id,int64_t item_id,int is_local) {
    unsigned w=(unsigned)((screen>>16)&65535u),h=(unsigned)((screen>>32)&65535u);
    ld_rf_drop_locked();
    if(id>=0 && type==2 && ns && (screen&255u)>=1 && (screen&255u)<=4 &&
       ld_rf_finite(a) && ld_rf_finite(b) &&
       a.w<=65535 && a.h<=65535 && b.w>=16 && b.w<=512 && b.h>=16 && b.h<=512 &&
       a.w>b.w*1.25 && a.h>b.h*1.25 && fabs(b.w-b.h)<=4 &&
       ((!w&&!h) || ld_rf_fullscreen_pair(a,b,w,h))) {
        g_ld_rf=(struct ld_rf_flight){
            .id=id,
            .folder_id=(folder_id>0)?folder_id:0,
            .item_id=(item_id>0)?item_id:0,
            .epoch=++g_ld_rf_epoch,
            .start=a,.end=b,.screen=screen,.is_local=!!is_local,.phase=LD_RF_FLYING};
        g_ld_rf_born=ns;
        atomic_store_explicit(&g_ld_rf_tracking,1,memory_order_release);
    }
}
static inline void ld_rf_begin_preflight_sf_locked(struct ld_rf_rect a, struct ld_rf_rect b,
                               uint64_t screen,uint64_t ns,int64_t folder_id,int64_t item_id) {
    unsigned w=(unsigned)((screen>>16)&65535u),h=(unsigned)((screen>>32)&65535u);
    ld_rf_drop_locked();
    if(ns && (screen&255u)>=1 && (screen&255u)<=4 &&
       ld_rf_finite(a) && ld_rf_finite(b) &&
       a.w<=65535 && a.h<=65535 && b.w>=16 && b.w<=512 && b.h>=16 && b.h<=512 &&
       a.w>b.w*1.25 && a.h>b.h*1.25 && fabs(b.w-b.h)<=4 &&
       ((!w&&!h) || ld_rf_fullscreen_pair(a,b,w,h))) {
        g_ld_rf=(struct ld_rf_flight){
            .id=-2,
            .folder_id=(folder_id>0)?folder_id:0,
            .item_id=(item_id>0)?item_id:0,
            .epoch=++g_ld_rf_epoch,
            .start=a,.end=b,.screen=screen,.is_local=0,.phase=LD_RF_FLYING};
        g_ld_rf_born=ns;
        atomic_store_explicit(&g_ld_rf_tracking,1,memory_order_release);
    }
}
static inline void ld_rf_begin_local_locked(struct ld_rf_rect a, struct ld_rf_rect b,
                               uint64_t screen,uint64_t ns,int64_t folder_id,int64_t item_id) {
    ld_rf_begin_flight_locked(ld_rf_next_local_id_locked(),2,a,b,screen,ns,folder_id,item_id,1);
}
static inline void ld_rf_begin_item_locked(int64_t id, int type, struct ld_rf_rect a, struct ld_rf_rect b,
                               uint64_t screen,uint64_t ns,int64_t folder_id,int64_t item_id) {
    ld_rf_begin_flight_locked(id,type,a,b,screen,ns,folder_id,item_id,0);
}
static inline void ld_rf_begin_locked(int64_t id, int type, struct ld_rf_rect a, struct ld_rf_rect b,
                               uint64_t screen,uint64_t ns) {
    ld_rf_begin_item_locked(id,type,a,b,screen,ns,0,0);
}
static inline void ld_rf_begin(int64_t id,int type,struct ld_rf_rect a,struct ld_rf_rect b,
                               uint64_t screen,uint64_t ns) {
    pthread_mutex_lock(&g_ld_rf_lock);
    ld_rf_begin_locked(id,type,a,b,screen,ns);
    pthread_mutex_unlock(&g_ld_rf_lock);
}
/* -1: invalidated, 1: first accepted rect, 0: unchanged/subsequent. */
static inline int ld_rf_update_locked(struct ld_rf_rect r,uint64_t ns) {
    if(!ld_rf_finite(r)||ns-g_ld_rf_born>UINT64_C(2000000000)) {
        ld_rf_drop_locked();
        return -1;
    }
    if(g_ld_rf.has_rect) {
        uint64_t dt_ns=ns-g_ld_rf.ns;
        if(dt_ns>=LD_RF_VEL_MIN_DT_NS && dt_ns<=LD_RF_VEL_MAX_DT_NS) {
            double inv_dt=1e9/(double)dt_ns;
            double vx=(r.cx-g_ld_rf.now.cx)*inv_dt;
            double vy=(r.cy-g_ld_rf.now.cy)*inv_dt;
            double vw=(r.w-g_ld_rf.now.w)*inv_dt;
            double vh=(r.h-g_ld_rf.now.h)*inv_dt;
            if(isfinite(vx)&&isfinite(vy)&&isfinite(vw)&&isfinite(vh)) {
                if(!g_ld_rf.has_vel) {
                    g_ld_rf.vel=(struct ld_rf_rect){vx,vy,vw,vh};
                    g_ld_rf.has_vel=1;
                } else {
                    g_ld_rf.vel.cx=0.65*vx+0.35*g_ld_rf.vel.cx;
                    g_ld_rf.vel.cy=0.65*vy+0.35*g_ld_rf.vel.cy;
                    g_ld_rf.vel.w =0.65*vw+0.35*g_ld_rf.vel.w;
                    g_ld_rf.vel.h =0.65*vh+0.35*g_ld_rf.vel.h;
                }
            }
        } else if(dt_ns>LD_RF_VEL_MAX_DT_NS) {
            g_ld_rf.has_vel=0;
        }
    }
    int event=!g_ld_rf.has_rect;
    g_ld_rf.now=r; g_ld_rf.ns=ns; g_ld_rf.has_rect=1;
    return event;
}
static inline int ld_rf_update(int64_t id,struct ld_rf_rect r,uint64_t ns) {
    if(!ld_rf_tracking()) return 0;
    int event=0;
    pthread_mutex_lock(&g_ld_rf_lock);
    if(g_ld_rf.phase==LD_RF_FLYING && g_ld_rf.id==id && ns>=g_ld_rf_born && ns>g_ld_rf.ns) {
        event=ld_rf_update_locked(r,ns);
    }
    pthread_mutex_unlock(&g_ld_rf_lock);
    return event;
}
static inline int ld_rf_update_local(struct ld_rf_rect r,uint64_t ns) {
    if(!ld_rf_tracking()) return 0;
    int event=0;
    pthread_mutex_lock(&g_ld_rf_lock);
    if(g_ld_rf.phase==LD_RF_FLYING && g_ld_rf.is_local && ns>=g_ld_rf_born && ns>g_ld_rf.ns) {
        event=ld_rf_update_locked(r,ns);
    }
    pthread_mutex_unlock(&g_ld_rf_lock);
    return event;
}
static inline int ld_rf_fly_fresh(uint64_t ns,uint64_t sample_ns) {
    return (ns>=sample_ns && ns-sample_ns<=LD_RF_FLY_FRESH_NS) ||
           (ns<sample_ns && sample_ns-ns<=LD_RF_CLOCK_SKEW_NS);
}
static inline int ld_rf_read(struct ld_rf_flight *out,uint64_t ns,uint64_t screen) {
    if(!ld_rf_tracking()) return 0;
    pthread_mutex_lock(&g_ld_rf_lock);
    int ok=0;
    if(g_ld_rf.phase==LD_RF_FLYING) {
        if(g_ld_rf.has_rect) {
            ok=g_ld_rf.screen==screen && ld_rf_fly_fresh(ns,g_ld_rf.ns);
        } else if(g_ld_rf.screen==screen && ld_rf_preflight_fresh(ns,g_ld_rf_born)) {
            ok=1;
        } else if(ns>g_ld_rf_born && ns-g_ld_rf_born>LD_RF_PREFLIGHT_FRESH_NS) {
            ld_rf_drop_locked();
        }
    } else if(g_ld_rf.phase==LD_RF_HANDOFF) {
        if(g_ld_rf.screen==screen && ld_rf_handoff_fresh(ns,g_ld_rf.land_armed_ns)) {
            ok=1;
        } else if(ns>g_ld_rf.land_armed_ns && ns-g_ld_rf.land_armed_ns>LD_RF_HANDOFF_TIMEOUT_NS) {
            ld_rf_drop_locked();
        }
    } else if(g_ld_rf.phase==LD_RF_LANDING) {
        if(g_ld_rf.screen==screen && ns>=g_ld_rf.land_armed_ns && !g_ld_rf.fade_complete_raster) {
            int expired=(g_ld_rf.fade_start_ns==0)
                ? (ns-g_ld_rf.land_armed_ns>LD_RF_LAND_ARM_TIMEOUT_NS)
                : (ns-g_ld_rf.fade_start_ns>LD_RF_LAND_HARD_TIMEOUT_NS);
            if(expired) ld_rf_drop_locked();
            else ok=1;
        }
    }
    if(ok) *out=g_ld_rf;
    pthread_mutex_unlock(&g_ld_rf_lock);
    return ok;
}
static inline double ld_rf_ln(double x) {
    /* Exact-enough natural log for x in [1.0, 4.0] without libm. */
    static const double ln2=0.69314718055994530942;
    double k=0.0;
    while(x>1.4142135623730951) { x*=0.5; k+=1.0; }
    while(x<0.7071067811865476) { x*=2.0; k-=1.0; }
    double t=(x-1.0)/(x+1.0), t2=t*t;
    double poly=t*(1.0+t2*(1.0/3.0+t2*(1.0/5.0+t2*(1.0/7.0+t2*(1.0/9.0)))));
    return k*ln2+2.0*poly;
}
static inline float ld_rf_fly_alpha(const struct ld_rf_flight *f) {
    if(!f || !ld_rf_finite(f->start) || !ld_rf_finite(f->end) || !ld_rf_finite(f->now))
        return 0.0f;
    double end_area=f->end.w*f->end.h;
    double start_area=f->start.w*f->start.h;
    double now_area=f->now.w*f->now.h;
    if(!(end_area>0.0 && start_area>0.0 && now_area>0.0)) return 0.0f;
    double ratio=sqrt(now_area/end_area);
    double start_ratio=sqrt(start_area/end_area);
    if(!isfinite(ratio) || !isfinite(start_ratio)) return 0.0f;
    const double lo=1.06;
    double hi=fmin(4.0,fmax(1.5,start_ratio*0.85));
    if(ratio<=lo) return 1.0f;
    if(ratio>=hi) return 0.0f;
    double denom=ld_rf_ln(hi/lo);
    if(!(denom>0.0)) return 1.0f;
    double q=ld_rf_ln(hi/ratio)/denom;
    if(q<=0.0) return 0.0f;
    if(q>=1.0) return 1.0f;
    return (float)(q*q*(3.0-2.0*q));
}
static inline float ld_rf_fly_step(uint64_t epoch,float raw_alpha) {
    float a=ld_rf_clamp01(raw_alpha);
    pthread_mutex_lock(&g_ld_rf_lock);
    if(ld_rf_tracking() && g_ld_rf.phase==LD_RF_FLYING && g_ld_rf.epoch==epoch) {
        if(a>g_ld_rf.max_fly_alpha) g_ld_rf.max_fly_alpha=a;
        a=g_ld_rf.max_fly_alpha;
    }
    pthread_mutex_unlock(&g_ld_rf_lock);
    return a;
}
static inline float ld_rf_landing_step(uint64_t epoch,uint64_t ns) {
    float alpha=1.0f;
    pthread_mutex_lock(&g_ld_rf_lock);
    if(!ld_rf_tracking() || g_ld_rf.phase!=LD_RF_LANDING || g_ld_rf.epoch!=epoch) {
        pthread_mutex_unlock(&g_ld_rf_lock);
        return 1.0f;
    }
    float start_a=ld_rf_clamp01(g_ld_rf.land_start_alpha);
    if(g_ld_rf.fade_start_ns==0) {
        g_ld_rf.fade_start_ns=ns;
        alpha=start_a;
    } else {
        uint64_t dur_ns=(uint64_t)((1.0f-start_a)*(float)LD_RF_LAND_FADE_NS);
        if(dur_ns<LD_RF_LAND_MIN_FADE_NS) dur_ns=LD_RF_LAND_MIN_FADE_NS;
        uint64_t elapsed=ns>g_ld_rf.fade_start_ns ? (ns-g_ld_rf.fade_start_ns) : 0;
        if(elapsed>=dur_ns) {
            g_ld_rf.fade_complete_raster=1;
            ld_rf_drop_locked();
            alpha=1.0f;
        } else {
            float q=(float)elapsed/(float)dur_ns;
            alpha=start_a+(1.0f-start_a)*(q*q*(3.0f-2.0f*q));
        }
    }
    pthread_mutex_unlock(&g_ld_rf_lock);
    return alpha;
}
static inline double ld_rf_exp_neg(double u) {
    if(!(u>0.0)) return 1.0;
    if(u>8.0) u=8.0;
    double s=u*0.25;
    double d=1.0+s*(1.0+s*(0.5+s*((1.0/6.0)+s*(1.0/24.0))));
    double r=1.0/d;
    r*=r;
    r*=r;
    return r;
}
static inline double ld_rf_predict_axis(double now,double end,double vel,double dt) {
    if(!isfinite(now)||!isfinite(end)||!isfinite(vel)||!isfinite(dt)||dt<=0.0)
        return now;
    double err=now-end;
    if(fabs(err)>1.0 && vel*err<0.0) {
        double k=-vel/err;
        double u=k*dt;
        if(u>1.5) u=1.5;
        return end+err*ld_rf_exp_neg(u);
    }
    double sdt=dt<0.012 ? dt : 0.012;
    double step=vel*sdt;
    if(step<-8.0) step=-8.0;
    else if(step>8.0) step=8.0;
    return now+step;
}
static inline void ld_rf_predict_pose(const struct ld_rf_flight *f,uint64_t raster_ns,
                                      struct ld_rf_rect *out) {
    if(!f || !out) return;
    if(f->is_local || !f->has_vel || !ld_rf_finite(f->now) || !ld_rf_finite(f->end)) {
        *out=f->now;
        return;
    }
    double dt_elapsed=(raster_ns>f->ns) ? ((double)(raster_ns-f->ns)*1e-9) : 0.0;
    if(dt_elapsed>0.040) dt_elapsed=0.040;
    double dt=dt_elapsed+LD_RF_LEAD_PRESENT_S;
    if(dt>0.045) dt=0.045;
    double cx=ld_rf_predict_axis(f->now.cx,f->end.cx,f->vel.cx,dt);
    double cy=ld_rf_predict_axis(f->now.cy,f->end.cy,f->vel.cy,dt);
    double w =ld_rf_predict_axis(f->now.w, f->end.w, f->vel.w, dt);
    double h =ld_rf_predict_axis(f->now.h, f->end.h, f->vel.h, dt);
    double min_w=fmin(f->end.w*0.85,f->now.w);
    double min_h=fmin(f->end.h*0.85,f->now.h);
    if(w<min_w) w=min_w;
    if(h<min_h) h=min_h;
    *out=(struct ld_rf_rect){cx,cy,w,h};
}
static inline int ld_rf_needs_frame(uint64_t ns,uint64_t screen) {
    if(!atomic_load_explicit(&g_ld_rf_live,memory_order_acquire) || !ld_rf_tracking()) return 0;
    int need=0;
    pthread_mutex_lock(&g_ld_rf_lock);
    if(ld_rf_tracking()) {
        if(g_ld_rf.phase==LD_RF_FLYING) {
            need=!g_ld_rf.is_local && g_ld_rf.has_rect && g_ld_rf.screen==screen && ld_rf_fly_fresh(ns,g_ld_rf.ns);
        } else if(g_ld_rf.phase==LD_RF_LANDING) {
            if(g_ld_rf.fade_complete_raster || g_ld_rf.screen!=screen || ns<g_ld_rf.land_armed_ns) {
                ld_rf_drop_locked();
            } else {
                int expired=(g_ld_rf.fade_start_ns==0)
                    ? (ns-g_ld_rf.land_armed_ns>LD_RF_LAND_ARM_TIMEOUT_NS)
                    : (ns-g_ld_rf.fade_start_ns>LD_RF_LAND_HARD_TIMEOUT_NS);
                if(expired) ld_rf_drop_locked();
                else need=1;
            }
        }
    }
    pthread_mutex_unlock(&g_ld_rf_lock);
    return need;
}
static inline int ld_rf_landing_needs_frame(uint64_t ns,uint64_t screen) {
    if(!atomic_load_explicit(&g_ld_rf_live,memory_order_acquire) || !ld_rf_tracking()) return 0;
    int need=0;
    pthread_mutex_lock(&g_ld_rf_lock);
    if(ld_rf_tracking() && g_ld_rf.phase==LD_RF_LANDING) {
        if(g_ld_rf.fade_complete_raster || g_ld_rf.screen!=screen || ns<g_ld_rf.land_armed_ns) {
            ld_rf_drop_locked();
        } else {
            int expired=(g_ld_rf.fade_start_ns==0)
                ? (ns-g_ld_rf.land_armed_ns>LD_RF_LAND_ARM_TIMEOUT_NS)
                : (ns-g_ld_rf.fade_start_ns>LD_RF_LAND_HARD_TIMEOUT_NS);
            if(expired) ld_rf_drop_locked();
            else need=1;
        }
    }
    pthread_mutex_unlock(&g_ld_rf_lock);
    return need;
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
