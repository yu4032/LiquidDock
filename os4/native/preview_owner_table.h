#ifndef LD_PREVIEW_OWNER_TABLE_H
#define LD_PREVIEW_OWNER_TABLE_H
#include <stdint.h>
#include <pthread.h>
/* Opt-in diagnostics, no Dart objects/engine references retained.
 * Buckets never evict another live key; a collision suppresses the new
 * observation until the occupied slot is freed.
 * Observers are not allowed to manufacture an owner from bounds or group. */
#define LD_PREVIEW_OWNER_SLOTS 256u
struct ld_preview_owner_slot { uintptr_t key; int64_t id; };
static struct ld_preview_owner_slot ld_preview_owners[LD_PREVIEW_OWNER_SLOTS];
static pthread_mutex_t ld_preview_owner_lock=PTHREAD_MUTEX_INITIALIZER;
static int ld_preview_owner_active;
/* Probe only once per live native filter on an otherwise eligible scene
 * submission; clear from the same verified destruction paths. */
static uintptr_t ld_preview_probe_keys[LD_PREVIEW_OWNER_SLOTS];
static unsigned ld_preview_owner_bucket(uintptr_t p) {
    uintptr_t x=p>>3;
    return (unsigned)(x^(x>>12)^(x>>24))&(LD_PREVIEW_OWNER_SLOTS-1);
}
static inline int ld_preview_probe_once(uintptr_t p) {
    if(!p||(p&7u))return 0;
    uintptr_t empty=0;
    return __atomic_compare_exchange_n(&ld_preview_probe_keys[ld_preview_owner_bucket(p)],&empty,p,0,
                                       __ATOMIC_ACQ_REL,__ATOMIC_RELAXED);
}
static inline void ld_preview_probe_erase(uintptr_t p) {
    uintptr_t expected=p;
    if(p)__atomic_compare_exchange_n(&ld_preview_probe_keys[ld_preview_owner_bucket(p)],&expected,0,0,
                                      __ATOMIC_ACQ_REL,__ATOMIC_RELAXED);
}
static inline int64_t ld_preview_owner_get(uintptr_t p) {
    if (!p || !__atomic_load_n(&ld_preview_owner_active,__ATOMIC_ACQUIRE)) return 0;
    struct ld_preview_owner_slot *s=&ld_preview_owners[ld_preview_owner_bucket(p)];
    if (__atomic_load_n(&s->key,__ATOMIC_ACQUIRE)!=p) return 0;
    pthread_mutex_lock(&ld_preview_owner_lock);
    int64_t id=__atomic_load_n(&s->key,__ATOMIC_RELAXED)==p ? s->id:0;
    pthread_mutex_unlock(&ld_preview_owner_lock);
    return id;
}
static inline void ld_preview_owner_put(uintptr_t p,int64_t id) {
    if (!p || (p&7u) || !__atomic_load_n(&ld_preview_owner_active,__ATOMIC_ACQUIRE)) return;
    struct ld_preview_owner_slot *s=&ld_preview_owners[ld_preview_owner_bucket(p)];
    if (!id && __atomic_load_n(&s->key,__ATOMIC_ACQUIRE)!=p) return;
    pthread_mutex_lock(&ld_preview_owner_lock);
    uintptr_t old=__atomic_load_n(&s->key,__ATOMIC_RELAXED);
    if (id!=0) {
        if (!old) { s->id=id; __atomic_store_n(&s->key,p,__ATOMIC_RELEASE); }
        else if (old==p && s->id!=id) s->id=-1; /* sticky until dtor */
    } else if (old==p) {
        __atomic_store_n(&s->key,0,__ATOMIC_RELEASE); s->id=0;
    }
    pthread_mutex_unlock(&ld_preview_owner_lock);
}
static inline void ld_preview_owner_copy(uintptr_t src,uintptr_t dst) {
    /* Both live for this operation. An unknown source must clear the target. */
    if (src!=dst && __atomic_load_n(&ld_preview_owner_active,__ATOMIC_ACQUIRE))
        ld_preview_owner_put(dst,ld_preview_owner_get(src));
}
#endif
