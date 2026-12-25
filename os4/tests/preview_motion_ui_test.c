/* Mock live heap, exact 1383 offsets, native hook boundary not executed. */
#include "preview_motion.h"
#include <assert.h>
#include <stddef.h>
#include <stdarg.h>
struct ld_dart_context{uint64_t x[31];};
struct ld_ws_ctx{uint64_t x[31];};
struct {unsigned item_id,item_type_id,item_span_x,item_span_y;}g_ld_off={7,0xf,0x1f,0x27};
struct native_api{int(*hook)(void*,void*,void**);};typedef int ld_lib_info;
static uint64_t g_fsp_clip_until_ms=1200,now=100;
static unsigned g_fsp_ctrl_cid=0x996,g_fsp_model_cid=0x8d9;
static unsigned g_fsp_singl_ft_off=0x40,g_fsp_dep_off=0x1b;
static int g_diag_logging;
enum {LD_FSP_GEST_IDLE=0,LD_FSP_GEST_LOCKED=2};
static struct {int state;int64_t folder_id;} g_fsp_gest;
static __thread const struct ld_preview_scene_packet *g_preview_motion_ui;
#define BASE UINT64_C(0x100000000)
#define OBJ(o) (BASE+(o)+1u)
static unsigned char mem[16384];
static int ld_read_heap(uintptr_t p,void *out,size_t n){
    if(p<BASE||p-BASE>sizeof mem||n>sizeof mem-(p-BASE))return 0;
    memcpy(out,mem+p-BASE,n);return 1;
}
static void w32(uintptr_t p,uint32_t x){memcpy(mem+p-BASE,&x,4);}
static void w64(uintptr_t p,uint64_t x){memcpy(mem+p-BASE,&x,8);}
static void wd(uintptr_t p,double x){memcpy(mem+p-BASE,&x,8);}
static void cid(uintptr_t p,unsigned x){w32(p-1,x<<12);}
static void ref(uintptr_t p,uintptr_t q){w32(p,(uint32_t)q);}
#include "preview_source.h"
static uintptr_t ld_preview_diag_ref(const struct ld_dart_context*c,uintptr_t p,unsigned off){
    struct ld_preview_heap h={.base=c->x[28]<<32,.null_obj=c->x[22],.read=ld_read_heap};return ld_preview_source_ref(&h,p,off);
}
static unsigned ld_preview_diag_cid(uintptr_t p){struct ld_preview_heap h={.read=ld_read_heap};return ld_preview_source_cid(&h,p);}
static int ld_preview_diag_model(uintptr_t b,uintptr_t nul,uintptr_t p,int64_t*id,int64_t*x,int64_t*y){
    struct ld_preview_heap h={.base=b,.null_obj=nul,.read=ld_read_heap};uintptr_t m=ld_preview_source_ref(&h,p,0x83);
    return m&&ld_read_heap(m+7,id,8)&&ld_read_heap(m+0x1f,x,8)&&ld_read_heap(m+0x27,y,8);
}
static uint64_t ld_fsp_now_ms(void){return now;}
static int ld_fsp_is_editing_or_dragging(const struct ld_dart_context*c){(void)c;return 0;}
static int ld_preview_diag_claim(unsigned*p,unsigned n,unsigned lim){(void)p;(void)n;(void)lim;return 0;}
static void ld_blog(const char*f,...){(void)f;}
/* Simulate runtime whole-body hashes from exact 1383 stock and the one
 * already installed Pad bypass instruction. Other unknown changes fail. */
