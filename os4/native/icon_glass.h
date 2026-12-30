#ifndef LD_ICON_GLASS_H
#define LD_ICON_GLASS_H

#include "dart_heap.h"
#include "icon_glass_fingerprints.h"
#include "icon_paint_scale.h"
#include "sha256_region.h"

#include <math.h>
#include <sys/uio.h>
#include <sys/syscall.h>
#include <unistd.h>

__attribute__((used)) static void *g_orig_icon_glass_enabled;
__attribute__((used)) static void *g_orig_icon_glass_size;
__attribute__((used)) static void *g_orig_icon_paint_scale_body;
__attribute__((used)) static void *g_orig_icon_paint_scale_common;
static int g_icon_paint_scale_attested;
static int g_icon_paint_scale_ready;
static uintptr_t g_icon_paint_scale_body_site;
static uintptr_t g_icon_paint_scale_common_site;
static uint32_t g_icon_paint_scale_cid;
static uint32_t g_icon_paint_box_cid;
static size_t g_icon_paint_align_pp_off;
__attribute__((used)) static void *g_orig_icon_glass_radius;
__attribute__((used)) static void *g_orig_icon_glass_radius_b;
__attribute__((used)) static void *g_orig_icon_glass_bdi;
__attribute__((used)) static void *g_orig_icon_glass_wrap;
__attribute__((used)) static int g_icon_glass_installed;
__attribute__((used)) static int g_icon_glass_radius_installed;
__attribute__((used)) static int g_icon_glass_container_patched;
__attribute__((used)) static void *g_orig_icon_glass_flight;
__attribute__((used)) static void *g_orig_icon_glass_dock_scale;
__attribute__((used)) static void *g_orig_icon_glass_ws_dock_scale;
__attribute__((used)) static uintptr_t g_getstream_add_rt;
__attribute__((used)) static volatile unsigned g_icon_glass_flag_calls;
__attribute__((used)) static volatile unsigned g_icon_glass_radius_calls;
static volatile uint64_t g_dock_scaled_icon_bits;

static inline void ld_icon_store_dock_size(double d)
{
    if (d > 1.0 && d < 256.0 && isfinite(d)) {
        uint64_t bits = 0;
        memcpy(&bits, &d, sizeof bits);
        __atomic_store_n(&g_dock_scaled_icon_bits, bits, __ATOMIC_RELAXED);
    }
}

static inline double ld_icon_get_dock_size(void)
{
    uint64_t bits = __atomic_load_n(&g_dock_scaled_icon_bits, __ATOMIC_RELAXED);
    if (!bits) return 0.0;
    double d = 0.0;
    memcpy(&d, &bits, sizeof d);
    return (d > 1.0 && d < 256.0 && isfinite(d)) ? d : 0.0;
}

enum { LD_ICON_SIZE_CACHE_N = 64 };
struct ld_icon_size_entry {
    uintptr_t ctx;
    double min_dim;
    double scale;
};
static struct ld_icon_size_entry g_icon_size_cache[LD_ICON_SIZE_CACHE_N];
static volatile unsigned g_icon_size_cache_idx;

static inline void ld_icon_cache_size(uintptr_t ctx, double w, double h, double s)
{
    if (!ctx || !isfinite(w) || !isfinite(h) || !(w > 0.0) || !(h > 0.0)) return;
    double min_dim = (w < h) ? w : h;
    double scale = (s > 0.0 && isfinite(s)) ? s : 1.0;
    unsigned idx = __atomic_fetch_add(&g_icon_size_cache_idx, 1, __ATOMIC_RELAXED) % LD_ICON_SIZE_CACHE_N;
    g_icon_size_cache[idx].ctx = ctx;
    g_icon_size_cache[idx].min_dim = min_dim;
    g_icon_size_cache[idx].scale = scale;
}

static inline bool ld_icon_lookup_size(uintptr_t ctx, double *out_min_dim, double *out_scale)
{
    if (!ctx) return false;
    unsigned cur = __atomic_load_n(&g_icon_size_cache_idx, __ATOMIC_RELAXED);
    for (unsigned i = 0; i < LD_ICON_SIZE_CACHE_N; i++) {
        unsigned slot = (cur - 1u - i) % LD_ICON_SIZE_CACHE_N;
        if (g_icon_size_cache[slot].ctx == ctx) {
            *out_min_dim = g_icon_size_cache[slot].min_dim;
            *out_scale = g_icon_size_cache[slot].scale;
            return true;
        }
    }
    return false;
}
__attribute__((used)) static int g_icon_glass_state_logged;

/* Dart's local Hero flight carries the native glass background with the icon.
 * The SF bitmap flight only contains the resource image. Select local mode at
 * capability initialization, so native source hiding and completion remain
 * paired; changing canUseSfMode after driver setup produces duplicate icons.
 * Installed only for enabled icon glass. The getter caches this result for
 * the Launcher process, matching the restart required by material settings. */
__attribute__((used,naked)) static void repl_icon_glass_local_flight(void)
{
    __asm__ volatile("add x0,x22,#0x30\nret\n");
}

static int __attribute__((unused)) ld_icon_body_matches(uintptr_t base,uintptr_t start,size_t size,const unsigned char expected[32])
{
    unsigned char body[1024],digest[32];
    if(size>sizeof body || !ld_read_heap(base+start,body,size)) return 0;
    struct ld_sha256 sha; ld_sha256_init(&sha); ld_sha256_update(&sha,body,size); ld_sha256_final(&sha,digest);
    return memcmp(digest,expected,sizeof digest)==0;
}

static uintptr_t ld_icon_decode_compressed(struct ld_dart_context *c,uint32_t value)
{
    if(!(value&1) || value==(uint32_t)c->x[22]) return 0;
    return (uintptr_t)value+(c->x[28]<<32);
}

static uint32_t ld_icon_owner_class_id(uintptr_t object)
{
    uint64_t header=0;
    if(!object || object<1 || !ld_read_heap(object-1,&header,sizeof header)) return UINT32_MAX;
    return (uint32_t)((header>>12)&0xfffff);
}

static uint32_t g_off_owner_ctrl = 0x2bu;
static uint32_t g_off_ctrl_info = 0x14bu;
static uint32_t g_off_info_container = 0x47u;
static uint32_t g_off_ctrl_rx = 0x10bu;
static uint32_t g_off_ctrl_rx_common = 0u;
static uint32_t g_off_rx_subject = 0x0bu;
static uint32_t g_off_rx_val = 0x13u;
static uint32_t g_off_getx_singl = 0u;
static uint32_t g_off_map_data = 0x0fu;
static uint32_t g_off_ibf_dep = 0x13u;

