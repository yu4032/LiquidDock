#ifndef LD_PREVIEW_DIAG_H
#define LD_PREVIEW_DIAG_H
/* Throwaway diagnostics for the exact 8.01.03.1383 AOT only.
 * No heap mutation, retained Dart pointers, renderer policy or feature change.
 * Building a preview child is not proof of its visibility in a submitted frame. */
#include "preview_diag_policy.h"
#include "preview_owner_table.h"
#include "bootlog.h"
#define LD_PREVIEW_RECORD(...) do { LOGI(__VA_ARGS__); ld_blog(__VA_ARGS__); } while(0)
#include "dart_heap.h"
#include "sha256_region.h"

static void *g_orig_preview_diag_child __attribute__((used));
static void *g_orig_preview_diag_background __attribute__((used));
static uintptr_t g_preview_diag_parent_site, g_preview_diag_child_lr;
static unsigned g_preview_diag_children, g_preview_diag_parents, g_preview_diag_backgrounds;
static int g_preview_diag_ready, g_preview_diag_attempted;

static int ld_preview_diag_body(const ld_lib_info *lib, uintptr_t va, size_t n,
                                const unsigned char expected[32], uintptr_t *out)
{
    uintptr_t rt = 0;
    unsigned char bytes[2048], digest[32];
    if (n > sizeof bytes || !ld_vaddr_to_runtime(lib, va, &rt) ||
        !executable_range(rt, n) || !ld_read_heap(rt, bytes, n))
        return 0;
    struct ld_sha256 sha;
    ld_sha256_init(&sha);
    ld_sha256_update(&sha, bytes, n);
    ld_sha256_final(&sha, digest);
    if (memcmp(digest, expected, sizeof digest)) return 0;
    if (out) *out = rt;
    return 1;
}

/* Record the exact controller.model scalar ID and spans, never handles. */
static int ld_preview_diag_model(uint64_t heap_base, uint64_t null_obj, uintptr_t ctrl,
                                 int64_t *id, int64_t *sx, int64_t *sy)
{
    uint32_t model_ref = 0;
    if (!(ctrl & 1u) || ctrl == null_obj ||
        !ld_read_heap(ctrl + 0x83u, &model_ref, sizeof model_ref) ||
        !(model_ref & 1u) || model_ref == (uint32_t)null_obj) return 0;
    uintptr_t model = heap_base + model_ref;
    return ld_read_heap(model + g_ld_off.item_id, id, sizeof *id) && *id > 0 &&
        ld_read_heap(model + g_ld_off.item_span_x, sx, sizeof *sx) &&
        ld_read_heap(model + g_ld_off.item_span_y, sy, sizeof *sy) &&
        *sx > 0 && *sx <= 32 && *sy > 0 && *sy <= 32;
}

/* Exact previewIconInfo entry:
 *   x1=controller, x2=unboxed index (build@17abd24).
 * Reader mirrors the subsequent getPreviewItemInfo@b77464:
 * controller+1a3 -> strategy+4b -> growable-list+0b/+0f -> array.
 * The later wrapWithSemantics argument is NOT the preview rectangle:
 * build overwrites its frame slot at 17abedc with an icon model. */
static uintptr_t ld_preview_diag_ref(const struct ld_dart_context *c, uintptr_t obj, unsigned off)
{
    uint32_t ref = 0;
    if (!(obj & 1u) || obj == c->x[22] ||
        !ld_read_heap(obj+off, &ref, sizeof ref) || !(ref&1u) ||
        ref==(uint32_t)c->x[22]) return 0;
    return (c->x[28]<<32) + ref;
}
static unsigned ld_preview_diag_cid(uintptr_t obj)
{
    uint32_t tags=0;
    return (obj&1u) && ld_read_heap(obj-1u,&tags,sizeof tags) ? (tags>>12)&0xfffffu : 0;
}

enum { LD_PREVIEW_OK=1, LD_PREVIEW_MODEL_MISSING, LD_PREVIEW_STRATEGY_MISSING,
       LD_PREVIEW_LIST_BAD, LD_PREVIEW_BACKING_BAD, LD_PREVIEW_INDEX_BAD,
       LD_PREVIEW_ITEM_BAD, LD_PREVIEW_VALUES_BAD };

