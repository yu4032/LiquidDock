#ifndef LD_PHONE_ENGINE_SAMPLING_H
#define LD_PHONE_ENGINE_SAMPLING_H

#include "engine_region_attestation.h"

/* Uploaded phone engine build ce1868383434083edd372df2179d20e751c40724.
 * Compose adds a stack bool at +0x10 (round extent to a multiple of four).
 * Its s0 still controls only output dimensions: store +0x54, reload
 * +0x2fc, fmul +0x304, ceil +0x308, convert +0x30c. The only Acquire
 * call has s0=.25 and returns at 0xc7b514. The other Compose caller is
 * MIHyperMaterialProcessor::ExecuteBlur and must stay untouched.
 * The motion route requires a separate full-region attestation below. */
#define LD_PHONE_COMPOSE_VA 0xcabdd0u
#define LD_PHONE_COMPOSE_ACQUIRE_RETURN_VA 0xc7b514u
static inline int ld_phone_compose_verified(const struct ld_hyper_engine_info *eng,
                                             uintptr_t compose) {
    static const struct ld_engine_region regions[] = {
        {"phone ComposeTextures", LD_PHONE_COMPOSE_VA, 0x9b4u,
         "9c3e08205d42d44f351b6515bfec6a6a6d32e8990883e19d642dd83b76a68743", 1u},
        {"phone AcquireGlassBlurTextures", 0xc79decu, 0x31e0u,
         "cc5f72538056f42df5d4725de15789556e0b1691f857baf23139bf5b34d93a44", 1u},
        {"phone QueryGlassCache", 0xcba990u, 0x1848u,
         "9a2e9f8148be81abad2311ade61c789bdd60354b8e37ec028de0ce91188b64cd", 1u},
        {"phone FindGlassFilter", 0xc76cacu, 0x180u,
         "bda5456aa849300637db761f7b939172d570cc5607a4026edca6be164aeed1a2", 1u},
        {"phone DrawHyperMaterial", 0xc704ccu, 0x59e0u,
         "fe0176fe55645ca2fe38a2d45b142840df5b4d8bbc00c44182d2a4db4ca5321a", 1u},
    };
    return eng && LD_PHONE_COMPOSE_VA <= UINTPTR_MAX - eng->elf_base &&
        compose == eng->elf_base + LD_PHONE_COMPOSE_VA &&
        ld_engine_regions_match(eng, regions, sizeof regions / sizeof regions[0],
                                1u, "phone Compose sampling");
}
/* Independently attested phone transport. Acquire builds key at sp+0x4f0:
 * rate +0, id +8, window +16, radii +20/+24; result key at +0x58;
 * the cache is ContentContext+0x368. Both Query and Acquire select the
 * live path by the sign bit of rate, so an isolated negative key is valid.
 * Native SaveLayer removes stock -1 keys; mirror the matching private key.
 * No shared-filter clone or folder-preview engine assumptions are needed. */
#define LD_PHONE_ENGINE_RENDER_VA 0xe665ccu
#define LD_PHONE_ENGINE_RENDER_RETURN_VA 0xf78900u
#define LD_PHONE_SCOPED_RASTER_VA 0xb552b8u
#define LD_PHONE_SCOPED_RASTER_RETURN_VA 0xe7351cu
#define LD_PHONE_ROOT_RENDER_VA 0xc978e0u
#define LD_PHONE_REMOVE_VA 0xd9bc0cu
#define LD_PHONE_DRAW_ACQUIRE_RETURN_VA 0xc73604u
#define LD_PHONE_SAVE_ACQUIRE_RETURN_VA 0xc6c9b0u
#define LD_PHONE_SAVELAYER_VA 0xc68a78u
#define LD_PHONE_DHM_VA 0xc704ccu
#define LD_PHONE_DISPATCH_CTOR_VA 0xc9143cu
#define LD_PHONE_DISPATCH_CTOR_RET_VA 0xc98ad8u
#define LD_PHONE_TEXTURE_VK_EXTENT_VA 0xdeb298u
#define LD_PHONE_ROOT_CALLSITE_0 0xf8da88u
#define LD_PHONE_ROOT_CALLSITE_1 0xf90df8u
#define LD_PHONE_ROOT_CALLSITE_2 0xf92544u
#define LD_PHONE_SCHEDULE_FRAME_VA 0xe66584u
#define LD_PHONE_DRAW_LAST_VA 0xe8d068u
#define LD_PHONE_GLASS_CONTENTS_RENDER_VA 0xda1d50u
#define LD_PHONE_SET_SCISSOR_VA 0xe39868u
#define LD_PHONE_RENDER_PASS_VK_VT_VA 0x11e3198u
#define LD_PHONE_RENDER_PASS_SCISSOR_CMD_OFF 0x2d8u
#define LD_PHONE_RENDER_PASS_VIEWPORT_OFF 0x1960u
#define LD_PHONE_CLIP_GEOMETRY_VA 0xc6d748u
#define LD_PHONE_PUSH_SUBPASS_VA 0xdb3624u
#define LD_PHONE_POP_SUBPASS_VA 0xdb37f8u
#define LD_PHONE_FILL_RECT_VT_VA 0x11dfad0u
#define LD_PHONE_CLIP_RECT_RET_VA 0xc85d3cu
#define LD_PHONE_CLIP_RRECT_RET_VA 0xc861fcu

