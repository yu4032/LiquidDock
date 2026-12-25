#ifndef LD_DRAWER_PARENT_CAPTURE_H
#define LD_DRAWER_PARENT_CAPTURE_H
/* Stock 1383 parent snapshot, used only at a positively identified AllApps
 * ShaderMask SaveLayer. No background is physically painted into the mask.
 * Include after ld_sp_t and ld_sp_release_shared. All state is raster-thread
 * local and must be cleaned at raster-frame exit, including failure paths. */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <stddef.h>

struct ld_drawer_parent_size { int64_t width,height; };
typedef void (*ld_drawer_parent_flip_fn)(ld_sp_t *,void *,float,float,bool,bool,bool);
typedef struct ld_drawer_parent_size (*ld_drawer_parent_size_fn)(const void *);
static ld_drawer_parent_flip_fn g_ld_drawer_parent_flip;
static ld_drawer_parent_size_fn g_ld_drawer_parent_size;
static uintptr_t g_ld_drawer_parent_engine_base;

/* 1383 Acquire c45b58..c45bd4 builds this exact 32-byte key: signed
 * rate, optional op ID (retained for negative rates), window byte, rounded
 * nonnegative blur radii. Native only branches on rate sign/equality-zero;
 * this negative namespace keeps the same live capture algorithm. */
#define LD_DRAWER_PARENT_PRIVATE_RATE_BITS UINT32_C(0x804c4402)
#define LD_DRAWER_PARENT_KEY_CAPACITY 1024u
#define LD_DRAWER_PARENT_SCOPE_LIMIT 8u
struct ld_drawer_parent_key {
    int32_t rate; uint32_t pad0;
    uint64_t id;
    uint8_t window,pad1[3];
    int32_t r1,r2;
    uint32_t pad2;
};
_Static_assert(sizeof(struct ld_drawer_parent_key)==32u &&
    offsetof(struct ld_drawer_parent_key,id)==8u &&
    offsetof(struct ld_drawer_parent_key,window)==16u &&
    offsetof(struct ld_drawer_parent_key,r1)==20u &&
    offsetof(struct ld_drawer_parent_key,r2)==24u,"native glass cache key ABI");
typedef void (*ld_drawer_parent_remove_fn)(void *,const struct ld_drawer_parent_key *);
static ld_drawer_parent_remove_fn g_ld_drawer_parent_remove;
struct ld_drawer_parent_key_record {
    void *ctx; /* identity only; never dereferenced when not current */
    struct ld_drawer_parent_key key;
    unsigned validity; /* 0 reserved, 1 source proven, 2 retry miss */
    void *source_target; /* root target identity only */
    unsigned source_epoch; /* sibling masks change the root backdrop */
};
enum ld_drawer_pass_reuse_phase {
    LD_DRAWER_PASS_STOCK, LD_DRAWER_PASS_PREPARED, LD_DRAWER_PASS_CLIP_DEFERRED,
    LD_DRAWER_PASS_RECOVERING, LD_DRAWER_PASS_RECOVERED, LD_DRAWER_PASS_FAILED,
};
/* All pointers borrow the current Acquire call's native stack/pass only. */
struct ld_drawer_pass_reuse {
    enum ld_drawer_pass_reuse_phase phase;
    void *pass,*target,*renderpass;
    const void *clip_info;
    ld_sp_t child_color;
    float crop[4];
};
struct ld_drawer_parent_key_tx {
    struct ld_drawer_parent_key key;
    void *filter,*canvas,*ctx,*root_pass,*root_target;
    unsigned index,active,prior_valid,did_remap,direct_root,fresh,endpass_seen;
    struct ld_drawer_pass_reuse reuse;
    int32_t original_rate;
};
static __thread struct {
    struct ld_drawer_parent_key_record records[LD_DRAWER_PARENT_KEY_CAPACITY];
    unsigned count,scope_count,disabled;
    void *frame_ctx; /* current root replay identity only */
    struct ld_drawer_parent_key_tx *tx;
} g_tls_ld_drawer_parent_keys;