static void ld_resolve_icon_field_offsets(uintptr_t bdi_rt, uintptr_t body_rt,
                                          uintptr_t common_rt,
                                          uintptr_t getx_find_rt, size_t getx_find_sz)
{
    if (bdi_rt && executable_range(bdi_rt, 64 * sizeof(uint32_t))) {
        const uint32_t *w = (const uint32_t *)bdi_rt;
        for (size_t i = 0; i + 5 < 64; i++) {
            if ((w[i] & 0xffe00fffu) == 0xb8400001u &&
                w[i + 1] == 0x8b1c8021u &&
                (w[i + 2] & 0xffe0001fu) == 0xd2800011u &&
                w[i + 3] == 0xb8716822u &&
                w[i + 4] == 0x8b1c8042u &&
                (w[i + 5] & 0xffe00fffu) == 0xf8400041u) {
                g_off_owner_ctrl = (w[i] >> 12) & 0x1ffu;
                g_off_ctrl_info = (w[i + 2] >> 5) & 0xffffu;
                g_off_info_container = (w[i + 5] >> 12) & 0x1ffu;
                break;
            }
        }
    }
    if (body_rt && executable_range(body_rt, 32 * sizeof(uint32_t))) {
        const uint32_t *w = (const uint32_t *)body_rt;
        for (size_t i = 0; i + 4 < 32; i++) {
            if ((w[i] & 0xffe0001fu) == 0xd2800011u &&
                w[i + 1] == 0xb8716820u &&
                w[i + 2] == 0x8b1c8000u &&
                w[i + 3] == 0xaa0003e1u &&
                (w[i + 4] & 0xfc000000u) == 0x94000000u) {
                g_off_ctrl_rx = (w[i] >> 5) & 0xffffu;
                int32_t imm26 = (int32_t)(w[i + 4] << 6) >> 6;
                uintptr_t getter_rt = (uintptr_t)&w[i + 4] + (intptr_t)imm26 * 4;
                if (executable_range(getter_rt, 24 * sizeof(uint32_t))) {
                    const uint32_t *gw = (const uint32_t *)getter_rt;
                    for (size_t j = 0; j + 5 < 24; j++) {
                        if ((gw[j] & 0xffe00fffu) == 0xb8400002u &&
                            gw[j + 1] == 0x8b1c8042u &&
                            (gw[j + 4] & 0xffe00fffu) == 0xb8400020u &&
                            gw[j + 5] == 0x8b1c8000u) {
                            g_off_rx_subject = (gw[j] >> 12) & 0x1ffu;
                            g_off_rx_val = (gw[j + 4] >> 12) & 0x1ffu;
                            break;
                        }
                    }
                }
                break;
            }
        }
    }
    if (common_rt && executable_range(common_rt, 32 * sizeof(uint32_t))) {
        const uint32_t *w = (const uint32_t *)common_rt;
        for (size_t i = 0; i + 3 < 32; i++) {
            if ((w[i] & 0xffe0001fu) == 0xd2800011u &&
                w[i + 1] == 0xb8716801u &&
                w[i + 2] == 0x8b1c8021u &&
                (w[i + 3] & 0xfc000000u) == 0x94000000u) {
                g_off_ctrl_rx_common = (w[i] >> 5) & 0xffffu;
                break;
            }
        }
    }
    if (getx_find_rt && getx_find_sz >= 32 * sizeof(uint32_t)) {
        size_t n = getx_find_sz / sizeof(uint32_t);
        if (n > 160u) n = 160u;
        if (executable_range(getx_find_rt, n * sizeof(uint32_t))) {
            const uint32_t *w = (const uint32_t *)getx_find_rt;
            for (size_t j = 0; j + 1 < n; j++) {
                if (w[j] == 0xf9403f40u && (w[j + 1] & 0xffc003ffu) == 0xf9400000u) {
                    g_off_getx_singl = ((w[j + 1] >> 10) & 0xfffu) * 8u;
                    size_t k_end = (j + 24u < n) ? (j + 24u) : n;
                    for (size_t k = j + 2u; k < k_end; k++) {
                        if ((w[k] & 0xffe00fffu) == 0xb8400002u) {
                            g_off_map_data = (w[k] >> 12) & 0x1ffu;
                            size_t m_end = (k + 28u < n) ? (k + 28u) : n;
                            for (size_t m = k + 1u; m + 1 < m_end; m++) {
                                if ((w[m] & 0xffe00fffu) == 0xf84003a1u &&
                                    (w[m + 1] & 0xfc000000u) == 0x94000000u) {
                                    int32_t imm26 = (int32_t)(w[m + 1] << 6) >> 6;
                                    uintptr_t tgt = (uintptr_t)&w[m + 1] + (intptr_t)imm26 * 4;
                                    if (executable_range(tgt, 16 * sizeof(uint32_t))) {
                                        const uint32_t *tw = (const uint32_t *)tgt;
                                        for (size_t t = 0; t + 2 < 16; t++) {
                                            if ((tw[t] & 0xffe00fffu) == 0xb8400001u &&
                                                tw[t + 1] == 0x8b1c8021u &&
                                                tw[t + 2] == 0x6b16003fu) {
                                                g_off_ibf_dep = (tw[t] >> 12) & 0x1ffu;
                                                break;
                                            }
                                        }
                                    }
                                    break;
                                }
                            }
                            break;
                        }
                    }
                    break;
                }
            }
        }
    }
    ld_blog("icon glass dynamic offsets: ctrl=0x%x info=0x%x container=0x%x rx=0x%x rx_common=0x%x subj=0x%x val=0x%x singl=0x%x map_data=0x%x ibf_dep=0x%x",
            g_off_owner_ctrl, g_off_ctrl_info, g_off_info_container,
            g_off_ctrl_rx, g_off_ctrl_rx_common, g_off_rx_subject, g_off_rx_val,
            g_off_getx_singl, g_off_map_data, g_off_ibf_dep);
}

enum { LD_ICON_CTRL_TYPES_MAX = 8 };
struct ld_icon_ctrl_type {
    uint32_t ctrl_cid;
    uint32_t info_off;
    uint32_t rx_off;
    uint32_t rx_cid;
    uint32_t subj_cid;
};
static struct ld_icon_ctrl_type g_icon_ctrl_types[LD_ICON_CTRL_TYPES_MAX];

static bool ld_icon_lookup_ctrl_type(uint32_t ctrl_cid, struct ld_icon_ctrl_type *out)
{
    if (ctrl_cid == 0 || ctrl_cid == UINT32_MAX) return false;
    for (int i = 0; i < LD_ICON_CTRL_TYPES_MAX; i++) {
        uint32_t cur = __atomic_load_n(&g_icon_ctrl_types[i].ctrl_cid, __ATOMIC_ACQUIRE);
        if (cur == 0) break;
        if (cur == ctrl_cid) {
            if (out) *out = g_icon_ctrl_types[i];
            return true;
        }
    }
    return false;
}

static bool ld_icon_is_hotseat_owner(struct ld_dart_context *c, uintptr_t owner)
{
    if (!c || !owner || owner < 1) return false;
    uint32_t ctrl_comp = 0, info_comp = 0;
    if (!ld_read_heap(owner + g_off_owner_ctrl, &ctrl_comp, sizeof ctrl_comp)) return false;
    uintptr_t ctrl = ld_icon_decode_compressed(c, ctrl_comp);
    if (!ctrl || ctrl < 1) return false;
    uint32_t info_off = g_off_ctrl_info;
    struct ld_icon_ctrl_type t;
    if (ld_icon_lookup_ctrl_type(ld_icon_owner_class_id(ctrl), &t) && t.info_off != 0) {
        info_off = t.info_off;
    }
    if (!ld_read_heap(ctrl + info_off, &info_comp, sizeof info_comp)) return false;
    uintptr_t info = ld_icon_decode_compressed(c, info_comp);
    if (!info || info < 1) return false;
    int64_t container = 0;
    if (!ld_read_heap(info + g_off_info_container, &container, sizeof container)) return false;
    return container == -101 || container == -102 || container == -103 ||
           container == -105 || container == -106;
}

