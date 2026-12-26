/* Exact 1383 ordinary drawer mask owner and pointer-lifetime regressions. */
#include <assert.h>
#include <stdio.h>
#define LD_DRAWER_MASK_OWNER_CORE_ONLY 1
#include "drawer_mask_owner.h"
#include "icon_background_owner.h"
#define BASE UINT64_C(0x100000000)
#define OBJ(o) (BASE+(o)+1u)
static unsigned char mem[32768];
static unsigned reads;
static int narrow_only;
static int rd(uintptr_t p,void*out,size_t n){
    ++reads;
    if(narrow_only&&n>8)return 0;
    if(p<BASE||p-BASE>sizeof mem||n>sizeof mem-(p-BASE))return 0;
    memcpy(out,mem+p-BASE,n);return 1;
}
static void w32(uintptr_t p,uint32_t v){memcpy(mem+p-BASE,&v,4);}
static void w64(uintptr_t p,uint64_t v){memcpy(mem+p-BASE,&v,8);}
static void cid(uintptr_t p,unsigned v){w32(p-1,v<<12);}
static void ref(uintptr_t p,uintptr_t v){w32(p,(uint32_t)v);}
int main(void){
    const struct ld_preview_heap h={.base=BASE,.null_obj=OBJ(0),.read=rd};
    uintptr_t element=OBJ(128),widget=OBJ(256),ro=OBJ(512),parent=OBJ(768),builder=OBJ(896),
        closure=OBJ(1024),ctx=OBJ(1152),child=OBJ(1280),ctrl=OBJ(1408),creator=OBJ(1536),
        layer=OBJ(1664),handle=OBJ(1920),shader=OBJ(2048),carrier=OBJ(2176),field=BASE+2304,peer=BASE+2432,
        code=0x8123284,vt=0x911a2bc8;
    cid(widget,0x2162);cid(ro,0x17a9);cid(builder,0x2627);cid(creator,0x15e0);
    cid(closure,0x39);cid(ctx,0x1d);cid(layer,0x170e);cid(shader,0x2de1);
    ref(element+0x17,widget);ref(element+0x3b,ro);ref(element+7,parent);
    ref(parent+0x17,builder);ref(widget+0xb,child);ref(builder+0x13,child);
    ref(builder+0xf,closure);ref(closure+0x17,ctx);w64(closure+0x1f,code);
    w32(ctx+7,1);ref(ctx+0xf,ctrl);
    ref(ro+0x33,handle);ref(handle+0xb,layer);ref(ro+0x17,creator);ref(creator+7,element);
    ref(layer+0x4f,shader);ref(shader+7,carrier);w64(carrier+7,field);
    w64(field,peer);w64(peer,vt);
    assert(ld_drawer_mask_widget_witness(&h,element,code));
    assert(ld_drawer_mask_shader_peer(&h,ro,layer,code,vt)==peer);
    /* Exact icon branch under category TopFadeMask stays a drawer icon
     * while native activation changes. No active ShaderMask is required. */
    uintptr_t branch=OBJ(3400),branch_widget=OBJ(3504),branch_closure=OBJ(3600),
        between=OBJ(3696),between_widget=OBJ(3792),outer_code=0x8123450;
    cid(branch_widget,0x25cb);cid(branch_closure,0x39);ref(branch+0x17,branch_widget);
    ref(branch_widget+0xb,branch_closure);w64(branch_closure+0x1f,outer_code);
    ref(branch+7,between);ref(between+0x17,between_widget);ref(between+7,element);
    assert(ld_icon_bg_drawer_witness(&h,branch,outer_code,code,ld_drawer_mask_widget_witness));
    ref(handle+0xb,h.null_obj); /* ratio <= threshold; LayerHandle cleared */
    assert(ld_icon_bg_drawer_witness(&h,branch,outer_code,code,ld_drawer_mask_widget_witness));
    assert(!ld_drawer_mask_shader_peer(&h,ro,layer,code,vt));
    ref(handle+0xb,layer);
    ref(between+7,h.null_obj); /* detached drag/folder overlay */
    assert(!ld_icon_bg_drawer_witness(&h,branch,outer_code,code,ld_drawer_mask_widget_witness));
    ref(between+7,element);
    assert(!ld_icon_bg_drawer_witness(&h,branch,outer_code+4,code,ld_drawer_mask_widget_witness));
    assert(!ld_icon_bg_drawer_witness(&h,branch,outer_code,code+4,ld_drawer_mask_widget_witness));
    /* One known chain, independently rebuilt each call. No cached positive or
     * negative may survive a reparent. In the dense normal path each step
     * needs the Element's links and its widget CID, not three remote reads. */
    const unsigned depth=96;const uintptr_t first=OBJ(8192),plain_widget=OBJ(7200);
    for(unsigned i=0;i<depth;i++){
        uintptr_t el=first+i*64;
        ref(el+7,i+1==depth?h.null_obj:el+64);ref(el+0x17,plain_widget);
    }
    ref(branch+7,first);reads=0;
    assert(!ld_icon_bg_drawer_witness(&h,branch,outer_code,code,ld_drawer_mask_widget_witness));
    printf("ordinary drawer ancestry, %u plain ancestors: %u checked reads\n",depth,reads);
    assert(reads<=2*depth+8);
    uintptr_t last=first+(depth-1)*64;
    ref(last+7,element);
    assert(ld_icon_bg_drawer_witness(&h,branch,outer_code,code,ld_drawer_mask_widget_witness));
    narrow_only=1; /* failed combined read must retain the old exact-read route */
    assert(ld_icon_bg_drawer_witness(&h,branch,outer_code,code,ld_drawer_mask_widget_witness));
    ref(last+7,last);
    assert(!ld_icon_bg_drawer_witness(&h,branch,outer_code,code,ld_drawer_mask_widget_witness));
    narrow_only=0;ref(branch+7,between);
    /* Same geometry or same mask class is not ownership. */
    assert(!ld_drawer_mask_widget_witness(&h,element,code+4));
    ref(builder+0x13,OBJ(3000));assert(!ld_drawer_mask_shader_peer(&h,ro,layer,code,vt));
    ref(builder+0x13,child);cid(builder,0x2626);assert(!ld_drawer_mask_widget_witness(&h,element,code));cid(builder,0x2627);
    w32(ctx+7,2);assert(!ld_drawer_mask_widget_witness(&h,element,code));w32(ctx+7,1);
    ref(creator+7,OBJ(3072));assert(!ld_drawer_mask_shader_peer(&h,ro,layer,code,vt));ref(creator+7,element);
    ref(handle+0xb,OBJ(3200));assert(!ld_drawer_mask_shader_peer(&h,ro,layer,code,vt));ref(handle+0xb,layer);
    cid(shader,0x2de0);assert(!ld_drawer_mask_shader_peer(&h,ro,layer,code,vt));cid(shader,0x2de1);
    w64(peer,vt+8);assert(!ld_drawer_mask_shader_peer(&h,ro,layer,code,vt));w64(peer,vt);
    w64(carrier+7,field+1);assert(!ld_drawer_mask_shader_peer(&h,ro,layer,code,vt));w64(carrier+7,field);
    g_drawer_mask_builder_entry=code;ref(ro+0x17,h.null_obj);
    assert(!ld_drawer_mask_creator_needs_stock(&h,element));g_drawer_mask_owner_ready=1;
    assert(ld_drawer_mask_creator_needs_stock(&h,element));ref(ro+0x17,creator);
    assert(!ld_drawer_mask_creator_needs_stock(&h,element));
    /* Lifetime tables are independent. Destroyed/reused addresses are
     * unknown, and a full table cannot evict a known live layer. */
    uintptr_t native_layer=BASE+4096;
    assert(ld_drawer_mask_key(&g_drawer_mask_shaders,peer,1));
    assert(!ld_drawer_mask_is_layer(native_layer));
    assert(ld_drawer_mask_key(&g_drawer_mask_layers,native_layer,1));
    assert(ld_drawer_mask_key(&g_drawer_mask_layers,native_layer,1)); /* idempotent */
    assert(g_drawer_mask_layers.live==1&&g_drawer_mask_shaders.live==1);
    assert(ld_drawer_mask_is_layer(native_layer));
    assert(ld_drawer_mask_key(&g_drawer_mask_shaders,peer,-1));
    assert(!ld_drawer_mask_key(&g_drawer_mask_shaders,peer,0));
    assert(!ld_drawer_mask_key(&g_drawer_mask_shaders,peer,-1)); /* repeated destructor */
    assert(g_drawer_mask_shaders.live==0);
    assert(ld_drawer_mask_is_layer(native_layer)); /* native layer retains its shader content */
    assert(ld_drawer_mask_key(&g_drawer_mask_layers,native_layer,-1));
    assert(!ld_drawer_mask_is_layer(native_layer));
    assert(g_drawer_mask_layers.live==0);
    for(unsigned i=0;i<LD_DRAWER_MASK_OWNER_SLOTS;i++)
        assert(ld_drawer_mask_key(&g_drawer_mask_layers,native_layer+8*i,1));
    assert(!ld_drawer_mask_key(&g_drawer_mask_layers,native_layer+8*LD_DRAWER_MASK_OWNER_SLOTS,1));
    assert(g_drawer_mask_layers.live==LD_DRAWER_MASK_OWNER_SLOTS);
    assert(ld_drawer_mask_is_layer(native_layer));
    assert(ld_drawer_mask_key(&g_drawer_mask_layers,native_layer,-1));
    assert(g_drawer_mask_layers.live==LD_DRAWER_MASK_OWNER_SLOTS-1);
    for(unsigned i=0;i<g_drawer_mask_layers.live;i++)assert(g_drawer_mask_layers.keys[i]);
    assert(ld_drawer_mask_is_layer(native_layer+8*(LD_DRAWER_MASK_OWNER_SLOTS-1)));
    assert(ld_drawer_mask_key(&g_drawer_mask_layers,native_layer,1));
    g_drawer_mask_owner_ready=0;assert(!ld_drawer_mask_is_layer(native_layer));
    puts("PASS exact ordinary drawer mask owner, peer and independent native lifetimes");
    return 0;
}