enum ld_drawer_parent_phase { LD_DRAWER_PARENT_IDLE, LD_DRAWER_PARENT_PENDING, LD_DRAWER_PARENT_ACTIVE };
struct ld_drawer_parent_state {
    enum ld_drawer_parent_phase phase;
    void *canvas,*ctx,*parent_pass,*parent_target,*child_pass,*child_target;
    unsigned parent_depth;
    uint32_t private_rate_bits;
    ld_sp_t texture;
    float origin[2];
    struct ld_drawer_parent_size size;
};
static __thread struct ld_drawer_parent_state g_tls_ld_drawer_parent;

static inline void *ld_drawer_parent_ptr(const void *obj,unsigned off) {
    void *value=NULL;memcpy(&value,(const uint8_t *)obj+off,sizeof value);return value;
}
static inline int ld_drawer_parent_pointer(const void *p) {
    return (uintptr_t)p>=4096u && !((uintptr_t)p&7u);
}
static inline int ld_drawer_parent_vec(const void *canvas,unsigned off,unsigned stride,
        unsigned max,uintptr_t *start,unsigned *count) {
    uintptr_t b=(uintptr_t)ld_drawer_parent_ptr(canvas,off),
              e=(uintptr_t)ld_drawer_parent_ptr(canvas,off+8u);
    if(b==e){*start=b;*count=0;return 1;}
    if(!ld_drawer_parent_pointer((void *)b)||e<b||(e-b)%stride||
       (e-b)/stride>max)return 0;
    *start=b;*count=(unsigned)((e-b)/stride);return 1;
}
static inline int ld_drawer_parent_stack(const void *canvas,uintptr_t *configs,unsigned *depth,
        float origin[2]) {
    uintptr_t origins;unsigned count;
    if(!ld_drawer_parent_pointer(canvas)||
       !ld_drawer_parent_vec(canvas,0x160,24,8,configs,depth)||!*depth||
       !ld_drawer_parent_vec(canvas,0x178,312,7,&origins,&count)||count+1u!=*depth)return 0;
    origin[0]=origin[1]=0.f;
    if(count)memcpy(origin,(const void *)(origins+312u*(count-1u)+0x128u),8);
    return isfinite(origin[0])&&isfinite(origin[1])&&
           fabsf(origin[0])<32768.f&&fabsf(origin[1])<32768.f;
}
static inline void *ld_drawer_parent_pass(uintptr_t configs,unsigned index) {
    return ld_drawer_parent_ptr((const void *)(configs+24u*index),16);
}
static inline ld_sp_t ld_drawer_parent_target_color(const void *target) {
    ld_sp_t texture={0};
    if(!ld_drawer_parent_pointer(target)||*((const uint8_t *)target+0x38)!=1)return texture;
    memcpy(&texture,(const uint8_t *)target+0x10,16);
    if(!texture.ptr)memcpy(&texture,target,16);
    return texture;
}
static inline int ld_drawer_parent_same_sp(ld_sp_t a,ld_sp_t b) {
    return a.ptr&&a.ctrl&&a.ptr==b.ptr&&a.ctrl==b.ctrl;
}
/* Existing EntityPassTarget holds the current resolved color and the alternate
 * resolve pair at +0xe8. GetRenderPass swaps the two at d89400..d8940c.
 * A shared_ptr by itself is not a lease: accept only a snapshot that remains
 * owned by this still-live parent target. Never manipulate native cache leases. */
static inline int ld_drawer_parent_target_owns(const void *target,ld_sp_t texture) {
    if(!ld_drawer_parent_pointer(target)||*((const uint8_t *)target+0x38)!=1)return 0;
    ld_sp_t alternate;memcpy(&alternate,(const uint8_t *)target+0xe8,16);
    return ld_drawer_parent_same_sp(texture,ld_drawer_parent_target_color(target))||
           ld_drawer_parent_same_sp(texture,alternate);
}
static inline int ld_drawer_parent_owned(const struct ld_drawer_parent_state *s) {
    return ld_drawer_parent_pointer(s->parent_pass)&&
           ld_drawer_parent_ptr(s->parent_pass,8)==s->parent_target&&
           ld_drawer_parent_target_owns(s->parent_target,s->texture);
}
static inline void ld_drawer_parent_capture_release(void) {
    uint8_t *ctrl=g_tls_ld_drawer_parent.texture.ctrl;
    memset(&g_tls_ld_drawer_parent,0,sizeof g_tls_ld_drawer_parent);
    if(ctrl)ld_sp_release_shared(ctrl);
}
/* Only the root RenderToTarget scope calls frame_end (at ingress/egress).
 * Restore merely ends the capture scope. Never evict a currently sampled
 * private texture: the next root scope's begin performs native Remove. */
