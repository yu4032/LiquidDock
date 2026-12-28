#ifndef LD_PREVIEW_LATTICE_H
#define LD_PREVIEW_LATTICE_H
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <pthread.h>
#include <time.h>
#define LD_PREVIEW_LATTICE_SLOTS 64u
#define LD_PREVIEW_MODEL_WAYS 4u
_Static_assert((LD_PREVIEW_LATTICE_SLOTS&(LD_PREVIEW_LATTICE_SLOTS-1u))==0 &&
               LD_PREVIEW_LATTICE_SLOTS%LD_PREVIEW_MODEL_WAYS==0,"preview model buckets must be power-of-two");
#define LD_PREVIEW_REFERENCE_DP 1
#define LD_PREVIEW_LATTICE_CHILDREN 32u
struct ld_preview_lattice {
    float origin[2],pitch[2],size[2];
    uint32_t dims, mask;
};
struct ld_preview_mini { float origin[2],pitch[2],size[2]; uint32_t mask; };
struct ld_preview_rect { double x,y,w,h; };
struct ld_preview_view {
    int64_t id;
    uint64_t generation;
    double fw,fh,ph,pv;
    unsigned count,direction,actual_build;
    float reference_icon_dp;
    uint32_t seen,normal;
    int64_t item_id[LD_PREVIEW_LATTICE_CHILDREN]; /* scalar model IDs only */
    struct ld_preview_rect rect[LD_PREVIEW_LATTICE_CHILDREN];
};
static struct ld_preview_view g_preview_views[LD_PREVIEW_LATTICE_SLOTS];
static struct ld_preview_lattice g_preview_encoded[LD_PREVIEW_LATTICE_SLOTS][2];
static int g_preview_encoded_ok[LD_PREVIEW_LATTICE_SLOTS][2];
static struct ld_preview_mini g_preview_encoded_mini[LD_PREVIEW_LATTICE_SLOTS];
static pthread_mutex_t g_preview_views_lock=PTHREAD_MUTEX_INITIALIZER;
static int g_preview_lattice_enabled;
static uint64_t g_preview_layout_generation;
/* Aim to follow observed settlement, not the short FSP clipping timer.
 * The arm producer is existing UI touch code; only scalar IDs are published
 * to raster as a conservative fallback when an immutable clone is absent. */
#define LD_PREVIEW_MOTION_TRACKING 1
#define LD_PREVIEW_ARM_SLOTS 4u
struct ld_preview_arm {int64_t id;uint64_t serial,version,last_ms;};
static __thread struct ld_preview_arm g_preview_arms[LD_PREVIEW_ARM_SLOTS];
static __thread uint64_t g_preview_arm_serial;
static int64_t g_preview_tracked_ids[LD_PREVIEW_ARM_SLOTS];
static uint64_t g_preview_motion_overflow_until;
static inline void ld_preview_motion_track(int64_t id,uint64_t now){
    if(id<=0||!__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE))return;
    unsigned empty=LD_PREVIEW_ARM_SLOTS;
    for(unsigned i=0;i<LD_PREVIEW_ARM_SLOTS;i++){
        struct ld_preview_arm *a=&g_preview_arms[i];
        if(a->id==id){a->last_ms=now;if(!++a->version)++a->version;return;}
        if(!a->id&&empty==LD_PREVIEW_ARM_SLOTS)empty=i;
    }
    if(empty==LD_PREVIEW_ARM_SLOTS){__atomic_store_n(&g_preview_motion_overflow_until,now+3000u,__ATOMIC_RELEASE);return;}
    uint64_t serial=++g_preview_arm_serial;if(!serial)serial=++g_preview_arm_serial;
    g_preview_arms[empty]=(struct ld_preview_arm){id,serial,1,now};
    __atomic_store_n(&g_preview_tracked_ids[empty],id,__ATOMIC_RELEASE);
}
static inline void ld_preview_motion_untrack(unsigned i){
    if(i>=LD_PREVIEW_ARM_SLOTS)return;
    int64_t expected=g_preview_arms[i].id;
    memset(&g_preview_arms[i],0,sizeof g_preview_arms[i]);
    if(expected)__atomic_compare_exchange_n(&g_preview_tracked_ids[i],&expected,0,0,__ATOMIC_RELEASE,__ATOMIC_RELAXED);
}
static inline int ld_preview_motion_is_tracked(int64_t id){
    if(id<=0)return 0;
    for(unsigned i=0;i<LD_PREVIEW_ARM_SLOTS;i++)if(__atomic_load_n(&g_preview_tracked_ids[i],__ATOMIC_ACQUIRE)==id)return 1;
    uint64_t until=__atomic_load_n(&g_preview_motion_overflow_until,__ATOMIC_ACQUIRE);
    if(until){struct timespec ts;if(clock_gettime(CLOCK_MONOTONIC,&ts)==0){uint64_t now=(uint64_t)ts.tv_sec*1000u+(uint64_t)ts.tv_nsec/1000000u;return now<=until;}}
    return 0;
}

