#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "icon_exterior_clip.h"
static uint64_t xy(int x,int y){return (uint32_t)x|((uint64_t)(uint32_t)y<<32);}
static void wr64(void *p,unsigned off,uint64_t v){memcpy((uint8_t*)p+off,&v,8);}
static void wr32(void *p,unsigned off,uint32_t v){memcpy((uint8_t*)p+off,&v,4);}
static void vector(void *p,unsigned off,void *begin,unsigned bytes){uintptr_t b=(uintptr_t)begin;wr64(p,off,b);wr64(p,off+8,b+bytes);wr64(p,off+16,b+bytes);}
static void coverage(uint8_t *p,struct ld_icon_clip_rect r,uint64_t height){memcpy(p,&r,16);p[0x10]=1;wr64(p,0x18,height);}
static void replay_rec(uint8_t *p,struct ld_icon_clip_rect r,uint32_t depth){memcpy(p+0x108,&r,16);p[0x118]=1;wr32(p,0x11c,depth);wr32(p,0xc4,1);}
static void test_stack(void){
    _Alignas(8) uint8_t canvas[0x190]={0},sub[0x30]={0},cov[0x60]={0},replay[0x240]={0},rec[0x260]={0};
    _Alignas(8) uintptr_t pages[]={ (uintptr_t)rec };
    vector(canvas,0xf8,sub,sizeof sub);vector(sub,0x18,cov,sizeof cov);vector(sub,0,replay,sizeof replay);
    wr64(canvas,0x120,(uintptr_t)pages);wr64(canvas,0x128,(uintptr_t)(pages+1));wr64(canvas,0x138,0);wr64(canvas,0x140,1);
    const struct ld_icon_clip_rect base={0,0,800,600},parent={25,25,775,575},leaf={100,100,267,267};
    coverage(cov,base,0);coverage(cov+0x20,parent,1);coverage(cov+0x40,leaf,2);
    replay_rec(replay,parent,11);replay_rec(replay+0x120,leaf,12);
    const float m[16]={1,0,0,0,0,1,0,0,0,0,1,0,100,100,0,1},rect[4]={0,0,167,167};
    memcpy(rec,m,64);memcpy(rec+0x8c,m,64);memcpy(replay+0x120+0xc8,m,64);memcpy(rec+0x7c,rect,16);rec[0x63]=1;float radii[2]={12,12};memcpy(rec+0x64,radii,8);wr32(rec,0x40,12);wr64(rec,0x48,2);
    struct ld_icon_clip_proof p;
    assert(ld_icon_clip_snapshot(canvas,&p));assert(p.parent.l==25&&p.leaf.r==267);
    /* Child transforms do not retroactively transform an already clipped
     * path. The replay freezes the original pass-local clip transform. */
    float moved[16];memcpy(moved,m,sizeof moved);moved[12]+=20.f;moved[4]=.15f;memcpy(rec,moved,64);
    assert(ld_icon_clip_snapshot(canvas,&p));
    memcpy(replay+0x120+0xc8,moved,64);
    int frozen_reason=0;
    assert(!ld_icon_clip_snapshot_checked(canvas,&p,&frozen_reason)&&frozen_reason==30);
    memcpy(replay+0x120+0xc8,m,64);memcpy(rec,m,64);

    /* The real root has no SaveLayerState, even a zero-origin genuine layer
     * cannot use the root-only proof. Incorrect old 16-byte ABI is rejected. */
    _Alignas(8) uint8_t saved_layer[0x138]={0};
    vector(canvas,0x178,saved_layer,sizeof saved_layer);
    int reason=0;assert(!ld_icon_clip_snapshot_checked(canvas,&p,&reason)&&reason==23);
    vector(canvas,0x178,saved_layer,16);
    assert(!ld_icon_clip_snapshot_checked(canvas,&p,&reason)&&reason==22);
    vector(canvas,0x178,saved_layer,0);assert(ld_icon_clip_snapshot(canvas,&p));
    wr64(replay,8,1);assert(!ld_icon_clip_snapshot(canvas,&p));
    /* A GPU replay is not necessarily nonrectangular. Only a same-frame,
     * native FillRect producer witness can certify this exact replay. */
    struct ld_icon_rect_witness_scope witness={.canvas=canvas};
    struct ld_icon_rect_witness_scope *old_witness=g_ld_icon_rect_witness;
    g_ld_icon_rect_witness=&witness;
    assert(ld_icon_rect_witness_record(&witness,0,replay,parent));
    assert(ld_icon_clip_snapshot(canvas,&p));
    wr64(replay,8,2);assert(!ld_icon_clip_snapshot(canvas,&p));wr64(replay,8,1);
    ld_icon_rect_witness_prune(&witness,0);assert(!ld_icon_clip_snapshot(canvas,&p));
    g_ld_icon_rect_witness=old_witness;wr64(replay,8,0);
    wr32(replay,0xc4,2);assert(!ld_icon_clip_snapshot(canvas,&p));wr32(replay,0xc4,1);
    wr32(replay+0x120,0x11c,11);assert(!ld_icon_clip_snapshot(canvas,&p));wr32(replay+0x120,0x11c,12);
    cov[0x30]=0;assert(!ld_icon_clip_snapshot(canvas,&p));cov[0x30]=1;
    wr64(cov+0x40,0x18,3);assert(!ld_icon_clip_snapshot(canvas,&p));wr64(cov+0x40,0x18,2);
    coverage(cov+0x40,parent,2);assert(!ld_icon_clip_snapshot(canvas,&p));coverage(cov+0x40,leaf,2);
    wr64(canvas,0x128,(uintptr_t)pages);assert(!ld_icon_clip_snapshot(canvas,&p));wr64(canvas,0x128,(uintptr_t)(pages+1));
    assert(ld_icon_clip_snapshot(canvas,&p));
}
/* Nonzero drawer scroll activates a real ShaderMask subpass. Its viewport
 * FillRect can create GPU replay geometry, even though it is a rectangle.
 * The leaf is still an independently proved icon and has ample target room. */
