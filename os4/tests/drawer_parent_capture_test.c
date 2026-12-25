#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stddef.h>

typedef struct { void *ptr; uint8_t *ctrl; } ld_sp_t;
static int releases;
static void ld_sp_release_shared(uint8_t *ctrl) { assert(ctrl); ++releases; }
#define LD_DRAWER_PARENT_CAPTURE_HOST_TEST 1
#include "../native/drawer_parent_capture.h"

static unsigned char canvas[0x600],parent_pass[0x38],child_pass[0x38],grand_pass[0x38];
static unsigned char parent_rt[0x100],child_rt[0x100],configs[0x48],origins[0x270];
static unsigned char snapshot[16],other[16],child_tex[16],wall[16],ctrl[16];
static unsigned char context[1024], context2[1024], fake_vtable[0x68],filter[0x40];
static unsigned removed;
static int flips;
static void setptr(void *p,unsigned off,const void *v) { memcpy((char*)p+off,&v,8); }
static void setsp(void *p,unsigned off,void *tex) { ld_sp_t v={tex,ctrl};memcpy((char*)p+off,&v,16); }
static void setdepth(unsigned n) {
    setptr(canvas,0x160,configs);setptr(canvas,0x168,configs+24*n);
    setptr(canvas,0x178,origins);setptr(canvas,0x180,origins+312*(n-1));
}
static void fake_flip(ld_sp_t *out,void *c,float x,float y,bool a,bool b,bool d) {
    assert(c==canvas && ((x==0 && y==0)||(x==20 && y==10)) && !a && !b && !d);
    ++flips;
    *out=(ld_sp_t){snapshot,ctrl};
    /* Model GetRenderPass ping-pong: old resolved color remains target-owned. */
    setsp(parent_rt,0x10,other); setsp(parent_rt,0xe8,snapshot);
}
static struct ld_drawer_parent_size fake_size(const void *texture) {
    assert(texture==snapshot);return (struct ld_drawer_parent_size){400,300};
}
static void fake_remove(void *cache,const struct ld_drawer_parent_key *key) {
    assert(cache==context+872||cache==context2+872);
    assert((uint32_t)key->rate==LD_DRAWER_PARENT_PRIVATE_RATE_BITS);
    ++removed;
}
static void setup(void) {
    ld_drawer_parent_frame_end();
    memset(canvas,0,sizeof canvas);memset(parent_rt,0,sizeof parent_rt);memset(child_rt,0,sizeof child_rt);
    memset(configs,0,sizeof configs);memset(origins,0,sizeof origins);
    setptr(canvas,0,context);
    setptr(configs,0x10,parent_pass);setptr(configs,0x28,child_pass);setptr(configs,0x40,grand_pass);
    setptr(parent_pass,8,parent_rt);setptr(parent_pass,32,other);
    setptr(child_pass,8,child_rt);setptr(child_pass,32,other);
    setsp(parent_rt,0x10,snapshot);parent_rt[0x38]=1;
    setsp(child_rt,0x10,child_tex);child_rt[0x38]=1;
    float origin[2]={20,10};memcpy(origins+0x128,origin,8);
    setdepth(1);
    g_ld_drawer_parent_flip=fake_flip;g_ld_drawer_parent_size=fake_size;
    g_ld_drawer_parent_remove=fake_remove;
    int32_t rate=-1;float r1=12.5f,r2=.01f;memcpy(filter+0x34,&rate,4);
    memcpy(filter+0x28,&r1,4);memcpy(filter+0x2c,&r2,4);filter[0x38]=1;
    g_ld_drawer_parent_engine_base=(uintptr_t)fake_vtable-0x119f270u;
    setptr(snapshot,0,fake_vtable);setptr(fake_vtable,40,(void*)(g_ld_drawer_parent_engine_base+0xdb2860u));
}
static int remap(const float crop[4]) {
    const ld_sp_t sn={child_tex,ctrl},wp={wall,ctrl},*out=&sn;
    float old[2]={30,40};const float *offset=old;
    static uintptr_t id=1;
    struct ld_drawer_parent_key_tx tx={0};
    int started=ld_drawer_parent_key_before(canvas,filter,id++,1,&tx);
    int ok=ld_drawer_parent_remap(canvas,context,&sn,&wp,crop,&out,&offset);
    unsigned char result[168]={0};
    if(started){memcpy(result+88,&tx.key,sizeof tx.key);assert(ld_drawer_parent_key_after(&tx,true,result)==ok);}
    if(ok) assert(out->ptr==snapshot && offset[0]==0 && offset[1]==0);
    else assert(out==&sn && offset==old);
    return ok;
}
int main(void){
    float crop[4]={50,40,300,200},bad[4]={-1,40,300,200};
    setup();setptr(configs,0x28,parent_pass);setdepth(2);assert(!ld_drawer_parent_begin(canvas));assert(flips==0);
    setup();assert(ld_drawer_parent_begin(canvas));assert(flips==1);assert(!remap(crop));
    setdepth(2);assert(ld_drawer_parent_after(canvas));assert(remap(crop));assert(!remap(bad));
    setsp(child_rt,0x10,other);setsp(child_rt,0xe8,child_tex);assert(remap(crop));
    setsp(child_rt,0x10,snapshot);assert(!remap(crop));setsp(child_rt,0x10,other);
    setdepth(1);ld_drawer_parent_restore(canvas);assert(releases==1);assert(!remap(crop));
    setup();assert(ld_drawer_parent_begin(canvas));assert(!ld_drawer_parent_after(canvas));assert(!remap(crop));
    setup();assert(ld_drawer_parent_begin(canvas));setdepth(2);assert(ld_drawer_parent_after(canvas));
    setsp(parent_rt,0xe8,other);assert(!remap(crop));ld_drawer_parent_frame_end();
    setup();assert(ld_drawer_parent_begin(canvas));setdepth(2);assert(ld_drawer_parent_after(canvas));
    setptr(configs,0x28,grand_pass);assert(!remap(crop));ld_drawer_parent_frame_end();
    /* A newly reserved key cannot trust an unexplained native hit. */
    setup();assert(ld_drawer_parent_begin(canvas));setdepth(2);assert(ld_drawer_parent_after(canvas));
    struct ld_drawer_parent_key_tx tx={0};assert(ld_drawer_parent_key_before(canvas,filter,777,1,&tx));
    assert(tx.key.r1==13 && tx.key.r2==0 && tx.key.id==777);
    unsigned char hit[168]={1,1};memcpy(hit+88,&tx.key,sizeof tx.key);assert(ld_drawer_parent_key_after(&tx,true,hit)==-1);
    int32_t restored;memcpy(&restored,filter+0x34,4);assert(restored==-1);
    assert(!ld_drawer_parent_key_before(canvas,filter,777,1,&tx));
    /* A real parent remap is recorded; repeated native hit can be trusted in this scope. */
    assert(ld_drawer_parent_key_before(canvas,filter,778,1,&tx));
    const ld_sp_t sn={child_tex,ctrl},wp={wall,ctrl},*out=&sn;const float *origin=NULL;
    assert(ld_drawer_parent_remap(canvas,context,&sn,&wp,crop,&out,&origin));
    unsigned char miss[168]={0};memcpy(miss+88,&tx.key,sizeof tx.key);
    assert(ld_drawer_parent_key_after(&tx,true,miss)==1);
    assert(ld_drawer_parent_key_before(canvas,filter,778,1,&tx));
    memcpy(hit+88,&tx.key,sizeof tx.key);assert(ld_drawer_parent_key_after(&tx,true,hit)==1);
    unsigned prev_removed=removed;setdepth(1);ld_drawer_parent_restore(canvas);
    assert(!ld_drawer_parent_begin(canvas));assert(removed==prev_removed);
    /* Different current context: old records stay POD-only and no old pointer
       is passed to native Remove. Re-enter the original and evict only then. */
    setup();setptr(canvas,0,context2);assert(ld_drawer_parent_begin(canvas));assert(removed==prev_removed);
    setup();assert(ld_drawer_parent_begin(canvas));assert(removed>=prev_removed+2);
    setdepth(2);assert(ld_drawer_parent_after(canvas));
    assert(!ld_drawer_parent_key_before(canvas,filter,0,1,&tx));
    assert(!ld_drawer_parent_key_before(canvas,filter,779,0,&tx));
    /* Bound context churn: full history cannot reserve another native key. */
    g_tls_ld_drawer_parent_keys.count=LD_DRAWER_PARENT_KEY_CAPACITY;
    for(unsigned i=0;i<LD_DRAWER_PARENT_KEY_CAPACITY;i++)
        g_tls_ld_drawer_parent_keys.records[i].ctx=context2;
    assert(!ld_drawer_parent_key_before(canvas,filter,780,1,&tx));
    memcpy(&restored,filter+0x34,4);assert(restored==-1);
    g_tls_ld_drawer_parent_keys.count=0;
    ld_drawer_parent_frame_end();
    puts("drawer parent capture: scope, origin, coverage, texture ownership and cleanup verified");return 0;
}
