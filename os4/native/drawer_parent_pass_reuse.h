#ifndef LD_DRAWER_PARENT_PASS_REUSE_H
#define LD_DRAWER_PARENT_PASS_REUSE_H
/* 1383 only. Acquire discards its child snapshot at Compose for an attested
 * drawer parent transaction. Keep that child RenderPass open instead of
 * resolving it and replaying its clip. The real mask/leaf closes are stock.
 * Every optimization belongs to a single fresh private native cache key.
 * No texture pointer or native stack address is retained across Acquire. */
typedef bool (*ld_drawer_end_fn)(void *,bool);
typedef const ld_sp_t *(*ld_drawer_get_fn)(void *);
typedef void (*ld_drawer_restore_fn)(const void *,void *);

/* Revalidate the same leaf pass before deferring either native operation.
 * Check raw pointer aliasing as well as the parent capture's stronger
 * shared_ptr identity proof; different control blocks must not hide aliasing. */
static inline int ld_drawer_pass_reuse_leaf(const struct ld_drawer_parent_key_tx *tx,
        void *pass,void **target){
    uintptr_t configs;unsigned depth;float origin[2];
    const struct ld_drawer_parent_state *s=&g_tls_ld_drawer_parent;
    if(!tx||!tx->active||tx->direct_root||!ld_drawer_parent_scope_active(tx->canvas,tx->ctx)||
       !ld_drawer_parent_stack(tx->canvas,&configs,&depth,origin)||
       ld_drawer_parent_pass(configs,depth-1u)!=pass)return 0;
    for(unsigned i=s->parent_depth;i<depth;i++){
        void *p=ld_drawer_parent_pass(configs,i);
        void *t=ld_drawer_parent_ptr(p,8);
        ld_sp_t current=ld_drawer_parent_target_color(t),alternate={0};
        if(!ld_drawer_parent_pointer(t)||*((uint8_t*)t+0x38u)!=1)return 0;
        memcpy(&alternate,(uint8_t*)t+0xe8u,sizeof alternate);
        if(current.ptr==s->texture.ptr||alternate.ptr==s->texture.ptr)return 0;
        if(i+1u==depth)*target=t;
    }
    return 1;
}
static inline int ld_drawer_pass_reuse_same_leaf(const struct ld_drawer_parent_key_tx *tx){
    const struct ld_drawer_pass_reuse *r=&tx->reuse;
    void *target=NULL;
    return ld_drawer_pass_reuse_leaf(tx,r->pass,&target)&&target==r->target&&
        ld_drawer_parent_ptr(r->pass,32)==r->renderpass&&
        ld_drawer_parent_same_sp(ld_drawer_parent_target_color(target),r->child_color);
}
static inline int ld_drawer_pass_reuse_prepare(void *pass,bool submit,const void *sp,uintptr_t caller){
    struct ld_drawer_parent_key_tx *tx=g_tls_ld_drawer_parent_keys.tx;
    if(!g_ld_drawer_parent_engine_base||caller!=g_ld_drawer_parent_engine_base+0xc467e0u||
       submit||!tx||!tx->active||tx->direct_root)return 0;
    ++tx->endpass_seen;
    if(!tx->fresh||tx->prior_valid||
       tx->reuse.phase!=LD_DRAWER_PASS_STOCK||!ld_drawer_parent_pointer(pass)||
       (uintptr_t)sp<4096u||((uintptr_t)sp&15u))return 0;
    /* In this exact Acquire body, its negative-rate crop is four int64s at
     * sp+528..552, converted directly to floats at c46e78..c46e9c.
     * Inspect before returning success from EndPass, not after it is too late. */
    struct ld_drawer_parent_key native_key;
    int32_t native_rate;
    memcpy(&native_rate,(const uint8_t*)sp+480u,4);
    memcpy(&native_key,(const uint8_t*)sp+1248u,sizeof native_key);
    if(native_rate!=tx->key.rate||!ld_drawer_parent_key_equal(&native_key,&tx->key)||
       ld_drawer_parent_ptr(sp,640u)!=(uint8_t*)tx->canvas+248u)return 0;
    int64_t native[4];float crop[4];memcpy(native,(const uint8_t*)sp+528u,sizeof native);
    for(unsigned i=0;i<4;i++){
        if(native[i]<-32768||native[i]>65536)return 0;
        crop[i]=(float)native[i];
    }
    if(!ld_drawer_parent_prove_crop(tx->canvas,tx->ctx,crop))return 0;
    void *target=NULL;
    if(!ld_drawer_pass_reuse_leaf(tx,pass,&target))return 0;
    void *render=ld_drawer_parent_ptr(pass,32);
    ld_sp_t child=ld_drawer_parent_target_color(target);
    if(!ld_drawer_parent_pointer(render)||!ld_drawer_parent_pointer(ld_drawer_parent_ptr(pass,40))||
       !ld_drawer_parent_pointer(child.ptr)||!ld_drawer_parent_pointer(child.ctrl))return 0;
    tx->reuse=(struct ld_drawer_pass_reuse){.phase=LD_DRAWER_PASS_PREPARED,
        .pass=pass,.target=target,.renderpass=render,.clip_info=(const uint8_t*)sp+640u,
        .child_color=child};
    memcpy(tx->reuse.crop,crop,sizeof crop);
    return 1;
}
/* 0 = stock call, 1 = preserve the same clip, -1 = recover native resolve.
 * A call from another engine site (including a real layer close) is stock. */