static inline void ld_drawer_parent_frame_end(void) {
    ld_drawer_parent_capture_release();
    g_tls_ld_drawer_parent_keys.frame_ctx=NULL;
    g_tls_ld_drawer_parent_keys.scope_count=0;
    if(g_tls_ld_drawer_parent_keys.tx)g_tls_ld_drawer_parent_keys.disabled=1;
}
static inline int ld_drawer_parent_key_equal(const struct ld_drawer_parent_key *a,
        const struct ld_drawer_parent_key *b) {
    return a->rate==b->rate&&a->id==b->id&&a->window==b->window&&a->r1==b->r1&&a->r2==b->r2;
}
/* A root can replay several category masks. Each has its own native key
 * namespace, including during page transitions where app op IDs may repeat.
 * Clean only prior-frame entries on the first scope in this ContentContext;
 * never release leases for another mask already rendered in this root. */
static inline int ld_drawer_parent_key_prepare_context(void *ctx) {
    if(!ctx||!g_ld_drawer_parent_remove||g_tls_ld_drawer_parent_keys.disabled||
       g_tls_ld_drawer_parent_keys.tx)return 0;
    if(g_tls_ld_drawer_parent_keys.frame_ctx!=ctx){
        if(g_tls_ld_drawer_parent_keys.frame_ctx)return 0;
        g_tls_ld_drawer_parent_keys.frame_ctx=ctx;
        unsigned keep=0;
        for(unsigned i=0;i<g_tls_ld_drawer_parent_keys.count;i++){
            struct ld_drawer_parent_key_record *r=&g_tls_ld_drawer_parent_keys.records[i];
            if(r->ctx==ctx){
                /* Only dereference the current ContentContext. Old-address
                 * reuse is harmless within the private negative namespace. */
                g_ld_drawer_parent_remove((uint8_t *)ctx+872u,&r->key);
            }else{
                if(keep!=i)g_tls_ld_drawer_parent_keys.records[keep]=*r;
                ++keep;
            }
        }
        g_tls_ld_drawer_parent_keys.count=keep;
    }
    return 1;
}
static inline uint32_t ld_drawer_parent_key_prepare_scope(void *ctx) {
    if(g_tls_ld_drawer_parent_keys.scope_count>=LD_DRAWER_PARENT_SCOPE_LIMIT||
       !ld_drawer_parent_key_prepare_context(ctx)||
       g_tls_ld_drawer_parent_keys.count>=LD_DRAWER_PARENT_KEY_CAPACITY)return 0;
    return LD_DRAWER_PARENT_PRIVATE_RATE_BITS+g_tls_ld_drawer_parent_keys.scope_count++;
}
static inline int ld_drawer_parent_match(const struct ld_drawer_parent_state *s,
        void *canvas,unsigned min_depth,uintptr_t *configs,unsigned *depth) {
    float current_origin[2];
    if(s->canvas!=canvas||!ld_drawer_parent_stack(canvas,configs,depth,current_origin)||
       *depth<min_depth||ld_drawer_parent_ptr(canvas,0)!=s->ctx||
       ld_drawer_parent_pass(*configs,s->parent_depth-1u)!=s->parent_pass||
       !ld_drawer_parent_owned(s))return 0;
    return 1;
}
static inline int ld_drawer_parent_begin(void *canvas) {
    struct ld_drawer_parent_state *s=&g_tls_ld_drawer_parent;
    if(s->phase!=LD_DRAWER_PARENT_IDLE||!g_ld_drawer_parent_flip||
       !g_ld_drawer_parent_size||!g_ld_drawer_parent_engine_base)return 0;
    uintptr_t configs;unsigned depth;
    float origin[2];
    /* V1 requires the root pass: a nested parent may itself be translucent
     * over an unobserved ancestor. No multi-ancestor composition is proven. */
    if(!ld_drawer_parent_stack(canvas,&configs,&depth,origin)||depth!=1u)return 0;
    /* Require integral origin: both passes use device-pixel coordinates.
     * Fractional or transformed render targets are not attested here. */
    if(origin[0]!=floorf(origin[0])||origin[1]!=floorf(origin[1]))return 0;
    void *parent=ld_drawer_parent_pass(configs,depth-1u);
    if(!ld_drawer_parent_pointer(parent)||!ld_drawer_parent_pointer(ld_drawer_parent_ptr(parent,32)))return 0;
    void *target=ld_drawer_parent_ptr(parent,8);
    ld_sp_t before=ld_drawer_parent_target_color(target);
    if(!ld_drawer_parent_pointer(before.ptr)||!ld_drawer_parent_pointer(before.ctrl))return 0;
    void *vt=ld_drawer_parent_ptr(before.ptr,0);
    if((uintptr_t)vt!=g_ld_drawer_parent_engine_base+0x119f270u||
       (uintptr_t)ld_drawer_parent_ptr(vt,40)!=g_ld_drawer_parent_engine_base+0xdb2860u)return 0;
    const struct ld_drawer_parent_size sz=g_ld_drawer_parent_size(before.ptr);
    if(sz.width<1||sz.height<1||sz.width>32768||sz.height>32768)return 0;
    void *ctx=ld_drawer_parent_ptr(canvas,0);
    if(!ld_drawer_parent_pointer(ctx))return 0;
    uint32_t private_rate_bits=ld_drawer_parent_key_prepare_scope(ctx);
    if(!private_rate_bits)return 0;
    *s=(struct ld_drawer_parent_state){
        .phase=LD_DRAWER_PARENT_PENDING,.canvas=canvas,.ctx=ctx,.parent_pass=parent,
        .parent_target=target,.parent_depth=depth,.private_rate_bits=private_rate_bits,
        .origin={origin[0],origin[1]},.size=sz
    };
    /* Native advanced-blending caller c2cf80 supplies all-false flags, retaining
     * the pass stack, resolving before reopening and replaying its exact clips. */
    g_ld_drawer_parent_flip(&s->texture,canvas,origin[0],origin[1],false,false,false);
    unsigned new_depth;
    if(!ld_drawer_parent_same_sp(before,s->texture)||
       !ld_drawer_parent_match(s,canvas,depth,&configs,&new_depth)||new_depth!=depth){
        ld_drawer_parent_capture_release();return 0;
    }
    return 1;
}
/* Call only for a begin that returned true and *after* the real SaveLayer. */
static inline int ld_drawer_parent_after(void *canvas) {
    struct ld_drawer_parent_state *s=&g_tls_ld_drawer_parent;
    uintptr_t configs;unsigned depth;
    if(s->phase!=LD_DRAWER_PARENT_PENDING||s->canvas!=canvas)return 0;
    if(!ld_drawer_parent_match(s,canvas,s->parent_depth+1u,&configs,&depth)||depth!=s->parent_depth+1u){
        ld_drawer_parent_capture_release();return 0;
    }
    void *child=ld_drawer_parent_pass(configs,s->parent_depth);
    if(!ld_drawer_parent_pointer(child)||child==s->parent_pass||
       !ld_drawer_parent_pointer(ld_drawer_parent_ptr(child,8))){
        ld_drawer_parent_capture_release();return 0;
    }
    s->child_pass=child;s->child_target=ld_drawer_parent_ptr(child,8);
    s->phase=LD_DRAWER_PARENT_ACTIVE;return 1;
}
/* Call after every native Restore. Leaving the witnessed child destroys the
 * borrowing scope; routine nested restore keeps it alive. */
