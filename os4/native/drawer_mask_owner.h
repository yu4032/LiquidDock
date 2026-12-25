#ifndef LD_DRAWER_MASK_OWNER_H
#define LD_DRAWER_MASK_OWNER_H
/* Exact stock 1383 provenance for the ordinary drawer TopFadeMask.
 * RenderFadeMaskBase.paint does not copy DebugCreator into its layer.
 * Read the stock creator from its actual RenderTopFadeMask at pushLayer,
 * then associate the fresh native CanvasGradient peer with a native
 * ShaderMaskLayer through the stock pushShaderMask dispatcher. Never
 * retain a Dart reference or alter a managed object. */
#include "preview_source.h"

#define LD_DRAWER_MASK_OWNER_SLOTS 256u
struct ld_drawer_mask_keys { uintptr_t keys[LD_DRAWER_MASK_OWNER_SLOTS]; unsigned live; };
static pthread_mutex_t g_drawer_mask_owner_lock=PTHREAD_MUTEX_INITIALIZER;
static struct ld_drawer_mask_keys g_drawer_mask_shaders,g_drawer_mask_layers;
static int g_drawer_mask_owner_ready __attribute__((unused));
static uintptr_t g_drawer_mask_builder_entry __attribute__((unused));

/* Fixed-size table: exhaustion is an unsupported witness, never evict a
 * live owner. All deletion and publication are serialized with lookup. */
static inline int ld_drawer_mask_key(struct ld_drawer_mask_keys *t,uintptr_t p,int action){
    if(!p||(p&7u))return 0;
    /* Most native shader and mask destruction belongs to unrelated
     * Flutter content. An empty table never needs to acquire the lock. */
    if(action<=0&&!__atomic_load_n(&t->live,__ATOMIC_ACQUIRE))return 0;
    int found=0;unsigned free_slot=LD_DRAWER_MASK_OWNER_SLOTS;
    pthread_mutex_lock(&g_drawer_mask_owner_lock);
    for(unsigned i=0;i<LD_DRAWER_MASK_OWNER_SLOTS;i++){
        uintptr_t q=t->keys[i];
        if(q==p){
            found=1;
            if(action<0){t->keys[i]=0;__atomic_sub_fetch(&t->live,1,__ATOMIC_RELEASE);}
            break;
        }
        if(!q&&free_slot==LD_DRAWER_MASK_OWNER_SLOTS)free_slot=i;
    }
    if(action>0&&!found&&free_slot<LD_DRAWER_MASK_OWNER_SLOTS){
        t->keys[free_slot]=p;
        __atomic_add_fetch(&t->live,1,__ATOMIC_RELEASE);
        found=1;
    }
    pthread_mutex_unlock(&g_drawer_mask_owner_lock);
    return found;
}
static inline int ld_drawer_mask_is_layer(uintptr_t layer){
    return __atomic_load_n(&g_drawer_mask_owner_ready,__ATOMIC_ACQUIRE)&&
        ld_drawer_mask_key(&g_drawer_mask_layers,layer,0);
}
/* ListenableBuilder._wrapTopFadeMask uses widget+0xf builder,
 * widget+0x13 fixed child. Its exact closure produces TopFadeMask,
 * whose +0xb is the very same child. */
