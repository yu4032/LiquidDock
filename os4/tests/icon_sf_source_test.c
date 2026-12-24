/* Exercise the real read-only 1383 callbacks against a bounded fake Dart
 * stack/heap. Frame addresses and object fields mirror the attested bodies,
 * not C ABI assumptions. No vendor binaries or APK embedded. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdatomic.h>
#define LD_RF_SOURCE_TEST
struct ld_dart_context { uint64_t x[31]; };
static atomic_uint_fast64_t g_ld_screen_state;
static _Alignas(16) unsigned char arena[0x40000];
#define A(o) ((uintptr_t)(arena+(o)))
static int ld_read_heap(uintptr_t p,void*out,size_t n) {
    if(p<A(0)||p>A(sizeof arena)||n>A(sizeof arena)-p) return 0;
    memcpy(out,(void*)p,n);return 1;
}
static uint32_t ld_heap_u32(uintptr_t p,size_t off) {
    uint32_t v=0;ld_read_heap(p+off,&v,4);return v;
}
static uintptr_t ld_heap_pointer(const struct ld_dart_context*c,uintptr_t p,size_t off) {
    uint32_t v=ld_heap_u32(p,off);return (v&1u)&&v!=(uint32_t)c->x[22] ? v+(c->x[28]<<32) : 0;
}
#include "icon_sf_return_source.h"
static void w64(uintptr_t a,int64_t v){memcpy((void*)a,&v,8);}
static void w32(uintptr_t a,uint32_t v){memcpy((void*)a,&v,4);}
static void wf(uintptr_t a,double v){memcpy((void*)a,&v,8);}
int main(void) {
    struct ld_dart_context c={0};
    const uintptr_t f=A(0x30100),p=A(0x30500),o=A(0x30900);
    const uintptr_t driver=A(0x31001),item=A(0x31201),delegate=A(0x31501),cfg=A(0x31801),
       self=A(0x32001),raw=A(0x32201);
    c.x[22]=A(0x2c001);c.x[27]=A(0);c.x[28]=A(0)>>32;
    g_rf_dart_base=UINT64_C(0x80000000);
    uint64_t screen=(UINT64_C(1880)<<32)|(UINT64_C(3008)<<16)|0x202u;
    atomic_store(&g_ld_screen_state,screen);
    w64(A(0x2b608),0x12345);w32(driver+0x97,0x12345);w32(driver+0xc7,c.x[22]); /* stale/unset until after strategy selection */
    w64(item+7,983);w64(item+0xf,0);w64(item+0x1f,1);w64(item+0x27,1);
    w64(item+0x47,(uint64_t)-100);
    w64(f-8,driver);w32(delegate+0x3b,82);w64(self+0xf,71);w64(cfg+0x8f,2);
    double v[4][2]={{1504,2500},{940,1200},{2984,183},{1860,183}};
    for(int i=0;i<4;i++){uintptr_t spr=A(0x32401+i*0x100);w32(cfg+0xf+i*4,spr);
        wf(spr+7,v[i][0]);wf(spr+0xf,v[i][1]);}
    for(int async=0;async<2;async++) {
        c.x[29]=f;c.x[30]=g_rf_dart_base+0x19620e8;c.x[2]=41; w64(f-8,driver);
        w64(f,p);w64(f+8,g_rf_dart_base+0x1b9eab4);
        w64(p,o);w64(p+8,g_rf_dart_base+0x1f882c0);w64(p-0x38,item);w64(o-0x1a0,item);
        ld_rf_claim_cb(&c); assert(g_rf_claim.item==983);
        w64(f,p);w64(f+8,g_rf_dart_base+0x1966740);
        w64(p,o);w64(p+8,g_rf_dart_base+(async?0x1f25550:0x196398c));
        if(async){w64(o-0x138,A(0x32a01));w32(A(0x32a01)+0xf,delegate);}
        else w64(o-8,delegate);
        w64(f-0x60,cfg);
        c.x[30]=g_rf_dart_base+0x1f280f0;c.x[1]=self;
        w32(delegate+0x3b,84);ld_rf_started_cb(&c);assert(!ld_rf_tracking());
        w32(delegate+0x3b,82);ld_rf_started_cb(&c);assert(ld_rf_tracking());
        w64(f-8,self); c.x[2]=raw;c.x[30]=g_rf_dart_base+0x196b5c8;
        wf(raw+0x13,2490);wf(raw+0x23,1190);wf(raw+0x33,335);wf(raw+0x43,274);
        ld_rf_sample_cb(&c);struct ld_rf_flight flight;
        assert(ld_rf_read(&flight,ld_rf_clock(),screen));
        assert(flight.now.w==335&&flight.end.w==183&&flight.id==71);
        /* Terminal status for a different flight must not discard this one. */
        c.x[3]=72;c.x[2]=A(0x32c01);ld_rf_status_cb(&c);assert(ld_rf_tracking());
        c.x[3]=71;ld_rf_status_cb(&c);assert(!ld_rf_tracking());
    }
    c.x[30]=g_rf_dart_base+0x19620e8;c.x[2]=41;w64(f-8,driver);
    w64(f,p);w64(f+8,g_rf_dart_base+0x1b9eab4);
    w64(p,o);w64(p+8,g_rf_dart_base+0x1f882c4);w64(p-0x38,item);w64(o-0x1a0,item);
    ld_rf_claim_cb(&c);assert(!g_rf_claim.item); /* unrelated caller */
    w64(p+8,g_rf_dart_base+0x1f882c0);
    w64(p-0x38,c.x[22]);ld_rf_claim_cb(&c);assert(!g_rf_claim.item); /* not the same target */
    w64(p-0x38,item);
    w64(item+0x47,(uint64_t)-101);ld_rf_claim_cb(&c);assert(!g_rf_claim.item);
    w64(item+0x47,(uint64_t)-100);w64(item+0x1f,2);ld_rf_claim_cb(&c);assert(!g_rf_claim.item);
    ld_rf_clear_cb(&c);
    puts("PASS SF source owner + sync/async + rect + terminal + non-workspace rejection");
}