__attribute__((used)) static void ld_preview_diag_child(struct ld_dart_context *c)
{
    if (!__atomic_load_n(&g_preview_diag_ready, __ATOMIC_ACQUIRE) ||
        !__atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED) ||
        c->x[30] != g_preview_diag_child_lr ||
        __atomic_load_n(&g_preview_diag_children,__ATOMIC_RELAXED)>=256) return;
    struct ld_preview_diag_sample s = {.id=-1,.sx=-1,.sy=-1,.index=(int64_t)c->x[2]};
    uint32_t len=0, capacity=0;
    uintptr_t strategy=0,list=0,backing=0,item=0;
    if (!ld_preview_diag_model(c->x[28]<<32,c->x[22],c->x[1],&s.id,&s.sx,&s.sy)) {
        s.status=LD_PREVIEW_MODEL_MISSING;
    } else if (s.sx==1 && s.sy==1) {
        return; /* only large folder preview shapes */
    } else if (!(strategy=ld_preview_diag_ref(c,c->x[1],0x1a3u))) {
        s.status=LD_PREVIEW_STRATEGY_MISSING;
    } else if (!(list=ld_preview_diag_ref(c,strategy,0x4bu)) ||
               ld_preview_diag_cid(list)!=LD_CID_GROWABLE_LIST ||
               !ld_read_heap(list+0xbu,&len,sizeof len)) {
        s.status=LD_PREVIEW_LIST_BAD;
    } else if (!(backing=ld_preview_diag_ref(c,list,0xfu)) ||
               ld_preview_diag_cid(backing)!=LD_CID_ARRAY ||
               !ld_read_heap(backing+0xbu,&capacity,sizeof capacity)) {
        s.status=LD_PREVIEW_BACKING_BAD;
    } else if (!ld_preview_diag_index_bounds(len,capacity,s.index,&s.length,&s.capacity)) {
        s.status=LD_PREVIEW_INDEX_BAD;
    } else if (!(item=ld_preview_diag_ref(c,backing,0xfu+(unsigned)s.index*4u)) ||
               (s.cid=ld_preview_diag_cid(item))!=0xa99u ||
               !ld_read_heap(item+7u,s.values,sizeof s.values)) {
        s.status=LD_PREVIEW_ITEM_BAD;
    } else if (!ld_preview_diag_values_valid(s.values)) {
        s.status=LD_PREVIEW_VALUES_BAD;
        memset(s.values,0,sizeof s.values);
    } else {
        s.status=LD_PREVIEW_OK;
    }
    if (s.status!=LD_PREVIEW_OK) memset(s.values,0,sizeof s.values);
    static __thread struct ld_preview_diag_seen seen[LD_PREVIEW_DIAG_SEEN_MAX];
    if (!ld_preview_diag_new_sample(seen,&s) ||
        !ld_preview_diag_claim(&g_preview_diag_children,1,256)) return;
    LD_PREVIEW_RECORD("preview diag child-layout id=%lld span=%lldx%lld index=%lld status=%u list_len=%u backing_len=%u cid=0x%x whxy_bits=%016llx,%016llx,%016llx,%016llx visibility=unknown",
         (long long)s.id,(long long)s.sx,(long long)s.sy,(long long)s.index,
         s.status,s.length,s.capacity,s.cid,
         (unsigned long long)s.values[0],(unsigned long long)s.values[1],
         (unsigned long long)s.values[2],(unsigned long long)s.values[3]);
}
LD_DART_OBSERVER(repl_preview_diag_child, ld_preview_diag_child, g_orig_preview_diag_child)

/* Actual parent background widget, independent of using the light-glass
 * material or installing the scope/render hooks. It reads controller+model
 * via the exact FolderBackgroundWidget.build at 17ca9dc. */
