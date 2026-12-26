#ifndef LD_DRAWER_MASK_OPS_H
#define LD_DRAWER_MASK_OPS_H
/* Exact 1383: carry a proven ShaderMaskLayer's own opacity mask SaveLayer
 * through DisplayListBuilder storage relocation into immutable DL replay.
 * No visual heuristics, no foreign op tagging, no engine field mutation. */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <pthread.h>

#define LD_DRAWER_MASK_SLOTS 256u
#define LD_DRAWER_MASK_MAX_BYTES (64u*1024u*1024u)
#define LD_DRAWER_MASK_OP_SIZE 40u
#define LD_DRAWER_MASK_OPCODE 81u

struct ld_drawer_mask_storage {
    uintptr_t base, offsets;
    size_t used,count;
};
struct ld_drawer_mask_pending {
    uintptr_t builder;
    size_t offset;
};
struct ld_drawer_mask_sealed {
    uintptr_t list,op;
    uint32_t id;
};
static struct ld_drawer_mask_pending g_drawer_mask_pending[LD_DRAWER_MASK_SLOTS];
static struct ld_drawer_mask_sealed g_drawer_mask_sealed[LD_DRAWER_MASK_SLOTS];
static pthread_mutex_t g_drawer_mask_lock=PTHREAD_MUTEX_INITIALIZER;
/* Sealed records form a dense membership set. Pending slots retain their
 * first-free ordering: when the sealed table fills mid-Build, this order
 * selects which SaveLayers remain eligible for parent sampling. */
static unsigned g_drawer_mask_pending_count,g_drawer_mask_sealed_count;
static unsigned g_drawer_mask_pending_end; /* mutex-protected, excludes empty tail */
static inline void ld_drawer_mask_trim_pending(void){
    while(g_drawer_mask_pending_end&&!g_drawer_mask_pending[g_drawer_mask_pending_end-1u].builder)
        --g_drawer_mask_pending_end;
}

static inline uintptr_t ld_drawer_mask_word(const void *p,size_t off){
    uintptr_t v=0;memcpy(&v,(const unsigned char*)p+off,sizeof v);return v;
}
static inline uint32_t ld_drawer_mask_u32(const void *p,size_t off){
    uint32_t v=0;memcpy(&v,(const unsigned char*)p+off,sizeof v);return v;
}
/* Both Builder and sealed DL have storage +0x10/+0x18 and offsets
 * +0x28/+0x30. The offsets are native uint64_t byte offsets, not pointers. */
static inline int ld_drawer_mask_storage_read(const void *owner,struct ld_drawer_mask_storage *s){
    memset(s,0,sizeof *s);
    if(!owner)return 0;
    s->base=ld_drawer_mask_word(owner,0x10);s->used=ld_drawer_mask_word(owner,0x18);
    s->offsets=ld_drawer_mask_word(owner,0x28);
    uintptr_t end=ld_drawer_mask_word(owner,0x30);
    if(s->used>LD_DRAWER_MASK_MAX_BYTES||(!s->base&&s->used)||
       s->used>UINTPTR_MAX-s->base||end<s->offsets||
       ((end-s->offsets)&(sizeof(uintptr_t)-1u))||
       (!s->offsets&&end)||
       end-s->offsets>LD_DRAWER_MASK_MAX_BYTES)return 0;
    s->count=(end-s->offsets)/sizeof(uintptr_t);
    return 1;
}
static inline size_t ld_drawer_mask_offset_at(const struct ld_drawer_mask_storage *s,size_t i){
    return ld_drawer_mask_word((const void*)s->offsets,i*sizeof(uintptr_t));
}
/* Validate the one exact plain SaveLayer operation at this offset. Build
 * can append Restore operations, so verify size via its next offset rather
 * than assuming this is still the final record. */