static int mock_pad_hash,mock_child_fail;
static unsigned mock_render_hooks,mock_child_hooks,mock_scene_calls;
static uintptr_t mock_bad_shared;
static struct {int folder_pad_targets_present,big_folder_enabled;} g_home_options;
struct ld_pin_patch_site{uintptr_t site;uint32_t words[4];uint8_t n_words;};
static struct ld_pin_patch_site g_pin_sites[512];
static unsigned g_pin_site_count;
static pthread_mutex_t g_pin_sites_lock __attribute__((unused))=PTHREAD_MUTEX_INITIALIZER;
static const unsigned char expected_pad_sha[32]={0xdc,0x7b,0x32,0xe4,0x1a,0x75,0xc2,0x52,0x33,0x3f,0xe8,0x75,0x51,0x45,0xd3,0xd4,0x1b,0xba,0x66,0x5f,0xb7,0x00,0x8a,0x12,0x12,0x69,0x62,0x2e,0xae,0xb9,0x42,0x94};
static int ld_preview_diag_body(const ld_lib_info*l,uintptr_t a,size_t n,const unsigned char*h,uintptr_t*r){
    (void)l;(void)n;(void)r;
    /* The real inline hook changes callee bytes. Never accept an already
     * patched body as pristine, and simulate unknown shared-code variants. */
    if(a==mock_bad_shared||(a==0xc1042cu&&mock_render_hooks))return 0;
    if(a==0x17d99b4u&&mock_pad_hash)return mock_pad_hash==1&&!memcmp(h,expected_pad_sha,32);
    return 1;
}
static int mock_hook(void *at,void *repl,void **orig){
    if((uintptr_t)at==0xc1042cu)mock_render_hooks++;
    if((uintptr_t)at==0x17ca750u){mock_child_hooks++;if(mock_child_fail)return -1;}
    *orig=repl;return 0;
}
static int ld_vaddr_to_runtime(const ld_lib_info*l,uintptr_t a,uintptr_t*r){(void)l;*r=a;return 1;}
static int ld_hook_site_safe(uintptr_t a,const char*n){(void)a;(void)n;return 1;}
static int ld_pin_code_pages_soft(uintptr_t a,size_t n){(void)a;(void)n;return 1;}
#define LD_DART_OBSERVER(name,cb,orig) static void name(void){struct ld_dart_context c={0};cb(&c);(void)orig;}
#define LD_WS_PRE_POST_OBSERVER_GC_SAFE(name,pre,post,orig) static void name(void){struct ld_ws_ctx c={0};pre(&c);post(&c);(void)orig;}
#include "preview_motion_ui.h"
static void mock_scene_observer(struct ld_ws_ctx *w){
    assert(w->x[30]==g_preview_motion_render_return);
    mock_scene_calls++;
}
static void reset_installers(void){
    g_preview_motion_ui_attempted=g_preview_motion_ui_ready=0;
    g_shared_scene_render_attempted=g_shared_scene_render_ready=0;
    g_orig_preview_motion_child=g_orig_preview_motion_render=NULL;
    g_shared_scene_render_pre_observer=NULL;
    mock_render_hooks=mock_child_hooks=mock_scene_calls=0;mock_bad_shared=0;mock_child_fail=0;
}
int main(void){
    /* Regression: authorized Pad bypass changes the whole child-builder
     * hash even though motion closure itself is untouched. */
    struct native_api api={mock_hook};
    /* Workstation first while preview feature is disabled. The actual
     * scene callback can run independently; unexpected render calls do not
     * issue a snapshot. Preview can opt in later without rehashing patched code. */
    reset_installers();
    __atomic_store_n(&g_preview_lattice_enabled,0,__ATOMIC_RELEASE);
    assert(!ld_preview_motion_ui_install(&api,NULL));
    assert(ld_shared_scene_render_install(&api,NULL));
    g_shared_scene_render_pre_observer=mock_scene_observer;
    struct ld_ws_ctx shared_frame={0};shared_frame.x[30]=g_preview_motion_render_return;
    ld_preview_motion_render_pre(&shared_frame);ld_preview_motion_render_post(&shared_frame);
    assert(mock_scene_calls==1&&mock_render_hooks==1&&!g_preview_motion_ui);
    shared_frame.x[30]=0x1234;ld_preview_motion_render_pre(&shared_frame);
    assert(mock_scene_calls==1);
    __atomic_store_n(&g_preview_lattice_enabled,1,__ATOMIC_RELEASE);
    mock_pad_hash=1;
    g_home_options.folder_pad_targets_present=g_home_options.big_folder_enabled=1;
    g_pin_sites[0]=(struct ld_pin_patch_site){.site=0x17d9f48u,.words={0x1100c2c1u},.n_words=1};g_pin_site_count=1;
    assert(ld_preview_motion_ui_install(&api,NULL));
    assert(mock_render_hooks==1&&mock_child_hooks==1);
    /* Exact variant only: disabled owning option, wrong/no recorded patch,
     * or modified body cannot make the stock signature pass. */
    g_home_options.big_folder_enabled=0;assert(!ld_preview_motion_pad_variant(NULL,0x17d99b4,0x748));
    g_home_options.big_folder_enabled=1;g_home_options.folder_pad_targets_present=0;assert(!ld_preview_motion_pad_variant(NULL,0x17d99b4,0x748));
    g_home_options.folder_pad_targets_present=1;g_pin_sites[0].words[0]=0x1100c2c2;assert(!ld_preview_motion_pad_variant(NULL,0x17d99b4,0x748));
    g_pin_sites[0].words[0]=0x1100c2c1;g_pin_sites[0].n_words=4;assert(!ld_preview_motion_pad_variant(NULL,0x17d99b4,0x748));
    g_pin_sites[0].n_words=1;g_pin_site_count=0;assert(!ld_preview_motion_pad_variant(NULL,0x17d99b4,0x748));
    g_pin_site_count=1;mock_pad_hash=2;assert(!ld_preview_motion_pad_variant(NULL,0x17d99b4,0x748));
    mock_pad_hash=1;assert(!ld_preview_motion_pad_variant(NULL,0x17d99b4,0x744));assert(ld_preview_motion_pad_variant(NULL,0x17d99b4,0x748));
    /* Fresh installer state: stock body requires no Pad override; arbitrary
     * non-stock/non-approved full digest cannot enable even with a record. */
    reset_installers();
    mock_pad_hash=2;assert(!ld_preview_motion_ui_install(&api,NULL));
    /* Invalid preview-only body cannot poison independent scene observer. */
    assert(!mock_render_hooks&&!mock_child_hooks);
    assert(ld_shared_scene_render_install(&api,NULL)&&mock_render_hooks==1);
    reset_installers();
    /* Unknown shared caller or callee is never bypassed. */
    for(unsigned i=0;i<2;i++){
        mock_bad_shared=i?0xc1042cu:0x1d3c514u;
        assert(!ld_shared_scene_render_install(&api,NULL));
        assert(!mock_render_hooks);
        reset_installers();
    }
    mock_pad_hash=0;g_pin_site_count=0;g_home_options.folder_pad_targets_present=g_home_options.big_folder_enabled=0;
    /* Preview first, workstation joining after callee bytes are patched. */
    assert(ld_preview_motion_ui_install(&api,NULL));
    assert(ld_shared_scene_render_install(&api,NULL));
    assert(mock_render_hooks==1&&mock_child_hooks==1);
    /* Failure to mount child observer doesn't revoke successful shared hook. */
    reset_installers();mock_child_fail=1;
    assert(!ld_preview_motion_ui_install(&api,NULL));
    assert(ld_shared_scene_render_install(&api,NULL)&&mock_render_hooks==1&&mock_child_hooks==1);
    reset_installers();assert(ld_preview_motion_ui_install(&api,NULL));
    uintptr_t ctrl=OBJ(256),model=OBJ(1024),map=OBJ(1280),data=OBJ(1536),rx=OBJ(1792),list=OBJ(2048),fp=BASE+12288;
    cid(ctrl,g_fsp_ctrl_cid);cid(model,g_fsp_model_cid);cid(data,0x5a);cid(list,0x5a);
    ref(ctrl+0x83,model);w64(model+7,117);w64(model+0x1f,2);w64(model+0x27,2);
    ref(ctrl+0x1a7,map);ref(map+0xf,data);w32(data+0xb,12);w32(map+0x13,8);
    /* unused capacity has stale key0/other value; must ignore beyond used */
    w32(data+0x1f,0);ref(data+0x23,OBJ(3456));
    ref(ctrl+0x163,rx);ref(rx+0xf,list);w32(list+0xb,4);
    struct ld_dart_context c={0};c.x[22]=OBJ(32);c.x[28]=1;c.x[29]=fp;
    struct ld_preview_view v={.id=117,.fw=170,.fh=170,.ph=20,.pv=20,.direction=1,.actual_build=1,.count=2,.seen=3,.normal=3,.reference_icon_dp=70};
    for(unsigned i=0;i<2;i++){
        uintptr_t entry=OBJ(2304+i*128),app=OBJ(2816+i*128),anim=OBJ(3328+i*128),orig=OBJ(3840+i*128),ctx=OBJ(4352+i*128),widget=OBJ(4864+i*128),offset=OBJ(5376+i*128);
        cid(entry,0xa9e);cid(app,0x8da);ref(entry+0x1f,app);w64(app+7,200+i);ref(list+0xf+i*4,entry);
        cid(anim,0xaab);ref(anim+7,ctrl);w64(anim+0xb,i);w32(data+0xf+8*i,2*i);ref(data+0x13+8*i,anim);
        cid(orig,0x237f);ref(orig+0xf,ctrl);w64(orig+0x13,i);ref(orig+0x1b,c.x[22]+0x30);
        ref(ctx+0xf,orig);ref(ctx+0x13,anim);cid(widget,0x216d);cid(offset,0x27e9);
        ref(widget+0x17,offset);wd(widget+0xf,.5);wd(widget+0x1b,1);wd(offset+7,-16);wd(offset+0xf,0);
        v.rect[i]=(struct ld_preview_rect){30+i*70,30,50,50};v.item_id[i]=200+i;
    }
    __atomic_store_n(&g_preview_lattice_enabled,1,__ATOMIC_RELEASE);__atomic_store_n(&g_preview_motion_enabled,1,__ATOMIC_RELEASE);
    assert(ld_preview_lattice_publish(&v));
    /* Real retained initial icons were built before the swipe was armed.
     * First locked frame may submit without any child rebuild. */
    g_fsp_clip_until_ms=0;
    for(unsigned i=0;i<2;i++){wd(OBJ(5376+i*128)+7,0);wd(OBJ(4864+i*128)+0xf,1);w64(fp-0x10,OBJ(4352+i*128));c.x[0]=OBJ(4864+i*128);ld_preview_motion_child(&c);}
    struct ld_ws_ctx w={0};memcpy(w.x,c.x,sizeof w.x);w.x[30]=g_preview_motion_render_return=0xcafe;
    /* A scene submitted before the arm must own its static lattice too.
     * Publishing a new global arm cannot remove it from a queued old scene. */
    ld_preview_motion_render_pre(&w);
    assert(g_preview_motion_ui&&g_preview_motion_ui->count==1&&g_preview_motion_ui->item[0].valid);
    assert((g_preview_motion_ui->item[0].lattice.dims>>16)==65535u);
    struct ld_preview_scene_packet old_scene=*g_preview_motion_ui;old_scene.generation=1;
    assert(ld_preview_scene_store(0x5000,0x6000,&old_scene));
    g_preview_motion_ui=NULL;ld_preview_motion_render_post(&w);
    g_fsp_clip_until_ms=now+1200;g_fsp_gest.state=LD_FSP_GEST_LOCKED;g_fsp_gest.folder_id=117;
    ld_preview_motion_track(117,now);assert(ld_preview_motion_is_tracked(117));
    struct ld_preview_motion_item old_static;struct ld_preview_scene_packet retrieved;
    assert(ld_preview_scene_lookup(0x5000,0x6000,&retrieved));
    assert(ld_preview_scene_item(&retrieved,117,&old_static)==LD_PREVIEW_MOTION_VALID&&
        old_static.layout_generation==old_scene.item[0].layout_generation);
    ld_preview_scene_erase(0x5000);
    ld_preview_motion_render_pre(&w);assert(g_preview_motion_ui&&g_preview_motion_ui->count==1&&g_preview_motion_ui->item[0].valid);
    assert((g_preview_motion_ui->item[0].lattice.dims>>16)==65535u);
    g_preview_motion_ui=NULL;ld_preview_motion_render_post(&w);assert(ld_preview_motion_is_tracked(117));
    g_fsp_gest.state=0;
    for(unsigned i=0;i<2;i++){wd(OBJ(5376+i*128)+7,-16);wd(OBJ(4864+i*128)+0xf,.5);w64(fp-0x10,OBJ(4352+i*128));c.x[0]=OBJ(4864+i*128);ld_preview_motion_child(&c);}
    ld_preview_motion_render_pre(&w);assert(g_preview_motion_ui&&g_preview_motion_ui->count==1&&g_preview_motion_ui->item[0].valid);
    assert(fabs(g_preview_motion_ui->item[0].lattice.origin[0]-19.0/170)<.00001);
    assert(g_preview_motion_ui->item[0].lattice.dims>>16==32768);
    ld_preview_motion_render_post(&w);assert(!g_preview_motion_ui);
    /* Timer expiry during a locked hold is not a static scene. */
    now=4000;g_fsp_gest.state=LD_FSP_GEST_LOCKED;g_fsp_gest.folder_id=117;
    ld_preview_motion_render_pre(&w);assert(g_preview_motion_ui&&g_preview_motion_ui->item[0].valid);ld_preview_motion_render_post(&w);
    g_fsp_gest.state=0;
    /* Next-frame stale animation controller is rejected, even if its ctrl
     * and slot fields still look valid. */
    ref(data+0x13,OBJ(3456));w64(fp-0x10,OBJ(4352));c.x[0]=OBJ(4864);ld_preview_motion_child(&c);
    ld_preview_motion_render_pre(&w);assert(g_preview_motion_ui&&!g_preview_motion_ui->item[0].valid);ld_preview_motion_render_post(&w);
    /* Timeout is not proof of settling, old tracked owner stays fail-closed. */
    now=4000;ld_preview_motion_render_pre(&w);assert(g_preview_motion_ui&&!g_preview_motion_ui->item[0].valid);ld_preview_motion_render_post(&w);
    assert(ld_preview_motion_is_tracked(117));
    ld_preview_motion_track(1,now);assert(ld_preview_motion_is_tracked(117)&&ld_preview_motion_is_tracked(1));
    /* A real fresh settled pose after release retires only this model. */
    ref(data+0x13,OBJ(3328));
    for(unsigned i=0;i<2;i++){wd(OBJ(5376+i*128)+7,0);wd(OBJ(4864+i*128)+0xf,1);w64(fp-0x10,OBJ(4352+i*128));c.x[0]=OBJ(4864+i*128);ld_preview_motion_child(&c);}
    ld_preview_motion_render_pre(&w);assert(g_preview_motion_ui&&g_preview_motion_ui->item[0].valid);
    assert(ld_preview_motion_is_tracked(117)); /* pre alone is not submission */
    ld_preview_motion_render_post(&w);assert(ld_preview_motion_is_tracked(117));
    ld_preview_motion_render_pre(&w);assert(g_preview_motion_ui&&g_preview_motion_ui->item[0].valid);
    g_preview_motion_ui=NULL;ld_preview_motion_render_post(&w);
    assert(!ld_preview_motion_is_tracked(117)&&ld_preview_motion_is_tracked(1));
    /* A rapid following arm can reuse the actual settled built pose; no
     * clear-and-rebuild gap. It still cannot reuse an older semantic gen. */
    ++now;ld_preview_motion_track(117,now);g_fsp_gest.state=LD_FSP_GEST_LOCKED;g_fsp_gest.folder_id=117;
    ld_preview_motion_render_pre(&w);assert(g_preview_motion_ui&&g_preview_motion_ui->item[0].valid);
    g_preview_motion_ui=NULL;ld_preview_motion_render_post(&w);
    ld_preview_lattice_reset(117);assert(ld_preview_lattice_publish(&v));
    ld_preview_motion_render_pre(&w);assert(g_preview_motion_ui&&!g_preview_motion_ui->item[0].valid);
    ld_preview_motion_render_post(&w);g_fsp_gest.state=0;
    for(unsigned i=0;i<LD_PREVIEW_ARM_SLOTS;i++)if(g_preview_arms[i].id==117)ld_preview_motion_untrack(i);
    w.x[30]=0xdead;ld_preview_motion_render_pre(&w);assert(!g_preview_motion_ui);ld_preview_motion_render_post(&w);
    /* Fresh live registry and full source page, now no constructed-child
     * witness for this new semantic generation. Include an occupied mini
     * ordinary cell: static main fit alone cannot authorize recovery. */
    uintptr_t thread=BASE+10000,ft=BASE+10200,registry=OBJ(11000),rdata=OBJ(11200),dep=OBJ(11400),strat=OBJ(6000),geos=OBJ(6400);
    c.x[26]=thread;w.x[26]=thread;w.x[30]=g_preview_motion_render_return;
    w64(thread+0x78,ft);w64(ft+g_fsp_singl_ft_off,registry);ref(registry+0xf,rdata);w32(registry+0x13,4);
    cid(rdata,0x5a);w32(rdata+0xb,4);ref(rdata+0xf,OBJ(11600));ref(rdata+0x13,dep);ref(dep+g_fsp_dep_off,ctrl);
    ref(ctrl+0x1a3,strat);wd(strat+0xf,v.fw);wd(strat+0x17,v.fh);wd(strat+0x37,v.ph);wd(strat+0x2f,v.pv);
    ref(strat+0x4b,geos);cid(geos,0x5a);w32(geos+0xb,4);
    v.rect[1].w=20;v.rect[1].h=20;
    for(unsigned i=0;i<2;i++){
        uintptr_t entry=OBJ(2304+i*128),app=OBJ(2816+i*128),anim=OBJ(3328+i*128),geo=OBJ(6656+i*128);
        cid(app,0x8d9);w64(entry+0xf,0);w64(app+0xf,0);w64(app+0x1f,1);w64(app+0x27,1);
        cid(geo,0xa99);ref(geos+0xf+4*i,geo);wd(geo+7,v.rect[i].w);wd(geo+0xf,v.rect[i].h);wd(geo+0x17,v.rect[i].x);wd(geo+0x1f,v.rect[i].y);
        for(unsigned k=0;k<4;k++){
            uintptr_t r=OBJ(7000+(i*4+k)*96),val=OBJ(8000+(i*4+k)*96);
            cid(val,0x3e);ref(anim+0x23+4*k,r);ref(r+0x13,val);wd(val+7,k>=2?1:0);
        }
    }
    assert(ld_preview_lattice_publish(&v));ld_preview_motion_track(117,now);now+=3500;
    assert(ld_preview_ui_settled_rx(&c,&v));
    wd(OBJ(8000+4*96)+7,5); /* mini x is still moving */
    ld_preview_motion_render_pre(&w);assert(g_preview_motion_ui&&!g_preview_motion_ui->item[0].valid);
    g_preview_motion_ui=NULL;ld_preview_motion_render_post(&w);assert(ld_preview_motion_is_tracked(117));
    wd(OBJ(8000+4*96)+7,0);now+=250;
    /* Merely preparing a settled frame is not a native submission. */
    ld_preview_motion_render_pre(&w);assert(g_preview_motion_ui&&!g_preview_motion_ui->item[0].valid);
    ld_preview_motion_render_post(&w);assert(ld_preview_motion_is_tracked(117));
    now+=250;
    ld_preview_motion_render_pre(&w);assert(g_preview_motion_ui&&!g_preview_motion_ui->item[0].valid);
    g_preview_motion_ui=NULL;ld_preview_motion_render_post(&w);assert(ld_preview_motion_is_tracked(117));
    ++now;
    ld_preview_motion_render_pre(&w);assert(g_preview_motion_ui&&g_preview_motion_ui->item[0].valid);
    assert(ld_preview_motion_is_tracked(117));g_preview_motion_ui=NULL;ld_preview_motion_render_post(&w);
    assert(!ld_preview_motion_is_tracked(117)&&ld_preview_motion_is_tracked(1));
    return 0;
}