static inline void ld_drawer_parent_restore(void *canvas) {
    struct ld_drawer_parent_state *s=&g_tls_ld_drawer_parent;
    if(s->phase!=LD_DRAWER_PARENT_ACTIVE||s->canvas!=canvas)return;
    uintptr_t configs;unsigned depth;
    if(!ld_drawer_parent_match(s,canvas,s->parent_depth+1u,&configs,&depth)||
       ld_drawer_parent_pass(configs,s->parent_depth)!=s->child_pass||
       ld_drawer_parent_ptr(s->child_pass,8)!=s->child_target)
        ld_drawer_parent_capture_release();
}
static inline void *ld_drawer_parent_child_target(const struct ld_drawer_parent_state *s,
        uintptr_t configs,unsigned depth) {
    void *target=NULL;
    for(unsigned i=s->parent_depth;i<depth;i++){
        void *child=ld_drawer_parent_pass(configs,i);
        if(!ld_drawer_parent_pointer(child))return NULL;
        target=ld_drawer_parent_ptr(child,8);
        if(!ld_drawer_parent_pointer(target)||target==s->parent_target||
           ld_drawer_parent_target_owns(target,s->texture))return NULL;
    }
    return target;
}

/* Shared transaction reservation. Mask rates identify immutable parent
 * snapshots. Direct-root rate is separate: its nonzero op-ID cache may
 * follow native validity only in the same root target and sibling epoch;
 * ID0 root cache always misses because the root itself can change. */
