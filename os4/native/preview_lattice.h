#ifndef LD_PREVIEW_LATTICE_H
#define LD_PREVIEW_LATTICE_H
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <pthread.h>
#define LD_PREVIEW_LATTICE_SLOTS 64u
#define LD_PREVIEW_LATTICE_CHILDREN 32u
struct ld_preview_lattice {
    float origin[2],pitch[2],size[2];
    uint32_t dims, mask;
};
struct ld_preview_rect { double x,y,w,h; };
struct ld_preview_view {
    int64_t id;
    double fw,fh,ph,pv;
    unsigned count,direction;
    uint32_t seen,normal;
    struct ld_preview_rect rect[LD_PREVIEW_LATTICE_CHILDREN];
};
static struct ld_preview_view g_preview_views[LD_PREVIEW_LATTICE_SLOTS];
static struct ld_preview_lattice g_preview_encoded[LD_PREVIEW_LATTICE_SLOTS][2];
static int g_preview_encoded_ok[LD_PREVIEW_LATTICE_SLOTS][2];
static pthread_mutex_t g_preview_views_lock=PTHREAD_MUTEX_INITIALIZER;
static int g_preview_lattice_enabled;
static inline unsigned ld_preview_direction_result(uintptr_t null_value,uintptr_t returned) {
    if(!null_value) return 0;
    if(returned==null_value+0x20u) return 2;
    if(returned==null_value+0x30u) return 1;
    return 0;
}
static inline unsigned ld_preview_slot(int64_t id) {
    return (unsigned)((uint64_t)id ^ ((uint64_t)id>>9))&(LD_PREVIEW_LATTICE_SLOTS-1u);
}
static inline uint32_t ld_preview_bits(unsigned n) {
    return n>=32?UINT32_MAX:(1u<<n)-1u;
}
static inline void ld_preview_lattice_reset(int64_t id) {
    if (id<=0 || !__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE)) return;
    pthread_mutex_lock(&g_preview_views_lock);
    struct ld_preview_view *v=&g_preview_views[ld_preview_slot(id)];
    if (v->id==id) { memset(v,0,sizeof *v); memset(g_preview_encoded_ok[ld_preview_slot(id)],0,sizeof(g_preview_encoded_ok[0])); }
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
        /* Mini-thumbnail cluster intentionally excluded. Nonuniform full-size
         * items are unsupported until a second independently observed lattice. */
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
static inline int ld_preview_lattice_publish(const struct ld_preview_view *v) {
    if(v->id<=0||v->direction<1||v->direction>2)return 0;
    unsigned slot=ld_preview_slot(v->id);
    struct ld_preview_lattice l;
    int fit=ld_preview_encode(v,(int)v->direction,(float)v->fw,(float)v->fh,&l);
    pthread_mutex_lock(&g_preview_views_lock);
    g_preview_views[slot]=*v;
    memset(g_preview_encoded_ok[slot],0,sizeof(g_preview_encoded_ok[slot]));
    if(fit) {g_preview_encoded[slot][v->direction-1]=l;g_preview_encoded_ok[slot][v->direction-1]=1;}
    pthread_mutex_unlock(&g_preview_views_lock);
    return fit;
}
static inline int ld_preview_lattice_has_snapshot(int64_t id) {
    if(pthread_mutex_trylock(&g_preview_views_lock)!=0)return 1;
    unsigned slot=ld_preview_slot(id);
    const struct ld_preview_view *v=&g_preview_views[slot];
    int has=v->id==id&&v->direction>=1&&v->direction<=2&&g_preview_encoded_ok[slot][v->direction-1];
    pthread_mutex_unlock(&g_preview_views_lock);
    return has;
}
static inline int ld_preview_lattice_get(int64_t id,float rw,float rh,struct ld_preview_lattice *out) {
    if(id<=0||!__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE))return 0;
    /* Rendering never blocks the UI/update thread for geometry. */
    if(pthread_mutex_trylock(&g_preview_views_lock)!=0)return 0;
    unsigned slot=ld_preview_slot(id);
    const struct ld_preview_view *v=&g_preview_views[slot];
    int dir=(int)v->direction;
    int ok=dir>=1&&dir<=2&&v->id==id&&isfinite(rw)&&isfinite(rh)&&
           fabs(rw-v->fw)<=0.75&&fabs(rh-v->fh)<=0.75&&g_preview_encoded_ok[slot][dir-1];
    if(ok)*out=g_preview_encoded[slot][dir-1];
    pthread_mutex_unlock(&g_preview_views_lock);
    return ok;
}
#endif