static inline unsigned ld_preview_direction_result(uintptr_t null_value,uintptr_t returned) {
    if(!null_value) return 0;
    if(returned==null_value+0x20u) return 2;
    if(returned==null_value+0x30u) return 1;
    return 0;
}
static inline unsigned ld_preview_slot(int64_t id) {
    unsigned hash=(unsigned)((uint64_t)id ^ ((uint64_t)id>>9));
    return (hash&(LD_PREVIEW_LATTICE_SLOTS/LD_PREVIEW_MODEL_WAYS-1u))*LD_PREVIEW_MODEL_WAYS;
}
/* Caller owns g_preview_views_lock. Keep exact models in separate ways
 * without growing cache or LayerTree packets. Only when a bucket is full,
 * discard its oldest untracked snapshot; never displace an animating model. */
static inline unsigned ld_preview_find_slot_locked(int64_t id,int create){
    if(id<=0)return LD_PREVIEW_LATTICE_SLOTS;
    unsigned base=ld_preview_slot(id),vacant=LD_PREVIEW_LATTICE_SLOTS,oldest=LD_PREVIEW_LATTICE_SLOTS;
    for(unsigned i=base;i<base+LD_PREVIEW_MODEL_WAYS;i++){
        const struct ld_preview_view *v=&g_preview_views[i];
        if(v->id==id)return i;
        if(!v->id&&vacant==LD_PREVIEW_LATTICE_SLOTS)vacant=i;
        else if(create&&v->id&&!ld_preview_motion_is_tracked(v->id)&&(oldest==LD_PREVIEW_LATTICE_SLOTS||v->generation<g_preview_views[oldest].generation))oldest=i;
    }
    return create?(vacant<LD_PREVIEW_LATTICE_SLOTS?vacant:oldest):LD_PREVIEW_LATTICE_SLOTS;
}
/* Preview rendering covers all genuine large folders, including stock
 * single-axis spans. Paging motion has its own narrower policy. */
static inline int ld_preview_large_span(int64_t sx,int64_t sy) {
    return sx>=1&&sx<=32&&sy>=1&&sy<=32&&(sx>1||sy>1);
}
static inline uint32_t ld_preview_bits(unsigned n) {
    return n>=32?UINT32_MAX:(1u<<n)-1u;
}
static inline void ld_preview_lattice_reset(int64_t id) {
    if (id<=0 || !__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE)) return;
    pthread_mutex_lock(&g_preview_views_lock);
    unsigned slot=ld_preview_find_slot_locked(id,0);
    if(slot<LD_PREVIEW_LATTICE_SLOTS){
        memset(&g_preview_views[slot],0,sizeof g_preview_views[slot]);
        memset(g_preview_encoded_ok[slot],0,sizeof g_preview_encoded_ok[slot]);
        memset(&g_preview_encoded_mini[slot],0,sizeof g_preview_encoded_mini[slot]);
    }
    pthread_mutex_unlock(&g_preview_views_lock);
}
static inline int ld_preview_axis(const double values[32],unsigned n,
                                  double *origin,double *pitch,unsigned *cells) {
    double min=values[0],max=min,gap=1e9;
    for(unsigned i=0;i<n;i++) {
        if(values[i]<min)min=values[i];
        if(values[i]>max)max=values[i];
        for(unsigned j=0;j<i;j++) {
            double d=fabs(values[i]-values[j]);
            if(d>0.25 && d<gap)gap=d;
        }
    }
    *origin=min;
    if(max-min<0.25){*pitch=1.0;*cells=1;return 1;}
    if(gap<=0.25 || gap>max-min+0.25)return 0;
    double q=(max-min)/gap;
    if(!isfinite(q)||q>=32.0)return 0;
    unsigned k=(unsigned)llround(q);
    if(k>=32 || fabs(q-k)*gap>0.25)return 0;
    for(unsigned i=0;i<n;i++) {
        double j=(values[i]-min)/gap;
        if(fabs(j-round(j))*gap>0.25)return 0;
    }
    *cells=k+1;*pitch=gap;return 1;
}
/* 1383 stock BigFolderCommonStrategy writes all actual rects, including
 * empty bottom-right mini slots. Only a complete regular 2x2 small geometry
 * group is admitted; occupancy comes from the same checked current list. */
