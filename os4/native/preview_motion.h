#ifndef LD_PREVIEW_MOTION_H
#define LD_PREVIEW_MOTION_H
#include "preview_lattice.h"
#include "preview_open_policy.h"
#define LD_PREVIEW_MOTION_ITEMS (LD_PREVIEW_LATTICE_SLOTS + LD_PREVIEW_ARM_SLOTS)
static int g_preview_motion_enabled __attribute__((unused));
#define LD_PREVIEW_MOTION_POSES 64u
#define LD_PREVIEW_SCENES 32u
#define LD_PREVIEW_CLONES 256u
#define LD_PREVIEW_CLONE_WAYS 8u
#define LD_PREVIEW_POSE_POS_EPS .125
#define LD_PREVIEW_POSE_ALPHA_EPS (1.0/255.0)
#define LD_PREVIEW_POSE_SCALE_EPS (1.0/4096.0)
enum ld_preview_motion_status { LD_PREVIEW_MOTION_UNKNOWN=0, LD_PREVIEW_MOTION_INVALID=1, LD_PREVIEW_MOTION_VALID=2 };
struct ld_preview_pose_slot { uint64_t frame_epoch; double dx,dy,sx,sy,alpha; };
struct ld_preview_pose { int64_t id; uint64_t generation; uint32_t seen,bad; struct ld_preview_pose_slot slot[32]; };
struct ld_preview_motion_item { int64_t id; uint64_t layout_generation; unsigned valid; float fw,fh,reference_dp; struct ld_preview_lattice lattice; struct ld_preview_mini mini; };
struct ld_preview_scene_packet { uintptr_t tree,root; uint64_t generation; int64_t hidden_folder_id; unsigned count; struct ld_preview_motion_item item[LD_PREVIEW_MOTION_ITEMS]; };
static struct ld_preview_pose ld_preview_motion_poses[LD_PREVIEW_MOTION_POSES];
static pthread_mutex_t ld_preview_motion_lock=PTHREAD_MUTEX_INITIALIZER;
static inline unsigned ld_preview_motion_pose_index(int64_t id) {
    uint64_t k=(uint64_t)id;
    return ((unsigned)(k^(k>>9))&(LD_PREVIEW_MOTION_POSES/LD_PREVIEW_MODEL_WAYS-1u))*LD_PREVIEW_MODEL_WAYS;
}
/* Match the lattice cache's bounded collision policy. A stationary model
 * may occupy an unused way but cannot evict an active gesture. */
static inline struct ld_preview_pose *ld_preview_pose_find_locked(int64_t id,int create){
    if(id<=0)return NULL;
    unsigned base=ld_preview_motion_pose_index(id);
    struct ld_preview_pose *vacant=NULL,*oldest=NULL;
    for(unsigned i=base;i<base+LD_PREVIEW_MODEL_WAYS;i++){
        struct ld_preview_pose *p=&ld_preview_motion_poses[i];
        if(p->id==id)return p;
        if(!p->id&&!vacant)vacant=p;
        else if(create&&p->id&&!ld_preview_motion_is_tracked(p->id)&&(!oldest||p->generation<oldest->generation))oldest=p;
    }
    return create?(vacant?vacant:oldest):NULL;
}
static inline void ld_preview_motion_begin(int64_t id,uint64_t gen) {
    if(id<=0||!gen)return;
    pthread_mutex_lock(&ld_preview_motion_lock);
    struct ld_preview_pose *p=ld_preview_pose_find_locked(id,1);
    if(p&&(p->id!=id||p->generation<gen)){memset(p,0,sizeof *p);p->id=id;p->generation=gen;}
    pthread_mutex_unlock(&ld_preview_motion_lock);
}
static inline int ld_preview_motion_observe(int64_t id,uint64_t gen,uint64_t frame_epoch,unsigned i,double dx,double dy,double sx,double sy,double alpha) {
    if(id<=0||!gen||!frame_epoch||i>=32)return 0;
    pthread_mutex_lock(&ld_preview_motion_lock);
    struct ld_preview_pose *p=ld_preview_pose_find_locked(id,0);
    if(!p||p->generation!=gen){pthread_mutex_unlock(&ld_preview_motion_lock);return 0;}
    const uint32_t bit=1u<<i;struct ld_preview_pose_slot *s=&p->slot[i];
    if(frame_epoch<s->frame_epoch){pthread_mutex_unlock(&ld_preview_motion_lock);return 0;}
    int valid=isfinite(dx)&&isfinite(dy)&&isfinite(sx)&&isfinite(sy)&&isfinite(alpha)&&fabs(dx)<=64&&fabs(dy)<=LD_PREVIEW_POSE_POS_EPS&&fabs(sx-1)<=LD_PREVIEW_POSE_SCALE_EPS&&fabs(sy-1)<=LD_PREVIEW_POSE_SCALE_EPS&&alpha>=-LD_PREVIEW_POSE_ALPHA_EPS&&alpha<=1+LD_PREVIEW_POSE_ALPHA_EPS;
    if((p->seen&bit)&&s->frame_epoch==frame_epoch){
        if(!valid||dx!=s->dx||dy!=s->dy||sx!=s->sx||sy!=s->sy||alpha!=s->alpha)p->bad|=bit;
    }else{
        *s=(struct ld_preview_pose_slot){frame_epoch,dx,dy,sx,sy,alpha};
        p->seen|=bit;p->bad&=~bit;if(!valid)p->bad|=bit;
    }
    int ok=!(p->bad&bit);pthread_mutex_unlock(&ld_preview_motion_lock);return ok;
}
/* Same inclusion policy as the encoder: do not apply the main animation pose
 * to mini thumbnails, placeholders, or nonuniform icon grids. */
