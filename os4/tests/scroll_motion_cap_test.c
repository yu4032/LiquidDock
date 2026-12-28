#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define LD_SCROLL_MOTION_CAP_HOST_TEST 1
#include "../native/glass_sampling_policy.h"

struct ld_drawer_parent_key {
    int32_t rate;
    uint32_t pad0;
    uint64_t id;
    uint8_t window, pad1[3];
    int32_t r1, r2;
    uint32_t pad2;
};
typedef void (*ld_drawer_parent_remove_fn)(void *, const struct ld_drawer_parent_key *);

#include "../native/scroll_motion_cap.h"

static unsigned g_rm_calls;
static struct ld_drawer_parent_key g_rm_keys[64];
static void *g_rm_caches[64];

static void fake_remove(void *cache, const struct ld_drawer_parent_key *key) {
    assert(g_rm_calls < 64u);
    g_rm_caches[g_rm_calls] = cache;
    g_rm_keys[g_rm_calls] = *key;
    g_rm_calls++;
}

static void reset_state(void) {
    memset(&g_tls_scroll_keys, 0, sizeof g_tls_scroll_keys);
    memset(g_ld_scroll_scenes, 0, sizeof g_ld_scroll_scenes);
    g_tls_scroll_motion_active = 0;
    g_tls_scroll_ramp_from_shared = 0;
    g_tls_scroll_ramp_admit_limit = 0u;
    g_tls_scroll_ramp_draw_idx = 0u;
    g_tls_scroll_ramp_last_filter = NULL;
    g_tls_scroll_ramp_last_shared = 0;
    g_tls_scroll_ramp_cur_deferred = 0;
    g_tls_scroll_ramp_prev_deferred = 0;
    g_rm_calls = 0;
    memset(g_rm_keys, 0, sizeof g_rm_keys);
    memset(g_rm_caches, 0, sizeof g_rm_caches);
    g_orig_scroll_cache_remove = fake_remove;
}

static void make_fake_filter(uint8_t filter[256], int32_t rate, float r1, float r2, uint8_t win) {
    memset(filter, 0, 256);
    memcpy(filter + 0x28, &r1, 4);
    memcpy(filter + 0x2c, &r2, 4);
    memcpy(filter + 0x34, &rate, 4);
    filter[0x38] = win;
}

static void test_effective_cap_gating(void) {
    float cap = 0.0f;
    uint64_t gp_off = ld_glass_sampling_pack(0, 0, 1.0);
    uint64_t gp_100 = ld_glass_sampling_pack(1, 0, 1.0);
    uint64_t gp_040 = ld_glass_sampling_pack(1, 0, 0.40);
    uint64_t sp_off = ld_scroll_sampling_pack(0, 0.50);
    uint64_t sp_050 = ld_scroll_sampling_pack(1, 0.50);
    uint64_t sp_100 = ld_scroll_sampling_pack(1, 1.00);
    uint64_t sp_bad = ld_scroll_sampling_pack(1, NAN);

    assert(!ld_scroll_sampling_effective_cap(gp_off, sp_050, &cap));
    assert(!ld_scroll_sampling_effective_cap(gp_100, sp_off, &cap));
    assert(!ld_scroll_sampling_effective_cap(gp_100, sp_100, &cap));
    assert(!ld_scroll_sampling_effective_cap(gp_040, sp_050, &cap));
    assert(ld_scroll_sampling_effective_cap(gp_100, sp_050, &cap));
    assert(fabsf(cap - 0.50f) < 1e-6f);
    assert(ld_scroll_sampling_effective_cap(gp_100, sp_bad, &cap));
    assert(fabsf(cap - 0.50f) < 1e-6f);
}

static void test_scene_ring(void) {
    reset_state();
    uint8_t s = 99;
    assert(!ld_scroll_scene_lookup(0x1000, 0x2000, &s));
    assert(ld_scroll_scene_store(0x1000, 0x2000, 1));
    assert(ld_scroll_scene_lookup(0x1000, 0x2000, &s) && s == 1);
    assert(!ld_scroll_scene_lookup(0x1000, 0x2001, &s));
    assert(ld_scroll_scene_store(0x1000, 0x2000, 0));
    assert(ld_scroll_scene_lookup(0x1000, 0x2000, &s) && s == 0);
    /* Evict with 0 root */
    assert(!ld_scroll_scene_store(0x1000, 0, 1));
    assert(!ld_scroll_scene_lookup(0x1000, 0x2000, &s));
}