static inline int ld_drawer_key_reserve(void *canvas,void *ctx,void *filter,uintptr_t id,
        uintptr_t optional_engaged,uint32_t bits,void *root_pass,void *root_target,
        struct ld_drawer_parent_key_tx *tx) {
    int32_t rate;float r1,r2;uint8_t window;
    if(!tx||tx->active||g_tls_ld_drawer_parent_keys.tx||g_tls_ld_drawer_parent_keys.disabled||!filter||!bits)return 0;
    memcpy(&rate,(uint8_t *)filter+0x34u,4);
    memcpy(&r1,(uint8_t *)filter+0x28u,4);memcpy(&r2,(uint8_t *)filter+0x2cu,4);
    window=*((uint8_t *)filter+0x38u);
    if(rate!=-1||window>1||!isfinite(r1)||!isfinite(r2))return 0;
    /* Native key retains optional value only if engaged (including zero). */
    struct ld_drawer_parent_key key={.id=(optional_engaged&1u)?id:0,.window=window,
        .r1=(int32_t)roundf(fminf(fmaxf(r1,0.f),1000.f)),
        .r2=(int32_t)roundf(fminf(fmaxf(r2,0.f),1000.f))};
    memcpy(&key.rate,&bits,4);
    unsigned i;
    for(i=0;i<g_tls_ld_drawer_parent_keys.count;i++){
        const struct ld_drawer_parent_key_record *r=&g_tls_ld_drawer_parent_keys.records[i];
        if(r->ctx==ctx&&ld_drawer_parent_key_equal(&key,&r->key))break;
    }
    unsigned fresh=(i==g_tls_ld_drawer_parent_keys.count);
    if(fresh){
        if(i==LD_DRAWER_PARENT_KEY_CAPACITY)return 0;
        g_tls_ld_drawer_parent_keys.records[i]=(struct ld_drawer_parent_key_record){.ctx=ctx,.key=key};
        ++g_tls_ld_drawer_parent_keys.count;
    }
    struct ld_drawer_parent_key_record *r=&g_tls_ld_drawer_parent_keys.records[i];
    unsigned direct=(root_pass!=NULL);
    unsigned prior=(r->validity==1)&&(!direct||(key.id!=0&&r->source_target==root_target&&
            r->source_epoch==g_tls_ld_drawer_parent_keys.scope_count));
    r->source_target=root_target;r->source_epoch=g_tls_ld_drawer_parent_keys.scope_count;
    *tx=(struct ld_drawer_parent_key_tx){.key=key,.filter=filter,.canvas=canvas,.ctx=ctx,
        .root_pass=root_pass,.root_target=root_target,.index=i,.active=1,.direct_root=direct,
        .prior_valid=prior,.original_rate=rate,.fresh=fresh};
    g_tls_ld_drawer_parent_keys.tx=tx;
    memcpy((uint8_t *)filter+0x34u,&bits,4);
    return 1;
}
static inline int ld_drawer_parent_scope_active(void *canvas,void *ctx) {
    struct ld_drawer_parent_state *s=&g_tls_ld_drawer_parent;
    uintptr_t configs;unsigned depth;
    return s->phase==LD_DRAWER_PARENT_ACTIVE&&s->private_rate_bits&&s->ctx==ctx&&
       ld_drawer_parent_match(s,canvas,s->parent_depth+1u,&configs,&depth)&&
       ld_drawer_parent_pass(configs,s->parent_depth)==s->child_pass&&
       ld_drawer_parent_ptr(s->child_pass,8)==s->child_target&&
       ld_drawer_parent_child_target(s,configs,depth);
}
/* A failed/remap-rejected producer may retry through the real native miss
 * path. It never manually evicts a current-scope lease. */
