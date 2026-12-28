#ifndef LD_PREVIEW_OWNER_TABLE_H
#define LD_PREVIEW_OWNER_TABLE_H
#include <stdint.h>
#include <pthread.h>
/* Exact native filter ownership (no Dart objects/engine references retained).
 * Preserve independent live sources and clones with the same allocator hash.
 * Never evict or infer an owner from geometry/group. Each critical section
 * is bounded POD work and holds no callback or lower-level engine lock. */
#define LD_PREVIEW_OWNER_SLOTS 256u
#define LD_PREVIEW_OWNER_WAYS 8u
struct ld_preview_owner_slot { uintptr_t key; int64_t id; };
static struct ld_preview_owner_slot ld_preview_owners[LD_PREVIEW_OWNER_SLOTS][LD_PREVIEW_OWNER_WAYS];
static pthread_mutex_t ld_preview_owner_lock=PTHREAD_MUTEX_INITIALIZER;
static int ld_preview_owner_active;
/* A transient incomplete element tree is not a permanent negative owner
 * result. Allow at most three exact walks per live recipe per observed
 * folder open/close transition, spaced 250ms; the native destructor clears
 * owner and probe. A transition only re-arms an unknown query, never marks
 * any identity or changes a known/conflicting owner. */
struct ld_preview_probe_slot {uintptr_t key;uint64_t last_ms,epoch;unsigned attempts;};
static struct ld_preview_probe_slot ld_preview_probe_keys[LD_PREVIEW_OWNER_SLOTS][LD_PREVIEW_OWNER_WAYS];
static unsigned ld_preview_owner_bucket(uintptr_t p) {
    uintptr_t x=p>>3;
    return (unsigned)(x^(x>>12)^(x>>24))&(LD_PREVIEW_OWNER_SLOTS-1);
}
static inline int ld_preview_probe_due_epoch(uintptr_t p,uint64_t now,uint64_t epoch){
    if(!p||(p&7u))return 0;
    pthread_mutex_lock(&ld_preview_owner_lock);
    struct ld_preview_probe_slot *bucket=ld_preview_probe_keys[ld_preview_owner_bucket(p)],*vacant=NULL;
    for(unsigned i=0;i<LD_PREVIEW_OWNER_WAYS;i++){
        struct ld_preview_probe_slot *v=&bucket[i];
        if(v->key==p){
            if(now&&epoch&&v->epoch!=epoch){
                v->epoch=epoch;v->last_ms=now;v->attempts=1;
                pthread_mutex_unlock(&ld_preview_owner_lock);return 1;
            }
            int due=now&&v->last_ms&&now>=v->last_ms&&now-v->last_ms>=250u&&v->attempts<3u;
            if(due){++v->attempts;v->last_ms=now;}
            pthread_mutex_unlock(&ld_preview_owner_lock);return due;
        }
        if(!v->key&&!vacant)vacant=v;
    }
    if(vacant)*vacant=(struct ld_preview_probe_slot){.key=p,.last_ms=now,.epoch=epoch,.attempts=1};
    pthread_mutex_unlock(&ld_preview_owner_lock);
    return vacant!=NULL;
}
static inline int ld_preview_probe_due(uintptr_t p,uint64_t now){return ld_preview_probe_due_epoch(p,now,0);}
static inline int ld_preview_probe_once(uintptr_t p){return ld_preview_probe_due(p,0); }
static inline void ld_preview_probe_erase_locked(uintptr_t p){
    struct ld_preview_probe_slot *bucket=ld_preview_probe_keys[ld_preview_owner_bucket(p)];
    for(unsigned i=0;i<LD_PREVIEW_OWNER_WAYS;i++)if(bucket[i].key==p){bucket[i]=(struct ld_preview_probe_slot){0};return;}
}
static inline void ld_preview_probe_erase(uintptr_t p) {
    if(!p||(p&7u))return;
    pthread_mutex_lock(&ld_preview_owner_lock);
    ld_preview_probe_erase_locked(p);
    pthread_mutex_unlock(&ld_preview_owner_lock);
}
static inline struct ld_preview_owner_slot *ld_preview_owner_find_locked(uintptr_t p,int allow_empty){
    struct ld_preview_owner_slot *bucket=ld_preview_owners[ld_preview_owner_bucket(p)],*vacant=NULL;
    for(unsigned i=0;i<LD_PREVIEW_OWNER_WAYS;i++){
        if(bucket[i].key==p)return &bucket[i];
        if(!bucket[i].key&&!vacant)vacant=&bucket[i];
    }
    return allow_empty?vacant:NULL;
}
static inline int64_t ld_preview_owner_get(uintptr_t p) {
    if(!p||(p&7u)||!__atomic_load_n(&ld_preview_owner_active,__ATOMIC_ACQUIRE))return 0;
    pthread_mutex_lock(&ld_preview_owner_lock);
    const struct ld_preview_owner_slot *s=ld_preview_owner_find_locked(p,0);
    int64_t id=s?s->id:0;
    pthread_mutex_unlock(&ld_preview_owner_lock);
    return id;
}
static inline void ld_preview_owner_write_locked(uintptr_t p,int64_t id,int fresh){
    struct ld_preview_owner_slot *s=ld_preview_owner_find_locked(p,id!=0);
    if(!s)return; /* bucket full or erase of unknown key */
    if(!id){s->key=0;s->id=0;}
    else if(!s->key||fresh){s->key=p;s->id=id;}
    else if(s->id!=id)s->id=-1; /* sticky until destructor/new verified clone */
}
static inline void ld_preview_owner_put(uintptr_t p,int64_t id) {
    if(!p||(p&7u)||!__atomic_load_n(&ld_preview_owner_active,__ATOMIC_ACQUIRE))return;
    pthread_mutex_lock(&ld_preview_owner_lock);
    ld_preview_owner_write_locked(p,id,0);
    pthread_mutex_unlock(&ld_preview_owner_lock);
}
/* One cleanup transaction removes every owner/probe record for the exact
 * lifetime, including probes created before the first owner was published. */
