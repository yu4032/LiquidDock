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

static uintptr_t g_ld_phone_motion_attested_base __attribute__((unused));

static inline int ld_phone_motion_regions_verified(const struct ld_hyper_engine_info *eng) {
    static const struct ld_engine_region regions[] = {
        {"phone SaveLayer", 0xc68a78u, 0x4904u, "a39c01561746deb615c3954bbabae40f4aa9d869e62a94d46ee2a951ed8561e5", 1u},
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
