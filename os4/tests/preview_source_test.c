#include "preview_source.h"
#include "icon_background_owner.h"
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

/* The actual CI257 folder capacities were 9+4 and 3+4 strategy slots.
 * Synthetic rect positions serve only to exercise both ABI-correct shapes
 * and actual observed parent dimensions, not to reconstruct device geometry. */
static void test_shape(unsigned large,unsigned cols,double width,double height,unsigned sx,unsigned sy){
    memset(mem,0,sizeof mem);
    const struct ld_preview_heap h={BASE,OBJ(32),rd,7,0xf,0x1f,0x27};
    uintptr_t ctrl=OBJ(256),model=OBJ(768),strat=OBJ(1024),rx=OBJ(1536);
    uintptr_t list=OBJ(1792),geo=OBJ(2048),copy=OBJ(2304),la=OBJ(6000),ga=OBJ(6200),ca=OBJ(6400);
    unsigned count=large+4;
    ref(ctrl+0x83,model);w64(model+7,123);w64(model+0x1f,sx);w64(model+0x27,sy);
    ref(ctrl+0x1a3,strat);ref(ctrl+0x163,rx);ref(rx+0xf,list);
    wd(strat+0xf,width);wd(strat+0x17,height);wd(strat+0x37,26.8);wd(strat+0x2f,27.325);
    ref(strat+0x4b,geo);
    w32(list-1,0x5c21c);w32(geo-1,0x5c21c);w32(copy-1,0x5c21c);
    w32(la-1,0x5a41c);w32(ga-1,0x5a41c);w32(ca-1,0x5a41c);
    ref(list+0xf,la);ref(geo+0xf,ga);ref(copy+0xf,ca);
    w32(list+0xb,count*2);w32(geo+0xb,count*2);w32(copy+0xb,count*2);
    w32(la+0xb,(count|1u)*2);w32(ga+0xb,(count|1u)*2);w32(ca+0xb,(count|1u)*2);
    for(unsigned i=0;i<count;i++){
        uintptr_t e=OBJ(8192+i*80),m=OBJ(9984+i*96),r=OBJ(12032+i*64);
        ref(la+0xf+i*4,e);ref(ca+0xf+i*4,e);ref(ga+0xf+i*4,r);
        cid(e,0xa9e);cid(r,0xa99);cid(m,0x8d9);
        w64(e+0xf,0);ref(e+0x1f,m);w64(m+7,200+i);w64(m+0xf,0);w64(m+0x1f,1);w64(m+0x27,1);
        int slim=sx==1||sy==1;
        double body=slim?40:50,mini=slim?16:20,pitch=slim?55:70,mini_pitch=slim?18:22;
        double w=i<large?body:mini, x=36.8+(i%cols)*pitch,y=37.325+(i/cols)*pitch;
        if(i>=large){unsigned k=i-large;x=36.8+(large%cols)*pitch+(k&1)*mini_pitch;y=37.325+(large/cols)*pitch+(k>>1)*mini_pitch;}
        wd(r+7,w);wd(r+0xf,w);wd(r+0x17,x);wd(r+0x1f,y);
    }
    struct ld_preview_view v;struct ld_preview_lattice l;
    struct ld_preview_parse_probe probe;
    assert(ld_preview_source_page_checked(&h,ctrl,copy,&v,&probe));
    assert(probe.stage==LD_PREVIEW_PARSE_DONE&&probe.live.backing_cid==0x5a&&probe.copy.backing_cid==0x5a&&probe.geo.backing_cid==0x5a);
    assert(ld_preview_encode(&v,1,(float)width,(float)height,&l)&&l.mask==ld_preview_bits(large));
    unsigned expect_cols=cols<large?cols:large,expect_rows=(large+cols-1)/cols;
    assert(l.dims==(expect_cols|(expect_rows<<8)));
    if(sx==1||sy==1){
        v.direction=1;
        struct ld_preview_mini m;
        assert(ld_preview_encode_mini(&v,&m,NULL)&&m.mask==15);
        assert(ld_preview_groups_disjoint(&l,&m,v.fw,v.fh));
        uint32_t packed[8];assert(ld_preview_pack_compact(&l,&m,packed));
        /* Every accepted singleton axis must be mirrored by the same native
         * one-cell lattice, including the RTL transformation. */
        struct ld_preview_lattice rtl;
        assert(ld_preview_encode(&v,2,(float)width,(float)height,&rtl));
        assert(rtl.dims==l.dims&&rtl.mask==l.mask);
        v.actual_build=1;assert(ld_preview_lattice_publish(&v));
        assert(ld_preview_lattice_size_candidate(width,height));
        w64(model+0x1f,1);w64(model+0x27,1);
        assert(!ld_preview_source_page_checked(&h,ctrl,copy,&v,&probe));
        w64(model+0x1f,sx);w64(model+0x27,sy);
        /* CI285 briefly exposed seven live children and six slot rects
         * during resize. Unknown geometry must never become a valid grid. */
        w32(geo+0xb,(count-1)*2);
        assert(!ld_preview_source_page_checked(&h,ctrl,copy,&v,&probe)&&probe.stage==LD_PREVIEW_PARSE_GEO_LENGTH);
        w32(geo+0xb,count*2);
    }
    w32(la-1,0x5921c); /* previous VM assumption, must not be admitted */
    assert(!ld_preview_source_page_checked(&h,ctrl,copy,&v,&probe)&&probe.stage==LD_PREVIEW_PARSE_LIVE_LIST&&probe.live.backing_cid==0x59);
    w32(la-1,0x5a41c);
    /* fixed, non-growable actual 0x5a array is also legal. */
    w32(ca+0xb,count*2);
    assert(ld_preview_source_page_checked(&h,ctrl,ca,&v,&probe));
    assert(probe.copy.cid==0x5a&&probe.copy.backing_cid==0);
}