static inline void ld_preview_owner_erase(uintptr_t p){
    if(!p||(p&7u))return;
    pthread_mutex_lock(&ld_preview_owner_lock);
    ld_preview_probe_erase_locked(p);
    ld_preview_owner_write_locked(p,0,0);
    pthread_mutex_unlock(&ld_preview_owner_lock);
}
static inline void ld_preview_owner_copy(uintptr_t src,uintptr_t dst) {
    if(!dst||(dst&7u)||src==dst||!__atomic_load_n(&ld_preview_owner_active,__ATOMIC_ACQUIRE))return;
    /* Both filters live during the verified shared() copy. Atomically link
     * the exact fresh lifetime, including unknown/negative source state. */
    pthread_mutex_lock(&ld_preview_owner_lock);
    const struct ld_preview_owner_slot *s=src&&!(src&7u)?ld_preview_owner_find_locked(src,0):NULL;
    int64_t id=s?s->id:0;
    ld_preview_probe_erase_locked(dst);
    ld_preview_owner_write_locked(dst,id,1);
    pthread_mutex_unlock(&ld_preview_owner_lock);
}
/* Independent background-only native filter witness. Never infer from raw
 * material scope or shape. Eight ways preserve independent live keys which
 * share a native allocator hash; no eviction or positive guess is allowed.
 * Writers serialize both tables so one pointer cannot occupy duplicate ways.
 * Raster readers only read the packed key+state atomically, without locking. */
#define LD_ICON_BG_SLOTS 1024u
#define LD_ICON_BG_WAYS 8u
static uintptr_t ld_icon_bg_keys[LD_ICON_BG_SLOTS][LD_ICON_BG_WAYS];
static uintptr_t ld_icon_bg_probes[LD_ICON_BG_SLOTS][LD_ICON_BG_WAYS];
static pthread_mutex_t ld_icon_bg_lock=PTHREAD_MUTEX_INITIALIZER;
static inline unsigned ld_icon_bg_bucket(uintptr_t p){uintptr_t x=p>>3;return (unsigned)(x^(x>>9)^(x>>19))&(LD_ICON_BG_SLOTS-1u);}
/* State 1 ordinary, 3 verified workstation AllApps, 5 verified ordinary
 * drawer category, 6 verified 1x1 small folder, 4 conflicting positive scope,
 * 2 contradictory non-icon. Scope ambiguity must not revoke icon shading,
 * but it permanently revokes eligibility for background sharing. */