__attribute__((used)) static void ld_preview_diag_background(struct ld_dart_context *c)
{
    if (!__atomic_load_n(&g_preview_diag_ready,__ATOMIC_ACQUIRE) ||
        !__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED) ||
        __atomic_load_n(&g_preview_diag_backgrounds,__ATOMIC_RELAXED)>=64) return;
    struct ld_preview_diag_sample s={.id=-1,.sx=-1,.sy=-1,.index=-1};
    uintptr_t ctrl=ld_preview_diag_ref(c,c->x[1],0x2bu);
    if (ld_preview_diag_model(c->x[28]<<32,c->x[22],ctrl,&s.id,&s.sx,&s.sy)) {
        if (s.sx==1 && s.sy==1) return;
        s.status=LD_PREVIEW_OK;
    } else s.status=LD_PREVIEW_MODEL_MISSING;
    static __thread struct ld_preview_diag_seen seen[LD_PREVIEW_DIAG_SEEN_MAX];
    if (!ld_preview_diag_new_sample(seen,&s) ||
        !ld_preview_diag_claim(&g_preview_diag_backgrounds,1,64)) return;
    LD_PREVIEW_RECORD("preview diag parent-background-build id=%lld span=%lldx%lld status=%u native_group=unlinked",
         (long long)s.id,(long long)s.sx,(long long)s.sy,s.status);
}
LD_DART_OBSERVER(repl_preview_diag_background, ld_preview_diag_background, g_orig_preview_diag_background)

/* Existing parent scope callback calls this before executing the original.
 * The exact controllerId getter reads state.widget + 0xb as raw int64.
 * Compare it with this same widget's controller.model ID before claiming ID. */
static void ld_preview_diag_parent(const uint64_t x[31], uintptr_t actual_site)
{
    if (!__atomic_load_n(&g_preview_diag_ready, __ATOMIC_ACQUIRE) ||
        !__atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED) ||
        actual_site != g_preview_diag_parent_site ||
        __atomic_load_n(&g_preview_diag_parents,__ATOMIC_RELAXED)>=64) return;
    uint32_t widget_ref = 0, ctrl_ref = 0;
    int64_t widget_id = -1, model_id = -1, sx = -1, sy = -1;
    uintptr_t base = x[28] << 32, widget = 0;
    int matched = (x[1] & 1u) && x[1] != x[22] &&
        ld_read_heap(x[1] + 0xbu, &widget_ref, 4) &&
        (widget_ref & 1u) && widget_ref != (uint32_t)x[22] &&
        (widget = base + widget_ref) &&
        ld_read_heap(widget + 0xbu, &widget_id, 8) &&
        ld_read_heap(widget + 0x13u, &ctrl_ref, 4) &&
        (ctrl_ref & 1u) && ctrl_ref != (uint32_t)x[22] &&
        ld_preview_diag_model(base, x[22], base + ctrl_ref, &model_id, &sx, &sy) &&
        widget_id == model_id;
    struct ld_preview_diag_sample sample={.id=matched?widget_id:-1,.sx=sx,.sy=sy,
        .index=-1,.status=matched?LD_PREVIEW_OK:LD_PREVIEW_MODEL_MISSING};
    static __thread struct ld_preview_diag_seen seen[LD_PREVIEW_DIAG_SEEN_MAX];
    if (!ld_preview_diag_new_sample(seen,&sample) ||
        !ld_preview_diag_claim(&g_preview_diag_parents,1,64)) return;
    if (matched)
        LD_PREVIEW_RECORD("preview diag parent-build id=%lld span=%lldx%lld native_group=unlinked",
            (long long)widget_id, (long long)sx, (long long)sy);
    else
        LD_PREVIEW_RECORD("preview diag parent-build unverified controller-id/model-id");
}

