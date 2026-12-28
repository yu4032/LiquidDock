#ifndef LD_ENGINE_1383_REGIONS_H
#define LD_ENGINE_1383_REGIONS_H
/* Exact uploaded 1383 engine executable regions. Names describe the ABI
 * evidence each feature consumes. Hash all relevant regions before installing
 * hooks. A shared module-owned hook uses its exact recorded post-install
 * digest, never a skipped/assumed region. */
#include "engine_region_attestation.h"
enum ld_engine_1383_feature {
    LD_ENGINE_1383_ICON_CLIP=1u<<0,
    LD_ENGINE_1383_FILL_RECT=1u<<1,
    LD_ENGINE_1383_ROOT_RENDER=1u<<2,
    LD_ENGINE_1383_PRE_ROTATION=1u<<3,
    LD_ENGINE_1383_RETURN_PROBE=1u<<4,
    LD_ENGINE_1383_PREVIEW_SCENE=1u<<5,
    LD_ENGINE_1383_WS_FADE_SAMPLING=1u<<6,
    LD_ENGINE_1383_WS_MOTION=1u<<7,
    LD_ENGINE_1383_NESTED_RECT_SCOPE=1u<<8,
    LD_ENGINE_1383_RETURN_PUMP=1u<<9,
};
static const struct ld_engine_region ld_engine_1383_regions[]={
    {"Canvas::ClipGeometry",0xc394ecu,0x1c4cu,"d5560b111561f1cc1332c7f58300a58bd827c709ac176cc915a3899772b36d92",LD_ENGINE_1383_ICON_CLIP|LD_ENGINE_1383_FILL_RECT},
    {"Canvas::GetLocalCoverageLimit",0xc3b9f8u,0x414u,"7945ea9999ffdb30bc686bc7e0afe5d850de1ca3aa63bee2a4d894fb4810eea7",LD_ENGINE_1383_ICON_CLIP},
    {"EntityPassClipStack constructor",0xd7b30cu,0x17cu,"9b730197cd98b178ef87bb1689e12af33e76fac0d889ec6dd2b98980303816d2",LD_ENGINE_1383_ICON_CLIP},
    {"ClipContents::Render",0xc907b4u,0x7b8u,"05c0407177b044fbd1856b39fe64530dc8af39cedda193ce5a36c9054361e362",LD_ENGINE_1383_ICON_CLIP},
    {"SetClipScissor",0xc2e6e8u,0x16cu,"f20846b1b5b53d13d8a48ba4ae43fe7f62617042cbe2dea4f95c04dfd874b967",LD_ENGINE_1383_ICON_CLIP},
    {"Canvas::DrawHyperMaterial",0xc3c20cu,0x5834u,"d898880c9060e1e07fbb4831fd4736d95a067eb0dc4ab2602784fd8ff2b29de7",LD_ENGINE_1383_ICON_CLIP|LD_ENGINE_1383_ROOT_RENDER|LD_ENGINE_1383_WS_FADE_SAMPLING|LD_ENGINE_1383_WS_MOTION},
    {"Canvas::SaveLayer (glass handled branch)",0xc34d58u,0x43dcu,"b9f854d6170e56ec05fc2347cbd6e6ceaa49d87fc41d520ccdc3e25b15ceb3c9",LD_ENGINE_1383_WS_MOTION},
    {"Canvas::FindGlassFilter",0xc42840u,0x180u,"0a989fb097b596200e0285350cea8b7d05b458affb7583063f84206591d395f4",LD_ENGINE_1383_WS_MOTION},
    {"RenderPassVK::SetScissor",0xe01148u,0xc0u,"f4d724fb2701c4a68068fa0b0a7b961e6f439102a77611e96b7e3aef5413497b",LD_ENGINE_1383_ICON_CLIP},
    {"MiGlassContents::Render",0xd69e00u,0x1c9cu,"5e8719f541aad515e6f985345f211433d831c93d4a82733abcc4a519f5c32d01",LD_ENGINE_1383_ICON_CLIP},
    {"InlinePassContext::GetRenderPass",0xd88b5cu,0x11a8u,"378c8d3cf2d4fb71305d1a36b8b1a092560dc9eca2914e85a05d692be34673e1",LD_ENGINE_1383_ICON_CLIP},
    {"RenderPassVK::SetViewport",0xe010c0u,0x70u,"e6e561ba6d4121b3f1faa5950ecee29028b8e3191ac5f2f2d96192f23f75404c",LD_ENGINE_1383_ICON_CLIP},
    {"RenderPass constructor",0xb54880u,0x240u,"036c4383e2016efcf2bfa4c8ce468d947eef932b2abb4d3b24a1e0c8f96cffa7",LD_ENGINE_1383_ICON_CLIP},
    {"RenderPassVK constructor",0xdfc3e8u,0x3844u,"6d8d93570746c00b3b6ba0eb1bc47c034c50a60fc04f1d78c59ba45410810238",LD_ENGINE_1383_ICON_CLIP},
    {"Canvas::AddRenderEntityToCurrentPass",0xc31f78u,0xd60u,"7691d21375a9cc94eba947c773a95c1016c2beb3cb86154c68bf39c70d4f3eff",LD_ENGINE_1383_ICON_CLIP},
    {"Entity::GetShaderTransform",0xd7b0f4u,0x1ccu,"a37b4817865e91116d0f1e2ee4c1184e8da1d5d9d9ed9ba61c1361fde37a7c07",LD_ENGINE_1383_ICON_CLIP},
    {"RestoreClipState",0xc6d184u,0x364u,"ebdc89e35863b3393f0cb4c2ab03563559d8b6c4799c7096b951a104059a4fb3",LD_ENGINE_1383_ICON_CLIP},
    {"Canvas::Save",0xc39134u,0x3b8u,"d4947887449b9e0fd522c57342181df9f2e3e7c7a0d3b007f8828c97cdabddf7",LD_ENGINE_1383_ICON_CLIP},
    {"Canvas::Restore",0xc2ae84u,0x265cu,"4d26f849a73b5da18c334a80450536bd65d31e0de3caa269a1e8fc4d34d3183c",LD_ENGINE_1383_ICON_CLIP},
    {"SaveLayer helper",0xc356f4u,0x48u,"c0b9a5d93390982168cc0afd41685542c133a5f630cfa76429014a060dbfc279",LD_ENGINE_1383_ICON_CLIP},
    {"LazyRenderingConfig vector append",0xc4219cu,0x50u,"4c4dc6b7868696a1e460d9daf8e69f9d659d17177a99287abdd1069311d30b98",LD_ENGINE_1383_ICON_CLIP},
    {"SaveLayerState vector append",0xc423dcu,0x12cu,"aec2fa00a7e724f785ccd3113712bb060b1a175e7e2b9922b58d8ac9dbe0da13",LD_ENGINE_1383_ICON_CLIP},
    {"Canvas::SetupRenderPass",0xc28dd8u,0x844u,"ae3839e187e8bdc4517b7ead0612b8bd390ba07bfe89f3ecc4cf4a8ea4de0d16",LD_ENGINE_1383_ICON_CLIP},
    {"CanvasDlDispatcher constructor",0xc5cc9cu,0x518u,"a9dbc7f9680914efef0d20bda8de3577aeef191a595294fbec4050369e38f20b",LD_ENGINE_1383_ICON_CLIP|LD_ENGINE_1383_ROOT_RENDER},
    {"SaveLayer helper",0xc37448u,0x98u,"b816d3c751b78cea0a49b792528e7f1f90ab110eea7cebd00930af545c415b1c",LD_ENGINE_1383_ICON_CLIP},
    {"SaveLayer bounds origin",0xc35e44u,0x24u,"7f7b9e6d3e6097df494bfd8d776628cac42bb7cd8704fd0c518f58337f53b8d3",LD_ENGINE_1383_ICON_CLIP},
    {"SaveLayer target sizing",0xc366c8u,0x198u,"d13ad2ec88e4e09c923331880a520fc972281d9ca38dacb3bb4720bc01950c16",LD_ENGINE_1383_ICON_CLIP},
    {"RenderToTarget",0xc621dcu,0x5ee4u,"d6c9314a0eeaa8eab4aad2617fdc71615c2983c483a279771ec023fbb4351bcd",LD_ENGINE_1383_ICON_CLIP|LD_ENGINE_1383_ROOT_RENDER},
    {"LazyRenderingConfig initialization",0xc2d4e0u,0x184u,"1cdec450252219c663129fc8e5f087868e6beb2f1e1655846b6502adc0eef3c1",LD_ENGINE_1383_ICON_CLIP},
    {"EntityPassClipStack::PushSubpass",0xd7b700u,0x1d4u,"64bd1fee9e6493368ed9406f110b31bbdfbd06b624e99ae8fbb8984bcfc573a2",LD_ENGINE_1383_ICON_CLIP|LD_ENGINE_1383_NESTED_RECT_SCOPE},
    {"EntityPassClipStack::PopSubpass",0xd7b8d4u,0x150u,"16cfd0f72efd2d95cac131afa6f6e2476ba0a63691d114d22bca48c9832a9521",LD_ENGINE_1383_ICON_CLIP|LD_ENGINE_1383_NESTED_RECT_SCOPE},
    {"FillRectGeometry::GetCoverage (shared)",0xd00718u,0x164u,"84e86a06260927443af1ac6456ce6a99568c7720744127fb58d6446539a886f3",LD_ENGINE_1383_ICON_CLIP},
    {"TRect::TransformBounds",0x70a2d0u,0x160u,"45c766167d3517b70513c161a715c109863a95836359f973e413191a0deeec61",LD_ENGINE_1383_ICON_CLIP},
    {"DlDispatcherBase::transformFullPerspective",0xc50a18u,0x114u,"9d209fee4f6ad46da0796d4fe62dc09183a348ea59351763b82c9bba469fd1db",LD_ENGINE_1383_ICON_CLIP},
    {"DlDispatcherBase::clipRoundRect",0xc50cf8u,0x588u,"caa77ef21f6f8ac37c27071bbca7de2f70f855c5d683e05bf719624867d5bbf8",LD_ENGINE_1383_ICON_CLIP|LD_ENGINE_1383_FILL_RECT},
    {"Canvas::SetLastClipRoundRect4",0xc51280u,0x1dcu,"4efd0c5e6a47b4a6bdf7b5461ad6149ff83b7dca295c9476a0dc607cf645fc4d",LD_ENGINE_1383_ICON_CLIP},
    {"ClipShapeLayer::Paint (shared round clip)",0xb2a270u,0xd8u,"3fb118d20211fc60f92a8a3b90a5140a42b47cee0fb197a83a349b233bc03b37",LD_ENGINE_1383_ICON_CLIP},
    {"DlDispatcherBase::clipRect",0xc50c54u,0x58u,"cbd27383578dc73108df13b84439e4dde667bf74ff6ba0b055657678a592c6e4",LD_ENGINE_1383_FILL_RECT},
    {"FillRectGeometry::GetPositionBuffer",0xd80dfcu,0xf4u,"1d826bfd0585efe241c400469a193756071d10738943ef1b4a945796d7d9cf66",LD_ENGINE_1383_FILL_RECT},
    {"TextureVK extent",0xdb2860u,0xcu,"555f60d5f2bd8c2d583a7065ec07d06b98fa39a0689e802817a023473f32e91d",LD_ENGINE_1383_ROOT_RENDER},
    {"GPUSurfaceGLImpeller frame callback",0xf48760u,0x188u,"e0e2d7bebc09a3629d2d9d2d63d58ef344544fc9603ab41bf399f0fc2baa3bab",LD_ENGINE_1383_ROOT_RENDER},
    {"GPUSurfaceVulkanImpeller frame callback",0xf4bafcu,0x154u,"3a90d2dc7e31c9d2d3688c233a5ebd0501bbdc65545a313fe18243b2636825fa",LD_ENGINE_1383_ROOT_RENDER},
    {"GPUSurfaceVulkanImpeller frame callback",0xf4bf4cu,0x14b8u,"334066265a47c5263fc9e9cf750c0b495612c1f1e108f9914ae69d8ea13b9c55",LD_ENGINE_1383_ROOT_RENDER},
    {"Native clip producer",0xc3aac8u,0x64u,"eef61d0fd2209cdee5a65dca0d1886ffc9d464bc6ac80a90e8331cf84fcb9b90",LD_ENGINE_1383_ROOT_RENDER},
    {"KHRSwapchainImplVK constructor",0xe05e78u,0x263cu,"c7fe149cd58310cb92dc2ce48f5f0b87cb99a075a3d92031c61e284ec6209311",LD_ENGINE_1383_PRE_ROTATION},
    {"KHRSwapchainImplVK::AcquireNextDrawable",0xe09680u,0x1100u,"22e68ab164dfa1af8dfc1364cbf9610401acb79da2803b1a2d7f92089443758b",LD_ENGINE_1383_PRE_ROTATION},
    {"GPUSurfaceVulkanImpeller::AcquireFrame",0xf48c3cu,0x2428u,"59231e591c892f51da300a76be007b1185844ea85f2b82eee6a99491c4cc8fea",LD_ENGINE_1383_PRE_ROTATION},
    {"Quarter-turn matrix load thunk",0x1152cc8u,0x8u,"ab5676fabe1aa1ce05c9bb5fc068b24745d58cd9d010af728bcd7674f0fed1fb",LD_ENGINE_1383_PRE_ROTATION},
    {"Canvas::EndReplay",0xc4d868u,0x1498u,"6619aa38d3e1ec76ad000671e2becb95cf2589d67c7bd44ba06b9ada5bc59420",LD_ENGINE_1383_RETURN_PROBE},
    {"AcquireGlassBlurTextures",0xc45964u,0x2d68u,"5d93f3fee620a6d9af51305ab3f54625321fbea0fd71cf5ce47ffb4e746cba82",LD_ENGINE_1383_RETURN_PROBE|LD_ENGINE_1383_WS_FADE_SAMPLING},
    {"PassBlurState::ConsumePendingAHB",0xc3be0cu,0x254u,"05ab94794d0b647aa2b37d55d516a097f2fc0913030a71eff97cda8524583981",LD_ENGINE_1383_RETURN_PROBE},
    {"RuntimeController::Render",0xf336a4u,0x5acu,"9963190eb4bf260313536c69214f375b0ed57fb60da838d4bd14959bed18e5e4",LD_ENGINE_1383_PREVIEW_SCENE},
    {"Engine::Render",0xe2c964u,0x5c4u,"d34750ddfb2d02ecdf0a83f0f025cbb06978c7e8911886a6ea052dbcdbf8dee8",LD_ENGINE_1383_PREVIEW_SCENE},
    {"LayerTree::Paint",0xb30bb8u,0x3ccu,"a6ddacaf88655c1b4b66472476008150b58f481b3a55f1e71264a62871867249",LD_ENGINE_1383_PREVIEW_SCENE},
    {"ScopedFrame::Raster",0xb230b4u,0x1aecu,"0152727ff48c37dcc612fad3bf6fce20d63136df81a175e2ab07855e2c9db28c",LD_ENGINE_1383_PREVIEW_SCENE},
    {"Rasterizer::DrawToSurfacesUnsafe",0xe36e44u,0x27d4u,"74f0d3dc5068be8bacd1b18102e903954ebe2537d1a12ab53e1db98dfd83eb5e",LD_ENGINE_1383_PREVIEW_SCENE},
    {"DisplayListBuilder::saveLayer",0x7db8b4u,0xa58u,"848c534aba9b21aa28c44ad8b92dfe49f66077ccf97ed42f1b8bd4011be152fa",LD_ENGINE_1383_PREVIEW_SCENE},
    {"Engine::ScheduleFrame",0xe2c91cu,0x34u,"2930dd0ff1b6fd93a72a807b543a5f322a796759e9d36c8a8f21f0985add4bf9",LD_ENGINE_1383_RETURN_PUMP},
    {"Shell::OnAnimatorDrawLastLayerTrees",0xe51aacu,0x1a8u,"a3eedf97bb58bc2d9fee892fb5730a0046965ce387594b955b50ae4f31e1ade0",LD_ENGINE_1383_RETURN_PUMP},
};
/* Drawer mask provenance hooks exactly the builder also consumed by folder
 * preview transport. Record the complete post-install digest only after the
 * drawer installer verified the entire original body and successfully installed
 * its known replacement. The preview verifier still hashes every byte; an
 * unknown or later-modified hook never counts as the stock ABI. */