static void test_key_lifecycle_mirror_and_cleanup(void) {
    reset_state();
    _Alignas(16) uint8_t ctx1[1024], ctx2[1024];
    void *canvas1[4] = {ctx1, NULL, NULL, NULL};
    void *canvas2[4] = {ctx2, NULL, NULL, NULL};
    uint8_t filter[256], result[168];
    make_fake_filter(filter, -1, 3.0f, 3.0f, 1);

    /* Ensure private rate is disjoint from drawer namespace */
    assert((int32_t)LD_SCROLL_MOTION_PRIVATE_RATE_BITS < 0);
    assert(LD_SCROLL_MOTION_PRIVATE_RATE_BITS > UINT32_C(0x804c440a));

    /* Reserve first key for op 101 on ctx1 */
    struct ld_scroll_motion_tx tx;
    memset(&tx, 0, sizeof tx);
    assert(ld_scroll_motion_key_before(canvas1, filter, 101, 1, 0.50f, &tx));
    int32_t active_rate = 0;
    memcpy(&active_rate, filter + 0x34, 4);
    assert((uint32_t)active_rate == LD_SCROLL_MOTION_PRIVATE_RATE_BITS);
    assert(fabsf(ld_scroll_motion_compose_cap(1.0f) - 0.50f) < 1e-6f);
    assert(fabsf(ld_scroll_motion_compose_cap(0.40f) - 0.40f) < 1e-6f);

    /* Complete with matching returned key */
    memset(result, 0, sizeof result);
    memcpy(result + 88, &tx.key, sizeof tx.key);
    assert(ld_scroll_motion_key_after(&tx, true, result) == 1);
    int32_t restored_rate = 0;
    memcpy(&restored_rate, filter + 0x34, 4);
    assert(restored_rate == -1);
    assert(g_tls_scroll_keys.count == 1u);

    /* Second op 102 on ctx1, and op 103 on ctx2 */
    memset(&tx, 0, sizeof tx);
    assert(ld_scroll_motion_key_before(canvas1, filter, 102, 1, 0.50f, &tx));
    memcpy(result + 88, &tx.key, sizeof tx.key);
    assert(ld_scroll_motion_key_after(&tx, true, result) == 1);

    memset(&tx, 0, sizeof tx);
    assert(ld_scroll_motion_key_before(canvas2, filter, 103, 1, 0.50f, &tx));
    memcpy(result + 88, &tx.key, sizeof tx.key);
    assert(ld_scroll_motion_key_after(&tx, true, result) == 1);
    assert(g_tls_scroll_keys.count == 3u);

    /* SaveLayer stock Remove for op 101 on ctx1 mirrors to private entry */
    struct ld_drawer_parent_key stock_k = {.rate = -1, .id = 101, .window = 1, .r1 = 3, .r2 = 3};
    ld_scroll_cache_remove_hook(ctx1 + 872, &stock_k);
    assert(g_rm_calls == 2u); /* 1 mirrored private + 1 forwarded stock */
    assert((uint32_t)g_rm_keys[0].rate == LD_SCROLL_MOTION_PRIVATE_RATE_BITS && g_rm_keys[0].id == 101);
    assert(g_rm_keys[1].rate == -1 && g_rm_keys[1].id == 101);
    assert(g_tls_scroll_keys.count == 2u); /* op 102 (ctx1) and op 103 (ctx2) remain */

    /* Scale change during scrolling retires only ctx1's mismatched-scale entries */
    g_rm_calls = 0;
    g_tls_scroll_motion_active = 1;
    ld_scroll_sampling_publish(1, 0.35);
    ld_glass_sampling_publish(1, 0, 1.0);
    ld_scroll_motion_root_ingress(ctx1);
    assert(g_rm_calls == 1u && g_rm_caches[0] == ctx1 + 872 && g_rm_keys[0].id == 102);
    assert(g_tls_scroll_keys.count == 1u); /* ctx2 untouched */

    /* Stationary root ingress retires ctx2 */
    g_rm_calls = 0;
    g_tls_scroll_motion_active = 0;
    g_tls_scroll_ramp_from_shared = 0;
    g_tls_scroll_ramp_admit_limit = 0u;
    g_tls_scroll_ramp_draw_idx = 0u;
    g_tls_scroll_ramp_last_filter = NULL;
    g_tls_scroll_ramp_last_shared = 0;
    g_tls_scroll_ramp_cur_deferred = 0;
    g_tls_scroll_ramp_prev_deferred = 0;
    ld_scroll_motion_root_ingress(ctx2);
    assert(g_rm_calls == 1u && g_rm_caches[0] == ctx2 + 872 && g_rm_keys[0].id == 103);
    assert(g_tls_scroll_keys.count == 0u);
}

static void test_mismatch_restores_and_disables(void) {
    reset_state();
    _Alignas(16) uint8_t ctx[1024];
    void *canvas[4] = {ctx, NULL, NULL, NULL};
    uint8_t filter[256], result[168];
    make_fake_filter(filter, -1, 2.0f, 2.0f, 1);

    struct ld_scroll_motion_tx tx = {0};
    assert(ld_scroll_motion_key_before(canvas, filter, 55, 1, 0.50f, &tx));
    memset(result, 0, sizeof result);
    struct ld_drawer_parent_key wrong = tx.key;
    wrong.id = 999;
    memcpy(result + 88, &wrong, sizeof wrong);
    assert(ld_scroll_motion_key_after(&tx, true, result) == -1);
    int32_t restored_rate = 0;
    memcpy(&restored_rate, filter + 0x34, 4);
    assert(restored_rate == -1);
    assert(g_tls_scroll_keys.disabled == 1u);
    assert(!ld_scroll_motion_key_before(canvas, filter, 56, 1, 0.50f, &tx));
}