static bool ld_icon_owner_allowed(uint32_t cid);

enum { LD_HOTSEAT_RX_MAX = 64, LD_WS_RX_MAX = 192 };
struct ld_hotseat_rx_entry {
    uintptr_t rx;
    uint32_t rx_cid;
    uint32_t subj_cid;
};
static struct ld_hotseat_rx_entry g_hotseat_rx_cache[LD_HOTSEAT_RX_MAX];
static struct ld_hotseat_rx_entry g_ws_rx_cache[LD_WS_RX_MAX];

static inline uintptr_t ld_icon_decode_comp_raw(uint32_t value, uint64_t x22, uint64_t x28)
{
    if (!(value & 1u) || value == (uint32_t)x22) return 0;
    return (uintptr_t)value + (x28 << 32);
}

static void ld_icon_learn_ctrl_type(uintptr_t ctrl, uint32_t info_off, uint32_t rx_off,
                                    uint64_t x22, uint64_t x28)
{
    if (!ctrl || !(ctrl & 1u) || ctrl == (uintptr_t)x22 || !info_off || !rx_off) return;
    uint32_t ctrl_cid = ld_icon_owner_class_id(ctrl);
    if (ctrl_cid == 0 || ctrl_cid == UINT32_MAX) return;
    if (ld_icon_lookup_ctrl_type(ctrl_cid, NULL)) return;
    uint32_t rx_w = 0, subj_w = 0;
    if (!ld_read_heap(ctrl + rx_off, &rx_w, sizeof rx_w)) return;
    uintptr_t rx = ld_icon_decode_comp_raw(rx_w, x22, x28);
    if (!rx) return;
    if (!ld_read_heap(rx + g_off_rx_subject, &subj_w, sizeof subj_w)) return;
    uintptr_t subject = ld_icon_decode_comp_raw(subj_w, x22, x28);
    if (!subject) return;
    uint32_t rx_cid = ld_icon_owner_class_id(rx);
    uint32_t subj_cid = ld_icon_owner_class_id(subject);
    if (rx_cid == 0 || rx_cid == UINT32_MAX || subj_cid == 0 || subj_cid == UINT32_MAX) return;
    for (int i = 0; i < LD_ICON_CTRL_TYPES_MAX; i++) {
        uint32_t cur = __atomic_load_n(&g_icon_ctrl_types[i].ctrl_cid, __ATOMIC_ACQUIRE);
        if (cur == ctrl_cid) return;
        if (cur == 0) {
            g_icon_ctrl_types[i].info_off = info_off;
            g_icon_ctrl_types[i].rx_off = rx_off;
            g_icon_ctrl_types[i].rx_cid = rx_cid;
            g_icon_ctrl_types[i].subj_cid = subj_cid;
            uint32_t expected = 0;
            if (__atomic_compare_exchange_n(&g_icon_ctrl_types[i].ctrl_cid, &expected, ctrl_cid,
                                            false, __ATOMIC_RELEASE, __ATOMIC_RELAXED)) {
                ld_blog("icon glass learned ctrl cid=%u info=0x%x rx=0x%x rx_cid=%u subj_cid=%u (slot=%d)",
                        ctrl_cid, info_off, rx_off, rx_cid, subj_cid, i);
                return;
            }
            if (__atomic_load_n(&g_icon_ctrl_types[i].ctrl_cid, __ATOMIC_ACQUIRE) == ctrl_cid) return;
        }
    }
}

static void ld_icon_cache_rx_into(struct ld_hotseat_rx_entry *table, int max_n,
                                  uintptr_t rx, uint32_t rx_cid, uint32_t subj_cid)
{
    int free_slot = -1;
    for (int i = 0; i < max_n; i++) {
        uintptr_t cur = table[i].rx;
        if (cur == rx) {
            table[i].rx_cid = rx_cid;
            table[i].subj_cid = subj_cid;
            return;
        }
        if (free_slot < 0 && (cur == 0 || ld_icon_owner_class_id(cur) != table[i].rx_cid)) {
            free_slot = i;
        }
    }
    if (free_slot >= 0) {
        table[free_slot].rx = rx;
        table[free_slot].rx_cid = rx_cid;
        table[free_slot].subj_cid = subj_cid;
    }
}

static void ld_icon_cache_rx_from_ctrl_raw(uintptr_t ctrl, uint64_t x22, uint64_t x28, bool is_hotseat)
{
    if (!ctrl || !(ctrl & 1u) || ctrl == (uintptr_t)x22) return;
    ld_icon_learn_ctrl_type(ctrl, g_off_ctrl_info, g_off_ctrl_rx, x22, x28);
    uint32_t rx_w = 0, subj_w = 0;
    if (!ld_read_heap(ctrl + g_off_ctrl_rx, &rx_w, sizeof rx_w)) return;
    uintptr_t rx = ld_icon_decode_comp_raw(rx_w, x22, x28);
    if (!rx) return;
    if (!ld_read_heap(rx + g_off_rx_subject, &subj_w, sizeof subj_w)) return;
    uintptr_t subject = ld_icon_decode_comp_raw(subj_w, x22, x28);
    if (!subject) return;
    uint32_t rx_cid = ld_icon_owner_class_id(rx);
    uint32_t subj_cid = ld_icon_owner_class_id(subject);
    if (rx_cid == UINT32_MAX || subj_cid == UINT32_MAX) return;
    if (is_hotseat) {
        ld_icon_cache_rx_into(g_hotseat_rx_cache, LD_HOTSEAT_RX_MAX, rx, rx_cid, subj_cid);
    } else {
        ld_icon_cache_rx_into(g_ws_rx_cache, LD_WS_RX_MAX, rx, rx_cid, subj_cid);
    }
}

static void ld_icon_observe_ctrl_raw(uintptr_t ctrl, uint32_t info_off,
                                     uint64_t x22, uint64_t x28, bool is_hotseat)
{
    if (!ctrl || !(ctrl & 1u) || ctrl == (uintptr_t)x22) return;
    uint32_t rx_off = (info_off == g_off_ctrl_info) ? g_off_ctrl_rx : g_off_ctrl_rx_common;
    if (rx_off != 0) {
        ld_icon_learn_ctrl_type(ctrl, info_off, rx_off, x22, x28);
    }
    if (info_off == g_off_ctrl_info) {
        ld_icon_cache_rx_from_ctrl_raw(ctrl, x22, x28, is_hotseat);
    }
}

static void ld_hotseat_cache_rx(struct ld_dart_context *c, uintptr_t owner)
{
    if (!c || !owner) return;
    bool is_hotseat = ld_icon_is_hotseat_owner(c, owner);
    uintptr_t ctrl = ld_heap_pointer(c, owner, g_off_owner_ctrl);
    uint32_t info_off = g_off_ctrl_info;
    struct ld_icon_ctrl_type t;
    if (ctrl && ld_icon_lookup_ctrl_type(ld_icon_owner_class_id(ctrl), &t) && t.info_off != 0) {
        info_off = t.info_off;
    }
    ld_icon_observe_ctrl_raw(ctrl, info_off, c->x[22], c->x[28], is_hotseat);
}

static volatile uint32_t g_dock_size_dirty __attribute__((used));

