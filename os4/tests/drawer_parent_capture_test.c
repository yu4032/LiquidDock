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
#define LD_DRAWER_PASS_REUSE_HOST_TEST 1
#include "../native/drawer_parent_pass_reuse.h"

static unsigned char canvas[0x600],parent_pass[0x38],child_pass[0x38],grand_pass[0x38];
static unsigned char parent_rt[0x100],child_rt[0x100],configs[0x48],origins[0x270];
static unsigned char snapshot[16],other[16],child_tex[16],wall[16],ctrl[16];
static unsigned char context[1024], context2[1024], fake_vtable[0x68],filter[0x40];
static unsigned removed;
static int flips,fail_flip;
static void setptr(void *p,unsigned off,const void *v) { memcpy((char*)p+off,&v,8); }
static void setsp(void *p,unsigned off,void *tex) { ld_sp_t v={tex,ctrl};memcpy((char*)p+off,&v,16); }
static void setdepth(unsigned n) {
    setptr(canvas,0x160,configs);setptr(canvas,0x168,configs+24*n);
    setptr(canvas,0x178,origins);setptr(canvas,0x180,origins+312*(n-1));
}
static void fake_flip(ld_sp_t *out,void *c,float x,float y,bool a,bool b,bool d) {
    assert(c==canvas && ((x==0 && y==0)||(x==20 && y==10)) && !a && !b && !d);
    ++flips;
    if(fail_flip){*out=(ld_sp_t){0};return;}
    ld_sp_t old=ld_drawer_parent_target_color(parent_rt);
    assert(old.ptr==snapshot||old.ptr==other);
    *out=old;
    /* Model GetRenderPass ping-pong at each sibling mask's parent resolve. */
    setsp(parent_rt,0x10,old.ptr==snapshot?other:snapshot);setsp(parent_rt,0xe8,old.ptr);
}
static struct ld_drawer_parent_size fake_size(const void *texture) {
    assert(texture==snapshot||texture==other);return (struct ld_drawer_parent_size){400,300};
}
static void fake_remove(void *cache,const struct ld_drawer_parent_key *key) {
    assert(cache==context+872||cache==context2+872);
    assert((uint32_t)key->rate>=LD_DRAWER_PARENT_PRIVATE_RATE_BITS&&
           (uint32_t)key->rate<=LD_DRAWER_PARENT_PRIVATE_RATE_BITS+8u);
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
    fail_flip=0;setptr(other,0,fake_vtable);setptr(snapshot,0,fake_vtable);setptr(fake_vtable,40,(void*)(g_ld_drawer_parent_engine_base+0xdb2860u));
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
/* Same masked parent, first producer, exact native crop and caller. A true
 * child cache key collision, stale parent, or a mutable root must not bypass
 * the native pass end. Recovery must end/reopen/restore exactly once. */
static unsigned char acquire_stack[1760] __attribute__((aligned(16)));
static unsigned char live_renderpass[16], reopened_renderpass[16];
static ld_sp_t reopened;
static unsigned native_ends, native_gets, native_restores;
static bool fake_native_end(void *p,bool submit){assert(p==child_pass&&!submit);++native_ends;setptr(p,32,NULL);return true;}
static bool fake_native_end_failed(void *p,bool submit){assert(p==child_pass&&!submit);++native_ends;return false;}
static const ld_sp_t *fake_native_get(void *p){assert(p==child_pass);++native_gets;setptr(p,32,reopened_renderpass);reopened=(ld_sp_t){reopened_renderpass,ctrl};return &reopened;}
static void fake_native_restore(const void *info,void *pass){assert(info==acquire_stack+640&&pass==reopened_renderpass);++native_restores;}
static void pass_reuse_test(void){
    struct ld_drawer_parent_key_tx tx={0};
    const int64_t rect[4]={50,40,300,200};const float crop[4]={50,40,300,200},wrong[4]={50,40,301,200};
    setup();assert(ld_drawer_parent_begin(canvas));setdepth(2);assert(ld_drawer_parent_after(canvas));
    setptr(child_pass,32,live_renderpass);setptr(child_pass,40,ctrl);
    memcpy(acquire_stack+528,rect,sizeof rect);
    uintptr_t base=g_ld_drawer_parent_engine_base;
    assert(ld_drawer_parent_key_before(canvas,filter,801,1,&tx));
    memcpy(acquire_stack+480,&tx.key.rate,4);memcpy(acquire_stack+1248,&tx.key,sizeof tx.key);
    setptr(acquire_stack,640,canvas+248);
    assert(!ld_drawer_pass_reuse_prepare(child_pass,false,acquire_stack,base+0xc467e4));
    assert(!ld_drawer_pass_reuse_prepare(child_pass,true,acquire_stack,base+0xc467e0));
    assert(!ld_drawer_pass_reuse_prepare(parent_pass,false,acquire_stack,base+0xc467e0));
    int64_t bad[4]={-1,40,300,200};memcpy(acquire_stack+528,bad,sizeof bad);
    assert(!ld_drawer_pass_reuse_prepare(child_pass,false,acquire_stack,base+0xc467e0));
    memcpy(acquire_stack+528,rect,sizeof rect);
    /* A stale caller frame with another key must not acquire a bypass. */
    acquire_stack[1248]^=1;assert(!ld_drawer_pass_reuse_prepare(child_pass,false,acquire_stack,base+0xc467e0));
    acquire_stack[1248]^=1;
    setsp(child_rt,0x10,snapshot);assert(!ld_drawer_pass_reuse_prepare(child_pass,false,acquire_stack,base+0xc467e0));
    setsp(child_rt,0x10,child_tex);
    assert(ld_drawer_pass_reuse_prepare(child_pass,false,acquire_stack,base+0xc467e0));
    assert(!ld_drawer_pass_reuse_prepare(child_pass,false,acquire_stack,base+0xc467e0));
    assert(ld_drawer_pass_reuse_clip(acquire_stack+640,live_renderpass,base+0xc46cb8)==0);
    assert(ld_drawer_pass_reuse_clip(acquire_stack+640,live_renderpass,base+0xc46cb4)==1);
    assert(ld_drawer_pass_reuse_compose(context,crop,base+0xc46ef8)==1);
    assert(ld_drawer_pass_reuse_compose(context,wrong,base+0xc46ef8)==-1);
    assert(ld_drawer_pass_reuse_recover(&tx,fake_native_end,fake_native_get,fake_native_restore));
    assert(native_ends==1&&native_gets==1&&native_restores==1);
    assert(ld_drawer_pass_reuse_recover(&tx,fake_native_end,fake_native_get,fake_native_restore));
    assert(native_ends==1&&native_gets==1&&native_restores==1);
    unsigned char result[168]={0};memcpy(result+88,&tx.key,sizeof tx.key);
    const ld_sp_t sn={child_tex,ctrl},wp={wall,ctrl},*out=&sn;const float *origin=NULL;
    assert(ld_drawer_parent_remap(canvas,context,&sn,&wp,crop,&out,&origin));
    assert(ld_drawer_parent_key_after(&tx,true,result)==1);
    assert(ld_drawer_parent_key_before(canvas,filter,801,1,&tx));
    assert(!ld_drawer_pass_reuse_prepare(child_pass,false,acquire_stack,base+0xc467e0));
    memcpy(result+88,&tx.key,sizeof tx.key);assert(ld_drawer_parent_key_after(&tx,true,result)==0);
    /* A successful new producer defers both operations, but never carries
       the state into the next native Acquire. */
    assert(ld_drawer_parent_key_before(canvas,filter,803,1,&tx));
    memcpy(acquire_stack+480,&tx.key.rate,4);memcpy(acquire_stack+1248,&tx.key,sizeof tx.key);
    assert(ld_drawer_pass_reuse_prepare(child_pass,false,acquire_stack,base+0xc467e0));
    assert(ld_drawer_pass_reuse_clip(acquire_stack+640,reopened_renderpass,base+0xc46cb4)==1);
    assert(ld_drawer_pass_reuse_compose(context,crop,base+0xc46ef8)==1);
    assert(ld_drawer_parent_remap(canvas,context,&sn,&wp,crop,&out,&origin));
    memcpy(result+88,&tx.key,sizeof tx.key);assert(ld_drawer_parent_key_after(&tx,true,result)==1);
    assert(tx.reuse.phase==LD_DRAWER_PASS_CLIP_DEFERRED&&native_ends==1);
    assert(!ld_drawer_pass_reuse_compose(context,crop,base+0xc46ef8));
    /* Failed real EndPass is never followed by a second clip replay or a
       claimed recovered child texture. */
    assert(ld_drawer_parent_key_before(canvas,filter,804,1,&tx));
    memcpy(acquire_stack+480,&tx.key.rate,4);memcpy(acquire_stack+1248,&tx.key,sizeof tx.key);
    assert(ld_drawer_pass_reuse_prepare(child_pass,false,acquire_stack,base+0xc467e0));
    assert(ld_drawer_pass_reuse_clip(acquire_stack+640,reopened_renderpass,base+0xc46cb4)==1);
    assert(!ld_drawer_pass_reuse_recover(&tx,fake_native_end_failed,fake_native_get,fake_native_restore));
    assert(tx.reuse.phase==LD_DRAWER_PASS_FAILED&&native_ends==2&&native_gets==1&&native_restores==1);
    assert(ld_drawer_pass_reuse_compose(context,crop,base+0xc46ef8)==-1);
    assert(ld_drawer_parent_key_after(&tx,false,NULL)==-1);
    setup();assert(ld_drawer_root_key_before(canvas,filter,802,1,&tx));
    assert(!ld_drawer_pass_reuse_prepare(parent_pass,false,acquire_stack,base+0xc467e0));
    memcpy(result+88,&tx.key,sizeof tx.key);assert(ld_drawer_parent_key_after(&tx,true,result)==0);
    ld_drawer_parent_frame_end();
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
    assert(ld_drawer_parent_key_before(canvas,filter,777,1,&tx));
    assert(ld_drawer_parent_key_force_miss(context+872));
    assert(!ld_drawer_parent_key_force_miss(context2+872));
    /* Rejected producer may retry without consuming its unproven cache. */
    unsigned char rejected[168]={0};memcpy(rejected+88,&tx.key,sizeof tx.key);
    assert(ld_drawer_parent_key_after(&tx,true,rejected)==0);
    /* A real parent remap is recorded; repeated native hit can be trusted in this scope. */
    assert(ld_drawer_parent_key_before(canvas,filter,778,1,&tx));
    const ld_sp_t sn={child_tex,ctrl},wp={wall,ctrl},*out=&sn;const float *origin=NULL;
    assert(ld_drawer_parent_remap(canvas,context,&sn,&wp,crop,&out,&origin));
    unsigned char miss[168]={0};memcpy(miss+88,&tx.key,sizeof tx.key);
    assert(ld_drawer_parent_key_after(&tx,true,miss)==1);
    assert(ld_drawer_parent_key_before(canvas,filter,778,1,&tx));
    memcpy(hit+88,&tx.key,sizeof tx.key);assert(ld_drawer_parent_key_after(&tx,true,hit)==1);
    unsigned prev_removed=removed;setdepth(1);ld_drawer_parent_restore(canvas);
    /* Two sibling category masks are distinct scopes of the same root,
     * neither may evict the other's just-recorded texture keys. */
    assert(ld_drawer_parent_begin(canvas));assert(removed==prev_removed);
    assert(g_tls_ld_drawer_parent.texture.ptr==other);
    assert(g_tls_ld_drawer_parent.private_rate_bits==LD_DRAWER_PARENT_PRIVATE_RATE_BITS+1u);
    setdepth(2);assert(ld_drawer_parent_after(canvas));
    assert(!ld_drawer_parent_begin(canvas)); /* nested overlap rejected */
    setdepth(1);ld_drawer_parent_restore(canvas);
    setptr(canvas,0,context2);
    assert(!ld_drawer_parent_begin(canvas)); /* unexpected context in same root */
    setptr(canvas,0,context);
    for(unsigned i=2;i<8;i++){
        assert(ld_drawer_parent_begin(canvas));
        assert(g_tls_ld_drawer_parent.private_rate_bits==LD_DRAWER_PARENT_PRIVATE_RATE_BITS+i);
        setdepth(2);assert(ld_drawer_parent_after(canvas));
        setdepth(1);ld_drawer_parent_restore(canvas);
    }
    assert(!ld_drawer_parent_begin(canvas));assert(removed==prev_removed);
    /* Different current context: old records stay POD-only and no old pointer
       is passed to native Remove. Re-enter the original and evict only then. */
    setup();setptr(canvas,0,context2);assert(ld_drawer_parent_begin(canvas));assert(removed==prev_removed);
    setup();assert(ld_drawer_parent_begin(canvas));assert(removed>=prev_removed+2);
    setdepth(2);assert(ld_drawer_parent_after(canvas));
    filter[0x38]=0; /* native x1-only source, not a fabricated wallpaper */
    assert(ld_drawer_parent_key_before(canvas,filter,779,0,&tx));
    assert(tx.key.id==0 && tx.key.window==0 && ld_drawer_parent_key_force_miss(context+872));
    const ld_sp_t empty={0};
    assert(ld_drawer_parent_remap(canvas,context,&empty,&empty,crop,&out,&origin));
    memcpy(miss+88,&tx.key,sizeof tx.key);assert(ld_drawer_parent_key_after(&tx,true,miss)==1);
    assert(ld_drawer_parent_key_before(canvas,filter,0,1,&tx));
    assert(tx.key.id==0 && !ld_drawer_parent_key_force_miss(context+872));
    memcpy(hit+88,&tx.key,sizeof tx.key);assert(ld_drawer_parent_key_after(&tx,true,hit)==1);
    /* A native miss without remap invalidates the cached source, but may retry. */
    assert(ld_drawer_parent_key_before(canvas,filter,0,0,&tx));
    memcpy(miss+88,&tx.key,sizeof tx.key);assert(ld_drawer_parent_key_after(&tx,true,miss)==0);
    assert(ld_drawer_parent_key_before(canvas,filter,0,0,&tx));
    assert(ld_drawer_parent_key_force_miss(context+872));
    memcpy(hit+88,&tx.key,sizeof tx.key);assert(ld_drawer_parent_key_after(&tx,true,hit)==-1);
    setup();fail_flip=1;assert(!ld_drawer_parent_begin(canvas));
    fail_flip=0;assert(ld_drawer_parent_begin(canvas)); /* failed first sibling doesn't starve next */
    setdepth(2);assert(ld_drawer_parent_after(canvas));
    /* Bound context churn: full history cannot reserve another native key. */
    g_tls_ld_drawer_parent_keys.count=LD_DRAWER_PARENT_KEY_CAPACITY;
    for(unsigned i=0;i<LD_DRAWER_PARENT_KEY_CAPACITY;i++)
        g_tls_ld_drawer_parent_keys.records[i].ctx=context2;
    assert(!ld_drawer_parent_key_before(canvas,filter,780,1,&tx));
    memcpy(&restored,filter+0x34,4);assert(restored==-1);
    g_tls_ld_drawer_parent_keys.count=0;
    ld_drawer_parent_frame_end();
    /* Direct (mask inactive) root icons have their own namespace, and only
       a witnessed actual root snapshot can prove a producer. */
    setup();assert(ld_drawer_root_key_before(canvas,filter,900,1,&tx));
    assert((uint32_t)tx.key.rate==LD_DRAWER_PARENT_PRIVATE_RATE_BITS+8u);
    assert(ld_drawer_parent_key_force_miss(context+872));
    const ld_sp_t root_snap={snapshot,ctrl};
    assert(!ld_drawer_root_observe_compose(canvas,context,&sn,crop));
    assert(ld_drawer_root_observe_compose(canvas,context,&root_snap,crop));
    memcpy(miss+88,&tx.key,sizeof tx.key);assert(ld_drawer_parent_key_after(&tx,true,miss)==1);
    assert(ld_drawer_root_key_before(canvas,filter,900,1,&tx));
    assert(!ld_drawer_parent_key_force_miss(context+872));
    memcpy(hit+88,&tx.key,sizeof tx.key);assert(ld_drawer_parent_key_after(&tx,true,hit)==1);
    assert(ld_drawer_root_key_before(canvas,filter,0,0,&tx));
    assert(ld_drawer_root_observe_compose(canvas,context,&root_snap,crop));
    memcpy(miss+88,&tx.key,sizeof tx.key);assert(ld_drawer_parent_key_after(&tx,true,miss)==1);
    assert(ld_drawer_root_key_before(canvas,filter,0,0,&tx));
    assert(ld_drawer_parent_key_force_miss(context+872));
    memcpy(miss+88,&tx.key,sizeof tx.key);assert(ld_drawer_parent_key_after(&tx,true,miss)==0);
    prev_removed=removed;
    assert(ld_drawer_parent_begin(canvas));assert(removed==prev_removed);
    setdepth(2);assert(ld_drawer_parent_after(canvas));
    assert(!ld_drawer_root_key_before(canvas,filter,900,1,&tx));
    setdepth(1);ld_drawer_parent_restore(canvas);
    assert(ld_drawer_root_key_before(canvas,filter,900,1,&tx));
    assert(ld_drawer_parent_key_force_miss(context+872)); /* root changed after sibling */
    memcpy(miss+88,&tx.key,sizeof tx.key);assert(ld_drawer_parent_key_after(&tx,true,miss)==0);
    ld_drawer_parent_frame_end();
    pass_reuse_test();
    puts("drawer parent capture: scope, origin, coverage, texture ownership and cleanup verified");return 0;
}
