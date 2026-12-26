#ifndef LD_DRAWER_CACHE_ROUTE_H
#define LD_DRAWER_CACHE_ROUTE_H
/* Exact 1383 pre-Acquire cache shortcuts use stock (potentially wallpaper)
 * keys. For a proven live drawer draw only, let their ordinary miss paths
 * reach Acquire and its source-specific cache transaction. No global
 * cache disabling and no modification to cached native objects.
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
static inline int ld_drawer_cache_pre_try(uintptr_t base,uintptr_t lr){
    return base&&(lr==base+0xc3e82cu||lr==base+0xc3e9dcu);
}
static inline int ld_drawer_cache_pre_query(uintptr_t base,uintptr_t lr){
    return base&&lr==base+0xc3eea4u;
}
static inline int ld_drawer_cache_private_lookup(uintptr_t base,uintptr_t lr){
    return base&&lr==base+0xc84978u;
}
#ifndef LD_DRAWER_CACHE_ROUTE_HOST_TEST
typedef bool (*ld_drawer_cache_try_fn)(void*,const void*,const void*,void*,bool*);
typedef void (*ld_drawer_cache_query_fn)(void*,void*,void*,const void*,uint64_t,uint64_t,const void*,const void*,int);
static ld_drawer_cache_try_fn g_orig_drawer_cache_try;
static ld_drawer_cache_query_fn g_orig_drawer_cache_query;
static int g_drawer_cache_route_ready;
static inline int ld_static_bg_prelookup_mismatch(void *ctx,const void *filter,const void *key){
    struct ld_gse_draw_kind *d=g_ld_gse_draw_kind;
    int32_t rate=0;
    if(!ld_static_bg_ready()||!ctx||!key||!d||d->static_source_known!=1||
       !d->canvas||ld_drawer_parent_ptr(d->canvas,0)!=ctx||
       (filter&&filter!=d->static_source_filter))return 0;
    memcpy(&rate,key,4);
    return ld_static_bg_rate_mismatch(d->static_source_rate,rate);
}
static bool ld_drawer_cache_try_hook(void *cache,const void *key,const void *rect,void *entry,bool *found){
    uintptr_t lr=(uintptr_t)__builtin_return_address(0),base=g_ld_drawer_parent_engine_base;
    if(__atomic_load_n(&g_drawer_cache_route_ready,__ATOMIC_ACQUIRE)&&
       ((ld_drawer_cache_private_lookup(base,lr)&&key&&ld_drawer_parent_key_force_miss(cache)&&
          ld_drawer_parent_key_equal((const struct ld_drawer_parent_key*)key,&g_tls_ld_drawer_parent_keys.tx->key))||
        (ld_drawer_cache_pre_try(base,lr)&&(uintptr_t)cache>=872u&&
         (ld_prismal_drawer_live_context((uint8_t*)cache-872u)||
          ld_static_bg_prelookup_mismatch((uint8_t*)cache-872u,NULL,key))))){
        /* All three attested callers construct a zero-initialized entry.
         * Return a native miss; never clear or release an existing entry. */
        if(found)*found=false;
        return false;
    }
    return g_orig_drawer_cache_try(cache,key,rect,entry,found);
}
static void ld_drawer_cache_query_hook(void *out,void *filter,void *ctx,const void *rect,
        uint64_t id,uint64_t engaged,const void *key,const void *matrix,int special){
    uintptr_t lr=(uintptr_t)__builtin_return_address(0),base=g_ld_drawer_parent_engine_base;
    if(__atomic_load_n(&g_drawer_cache_route_ready,__ATOMIC_ACQUIRE)&&out&&filter&&
       ld_drawer_cache_pre_query(base,lr)&&
       ((ld_prismal_drawer_live_context(ctx)&&ld_icon_bg_owner_drawer((uintptr_t)filter))||
        ld_static_bg_prelookup_mismatch(ctx,filter,key))){
        /* Query's explicit sret is a fresh 168-byte MiGlassCacheResult.
         * The original miss branch checks byte0 and both texture pairs. */
        memset(out,0,168u);
        return;
    }
    g_orig_drawer_cache_query(out,filter,ctx,rect,id,engaged,key,matrix,special);
}
static inline int ld_drawer_cache_route_install(const struct native_api *api,const struct ld_hyper_engine_info *eng){
    if(__atomic_load_n(&g_drawer_cache_route_ready,__ATOMIC_ACQUIRE))return 1;
    if(!api||!api->hook||!eng||eng->elf_base!=g_ld_drawer_parent_engine_base)return 0;
    /* Complete relevant bodies, before either cache entry is hooked. */
    static const struct ld_engine_region regions[]={
        {"DrawHyperMaterial",0xc3c20c,0x5834,"d898880c9060e1e07fbb4831fd4736d95a067eb0dc4ab2602784fd8ff2b29de7",1},
        {"QueryGlassCache",0xc8461c,0x1810,"fd350a99fcbd65499d166052cafbe01ae571ffb889b299dba0290f1be773c420",1},
        {"TryGet",0xd629c8,0x850,"a7aa72dbb131989849fb17c91f918a293136ab9f452e983f9226b84f279e399b",1},
    };
    if(!ld_engine_regions_match(eng,regions,sizeof regions/sizeof regions[0],1,"drawer live cache route"))return 0;
    if(api->hook((void*)(eng->elf_base+0xd629c8u),(void*)ld_drawer_cache_try_hook,(void**)&g_orig_drawer_cache_try)!=0||
       !g_orig_drawer_cache_try||
       api->hook((void*)(eng->elf_base+0xc8461cu),(void*)ld_drawer_cache_query_hook,(void**)&g_orig_drawer_cache_query)!=0||
       !g_orig_drawer_cache_query)return 0;
    __atomic_store_n(&g_drawer_cache_route_ready,1,__ATOMIC_RELEASE);
    return 1;
}
#endif
#endif