static inline int ld_preview_encode_mini(const struct ld_preview_view *v,struct ld_preview_mini *out,uint32_t *source_mask) {
    memset(out,0,sizeof *out);if(source_mask)*source_mask=0;
    if(!v||v->direction<1||v->direction>2||v->count<4||v->count>32||
       v->seen!=ld_preview_bits(v->count)||!isfinite(v->fw)||!isfinite(v->fh)||v->fw<10||v->fh<10)return 0;
    double biggest=0;
    for(unsigned i=0;i<v->count;i++){
        const struct ld_preview_rect *r=&v->rect[i];
        if(!isfinite(r->w)||!isfinite(r->h)||r->w<0||r->h<0)return 0;
        biggest=fmax(biggest,r->w*r->h);
    }
    if(biggest<25)return 0;
    unsigned n=0,idx[4];double xs[32]={0},ys[32]={0},w=0,h=0;
    for(unsigned i=0;i<v->count;i++){
        const struct ld_preview_rect *r=&v->rect[i];double area=r->w*r->h;
        if(area>=biggest*.49)continue;
        if(r->w<3||r->h<3||n>=4)return 0;
        if(!n){w=r->w;h=r->h;}else if(fabs(r->w-w)>.25||fabs(r->h-h)>.25)return 0;
        double x=r->x-v->ph,y=r->y-v->pv;
        if(!isfinite(x)||!isfinite(y)||x<0||y<0||x+w>v->fw+.25||y+h>v->fh+.25)return 0;
        /* A native special layout may place one final full icon over the mini
         * cluster. That is not a second 2x2 group; do not double-render it. */
        for(unsigned j=0;j<v->count;j++)if((v->normal&(1u<<j))&&v->rect[j].w*v->rect[j].h>=biggest*.49){
            const struct ld_preview_rect *q=&v->rect[j];
            if(r->x<q->x+q->w-.25&&r->x+r->w>q->x+.25&&r->y<q->y+q->h-.25&&r->y+r->h>q->y+.25)return 0;
        }
        if(v->direction==2)x=v->fw-x-w;
        xs[n]=x+w*.5;ys[n]=y+h*.5;idx[n++]=i;
    }
    if(n!=4)return 0;
    double ox,oy,px,py;unsigned cols,rows;
    if(!ld_preview_axis(xs,4,&ox,&px,&cols)||!ld_preview_axis(ys,4,&oy,&py,&rows)||cols!=2||rows!=2||px<w-.25||py<h-.25)return 0;
    uint32_t occupied=0,seen=0,sm=0;
    for(unsigned i=0;i<4;i++){
        unsigned x=(unsigned)llround((xs[i]-ox)/px),y=(unsigned)llround((ys[i]-oy)/py);
        if(x>1||y>1)return 0;
        uint32_t bit=1u<<(y*2+x);
        if(seen&bit)return 0;
        seen|=bit;
        if(v->normal&(1u<<idx[i])){occupied|=bit;sm|=1u<<idx[i];}
    }
    if(seen!=15u||!occupied)return 0;
    out->origin[0]=(float)(ox/v->fw);out->origin[1]=(float)(oy/v->fh);
    out->pitch[0]=(float)(px/v->fw);out->pitch[1]=(float)(py/v->fh);
    out->size[0]=(float)(w/v->fw);out->size[1]=(float)(h/v->fh);out->mask=occupied;
    if(source_mask)*source_mask=sm;
    return 1;
}
/* Alternate compact UBO: origin signed normalized over [-2,2], positive
 * pitch/size UNORM16. No new bytes, no change to legacy single grid. */
