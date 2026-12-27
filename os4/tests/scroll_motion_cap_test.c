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
int main(void) {
    test_effective_cap_gating();
    test_phone_boot_quality_is_motion_baseline();
    test_shared_cache_eligibility();
    test_scene_ring();
    test_key_lifecycle_mirror_and_cleanup();
    test_mismatch_restores_and_disables();
    test_capacity_fail_closed();
    test_root_enter_exit_lifecycle();
    printf("scroll_motion_cap_test: PASS\n");
    return 0;
}