static inline void ld_icon_mark_refresh_needed(uint32_t ticks)
{
    uint32_t cur = __atomic_load_n(&g_dock_size_dirty, __ATOMIC_RELAXED);
    while (cur < ticks) {
        if (__atomic_compare_exchange_n(&g_dock_size_dirty, &cur, ticks,
                                        false, __ATOMIC_RELEASE, __ATOMIC_RELAXED)) {
            return;
        }
    }
}

static inline void ld_icon_consume_refresh_tick(void)
{
    uint32_t cur = __atomic_load_n(&g_dock_size_dirty, __ATOMIC_RELAXED);
    while (cur > 0u) {
        if (__atomic_compare_exchange_n(&g_dock_size_dirty, &cur, cur - 1u,
                                        false, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) {
            return;
        }
    }
}

static volatile uint32_t g_icon_refresh_busy __attribute__((used));
static uintptr_t g_icon_refresh_saved_c_sp __attribute__((used));
static uint8_t g_icon_refresh_cstack[16384] __attribute__((aligned(16), used));

/* regs layout: [0]=x29, [1]=x30(ret_pc), [2]=x27, [3]=x28, [4]=x25, [5]=x26,
 *              [6]=x23, [7]=x24, [8]=x21, [9]=x22, [10]=x19, [11]=x20,
 *              [12]=x14, [13]=x15, [14]=orig_CSP */
__attribute__((noinline)) static void ld_call_dart_2_gc_safe(
    uintptr_t fn, uintptr_t arg1, uintptr_t arg2, const uint64_t *regs)
{
    if (!fn || !arg1 || !arg2 || !regs) return;
    volatile uint64_t args[4] = { fn, arg1, arg2, (uint64_t)(uintptr_t)regs };
    register volatile uint64_t *a __asm__("x9") = args;
    __asm__ volatile(
        "stp x19, x20, [sp, #-16]!\n"
        "stp x21, x22, [sp, #-16]!\n"
        "stp x23, x24, [sp, #-16]!\n"
        "stp x25, x26, [sp, #-16]!\n"
        "stp x27, x28, [sp, #-16]!\n"
        "stp x29, x30, [sp, #-16]!\n"
        "stp d8,  d9,  [sp, #-16]!\n"
        "stp d10, d11, [sp, #-16]!\n"
        "stp d12, d13, [sp, #-16]!\n"
        "stp d14, d15, [sp, #-16]!\n"
        "mov x12, sp\n"
        "adrp x13, g_icon_refresh_saved_c_sp\n"
        "str x12, [x13, :lo12:g_icon_refresh_saved_c_sp]\n"
        "ldr x10, [%[a], #24]\n"
        "ldp x29, x11, [x10, #0]\n"
        "ldp x27, x28, [x10, #16]\n"
        "ldp x25, x26, [x10, #32]\n"
        "ldp x23, x24, [x10, #48]\n"
        "ldp x21, x22, [x10, #64]\n"
        "ldp x19, x20, [x10, #80]\n"
        "ldp x14, x15, [x10, #96]\n"
        "ldr x12, [x10, #112]\n"
        "mov sp, x12\n"
        "stp x29, x11, [x15, #-16]!\n"
        "mov x29, x15\n"
        "ldr x16, [%[a], #0]\n"
        "ldp x1,  x2,  [%[a], #8]\n"
        "blr x16\n"
        "ldp x29, x11, [x15], #16\n"
        "adrp x13, g_icon_refresh_saved_c_sp\n"
        "ldr x12, [x13, :lo12:g_icon_refresh_saved_c_sp]\n"
        "mov sp, x12\n"
        "ldp d14, d15, [sp], #16\n"
        "ldp d12, d13, [sp], #16\n"
        "ldp d10, d11, [sp], #16\n"
        "ldp d8,  d9,  [sp], #16\n"
        "ldp x29, x30, [sp], #16\n"
        "ldp x27, x28, [sp], #16\n"
        "ldp x25, x26, [sp], #16\n"
        "ldp x23, x24, [sp], #16\n"
        "ldp x21, x22, [sp], #16\n"
        "ldp x19, x20, [sp], #16\n"
        : [a] "+r"(a)
        :
        : "x0", "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8",
          "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17",
          "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
          "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23",
          "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31",
          "memory", "cc"
    );
}

static int ld_icon_refresh_rx_table(struct ld_hotseat_rx_entry *table, int max_n,
                                    struct ld_dart_context *fake_c, const uint64_t *regs)
{
    int refreshed = 0;
    for (int i = 0; i < max_n; i++) {
        uintptr_t rx = table[i].rx;
        if (!rx) continue;
        if ((rx & 7u) != 1u || ld_icon_owner_class_id(rx) != table[i].rx_cid) {
            table[i].rx = 0;
            continue;
        }
        uintptr_t subject = ld_heap_pointer(fake_c, rx, g_off_rx_subject);
        uintptr_t val = ld_heap_pointer(fake_c, rx, g_off_rx_val);
        if (!subject || !val) continue;
        if ((subject & 7u) != 1u || ld_icon_owner_class_id(subject) != table[i].subj_cid) continue;
        ld_call_dart_2_gc_safe(g_getstream_add_rt, subject, val, regs);
        refreshed++;
    }
    return refreshed;
}

static bool ld_icon_read_singl_data(uintptr_t x26, uint64_t x22, uint64_t x28,
                                    uintptr_t *out_data, int32_t *out_len)
{
    if (x26 <= 4096u || !g_off_getx_singl || !g_off_map_data) return false;
    uintptr_t field_table = 0;
    if (!ld_read_heap(x26 + 0x78u, &field_table, sizeof field_table) || field_table <= 4096u) {
        return false;
    }
    uintptr_t singl_map = 0;
    if (!ld_read_heap(field_table + g_off_getx_singl, &singl_map, sizeof singl_map)) return false;
    if ((singl_map & 7u) != 1u || singl_map <= 4096u || singl_map == (uintptr_t)x22) return false;
    uint32_t data_w = 0;
    if (!ld_read_heap(singl_map + g_off_map_data, &data_w, sizeof data_w)) return false;
    uintptr_t data = ld_icon_decode_comp_raw(data_w, x22, x28);
    if ((data & 7u) != 1u || data <= 4096u) return false;
    uint32_t raw_len = 0;
    if (!ld_read_heap(data + 0x0bu, &raw_len, sizeof raw_len)) return false;
    if (raw_len & 1u) return false;
    int32_t len = (int32_t)raw_len >> 1;
    if (len < 2 || len > 16384 || (len & 1) != 0) return false;
    *out_data = data;
    *out_len = len;
    return true;
}

static void ld_icon_refresh_from_getx_singl(struct ld_dart_context *fake_c,
                                            const uint64_t *regs,
                                            int *hot_out, int *ws_out)
{
    *hot_out = 0;
    *ws_out = 0;
    if (!g_off_getx_singl || !g_off_map_data || !g_off_ibf_dep) return;
    if (__atomic_load_n(&g_icon_ctrl_types[0].ctrl_cid, __ATOMIC_ACQUIRE) == 0) return;

    uint64_t x22 = fake_c->x[22];
    uint64_t x26 = fake_c->x[26];
    uint64_t x28 = fake_c->x[28];
    uintptr_t data = 0;
    int32_t len = 0;
    if (!ld_icon_read_singl_data((uintptr_t)x26, x22, x28, &data, &len)) return;

    int hot_n = 0, ws_n = 0, refreshed = 0;
    for (int32_t idx = 1; idx < len && refreshed < 512; idx += 2) {
        /* Re-read data/len from the GC root every iteration so moving/compacting GC
         * triggered inside GetStream.add cannot leave a stale heap pointer. */
        if (!ld_icon_read_singl_data((uintptr_t)x26, x22, x28, &data, &len)) break;
        if (idx >= len) break;

        uint32_t ibf_w = 0;
        if (!ld_read_heap(data + 0x0fu + (uintptr_t)idx * 4u, &ibf_w, sizeof ibf_w)) continue;
        uintptr_t ibf = ld_icon_decode_comp_raw(ibf_w, x22, x28);
        if ((ibf & 7u) != 1u || ibf <= 4096u) continue;

        uint32_t ctrl_w = 0;
        if (!ld_read_heap(ibf + g_off_ibf_dep, &ctrl_w, sizeof ctrl_w)) continue;
        uintptr_t ctrl = ld_icon_decode_comp_raw(ctrl_w, x22, x28);
        if ((ctrl & 7u) != 1u || ctrl <= 4096u) continue;

        struct ld_icon_ctrl_type t;
        if (!ld_icon_lookup_ctrl_type(ld_icon_owner_class_id(ctrl), &t)) continue;

        uint32_t rx_w = 0;
        if (!ld_read_heap(ctrl + t.rx_off, &rx_w, sizeof rx_w)) continue;
        uintptr_t rx = ld_icon_decode_comp_raw(rx_w, x22, x28);
        if ((rx & 7u) != 1u || ld_icon_owner_class_id(rx) != t.rx_cid) continue;

        uint32_t subj_w = 0;
        if (!ld_read_heap(rx + g_off_rx_subject, &subj_w, sizeof subj_w)) continue;
        uintptr_t subject = ld_icon_decode_comp_raw(subj_w, x22, x28);
        if ((subject & 7u) != 1u || ld_icon_owner_class_id(subject) != t.subj_cid) continue;

        uint32_t val_w = 0;
        if (!ld_read_heap(rx + g_off_rx_val, &val_w, sizeof val_w)) continue;
        if (val_w == (uint32_t)x22) continue;
        uintptr_t val = (val_w & 1u)
            ? ((uintptr_t)val_w + (x28 << 32))
            : (uintptr_t)(intptr_t)(int32_t)val_w;

        bool is_hotseat = false;
        uint32_t info_w = 0;
        if (ld_read_heap(ctrl + t.info_off, &info_w, sizeof info_w)) {
            uintptr_t info = ld_icon_decode_comp_raw(info_w, x22, x28);
            int64_t container = 0;
            if (info && ld_read_heap(info + g_off_info_container, &container, sizeof container)) {
                is_hotseat = (container == -101 || container == -102 || container == -103 ||
                              container == -105 || container == -106);
            }
        }

        ld_call_dart_2_gc_safe(g_getstream_add_rt, subject, val, regs);
        if (is_hotseat) hot_n++;
        else ws_n++;
        refreshed++;
    }
    *hot_out = hot_n;
    *ws_out = ws_n;
}

__attribute__((used)) static void ld_icon_refresh_cached_rx_from_regs(const uint64_t *regs)
{
    if (!g_getstream_add_rt || !regs) return;
    static __thread int in_refresh;
    if (in_refresh) return;
    ld_icon_consume_refresh_tick();
    in_refresh = 1;
    struct ld_dart_context fake_c = {0};
    fake_c.x[22] = regs[9];
    fake_c.x[26] = regs[5];
    fake_c.x[27] = regs[2];
    fake_c.x[28] = regs[3];
    int hot_n = 0, ws_n = 0;
    const char *via = "singl";
    ld_icon_refresh_from_getx_singl(&fake_c, regs, &hot_n, &ws_n);
    if (hot_n + ws_n == 0) {
        via = "cache";
        hot_n = ld_icon_refresh_rx_table(g_hotseat_rx_cache, LD_HOTSEAT_RX_MAX, &fake_c, regs);
        ws_n = ld_icon_refresh_rx_table(g_ws_rx_cache, LD_WS_RX_MAX, &fake_c, regs);
    }
    in_refresh = 0;
    if (hot_n > 0 || ws_n > 0) {
        static unsigned logs;
        if (logs++ < 32u) {
            ld_blog("icon glass refreshed %d hotseat + %d workspace rx listeners (via=%s, dock_dim=%.2f)",
                    hot_n, ws_n, via, ld_icon_get_dock_size());
        }
    }
}

static void *g_orig_icon_glass_begin_frame __attribute__((used));
static void *g_orig_icon_glass_draw_frame __attribute__((used));

__attribute__((naked, used)) static void repl_icon_glass_begin_frame(void)
{
    __asm__ volatile(
        "adrp x17, g_dock_size_dirty\n"
        "add  x17, x17, :lo12:g_dock_size_dirty\n"
        "ldar w16, [x17]\n"
        "cbz  w16, 1f\n"
        "str  x0, [x15, #-8]!\n"
        "adrp x17, g_icon_refresh_busy\n"
        "add  x17, x17, :lo12:g_icon_refresh_busy\n"
        "2:\n"
        "ldaxr w0, [x17]\n"
        "cbnz  w0, 3f\n"
        "mov   w16, #1\n"
        "stlxr w0, w16, [x17]\n"
        "cbnz  w0, 2b\n"
        "ldr  x0, [x15], #8\n"
        "mov  x16, sp\n"
        "adrp x17, g_icon_refresh_cstack\n"
        "add  x17, x17, :lo12:g_icon_refresh_cstack\n"
        "add  x17, x17, #16384\n"
        "mov  sp, x17\n"
        "stp x0,  x1,  [sp, #-16]!\n"
        "stp x2,  x3,  [sp, #-16]!\n"
        "stp x4,  x5,  [sp, #-16]!\n"
        "stp x6,  x7,  [sp, #-16]!\n"
        "stp q0,  q1,  [sp, #-32]!\n"
        "stp q2,  q3,  [sp, #-32]!\n"
        "stp q4,  q5,  [sp, #-32]!\n"
        "stp q6,  q7,  [sp, #-32]!\n"
        "stp x16, xzr, [sp, #-16]!\n"
        "stp x14, x15, [sp, #-16]!\n"
        "stp x19, x20, [sp, #-16]!\n"
        "stp x21, x22, [sp, #-16]!\n"
        "stp x23, x24, [sp, #-16]!\n"
        "stp x25, x26, [sp, #-16]!\n"
        "stp x27, x28, [sp, #-16]!\n"
        "stp x29, x30, [sp, #-16]!\n"
        "mov x0, sp\n"
        "bl  ld_icon_refresh_cached_rx_from_regs\n"
        "ldp x29, x30, [sp], #16\n"
        "ldp x27, x28, [sp], #16\n"
        "ldp x25, x26, [sp], #16\n"
        "ldp x23, x24, [sp], #16\n"
        "ldp x21, x22, [sp], #16\n"
        "ldp x19, x20, [sp], #16\n"
        "ldp x14, x15, [sp], #16\n"
        "ldp x16, x17, [sp], #16\n"
        "ldp q6,  q7,  [sp], #32\n"
        "ldp q4,  q5,  [sp], #32\n"
        "ldp q2,  q3,  [sp], #32\n"
        "ldp q0,  q1,  [sp], #32\n"
        "ldp x6,  x7,  [sp], #16\n"
        "ldp x4,  x5,  [sp], #16\n"
        "ldp x2,  x3,  [sp], #16\n"
        "ldp x0,  x1,  [sp], #16\n"
        "mov sp, x16\n"
        "adrp x17, g_icon_refresh_busy\n"
        "add  x17, x17, :lo12:g_icon_refresh_busy\n"
        "stlr wzr, [x17]\n"
        "b   1f\n"
        "3:\n"
        "clrex\n"
        "ldr  x0, [x15], #8\n"
        "1:\n"
        "adrp x16, g_orig_icon_glass_begin_frame\n"
        "ldr  x16, [x16, :lo12:g_orig_icon_glass_begin_frame]\n"
        "br   x16\n"
    );
}

__attribute__((naked, used)) static void repl_icon_glass_draw_frame(void)
{
    __asm__ volatile(
        "stp x29, x30, [x15, #-16]!\n"
        "mov x29, x15\n"
        "adrp x16, g_orig_icon_glass_draw_frame\n"
        "ldr  x16, [x16, :lo12:g_orig_icon_glass_draw_frame]\n"
        "blr  x16\n"
        "ldp x29, x30, [x15], #16\n"
        "adrp x17, g_dock_size_dirty\n"
        "add  x17, x17, :lo12:g_dock_size_dirty\n"
        "ldar w16, [x17]\n"
        "cbz  w16, 1f\n"
        "str  x0, [x15, #-8]!\n"
        "adrp x17, g_icon_refresh_busy\n"
        "add  x17, x17, :lo12:g_icon_refresh_busy\n"
        "2:\n"
        "ldaxr w0, [x17]\n"
        "cbnz  w0, 3f\n"
        "mov   w16, #1\n"
        "stlxr w0, w16, [x17]\n"
        "cbnz  w0, 2b\n"
        "ldr  x0, [x15], #8\n"
        "mov  x16, sp\n"
        "adrp x17, g_icon_refresh_cstack\n"
        "add  x17, x17, :lo12:g_icon_refresh_cstack\n"
        "add  x17, x17, #16384\n"
        "mov  sp, x17\n"
        "stp x0,  x1,  [sp, #-16]!\n"
        "stp x2,  x3,  [sp, #-16]!\n"
        "stp x4,  x5,  [sp, #-16]!\n"
        "stp x6,  x7,  [sp, #-16]!\n"
        "stp q0,  q1,  [sp, #-32]!\n"
        "stp q2,  q3,  [sp, #-32]!\n"
        "stp q4,  q5,  [sp, #-32]!\n"
        "stp q6,  q7,  [sp, #-32]!\n"
        "stp x16, xzr, [sp, #-16]!\n"
        "stp x14, x15, [sp, #-16]!\n"
        "stp x19, x20, [sp, #-16]!\n"
        "stp x21, x22, [sp, #-16]!\n"
        "stp x23, x24, [sp, #-16]!\n"
        "stp x25, x26, [sp, #-16]!\n"
        "stp x27, x28, [sp, #-16]!\n"
        "stp x29, x30, [sp, #-16]!\n"
        "mov x0, sp\n"
        "bl  ld_icon_refresh_cached_rx_from_regs\n"
        "ldp x29, x30, [sp], #16\n"
        "ldp x27, x28, [sp], #16\n"
        "ldp x25, x26, [sp], #16\n"
        "ldp x23, x24, [sp], #16\n"
        "ldp x21, x22, [sp], #16\n"
        "ldp x19, x20, [sp], #16\n"
        "ldp x14, x15, [sp], #16\n"
        "ldp x16, x17, [sp], #16\n"
        "ldp q6,  q7,  [sp], #32\n"
        "ldp q4,  q5,  [sp], #32\n"
        "ldp q2,  q3,  [sp], #32\n"
        "ldp q0,  q1,  [sp], #32\n"
        "ldp x6,  x7,  [sp], #16\n"
        "ldp x4,  x5,  [sp], #16\n"
        "ldp x2,  x3,  [sp], #16\n"
        "ldp x0,  x1,  [sp], #16\n"
        "mov sp, x16\n"
        "adrp x17, g_icon_refresh_busy\n"
        "add  x17, x17, :lo12:g_icon_refresh_busy\n"
        "stlr wzr, [x17]\n"
        "b   1f\n"
        "3:\n"
        "clrex\n"
        "ldr  x0, [x15], #8\n"
        "1:\n"
        "ret\n"
    );
}

__attribute__((used)) static void ld_icon_record_dock_size(struct ld_dart_context *c)
{
    double d = 0.0;
    memcpy(&d, c->q[0], sizeof d);
    if (!(d > 1.0 && d < 256.0 && isfinite(d))) return;
    /* Only record the dock icon size. Do NOT call back into Dart (g_getstream_add_rt)
     * from inside LD_DART_OBSERVER: Dart code can trim/zero CSP pages or trigger GC,
     * corrupting callee-saved registers and retained Rx heap pointers. */
    double prev = ld_icon_get_dock_size();
    ld_icon_store_dock_size(d);
    if (fabs(d - prev) > 0.15) {
        ld_icon_mark_refresh_needed(1u);
    }
}

/* Owner class of the workspace icon host. Known IDs serve as fallback while
 * dynamic observation on ShortcutIconWidget.buildDesktopIcon / wrapWithFolderCreateAnim
 * learns the exact owner class IDs for any Launcher build at runtime. */
#define LD_ICON_GLASS_OWNER_CID 8306u
#define LD_ICON_GLASS_OWNER_CID2 8308u
#define LD_ICON_GLASS_OWNER_8583_A 8307u
#define LD_ICON_GLASS_OWNER_8583_B 8309u
#define LD_ICON_GLASS_OWNER_9239_A 8383u
#define LD_ICON_GLASS_OWNER_9239_B 8385u
#define LD_ICON_GLASS_OWNER_OK(cid) ((cid)==LD_ICON_GLASS_OWNER_CID || (cid)==LD_ICON_GLASS_OWNER_CID2 || \
                                     (cid)==LD_ICON_GLASS_OWNER_8583_A || (cid)==LD_ICON_GLASS_OWNER_8583_B || \
                                     (cid)==LD_ICON_GLASS_OWNER_9239_A || (cid)==LD_ICON_GLASS_OWNER_9239_B)