static void ld_preview_diag_install(const struct native_api *api, const ld_lib_info *lib)
{
    if (!__atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED) || g_orig_preview_diag_child ||
        g_preview_diag_attempted) return;
    g_preview_diag_attempted = 1;
    uintptr_t child = 0, caller = 0, parent = 0, background = 0;
    static const unsigned char hash0[32] = {0xfb,0x94,0xad,0xe7,0x3d,0x5e,0x29,0x06,0x48,0x0a,0xfb,0xa1,0x8f,0x9e,0xdf,0xe7,0x49,0xd2,0xcf,0xe2,0x6b,0x36,0xe1,0xd8,0x13,0x49,0x7a,0x7d,0xa8,0x98,0x5f,0x62};
    static const unsigned char hash1[32] = {0x14,0xcf,0xad,0xfb,0x3c,0xeb,0x6a,0x57,0xd0,0x01,0x0c,0xb6,0x45,0x21,0x74,0x60,0x4e,0x35,0x78,0x61,0x5b,0x36,0x6d,0x36,0x84,0xf9,0xfa,0x46,0x02,0xf5,0xc8,0xe5};
    static const unsigned char hash2[32] = {0x6d,0x22,0xd7,0x2d,0x8c,0xdc,0x59,0x0b,0xcb,0xf2,0xb4,0xae,0x7d,0xe6,0xe8,0xe1,0xbc,0x69,0xf4,0x25,0xca,0xe5,0x48,0x58,0x07,0xc4,0xa3,0x91,0x07,0x15,0xd0,0xc1};
    static const unsigned char hash3[32] = {0xa8,0x6a,0xf0,0x60,0x0c,0x72,0xfe,0x88,0xd2,0xe4,0x41,0xd2,0x6e,0xeb,0x3a,0xd6,0x44,0x57,0x55,0x53,0x88,0xaf,0xd1,0xbd,0x5f,0xe9,0x5c,0x0e,0x72,0x6c,0x6a,0x67};
    static const unsigned char hash4[32] = {0xd5,0x95,0x23,0x6f,0xa1,0x37,0xad,0x1a,0x18,0xff,0x43,0x5a,0xbe,0xe4,0xd5,0xba,0x78,0x15,0x86,0xc4,0x43,0x03,0x7d,0x8f,0x39,0x0d,0x88,0x53,0x14,0xcf,0xbb,0xc3};
    static const unsigned char hash5[32] = {0x73,0x56,0x76,0xb6,0xd6,0x15,0xe4,0xcd,0x8b,0xe1,0xc6,0x0e,0xb3,0x44,0x0e,0x5a,0x9b,0x66,0x1d,0xba,0xcc,0x24,0x72,0x49,0x89,0x18,0xa2,0xbe,0x95,0x4b,0x49,0x2f};
    static const unsigned char hash6[32] = {0x20,0x23,0x3a,0xf3,0xf6,0xbe,0x19,0x19,0x4f,0x74,0xa3,0xa0,0x39,0xce,0xf9,0x9b,0xa8,0xab,0xb1,0xda,0x9e,0xbe,0x39,0x59,0xe0,0xb5,0x2a,0x9c,0x55,0xef,0x52,0xd9};
    static const unsigned char hash7[32] = {0xf1,0xd7,0xdc,0x74,0xae,0xd4,0x04,0xf0,0x32,0xd7,0xcd,0x79,0x19,0x75,0xee,0xdc,0x7d,0x0f,0xff,0xff,0xb7,0x68,0xf1,0xbd,0x62,0x2a,0x2d,0xd7,0x31,0xd6,0x45,0x7f};
    if (
        !ld_preview_diag_body(lib, 0x17c34e8u, 64, hash0, &child) ||
        !ld_preview_diag_body(lib, 0x17abc90u, 988, hash1, &caller) ||
        !ld_preview_diag_body(lib, 0x147ea58u, 232, hash2, &parent) ||
        !ld_preview_diag_body(lib, 0x1874328u, 76, hash3, NULL) ||
        !ld_preview_diag_body(lib, 0x9c8008u, 1412, hash4, NULL) ||
        !ld_preview_diag_body(lib, 0xb77464u, 276, hash5, NULL) ||
        !ld_preview_diag_body(lib, 0x191fd0cu, 1304, hash6, NULL) ||
        !ld_hook_site_safe(child, "preview_diag_child") ||
        !ld_pin_code_pages_soft(child, 16)) {
        LD_PREVIEW_RECORD("preview diag skipped: AOT body mismatch/already hooked or unsafe site");
        return;
    }
    g_preview_diag_parent_site = parent;
    g_preview_diag_child_lr = caller + 0x98u;
    int parent_rc=-1;
    if (ld_preview_diag_body(lib,0x17ca8e0u,516,hash7,&background) &&
        ld_hook_site_safe(background,"preview_diag_background") &&
        ld_pin_code_pages_soft(background,16)) {
        parent_rc=api->hook((void *)background,(void *)repl_preview_diag_background,
                            &g_orig_preview_diag_background);
    }
    if (api->hook((void *)child, (void *)repl_preview_diag_child,
                  &g_orig_preview_diag_child) == 0 && g_orig_preview_diag_child) {
        __atomic_store_n(&g_preview_diag_ready, 1, __ATOMIC_RELEASE);
        LD_PREVIEW_RECORD("preview diag enabled v2: exact 1383 AOT, child=1 background=%d, 256 unique child/64 unique parent records, no renderer change",
             parent_rc==0 && g_orig_preview_diag_background!=NULL);
    } else LD_PREVIEW_RECORD("preview diag skipped: child hook failed; parent observer inactive");
}
#endif