static uintptr_t g_ld_phone_motion_attested_base __attribute__((unused));

static inline int ld_phone_motion_regions_verified(const struct ld_hyper_engine_info *eng) {
    static const struct ld_engine_region regions[] = {
        {"phone SaveLayer", LD_PHONE_SAVELAYER_VA, 0x4904u, "a39c01561746deb615c3954bbabae40f4aa9d869e62a94d46ee2a951ed8561e5", 1u},
        {"phone cache Remove", LD_PHONE_REMOVE_VA, 0xecu, "3aaa55f26e054d75fa9b855652afeff8c54e1dd6e7e326574b98284d9d2bdb41", 1u},
        {"phone cache TryGet", 0xd9ac00u, 0x6c8u, "f53935d0f9815a75c22426ab0748c3f878120bd2ce34b4f73206acaa0f3cee43", 1u},
        {"phone cache find", 0xd9aa7cu, 0x184u, "c9de514f238bc8b6a5a43c926584e4d350fd91aad68f6dd0be5a90a4363ddc8c", 1u},
        {"phone Engine::Render", LD_PHONE_ENGINE_RENDER_VA, 0x5c0u, "863a3315011d225b3d54c2ed85c92c96f4f2c9967769f00f266d1c61d4b82966", 1u},
        {"phone RuntimeController::Render", 0xf786e0u, 0x71cu, "f56d73528154a8890539245937005206c61b0491b6663e19a529d48ba33754c8", 1u},
        {"phone ScopedFrame::Raster", LD_PHONE_SCOPED_RASTER_VA, 0x1aecu, "ceedd0cbb18e9a618da7de6b5e48a4d4aa8d69721c724af92e82e3e0a5e6fd67", 1u},
        {"phone Rasterizer::DrawToSurfacesUnsafe", 0xe7249cu, 0x266cu, "8ba1447dc21af09ff38f998cbca912487403cc645adadc4dce5e1be87e501748", 1u},
        {"phone RenderToTarget", LD_PHONE_ROOT_RENDER_VA, 0x6088u, "f6faa42229e849252956aed5b1fa79a6bd9871f76b3008c9e4f605116e8e2360", 1u},
        {"phone GL root submit", 0xf8d9ccu, 0x188u, "2a4ae4d030a7038993e039eb18c2ad3c3ba34c24ab0361429845c0d301a65e72", 1u},
        {"phone Vulkan root submit", 0xf90d6cu, 0x154u, "12817d4c117ee733078d6d3e69543619e42776596c3526bfb11987a6d94ab112", 1u},
        {"phone Vulkan root submit", 0xf911bcu, 0x14c0u, "a5fd5cd16d3c067eeab72c9415fafe453ac00a98e90ecc37a09f3738485aba13", 1u},
    };
    return ld_engine_regions_match(eng, regions, sizeof regions / sizeof regions[0],
                                   1u, "phone scroll sampling");
}
static inline int ld_phone_root_render_regions_verified(const struct ld_hyper_engine_info *eng) {
    static const struct ld_engine_region regions[] = {
        {"phone DrawHyperMaterial", LD_PHONE_DHM_VA, 0x59e0u, "fe0176fe55645ca2fe38a2d45b142840df5b4d8bbc00c44182d2a4db4ca5321a", 1u},
        {"phone CanvasDlDispatcher", LD_PHONE_DISPATCH_CTOR_VA, 0x51cu, "4cd5b1806cecc4bc64f7f206cbd5582655d5d11d00c17140b92f0bde3f8f8371", 1u},
        {"phone RenderToTarget", LD_PHONE_ROOT_RENDER_VA, 0x6088u, "f6faa42229e849252956aed5b1fa79a6bd9871f76b3008c9e4f605116e8e2360", 1u},
        {"phone TextureVK::GetSize", LD_PHONE_TEXTURE_VK_EXTENT_VA, 0xcu, "555f60d5f2bd8c2d583a7065ec07d06b98fa39a0689e802817a023473f32e91d", 1u},
        {"phone GL root submit", 0xf8d9ccu, 0x188u, "2a4ae4d030a7038993e039eb18c2ad3c3ba34c24ab0361429845c0d301a65e72", 1u},
        {"phone Vulkan root submit", 0xf90d6cu, 0x154u, "12817d4c117ee733078d6d3e69543619e42776596c3526bfb11987a6d94ab112", 1u},
        {"phone Vulkan root submit", 0xf911bcu, 0x14c0u, "a5fd5cd16d3c067eeab72c9415fafe453ac00a98e90ecc37a09f3738485aba13", 1u},
    };
    return ld_engine_regions_match(eng, regions, sizeof regions / sizeof regions[0],
                                   1u, "phone icon SF root renderer");
}
static inline int ld_phone_return_pump_regions_verified(const struct ld_hyper_engine_info *eng) {
    static const struct ld_engine_region regions[] = {
        {"phone Engine::ScheduleFrame", LD_PHONE_SCHEDULE_FRAME_VA, 0x34u, "7a99c2f36bff6b600ae6f144788979199277d3b60cc7b3b053fc292eabb6295a", 1u},
        {"phone Shell::OnAnimatorDrawLastLayerTrees", LD_PHONE_DRAW_LAST_VA, 0x1acu, "4373c0e874e7faa53294f9c7e2ce9272cbd656ba1414ce370ad83fc56b76c5a8", 1u},
    };
    return ld_engine_regions_match(eng, regions, sizeof regions / sizeof regions[0],
                                   1u, "phone icon SF landing pump");
}
static inline int ld_phone_icon_clip_regions_verified(const struct ld_hyper_engine_info *eng) {
    static const struct ld_engine_region regions[] = {
        {"phone MiGlassContents::Render", LD_PHONE_GLASS_CONTENTS_RENDER_VA, 0x1c9cu, "468393d2b6752ee7e4493e86d370075e21c261b88b775334698c79d19d6f5932", 1u},
        {"phone RenderPassVK::SetScissor", LD_PHONE_SET_SCISSOR_VA, 0xc0u, "9d37416266faf3f7d349e7182994ca9c18e8f13ef828d018b44ff039ffe80a16", 1u},
        {"phone Canvas::ClipGeometry", LD_PHONE_CLIP_GEOMETRY_VA, 0x1cb8u, "6becaeabd62dd322e0222e79459ffb793a8df50471b404d6c77e8e6032d501e1", 1u},
        {"phone DrawHyperMaterial", LD_PHONE_DHM_VA, 0x59e0u, "fe0176fe55645ca2fe38a2d45b142840df5b4d8bbc00c44182d2a4db4ca5321a", 1u},
    };
    return ld_engine_regions_match(eng, regions, sizeof regions / sizeof regions[0],
                                   1u, "phone icon exterior clip");
}
static inline int ld_phone_fill_rect_regions_verified(const struct ld_hyper_engine_info *eng) {
    static const struct ld_engine_region regions[] = {
        {"phone Canvas::ClipGeometry", LD_PHONE_CLIP_GEOMETRY_VA, 0x1cb8u, "6becaeabd62dd322e0222e79459ffb793a8df50471b404d6c77e8e6032d501e1", 1u},
        {"phone DlDispatcherBase::clipRect", 0xc85cf0u, 0x5cu, "79d0825a4a55358a0ee507850e6df8e753f378b2e9a8cd7dd5d43905cdde0acb", 1u},
        {"phone DlDispatcherBase::clipRoundRect", 0xc85d9cu, 0x4acu, "71a3cbdea3628916749469bfa4d66f5ef5d2cd802aa287f645b662c4ad858c30", 1u},
        {"phone FillRectGeometry::GetPositionBuffer", 0xdb8d20u, 0xf4u, "fe974a005104a798a22d9a1aca20005e0f4a34eae475a6ff9680d5fff637fab6", 1u},
    };
    return ld_engine_regions_match(eng, regions, sizeof regions / sizeof regions[0],
                                   1u, "phone icon FillRect witness");
}
static inline int ld_phone_nested_rect_regions_verified(const struct ld_hyper_engine_info *eng) {
    static const struct ld_engine_region regions[] = {
        {"phone EntityPassClipStack::PushSubpass", LD_PHONE_PUSH_SUBPASS_VA, 0x1d4u, "bd26ceb0d368147b8e1121aede2c728abfc91d52f8cf2ead4b7546b8438c5680", 1u},
        {"phone EntityPassClipStack::PopSubpass", LD_PHONE_POP_SUBPASS_VA, 0x150u, "bb71d3162efcfeb73c69bbbfab1b7d8c7ff9c24fd0f141b17861afd71fa425b5", 1u},
    };
    return ld_engine_regions_match(eng, regions, sizeof regions / sizeof regions[0],
                                   1u, "phone icon nested FillRect lifecycle");
}
static inline int ld_phone_root_return(uintptr_t base, uintptr_t lr) {
    return base && lr >= base &&
        (lr-base==0xf8da8cu || lr-base==0xf90dfcu || lr-base==0xf92548u);
}
static inline int ld_phone_acquire_return(uintptr_t base, uintptr_t lr, int w6) {
    return base && lr >= base &&
        ((w6==0 && lr-base==LD_PHONE_DRAW_ACQUIRE_RETURN_VA) ||
         (w6==1 && lr-base==LD_PHONE_SAVE_ACQUIRE_RETURN_VA));
}
#endif