#define LD_ICON_GLASS_DYN_MAX 8
static volatile uint32_t g_icon_glass_dyn_cids[LD_ICON_GLASS_DYN_MAX];

static void ld_icon_register_dyn_cid(uint32_t cid)
{
    if (cid == 0 || cid == UINT32_MAX) return;
    for (size_t i = 0; i < LD_ICON_GLASS_DYN_MAX; i++) {
        uint32_t cur = __atomic_load_n(&g_icon_glass_dyn_cids[i], __ATOMIC_ACQUIRE);
        if (cur == cid) return;
        if (cur == 0) {
            uint32_t expected = 0;
            if (__atomic_compare_exchange_n(&g_icon_glass_dyn_cids[i], &expected, cid,
                                            false, __ATOMIC_RELEASE, __ATOMIC_RELAXED)) {
                ld_blog("icon glass learned owner cid=%u (slot=%zu)", cid, i);
                return;
            }
            if (__atomic_load_n(&g_icon_glass_dyn_cids[i], __ATOMIC_ACQUIRE) == cid) return;
        }
    }
}

static bool ld_icon_owner_allowed(uint32_t cid)
{
    if (cid == 0 || cid == UINT32_MAX) return false;
    for (size_t i = 0; i < LD_ICON_GLASS_DYN_MAX; i++) {
        uint32_t v = __atomic_load_n(&g_icon_glass_dyn_cids[i], __ATOMIC_ACQUIRE);
        if (v == 0) break;
        if (v == cid) return true;
    }
    return LD_ICON_GLASS_OWNER_OK(cid);
}

