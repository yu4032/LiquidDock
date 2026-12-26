#ifndef LD_PREVIEW_ASSOCIATION_READ_H
#define LD_PREVIEW_ASSOCIATION_READ_H
#include "preview_source.h"

struct ld_preview_association {uintptr_t layer,recipe,rect,filter;};

/* Checked synchronous heap read; a grouped read is only a lower overhead
 * way of obtaining the original fields. No raw Dart pointer is retained,
 * and an unreadable gap falls back to the original individual fields. */
static inline int ld_pva_frame(const struct ld_preview_heap *h,uintptr_t fp,
        uintptr_t *caller,uintptr_t *pc,uintptr_t *recipe,uintptr_t *rect){
    if(fp<0x18u||fp>UINTPTR_MAX-16u)return 0;
    uintptr_t words[5];
    if(h->read(fp-0x18u,words,sizeof words)){
        *rect=words[0];*recipe=words[1];*caller=words[3];*pc=words[4];return 1;
    }
    return h->read(fp,caller,8)&&h->read(fp+8u,pc,8)&&
        h->read(fp-0x10u,recipe,8)&&h->read(fp-0x18u,rect,8);
}
static inline int ld_pva_layer(const struct ld_preview_heap *h,uintptr_t layer,
        uintptr_t recipe,uintptr_t rect){
    if(!(layer&1u)||layer==h->null_obj||layer>UINTPTR_MAX-0x60u)return 0;
    uint32_t values[24]; /* CID header, +0x4f recipe, +0x5b actual rect */
    if(h->read(layer-1u,values,sizeof values)){
        return ((values[0]>>12)&0xfffffu)==0x170du&&
            ld_preview_source_decode(h,values[20])==recipe&&
            ld_preview_source_decode(h,values[23])==(rect==h->null_obj?0:rect);
    }
    return ld_preview_source_cid(h,layer)==0x170du&&
        ld_preview_source_ref(h,layer,0x4fu)==recipe&&
        ld_preview_source_ref(h,layer,0x5bu)==(rect==h->null_obj?0:rect);
}
static inline uintptr_t ld_pva_native_carrier(const struct ld_preview_heap *h,uintptr_t native,uintptr_t recipe){
    if(!(native&1u)||native==h->null_obj||native>UINTPTR_MAX-16u)return 0;
    uint32_t values[4]; /* CID header, +7 native carrier, +0xb recipe */
    if(h->read(native-1u,values,sizeof values)){
        if(((values[0]>>12)&0xfffffu)!=0x2de2u||ld_preview_source_decode(h,values[3])!=recipe)return 0;
        return ld_preview_source_decode(h,values[2]);
    }
    if(ld_preview_source_cid(h,native)!=0x2de2u||ld_preview_source_ref(h,native,0xbu)!=recipe)return 0;
    return ld_preview_source_ref(h,native,7u);
}
/* The two guarded Dart call sites attest the exact immutable ABI layout.
 * Dependent native pointer hops still use the original checked reads. */
static inline int ld_preview_association_read(const struct ld_preview_heap *h,uintptr_t fp,uintptr_t return_pc,
        uintptr_t native,uintptr_t expected_shared,struct ld_preview_association *out){
    if(!h||!h->read||!out||!expected_shared)return 0;
    uintptr_t caller=0,pc=0,layer=0,recipe=0,rect=0;
    if(!ld_pva_frame(h,fp,&caller,&pc,&recipe,&rect)||pc!=return_pc||caller<8u||
        !h->read(caller-8u,&layer,8)||ld_preview_source_cid(h,recipe)!=0x27bfu||
        !ld_pva_layer(h,layer,recipe,rect))return 0;
    uintptr_t carrier=ld_pva_native_carrier(h,native,recipe),field=0,holder=0,filter=0,vt=0,shared=0;
    if(!carrier||carrier>UINTPTR_MAX-15u||
       !h->read(carrier+7u,&field,8)||field<4096u||(field&7u)||
       !h->read(field,&holder,8)||holder<4096u||(holder&7u)||holder>UINTPTR_MAX-0x38u||
       !h->read(holder+0x30u,&filter,8)||filter<4096u||(filter&7u)||
       !h->read(filter,&vt,8)||!vt||vt>UINTPTR_MAX-0x18u||!h->read(vt+0x10u,&shared,8)||shared!=expected_shared)return 0;
    *out=(struct ld_preview_association){layer,recipe,rect,filter};
    return 1;
}
#endif