static void test_icon_background_owner(void){
    memset(mem,0,sizeof mem);
    struct ld_preview_heap h={BASE,OBJ(32),rd,7,0xf,0x1f,0x27};
    uintptr_t glass=OBJ(100),state=OBJ(200),glass_w=OBJ(300),obx=OBJ(400),obx_w=OBJ(500),closure=OBJ(600),
        clip=OBJ(700),clip_w=OBJ(800),clip_render=OBJ(900),outer=OBJ(1000),outer_w=OBJ(1100),
        sized=OBJ(1200),sized_w=OBJ(1300),branch=OBJ(1400),branch_w=OBJ(1500),stack=OBJ(1600),stack_w=OBJ(1700),
        list=OBJ(1800),arr=OBJ(1900),sibling=OBJ(2000),outer_closure=OBJ(2100);
    uintptr_t entry=0x7123456780,outer_entry=0x7123456790;
    struct ld_icon_bg_probe probe={0};
    cid(glass_w,0x2486);ref(glass+0x17,glass_w);ref(glass+0x3f,state);ref(state+0xb,glass_w);ref(state+0xf,glass);
    ref(glass+7,obx);ref(obx+0x17,obx_w);cid(obx_w,0x25cb);ref(obx_w+0xb,closure);cid(closure,0x39);w64(closure+0x1f,entry);
    ref(obx+7,clip);ref(clip+0x17,clip_w);cid(clip_w,0x21d9);ref(clip_w+0xb,obx_w);ref(clip+0x3b,clip_render);cid(clip_render,0x17f8);
    ref(clip+7,outer);ref(outer+0x17,outer_w);cid(outer_w,0x2485);
    ref(outer+7,sized);ref(sized+0x17,sized_w);cid(sized_w,0x21c9);ref(sized_w+0xb,outer_w);
    ref(sized+7,branch);ref(branch+0x17,branch_w);cid(branch_w,0x25cb);ref(branch_w+0xb,outer_closure);cid(outer_closure,0x39);w64(outer_closure+0x1f,outer_entry);
    ref(branch+7,stack);ref(stack+0x17,stack_w);cid(stack_w,0x2135);ref(stack_w+0xb,list);
    cid(list,0x5c);ref(list+0xf,arr);w32(list+0xb,4);cid(arr,0x5a);w32(arr+0xb,4);ref(arr+0xf,branch_w);ref(arr+0x13,sibling);
    assert(ld_icon_bg_witness_checked(&h,glass,entry,outer_entry,0,&probe));
    assert(!ld_icon_bg_witness_checked(&h,glass,entry+4,outer_entry,0,&probe));
    ref(clip_w+0xb,sibling);assert(!ld_icon_bg_witness_checked(&h,glass,entry,outer_entry,0,&probe));ref(clip_w+0xb,obx_w);
    ref(arr+0xf,sibling);ref(arr+0x13,branch_w);assert(!ld_icon_bg_witness_checked(&h,glass,entry,outer_entry,0,&probe));
    ref(arr+0xf,branch_w);ref(arr+0x13,sibling);assert(ld_icon_bg_witness_checked(&h,glass,entry,outer_entry,0,&probe));
    /* Actual CI264 patched factory returns GlassWidget straight into ClipRRect.
     * Must never accept this lane from geometry or a merely installed flag. */
    ref(glass+7,clip);ref(clip_w+0xb,glass_w);
    assert(!ld_icon_bg_witness_checked(&h,glass,entry,outer_entry,0,&probe));
    assert(probe.stage==LD_ICON_BG_DIRECT_NOT_VERIFIED);
    assert(ld_icon_bg_witness_checked(&h,glass,entry,outer_entry,1,&probe)&&probe.direct);
    w64(outer_closure+0x1f,outer_entry+4);
    assert(!ld_icon_bg_witness_checked(&h,glass,entry,outer_entry,1,&probe)&&probe.stage==LD_ICON_BG_STACK);
    w64(outer_closure+0x1f,outer_entry);
    ref(arr+0xf,sibling);ref(arr+0x13,branch_w);
    assert(!ld_icon_bg_witness_checked(&h,glass,entry,outer_entry,1,&probe));
    ref(arr+0xf,branch_w);ref(arr+0x13,sibling);
    assert(ld_icon_bg_witness_checked(&h,glass,entry,outer_entry,1,&probe));
    ref(state+0xf,outer);assert(!ld_icon_bg_witness_checked(&h,glass,entry,outer_entry,1,&probe));
    uint32_t a[9]={0x91402764u,0xf947a884u,0x97e6721eu,0xf81f83a0u,0x14000005u,0xd503201fu,0xd503201fu,0xd503201fu,0xd503201fu};
    uint32_t bb[9]={0x91402764u,0xf947a884u,0x97f24423u,0xf81f83a0u,0x14000005u,0xd503201fu,0xd503201fu,0xd503201fu,0xd503201fu};
    assert(ld_icon_bg_patch_words_ok(1,a,bb));assert(!ld_icon_bg_patch_words_ok(0,a,bb));
    bb[2]^=1u;assert(!ld_icon_bg_patch_words_ok(1,a,bb));bb[2]^=1u;
    a[8]^=1u;assert(!ld_icon_bg_patch_words_ok(1,a,bb));
    assert(ld_icon_bg_size_candidate(58,58,166));assert(ld_icon_bg_size_candidate(166,166,166));
    assert(!ld_icon_bg_size_candidate(370,370,166));assert(ld_icon_bg_size_candidate(370,370,0));
}