static inline int ld_drawer_pass_reuse_clip(const void *info,void *render,uintptr_t caller){
    struct ld_drawer_parent_key_tx *tx=g_tls_ld_drawer_parent_keys.tx;
    if(!tx||!tx->active||tx->reuse.phase!=LD_DRAWER_PASS_PREPARED||
       caller!=g_ld_drawer_parent_engine_base+0xc46cb4u)return 0;
    if(info!=tx->reuse.clip_info||render!=tx->reuse.renderpass||!ld_drawer_pass_reuse_same_leaf(tx))return -1;
    tx->reuse.phase=LD_DRAWER_PASS_CLIP_DEFERRED;
    return 1;
}
/* 1 = preflight and live Compose agree. -1 = stock operations must be
 * recovered before an unresolved child could ever be passed to Compose. */
static inline int ld_drawer_pass_reuse_compose(void *ctx,const float *crop,uintptr_t caller){
    struct ld_drawer_parent_key_tx *tx=g_tls_ld_drawer_parent_keys.tx;
    if(!tx||!tx->active||caller!=g_ld_drawer_parent_engine_base+0xc46ef8u||
       tx->reuse.phase==LD_DRAWER_PASS_STOCK||tx->reuse.phase==LD_DRAWER_PASS_RECOVERED)return 0;
    if(tx->reuse.phase!=LD_DRAWER_PASS_CLIP_DEFERRED||ctx!=tx->ctx||!crop||
       memcmp(crop,tx->reuse.crop,sizeof tx->reuse.crop)||
       !ld_drawer_pass_reuse_same_leaf(tx)||!ld_drawer_parent_prove_crop(tx->canvas,ctx,crop))return -1;
    return 1;
}
/* Roll back the deferred pair using precisely the stock functions and the
 * still-live ClipRestoreInfo. If an unexpected pass transition prevents
 * recovery, the caller must reject the Compose, not sample an unresolved
 * texture. A second recovery is a no-op, including reentrancy. */
static inline int ld_drawer_pass_reuse_recover(struct ld_drawer_parent_key_tx *tx,
        ld_drawer_end_fn end,ld_drawer_get_fn get,ld_drawer_restore_fn restore){
    if(!tx||!tx->active||g_tls_ld_drawer_parent_keys.tx!=tx)return 0;
    struct ld_drawer_pass_reuse *r=&tx->reuse;
    if(r->phase==LD_DRAWER_PASS_RECOVERED)return 1;
    if(r->phase!=LD_DRAWER_PASS_PREPARED&&r->phase!=LD_DRAWER_PASS_CLIP_DEFERRED)return 0;
    if(!end||!get||!restore||!r->clip_info||!ld_drawer_pass_reuse_same_leaf(tx)){
        r->phase=LD_DRAWER_PASS_FAILED;return 0;
    }
    r->phase=LD_DRAWER_PASS_RECOVERING;
    if(!end(r->pass,false)){r->phase=LD_DRAWER_PASS_FAILED;return 0;}
    const ld_sp_t *render=get(r->pass);
    if(!render||!render->ptr||!render->ctrl){r->phase=LD_DRAWER_PASS_FAILED;return 0;}
    restore(r->clip_info,render->ptr);
    r->phase=LD_DRAWER_PASS_RECOVERED;return 1;
}

