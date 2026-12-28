#ifndef LD_GLASS_SAMPLING_POLICY_H
#define LD_GLASS_SAMPLING_POLICY_H

#include <stdint.h>
#include <string.h>
#include "native_glass_schema.h"

/* Lazy icon creation may inherit the WIDGET fallback scope. When the
 * current draw has exact icon identity, apply its own material rather than
 * widget settings. Raw filter metadata and sampling routes are unchanged. */
static inline int ld_glass_effective_scope(int raw,int exact_icon){
    return exact_icon&&(raw==LD_GLASS_SCOPE_GLOBAL||raw==LD_GLASS_SCOPE_WIDGET)
        ? LD_GLASS_SCOPE_ICON : raw;
}

/* Report the observed capability, not whether the user enabled the override.
 * A resolved engine with no verified Compose layout needs adaptation; a
 * verified layout with incomplete hook installation is a separate condition. */
enum ld_prismal_sampling_capability {
    LD_SAMPLING_NOT_CHECKED = 0,
    LD_SAMPLING_UNSUPPORTED = 1,
    LD_SAMPLING_MATCHED_NOT_READY = 2,
    LD_SAMPLING_SUPPORTED = 3,
    LD_SAMPLING_PHONE_COMPOSE_ONLY = 4,
    LD_SAMPLING_PHONE_MOTION = 5,
};

static inline int ld_sampling_capability(int checked, int verified, int ready)
{
    if (!checked) return LD_SAMPLING_NOT_CHECKED;
    if (!verified) return LD_SAMPLING_UNSUPPORTED;
    return ready ? LD_SAMPLING_SUPPORTED : LD_SAMPLING_MATCHED_NOT_READY;
}

/* One atomically published snapshot: the global override, the explicit
 * 1x1-icon exemption and the Compose target resolution cannot tear. */
#define LD_SAMPLING_OVERRIDE_ENABLED (UINT64_C(1) << 32)
#define LD_SAMPLING_ICON_ENABLED (UINT64_C(1) << 33)
static int g_ld_ws_icon_fade_sampling_ready __attribute__((unused));
/* Native soft-glass does not depend on Prismal's Compose ABI. Once Prismal
 * is requested, require a positively verified sampling transport. */
static int g_ld_prismal_sampling_required;
static int g_ld_compose_sampling_capability __attribute__((used));
/* A phone Compose cache has no scale dimension. Choose a fixed quality
 * at desktop process startup; never switch live or repurpose cache keys. */
static uint64_t g_ld_phone_sampling_boot_policy;
static inline int ld_glass_phone_sampling_profile(void) {
    int c=__atomic_load_n(&g_ld_compose_sampling_capability, __ATOMIC_ACQUIRE);
    return c==LD_SAMPLING_PHONE_COMPOSE_ONLY || c==LD_SAMPLING_PHONE_MOTION;
}
static inline int ld_glass_phone_motion_ready(void) {
    return __atomic_load_n(&g_ld_compose_sampling_capability, __ATOMIC_ACQUIRE)==LD_SAMPLING_PHONE_MOTION;
}
static inline int ld_glass_sampling_override_supported(void) {
    int capability = __atomic_load_n(&g_ld_compose_sampling_capability, __ATOMIC_ACQUIRE);
    return !__atomic_load_n(&g_ld_prismal_sampling_required, __ATOMIC_ACQUIRE) ||
        capability == LD_SAMPLING_SUPPORTED || capability == LD_SAMPLING_PHONE_COMPOSE_ONLY ||
        capability == LD_SAMPLING_PHONE_MOTION;
}
/* Compose output dimensions are independent of native rate, animation and
 * blur radius. Do not reactivate legacy overrides on a Compose-only ABI. */
static inline int ld_glass_legacy_sampling_supported(void) {
    return ld_glass_sampling_override_supported() && !ld_glass_phone_sampling_profile();
}
static uint64_t g_ld_glass_sampling_policy; /* zero until first config publication */
static __thread int g_tls_in_glass_acquire;
static __thread uint64_t g_tls_glass_sampling_policy;
/* Debug-only observation of the synchronous native Acquire, not GPU time. */
struct ld_ws_icon_capture_sample {unsigned compose,reflect;};
static __thread struct ld_ws_icon_capture_sample *g_tls_ws_icon_capture_sample __attribute__((unused));

static inline uint64_t ld_glass_sampling_pack(int enabled, int icon_downsample, double target)
{
    /* NaN and malformed settings fall back to the old 100% target. */
    if (!(target >= 0.25 && target <= 1.0)) target = 1.0;
    float scale = (float)target;
    uint32_t bits;
    memcpy(&bits, &scale, sizeof bits);
    return bits |
        (enabled ? LD_SAMPLING_OVERRIDE_ENABLED : 0u) |
        (icon_downsample ? LD_SAMPLING_ICON_ENABLED : 0u);
}

static inline void ld_glass_sampling_publish(int enabled, int icon_downsample, double target)
{
    __atomic_store_n(&g_ld_glass_sampling_policy,
                     ld_glass_sampling_pack(enabled, icon_downsample, target), __ATOMIC_RELEASE);
}

/* The installer can retry when libapp/engine loads. An already published
 * live setting must never be replaced by those old startup options. */
static inline void ld_glass_sampling_initialize(int enabled, int icon_downsample, double target)
{
    uint64_t expected = 0;
    __atomic_compare_exchange_n(&g_ld_glass_sampling_policy, &expected,
                ld_glass_sampling_pack(enabled, icon_downsample, target),
                0, __ATOMIC_RELEASE, __ATOMIC_RELAXED);
}

static inline uint64_t ld_glass_sampling_snapshot(void)
{
    uint64_t policy = __atomic_load_n(&g_ld_glass_sampling_policy, __ATOMIC_ACQUIRE);
    return policy ? policy : (LD_SAMPLING_ICON_ENABLED | UINT64_C(0x3f800000));
}

static inline uint64_t ld_glass_sampling_effective_snapshot(void)
{
    if (ld_glass_phone_sampling_profile()) {
        uint64_t boot = __atomic_load_n(&g_ld_phone_sampling_boot_policy, __ATOMIC_ACQUIRE);
        return ld_glass_phone_motion_ready() ? boot : (boot & ~LD_SAMPLING_ICON_ENABLED);
    }
    uint64_t policy = ld_glass_sampling_snapshot();
    if (!ld_glass_sampling_override_supported())
        policy &= ~(LD_SAMPLING_OVERRIDE_ENABLED | LD_SAMPLING_ICON_ENABLED);
    return policy;
}

static inline uint64_t ld_glass_sampling_current(void)
{
    return g_tls_in_glass_acquire ? g_tls_glass_sampling_policy : ld_glass_sampling_effective_snapshot();
}

static inline float ld_glass_sampling_target(uint64_t policy)
{
    uint32_t bits = (uint32_t)policy;
    float target;
    memcpy(&target, &bits, sizeof target);
    return target;
}
static inline int ld_glass_phone_high_quality_capture(uint64_t policy) {
    return ld_glass_phone_sampling_profile() &&
        (policy & LD_SAMPLING_OVERRIDE_ENABLED) && ld_glass_sampling_target(policy) > 0.25f;
}
#endif