static void test_drawer_nested_viewport(void){
    _Alignas(8) uint8_t canvas[0x190]={0},sub[0x60]={0},root_cov[0x20]={0},cov[0x60]={0},replay[0x240]={0},rec[0x260]={0},origin[0x138]={0};
    uintptr_t pages[]={(uintptr_t)rec};
    const struct ld_icon_clip_rect root={0,0,800,600},base={20,30,780,570},viewport={100,30,780,570},leaf={200,200,367,367};
    vector(canvas,0xf8,sub,sizeof sub);vector(canvas,0x178,origin,sizeof origin);
    float oxoy[2]={20,30};memcpy(origin+0x128,oxoy,8);
    vector(sub,0x18,root_cov,sizeof root_cov);coverage(root_cov,root,0);
    vector(sub+0x30,0x18,cov,sizeof cov);vector(sub+0x30,0,replay,sizeof replay);
    coverage(cov,base,0);coverage(cov+0x20,viewport,1);coverage(cov+0x40,leaf,2);
    replay_rec(replay,viewport,20);replay_rec(replay+0x120,leaf,21);wr64(replay,8,1);
    vector(canvas,0x120,pages,sizeof pages);wr64(canvas,0x140,1);
    const float m[16]={1,0,0,0,0,1,0,0,0,0,1,0,200,200,0,1},rect[4]={0,0,167,167},radii[2]={12,12};
    float frozen[16];memcpy(frozen,m,64);frozen[12]-=20;frozen[13]-=30;
    memcpy(rec,m,64);memcpy(rec+0x8c,m,64);memcpy(replay+0x120+0xc8,frozen,64);
    memcpy(rec+0x7c,rect,16);rec[0x63]=1;memcpy(rec+0x64,radii,8);wr32(rec,0x40,21);wr64(rec,0x48,2);
    struct ld_icon_clip_proof proof;int reason=0;
    struct ld_icon_rect_witness_scope witness={.canvas=canvas,.nested_ready=1};
    struct ld_icon_rect_witness_scope *old=g_ld_icon_rect_witness;g_ld_icon_rect_witness=&witness;
    assert(!ld_icon_clip_snapshot_depth_checked(canvas,2,&proof,&reason)&&reason==33);
    /* Same actual root/viewport proof, now witnessed at depth 1, not root. */
    assert(ld_icon_rect_witness_record_depth(&witness,1,0,replay,viewport));
    assert(ld_icon_clip_snapshot_depth_checked(canvas,2,&proof,&reason));
    uint64_t lt=0,rb=0;
    assert(ld_icon_clip_scissor_checked(&proof,frozen,0,0,167,167,167,167,24,760,540,xy(180,170),xy(347,337),&lt,&rb,&reason));
    assert(lt==xy(156,146)&&rb==xy(371,361));
    /* A new mask at exactly the same allocator address must not inherit its
     * predecessor's tag, even when every replay byte was reused. */
    ld_icon_rect_witness_invalidate_from(&witness,1);
    assert(!ld_icon_clip_snapshot_depth_checked(canvas,2,&proof,&reason)&&reason==33);
    assert(ld_icon_rect_witness_record_depth(&witness,1,0,replay,viewport));
    struct ld_icon_clip_rect outer;uint64_t height;
    /* Same mask viewport now serves as an ancestor of a real child pass. */
    assert(ld_icon_clip_outer(canvas,1,sub+0x30,0,&outer,&height));
    wr64(replay,8,2);assert(!ld_icon_clip_snapshot_depth_checked(canvas,2,&proof,&reason));wr64(replay,8,1);
    ld_icon_rect_witness_prune_depth(&witness,1,0);
    assert(!ld_icon_clip_snapshot_depth_checked(canvas,2,&proof,&reason));
    /* Mismatching depth and an unproven nonrectangular replay never admit. */
    assert(ld_icon_rect_witness_record_depth(&witness,0,0,replay,viewport));
    assert(!ld_icon_clip_snapshot_depth_checked(canvas,2,&proof,&reason));
    g_ld_icon_rect_witness=old;
}
/* Stock Vulkan root transforms include all proper quarter turns. A rotated
 * dp clip and pass-local identity entity must agree on all four physical
 * corners; alternatively the draw itself can carry the same transform. */
