#include <assert.h>
#include <stdio.h>
#include "workspace_motion_scene.h"
#include "workspace_motion_reader.h"
#include "icon_background_owner.h"
#include "preview_owner_table.h"
#define BASE UINT64_C(0x100000000)
#define OBJ(off) (BASE+(off)+1)
static unsigned char mem[32768];
static int rd(uintptr_t p,void*out,size_t n){
    if(p<BASE||p-BASE>sizeof mem||n>sizeof mem-(p-BASE))return 0;
    memcpy(out,mem+p-BASE,n);return 1;
}
static void w32(uintptr_t p,uint32_t v){memcpy(mem+p-BASE,&v,4);}
static void w64(uintptr_t p,uint64_t v){memcpy(mem+p-BASE,&v,8);}
static void wd(uintptr_t p,double v){memcpy(mem+p-BASE,&v,8);}
static void cid(uintptr_t p,unsigned c){w32(p-1,c<<12);}
static void ref(uintptr_t p,uintptr_t q){w32(p,(uint32_t)q);}
static const struct ld_preview_heap h={.base=BASE,.null_obj=OBJ(0),.read=rd};
static void test_phase(void){
    uintptr_t fields=BASE+0x200,ws=OBJ(0x5600),laptop=OBJ(0x5800),rx=OBJ(0x5900),pc=OBJ(0x5a00),
        positions=OBJ(0x5b00),pos=OBJ(0x5c00),notify=OBJ(0x5d00),px=OBJ(0x5e00),vp=OBJ(0x5e40),lo=OBJ(0x5e80),hi=OBJ(0x5ec0);
    cid(ws,0x990);cid(laptop,0x991);cid(rx,0x992);cid(positions,0x5a);cid(pos,0x1af1);cid(notify,0x1afe);
    cid(px,0x3e);cid(vp,0x3e);cid(lo,0x3e);cid(hi,0x3e);
    w64(fields+0x3200,ws);w64(fields+0x4ca0,laptop);ref(ws+0x2f,laptop);ref(laptop+0x2b,rx);
    ref(rx+0x13,h.null_obj+48);ref(ws+0x2b,pc);ref(pc+0x3b,positions);w32(positions+0xb,2);ref(positions+0xf,pos);
    ref(pos+0x63,notify);ref(notify+0x27,h.null_obj+32);
    ref(pos+0x3f,px);ref(pos+0x43,vp);ref(pos+0x2f,lo);ref(pos+0x33,hi);
    wd(px+7,1024);wd(vp+7,2048);wd(pos+0x87,1);wd(lo+7,0);wd(hi+7,4096);
    assert(ld_workspace_motion_read(&h,fields)==1);
    wd(px+7,2048);assert(ld_workspace_motion_read(&h,fields)==0);
    wd(px+7,-3);assert(ld_workspace_motion_read(&h,fields)==1);
    ref(notify+0x27,h.null_obj+48);assert(ld_workspace_motion_read(&h,fields)==0);
    w32(positions+0xb,0);assert(ld_workspace_motion_read(&h,fields)==-1);
    w32(positions+0xb,4);assert(ld_workspace_motion_read(&h,fields)==-1);
    w32(positions+0xb,2);ref(rx+0x13,h.null_obj+32);assert(ld_workspace_motion_read(&h,fields)==-1);
    ref(rx+0x13,h.null_obj+48);w64(fields+0x3200,h.null_obj);assert(ld_workspace_motion_read(&h,fields)==-1);
    w64(fields+0x3200,ws);ref(ws+0x2f,h.null_obj);assert(ld_workspace_motion_read(&h,fields)==-1);
}
static void test_transport(void){
    ld_workspace_motion_publish_enabled(1);
    g_workspace_motion_pending=1;ld_workspace_motion_submit(0x1000,0x2000,0,1);
    g_workspace_motion_pending=0;ld_workspace_motion_submit(0x3000,0x4000,0,1);
    assert(ld_workspace_motion_consume(0x1000,0x2000,0,0)==-1);
    assert(ld_workspace_motion_consume(0x1000,0x2000,0,1)==1);
    assert(ld_workspace_motion_consume(0x3000,0x4000,0,1)==0);
    assert(ld_workspace_motion_consume(0x1000,0x2000,0,1)==-1);
    g_workspace_motion_pending=1;ld_workspace_motion_submit(0x1000,0x2000,0,1);
    ld_workspace_motion_submit(0x1000,0x2000,0,1); /* address reuse, no UI token */
    assert(ld_workspace_motion_consume(0x1000,0x2000,0,1)==-1);
    g_workspace_motion_pending=1;ld_workspace_motion_submit(0x1000,0x2000,3,1);
    assert(ld_workspace_motion_consume(0x1000,0x2000,4,1)==-1);
    assert(ld_workspace_motion_consume(0x1000,0x2000,3,1)==-1);
    g_workspace_motion_pending=1;ld_workspace_motion_submit(0x1000,0x2000,3,0);
    ld_workspace_motion_submit(0x1000,0x2000,3,1);assert(ld_workspace_motion_consume(0x1000,0x2000,3,1)==-1);
    g_workspace_motion_pending=1;ld_workspace_motion_submit(0x1000,0x2000,3,1);
    ld_workspace_motion_publish_enabled(0);ld_workspace_motion_publish_enabled(1);
    assert(ld_workspace_motion_consume(0x1000,0x2000,3,1)==-1);
    g_workspace_motion_paint=0;assert(ld_workspace_motion_paint_phase()==0&&!ld_workspace_motion_paint_active());
    g_workspace_motion_paint=1;assert(ld_workspace_motion_paint_active());g_workspace_motion_paint=-1;
}
static void make_obx(uintptr_t widget,uintptr_t closure,uintptr_t fn,uintptr_t ctx,uint64_t code,unsigned count){
    cid(widget,0x25cb);cid(closure,0x39);cid(ctx,0x1d);ref(widget+0xb,closure);
    ref(closure+0x13,fn);ref(closure+0x17,ctx);w64(closure+0x1f,code);w64(fn+7,code);w32(ctx+7,count);
}
static void test_owner(void){
    uintptr_t branch=OBJ(0x100),bw=OBJ(0x200),bc=OBJ(0x300),bctx=OBJ(0x400),bfn=OBJ(0x500),
      item=OBJ(0x600),owner=OBJ(0x700),ctrl=OBJ(0x800),ce=OBJ(0x900),cw=OBJ(0xa00),cc=OBJ(0xb00),cctx=OBJ(0xc00),
      cfn=OBJ(0xd00),cell_e=OBJ(0xe00),cell_w=OBJ(0xf00),we=OBJ(0x1000),ww=OBJ(0x1100),wc=OBJ(0x1200),
      wctx=OBJ(0x1300),ws_e=OBJ(0x1400),ws_w=OBJ(0x1500),ws=OBJ(0x1600),fns[]={OBJ(0x1700),OBJ(0x1800),OBJ(0x1900)};
    make_obx(bw,bc,bfn,bctx,0x811000,1);ref(branch+0x17,bw);ref(bctx+0xf,owner);ref(owner+0x2b,ctrl);ref(ctrl+0x15b,item);w64(item+0x47,(uint64_t)-100);
    make_obx(cw,cc,cfn,cctx,0x812000,3);ref(ce+0x17,cw);ref(cctx+0xf,cell_w);ref(cctx+0x13,ws);
    make_obx(ww,wc,fns[1],wctx,0x813000,4);ref(we+0x17,ww);ref(wctx+0xf,ws_w);
    ref(cell_e+0x17,cell_w);ref(ws_e+0x17,ws_w);
    ref(branch+7,ce);ref(ce+7,cell_e);ref(cell_e+7,we);ref(we+7,ws_e);
    assert(ld_icon_bg_workspace_witness(&h,branch,0x811000,ws,cfn,fns));
    w64(item+0x47,(uint64_t)-101);assert(!ld_icon_bg_workspace_witness(&h,branch,0x811000,ws,cfn,fns));w64(item+0x47,(uint64_t)-100);
    ref(ce+7,we);assert(!ld_icon_bg_workspace_witness(&h,branch,0x811000,ws,cfn,fns));ref(ce+7,cell_e);
    ref(cctx+0x13,ws_w);assert(!ld_icon_bg_workspace_witness(&h,branch,0x811000,ws,cfn,fns));ref(cctx+0x13,ws);
    ref(we+7,h.null_obj);assert(!ld_icon_bg_workspace_witness(&h,branch,0x811000,ws,cfn,fns));ref(we+7,ws_e);
    ref(cc+0x13,fns[0]);assert(!ld_icon_bg_workspace_witness(&h,branch,0x811000,ws,cfn,fns));
    uintptr_t a=0x4000,b=0x5000;
    ld_icon_bg_owner_mark_scope(a,1,3);assert(ld_icon_bg_owner_workspace(a)&&ld_icon_bg_owner_get(a)==1&&!ld_icon_bg_owner_drawer(a));
    ld_icon_bg_owner_copy(a,b);assert(ld_icon_bg_owner_workspace(b));ld_icon_bg_owner_mark_scope(a,1,0);assert(!ld_icon_bg_owner_workspace(a)&&ld_icon_bg_owner_get(a)==1);
    ld_icon_bg_owner_erase(b);assert(!ld_icon_bg_owner_workspace(b));
}
int main(void){test_phase();test_transport();test_owner();puts("PASS exact ordinary workspace phase, one-shot scene and positive ancestry");}