static inline int ld_drawer_mask_widget_witness(const struct ld_preview_heap *h,
                                              uintptr_t element,uintptr_t entry){
    uintptr_t w=ld_preview_source_ref(h,element,0x17);
    uintptr_t ro=ld_preview_source_ref(h,element,0x3b);
    if(!entry||ld_preview_source_cid(h,w)!=0x2162u||ld_preview_source_cid(h,ro)!=0x17a9u)return 0;
    uintptr_t parent=ld_preview_source_ref(h,element,7);
    uintptr_t bw=ld_preview_source_ref(h,parent,0x17);
    uintptr_t child=ld_preview_source_ref(h,w,0xb);
    if(!parent||parent==element||ld_preview_source_cid(h,bw)!=0x2627u||!child||
       ld_preview_source_ref(h,bw,0x13)!=child)return 0;
    uintptr_t closure=ld_preview_source_ref(h,bw,0xf),ctx=ld_preview_source_ref(h,closure,0x17),pc=0;
    uint32_t count=0;
    return ld_preview_source_cid(h,closure)==0x39u&&h->read(closure+0x1f,&pc,8)&&pc==entry&&
        ld_preview_source_cid(h,ctx)==0x1du&&h->read(ctx+7,&count,4)&&count==1&&
        ld_preview_source_ref(h,ctx,0xf)!=0;
}
static inline int ld_drawer_mask_creator_needs_stock(const struct ld_preview_heap *h,uintptr_t element){
    if(!__atomic_load_n(&g_drawer_mask_owner_ready,__ATOMIC_ACQUIRE)||
       !ld_drawer_mask_widget_witness(h,element,g_drawer_mask_builder_entry))return 0;
    uintptr_t ro=ld_preview_source_ref(h,element,0x3b),creator=ld_preview_source_ref(h,ro,0x17);
    return ld_preview_source_cid(h,creator)!=0x15e0u||ld_preview_source_ref(h,creator,7)!=element;
}
/* Mirrors _NativeSceneBuilder.pushShaderMask at 18d2308..2320:
 * Dart Shader+7 compressed carrier, carrier+7 full native field address,
 * dereference field to CanvasGradient peer. */
static inline uintptr_t ld_drawer_mask_shader_peer(const struct ld_preview_heap *h,
        uintptr_t ro,uintptr_t layer,uintptr_t builder_entry,uintptr_t gradient_vtable){
    if(ld_preview_source_cid(h,ro)!=0x17a9u||ld_preview_source_cid(h,layer)!=0x170eu||
       ld_preview_source_ref(h,ld_preview_source_ref(h,ro,0x33),0xb)!=layer)return 0;
    uintptr_t creator=ld_preview_source_ref(h,ro,0x17),element=ld_preview_source_ref(h,creator,7);
    if(ld_preview_source_cid(h,creator)!=0x15e0u||ld_preview_source_ref(h,element,0x3b)!=ro||
       !ld_drawer_mask_widget_witness(h,element,builder_entry))return 0;
    uintptr_t shader=ld_preview_source_ref(h,layer,0x4f),carrier=ld_preview_source_ref(h,shader,7);
    uintptr_t field=0,peer=0,vt=0;
    if(ld_preview_source_cid(h,shader)!=0x2de1u||!carrier||
       !h->read(carrier+7,&field,8)||field<4096u||(field&7u)||
       !h->read(field,&peer,8)||peer<4096u||(peer&7u)||
       !h->read(peer,&vt,8)||vt!=gradient_vtable)return 0;
    return peer;
}

#if defined(__aarch64__) && !defined(LD_DRAWER_MASK_OWNER_CORE_ONLY)
#include "engine_region_attestation.h"
static uintptr_t g_drawer_mask_engine;
static uintptr_t g_drawer_mask_paint_return __attribute__((used));
static void *g_orig_drawer_mask_push_layer __attribute__((used));
static __thread int g_drawer_mask_native_push;
static void (*g_orig_drawer_mask_ffi)(void*,void*,void*,int,int,void*,double,double,double,double);
static void (*g_orig_drawer_mask_native_push)(void*,void*);
static void (*g_orig_drawer_gradient_d1)(void*),(*g_orig_drawer_gradient_d0)(void*);
static void (*g_orig_drawer_layer_d1)(void*),(*g_orig_drawer_layer_d0)(void*);