static inline int ld_drawer_parent_key_before(void *canvas,void *filter,uintptr_t id,
        uintptr_t optional_engaged,struct ld_drawer_parent_key_tx *tx) {
    struct ld_drawer_parent_state *s=&g_tls_ld_drawer_parent;
    if(!ld_drawer_parent_scope_active(canvas,s->ctx))return 0;
    return ld_drawer_key_reserve(canvas,s->ctx,filter,id,optional_engaged,s->private_rate_bits,NULL,NULL,tx);
}
static inline int ld_drawer_root_scope_active(void *canvas,void *ctx) {
    uintptr_t configs;unsigned depth;float origin[2];
    if(g_tls_ld_drawer_parent.phase!=LD_DRAWER_PARENT_IDLE||!ld_drawer_parent_pointer(ctx)||
       !ld_drawer_parent_stack(canvas,&configs,&depth,origin)||depth!=1u||
       ld_drawer_parent_ptr(canvas,0)!=ctx)return 0;
    void *pass=ld_drawer_parent_pass(configs,0);
    return ld_drawer_parent_pointer(pass)&&ld_drawer_parent_pointer(ld_drawer_parent_ptr(pass,8));
}
/* The caller independently proves drawer mode and inactive mask, not merely
 * a root-sized icon. No snapshot substitution occurs in this path. */
static inline int ld_drawer_root_key_before(void *canvas,void *filter,uintptr_t id,
        uintptr_t optional_engaged,struct ld_drawer_parent_key_tx *tx) {
    if(!ld_drawer_parent_pointer(canvas))return 0;
    void *ctx=ld_drawer_parent_ptr(canvas,0);
    if(!ld_drawer_parent_pointer(ctx)||!ld_drawer_root_scope_active(canvas,ctx)||
       !ld_drawer_parent_key_prepare_context(ctx))return 0;
    uintptr_t configs;unsigned depth;float origin[2];
    if(!ld_drawer_parent_stack(canvas,&configs,&depth,origin)||depth!=1u)return 0;
    void *pass=ld_drawer_parent_pass(configs,0),*target=ld_drawer_parent_ptr(pass,8);
    return ld_drawer_key_reserve(canvas,ctx,filter,id,optional_engaged,
            LD_DRAWER_PARENT_PRIVATE_RATE_BITS+LD_DRAWER_PARENT_SCOPE_LIMIT,pass,target,tx);
}
static inline int ld_drawer_root_tx_active(const struct ld_drawer_parent_key_tx *tx,
        void *canvas,void *ctx) {
    if(!tx||!tx->active||!tx->direct_root||tx->canvas!=canvas||tx->ctx!=ctx||
       !ld_drawer_root_scope_active(canvas,ctx))return 0;
    uintptr_t configs;unsigned depth;float origin[2];
    return ld_drawer_parent_stack(canvas,&configs,&depth,origin)&&depth==1u&&
        ld_drawer_parent_pass(configs,0)==tx->root_pass&&
        ld_drawer_parent_ptr(tx->root_pass,8)==tx->root_target;
}
/* Actual native Compose producer proves the unmodified source is the root
 * pass color. Do not label a wallpaper-only or unrelated texture as valid. */
static inline int ld_drawer_root_observe_compose(void *canvas,void *ctx,const ld_sp_t *snap,
        const float crop[4]) {
    struct ld_drawer_parent_key_tx *tx=g_tls_ld_drawer_parent_keys.tx;
    if(!ld_drawer_root_tx_active(tx,canvas,ctx)||!snap||!snap->ptr||!crop||
       !ld_drawer_parent_target_owns(tx->root_target,*snap)||!g_ld_drawer_parent_size)return 0;
    void *vt=ld_drawer_parent_ptr(snap->ptr,0);
    if((uintptr_t)vt!=g_ld_drawer_parent_engine_base+0x119f270u||
       (uintptr_t)ld_drawer_parent_ptr(vt,40)!=g_ld_drawer_parent_engine_base+0xdb2860u)return 0;
    const struct ld_drawer_parent_size sz=g_ld_drawer_parent_size(snap->ptr);
    if(sz.width<1||sz.height<1||sz.width>32768||sz.height>32768)return 0;
    for(unsigned i=0;i<4;i++)if(!isfinite(crop[i]))return 0;
    if(crop[0]<0||crop[1]<0||crop[2]<=crop[0]||crop[3]<=crop[1]||
       crop[2]>(float)sz.width||crop[3]>(float)sz.height)return 0;
    tx->did_remap=1;return 1;
}
/* Only the exact QueryGlassCache -> TryGet return address c84978 calls
 * this gate. Skipping a lookup here (fresh native output entry) preserves
 * all other Query miss/expansion bookkeeping and avoids unproven reuse. */