static void test_capacity_fail_closed(void) {
    reset_state();
    _Alignas(16) uint8_t ctx[1024];
    void *canvas[4] = {ctx, NULL, NULL, NULL};
    uint8_t filter[256], result[168];
    make_fake_filter(filter, -1, 2.0f, 2.0f, 1);
    for (unsigned i = 0; i < LD_SCROLL_KEY_CAPACITY; i++) {
        struct ld_scroll_motion_tx tx = {0};
        assert(ld_scroll_motion_key_before(canvas, filter, 1000 + i, 1, 0.50f, &tx));
        memset(result, 0, sizeof result);
        memcpy(result + 88, &tx.key, sizeof tx.key);
        assert(ld_scroll_motion_key_after(&tx, true, result) == 1);
    }
    struct ld_scroll_motion_tx extra = {0};
    assert(!ld_scroll_motion_key_before(canvas, filter, 99999, 1, 0.50f, &extra));
}

static void test_root_enter_exit_lifecycle(void) {
    reset_state();
    _Alignas(16) uint8_t ctx[1024];
    void *canvas[4] = {ctx, NULL, NULL, NULL};
    uint8_t filter[256], result[168];
    make_fake_filter(filter, -1, 3.0f, 3.0f, 1);

    g_orig_scroll_cache_remove = fake_remove;
    g_tls_scroll_pending_raster_valid = 1;
    g_tls_scroll_pending_raster_active = 1;
    int prev = ld_scroll_motion_root_enter(ctx);
    assert(prev == 0);
    assert(g_tls_scroll_motion_active == 1);
    assert(g_tls_scroll_pending_raster_valid == 0);
    assert(g_tls_scroll_pending_raster_active == 0);

    struct ld_scroll_motion_tx tx = {0};
    assert(ld_scroll_motion_key_before(canvas, filter, 777, 1, 0.50f, &tx));
    memset(result, 0, sizeof result);
    memcpy(result + 88, &tx.key, sizeof tx.key);
    assert(ld_scroll_motion_key_after(&tx, true, result) == 1);
    assert(g_tls_scroll_keys.count == 1u);

    ld_scroll_motion_root_exit(prev);
    assert(g_tls_scroll_motion_active == 0);

    /* Next present is stationary: root_enter clears active and retires owned key. */
    g_tls_scroll_pending_raster_valid = 1;
    g_tls_scroll_pending_raster_active = 0;
    prev = ld_scroll_motion_root_enter(ctx);
    assert(g_tls_scroll_motion_active == 0);
    assert(g_tls_scroll_keys.count == 0u);
    assert(g_rm_calls == 1u);
    ld_scroll_motion_root_exit(prev);
    g_orig_scroll_cache_remove = NULL;
}

static void test_shared_cache_eligibility(void) {
    reset_state();
    uint64_t gp_off = ld_glass_sampling_pack(0, 1, 1.0);
    uint64_t gp_100 = ld_glass_sampling_pack(1, 1, 1.0);
    uint64_t gp_030 = ld_glass_sampling_pack(1, 1, 0.30);
    uint64_t gp_025 = ld_glass_sampling_pack(1, 1, 0.25);
    uint64_t sp_off = ld_scroll_sampling_pack(0, 0.25);
    uint64_t sp_025 = ld_scroll_sampling_pack(1, 0.25);
    uint64_t sp_050 = ld_scroll_sampling_pack(1, 0.50);

    assert(ld_scroll_sampling_use_shared_cache(gp_030, sp_025));
    assert(ld_scroll_sampling_use_shared_cache(gp_100, sp_025));
    assert(!ld_scroll_sampling_use_shared_cache(gp_030, sp_050));
    assert(!ld_scroll_sampling_use_shared_cache(gp_030, sp_off));
    assert(!ld_scroll_sampling_use_shared_cache(gp_off, sp_025));
    assert(!ld_scroll_sampling_use_shared_cache(gp_025, sp_025));

    ld_scroll_sampling_publish(1, 0.25);
    g_tls_scroll_motion_active = 0;
    g_tls_scroll_ramp_from_shared = 0;
    g_tls_scroll_ramp_admit_limit = 0u;
    g_tls_scroll_ramp_draw_idx = 0u;
    g_tls_scroll_ramp_last_filter = NULL;
    g_tls_scroll_ramp_last_shared = 0;
    g_tls_scroll_ramp_cur_deferred = 0;
    g_tls_scroll_ramp_prev_deferred = 0;
    assert(!ld_scroll_motion_shared_eligible(gp_030));
    g_tls_scroll_motion_active = 1;
    assert(ld_scroll_motion_shared_eligible(gp_030));
    assert(ld_scroll_motion_shared_eligible(gp_100));
    assert(!ld_scroll_motion_shared_eligible(gp_025));
    assert(!ld_scroll_motion_shared_eligible(gp_off));
    ld_scroll_sampling_publish(1, 0.50);
    assert(!ld_scroll_motion_shared_eligible(gp_030));
    ld_scroll_sampling_publish(0, 0.25);
    assert(!ld_scroll_motion_shared_eligible(gp_030));
    g_tls_scroll_motion_active = 0;
    g_tls_scroll_ramp_from_shared = 0;
    g_tls_scroll_ramp_admit_limit = 0u;
    g_tls_scroll_ramp_draw_idx = 0u;
    g_tls_scroll_ramp_last_filter = NULL;
    g_tls_scroll_ramp_last_shared = 0;
    g_tls_scroll_ramp_cur_deferred = 0;
    g_tls_scroll_ramp_prev_deferred = 0;
}