__attribute__((used)) static void ld_drawer_mask_observe_push(struct ld_dart_context *c){
    if(!__atomic_load_n(&g_drawer_mask_owner_ready,__ATOMIC_ACQUIRE)||
       __atomic_load_n(&g_ws_is_laptop_mode,__ATOMIC_ACQUIRE)||
       c->x[30]!=g_drawer_mask_paint_return)return;
    uintptr_t ro=0,fp=c->x[29];
    if(fp<4096||!ld_read_heap(fp-0x28,&ro,8))return;
    const struct ld_preview_heap h={.base=c->x[28]<<32,.null_obj=c->x[22],.read=ld_read_heap};
    uintptr_t peer=ld_drawer_mask_shader_peer(&h,ro,c->x[2],g_drawer_mask_builder_entry,
                                             g_drawer_mask_engine+0x11a2bc8u);
    if(peer)ld_drawer_mask_key(&g_drawer_mask_shaders,peer,1);
}
LD_DART_OBSERVER(repl_drawer_mask_push_layer_observed,ld_drawer_mask_observe_push,g_orig_drawer_mask_push_layer)
/* PaintingContext.pushLayer is used by all compositing widgets. Check the
 * exact caller before entering the C observer or touching any heap fields. */
__attribute__((naked,used)) static void repl_drawer_mask_push_layer(void){
    __asm__ volatile(
        "adrp x16, g_drawer_mask_paint_return\n"
        "ldr x16, [x16, :lo12:g_drawer_mask_paint_return]\n"
        "cmp x30, x16\n"
        "b.ne 1f\n"
        "adrp x16, g_drawer_mask_owner_ready\n"
        "add x16, x16, :lo12:g_drawer_mask_owner_ready\n"
        "ldar w16, [x16]\n"
        "cbnz w16, repl_drawer_mask_push_layer_observed\n"
        "1: adrp x16, g_orig_drawer_mask_push_layer\n"
        "ldr x16, [x16, :lo12:g_orig_drawer_mask_push_layer]\n"
        "br x16\n"
    );
}
/* Native FFI retains its exact Shader peer (x2) and calls PushLayer with
 * the new shared_ptr at ea655c. The TLS is just a bool, nested calls restore
 * the previous scope, and exception paths do not publish a layer tag. */
static void ld_drawer_mask_ffi(void *self,void *out,void *peer,int blend,int mode,void *old,
                              double l,double r,double t,double b){
    int previous=g_drawer_mask_native_push;
    g_drawer_mask_native_push=__atomic_load_n(&g_drawer_mask_owner_ready,__ATOMIC_ACQUIRE)&&
        ld_drawer_mask_key(&g_drawer_mask_shaders,(uintptr_t)peer,0);
    g_orig_drawer_mask_ffi(self,out,peer,blend,mode,old,l,r,t,b);
    g_drawer_mask_native_push=previous;
}
static void ld_drawer_mask_native_push(void *self,void *shared){
    if((uintptr_t)__builtin_return_address(0)==g_drawer_mask_engine+0xea6560u&&shared){
        uintptr_t layer=0,vt=0;
        memcpy(&layer,shared,sizeof layer);
        if(layer&&!(layer&7u)){
            memcpy(&vt,(const void*)layer,sizeof vt);
            if(vt==g_drawer_mask_engine+0x118dfe8u)
                ld_drawer_mask_key(&g_drawer_mask_layers,layer,g_drawer_mask_native_push?1:-1);
        }
    }
    g_orig_drawer_mask_native_push(self,shared);
}
#define LD_DRAWER_MASK_DTOR(name,table,original) \
    static void name(void *p){ld_drawer_mask_key(&table,(uintptr_t)p,-1);original(p);}
LD_DRAWER_MASK_DTOR(ld_drawer_gradient_d1,g_drawer_mask_shaders,g_orig_drawer_gradient_d1)
LD_DRAWER_MASK_DTOR(ld_drawer_gradient_d0,g_drawer_mask_shaders,g_orig_drawer_gradient_d0)
LD_DRAWER_MASK_DTOR(ld_drawer_layer_d1,g_drawer_mask_layers,g_orig_drawer_layer_d1)
LD_DRAWER_MASK_DTOR(ld_drawer_layer_d0,g_drawer_mask_layers,g_orig_drawer_layer_d0)
#undef LD_DRAWER_MASK_DTOR
/* The drawer icon ancestor witness is independent of native ShaderMask
 * availability. Verify the actual widget/closure factory once even when
 * the current ratio bypasses rendering its mask. */