static inline int ld_drawer_parent_key_force_miss(const void *cache) {
    const struct ld_drawer_parent_key_tx *tx=g_tls_ld_drawer_parent_keys.tx;
    return tx&&tx->active&&!tx->prior_valid&&
           cache==(const uint8_t *)tx->ctx+872u&&
           (tx->direct_root?ld_drawer_root_tx_active(tx,tx->canvas,tx->ctx):
                            ld_drawer_parent_scope_active(tx->canvas,tx->ctx));
}
/* Restore the filter before any continuation. Result byte0 is the native
 * Query hit bit; result+88 holds returned native key. 1=parent result,
 * 0=ordinary source/no remap, -1=retry the original now-restored filter.
 * A fresh private hit without a producer is never allowed to reach drawing. */
static inline int ld_drawer_parent_key_after(struct ld_drawer_parent_key_tx *tx,
        bool ok,const void *result) {
    if(!tx||!tx->active)return 0;
    memcpy((uint8_t *)tx->filter+0x34u,&tx->original_rate,4);
    tx->active=0;
    if(g_tls_ld_drawer_parent_keys.tx!=tx){
        g_tls_ld_drawer_parent_keys.disabled=1;return -1;
    }
    g_tls_ld_drawer_parent_keys.tx=NULL;
    struct ld_drawer_parent_key_record *r=&g_tls_ld_drawer_parent_keys.records[tx->index];
    bool hit=result&&(*(const uint8_t *)result&1u);
    if(!ok){r->validity=2;return -1;}
    if(result){
        struct ld_drawer_parent_key returned;memcpy(&returned,(const uint8_t *)result+88u,sizeof returned);
        if(!ld_drawer_parent_key_equal(&tx->key,&returned)){
            r->validity=2;g_tls_ld_drawer_parent_keys.disabled=1;return -1;
        }
    }else {
        r->validity=2;return -1;
    }
    if(tx->did_remap||(hit&&tx->prior_valid)){r->validity=1;return 1;}
    r->validity=2;
    return hit?-1:0;
}

/* Single immutable-parent admission, shared by the pre-resolve witness and
 * the real Compose call. This proof never publishes a cache result. */
static inline const struct ld_drawer_parent_state *ld_drawer_parent_prove_crop(
        void *canvas,void *ctx,const float crop[4]) {
    const struct ld_drawer_parent_state *s=&g_tls_ld_drawer_parent;
    const struct ld_drawer_parent_key_tx *tx=g_tls_ld_drawer_parent_keys.tx;
    if(!tx||!tx->active||tx->direct_root||tx->canvas!=canvas||tx->ctx!=ctx||!crop||
       !ld_drawer_parent_scope_active(canvas,ctx))return NULL;
    for(unsigned i=0;i<4;i++)if(!isfinite(crop[i]))return NULL;
    if(crop[2]<=crop[0]||crop[3]<=crop[1]||
       crop[0]<s->origin[0]||crop[1]<s->origin[1]||
       crop[2]>s->origin[0]+(float)s->size.width||crop[3]>s->origin[1]+(float)s->size.height)return NULL;
    return s;
}
/* Compose receives absolute crop coordinates, not child-local coordinates.
 * Replace its x1/backdrop and x4/backdrop_offset only. Leave wallpaper (x2),
 * crop (x3), wallpaper offset/transform (x5/x6) and command/pass untouched.
 * No child texture contents are consumed; preserve native single/dual-input
 * composition and the original gradient pass. */
static inline int ld_drawer_parent_remap(void *canvas,void *ctx,const ld_sp_t *snap,
        const ld_sp_t *wp,const float crop[4],const ld_sp_t **out_snap,const float **out_origin) {
    if(!snap||!wp||!out_snap||!out_origin)return 0;
    const struct ld_drawer_parent_state *s=ld_drawer_parent_prove_crop(canvas,ctx,crop);
    if(!s)return 0;
    *out_snap=&s->texture;*out_origin=s->origin;
    g_tls_ld_drawer_parent_keys.tx->did_remap=1;return 1;
}

