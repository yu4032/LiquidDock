#ifndef LD_PHONE_ENGINE_SAMPLING_H
#define LD_PHONE_ENGINE_SAMPLING_H

#include "engine_region_attestation.h"

/* Uploaded phone engine build ce1868383434083edd372df2179d20e751c40724.
 * Compose adds a stack bool at +0x10 (round extent to a multiple of four).
 * Its s0 still controls only output dimensions: store +0x54, reload
 * +0x2fc, fmul +0x304, ceil +0x308, convert +0x30c. The only Acquire
 * call has s0=.25 and returns at 0xc7b514. The other Compose caller is
 * MIHyperMaterialProcessor::ExecuteBlur and must stay untouched.
 * This profile does NOT attest the private motion-cache or clone ABI. */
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
    };
    return eng && LD_PHONE_COMPOSE_VA <= UINTPTR_MAX - eng->elf_base &&
        compose == eng->elf_base + LD_PHONE_COMPOSE_VA &&
        ld_engine_regions_match(eng, regions, sizeof regions / sizeof regions[0],
                                1u, "phone Compose sampling");
}
#endif