static inline unsigned ld_icon_bg_owner_state(uintptr_t p){
    if(!p||(p&7u))return 0;
    const uintptr_t *bucket=ld_icon_bg_keys[ld_icon_bg_bucket(p)];
    for(unsigned i=0;i<LD_ICON_BG_WAYS;i++){
        uintptr_t v=__atomic_load_n(&bucket[i],__ATOMIC_ACQUIRE);
        if((v&~(uintptr_t)7u)==p)return (unsigned)(v&7u);
    }
    return 0;
}
static inline int ld_icon_bg_owner_get(uintptr_t p){
    unsigned s=ld_icon_bg_owner_state(p);
    return s==2?-1:s?1:0;
}
static inline int ld_icon_bg_owner_allapps(uintptr_t p){return ld_icon_bg_owner_state(p)==3;}
static inline int ld_icon_bg_owner_drawer(uintptr_t p){return ld_icon_bg_owner_state(p)==5;}
static inline int ld_icon_bg_owner_small_folder(uintptr_t p){return ld_icon_bg_owner_state(p)==6;}
static inline void ld_icon_bg_owner_write_locked(uintptr_t p,int state,int fresh){
    uintptr_t *bucket=ld_icon_bg_keys[ld_icon_bg_bucket(p)];
    unsigned next=state<0?2u:(unsigned)state,vacant=LD_ICON_BG_WAYS;
    for(unsigned i=0;i<LD_ICON_BG_WAYS;i++){
        uintptr_t v=__atomic_load_n(&bucket[i],__ATOMIC_RELAXED);
        if((v&~(uintptr_t)7u)==p){
            unsigned old=(unsigned)(v&7u),resolved=old;
            if(fresh||next==2)resolved=next;
            else if(old!=2&&old!=next)resolved=4;
            __atomic_store_n(&bucket[i],resolved?p|resolved:0,__ATOMIC_RELEASE);
            return;
        }
        if(!v&&vacant==LD_ICON_BG_WAYS)vacant=i;
    }
    if(vacant<LD_ICON_BG_WAYS&&next&&(next!=2||fresh))
        __atomic_store_n(&bucket[vacant],p|next,__ATOMIC_RELEASE);
}
static inline void ld_icon_bg_probe_erase_locked(uintptr_t p){
    uintptr_t *bucket=ld_icon_bg_probes[ld_icon_bg_bucket(p)];
    for(unsigned i=0;i<LD_ICON_BG_WAYS;i++)if(__atomic_load_n(&bucket[i],__ATOMIC_RELAXED)==p){
        __atomic_store_n(&bucket[i],0,__ATOMIC_RELEASE);return;
    }
}
/* Scope 0 ordinary, 1 workstation AllApps, 2 ordinary drawer, 3 1x1 small folder. */
static inline void ld_icon_bg_owner_mark_scope(uintptr_t p,int matched,int scope){
    if(!p||(p&7u))return;
    pthread_mutex_lock(&ld_icon_bg_lock);
    ld_icon_bg_owner_write_locked(p,matched>0?(scope==3?6:scope==2?5:scope==1?3:1):-1,0);
    pthread_mutex_unlock(&ld_icon_bg_lock);
}
static inline void ld_icon_bg_owner_mark(uintptr_t p,int matched){ld_icon_bg_owner_mark_scope(p,matched,0);}
static inline void ld_icon_bg_owner_erase(uintptr_t p){
    if(!p||(p&7u))return;
    pthread_mutex_lock(&ld_icon_bg_lock);
    ld_icon_bg_owner_write_locked(p,0,1);
    ld_icon_bg_probe_erase_locked(p);
    pthread_mutex_unlock(&ld_icon_bg_lock);
}
static inline void ld_icon_bg_owner_copy(uintptr_t src,uintptr_t dst){
    if(!dst||(dst&7u)||src==dst)return;
    pthread_mutex_lock(&ld_icon_bg_lock);
    /* Both filters are live in the verified shared() call. Capture the
     * source state and publish the exact clone under one serialization. */
    int state=(int)ld_icon_bg_owner_state(src);
    ld_icon_bg_probe_erase_locked(dst);
    ld_icon_bg_owner_write_locked(dst,state,1);
    pthread_mutex_unlock(&ld_icon_bg_lock);
}
static inline int ld_icon_bg_probe_once(uintptr_t p){
    if(!p||(p&7u))return 0;
    pthread_mutex_lock(&ld_icon_bg_lock);
    uintptr_t *bucket=ld_icon_bg_probes[ld_icon_bg_bucket(p)];
    unsigned vacant=LD_ICON_BG_WAYS;
    for(unsigned i=0;i<LD_ICON_BG_WAYS;i++){
        uintptr_t v=__atomic_load_n(&bucket[i],__ATOMIC_RELAXED);
        if(v==p){pthread_mutex_unlock(&ld_icon_bg_lock);return 0;}
        if(!v&&vacant==LD_ICON_BG_WAYS)vacant=i;
    }
    if(vacant<LD_ICON_BG_WAYS)__atomic_store_n(&bucket[vacant],p,__ATOMIC_RELEASE);
    pthread_mutex_unlock(&ld_icon_bg_lock);
    return vacant<LD_ICON_BG_WAYS;
}
#endif
