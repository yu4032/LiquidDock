#include "preview_source.h"
#include <assert.h>
static unsigned char mem[16384];
#define BASE UINT64_C(0x100000000)
#define OBJ(o) (BASE+(o)+1u)
static int rd(uintptr_t p,void* out,size_t n) {
    if(p<BASE||p-BASE>sizeof mem||n>sizeof mem-(p-BASE))return 0;
    memcpy(out,mem+p-BASE,n);return 1;
}
static void w32(uintptr_t p,uint32_t x){memcpy(mem+p-BASE,&x,4);}
static void w64(uintptr_t p,int64_t x){memcpy(mem+p-BASE,&x,8);}
static void wd(uintptr_t p,double x){memcpy(mem+p-BASE,&x,8);}
static void ref(uintptr_t p,uintptr_t q){w32(p,(uint32_t)q);}
static void cid(uintptr_t p,unsigned c){w32(p-1u,c<<12);}
int main(void){
    const struct ld_preview_heap h={BASE,OBJ(32),rd,7,0xf,0x1f,0x27};
    uintptr_t ctrl=OBJ(256),model=OBJ(768),strat=OBJ(1024),rx=OBJ(1536),list=OBJ(1792),geo=OBJ(2048),copy=OBJ(2304);
    ref(ctrl+0x83,model);w64(model+7,12);w64(model+0x1f,4);w64(model+0x27,2);
    ref(ctrl+0x1a3,strat);ref(ctrl+0x163,rx);ref(rx+0xf,list);
    wd(strat+0xf,393.078);wd(strat+0x17,169.689);wd(strat+0x37,26.8);wd(strat+0x2f,27.325);
    ref(strat+0x4b,geo);
    cid(list,0x59);cid(geo,0x59);cid(copy,0x59);
    w32(list+0xb,12);w32(geo+0xb,12);w32(copy+0xb,12);
    for(unsigned i=0;i<6;i++){
        uintptr_t e=OBJ(2600+i*128),m=OBJ(3600+i*128),r=OBJ(4600+i*128);
        ref(list+0xf+i*4,e);ref(copy+0xf+i*4,e);ref(geo+0xf+i*4,r);
        cid(e,0xa9e);cid(r,0xa99);cid(m,0x8d9);
        w64(e+0xf,0);ref(e+0x1f,m);
        w64(m+7,200+i);w64(m+0xf,0);w64(m+0x1f,1);w64(m+0x27,1);
        wd(r+7,50);wd(r+0xf,50);wd(r+0x17,36.8+(i%3)*80);wd(r+0x1f,37.325+(i/3)*80);
    }
    /* last slot tiny, a widget, vendor pair, and placeholder respectively */
    wd(OBJ(4600+5*128)+7,20);wd(OBJ(4600+5*128)+0xf,20);
    w64(OBJ(2600+1*128)+0xf,4);w64(OBJ(3600+1*128)+0xf,4);
    cid(OBJ(3600+2*128),0x8da);cid(OBJ(2600+4*128),0x3c);
    struct ld_preview_view v;struct ld_preview_lattice l;
    assert(ld_preview_source_page(&h,ctrl,copy,&v));
    assert(v.id==12&&v.count==6&&v.seen==63&&v.normal==0x29);
    assert(ld_preview_encode(&v,1,393.078f,169.689f,&l)&&l.mask==3);
    v.normal=1u<<5; /* a normal mini cannot compete with real full-size widgets */
    assert(!ld_preview_encode(&v,1,393.078f,169.689f,&l));
    v.direction=1;
    assert(!ld_preview_lattice_publish(&v));
    assert(!ld_preview_lattice_has_snapshot(v.id)); /* owner can retry unfit snapshot */
    /* Actual snapshot and current list must agree; a stale copied page fails. */
    ref(copy+0xf,OBJ(2600+1*128));
    assert(!ld_preview_source_page(&h,ctrl,copy,&v));
    /* Current short last page: no occupied cells from previous pages retained. */
    w32(list+0xb,2);
    assert(ld_preview_source_page(&h,ctrl,0,&v)&&v.count==1&&v.normal==1);
    assert(ld_preview_encode(&v,1,393.078f,169.689f,&l)&&l.mask==1);
    v.direction=1;
    assert(ld_preview_lattice_publish(&v));
    assert(ld_preview_lattice_has_snapshot(v.id));
    assert(!ld_preview_encode(&v,1,170,169.689f,&l));
    return 0;
}