static inline int ld_preview_pack_pair(const float p[2],int origin,uint32_t *out){
    if(!isfinite(p[0])||!isfinite(p[1]))return 0;
    if(origin){if(fabsf(p[0])>2||fabsf(p[1])>2)return 0;
        uint32_t x=(uint16_t)(int16_t)lroundf(p[0]*16383.5f),y=(uint16_t)(int16_t)lroundf(p[1]*16383.5f);*out=x|(y<<16);}
    else {if(p[0]<=0||p[1]<=0||p[0]>1||p[1]>1)return 0;
        uint32_t x=(uint32_t)lroundf(p[0]*65535),y=(uint32_t)lroundf(p[1]*65535);if(!x||!y)return 0;*out=x|(y<<16);}
    return 1;
}
/* A common one-pass SDF cannot blend overlapping full and mini cells. Use
 * actual occupied rect support + a conservative 1dp AA gap per axis. This
 * is evaluated at UI publish or frozen motion build, never per fragment. */
static inline int ld_preview_groups_disjoint(const struct ld_preview_lattice *main,const struct ld_preview_mini *mini,double fw,double fh){
    unsigned c=main->dims&255u,r=(main->dims>>8)&255u;
    if(!c||!r||c>32||r>32||c*r>32||fw<=0||fh<=0)return 0;
    for(unsigned i=0;i<c*r;i++)if(main->mask&(1u<<i)){
        double mx=main->origin[0]+(i%c)*main->pitch[0],my=main->origin[1]+(i/c)*main->pitch[1];
        for(unsigned j=0;j<4;j++)if(mini->mask&(1u<<j)){
            double x=mini->origin[0]+(j&1)*mini->pitch[0],y=mini->origin[1]+(j>>1)*mini->pitch[1];
            if(fabs(mx-x)<.5*(main->size[0]+mini->size[0])+1.0/fw&&
               fabs(my-y)<.5*(main->size[1]+mini->size[1])+1.0/fh)return 0;
        }
    }
    return 1;
}
static inline int ld_preview_pack_compact(const struct ld_preview_lattice *main,const struct ld_preview_mini *mini,uint32_t out[8]){
    unsigned c=main->dims&255u,r=(main->dims>>8)&255u;
    if(!c||!r||c>32||r>32||c*r>32||!main->mask||!mini->mask||mini->mask>15u)return 0;
    if(!ld_preview_pack_pair(main->origin,1,&out[0])||!ld_preview_pack_pair(main->pitch,0,&out[1])||!ld_preview_pack_pair(main->size,0,&out[2])||
       !ld_preview_pack_pair(mini->origin,1,&out[5])||!ld_preview_pack_pair(mini->pitch,0,&out[6])||!ld_preview_pack_pair(mini->size,0,&out[7]))return 0;
    out[3]=(c-1u)|((r-1u)<<5)|(mini->mask<<10)|(main->dims&0xffff0000u);out[4]=main->mask;return 1;
}
static inline int ld_preview_encode(const struct ld_preview_view *v,int direction,
                                    float rw,float rh,struct ld_preview_lattice *out) {
    memset(out,0,sizeof *out);
    if(direction<1||direction>2||v->count==0||v->count>32||
       v->seen!=ld_preview_bits(v->count)||!v->normal||
       !isfinite(rw)||!isfinite(rh)||fabs(rw-v->fw)>0.75||fabs(rh-v->fh)>0.75||
       v->fw<10.0||v->fh<10.0) return 0;
    double biggest=0.0,w=0,h=0;
    for(unsigned i=0;i<v->count;i++) {
        const struct ld_preview_rect *r=&v->rect[i];
        if(r->w*r->h>biggest){biggest=r->w*r->h;w=r->w;h=r->h;}
    }
    if(w<5||h<5)return 0;
    double xs[32],ys[32];unsigned n=0;
    for(unsigned i=0;i<v->count;i++) if(v->normal&(1u<<i)) {
        const struct ld_preview_rect *r=&v->rect[i];
        /* The mini-thumbnail cluster is encoded independently; this lattice
         * contains only uniform, full-size child bodies. */
        if(r->w*r->h<biggest*0.49) continue;
        if(fabs(r->w-w)>0.25||fabs(r->h-h)>0.25) return 0;
        double x=r->x-v->ph,y=r->y-v->pv;
        if(!isfinite(x)||!isfinite(y)||x<0||y<0||x+w>v->fw+0.25||y+h>v->fh+0.25)return 0;
        if(direction==2)x=v->fw-x-w;
        xs[n]=x+w*0.5;ys[n]=y+h*0.5;n++;
    }
    if(!n)return 0;
    double ox,oy,px,py;unsigned cols,rows;
    if(!ld_preview_axis(xs,n,&ox,&px,&cols)||!ld_preview_axis(ys,n,&oy,&py,&rows)||
        cols*rows>32||(cols>1&&px<w-0.25)||(rows>1&&py<h-0.25)) return 0;
    uint32_t mask=0;
    for(unsigned i=0;i<n;i++) {
        unsigned x=(unsigned)llround((xs[i]-ox)/px),y=(unsigned)llround((ys[i]-oy)/py);
        if(x>=cols||y>=rows)return 0;
        uint32_t bit=1u<<(y*cols+x);
        if(mask&bit)return 0;
        mask|=bit;
    }
    out->origin[0]=(float)(ox/v->fw);out->origin[1]=(float)(oy/v->fh);
    out->pitch[0]=(float)(px/v->fw);out->pitch[1]=(float)(py/v->fh);
    out->size[0]=(float)(w/v->fw);out->size[1]=(float)(h/v->fh);
    out->dims=cols|(rows<<8);out->mask=mask;
    return 1;
}
/* Value semantics, not padding or generation. Equal geometry with different
 * actual model IDs is a new page. */