__attribute__((used)) static void ld_icon_observe_owner(struct ld_dart_context *c)
{
    uintptr_t owner = (uintptr_t)c->x[1];
    uint32_t cid = ld_icon_owner_class_id(owner);
    ld_icon_register_dyn_cid(cid);
    if (ld_icon_owner_allowed(cid)) {
        ld_hotseat_cache_rx(c, owner);
    }
}
static void ld_icon_note_cid(unsigned site,uint32_t cid)
{
    static uint32_t seen[4][8]; static unsigned count[4];
    if(site>=4) return;
    for(unsigned i=0;i<count[site] && i<8;i++) if(seen[site][i]==cid) return;
    unsigned slot=__atomic_fetch_add(&count[site],1u,__ATOMIC_RELAXED);
    if(slot<8) { seen[site][slot]=cid; }
}

static inline bool ld_icon_fast_read(uintptr_t addr, void *dst, size_t n)
{
    if (addr < 4096u) return false;
    memcpy(dst, (const void *)addr, n);
    return true;
}

static inline float ld_icon_glass_effective_offset(void)
{
    return __atomic_load_n(&g_icon_paint_scale_ready,__ATOMIC_ACQUIRE)
        ? (float)g_home_options.glass_icon_size : 0.f;
}

static inline int ld_icon_any_glass_enabled(void)
{
    return (g_home_options.glass_enabled || g_home_options.soft_glass_enabled) &&
           g_home_options.glass_icons;
}