static void test_recovery_ramp_math_and_lifecycle(void) {
    reset_state();
    ld_scroll_ramp_cancel();
    _Alignas(16) uint8_t ctx[1024];
    void *canvas[4] = {ctx, NULL, NULL, NULL};
    uint8_t filter[256], result[168];
    make_fake_filter(filter, -1, 3.0f, 3.0f, 1);
    ld_glass_sampling_publish(1, 1, 1.0);
    ld_scroll_sampling_publish(1, 0.25);

    const uint64_t t0 = UINT64_C(5000000000);
    /* Gap < 0.08 does NOT arm ramp */
    assert(!ld_scroll_ramp_arm_at(0.45f, 0.50f, t0));
    assert(!ld_scroll_ramp_needs_frame_at(t0));

    /* 0.25 -> 1.00: 7 geometric steps in (0.251, 1.00), duration 420ms */
    assert(ld_scroll_ramp_arm_at(0.25f, 1.00f, t0));
    assert(g_ld_scroll_ramp.steps == 7u);
    assert(g_ld_scroll_ramp.dur_ns == UINT64_C(420000000));
    assert(ld_scroll_ramp_needs_frame_at(t0));

    float prev_s = 0.25f;
    for (unsigned k = 0; k < 7u; k++) {
        uint64_t el = (g_ld_scroll_ramp.dur_ns * k + g_ld_scroll_ramp.dur_ns / 2u) / 7u;
        float s = ld_scroll_ramp_step_scale(0.25f, 1.00f, 7u, el, g_ld_scroll_ramp.dur_ns);
        assert(s > 0.251f && s < 1.00f);
        assert(s > prev_s);
        prev_s = s;
    }

    /* 0.25 -> 0.45: 4 steps */
    assert(ld_scroll_ramp_arm_at(0.25f, 0.45f, t0));
    assert(g_ld_scroll_ramp.steps == 4u);
    float s0_small = ld_scroll_ramp_step_scale(0.25f, 0.45f, 4u, 0, g_ld_scroll_ramp.dur_ns);
    assert(s0_small > 0.251f && s0_small < 0.45f);

    /* Full Raster lifecycle for 0.25 -> 1.00 with 3 cached surfaces (staggered retirement) */
    assert(ld_scroll_ramp_arm_at(0.25f, 1.00f, t0));
    g_tls_scroll_pending_raster_valid = 1;
    g_tls_scroll_pending_raster_active = 0;
    int prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(1000000), 0);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_RAMP);
    float cap0 = g_tls_scroll_motion_cap;
    assert(cap0 > 0.251f && cap0 < 0.40f);
    assert(!ld_scroll_motion_shared_eligible(ld_glass_sampling_snapshot()));
    struct ld_scroll_motion_tx tx = {0};
    for (uintptr_t id = 501; id <= 503; id++) {
        memset(&tx, 0, sizeof tx);
        assert(ld_scroll_motion_key_before_mode(canvas, filter, id, 1, cap0, &tx, LD_SCROLL_MODE_RAMP));
        memset(result, 0, sizeof result);
        memcpy(result + 88, &tx.key, sizeof tx.key);
        assert(ld_scroll_motion_key_after(&tx, true, result) == 1);
    }
    assert(g_tls_scroll_keys.count == 3u);
    ld_scroll_motion_root_exit(prev);

    /* Same step -> cache stays intact (0 evictions) */
    g_rm_calls = 0;
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(5000000), 0);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_RAMP);
    assert(fabsf(g_tls_scroll_motion_cap - cap0) < 1e-6f);
    assert(g_rm_calls == 0u && g_tls_scroll_keys.count == 3u);
    ld_scroll_motion_root_exit(prev);

    /* Step 1 -> staggered: evicts ONLY 1 mismatched key; remaining 2 reuse old scale_bits */
    g_rm_calls = 0;
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(70000000), 0);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_RAMP);
    float cap1 = g_tls_scroll_motion_cap;
    assert(cap1 > cap0);
    assert(g_rm_calls == 1u && g_tls_scroll_keys.count == 2u);
    assert(g_rm_keys[0].id == 501u);
    /* Re-acquire evicted 501 at cap1 */
    memset(&tx, 0, sizeof tx);
    assert(ld_scroll_motion_key_before_mode(canvas, filter, 501, 1, cap1, &tx, LD_SCROLL_MODE_RAMP));
    assert(fabsf(tx.cap_scale - cap1) < 1e-6f);
    memcpy(result + 88, &tx.key, sizeof tx.key);
    assert(ld_scroll_motion_key_after(&tx, true, result) == 1);
    /* Existing 502 and 503 reuse cap0 (no jump to stationary!) */
    for (uintptr_t id = 502; id <= 503; id++) {
        memset(&tx, 0, sizeof tx);
        assert(ld_scroll_motion_key_before_mode(canvas, filter, id, 1, cap1, &tx, LD_SCROLL_MODE_RAMP));
        assert(fabsf(tx.cap_scale - cap0) < 1e-6f);
        memcpy(result + 88, &tx.key, sizeof tx.key);
        assert(ld_scroll_motion_key_after(&tx, true, result) == 1);
    }
    assert(g_tls_scroll_keys.count == 3u);
    ld_scroll_motion_root_exit(prev);

    /* After dur_ns -> enters FINISHING mode, retires 1 key/frame until count == 0 */
    g_rm_calls = 0;
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(430000000), 0);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_FINISHING);
    assert(g_rm_calls == 1u && g_tls_scroll_keys.count == 2u);
    assert(ld_scroll_ramp_needs_frame_at(t0 + UINT64_C(430000000)));
    /* Retired key (502) returns 0 (graduates to stationary); unretired 503 reuses cap0; 501 reuses cap1 */
    memset(&tx, 0, sizeof tx);
    assert(!ld_scroll_motion_key_before_mode(canvas, filter, 502, 1, 0.50f, &tx, LD_SCROLL_MODE_FINISHING));
    memset(&tx, 0, sizeof tx);
    assert(ld_scroll_motion_key_before_mode(canvas, filter, 503, 1, 0.50f, &tx, LD_SCROLL_MODE_FINISHING));
    assert(fabsf(tx.cap_scale - cap0) < 1e-6f);
    memcpy(result + 88, &tx.key, sizeof tx.key);
    assert(ld_scroll_motion_key_after(&tx, true, result) == 1);
    ld_scroll_motion_root_exit(prev);

    /* Next finishing frame evicts 1 more (still 1 left, still pumping) */
    g_rm_calls = 0;
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(438000000), 0);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_FINISHING);
    assert(g_rm_calls == 1u && g_tls_scroll_keys.count == 1u);
    assert(ld_scroll_ramp_needs_frame_at(t0 + UINT64_C(438000000)));
    ld_scroll_motion_root_exit(prev);

    /* Final finishing frame evicts last key and stops pumping */
    g_rm_calls = 0;
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(446000000), 0);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_FINISHING);
    assert(g_rm_calls == 1u && g_tls_scroll_keys.count == 0u);
    assert(!ld_scroll_ramp_needs_frame_at(t0 + UINT64_C(446000000)));
    ld_scroll_motion_root_exit(prev);

    /* Epoch idempotency for icon-return early ramp */
    ld_scroll_ramp_cancel();
    assert(ld_scroll_ramp_arm_rf_epoch_at(5u, 1.00f, t0) == 1);
    assert(ld_scroll_ramp_arm_rf_epoch_at(5u, 1.00f, t0 + UINT64_C(100000000)) == 0);
    /* Complete epoch 5 ramp (no cached keys -> completes on first finishing ingress) */
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(430000000), 0);
    ld_scroll_motion_root_exit(prev);
    assert(!ld_scroll_ramp_needs_frame_at(t0 + UINT64_C(430000000)));
    assert(ld_scroll_ramp_arm_rf_epoch_at(5u, 1.00f, t0 + UINT64_C(440000000)) == 0);
    /* New epoch 6 arms cleanly */
    assert(ld_scroll_ramp_arm_rf_epoch_at(6u, 1.00f, t0 + UINT64_C(450000000)) == 1);

    /* UI scroll tail classifier */
    struct ld_scroll_ui_tracker st = {0};
    /* Slow drag start stays ACTIVE */
    assert(ld_scroll_ui_classify_motion(1, 0, 0.00, &st) == LD_SCROLL_UI_ACTIVE);
    assert(ld_scroll_ui_classify_motion(1, 0, 0.10, &st) == LD_SCROLL_UI_ACTIVE);
    /* Fast tail at 0.06 with high velocity (> 0.008) stays ACTIVE */
    st = (struct ld_scroll_ui_tracker){0};
    assert(ld_scroll_ui_classify_motion(1, 0, 0.45, &st) == LD_SCROLL_UI_ACTIVE);
    assert(ld_scroll_ui_classify_motion(1, 0, 0.09, &st) == LD_SCROLL_UI_ACTIVE);
    assert(ld_scroll_ui_classify_motion(1, 0, 0.055, &st) == LD_SCROLL_UI_ACTIVE);
    /* Normal swipe enters START_RAMP at <= 0.06 with velocity <= 0.008, stays RAMPING, IDLE on stop */
    st = (struct ld_scroll_ui_tracker){0};
    assert(ld_scroll_ui_classify_motion(1, 0, 0.05, &st) == LD_SCROLL_UI_ACTIVE);
    assert(ld_scroll_ui_classify_motion(1, 0, 0.45, &st) == LD_SCROLL_UI_ACTIVE);
    assert(ld_scroll_ui_classify_motion(1, 0, 0.065, &st) == LD_SCROLL_UI_ACTIVE);
    assert(ld_scroll_ui_classify_motion(1, 0, 0.059, &st) == LD_SCROLL_UI_START_RAMP);
    assert(ld_scroll_ui_classify_motion(1, 0, 0.04, &st) == LD_SCROLL_UI_RAMPING);
    assert(ld_scroll_ui_classify_motion(0, 0, 0.00, &st) == LD_SCROLL_UI_IDLE);
    /* Re-drag during tail preempts back to ACTIVE (> 0.10 or delta > +0.006) */
    st = (struct ld_scroll_ui_tracker){0};
    assert(ld_scroll_ui_classify_motion(1, 0, 0.35, &st) == LD_SCROLL_UI_ACTIVE);
    assert(ld_scroll_ui_classify_motion(1, 0, 0.062, &st) == LD_SCROLL_UI_ACTIVE);
    assert(ld_scroll_ui_classify_motion(1, 0, 0.056, &st) == LD_SCROLL_UI_START_RAMP);
    assert(ld_scroll_ui_classify_motion(1, 0, 0.050, &st) == LD_SCROLL_UI_RAMPING);
    assert(ld_scroll_ui_classify_motion(1, 0, 0.060, &st) == LD_SCROLL_UI_ACTIVE);
    st = (struct ld_scroll_ui_tracker){0};
    assert(ld_scroll_ui_classify_motion(1, 0, 0.35, &st) == LD_SCROLL_UI_ACTIVE);
    assert(ld_scroll_ui_classify_motion(1, 0, 0.058, &st) == LD_SCROLL_UI_ACTIVE);
    assert(ld_scroll_ui_classify_motion(1, 0, 0.052, &st) == LD_SCROLL_UI_START_RAMP);
    assert(ld_scroll_ui_classify_motion(1, 0, 0.11, &st) == LD_SCROLL_UI_ACTIVE);
    /* Short nudge falls back to START_RAMP at stop */
    st = (struct ld_scroll_ui_tracker){0};
    assert(ld_scroll_ui_classify_motion(1, 0, 0.05, &st) == LD_SCROLL_UI_ACTIVE);
    assert(ld_scroll_ui_classify_motion(1, 0, 0.10, &st) == LD_SCROLL_UI_ACTIVE);
    assert(ld_scroll_ui_classify_motion(0, 0, 0.00, &st) == LD_SCROLL_UI_START_RAMP);
    /* Overscroll stays ACTIVE and falls back to START_RAMP at stop */
    st = (struct ld_scroll_ui_tracker){0};
    assert(ld_scroll_ui_classify_motion(1, 1, 0.08, &st) == LD_SCROLL_UI_ACTIVE);
    assert(ld_scroll_ui_classify_motion(1, 1, 0.04, &st) == LD_SCROLL_UI_ACTIVE);
    assert(ld_scroll_ui_classify_motion(0, 0, 0.00, &st) == LD_SCROLL_UI_START_RAMP);

    /* Preemption by rf_flying cancels ramp immediately */
    assert(ld_scroll_ramp_arm_at(0.25f, 1.00f, t0));
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(10000000), 1);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_OFF);
    assert(!ld_scroll_ramp_needs_frame_at(t0 + UINT64_C(10000000)));
    ld_scroll_motion_root_exit(prev);

    /* Preemption by scroll cancels ramp immediately */
    assert(ld_scroll_ramp_arm_at(0.25f, 1.00f, t0));
    g_tls_scroll_pending_raster_valid = 1;
    g_tls_scroll_pending_raster_active = 1;
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(10000000), 0);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_SCROLL);
    assert(!ld_scroll_ramp_needs_frame_at(t0 + UINT64_C(10000000)));
    ld_scroll_motion_root_exit(prev);

    /* Hard cap safety expiry if Raster never runs */
    assert(ld_scroll_ramp_arm_at(0.25f, 1.00f, t0));
    assert(ld_scroll_ramp_needs_frame_at(t0 + LD_SCROLL_RAMP_HARD_CAP_NS));
    assert(!ld_scroll_ramp_needs_frame_at(t0 + LD_SCROLL_RAMP_HARD_CAP_NS + 1u));
}