static inline int ld_preview_view_equal(const struct ld_preview_view *a,const struct ld_preview_view *b){
    return a->id==b->id&&a->fw==b->fw&&a->fh==b->fh&&a->ph==b->ph&&a->pv==b->pv&&
        a->count==b->count&&a->direction==b->direction&&a->actual_build==b->actual_build&&a->reference_icon_dp==b->reference_icon_dp&&
        a->seen==b->seen&&a->normal==b->normal&&
        !memcmp(a->item_id,b->item_id,sizeof a->item_id)&&!memcmp(a->rect,b->rect,sizeof a->rect);
}
static inline int ld_preview_lattice_publish(const struct ld_preview_view *v) {
    if(v->id<=0||v->direction<1||v->direction>2)return 0;
    struct ld_preview_lattice l;
    int fit=ld_preview_encode(v,(int)v->direction,(float)v->fw,(float)v->fh,&l);
    struct ld_preview_mini mini;ld_preview_encode_mini(v,&mini,NULL);
    if(mini.mask&&(!fit||!ld_preview_groups_disjoint(&l,&mini,v->fw,v->fh)))mini.mask=0;
    pthread_mutex_lock(&g_preview_views_lock);
    unsigned slot=ld_preview_find_slot_locked(v->id,1);
    if(slot==LD_PREVIEW_LATTICE_SLOTS){pthread_mutex_unlock(&g_preview_views_lock);return 0;}
    uint64_t gen=g_preview_views[slot].generation;
    if(!gen||!ld_preview_view_equal(&g_preview_views[slot],v)){gen=++g_preview_layout_generation;if(!gen)gen=++g_preview_layout_generation;}
    g_preview_views[slot]=*v;g_preview_views[slot].generation=gen;g_preview_encoded_mini[slot]=mini;
    memset(g_preview_encoded_ok[slot],0,sizeof(g_preview_encoded_ok[slot]));
    if(fit) {g_preview_encoded[slot][v->direction-1]=l;g_preview_encoded_ok[slot][v->direction-1]=1;}
    pthread_mutex_unlock(&g_preview_views_lock);
    return fit;
}
/* Same-lock exact semantic generation, geometry, reference. Known but unfit
 * is returned in *view for an invalid packet marker. */