static void test_proper_quarter_turns(void){
    const float lin[4][4]={{1,0,0,1},{0,1,-1,0},{-1,0,0,-1},{0,-1,1,0}};
    const float box[4]={0,0,61,61};
    const float physical[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    for(unsigned q=0;q<4;q++){
        struct ld_icon_clip_proof p={.base={0,0,800,600},.parent={10,10,790,590},.leaf={100,100,222,222}};
        memcpy(p.clip,box,sizeof box);
        float sx=2;
        p.matrix[0]=sx*lin[q][0];p.matrix[1]=sx*lin[q][1];
        p.matrix[4]=sx*lin[q][2];p.matrix[5]=sx*lin[q][3];p.matrix[10]=p.matrix[15]=1;
        p.matrix[12]=(q==1||q==2)?222:100;p.matrix[13]=(q==2||q==3)?222:100;
        uint64_t lt=0,rb=0;
        assert(ld_icon_clip_scissor(&p,physical,100,100,122,122,122,122,20,800,600,xy(100,100),xy(222,222),&lt,&rb));
        assert(lt==xy(80,80)&&rb==xy(242,242));
        assert(ld_icon_clip_scissor(&p,p.matrix,0,0,61,61,122,122,20,800,600,xy(100,100),xy(222,222),&lt,&rb));
        assert(lt==xy(80,80)&&rb==xy(242,242));
        p.matrix[0]=-p.matrix[0];p.matrix[1]=-p.matrix[1];
        assert(!ld_icon_affine(p.matrix)); /* reflection is not a proper rotation */
    }
}
static void test_inherited_save_depth(void){
    _Alignas(8) uint8_t canvas[0x190]={0},sub[0x30]={0},cov[0x40]={0},replay[0x120]={0},records[0x260*2]={0};
    uintptr_t pages[]={(uintptr_t)records};vector(canvas,0xf8,sub,sizeof sub);vector(sub,0x18,cov,sizeof cov);vector(sub,0,replay,sizeof replay);
    wr64(canvas,0x120,(uintptr_t)pages);wr64(canvas,0x128,(uintptr_t)(pages+1));wr64(canvas,0x140,2);
    struct ld_icon_clip_rect base={0,0,800,600},leaf={100,100,267,267};coverage(cov,base,0);coverage(cov+0x20,leaf,1);replay_rec(replay,leaf,7);
    float m[16]={1,0,0,0,0,1,0,0,0,0,1,0,100,100,0,1},rect[4]={0,0,167,167},radii[2]={12,12};
    memcpy(records,m,64);memcpy(records+0x8c,m,64);memcpy(replay+0xc8,m,64);memcpy(records+0x7c,rect,16);records[0x63]=1;memcpy(records+0x64,radii,8);wr32(records,0x40,7);wr64(records,0x48,1);
    /* SaveLayer elision becomes Save: clip and logical height inherited,
     * but native stencil draw depth is recomputed in the new frame. */
    memcpy(records+0x260,records,0x260);wr32(records+0x260,0x40,11);
    struct ld_icon_clip_proof p;assert(ld_icon_clip_snapshot(canvas,&p));
    wr32(records,0x40,8);assert(!ld_icon_clip_snapshot(canvas,&p));wr32(records,0x40,7);
    wr64(records,0x48,0);assert(!ld_icon_clip_snapshot(canvas,&p));wr64(records,0x48,1);
    rect[2]=166;memcpy(records+0x7c,rect,16);assert(!ld_icon_clip_snapshot(canvas,&p));
}
/* Actual CI267 PID3487 stage46 and stage42. The raw body and clip
 * agree, but screen-edge clipping must not turn off the entire halo. */
static void test_actual_screen_edge(void){
    const float s=2.8687f, x=26.8f,y=24.92f,w=58.07f,h=58.07f,pad=37.65f;
    struct ld_icon_clip_proof p={.base={0,0,1880,3008},.parent={0,0,1880,3008},
        .clip={x,y,x+w,y+h},.matrix={-s,0,0,0,0,-s,0,0,0,0,1,0,1926.29f,972.38f,0,1}};
    uint64_t lt=0,rb=0;int reason=0;
    assert(ld_icon_bounds(p.matrix,x,y,x+w,y+h,&p.leaf));
    assert(ld_icon_clip_scissor_checked(&p,p.matrix,x,y,w,h,s*w,s*h,pad,1880,3008,xy(1682,734),xy(1850,901),&lt,&rb,&reason));
    assert(lt==xy(1645,696)&&rb==xy(1880,939));
    p.matrix[12]=2034.60f;
    assert(ld_icon_bounds(p.matrix,x,y,x+w,y+h,&p.leaf));p.leaf.r=1880;
    assert(ld_icon_clip_scissor_checked(&p,p.matrix,x,y,w,h,s*w,s*h,pad,1880,3008,xy(1791,734),xy(1880,901),&lt,&rb,&reason));
    assert(lt==xy(1753,696)&&rb==xy(1880,939));
    /* Different raw extent hidden behind the same edge is not the same leaf. */
    assert(!ld_icon_clip_scissor(&p,p.matrix,x-4,y,w+4,h,s*(w+4),s*h,pad,1880,3008,xy(1791,734),xy(1880,901),&lt,&rb));
    assert(!ld_icon_clip_scissor(&p,p.matrix,x,y,w,h,s*w,s*h,pad,1880,3008,xy(1790,734),xy(1880,901),&lt,&rb));
    /* Fractional parent whose outward old scissor cannot be preserved:
     * refuse instead of shrinking native pixels or drawing beyond parent. */
    p.parent.r=p.leaf.r=1879.4f;
    assert(!ld_icon_clip_scissor(&p,p.matrix,x,y,w,h,s*w,s*h,pad,1880,3008,xy(1791,734),xy(1880,901),&lt,&rb));
}
/* PID6399 CI268 stage29: zero x/y perspective, homogeneous
 * constant w=.9999 during animated quarter-turn. Native coverage divides
 * by w, so the actual projected body and padded scissor must too. */
static void test_constant_homogeneous_animation(void){
    const float s=2.8666f,x=26.8f,y=27.05f,w=58.07f,pad=37.65f;
    uint64_t lt=0,rb=0;int reason=0;
    struct ld_icon_clip_proof p={.base={0,0,1880,3008},.parent={0,0,1880,3008},
        .leaf={1226.8142f,620.4037f,1393.2943f,786.8838f},
        .clip={x,y,x+w,y+w},.matrix={0,-s,0,0,s,0,0,0,0,0,1,0,1149.15f,863.63f,0,.9999f}};
    struct ld_icon_clip_rect body;
    assert(ld_icon_bounds(p.matrix,x,y,x+w,y+w,&body));
    assert(ld_icon_rect_equal(body,p.leaf,.002f));
    assert(ld_icon_clip_scissor_checked(&p,p.matrix,x,y,w,w,s*w,s*w,pad,1880,3008,xy(1226,620),xy(1394,787),&lt,&rb,&reason));
    assert(lt==xy(1189,582)&&rb==xy(1431,825));
    p.matrix[3]=1e-7f;assert(!ld_icon_affine(p.matrix));p.matrix[3]=0;
    p.matrix[15]=0;assert(!ld_icon_affine(p.matrix));
    p.matrix[15]=-1;assert(!ld_icon_affine(p.matrix));
    p.matrix[15]=.9f;assert(!ld_icon_affine(p.matrix));
}
static void test_small_folder_fits_scissor(void){
    const float s=2.8125f,x=0.f,y=0.f,w=58.07f,h=58.07f,pad=32.f;
    float m[16]={s,0,0,0, 0,s,0,0, 0,0,1,0, 300.f,400.f,0,1};
    /* Full-screen scissor easily contains expanded [268..496, 368..596]. */
    assert(ld_icon_clip_fits_current_scissor(m,x,y,w,h,s*w,s*h,pad,1880,3008,xy(0,0),xy(1880,3008)));
    /* Tight scissor matching only the body [300..464, 400..564] must reject. */
    assert(!ld_icon_clip_fits_current_scissor(m,x,y,w,h,s*w,s*h,pad,1880,3008,xy(300,400),xy(464,564)));
    /* Near screen edge: expanded.l < 0 crops to target [0..], still fits full-screen scissor. */
    m[12]=10.f;
    assert(ld_icon_clip_fits_current_scissor(m,x,y,w,h,s*w,s*h,pad,1880,3008,xy(0,0),xy(1880,3008)));
    /* Scissor exceeding target bounds must reject. */
    assert(!ld_icon_clip_fits_current_scissor(m,x,y,w,h,s*w,s*h,pad,1880,3008,xy(0,0),xy(1881,3008)));
    /* Non-affine matrix must reject. */
    m[3]=0.01f;
    assert(!ld_icon_clip_fits_current_scissor(m,x,y,w,h,s*w,s*h,pad,1880,3008,xy(0,0),xy(1880,3008)));
}
int main(void){
    struct ld_icon_clip_proof p={.base={100,200,900,800},.parent={100,200,900,800},.leaf={200,300,366.6f,466.6f},.ox=100,.oy=200,.clip={0,0,61,61},.matrix={166.6f/61,0,0,0,0,166.6f/61,0,0,0,0,1,0,200,300,0,1}};
    float m[16];memcpy(m,p.matrix,sizeof m);m[12]-=p.ox;m[13]-=p.oy;
    uint64_t lt=0,rb=0;
    assert(ld_icon_clip_scissor(&p,m,0,0,61,61,166.6f,166.6f,30,800,600,xy(100,100),xy(267,267),&lt,&rb));
    assert(lt==xy(70,70)&&rb==xy(297,297));
    assert(!ld_icon_clip_scissor(&p,m,0,0,61,61,166.6f,166.6f,30,800,600,xy(99,100),xy(267,267),&lt,&rb));
    p.parent.l=180;assert(ld_icon_clip_scissor(&p,m,0,0,61,61,166.6f,166.6f,30,800,600,xy(100,100),xy(267,267),&lt,&rb));assert(lt==xy(80,70)&&rb==xy(297,297));p.parent.l=100;
    m[12]+=5;assert(!ld_icon_clip_scissor(&p,m,0,0,61,61,166.6f,166.6f,30,800,600,xy(100,100),xy(267,267),&lt,&rb));m[12]-=5;
    m[3]=.03;assert(!ld_icon_clip_scissor(&p,m,0,0,61,61,166.6f,166.6f,30,800,600,xy(100,100),xy(267,267),&lt,&rb));m[3]=0;
    assert(ld_icon_clip_scissor(&p,m,0,0,61,61,166.6f,166.6f,200,800,600,xy(100,100),xy(267,267),&lt,&rb));assert(lt==xy(0,0)&&rb==xy(467,467));
    const float physical[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    assert(ld_icon_clip_scissor(&p,physical,100,100,166.6f,166.6f,166.6f,166.6f,30,800,600,xy(100,100),xy(267,267),&lt,&rb));
    assert(lt==xy(70,70)&&rb==xy(297,297));
    m[1]=.5;assert(!ld_icon_clip_scissor(&p,m,0,0,61,61,166.6f,166.6f,30,800,600,xy(100,100),xy(267,267),&lt,&rb));
    test_actual_screen_edge();
    test_constant_homogeneous_animation();
    test_proper_quarter_turns();
    test_stack();
    test_drawer_nested_viewport();
    test_inherited_save_depth();
    test_small_folder_fits_scissor();
    puts("PASS icon exact local clip admission and scoped padded bounds");
}
