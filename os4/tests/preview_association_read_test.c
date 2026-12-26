#include "preview_association_read.h"
#include <assert.h>
#include <stdio.h>
#define BASE UINT64_C(0x100000000)
#define OBJ(a) (BASE+(a)+1u)
static unsigned char mem[1024];
static unsigned reads;
static uintptr_t fail_addr;
static int narrow;
static int read_fixture(uintptr_t p,void *out,size_t n){
    ++reads;
    if(p<BASE||p-BASE>sizeof mem||n>sizeof mem-(p-BASE))return 0;
    if(narrow&&n>8)return 0;
    if(fail_addr>=p&&fail_addr-p<n)return 0;
    memcpy(out,mem+p-BASE,n);return 1;
}
static void put64(uintptr_t a,uintptr_t v){memcpy(mem+a-BASE,&v,8);}
static void put32(uintptr_t a,uint32_t v){memcpy(mem+a-BASE,&v,4);}
static struct ld_preview_heap h={.base=BASE,.null_obj=OBJ(8),.read=read_fixture};
static const uintptr_t fp=BASE+120,caller=BASE+208,pc=BASE+992,layer=OBJ(256),recipe=OBJ(384),rect=OBJ(432);
static const uintptr_t native=OBJ(480),carrier=OBJ(512),field=BASE+560,holder=BASE+608,filter=BASE+688,vt=BASE+744,shared=BASE+900;
static void setup(void){
    memset(mem,0,sizeof mem);narrow=0;fail_addr=0;
    put64(fp,caller);put64(fp+8,pc);put64(fp-0x10,recipe);put64(fp-0x18,rect);
    put64(caller-8,layer);put32(layer-1,0x170du<<12);put32(recipe-1,0x27bfu<<12);
    put32(layer+0x4f,(uint32_t)recipe);put32(layer+0x5b,(uint32_t)rect);
    put32(native-1,0x2de2u<<12);put32(native+0xb,(uint32_t)recipe);put32(native+7,(uint32_t)carrier);
    put64(carrier+7,field);put64(field,holder);put64(holder+0x30,filter);put64(filter,vt);put64(vt+0x10,shared);
}
/* Reference checks are the pre-optimization field-by-field association,
 * with the same synthetic reader/heap. Compare every unreadable byte. */
static int reference_read(struct ld_preview_association *out){
    uintptr_t c=0,p=0,l=0,r=0,t=0;
    if(!h.read(fp,&c,8)||!h.read(fp+8,&p,8)||p!=pc||
       !h.read(c-8,&l,8)||ld_preview_source_cid(&h,l)!=0x170du||
       !h.read(fp-0x10,&r,8)||ld_preview_source_cid(&h,r)!=0x27bfu||
       ld_preview_source_ref(&h,l,0x4f)!=r||
       !h.read(fp-0x18,&t,8)||ld_preview_source_ref(&h,l,0x5b)!=(t==h.null_obj?0:t))return 0;
    uintptr_t ca=0,fi=0,ho=0,f=0,v=0,sh=0;
    if(ld_preview_source_cid(&h,native)!=0x2de2u||ld_preview_source_ref(&h,native,0xb)!=r||
       !(ca=ld_preview_source_ref(&h,native,7))||
       !h.read(ca+7,&fi,8)||fi<4096||(fi&7)||!h.read(fi,&ho,8)||ho<4096||(ho&7)||
       !h.read(ho+0x30,&f,8)||f<4096||(f&7)||!h.read(f,&v,8)||!v||!h.read(v+0x10,&sh,8)||sh!=shared)return 0;
    *out=(struct ld_preview_association){l,r,t,f};return 1;
}
int main(void){
    struct ld_preview_association a;
    setup();reads=0;assert(ld_preview_association_read(&h,fp,pc,native,shared,&a));
    assert(a.layer==layer&&a.recipe==recipe&&a.rect==rect&&a.filter==filter&&reads==10);
    setup();narrow=1;assert(ld_preview_association_read(&h,fp,pc,native,shared,&a));
    setup();fail_addr=fp-8;assert(ld_preview_association_read(&h,fp,pc,native,shared,&a));
    setup();fail_addr=layer+0x22;assert(ld_preview_association_read(&h,fp,pc,native,shared,&a));
    setup();fail_addr=layer+0x4f;assert(!ld_preview_association_read(&h,fp,pc,native,shared,&a));
    setup();put32(native+0xb,(uint32_t)rect);assert(!ld_preview_association_read(&h,fp,pc,native,shared,&a));
    setup();put64(vt+0x10,shared+8);assert(!ld_preview_association_read(&h,fp,pc,native,shared,&a));
    setup();put64(fp-0x18,h.null_obj);put32(layer+0x5b,(uint32_t)h.null_obj);
    assert(ld_preview_association_read(&h,fp,pc,native,shared,&a)&&a.rect==h.null_obj);
    setup();put64(caller-8,layer+1);assert(!ld_preview_association_read(&h,fp,pc,native,shared,&a));
    for(unsigned i=0;i<sizeof mem;i++){
        struct ld_preview_association ref,n;
        setup();fail_addr=BASE+i;int old=reference_read(&ref);
        int optimized=ld_preview_association_read(&h,fp,pc,native,shared,&n);
        assert(old==optimized);if(old)assert(!memcmp(&ref,&n,sizeof ref));
    }
    puts("PASS exact scene association grouped reads with per-field fallbacks, 1024 differential failures");
}
