#include <assert.h>
#include <stdio.h>
#include <stdalign.h>
#include "icon_sf_probe.h"

static alignas(16) unsigned char arena[0x500];
#define AT(off) ((uintptr_t)(arena+(off)))
static unsigned reads,unstable_reads;
static int read_fake(uintptr_t addr,void *out,size_t n) {
    ++reads;
    if(addr<AT(0)||addr>AT(sizeof arena)||n>AT(sizeof arena)-addr)return 0;
    memcpy(out,(void*)addr,n);
    if(unstable_reads && addr==AT(0x110) && n==0x40 && ++unstable_reads==3)
        ((unsigned char*)out)[0]^=1; /* concurrent publication simulation */
    return 1;
}
static void put64(size_t off,uint64_t v){memcpy(arena+off,&v,8);}
static void put32(size_t off,uint32_t v){memcpy(arena+off,&v,4);}
int main(void) {
    uintptr_t base=AT(0); /* fake address point offsets */
    struct ld_rf_probe_layout l={.context_vk=AT(0x300),.context_gles=AT(0x310),
        .texture_vk=AT(0x380),.texture_gles=AT(0x390),.getsize=AT(0x4d0)};
    struct ld_rf_probe_sample s;
    /* Canvas→ContentContext→engine Context→holder→PassBlurState→texture. */
    put64(0x10,AT(0x40));put64(0x40,AT(0x80));put64(0x48,AT(0x70));
    put64(0x80,l.context_vk);put64(0x88,AT(0xc0));put64(0x90,AT(0xb0));
    put64(0xd0,AT(0x110));put64(0xd8,AT(0x100));
    put64(0x110,AT(0x180));put64(0x118,AT(0x160));
    put64(0x138,UINT64_C(0xdef000)); /* pending AHB is never dereferenced */
    put32(0x140,470);put32(0x144,752);
    put64(0x180,l.texture_vk);put64(0x3a8,l.getsize);
    put64(0x1a0,752);put64(0x1a8,470);
    assert(ld_rf_probe_inspect(AT(0x10),&l,read_fake,&s)==LD_RF_PROBE_OK);
    assert(s.texture_extent && s.width==752 && s.height==470 && s.pending && s.pending_a==470 && s.pending_b==752);
    assert(reads<16);
    unstable_reads=1;
    assert(ld_rf_probe_inspect(AT(0x10),&l,read_fake,&s)==LD_RF_PROBE_UNSTABLE);
    assert(!s.texture_present&&!s.pending);
    unstable_reads=0;
    assert(ld_rf_probe_gate(1,1,1,1,1,2,2,3,3,4));
    assert(!ld_rf_probe_gate(0,1,1,1,1,2,2,3,3,4));
    assert(!ld_rf_probe_gate(1,0,1,1,1,2,2,3,3,4));
    assert(!ld_rf_probe_gate(1,1,1,1,9,2,2,3,3,4));
    assert(!ld_rf_probe_gate(1,1,1,1,1,9,2,3,3,4));
    assert(!ld_rf_probe_gate(1,1,1,1,1,2,2,3,9,4));
    assert(!ld_rf_probe_gate(1,1,1,1,1,2,2,3,3,0));
    put64(0x3a8,base+0x4e0);assert(ld_rf_probe_inspect(AT(0x10),&l,read_fake,&s)==LD_RF_PROBE_TEXTURE_TYPE);
    put64(0x3a8,l.getsize);put64(0x1a0,0);assert(ld_rf_probe_inspect(AT(0x10),&l,read_fake,&s)==LD_RF_PROBE_TEXTURE_EXTENT);
    put64(0x1a0,752);put64(0x110,0);put64(0x118,0);
    assert(ld_rf_probe_inspect(AT(0x10),&l,read_fake,&s)==LD_RF_PROBE_NO_TEXTURE && s.pending);
    put64(0x80,base+0x330);assert(ld_rf_probe_inspect(AT(0x10),&l,read_fake,&s)==LD_RF_PROBE_CONTEXT_TYPE);
    put64(0x80,l.context_vk);put64(0xd0,UINT64_C(0xdead000));
    assert(ld_rf_probe_inspect(AT(0x10),&l,read_fake,&s)==LD_RF_PROBE_STATE_READ);
    struct ld_rf_probe_budget b={0};
    assert(ld_rf_probe_claim(&b,1,0));assert(!ld_rf_probe_claim(&b,1,0));
    assert(ld_rf_probe_claim(&b,1,1));assert(ld_rf_probe_claim(&b,1,2));
    assert(ld_rf_probe_claim(&b,2,0));assert(!ld_rf_probe_claim(&b,1,2));
    assert(!ld_rf_probe_claim(&b,3,3));assert(!ld_rf_probe_claim(&b,0,0));
    for(uint64_t e=3;e<100;e++)for(unsigned p=0;p<3;p++)(void)ld_rf_probe_claim(&b,e,p);
    assert(atomic_load(&b.total)==LD_RF_PROBE_LOG_MAX);
    assert(!ld_rf_probe_claim(&b,100,0));
    assert(ld_rf_probe_phase(0)==0&&ld_rf_probe_phase(.5f)==1&&ld_rf_probe_phase(1)==2);
    puts("PASS read-only SF return texture chain and bounded phase claims");
}