static void test_staggered_ramp_admission(void) {
    reset_state();
    ld_scroll_ramp_cancel();
    _Alignas(16) uint8_t ctx[1024];
    void *canvas[4] = {ctx, NULL, NULL, NULL};
    uint8_t filter[256], result[168];
    make_fake_filter(filter, -1, 3.0f, 3.0f, 1);
    uint8_t f0[8] = {0}, f1[8] = {1}, f2[8] = {2};
    uint64_t gp = ld_glass_sampling_pack(1, 1, 0.75);
    ld_glass_sampling_publish(1, 1, 0.75);
    ld_scroll_sampling_publish(1, 0.25);

    const uint64_t t0 = UINT64_C(9000000000);
    assert(ld_scroll_ramp_arm_at(0.25f, 0.75f, t0));
    assert(g_ld_scroll_ramp.admitted_limit == 0u);

    /* Frame 0: admit_limit advances 0 -> 1; f0 admitted (and repeat pointer reuses result), f1/f2 deferred */
    int prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(1000000), 0);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_RAMP);
    assert(g_tls_scroll_ramp_from_shared == 1);
    assert(g_tls_scroll_ramp_admit_limit == 1u);
    assert(!ld_scroll_motion_shared_eligible_for(gp, f0));
    assert(!ld_scroll_motion_shared_eligible_for(gp, f0)); /* Acquire repeat for same filter */
    assert(ld_scroll_motion_shared_eligible_for(gp, f1));
    assert(ld_scroll_motion_shared_eligible_for(gp, f2));
    /* Cache f0 at cap0 */
    float cap0 = g_tls_scroll_motion_cap;
    struct ld_scroll_motion_tx tx = {0};
    assert(ld_scroll_motion_key_before_mode(canvas, filter, 601, 1, cap0, &tx, LD_SCROLL_MODE_RAMP));
    memset(result, 0, sizeof result);
    memcpy(result + 88, &tx.key, sizeof tx.key);
    assert(ld_scroll_motion_key_after(&tx, true, result) == 1);
    ld_scroll_motion_root_exit(prev);
    assert(g_tls_scroll_ramp_prev_deferred == 1);

    /* Frame 1 (same step, 0 retirements): admit_limit advances 1 -> 2 */
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(8000000), 0);
    assert(g_tls_scroll_ramp_admit_limit == 2u);
    assert(!ld_scroll_motion_shared_eligible_for(gp, f0));
    assert(!ld_scroll_motion_shared_eligible_for(gp, f1));
    assert(ld_scroll_motion_shared_eligible_for(gp, f2));
    ld_scroll_motion_root_exit(prev);

    /* Frame 2 (step change retires f0 -> removed == 1): admit_limit MUST NOT advance (stays 2) */
    g_rm_calls = 0;
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(80000000), 0);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_RAMP);
    assert(g_tls_scroll_motion_cap > cap0);
    assert(g_rm_calls == 1u && g_tls_scroll_keys.count == 0u);
    assert(g_tls_scroll_ramp_admit_limit == 2u);
    assert(!ld_scroll_motion_shared_eligible_for(gp, f0));
    assert(!ld_scroll_motion_shared_eligible_for(gp, f1));
    assert(ld_scroll_motion_shared_eligible_for(gp, f2));
    ld_scroll_motion_root_exit(prev);

    /* Frame 3 (no retirement): admit_limit advances 2 -> 3; all 3 admitted */
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(88000000), 0);
    assert(g_tls_scroll_ramp_admit_limit == 3u);
    assert(!ld_scroll_motion_shared_eligible_for(gp, f0));
    assert(!ld_scroll_motion_shared_eligible_for(gp, f1));
    assert(!ld_scroll_motion_shared_eligible_for(gp, f2));
    ld_scroll_motion_root_exit(prev);
    assert(g_tls_scroll_ramp_prev_deferred == 0);

    /* FINISHING graduates remaining deferred surfaces 1/frame before stopping needs_frame */
    ld_scroll_ramp_cancel();
    assert(ld_scroll_ramp_arm_at(0.25f, 0.75f, t0));
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(1000000), 0);
    assert(g_tls_scroll_ramp_admit_limit == 1u);
    assert(!ld_scroll_motion_shared_eligible_for(gp, f0));
    assert(ld_scroll_motion_shared_eligible_for(gp, f1));
    assert(ld_scroll_motion_shared_eligible_for(gp, f2));
    ld_scroll_motion_root_exit(prev);

    /* Jump past dur_ns -> FINISHING, rem==0, prev_deferred==1 -> advances 1 -> 2, still pumping */
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(400000000), 0);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_FINISHING);
    assert(g_tls_scroll_ramp_admit_limit == 2u);
    assert(!ld_scroll_motion_shared_eligible_for(gp, f0));
    assert(!ld_scroll_motion_shared_eligible_for(gp, f1));
    assert(ld_scroll_motion_shared_eligible_for(gp, f2));
    assert(ld_scroll_ramp_needs_frame_at(t0 + UINT64_C(400000000)));
    ld_scroll_motion_root_exit(prev);

    /* Next FINISHING frame: advances 2 -> 3, all admitted (prev_deferred -> 0), still pumping */
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(408000000), 0);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_FINISHING);
    assert(g_tls_scroll_ramp_admit_limit == 3u);
    assert(!ld_scroll_motion_shared_eligible_for(gp, f0));
    assert(!ld_scroll_motion_shared_eligible_for(gp, f1));
    assert(!ld_scroll_motion_shared_eligible_for(gp, f2));
    assert(ld_scroll_ramp_needs_frame_at(t0 + UINT64_C(408000000)));
    ld_scroll_motion_root_exit(prev);

    /* Final FINISHING frame: prev_deferred==0 -> finishes and stops pumping */
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(416000000), 0);
    assert(!ld_scroll_ramp_needs_frame_at(t0 + UINT64_C(416000000)));
    ld_scroll_motion_root_exit(prev);

    /* 0.50 -> 1.00 (from_shared == 0) never returns shared=1 */
    ld_scroll_ramp_cancel();
    ld_glass_sampling_publish(1, 1, 1.00);
    uint64_t gp100 = ld_glass_sampling_snapshot();
    assert(ld_scroll_ramp_arm_at(0.50f, 1.00f, t0));
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(1000000), 0);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_RAMP);
    assert(g_tls_scroll_ramp_from_shared == 0);
    assert(!ld_scroll_motion_shared_eligible_for(gp100, f0));
    assert(!ld_scroll_motion_shared_eligible_for(gp100, f1));
    assert(!ld_scroll_motion_shared_eligible_for(gp100, f2));
    ld_scroll_motion_root_exit(prev);
}