#ifndef LD_DRAWER_PASS_REUSE_HOST_TEST
static ld_drawer_end_fn g_orig_drawer_pass_end;
static ld_drawer_get_fn g_drawer_pass_get;
static ld_drawer_restore_fn g_orig_drawer_clip_restore;
static int g_drawer_pass_reuse_ready;
__attribute__((used,noinline)) static bool ld_drawer_pass_end_impl(void *pass,bool submit,const void *sp,uintptr_t caller){
    if(__atomic_load_n(&g_drawer_pass_reuse_ready,__ATOMIC_ACQUIRE)&&
       ld_drawer_pass_reuse_prepare(pass,submit,sp,caller))return true;
    return g_orig_drawer_pass_end(pass,submit);
}
/* Capture the native caller's SP before the C prologue. ABI is x0=pass,
 * w1=submit, no other inputs. Preserve its LR through an ordinary tail call. */
#if defined(__aarch64__)
__attribute__((naked,used)) static void ld_drawer_pass_end_hook(void){
    __asm__ volatile("mov x2, sp\nmov x3, x30\nb ld_drawer_pass_end_impl\n");
}
#endif
static inline int ld_drawer_pass_recover_current(void){
    return ld_drawer_pass_reuse_recover(g_tls_ld_drawer_parent_keys.tx,g_orig_drawer_pass_end,
                                       g_drawer_pass_get,g_orig_drawer_clip_restore);
}
static void ld_drawer_clip_restore_hook(const void *info,void *render){
    int action=ld_drawer_pass_reuse_clip(info,render,(uintptr_t)__builtin_return_address(0));
    if(action>0)return;
    if(action<0){(void)ld_drawer_pass_recover_current();return;}
    g_orig_drawer_clip_restore(info,render);
}
static inline int ld_drawer_pass_reuse_install(const struct native_api *api,const struct ld_hyper_engine_info *eng){
#if defined(__aarch64__)
    if(__atomic_load_n(&g_drawer_pass_reuse_ready,__ATOMIC_ACQUIRE))return 1;
    if(!api||!api->hook||!eng||eng->elf_base!=g_ld_drawer_parent_engine_base)return 0;
    /* Install only after the existing icon-clip region verifier, which also
     * attests RestoreClipState. Neither feature changes its readiness gate. */
    static const struct ld_engine_region regions[]={
        {"EndPass",0xd88734,0x38c,"6b30d3f0bd11d9bb9ca040136400bfe6838edac4a89192d3e1947e830fc07cec",1},
        {"GetRenderPass",0xd88b5c,0x11a8,"378c8d3cf2d4fb71305d1a36b8b1a092560dc9eca2914e85a05d692be34673e1",1},
        {"RestoreClipState",0xc6d184,0x364,"ebdc89e35863b3393f0cb4c2ab03563559d8b6c4799c7096b951a104059a4fb3",1},
        {"AutoCommandBuffer constructor",0xc6d4e8,0x1b0,"fefc8df782ffc5a96b976b130076f1f1c1fc38aa9f1e9d06ececb0b5ff1e5560",1},
        {"Acquire",0xc45964,0x2d68,"5d93f3fee620a6d9af51305ab3f54625321fbea0fd71cf5ce47ffb4e746cba82",1},
    };
    if(!ld_engine_regions_match(eng,regions,sizeof regions/sizeof regions[0],1,"drawer parent pass reuse"))return 0;
    g_drawer_pass_get=(ld_drawer_get_fn)(eng->elf_base+0xd88b5cu);
    if(api->hook((void*)(eng->elf_base+0xc6d184u),(void*)ld_drawer_clip_restore_hook,(void**)&g_orig_drawer_clip_restore)!=0||
       !g_orig_drawer_clip_restore||
       api->hook((void*)(eng->elf_base+0xd88734u),(void*)ld_drawer_pass_end_hook,(void**)&g_orig_drawer_pass_end)!=0||
       !g_orig_drawer_pass_end){ld_blog("drawer parent pass reuse hook failed");return 0;}
    __atomic_store_n(&g_drawer_pass_reuse_ready,1,__ATOMIC_RELEASE);
    ld_blog("drawer parent pass reuse ready: exact EndPass/clip restore pair");return 1;
#else
    (void)api;(void)eng;return 0;
#endif
}
#endif
#endif