__attribute__((used)) static void ld_icon_force_folder_flag(struct ld_dart_context *c)
{
    if(!g_hook_pin_ok || !g_icon_glass_installed || !ld_icon_any_glass_enabled()) return;
    uintptr_t frame=(uintptr_t)c->x[29];
    uint32_t ref=0;
    if(!ld_icon_fast_read(frame-8,&ref,sizeof ref)) return;
    uintptr_t context=ld_icon_decode_compressed(c,ref);
    uintptr_t owner=ld_heap_pointer(c,context,0x0f);
    uint32_t cid=ld_icon_owner_class_id(owner);
    (void)__atomic_add_fetch(&g_icon_glass_flag_calls,1,__ATOMIC_RELAXED);
    ld_icon_note_cid(0,cid);
    if(!ld_icon_owner_allowed(cid)) return;
    /* x0 is the boolean returned at this call boundary; do not mutate heap. */
    c->x[0]=c->x[22]+0x20u;
}

__attribute__((used)) static void ld_icon_adjust_native_size(struct ld_dart_context *c)
{
    if(!g_hook_pin_ok || !g_icon_glass_installed || !ld_icon_any_glass_enabled()) return;
    uintptr_t frame=(uintptr_t)c->x[29];
    uint32_t ref=0;
    if(!ld_icon_fast_read(frame-8,&ref,sizeof ref)) return;
    uintptr_t context=ld_icon_decode_compressed(c,ref);
    uintptr_t owner=ld_heap_pointer(c,context,0x0f);
    uint32_t size_cid=ld_icon_owner_class_id(owner);
    ld_icon_note_cid(1,size_cid);
    if(!ld_icon_owner_allowed(size_cid)) return;
    ld_hotseat_cache_rx(c, owner);

    uint32_t flag_ref=0, ref113=0, ref10f=0;
    ld_icon_fast_read(frame-0x10,&flag_ref,sizeof flag_ref);
    ld_icon_fast_read(frame-0x18,&ref113,sizeof ref113);
    ld_icon_fast_read(frame-0x28,&ref10f,sizeof ref10f);

    uintptr_t obj113=ld_icon_decode_compressed(c,ref113);
    uintptr_t obj10f=ld_icon_decode_compressed(c,ref10f);
    double d113=-999.0, d10f=-999.0;
    if(obj113) ld_icon_fast_read(obj113+7,&d113,sizeof d113);
    if(obj10f) ld_icon_fast_read(obj10f+7,&d10f,sizeof d10f);

    double width=0,height=0;
    ld_icon_fast_read(frame-0x40,&width,sizeof width);
    ld_icon_fast_read(frame-0x48,&height,sizeof height);

    /* Cache the unmodified layout box. In this exact AOT the paint-only
     * transform scales the contour itself, so the cached local radius must
     * not additionally scale by either opacity or the animation scale. */
    double min_s = (d113 > 0.0 && d10f > 0.0) ? fmin(d113,d10f) : 1.0;
    if (g_icon_glass_container_patched &&
        __atomic_load_n(&g_icon_paint_scale_attested,__ATOMIC_ACQUIRE) == 1)
        min_s = 1.0;
    double prev_dim = 0.0, prev_scale = 1.0;
    double cur_dim = (width < height) ? width : height;
    if (ld_icon_lookup_size(owner, &prev_dim, &prev_scale) &&
        prev_dim > 1.0 && cur_dim > 1.0 && fabs(cur_dim - prev_dim) > 0.25) {
        ld_icon_mark_refresh_needed(1u);
    }
    ld_icon_cache_size(owner, width, height, min_s);
}

/* Dynamically decoded builder closure: the SizedBox has already been initialized
 * and rooted, and x0 is the LiteFolmeOpacityScale widget whose target
 * scale goes into +0x27. Validate the actual alignment pool object before
 * changing q0. Never alter the SizedBox, foreground, or opacity. */
__attribute__((used)) static void ld_icon_adjust_paint_scale(struct ld_dart_context *c)
{
    if (!g_hook_pin_ok || !g_icon_glass_installed || !ld_icon_any_glass_enabled() ||
        !__atomic_load_n(&g_icon_paint_scale_ready,__ATOMIC_ACQUIRE) ||
        !g_icon_paint_scale_cid || !g_icon_paint_box_cid || !g_icon_paint_align_pp_off ||
        !isfinite(g_home_options.glass_icon_size) || g_home_options.glass_icon_size == 0.0)
        return;
    if (ld_icon_owner_class_id(c->x[0]) != g_icon_paint_scale_cid) return;
    uintptr_t alignment=0, box=0;
    double ax=0,ay=0,w=0,h=0,base=0;
    if (!ld_read_heap(c->x[27]+g_icon_paint_align_pp_off,&alignment,sizeof alignment) ||
        !(alignment & 1u) || alignment == (uintptr_t)c->x[22] ||
        !ld_read_heap(alignment+7,&ax,sizeof ax) ||
        !ld_read_heap(alignment+15,&ay,sizeof ay) || ax != 0.0 || ay != 0.0 ||
        !ld_read_heap(c->x[29]-0x38u,&box,sizeof box) ||
        ld_icon_owner_class_id(box) != g_icon_paint_box_cid) return;
    uintptr_t width=ld_heap_pointer(c,box,0xf),height=ld_heap_pointer(c,box,0x13);
    if (ld_icon_owner_class_id(width) != 0x3eu ||
        ld_icon_owner_class_id(height) != 0x3eu ||
        !ld_read_heap(width+7,&w,sizeof w) ||
        !ld_read_heap(height+7,&h,sizeof h)) return;
    memcpy(&base,c->q[0],sizeof base);
    const double scale=ld_icon_paint_scale(w,h,g_home_options.glass_icon_size,base);
    memcpy(c->q[0],&scale,sizeof scale);
}