static inline int ld_drawer_mask_op_at(const struct ld_drawer_mask_storage *s,size_t i,size_t offset){
    if(!s->base||!s->offsets||i>=s->count||offset>s->used||
       s->used-offset<LD_DRAWER_MASK_OP_SIZE||
       ld_drawer_mask_offset_at(s,i)!=offset)return 0;
    size_t next=i+1<s->count?ld_drawer_mask_offset_at(s,i+1):s->used;
    if(next>s->used||next-offset!=LD_DRAWER_MASK_OP_SIZE||
       (i&&ld_drawer_mask_offset_at(s,i-1)>=offset))return 0;
    return ld_drawer_mask_u32((const void*)(s->base+offset),0)==LD_DRAWER_MASK_OPCODE;
}
static inline int ld_drawer_mask_record_append(void *builder,const struct ld_drawer_mask_storage *before){
    struct ld_drawer_mask_storage after;
    if(!before||!ld_drawer_mask_storage_read(builder,&after)||
       after.count!=before->count+1u||after.used!=before->used+LD_DRAWER_MASK_OP_SIZE||
       !ld_drawer_mask_op_at(&after,after.count-1,before->used))return 0;
    pthread_mutex_lock(&g_drawer_mask_lock);
    int ok=0;
    unsigned end=g_drawer_mask_pending_end,slot=end;
    for(unsigned i=0;i<end;i++){
        const struct ld_drawer_mask_pending *p=&g_drawer_mask_pending[i];
        if(p->builder==(uintptr_t)builder&&p->offset==before->used){ok=1;break;}
        if(!p->builder&&slot==end)slot=i;
    }
    if(!ok&&slot<LD_DRAWER_MASK_SLOTS){
        g_drawer_mask_pending[slot]=(struct ld_drawer_mask_pending){(uintptr_t)builder,before->used};
        if(slot==end)++g_drawer_mask_pending_end;
        __atomic_add_fetch(&g_drawer_mask_pending_count,1,__ATOMIC_RELEASE);
        ok=1;
    }
    pthread_mutex_unlock(&g_drawer_mask_lock);return ok;
}
static inline int ld_drawer_mask_sealed_offset(const struct ld_drawer_mask_storage *s,size_t offset){
    size_t lo=0,hi=s->count;
    while(lo<hi){
        size_t mid=lo+(hi-lo)/2;
        if(ld_drawer_mask_offset_at(s,mid)<offset)lo=mid+1;else hi=mid;
    }
    return ld_drawer_mask_op_at(s,lo,offset);
}
static inline unsigned ld_drawer_mask_seal(void *builder,void *display_list){
    if(!builder||!__atomic_load_n(&g_drawer_mask_pending_count,__ATOMIC_ACQUIRE))return 0;
    struct ld_drawer_mask_storage s;
    int valid=ld_drawer_mask_storage_read(display_list,&s);
    uint32_t id=valid?ld_drawer_mask_u32(display_list,0x58):0;
    unsigned transferred=0;
    pthread_mutex_lock(&g_drawer_mask_lock);
    unsigned sealed=__atomic_load_n(&g_drawer_mask_sealed_count,__ATOMIC_RELAXED),removed=0;
    for(unsigned i=0;i<g_drawer_mask_pending_end;i++){
        struct ld_drawer_mask_pending p=g_drawer_mask_pending[i];
        if(p.builder!=(uintptr_t)builder)continue;
        g_drawer_mask_pending[i]=(struct ld_drawer_mask_pending){0};
        ++removed;
        if(!id||sealed==LD_DRAWER_MASK_SLOTS||!ld_drawer_mask_sealed_offset(&s,p.offset))continue;
        g_drawer_mask_sealed[sealed++]=(struct ld_drawer_mask_sealed){(uintptr_t)display_list,s.base+p.offset,id};
        ++transferred;
    }
    if(removed){
        ld_drawer_mask_trim_pending();
        __atomic_sub_fetch(&g_drawer_mask_pending_count,removed,__ATOMIC_RELEASE);
    }
    if(transferred)__atomic_store_n(&g_drawer_mask_sealed_count,sealed,__ATOMIC_RELEASE);
    pthread_mutex_unlock(&g_drawer_mask_lock);return transferred;
}
static inline void ld_drawer_mask_forget_builder(void *builder){
    if(!builder||!__atomic_load_n(&g_drawer_mask_pending_count,__ATOMIC_ACQUIRE))return;
    pthread_mutex_lock(&g_drawer_mask_lock);
    unsigned removed=0;
    for(unsigned i=0;i<g_drawer_mask_pending_end;i++){
        if(g_drawer_mask_pending[i].builder!=(uintptr_t)builder)continue;
        g_drawer_mask_pending[i]=(struct ld_drawer_mask_pending){0};
        ++removed;
    }
    if(removed){
        ld_drawer_mask_trim_pending();
        __atomic_sub_fetch(&g_drawer_mask_pending_count,removed,__ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&g_drawer_mask_lock);
}
static inline void ld_drawer_mask_forget_list(void *list){
    if(!list||!__atomic_load_n(&g_drawer_mask_sealed_count,__ATOMIC_ACQUIRE))return;
    pthread_mutex_lock(&g_drawer_mask_lock);
    unsigned n=__atomic_load_n(&g_drawer_mask_sealed_count,__ATOMIC_RELAXED),keep=0;
    for(unsigned i=0;i<n;i++){
        if(g_drawer_mask_sealed[i].list==(uintptr_t)list)continue;
        if(keep!=i)g_drawer_mask_sealed[keep]=g_drawer_mask_sealed[i];
        ++keep;
    }
    if(keep!=n){
        memset(g_drawer_mask_sealed+keep,0,(n-keep)*sizeof g_drawer_mask_sealed[0]);
        __atomic_store_n(&g_drawer_mask_sealed_count,keep,__ATOMIC_RELEASE);
    }
    pthread_mutex_unlock(&g_drawer_mask_lock);
}
static inline int ld_drawer_mask_has_op(uintptr_t op){
    if(!op||!__atomic_load_n(&g_drawer_mask_sealed_count,__ATOMIC_ACQUIRE))return 0;
    pthread_mutex_lock(&g_drawer_mask_lock);
    int found=0;
    unsigned n=__atomic_load_n(&g_drawer_mask_sealed_count,__ATOMIC_RELAXED);
    for(unsigned i=0;i<n;i++){
        const struct ld_drawer_mask_sealed *q=&g_drawer_mask_sealed[i];
        if(q->op==op&&q->list&&q->id&&
           ld_drawer_mask_u32((const void*)q->list,0x58)==q->id){
            found=1;break;
        }
    }
    pthread_mutex_unlock(&g_drawer_mask_lock);return found;
}
/* SaveLayer is replayed even under display-list culling. The dispatcher
 * receiving this same immutable operation proves it, not traversal order. */
static uintptr_t g_drawer_mask_engine_base;
static int g_drawer_mask_ops_ready;
static __thread void *g_drawer_mask_replay_canvas;
static void (*g_drawer_mask_after_save)(void *canvas);
static void (*g_drawer_mask_after_restore)(void *canvas);
static inline int ld_drawer_mask_replay_active(void *canvas,uintptr_t caller){
    return __atomic_load_n(&g_drawer_mask_ops_ready,__ATOMIC_ACQUIRE)&&canvas&&
           canvas==g_drawer_mask_replay_canvas&&caller==g_drawer_mask_engine_base+0xc50644u;
}
static inline void *ld_drawer_mask_replay_witness(void *receiver,uintptr_t rect,uintptr_t opts,uintptr_t caller){
    if(!__atomic_load_n(&g_drawer_mask_ops_ready,__ATOMIC_ACQUIRE)||!receiver||
       caller!=g_drawer_mask_engine_base+0x7d1ee8u||rect<20||opts!=rect-12||
       ld_drawer_mask_word(receiver,0)!=g_drawer_mask_engine_base+0x1191178u)return NULL;
    return ld_drawer_mask_has_op(rect-20)?(unsigned char*)receiver+0x1d0u:NULL;
}

/* LayerStateStack delegate's actual canvas must be the very builder
 * reached by its virtual SaveLayer call. The secondary DlCanvas address
 * point's -56 slot is -0x208, as consumed by the native thunk. */
static inline void *ld_drawer_mask_builder_from_state(void *state){
    if(!state)return NULL;
    uintptr_t delegate=ld_drawer_mask_word(state,24);
    if(!delegate||ld_drawer_mask_word((const void*)delegate,0)!=
       g_drawer_mask_engine_base+0x118d870u)return NULL;
    uintptr_t canvas=ld_drawer_mask_word((const void*)delegate,8);
    if(!canvas)return NULL;
    uintptr_t vt=ld_drawer_mask_word((const void*)canvas,0);
    if(vt==g_drawer_mask_engine_base+0x11704f8u)return (void*)canvas;
    if(vt==g_drawer_mask_engine_base+0x1170bf8u&&canvas>=0x208u)return (void*)(canvas-0x208u);
    return NULL;
}

/* The first exact tailcall identifies the actual SaveLayerEntry object.
 * A delegate switch may replay that same live entry later in this Paint
 * (even while its children paint). Keep its identity, not a one-shot flag. */
struct ld_drawer_mask_paint_scope {
    void *state,*entry;
    struct ld_drawer_mask_paint_scope *outer;
};
static inline int ld_drawer_mask_entry_still_owned(void *state,void *entry){
    if(!state||!entry||ld_drawer_mask_word(entry,0)!=g_drawer_mask_engine_base+0x118dab0u)return 0;
    uintptr_t begin=ld_drawer_mask_word(state,0),end=ld_drawer_mask_word(state,8);
    if(!begin||end<begin||((end-begin)&7u)||end-begin>1024u*sizeof(uintptr_t))return 0;
    for(uintptr_t p=begin;p<end;p+=sizeof(uintptr_t))
        if(ld_drawer_mask_word((const void*)p,0)==(uintptr_t)entry)return 1;
    return 0;
}
static inline int ld_drawer_mask_paint_entry(struct ld_drawer_mask_paint_scope *scope,
                                             void *state,void *entry,uintptr_t caller){
    if(!scope||!state||!entry)return 0;
    if(scope->state==state&&!scope->entry&&caller==g_drawer_mask_engine_base+0xb38388u&&
       ld_drawer_mask_entry_still_owned(state,entry))scope->entry=entry;
    for(struct ld_drawer_mask_paint_scope *p=scope;p;p=p->outer)
        if(p->state==state&&p->entry==entry)
            return ld_drawer_mask_entry_still_owned(state,entry);
    return 0;
}

#ifndef LD_DRAWER_MASK_OPS_HOST_TEST
#include "native_api.h"
#include "engine_1383_regions.h"
static __thread struct ld_drawer_mask_paint_scope *g_drawer_mask_paint;
static __thread void *g_drawer_mask_apply;
static void (*g_orig_drawer_mask_paint)(void*,void*);
static void (*g_orig_drawer_mask_apply)(void*,void*);
static void (*g_orig_drawer_mask_builder_save)(void*,void*,void*,uintptr_t,uintptr_t,uintptr_t,uintptr_t,uintptr_t);
static void (*g_orig_drawer_mask_build)(void**,void*);
static void (*g_orig_drawer_mask_builder_dtor)(void*);
static void (*g_orig_drawer_mask_dl_dtor)(void*);
static void (*g_orig_drawer_mask_dl_delete)(void*);
static void (*g_orig_drawer_mask_dispatch)(void*,void*,void*,uint32_t,uint32_t,uintptr_t,uintptr_t,uintptr_t,uintptr_t,uintptr_t);
static void (*g_orig_drawer_mask_restore)(void*);

static void ld_drawer_mask_paint_hook(void *layer,void *ctx){
    struct ld_drawer_mask_paint_scope frame={.outer=g_drawer_mask_paint};
    void *old_apply=g_drawer_mask_apply;
    g_drawer_mask_paint=&frame;
    g_drawer_mask_apply=0;
    if(__atomic_load_n(&g_drawer_mask_ops_ready,__ATOMIC_ACQUIRE)&&ctx&&
       ld_drawer_mask_is_layer((uintptr_t)layer))
        frame.state=(void*)ld_drawer_mask_word(ctx,0);
    g_orig_drawer_mask_paint(layer,ctx);
    g_drawer_mask_paint=frame.outer;
    g_drawer_mask_apply=old_apply;
}
static void ld_drawer_mask_apply_hook(void *entry,void *state){
    uintptr_t lr=(uintptr_t)__builtin_extract_return_addr(__builtin_return_address(0));
    void *old=g_drawer_mask_apply;
    g_drawer_mask_apply=0;
    /* LayerStateStack::save_layer tailcalls this entry: LR belongs to
     * ShaderMaskLayer::Paint's first save_layer, NOT its child paint. */
    if(ld_drawer_mask_paint_entry(g_drawer_mask_paint,state,entry,lr))
        g_drawer_mask_apply=ld_drawer_mask_builder_from_state(state);
    g_orig_drawer_mask_apply(entry,state);
    g_drawer_mask_apply=old;
}
static void ld_drawer_mask_builder_save_hook(void *builder,void *r,void *opts,
        uintptr_t a3,uintptr_t a4,uintptr_t a5,uintptr_t a6,uintptr_t a7){
    uintptr_t lr=(uintptr_t)__builtin_extract_return_addr(__builtin_return_address(0));
    struct ld_drawer_mask_storage before;
    unsigned tag=g_drawer_mask_apply==builder&&builder&&
        (lr==g_drawer_mask_engine_base+0x7d689cu||lr==g_drawer_mask_engine_base+0x7e0c8cu);
    if(tag){g_drawer_mask_apply=0;tag=ld_drawer_mask_storage_read(builder,&before);}
    g_orig_drawer_mask_builder_save(builder,r,opts,a3,a4,a5,a6,a7);
    if(tag)ld_drawer_mask_record_append(builder,&before);
}
static void ld_drawer_mask_build_hook(void **out,void *builder){
    g_orig_drawer_mask_build(out,builder);
    if(__atomic_load_n(&g_drawer_mask_pending_count,__ATOMIC_ACQUIRE))
        ld_drawer_mask_seal(builder,out?*out:NULL);
}
static void ld_drawer_mask_builder_dtor_hook(void *builder){
    ld_drawer_mask_forget_builder(builder);g_orig_drawer_mask_builder_dtor(builder);
}
static void ld_drawer_mask_dl_dtor_hook(void *list){
    ld_drawer_mask_forget_list(list);g_orig_drawer_mask_dl_dtor(list);
}
static void ld_drawer_mask_dl_delete_hook(void *list){
    ld_drawer_mask_forget_list(list);g_orig_drawer_mask_dl_delete(list);
}
static void ld_drawer_mask_dispatch_hook(void *receiver,void *rect,void *opts,
        uint32_t a3,uint32_t a4,uintptr_t a5,uintptr_t a6,uintptr_t a7,uintptr_t a8,uintptr_t a9){
    uintptr_t lr=(uintptr_t)__builtin_extract_return_addr(__builtin_return_address(0));
    void *old=g_drawer_mask_replay_canvas;
    void *tag=ld_drawer_mask_replay_witness(receiver,(uintptr_t)rect,(uintptr_t)opts,lr);
    g_drawer_mask_replay_canvas=tag;
    g_orig_drawer_mask_dispatch(receiver,rect,opts,a3,a4,a5,a6,a7,a8,a9);
    g_drawer_mask_replay_canvas=old;
    void (*after)(void*)=__atomic_load_n(&g_drawer_mask_after_save,__ATOMIC_ACQUIRE);
    if(tag&&after)after(tag);
}
static void ld_drawer_mask_restore_hook(void *receiver){
    void *canvas=NULL;
    if(__atomic_load_n(&g_drawer_mask_ops_ready,__ATOMIC_ACQUIRE)&&receiver&&
       ld_drawer_mask_word(receiver,0)==g_drawer_mask_engine_base+0x1191178u)
        canvas=(unsigned char*)receiver+0x1d0u;
    g_orig_drawer_mask_restore(receiver);
    void (*after)(void*)=__atomic_load_n(&g_drawer_mask_after_restore,__ATOMIC_ACQUIRE);
    if(canvas&&after)after(canvas);
}
static const struct ld_engine_region ld_drawer_mask_regions[]={
    {"ShaderMaskLayer::Paint",0xb38344u,0x32cu,"25876bbe1841866135df7956df43e7f1cdd9afaa4653e778c131973bdc5381b3",1},
    {"LayerStateStack::save_layer",0xb2db54u,0x154u,"2a72e8c71cabdb19c1c97e38ef90a087563b7a77c85ba67e4f35bb3d4b0572d4",1},
    {"SaveLayerEntry::apply",0xb2de4cu,0x118u,"df72978079b3f642fd29a67296db9d698fad0526d04f292069676033db686853",1},
    {"DlCanvasDelegate::saveLayer",0xb30138u,0x2f4u,"7c67e9a53f2de5de4bba491f81f63cb47d5fc5a9809fe08566335a813d3f76a7",1},
    {"DisplayListBuilder::SaveLayer",0x7d6808u,0xacu,"2bb3baee0c729a4862ab962836b7450e21f1579471ae7b17a543a5f6943927f5",1},
    {"DisplayListBuilder virtual SaveLayer",0x7e0be8u,0xc0u,"0d2165205bd32959546db473f8f55ccdc791fcf816714145700ab8009256d35d",1},
    {"DisplayListBuilder::saveLayer",0x7db8b4u,0xa58u,"848c534aba9b21aa28c44ad8b92dfe49f66077ccf97ed42f1b8bd4011be152fa",1},
    {"DisplayListBuilder::Build",0x7d47f4u,0x980u,"905612ac045e1e9e33220dc66d174de3f72748bd65c93d9b9699f62ac4a4ea3c",1},
    {"DisplayListBuilder dtor",0x7ebb50u,0x260u,"14f0bdb3611a1c1f91fecca1c308f279150810bbdfba870e805e419b652f6458",1},
    {"DisplayList dtor",0x7d18c8u,0x84u,"a990046ea880a67fbcfb60d3fb586d9f26682a409ee9b08d5cdd55d47e562030",1},
    {"DisplayList deleting dtor",0x7d194cu,0x80u,"441c070cef271aec2f46bc5ba6b35d93d8329e7fd32bab62dcdc7a93706222ff",1},
    {"DisplayList dispatch op",0x7d1d6cu,0xa0cu,"3ab86bab009744a61053cdaabcfc17db08e582c1584e3705378341a812edb19b",1},
    {"DlDispatcherBase::saveLayer",0xc502a4u,0x3d4u,"49229613cae8904f0fdef6b3341146d6e91da9b2701035a9392393bba58908a4",1},
    {"DlDispatcherBase::restore",0xc50678u,0x18u,"0d8c5463c450fd3c0b049401d694421d73acb65edb92b84d27f988b5108647e1",1},
    {"Canvas::Restore",0xc2ae84u,0x265cu,"4d26f849a73b5da18c334a80450536bd65d31e0de3caa269a1e8fc4d34d3183c",1},
    {"CanvasDlDispatcher GetCanvas",0xc5e60cu,0x8u,"6603a499aec86d029451316ebc0f2645eaf6914afd504b18095722a9d4b4d477",1},
};
static int ld_drawer_mask_ops_install(const struct native_api *api,const struct ld_hyper_engine_info *eng){
    static int attempted;
    if(__atomic_load_n(&g_drawer_mask_ops_ready,__ATOMIC_ACQUIRE))return 1;
    if(attempted||!api||!api->hook||!eng)return 0;
    attempted=1;
    if(!ld_engine_regions_match(eng,ld_drawer_mask_regions,
        sizeof ld_drawer_mask_regions/sizeof ld_drawer_mask_regions[0],1,"drawer mask provenance"))return 0;
    g_drawer_mask_engine_base=eng->elf_base;
    /* Verify the relocated receiver slot before using the proven inlined
     * GetCanvas offset. The vtable belongs to this exact attested binary. */
    if(ld_drawer_mask_word((const void*)(eng->elf_base+0x1191178u),928u)!=eng->elf_base+0xc5e60cu||
       ld_drawer_mask_word((const void*)(eng->elf_base+0x118d870u),72u)!=eng->elf_base+0xb30138u||
       ld_drawer_mask_word((const void*)(eng->elf_base+0x118dab0u),16u)!=eng->elf_base+0xb2de4cu||
       ld_drawer_mask_word((const void*)(eng->elf_base+0x11704f8u),40u)!=eng->elf_base+0x7d6808u||
       ld_drawer_mask_word((const void*)(eng->elf_base+0x1170bf8u),40u)!=eng->elf_base+0x7e0be8u||
       (intptr_t)ld_drawer_mask_word((const void*)(eng->elf_base+0x1170bf8u-56u),0)!=-0x208){
        ld_blog("drawer mask provenance skipped: GetCanvas vtable slot mismatch");return 0;
    }
    const struct {uintptr_t va;void *replacement;void **orig;} hooks[]={
        {0x7ebb50u,(void*)ld_drawer_mask_builder_dtor_hook,(void**)&g_orig_drawer_mask_builder_dtor},
        {0x7d18c8u,(void*)ld_drawer_mask_dl_dtor_hook,(void**)&g_orig_drawer_mask_dl_dtor},
        {0x7d194cu,(void*)ld_drawer_mask_dl_delete_hook,(void**)&g_orig_drawer_mask_dl_delete},
        {0x7d47f4u,(void*)ld_drawer_mask_build_hook,(void**)&g_orig_drawer_mask_build},
        {0x7db8b4u,(void*)ld_drawer_mask_builder_save_hook,(void**)&g_orig_drawer_mask_builder_save},
        {0xb2de4cu,(void*)ld_drawer_mask_apply_hook,(void**)&g_orig_drawer_mask_apply},
        {0xb38344u,(void*)ld_drawer_mask_paint_hook,(void**)&g_orig_drawer_mask_paint},
        {0xc502a4u,(void*)ld_drawer_mask_dispatch_hook,(void**)&g_orig_drawer_mask_dispatch},
        {0xc50678u,(void*)ld_drawer_mask_restore_hook,(void**)&g_orig_drawer_mask_restore},
    };
    for(unsigned i=0;i<sizeof hooks/sizeof hooks[0];i++){
        if(api->hook((void*)(eng->elf_base+hooks[i].va),hooks[i].replacement,hooks[i].orig)!=0||!*hooks[i].orig){
            ld_blog("drawer mask provenance hook failed +%lx",(unsigned long)hooks[i].va);return 0;
        }
        if(hooks[i].va==0x7db8b4u&&!ld_engine_1383_record_drawer_builder_hook(eng)){
            ld_blog("drawer mask builder post-hook attestation failed");return 0;
        }
    }
    __atomic_store_n(&g_drawer_mask_ops_ready,1,__ATOMIC_RELEASE);
    ld_blog("drawer mask immutable operation provenance enabled");return 1;
}
#endif /* native */
#endif