#ifndef LD_DRAWER_PARENT_CAPTURE_HOST_TEST
/* Run before any hooks touch these regions. Complete instruction-region
 * hashes are from the exact 1383 engine SHA256 77a3901d...15e2b. */
static inline int ld_drawer_parent_install(const struct ld_hyper_engine_info *eng) {
    static const struct ld_engine_region regions[]={
        {"FlipBackdrop",0xc2d91c,0xd3c,"b006d4159fa9479aaf47d11d9ac37571584fddf02106f3027dda3dc2e177eaa7",1},
        {"SaveLayer",0xc34d58,0x43dc,"b9f854d6170e56ec05fc2347cbd6e6ceaa49d87fc41d520ccdc3e25b15ceb3c9",1},
        {"Restore",0xc2ae84,0x265c,"4d26f849a73b5da18c334a80450536bd65d31e0de3caa269a1e8fc4d34d3183c",1},
        {"EndPass",0xd88734,0x38c,"6b30d3f0bd11d9bb9ca040136400bfe6838edac4a89192d3e1947e830fc07cec",1},
        {"GetRenderPass",0xd88b5c,0x11a8,"378c8d3cf2d4fb71305d1a36b8b1a092560dc9eca2914e85a05d692be34673e1",1},
        {"GetTexture",0xd88ac0,0x9c,"ae7188bae41cf243f168e29d87bdd5fa70c4e4970705b1c1d4f0a28c75eee253",1},
        {"TextureVK::GetSize",0xdb2860,0xc,"555f60d5f2bd8c2d583a7065ec07d06b98fa39a0689e802817a023473f32e91d",1},
        {"AutoCommandBuffer destructor",0xc6d698,0x158,"e5cbe3a17052760bfe79797d8a32118bb50cb56955a7a7fdcca22d5900cb309e",1},
        {"ContextVK::Enqueue",0xde761c,0x310,"279c7272622e8025aa95fb0bea5c1763dd0b0ac207f2626f46b775a8ec9ff513",1},
        {"Acquire",0xc45964,0x2d68,"5d93f3fee620a6d9af51305ab3f54625321fbea0fd71cf5ce47ffb4e746cba82",1},
        {"QueryGlassCache",0xc8461c,0x1810,"fd350a99fcbd65499d166052cafbe01ae571ffb889b299dba0290f1be773c420",1},
        {"TryGet",0xd629c8,0x850,"a7aa72dbb131989849fb17c91f918a293136ab9f452e983f9226b84f279e399b",1},
        {"BlurCacheKey find",0xd63218,0x184,"c9de514f238bc8b6a5a43c926584e4d350fd91aad68f6dd0be5a90a4363ddc8c",1},
        {"Remove",0xd63cd0,0xec,"b7031b108a528c2c71a4098056ac4a6c0c2c19a2ce6d4c3e2e1129fdb70365cd",1},
        {"Compose",0xc76290,0x964,"ce9a2b251c26b7a9675ad5a15bf02a3f84e9bdfd75588b8b6c20373b9c574f15",1},
        {"Compose dual-source",0xc76d4c,0x15f0,"5bb899cac3a536563120532a771ffda958f15db20e23f00aab54feb3a8f8d34a",1},
        {"Compose x1-only",0xc78e34,0x834,"436a1971f0878ba3d81df63a94d82df159ad0a071da80ba1a9964e9883c39b80",1}
    };
    if(!eng)return 0;
    if(g_ld_drawer_parent_engine_base)return g_ld_drawer_parent_engine_base==eng->elf_base;
    if(!ld_engine_regions_match(eng,regions,sizeof regions/sizeof regions[0],1,"drawer parent sampling"))return 0;
    g_ld_drawer_parent_flip=(ld_drawer_parent_flip_fn)(eng->elf_base+0xc2d91cu);
    g_ld_drawer_parent_size=(ld_drawer_parent_size_fn)(eng->elf_base+0xdb2860u);
    g_ld_drawer_parent_remove=(ld_drawer_parent_remove_fn)(eng->elf_base+0xd63cd0u);
    g_ld_drawer_parent_engine_base=eng->elf_base;
    return 1;
}
#endif
#endif