static void test_phone_boot_quality_is_motion_baseline(void) {
    reset_state();
    g_ld_prismal_sampling_required=1;
    g_ld_compose_sampling_capability=LD_SAMPLING_PHONE_MOTION;
    g_ld_phone_sampling_boot_policy=ld_glass_sampling_pack(1,0,1.0);
    /* Live settings change cannot change the boot-fixed normal quality. */
    ld_glass_sampling_publish(1,0,0.25);
    ld_scroll_sampling_publish(1,0.5);
    float cap=0;
    assert(ld_scroll_sampling_effective_cap(ld_glass_sampling_effective_snapshot(),
        ld_scroll_sampling_snapshot(),&cap) && cap==0.5f);
    g_ld_phone_sampling_boot_policy=ld_glass_sampling_pack(1,0,0.25);
    assert(!ld_scroll_sampling_effective_cap(ld_glass_sampling_effective_snapshot(),
        ld_scroll_sampling_snapshot(),&cap));
    g_ld_prismal_sampling_required=0;
    g_ld_compose_sampling_capability=LD_SAMPLING_NOT_CHECKED;
    ld_glass_sampling_publish(0,1,1.0);
}
static void test_symmetric_entry_ramp_down(void) {
    reset_state();
    ld_scroll_ramp_cancel();
    memset(&g_tls_scroll_entry, 0, sizeof g_tls_scroll_entry);
    ld_glass_sampling_publish(1, 1, 1.00);
    ld_scroll_sampling_publish(1, 0.25);
    void *ctx = (void *)0x6000;
    uint64_t t0 = UINT64_C(2000000000);

    /* Monotonic geometric step-down 1.00 -> 0.25 */
    float prev_s = 1.00f;
    for (unsigned k = 0; k < 5u; k++) {
        uint64_t el = (k * UINT64_C(120000000)) / 5u + UINT64_C(1000000);
        float s = ld_scroll_entry_step_scale(1.00f, 0.25f, 5u, el, UINT64_C(120000000));
        assert(s < prev_s && s > 0.251f);
        prev_s = s;
    }

    /* Live root_enter_at lifecycle: starts in RAMP stepping down, then settles into SCROLL */
    g_tls_scroll_pending_raster_valid = 1;
    g_tls_scroll_pending_raster_active = 1;
    int prev = ld_scroll_motion_root_enter_at(ctx, t0, 0);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_RAMP);
    float c0 = g_tls_scroll_motion_cap;
    assert(c0 < 1.00f && c0 > 0.70f);
    ld_scroll_motion_root_exit(prev);

    g_tls_scroll_pending_raster_valid = 1;
    g_tls_scroll_pending_raster_active = 1;
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(60000000), 0);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_RAMP);
    assert(g_tls_scroll_motion_cap < c0 && g_tls_scroll_motion_cap > 0.251f);
    ld_scroll_motion_root_exit(prev);

    g_tls_scroll_pending_raster_valid = 1;
    g_tls_scroll_pending_raster_active = 1;
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(130000000), 0);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_SCROLL);
    ld_scroll_motion_root_exit(prev);

    /* Stopping scroll resets entry state */
    g_tls_scroll_pending_raster_valid = 1;
    g_tls_scroll_pending_raster_active = 0;
    prev = ld_scroll_motion_root_enter_at(ctx, t0 + UINT64_C(150000000), 0);
    assert(g_tls_scroll_motion_active == LD_SCROLL_MODE_OFF);
    assert(!g_tls_scroll_entry.started && !g_tls_scroll_entry.active);
    ld_scroll_motion_root_exit(prev);
}
int main(void) {
    test_effective_cap_gating();
    test_phone_boot_quality_is_motion_baseline();
    test_shared_cache_eligibility();
    test_scene_ring();
    test_key_lifecycle_mirror_and_cleanup();
    test_mismatch_restores_and_disables();
    test_capacity_fail_closed();
    test_root_enter_exit_lifecycle();
    test_recovery_ramp_math_and_lifecycle();
    test_staggered_ramp_admission();
    test_symmetric_entry_ramp_down();
    printf("scroll_motion_cap_test: PASS\n");
    return 0;
}