static inline int ld_preview_lattice_capture(int64_t id,struct ld_preview_view *view,
                                               struct ld_preview_lattice *lattice,float *reference_dp){
    memset(view,0,sizeof *view);memset(lattice,0,sizeof *lattice);if(reference_dp)*reference_dp=0.f;
    if(id<=0||!__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE)||pthread_mutex_lock(&g_preview_views_lock)!=0)return 0;
    unsigned s=ld_preview_find_slot_locked(id,0);int fit=0;
    const struct ld_preview_view *v=s<LD_PREVIEW_LATTICE_SLOTS?&g_preview_views[s]:NULL;
    if(v&&v->generation){
        *view=*v;if(reference_dp)*reference_dp=v->reference_icon_dp;
        unsigned d=v->direction;
        if(d>=1&&d<=2&&g_preview_encoded_ok[s][d-1]){*lattice=g_preview_encoded[s][d-1];fit=1;}
    }
    pthread_mutex_unlock(&g_preview_views_lock);return fit;
}
static inline int ld_preview_lattice_has_snapshot(int64_t id) {
    if(pthread_mutex_lock(&g_preview_views_lock)!=0)return 0;
    unsigned slot=ld_preview_find_slot_locked(id,0);
    const struct ld_preview_view *v=slot<LD_PREVIEW_LATTICE_SLOTS?&g_preview_views[slot]:NULL;
    int has=v&&v->direction>=1&&v->direction<=2&&g_preview_encoded_ok[slot][v->direction-1];
    pthread_mutex_unlock(&g_preview_views_lock);
    return has;
}
static inline int ld_preview_lattice_size_candidate(double width,double height) {
    if(!isfinite(width)||!isfinite(height)||width<=0||height<=0||
       pthread_mutex_lock(&g_preview_views_lock)!=0)return 0;
    int found=0;
    for(unsigned i=0;i<LD_PREVIEW_LATTICE_SLOTS;i++){
        const struct ld_preview_view *v=&g_preview_views[i];
        if(v->id>0&&v->direction>=1&&v->direction<=2&&g_preview_encoded_ok[i][v->direction-1]&&
           fabs(width-v->fw)<=fmax(2.0,v->fw*0.05)&&fabs(height-v->fh)<=fmax(2.0,v->fh*0.05)){found=1;break;}
    }
    pthread_mutex_unlock(&g_preview_views_lock);
    return found;
}
static inline int ld_preview_lattice_get_full(int64_t id,float rw,float rh,struct ld_preview_lattice *out,
                                                         float *reference_dp,struct ld_preview_mini *mini) {
    if(mini)memset(mini,0,sizeof *mini);
    if(reference_dp)*reference_dp=0.f;
    if(id<=0||!__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE))return 0;
    /* The writer precomputes encoding outside the mutex. Only a bounded
     * POD snapshot is copied inside; contention is not missing geometry. */
    if(pthread_mutex_lock(&g_preview_views_lock)!=0)return 0;
    unsigned slot=ld_preview_find_slot_locked(id,0);
    const struct ld_preview_view *v=slot<LD_PREVIEW_LATTICE_SLOTS?&g_preview_views[slot]:NULL;
    int dir=v?(int)v->direction:0;
    int ok=dir>=1&&dir<=2&&isfinite(rw)&&isfinite(rh)&&
           fabs(rw-v->fw)<=0.75&&fabs(rh-v->fh)<=0.75&&g_preview_encoded_ok[slot][dir-1];
    if(ok){*out=g_preview_encoded[slot][dir-1];if(reference_dp)*reference_dp=v->reference_icon_dp;if(mini)*mini=g_preview_encoded_mini[slot];}
    pthread_mutex_unlock(&g_preview_views_lock);
    return ok;
}
static inline int ld_preview_lattice_get_with_reference(int64_t id,float rw,float rh,struct ld_preview_lattice *out,float *reference_dp) {
    return ld_preview_lattice_get_full(id,rw,rh,out,reference_dp,NULL);
}
static inline int ld_preview_lattice_get(int64_t id,float rw,float rh,struct ld_preview_lattice *out) {
    return ld_preview_lattice_get_with_reference(id,rw,rh,out,NULL);
}
static inline int ld_preview_is_exposed_child(int64_t folder_id,int64_t item_id) {
    if(folder_id<=0||item_id<=0||!__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE)||
       pthread_mutex_lock(&g_preview_views_lock)!=0)return 0;
    int found=0;
    unsigned slot=ld_preview_find_slot_locked(folder_id,0);
    const struct ld_preview_view *v=slot<LD_PREVIEW_LATTICE_SLOTS?&g_preview_views[slot]:NULL;
    if(v&&v->generation&&v->count>0&&v->count<=32&&v->seen==ld_preview_bits(v->count)) {
        double biggest=0.0;
        for(unsigned i=0;i<v->count;i++) {
            double area=v->rect[i].w*v->rect[i].h;
            if(area>biggest) biggest=area;
        }
        if(biggest>=25.0) {
            for(unsigned i=0;i<v->count;i++) {
                if((v->normal&(1u<<i))&&v->item_id[i]==item_id&&
                   v->rect[i].w*v->rect[i].h>=biggest*0.49) {
                    found=1;
                    break;
                }
            }
        }
    }
    pthread_mutex_unlock(&g_preview_views_lock);
    return found;
}
static inline uint32_t ld_preview_lattice_child_bit(int64_t folder_id,int64_t item_id,
                                                    const struct ld_preview_lattice *l) {
    if(folder_id<=0||item_id<=0||!l||!l->mask||
       !__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE))return 0u;
    unsigned cols=l->dims&255u,rows=(l->dims>>8)&255u;
    if(!cols||!rows||cols*rows>32u)return 0u;
    if(pthread_mutex_lock(&g_preview_views_lock)!=0)return 0u;
    uint32_t hit=0u;
    unsigned slot=ld_preview_find_slot_locked(folder_id,0);
    const struct ld_preview_view *v=slot<LD_PREVIEW_LATTICE_SLOTS?&g_preview_views[slot]:NULL;
    if(v&&v->generation&&v->count>0&&v->count<=32&&v->seen==ld_preview_bits(v->count)&&
       v->fw>1.0&&v->fh>1.0&&v->direction>=1&&v->direction<=2) {
        double biggest=0.0;
        for(unsigned i=0;i<v->count;i++) {
            double area=v->rect[i].w*v->rect[i].h;
            if(area>biggest) biggest=area;
        }
        if(biggest>=25.0) {
            for(unsigned i=0;i<v->count;i++) {
                if(!((v->normal&(1u<<i))&&v->item_id[i]==item_id&&
                     v->rect[i].w*v->rect[i].h>=biggest*0.49))continue;
                const struct ld_preview_rect *r=&v->rect[i];
                double x=r->x-v->ph,y=r->y-v->pv;
                if(v->direction==2) x=v->fw-x-r->w;
                double cx_n=(x+r->w*0.5)/v->fw;
                double cy_n=(y+r->h*0.5)/v->fh;
                long long col=(cols>1&&l->pitch[0]>1e-6f)?llround((cx_n-l->origin[0])/l->pitch[0]):0;
                long long row=(rows>1&&l->pitch[1]>1e-6f)?llround((cy_n-l->origin[1])/l->pitch[1]):0;
                if(col>=0&&col<(long long)cols&&row>=0&&row<(long long)rows) {
                    uint32_t bit=1u<<((unsigned)row*cols+(unsigned)col);
                    if(l->mask&bit) hit=bit;
                }
                break;
            }
        }
    }
    pthread_mutex_unlock(&g_preview_views_lock);
    return hit;
}
#endif