/* Stock DebugCreator attaches to the actual current BackdropFilter render
 * object, not its recipe or a retained native address. A current matching
 * creator can be reused without another Dart allocation. */
static void test_small_folder_witness(void){
    memset(mem,0,sizeof mem);
    const struct ld_preview_heap h={BASE,OBJ(32),rd,7,0xf,0x1f,0x27};
    uintptr_t glass=OBJ(100),gw=OBJ(200),parent_el=OBJ(300),state=OBJ(400),
        parent=OBJ(500),ctrl=OBJ(700),model=OBJ(1000);
    cid(gw,0x2486);cid(state,0x1f54);
    ref(glass+0x17,gw);ref(glass+7,parent_el);
    ref(parent_el+0x3f,state);ref(parent_el+0x17,parent);
    ref(state+0xf,parent_el);ref(state+0xb,parent);
    ref(parent+0x13,ctrl);w64(parent+0xb,42);
    ref(ctrl+0x83,model);w64(model+7,42);w64(model+0x1f,1);w64(model+0x27,1);
    assert(ld_small_folder_bg_witness(&h,glass));
    struct ld_icon_bg_probe probe={0};probe.small_folder=1;
    assert(ld_icon_bg_probe_scope(&probe)==3);
    /* Large folders (2x2, 2x1, 1x2) must never match small folder witness. */
    w64(model+0x1f,2);w64(model+0x27,2);assert(!ld_small_folder_bg_witness(&h,glass));
    w64(model+0x1f,2);w64(model+0x27,1);assert(!ld_small_folder_bg_witness(&h,glass));
    w64(model+0x1f,1);w64(model+0x27,2);assert(!ld_small_folder_bg_witness(&h,glass));
    w64(model+0x1f,1);w64(model+0x27,1);assert(ld_small_folder_bg_witness(&h,glass));
    /* Mismatched widget id, wrong state/widget cid, or broken back-pointer. */
    w64(parent+0xb,43);assert(!ld_small_folder_bg_witness(&h,glass));w64(parent+0xb,42);
    cid(state,0x1f55);assert(!ld_small_folder_bg_witness(&h,glass));cid(state,0x1f54);
    cid(gw,0x2485);assert(!ld_small_folder_bg_witness(&h,glass));cid(gw,0x2486);
    ref(state+0xf,glass);assert(!ld_small_folder_bg_witness(&h,glass));ref(state+0xf,parent_el);
    assert(ld_small_folder_bg_witness(&h,glass));
}