static void ld_icon_adjust_radius_site(struct ld_dart_context *c,unsigned site)
{
    if(!g_hook_pin_ok || !g_icon_glass_radius_installed || !ld_icon_any_glass_enabled()) return;
    if(!isfinite(g_home_options.glass_icon_corner) || g_home_options.glass_icon_corner<=0.0) return;
    /* This site is inside the existing background closure. The saved Dart
     * context is retained by the observer; only its scalar result is changed. */
    uint32_t ref=0;
    if(!ld_icon_fast_read((uintptr_t)c->x[29]-0x10,&ref,sizeof ref)) return;
    uintptr_t new_context=ld_icon_decode_compressed(c,ref);
    if(!new_context) return;
    uintptr_t original_context=ld_heap_pointer(c,new_context,0x0b);
    uintptr_t owner=ld_heap_pointer(c,original_context,0x0f);
    uint32_t cid=ld_icon_owner_class_id(owner);
    unsigned call=__atomic_add_fetch(&g_icon_glass_radius_calls,1,__ATOMIC_RELAXED);
    ld_icon_note_cid(2+site,cid);
    if(!ld_icon_owner_allowed(cid)) return;
    double orig_r=0.0;
    memcpy(&orig_r,c->q[0],sizeof orig_r);
    static double s_ref_orig_r = 0.0;
    if(isfinite(orig_r) && orig_r > s_ref_orig_r && orig_r < 64.0) s_ref_orig_r = orig_r;
    bool is_hotseat = ld_icon_is_hotseat_owner(c, owner);
    double radius=g_home_options.glass_icon_corner;
    double min_dim=0.0, scale=1.0;
    bool hit = ld_icon_lookup_size(owner, &min_dim, &scale);
    ld_hotseat_cache_rx(c, owner);
    static double s_ref_dim = 0.0;
    if (!is_hotseat && hit && isfinite(min_dim) && min_dim > s_ref_dim && min_dim < 256.0) {
        s_ref_dim = min_dim;
    }
    if (is_hotseat) {
        double dock_dim = ld_icon_get_dock_size();
        if (dock_dim > 1.0) {
            min_dim = dock_dim;
            hit = true;
        }
    }
    double ref_dim = (s_ref_dim > 10.0) ? s_ref_dim : 58.1;
    double dim_scale = (hit && min_dim > 0.0 && min_dim < ref_dim) ? (min_dim / ref_dim) : 1.0;
    double anim_scale = (hit && scale > 0.0 && scale < 1.0) ? scale : 1.0;
    double ratio = dim_scale * anim_scale;
    if(ratio > 0.99 && isfinite(orig_r) && orig_r > 0.0 && s_ref_orig_r > 0.0 && orig_r < s_ref_orig_r * 0.98) {
        ratio = orig_r / s_ref_orig_r;
    }
    if(ratio > 0.0 && ratio < 1.0) radius *= ratio;
    if(hit && min_dim > 0.0 && radius > min_dim * 0.5) radius = min_dim * 0.5;
    memcpy(c->q[0],&radius,sizeof radius);
    (void)call;
}
__attribute__((used)) static void ld_icon_adjust_radius(struct ld_dart_context *c) { ld_icon_adjust_radius_site(c,0); }
__attribute__((used)) static void ld_icon_adjust_radius_b(struct ld_dart_context *c) { ld_icon_adjust_radius_site(c,1); }

__attribute__((unused)) static bool ld_resolve_so(const char *lib_substr, ld_lib_info *out)
{
    memset(out, 0, sizeof *out);
    ld_mapseg *segs = (ld_mapseg *)malloc(sizeof(ld_mapseg) * LD_MAX_SEGS);
    if (!segs) return false;
    int nsegs = ld_collect_segs(lib_substr, segs, LD_MAX_SEGS);
    if (nsegs <= 0) { free(segs); return false; }

    uintptr_t map_start = 0;
    size_t map_off = 0;
    if (!ld_seg_for_offset(segs, nsegs, 0, &map_start, &map_off)) {
        free(segs);
        return false;
    }
    uintptr_t elf_base = map_start;
    uint32_t magic = 0;
    memcpy(&magic, (const void *)elf_base, sizeof magic);
    if (magic != LD_ELF_MAGIC_WORD) { free(segs); return false; }

    const unsigned char *eh = (const unsigned char *)elf_base;
    uint64_t e_phoff = 0;
    uint16_t e_phentsize = 0, e_phnum = 0;
    memcpy(&e_phoff, eh + 0x20, 8);
    memcpy(&e_phentsize, eh + 0x36, 2);
    memcpy(&e_phnum, eh + 0x38, 2);
    if (e_phentsize < 56 || e_phnum == 0 || e_phnum > 64) { free(segs); return false; }

    out->elf_base = elf_base;
    out->entry_off = 0;
    out->phdr = (const void *)(elf_base + (uintptr_t)e_phoff);
    out->phnum = e_phnum;
    out->phentsize = e_phentsize;
    out->page = ld_page_size();
    bool ok = ld_verify_load_layout(out, segs, nsegs);
    free(segs);
    return ok;
}

LD_DART_OBSERVER(repl_icon_glass_enabled,ld_icon_force_folder_flag,g_orig_icon_glass_enabled)
LD_DART_OBSERVER(repl_icon_glass_size,ld_icon_adjust_native_size,g_orig_icon_glass_size)
LD_DART_OBSERVER(repl_icon_paint_scale_body,ld_icon_adjust_paint_scale,g_orig_icon_paint_scale_body)
LD_DART_OBSERVER(repl_icon_paint_scale_common,ld_icon_adjust_paint_scale,g_orig_icon_paint_scale_common)
LD_DART_OBSERVER(repl_icon_glass_radius,ld_icon_adjust_radius,g_orig_icon_glass_radius)
LD_DART_OBSERVER(repl_icon_glass_radius_b,ld_icon_adjust_radius_b,g_orig_icon_glass_radius_b)
LD_DART_OBSERVER(repl_icon_glass_bdi,ld_icon_observe_owner,g_orig_icon_glass_bdi)
LD_DART_OBSERVER(repl_icon_glass_wrap,ld_icon_observe_owner,g_orig_icon_glass_wrap)
LD_DART_OBSERVER(repl_icon_glass_dock_scale,ld_icon_record_dock_size,g_orig_icon_glass_dock_scale)
LD_DART_OBSERVER(repl_icon_glass_ws_dock_scale,ld_icon_record_dock_size,g_orig_icon_glass_ws_dock_scale)

#endif