static inline uint32_t ld_preview_motion_normal_slots(const struct ld_preview_view *v) {
    if(!v||!v->count||v->count>32)return 0;
    double biggest=0;
    for(unsigned i=0;i<v->count;i++){const struct ld_preview_rect *r=&v->rect[i];if(!isfinite(r->w)||!isfinite(r->h)||r->w<0||r->h<0)return 0;double a=r->w*r->h;if(!isfinite(a))return 0;if(a>biggest)biggest=a;}
    uint32_t mask=0;for(unsigned i=0;i<v->count;i++)if((v->normal&(1u<<i))&&v->rect[i].w*v->rect[i].h>=biggest*.49)mask|=1u<<i;
    return mask;
}
static inline uint32_t ld_preview_motion_witness_slots(const struct ld_preview_view *v) {
    struct ld_preview_mini mini;uint32_t small=0;
    ld_preview_encode_mini(v,&mini,&small);
    return ld_preview_motion_normal_slots(v)|small;
}
static inline enum ld_preview_motion_status ld_preview_motion_build(const struct ld_preview_view *v,uint64_t gen,float ref_dp,struct ld_preview_motion_item *out) {
    if(!out)return LD_PREVIEW_MOTION_UNKNOWN;
    memset(out,0,sizeof *out);if(!v||v->id<=0)return LD_PREVIEW_MOTION_UNKNOWN;
    out->id=v->id;out->layout_generation=gen;
    if(!gen||!isfinite(v->fw)||!isfinite(v->fh)||v->fw<10||v->fh<10||v->fw>2048||v->fh>2048)return LD_PREVIEW_MOTION_INVALID;
    out->fw=(float)v->fw;out->fh=(float)v->fh;out->reference_dp=isfinite(ref_dp)&&ref_dp>=5&&ref_dp<=256?ref_dp:0;
    struct ld_preview_lattice l;uint32_t mask=ld_preview_motion_normal_slots(v),mini_slots=0;
    struct ld_preview_mini mini;ld_preview_encode_mini(v,&mini,&mini_slots);
    if(!mask||!ld_preview_encode(v,(int)v->direction,out->fw,out->fh,&l))return LD_PREVIEW_MOTION_INVALID;
    /* A busy bounded POD writer is not invalid motion evidence. */
    pthread_mutex_lock(&ld_preview_motion_lock);
    const struct ld_preview_pose *p=ld_preview_pose_find_locked(v->id,0);
    int ok=p&&p->generation==gen&&(p->seen&mask)==mask&&!(p->bad&mask);
    double min_dx=INFINITY,max_dx=-INFINITY,min_a=INFINITY,max_a=-INFINITY;
    for(unsigned i=0;ok&&i<v->count;i++)if(mask&(1u<<i)){const struct ld_preview_pose_slot *s=&p->slot[i];min_dx=fmin(min_dx,s->dx);max_dx=fmax(max_dx,s->dx);min_a=fmin(min_a,s->alpha);max_a=fmax(max_a,s->alpha);}
    double mini_dx=0,mini_a=0;
    int mini_ok=mini_slots && p&&p->generation==gen&&(p->seen&mini_slots)==mini_slots&&!(p->bad&mini_slots);
    if(mini_ok){
        double lo=INFINITY,hi=-INFINITY,alo=INFINITY,ahi=-INFINITY;
        for(unsigned i=0;i<v->count;i++)if(mini_slots&(1u<<i)){const struct ld_preview_pose_slot *s=&p->slot[i];lo=fmin(lo,s->dx);hi=fmax(hi,s->dx);alo=fmin(alo,s->alpha);ahi=fmax(ahi,s->alpha);}
        mini_ok=isfinite(lo)&&isfinite(alo)&&hi-lo<=LD_PREVIEW_POSE_POS_EPS&&ahi-alo<=LD_PREVIEW_POSE_ALPHA_EPS;
        if(mini_ok){mini_dx=(lo+hi)*.5;mini_a=fmax(0,fmin(1,(alo+ahi)*.5));}
    }
    pthread_mutex_unlock(&ld_preview_motion_lock);
    if(!ok||!isfinite(min_dx)||!isfinite(min_a)||max_dx-min_dx>LD_PREVIEW_POSE_POS_EPS||max_a-min_a>LD_PREVIEW_POSE_ALPHA_EPS)return LD_PREVIEW_MOTION_INVALID;
    const double dx=(min_dx+max_dx)*.5,alpha=fmax(0,fmin(1,(min_a+max_a)*.5));
    l.origin[0]+=(float)(dx/v->fw);l.dims=(l.dims&0xffffu)|((uint32_t)llround(alpha*65535.0)<<16);
    out->valid=1;out->lattice=l;
    /* Shared opacity has been independently observed on all occupied minis.
     * They may have a separately witnessed common X translation. Do not draw
     * old mini positions if that proof is unavailable. */
    if(mini_ok&&fabs(mini_a-alpha)<=LD_PREVIEW_POSE_ALPHA_EPS){mini.origin[0]+=(float)(mini_dx/v->fw);if(ld_preview_groups_disjoint(&l,&mini,v->fw,v->fh))out->mini=mini;}
    return LD_PREVIEW_MOTION_VALID;
}
static inline unsigned ld_preview_motion_address_hash(uintptr_t k,unsigned n){uint64_t x=(uint64_t)k>>3;return (unsigned)(x^(x>>12)^(x>>24))&(n-1u);}
static struct ld_preview_scene_packet ld_preview_scenes[LD_PREVIEW_SCENES];
static pthread_mutex_t ld_preview_scene_lock=PTHREAD_MUTEX_INITIALIZER;
static inline int ld_preview_scene_store(uintptr_t tree,uintptr_t root,const struct ld_preview_scene_packet *packet) {
    if(!tree)return 0;
    int ok=packet&&root&&packet->generation&&packet->hidden_folder_id>=0&&
        (packet->count||packet->hidden_folder_id>0)&&packet->count<=LD_PREVIEW_MOTION_ITEMS;
    if(ok)for(unsigned i=0;i<packet->count;i++){
        const struct ld_preview_motion_item *a=&packet->item[i];
        if(a->id<=0||!a->layout_generation||a->valid>1){ok=0;break;}
        for(unsigned j=0;j<i;j++)if(packet->item[j].id==a->id)ok=0;
    }
    pthread_mutex_lock(&ld_preview_scene_lock);
    unsigned empty=LD_PREVIEW_SCENES,oldest=0;
    for(unsigned i=0;i<LD_PREVIEW_SCENES;i++){
        struct ld_preview_scene_packet *p=&ld_preview_scenes[i];
        if(p->tree==tree)memset(p,0,sizeof *p);
        if(!p->tree){if(empty==LD_PREVIEW_SCENES)empty=i;}
        else if(p->generation<ld_preview_scenes[oldest].generation)oldest=i;
    }
    if(ok){struct ld_preview_scene_packet *p=&ld_preview_scenes[empty<LD_PREVIEW_SCENES?empty:oldest];*p=*packet;p->tree=tree;p->root=root;}
    pthread_mutex_unlock(&ld_preview_scene_lock);return ok;
}
static inline void ld_preview_scene_erase(uintptr_t tree){(void)ld_preview_scene_store(tree,0,NULL);}
static inline int ld_preview_scene_lookup(uintptr_t tree,uintptr_t root,struct ld_preview_scene_packet *out){
    if(!tree||!root||!out)return 0;
    pthread_mutex_lock(&ld_preview_scene_lock);
    int ok=0;for(unsigned i=0;i<LD_PREVIEW_SCENES;i++)if(ld_preview_scenes[i].tree==tree&&ld_preview_scenes[i].root==root){*out=ld_preview_scenes[i];ok=1;break;}
    pthread_mutex_unlock(&ld_preview_scene_lock);return ok;
}
static inline enum ld_preview_motion_status ld_preview_scene_item(const struct ld_preview_scene_packet *p,int64_t id,struct ld_preview_motion_item *out){
    if(!p||!p->generation||p->count>LD_PREVIEW_MOTION_ITEMS||id<=0||!out)return LD_PREVIEW_MOTION_UNKNOWN;
    if(p->hidden_folder_id==id){*out=(struct ld_preview_motion_item){.id=id,.layout_generation=p->generation};return LD_PREVIEW_MOTION_INVALID;}
    for(unsigned i=0;i<p->count;i++)if(p->item[i].id==id&&p->item[i].layout_generation){*out=p->item[i];return out->valid?LD_PREVIEW_MOTION_VALID:LD_PREVIEW_MOTION_INVALID;}
    return LD_PREVIEW_MOTION_UNKNOWN;
}
struct ld_preview_clone_record { uintptr_t key;struct ld_preview_motion_item item; };
/* Keep exact snapshots for independent simultaneously live clones, including
 * clones hashing to their own source bucket. No displacement or global
 * previous-page fallback. Reads wait for bounded POD writes rather than
 * treating transient mutex contention as missing motion. */