static int ld_drawer_mask_widget_attest(const ld_lib_info *lib){
    static int attempted;
    if(g_drawer_mask_builder_entry)return 1;
    if(attempted)return 0;
    attempted=1;
    static const struct {uintptr_t va;size_t n;unsigned char sha[32];} signatures[]={
        {0x18231fc,0x88,{0x6b,0x76,0x7d,0x7a,0x01,0x32,0x35,0xc8,0x50,0x71,0x14,0xc3,0x45,0x80,0x50,0x8e,0xdf,0x1b,0x1e,0xb4,0x93,0x43,0x4b,0xd5,0x8f,0x50,0x8e,0x31,0x7e,0xae,0x7e,0x60}},
        {0x1823284,0xc0,{0xd7,0xbc,0xf4,0xa8,0xe0,0x45,0xff,0x53,0x51,0xb6,0xda,0xb8,0xdd,0x65,0x3e,0xa6,0x92,0xfa,0xd8,0xe9,0x19,0x84,0x25,0xa4,0xd6,0xe1,0xf5,0xb8,0x52,0x4b,0x70,0x71}},
        {0x1f02fcc,0xc,{0x8f,0x64,0x7c,0xa5,0x89,0xb9,0x51,0xcf,0x22,0x0f,0x93,0x94,0xd1,0x61,0x12,0xf1,0xc8,0x25,0xb2,0xf4,0x68,0x7b,0x29,0xcb,0x28,0x80,0x8f,0x97,0xde,0xce,0x92,0x8e}},
        {0x1e22c4c,0xc,{0x3a,0x93,0x35,0xce,0xae,0x97,0x7f,0xb9,0x06,0xb1,0xb6,0x09,0xfd,0xd9,0xf3,0x71,0x16,0xea,0xb6,0x30,0xe8,0xec,0x7f,0x1a,0x30,0x63,0xb6,0x41,0x31,0x84,0xb9,0xfc}},
        {0x19cb6bc,0x68,{0xab,0xe7,0x76,0x14,0x2e,0x40,0x9a,0xe4,0xe1,0xcc,0xf0,0x44,0x98,0x58,0xa9,0x03,0x52,0xe6,0xfd,0x0a,0xe4,0xbb,0x76,0x39,0x8c,0xb2,0x38,0x43,0x6a,0x1c,0x20,0x44}},
        {0x1ab4214,0x38,{0xa5,0x60,0x3e,0x0a,0xcf,0x9f,0x71,0x81,0xd5,0xd6,0x10,0x3c,0x3d,0x18,0xf3,0x3b,0x9f,0xea,0xdb,0xbb,0x4e,0x9c,0xe2,0xbf,0x07,0xe9,0x23,0x59,0x62,0xac,0xa7,0xd2}},
        {0x1f7872c,0xc,{0x83,0xb2,0x8b,0xc0,0x90,0xff,0x85,0xc8,0x9a,0x73,0x74,0xc5,0x71,0xca,0xdf,0x1e,0x74,0x65,0xc0,0xc9,0xa7,0xb7,0x32,0x43,0x61,0xd3,0x14,0x10,0x6e,0x42,0xa7,0xc4}},
    };
    for(size_t i=0;i<sizeof signatures/sizeof signatures[0];i++)
        if(!ld_preview_diag_body(lib,signatures[i].va,signatures[i].n,signatures[i].sha,NULL)){
            ld_blog("drawer widget scope disabled: AOT mismatch +%lx",(unsigned long)signatures[i].va);return 0;
        }
    return ld_vaddr_to_runtime(lib,0x1823284,&g_drawer_mask_builder_entry);
}
static int ld_drawer_mask_owner_install(const struct native_api *api,const ld_lib_info *lib){
    static int attempted;
    if(__atomic_load_n(&g_drawer_mask_owner_ready,__ATOMIC_ACQUIRE))return 1;
    if(attempted||!api||!api->hook||!g_home_options.glass_enabled||!g_home_options.glass_icons)return 0;
    if(!ld_drawer_mask_widget_attest(lib))return 0;
    struct ld_hyper_engine_info eng;
    if(!ld_hyper_engine_locate(&eng))return 0;
    attempted=1;
    /* Exact independent engine provenance checks, all before code mutation. */
    static const struct ld_engine_region native[]={
        {"CanvasGradient::Create",0xe7afa4,0x84,"206e3a128cbdc93ff9d51d57c99fd4ef9639923ef3376ec48c2f46894f2f871d",1},
        {"CanvasGradient::shader",0xeada44,0x28,"7a47cc1b93810e7fe6dca95c264eb8194f6f43903d5d329a572c87a9380a3565",1},
        {"CanvasGradient destructor",0xead8c0,0xc4,"63d841f34c50eaa754e0b94eb667723e8d73b119648240eee801c4de7414eefd",1},
        {"CanvasGradient deleting destructor",0xead984,0xc0,"d1604210b7dc4a323ca2d5e3668203d8dfe4912d7c50ce76aee27067025233cf",1},
        {"pushShaderMask FFI",0xea6348,0x4c4,"4680fb14e9cf1f00149770fd88aafa97ca1727ff0ac3bbf10363ec3967bed5ec",1},
        {"SceneBuilder::PushLayer",0xe76d40,0x1a0,"2589f8620d363b35057308940df6c27576fec56a1dc3cf809594530576eb85cb",1},
        {"ShaderMaskLayer destructor",0xb37d18,0x124,"dab134d244987945d5f08fac352b09dd438e8f84a55504695a538a3e7a2d5bc9",1},
        {"ShaderMaskLayer deleting destructor",0xb37e3c,0x11c,"dfbf5dee501d709713c1347b5566ae5e3aded8d1eb6d959896195e998289022d",1},
    };
    if(!ld_engine_regions_match(&eng,native,sizeof native/sizeof native[0],1,"drawer mask owner"))return 0;
    static const struct {uintptr_t va;size_t n;unsigned char sha[32];} dart[]={
        {0x1264930,0x258,{0x2d,0x89,0x44,0xd6,0x18,0x60,0xee,0xf7,0x0b,0x3d,0xa9,0xc3,0x52,0x09,0x5f,0x9f,0xaa,0x39,0xda,0x64,0x7b,0x10,0xb1,0x7c,0x19,0xf1,0xd9,0x31,0x75,0x60,0x17,0xec}},
        {0x1250584,0x1a0,{0x77,0xdd,0x77,0x8c,0xb3,0x9e,0x8d,0x0a,0x5f,0x2f,0xdf,0x11,0x43,0xa7,0x27,0x3a,0x5d,0x1c,0xe2,0x7a,0xbd,0x99,0x6e,0xc6,0x5b,0x8e,0x96,0x82,0x2e,0x4e,0x14,0x37}},
        {0x1a0a0e4,0x310,{0x77,0xed,0x67,0xdd,0xd3,0xb9,0x97,0xe8,0xd2,0x7e,0x5a,0x0e,0x2b,0xf9,0x66,0xca,0x23,0x53,0x1b,0x07,0xb7,0x61,0x69,0xf6,0x6e,0x7c,0x0d,0x63,0x8f,0xd2,0xd3,0x8b}},
        {0x18d2150,0x11c,{0x25,0x36,0x01,0x28,0xfc,0xcf,0x1f,0x29,0x96,0xc1,0x98,0x41,0xc3,0x0a,0xc3,0x28,0x5f,0x64,0x53,0x08,0xbb,0x05,0xae,0x87,0x4e,0x5a,0xb6,0x46,0xec,0x86,0x1b,0x46}},
        {0x18d226c,0x144,{0x17,0x71,0x71,0x41,0xfa,0x37,0xd6,0x42,0x75,0x93,0x2d,0x82,0x1b,0xcf,0x5f,0x85,0xf9,0x84,0xb2,0x12,0xe0,0xaa,0xf3,0x9b,0xfa,0x3b,0x98,0xbd,0x26,0x60,0x69,0xd5}},
        {0x1cf7078,0xc,{0xb0,0x90,0x52,0xd5,0x7e,0x4b,0x34,0x8b,0x40,0x0d,0x93,0xc2,0x9f,0xdb,0x67,0x86,0xf8,0x65,0x7c,0x90,0xb9,0x3b,0xb0,0xd7,0x34,0x96,0x7f,0xaf,0x44,0x4a,0x88,0xb6}},
        {0xb3691c,0x17c,{0xd1,0x70,0xbd,0x1e,0xcc,0x43,0xe1,0x9a,0x6a,0x4a,0xba,0xd0,0xeb,0x9a,0x06,0x4c,0x5f,0x6c,0x87,0xf9,0x2f,0xaf,0x7e,0x06,0xe8,0xa8,0x27,0x5d,0x50,0x3c,0x29,0xfc}},
        {0x1cf6edc,0x19c,{0xd6,0x68,0x0e,0x06,0x9e,0xcc,0x8e,0x62,0x6d,0x03,0xdc,0x51,0xc0,0x2c,0x12,0xef,0x01,0xd4,0xec,0xd4,0x06,0xc5,0x6e,0xa0,0x11,0x5d,0x86,0xc2,0xa8,0xa5,0xed,0x2f}},
    };
    for(size_t i=0;i<sizeof dart/sizeof dart[0];i++)
        if(!ld_preview_diag_body(lib,dart[i].va,dart[i].n,dart[i].sha,NULL)){
            ld_blog("drawer mask owner disabled: AOT mismatch +%lx",(unsigned long)dart[i].va);return 0;
        }
    uintptr_t entry=0;
    if(!ld_vaddr_to_runtime(lib,0x1264b78,&g_drawer_mask_paint_return)||
       !ld_vaddr_to_runtime(lib,0x1250584,&entry)||
       !ld_hook_site_safe(entry,"drawer-mask-push-layer")||!ld_pin_code_pages_soft(entry,16))return 0;
    g_drawer_mask_engine=eng.elf_base;
    /* Lifetime hooks first. A partial install has no authority to tag. */
#define LD_DRAWER_MASK_HOOK(off,fn,orig) \
    (api->hook((void*)(eng.elf_base+(off)),(void*)(fn),(void**)&(orig))==0&&(orig))
    if(!LD_DRAWER_MASK_HOOK(0xead8c0u,ld_drawer_gradient_d1,g_orig_drawer_gradient_d1)||
       !LD_DRAWER_MASK_HOOK(0xead984u,ld_drawer_gradient_d0,g_orig_drawer_gradient_d0)||
       !LD_DRAWER_MASK_HOOK(0xb37d18u,ld_drawer_layer_d1,g_orig_drawer_layer_d1)||
       !LD_DRAWER_MASK_HOOK(0xb37e3cu,ld_drawer_layer_d0,g_orig_drawer_layer_d0)||
       !LD_DRAWER_MASK_HOOK(0xe76d40u,ld_drawer_mask_native_push,g_orig_drawer_mask_native_push)||
       !LD_DRAWER_MASK_HOOK(0xea6348u,ld_drawer_mask_ffi,g_orig_drawer_mask_ffi)||
       api->hook((void*)entry,(void*)repl_drawer_mask_push_layer,&g_orig_drawer_mask_push_layer)!=0||
       !g_orig_drawer_mask_push_layer){
        ld_blog("drawer mask owner disabled: hook failed");return 0;
    }
#undef LD_DRAWER_MASK_HOOK
    __atomic_store_n(&g_drawer_mask_owner_ready,1,__ATOMIC_RELEASE);
    ld_blog("drawer mask owner ready: exact TopFadeMask native peer");
    return 1;
}
#endif
#endif