static uintptr_t g_ld_drawer_builder_hook_base __attribute__((unused));
static char g_ld_drawer_builder_hook_sha[65];
static inline int ld_engine_1383_record_drawer_builder_hook(const struct ld_hyper_engine_info *eng){
    if(!eng||0x7db8b4u>UINTPTR_MAX-eng->elf_base)return 0;
    uintptr_t p=eng->elf_base+0x7db8b4u;
    if(p<eng->text_start||p>=eng->text_end||0xa58u>eng->text_end-p)return 0;
    struct ld_sha256 sha;unsigned char digest[32];static const char hex[]="0123456789abcdef";
    ld_sha256_init(&sha);ld_sha256_update(&sha,(const void*)p,0xa58u);ld_sha256_final(&sha,digest);
    for(unsigned i=0;i<32;i++){g_ld_drawer_builder_hook_sha[2*i]=hex[digest[i]>>4];g_ld_drawer_builder_hook_sha[2*i+1]=hex[digest[i]&15];}
    g_ld_drawer_builder_hook_sha[64]=0;
    __atomic_store_n(&g_ld_drawer_builder_hook_base,eng->elf_base,__ATOMIC_RELEASE);
    return 1;
}
static inline int ld_engine_1383_match(const struct ld_hyper_engine_info *eng,unsigned feature,const char *name){
    unsigned seen=0;
    for(size_t i=0;i<sizeof ld_engine_1383_regions/sizeof ld_engine_1383_regions[0];i++){
        const struct ld_engine_region *r=&ld_engine_1383_regions[i];
        if(!(r->features&feature))continue;
        ++seen;
        const char *expected=r->sha256;
        uintptr_t builder_base=__atomic_load_n(&g_ld_drawer_builder_hook_base,__ATOMIC_ACQUIRE);
        if(eng&&builder_base&&r->va==0x7db8b4u&&r->length==0xa58u&&builder_base==eng->elf_base)
            expected=g_ld_drawer_builder_hook_sha;
        if(!ld_engine_region_hash_match(eng,r->va,r->length,expected)){
            ld_blog("%s skipped: %s ABI mismatch (+0x%lx)",name,r->name,(unsigned long)r->va);return 0;
        }
    }
    return seen!=0;
}
#endif