static void test_direct_creator(void){
    memset(mem,0,sizeof mem);
    const struct ld_preview_heap h={BASE,OBJ(32),rd,7,0xf,0x1f,0x27};
    uintptr_t e=OBJ(100),w=OBJ(300),r=OBJ(500),creator=OBJ(700),other=OBJ(900),
        layer=OBJ(1100),handle=OBJ(1300),recipe=OBJ(1500);
    cid(w,0x21dd);cid(r,0x17fa);cid(creator,0x15e0);cid(layer,0x170d);cid(recipe,0x27bf);
    ref(e+0x17,w);ref(e+0x3b,r);
    assert(ld_icon_bg_creator_needs_stock(&h,e));
    ref(r+0x17,creator);ref(creator+7,e);
    assert(!ld_icon_bg_creator_needs_stock(&h,e));
    ref(creator+7,other);
    assert(ld_icon_bg_creator_needs_stock(&h,e));
    cid(w,0x21d9);assert(!ld_icon_bg_creator_needs_stock(&h,e));cid(w,0x21dd);
    cid(r,0x17f8);assert(!ld_icon_bg_creator_needs_stock(&h,e));cid(r,0x17fa);
    ref(layer+0x3f,creator);ref(creator+7,e);
    ref(r+0x33,handle);ref(handle+0xb,layer);ref(r+0x6f,recipe);ref(layer+0x4f,recipe);
    assert(ld_icon_bg_creator_element(&h,layer,recipe)==e);
    ref(r+0x17,other);assert(!ld_icon_bg_creator_element(&h,layer,recipe));ref(r+0x17,creator);
    ref(r+0x6f,other);assert(!ld_icon_bg_creator_element(&h,layer,recipe));ref(r+0x6f,recipe);
    ref(handle+0xb,other);assert(!ld_icon_bg_creator_element(&h,layer,recipe));ref(handle+0xb,layer);
    ref(creator+7,other);assert(!ld_icon_bg_creator_element(&h,layer,recipe));ref(creator+7,e);
    ref(e+0x17,h.null_obj);assert(!ld_icon_bg_creator_element(&h,layer,recipe)); /* unmounted */
}