static struct ld_preview_clone_record ld_preview_clones[LD_PREVIEW_CLONES][LD_PREVIEW_CLONE_WAYS];
static pthread_mutex_t ld_preview_clone_lock=PTHREAD_MUTEX_INITIALIZER;
static inline struct ld_preview_clone_record *ld_preview_clone_find_locked(uintptr_t key,int allow_empty){
    struct ld_preview_clone_record *bucket=ld_preview_clones[ld_preview_motion_address_hash(key,LD_PREVIEW_CLONES)],*vacant=NULL;
    for(unsigned i=0;i<LD_PREVIEW_CLONE_WAYS;i++){
        if(bucket[i].key==key)return &bucket[i];
        if(!bucket[i].key&&!vacant)vacant=&bucket[i];
    }
    return allow_empty?vacant:NULL;
}
static inline int ld_preview_clone_write_locked(uintptr_t key,const struct ld_preview_motion_item *item){
    if(!key||(key&7u))return 0;
    int valid=item&&item->id>0&&item->layout_generation&&item->valid<=1;
    struct ld_preview_clone_record *p=ld_preview_clone_find_locked(key,valid);
    if(!p)return 0;
    if(!valid){p->key=0;memset(&p->item,0,sizeof p->item);return 0;}
    p->item=*item;p->key=key;return 1;
}
static inline int ld_preview_clone_store(uintptr_t key,const struct ld_preview_motion_item *item){pthread_mutex_lock(&ld_preview_clone_lock);int ok=ld_preview_clone_write_locked(key,item);pthread_mutex_unlock(&ld_preview_clone_lock);return ok;}
static inline void ld_preview_clone_erase(uintptr_t key){if(key)(void)ld_preview_clone_store(key,NULL);}
static inline enum ld_preview_motion_status ld_preview_clone_lookup(uintptr_t key,int64_t id,struct ld_preview_motion_item *out){
    if(!key||(key&7u)||id<=0||!out)return LD_PREVIEW_MOTION_UNKNOWN;
    pthread_mutex_lock(&ld_preview_clone_lock);
    const struct ld_preview_clone_record *p=ld_preview_clone_find_locked(key,0);
    enum ld_preview_motion_status s=LD_PREVIEW_MOTION_UNKNOWN;
    if(p&&p->item.id==id){*out=p->item;s=out->valid?LD_PREVIEW_MOTION_VALID:LD_PREVIEW_MOTION_INVALID;}
    pthread_mutex_unlock(&ld_preview_clone_lock);return s;
}
static inline int ld_preview_clone_copy(uintptr_t src,uintptr_t dst){
    if(!dst||src==dst)return 0;
    if(!src){ld_preview_clone_erase(dst);return 0;}
    pthread_mutex_lock(&ld_preview_clone_lock);
    const struct ld_preview_clone_record *p=ld_preview_clone_find_locked(src,0);
    struct ld_preview_motion_item item;int known=p!=NULL;if(known)item=p->item;
    int ok=ld_preview_clone_write_locked(dst,known?&item:NULL);pthread_mutex_unlock(&ld_preview_clone_lock);return ok;
}
#endif