static void test_exact_allapps_scope(void){
    memset(mem,0,sizeof mem);
    const struct ld_preview_heap h={BASE,OBJ(32),rd,7,0xf,0x1f,0x27};
    uintptr_t branch=OBJ(100),bw=OBJ(200),closure=OBJ(300),ctx=OBJ(400),
        owner=OBJ(500),ctrl=OBJ(700),item=OBJ(1200),page=OBJ(1500),pw=OBJ(1600),
        pcl=OBJ(1700),pctx=OBJ(1800),screen=OBJ(1900),sw=OBJ(2000);
    uintptr_t outer_entry=0x7123456780,page_entry=0x7123456790;
    ref(branch+0x17,bw);cid(bw,0x25cb);ref(bw+0xb,closure);cid(closure,0x39);
    w64(closure+0x1f,outer_entry);ref(closure+0x17,ctx);cid(ctx,0x1d);w32(ctx+7,1);
    ref(ctx+0xf,owner);ref(owner+0x2b,ctrl);ref(ctrl+0x15b,item);w64(item+0x47,-104);
    ref(branch+7,page);ref(page+0x17,pw);cid(pw,0x25cb);ref(pw+0xb,pcl);cid(pcl,0x39);
    w64(pcl+0x1f,page_entry);ref(pcl+0x17,pctx);cid(pctx,0x1d);w32(pctx+7,1);
    ref(pctx+0xf,sw);ref(page+7,screen);ref(screen+0x17,sw);
    assert(ld_icon_bg_allapps_witness(&h,branch,outer_entry,page_entry));
    w64(item+0x47,-100);assert(!ld_icon_bg_allapps_witness(&h,branch,outer_entry,page_entry));
    w64(item+0x47,-104);ref(page+7,h.null_obj);assert(!ld_icon_bg_allapps_witness(&h,branch,outer_entry,page_entry));
    ref(page+7,screen);w64(pcl+0x1f,page_entry+4);
    assert(!ld_icon_bg_allapps_witness(&h,branch,outer_entry,page_entry));
}

int main(void){
    test_icon_background_owner();
    test_direct_creator();
    test_exact_allapps_scope();
    const struct ld_preview_heap h={BASE,OBJ(32),rd,7,0xf,0x1f,0x27};
    uintptr_t ctrl=OBJ(256),model=OBJ(768),strat=OBJ(1024),rx=OBJ(1536),list=OBJ(1792),geo=OBJ(2048),copy=OBJ(2304);
    ref(ctrl+0x83,model);w64(model+7,12);w64(model+0x1f,4);w64(model+0x27,2);
    ref(ctrl+0x1a3,strat);ref(ctrl+0x163,rx);ref(rx+0xf,list);
    wd(strat+0xf,393.078);wd(strat+0x17,169.689);wd(strat+0x37,26.8);wd(strat+0x2f,27.325);
    ref(strat+0x4b,geo);
    /* Exact 1383 allocation stubs: GrowableList=0x5c21c, Array
     * header=0x5a01c | size bits. Both live and toList materialize
     * this real layout, not the old fake direct CID0x59 array. */
    uintptr_t la=OBJ(6000),ga=OBJ(6200),ca=OBJ(6400);
    w32(list-1,0x5c21c);w32(geo-1,0x5c21c);w32(copy-1,0x5c21c);
    w32(la-1,0x5a21c);w32(ga-1,0x5a21c);w32(ca-1,0x5a21c);
    ref(list+0xf,la);ref(geo+0xf,ga);ref(copy+0xf,ca);
    w32(list+0xb,12);w32(geo+0xb,12);w32(copy+0xb,12);
    w32(la+0xb,14);w32(ga+0xb,14);w32(ca+0xb,14);
    for(unsigned i=0;i<6;i++){
        uintptr_t e=OBJ(2600+i*128),m=OBJ(3600+i*128),r=OBJ(4600+i*128);
        ref(la+0xf+i*4,e);ref(ca+0xf+i*4,e);ref(ga+0xf+i*4,r);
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
    ref(ca+0xf,OBJ(2600+1*128));
    assert(!ld_preview_source_page(&h,ctrl,copy,&v));
    /* Current short last page: no occupied cells from previous pages retained. */
    w32(list+0xb,2);
    assert(ld_preview_source_page(&h,ctrl,0,&v)&&v.count==1&&v.normal==1);
    assert(ld_preview_encode(&v,1,393.078f,169.689f,&l)&&l.mask==1);
    v.direction=1;
    assert(ld_preview_lattice_publish(&v));
    assert(ld_preview_lattice_has_snapshot(v.id));
    assert(!ld_preview_encode(&v,1,170,169.689f,&l));
    test_shape(9,5,393.078,169.689,4,2);
    test_shape(3,2,169.739,169.689,2,2);
    test_shape(2,3,169.739,58.02,2,1);
    test_shape(2,1,58.02,169.739,1,2);
    test_small_folder_witness();
    return 0;
}
