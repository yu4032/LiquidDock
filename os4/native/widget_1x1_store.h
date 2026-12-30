#ifndef LD_WIDGET_1X1_STORE_H
#define LD_WIDGET_1X1_STORE_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "bootlog.h"
#include "dart_heap.h"
#include "executable_range.h"
#include "lib_base.h"
#include "native_api.h"

#define LD_ENLARGED_WIDGETS_FILE \
    "/data/user_de/0/com.miui.home/files/liquiddock-enlarged-widgets.txt"

/* Target indices matching Os4GlassSymbols.widgetResizeSymbolNames */
enum {
    LD_W1X1_IS_VALID = 0,
    LD_W1X1_SUPPORT_SIZE_ADAPT = 1,
    LD_W1X1_RESOLVE_MENU_TITLE = 2,
    LD_W1X1_CHECK_RESIZE_ON_DROP = 3,
    LD_W1X1_IS_LEGAL_XY = 4,
    LD_W1X1_IS_CELL_OCCUPIED_EXCEPT = 5,
    LD_W1X1_SHOW_NO_SPACE_TOAST = 6,
    LD_W1X1_ADD_RESIZE_FRAME = 7,
    LD_W1X1_COMMIT_WIDGET_RESIZE = 8,
    LD_W1X1_RESIZE_WIDGET_IF_NEEDED = 9,
    LD_W1X1_ALLOC_TWO_BYTE_STRING = 10,
    LD_W1X1_ON_ITEM_CLICK = 11,
    LD_W1X1_I_ON_ITEM_CLICK = 12,
    LD_W1X1_MENU_ITEM_BUILD = 13,
    LD_W1X1_UPDATE_OCCUPIED_MARKS = 14,
    LD_W1X1_MAML_WIDGET_COPY = 15,
    LD_W1X1_WS_ON_INIT = 16,
    LD_W1X1_GET_CELL_LAYOUT_BY_ID = 17,
    LD_W1X1_REQUEST_UPDATE_GRID_CELLS = 18,
    LD_W1X1_UPDATE_ITEM_DATABASE = 19,
    LD_W1X1_APP_WIDGET_COPY = 20,
    LD_W1X1_REQUIRED_COUNT = 20,
    LD_W1X1_TARGET_COUNT = 21,
};

static void *g_w1x1_rt[LD_W1X1_TARGET_COUNT];
static void *g_orig_w1x1_is_valid __attribute__((used));
static void *g_orig_w1x1_support __attribute__((used));
static void *g_orig_w1x1_title __attribute__((used));
static void *g_orig_w1x1_drop __attribute__((used));
static void *g_orig_w1x1_resize_needed __attribute__((used));
static void *g_orig_w1x1_item_click __attribute__((used));
static void *g_orig_w1x1_menu_item_build __attribute__((used));
static void *g_orig_w1x1_ws_on_init __attribute__((used));
static bool g_w1x1_menu_installed;

static volatile int64_t g_w1x1_last_widget_id;
static volatile int g_w1x1_last_valid;
static volatile int g_w1x1_last_is_1x1;
static volatile uintptr_t g_w1x1_ws_ctrl;
static volatile uint32_t g_w1x1_ws_ctrl_cid;
static volatile uint32_t g_w1x1_size_adapt_cid;
static volatile uint32_t g_w1x1_stock_title_comp;
static uint32_t g_w1x1_app_widget_cid = 0x877;
static volatile uint32_t g_w1x1_maml_cid;
static int g_w1x1_resize_mgr_off_ok;

/* Only valid on the calling Dart thread, for the synchronous resize calls. */
static __thread struct {
    int active;
    uintptr_t widget;
    int64_t cell_x;
    int64_t cell_y;
    int64_t span_x;
    int64_t span_y;
    uintptr_t frame;
    uintptr_t frame_rx;
    uint32_t frame_cid;
    uint32_t previous_frame[4];
} g_w1x1_pending;

#define LD_W1X1_MAX_ENLARGED 64
struct ld_w1x1_pos { int64_t screen, x, y; };
static struct {
    struct ld_w1x1_pos key;
    int32_t orig_x;
    int32_t orig_y;
    int64_t item_id;
} g_w1x1_enlarged[LD_W1X1_MAX_ENLARGED];
static size_t g_w1x1_enlarged_count;
static int g_w1x1_enlarged_loaded;
static int g_w1x1_has_enlarged __attribute__((used));
static int g_w1x1_maml_corner_gate __attribute__((used));

/* Widget proportional 2x scaling targets matching Os4GlassSymbols.widgetScaleSymbolNames */
enum {
    LD_WSCALE_PAD_WRAP = 0,
    LD_WSCALE_PHONE_BUILD = 1,
    LD_WSCALE_PAD_BUILD = 2,
    LD_WSCALE_MAML_BUILD = 3,
    LD_WSCALE_WRAP_STACK_BG = 4,
    LD_WSCALE_GET_DEFAULT_OPTIONS = 5,
    LD_WSCALE_MAML_GET_RESIZE_SCALE = 6,
    LD_WSCALE_MAML_PUSH_UPDATE_SCALE = 7,
    LD_WSCALE_CONTAINER_WIDTH = 8,
    LD_WSCALE_CONTAINER_HEIGHT = 9,
    LD_WSCALE_TOP_PADDING = 10,
    LD_WSCALE_MIUI_PADDING_TOP = 11,
    LD_WSCALE_PAD_SPLIT_SCALE = 12,
    LD_WSCALE_MAML_CORNER_RADIUS = 13,
    LD_WSCALE_GADGET_WRAP = 14,
    LD_WSCALE_GADGET_GET_RESIZE_SCALE = 15,
    LD_WSCALE_REQUIRED_COUNT = 13,
    LD_WSCALE_TARGET_COUNT = 16,
};

static void *g_w1x1_scale_rt[LD_WSCALE_TARGET_COUNT];
static void *g_orig_w1x1_pad_wrap __attribute__((used));
static void *g_orig_w1x1_pad_obx __attribute__((used));
static void *g_orig_w1x1_phone_obx __attribute__((used));
static void *g_orig_w1x1_maml_obx __attribute__((used));
static void *g_orig_w1x1_wrap_stack_bg __attribute__((used));
static void *g_orig_w1x1_get_default_options __attribute__((used));
static void *g_orig_w1x1_maml_get_resize_scale __attribute__((used));
static void *g_orig_w1x1_maml_push_update_scale __attribute__((used));
static void *g_orig_w1x1_maml_update_scale __attribute__((used));
static void *g_orig_w1x1_maml_corner_radius __attribute__((used));
static void *g_orig_w1x1_gadget_wrap __attribute__((used));
static void *g_orig_w1x1_gadget_get_resize_scale __attribute__((used));
static bool g_w1x1_scale_installed;

static struct {
    int ready;
    void *alloc_double_slow;
    void *alloc_sized_box;
    void *alloc_transform;
    void *ctor_transform_scale;
    void *alloc_overflow_box;
    uintptr_t pad_obx_rt;
    uintptr_t phone_obx_rt;
    uintptr_t maml_obx_rt;
    uintptr_t maml_update_scale_rt;
    size_t tlab_top_off;
    size_t off_sb_w;
    size_t off_sb_h;
    size_t off_sb_child;
    uintptr_t ts_args_pp_off;
    uintptr_t ob_align_pp_off;
    uintptr_t ob_fit_pp_off;
    size_t off_ob_align;
    size_t off_ob_maxw;
    size_t off_ob_maxh;
    size_t off_ob_fit;
    size_t off_ob_child;
    size_t off_wc_item;
    size_t off_obx_wc;
    size_t off_maml_ctrl_item;
    /* [LEGACY-COMPAT] 旧版桌面（如 8.01.02.9261）Transform.scale 通过 Dart 栈 [x15]
     * 传装箱 Double，新版桌面通过 d0 传未装箱 double。 */
    int ts_scale_boxed_stack;
} g_w1x1_scale;

static struct {
    int active;
    double w;
    double h;
    uintptr_t item;
} g_w1x1_pending_wrap;

static int g_w1x1_in_opt;
static int g_w1x1_in_maml_scale;
static int g_w1x1_in_maml_push;
static int g_w1x1_halve_maml_update_scale __attribute__((used));

/* Interceptor trampoline using a temporary C stack below Dart SP (x15),
 * never pushing onto hardware SP (CSP) which sits near the stack trim boundary.
 * callback(struct ld_dart_context *c): return 1 to return c->x[0] directly, 0 to tail-call original.
 */
#define LD_DART_INTERCEPTOR(name, callback, original) \
__attribute__((naked, used)) static void name(void) { \
    __asm__ volatile( \
        "stp x16, x17, [x15, #-16]\n" \
        "mov x16, sp\n" \
        "sub x17, x15, #832\n" \
        "and x17, x17, #0xfffffffffffffff0\n" \
        "mov sp, x17\n" \
        "str x16, [sp, #776]\n" \
        "stp x0, x1, [sp, #0]\n" \
        "stp x2, x3, [sp, #16]\n" \
        "stp x4, x5, [sp, #32]\n" \
        "stp x6, x7, [sp, #48]\n" \
        "stp x8, x9, [sp, #64]\n" \
        "stp x10, x11, [sp, #80]\n" \
        "stp x12, x13, [sp, #96]\n" \
        "stp x14, x15, [sp, #112]\n" \
        "ldur x16, [x15, #-16]\n" \
        "ldur x17, [x15, #-8]\n" \
        "stp x16, x17, [sp, #128]\n" \
        "stp x18, x19, [sp, #144]\n" \
        "stp x20, x21, [sp, #160]\n" \
        "stp x22, x23, [sp, #176]\n" \
        "stp x24, x25, [sp, #192]\n" \
        "stp x26, x27, [sp, #208]\n" \
        "stp x28, x29, [sp, #224]\n" \
        "str x30, [sp, #240]\n" \
        "stp q0, q1, [sp, #256]\n" \
        "stp q2, q3, [sp, #288]\n" \
        "stp q4, q5, [sp, #320]\n" \
        "stp q6, q7, [sp, #352]\n" \
        "stp q8, q9, [sp, #384]\n" \
        "stp q10, q11, [sp, #416]\n" \
        "stp q12, q13, [sp, #448]\n" \
        "stp q14, q15, [sp, #480]\n" \
        "stp q16, q17, [sp, #512]\n" \
        "stp q18, q19, [sp, #544]\n" \
        "stp q20, q21, [sp, #576]\n" \
        "stp q22, q23, [sp, #608]\n" \
        "stp q24, q25, [sp, #640]\n" \
        "stp q26, q27, [sp, #672]\n" \
        "stp q28, q29, [sp, #704]\n" \
        "stp q30, q31, [sp, #736]\n" \
        "mrs x16, nzcv\n" \
        "str x16, [sp, #768]\n" \
        "mov x0, sp\n" \
        "bl " #callback "\n" \
        "cbnz w0, 1f\n" \
        "ldr x16, [sp, #768]\n" \
        "msr nzcv, x16\n" \
        "ldp q0, q1, [sp, #256]\n" \
        "ldp q2, q3, [sp, #288]\n" \
        "ldp q4, q5, [sp, #320]\n" \
        "ldp q6, q7, [sp, #352]\n" \
        "ldp q8, q9, [sp, #384]\n" \
        "ldp q10, q11, [sp, #416]\n" \
        "ldp q12, q13, [sp, #448]\n" \
        "ldp q14, q15, [sp, #480]\n" \
        "ldp q16, q17, [sp, #512]\n" \
        "ldp q18, q19, [sp, #544]\n" \
        "ldp q20, q21, [sp, #576]\n" \
        "ldp q22, q23, [sp, #608]\n" \
        "ldp q24, q25, [sp, #640]\n" \
        "ldp q26, q27, [sp, #672]\n" \
        "ldp q28, q29, [sp, #704]\n" \
        "ldp q30, q31, [sp, #736]\n" \
        "ldp x0, x1, [sp, #0]\n" \
        "ldp x2, x3, [sp, #16]\n" \
        "ldp x4, x5, [sp, #32]\n" \
        "ldp x6, x7, [sp, #48]\n" \
        "ldp x8, x9, [sp, #64]\n" \
        "ldp x10, x11, [sp, #80]\n" \
        "ldp x12, x13, [sp, #96]\n" \
        "ldp x14, x15, [sp, #112]\n" \
        "ldr x17, [sp, #136]\n" \
        "ldp x18, x19, [sp, #144]\n" \
        "ldp x20, x21, [sp, #160]\n" \
        "ldp x22, x23, [sp, #176]\n" \
        "ldp x24, x25, [sp, #192]\n" \
        "ldp x26, x27, [sp, #208]\n" \
        "ldp x28, x29, [sp, #224]\n" \
        "ldr x30, [sp, #240]\n" \
        "ldr x16, [sp, #776]\n" \
        "mov sp, x16\n" \
        "adrp x16, " #original "\n" \
        "ldr x16, [x16, :lo12:" #original "]\n" \
        "br x16\n" \
        "1:\n" \
        "ldr x16, [sp, #768]\n" \
        "msr nzcv, x16\n" \
        "ldp q0, q1, [sp, #256]\n" \
        "ldp q2, q3, [sp, #288]\n" \
        "ldp q4, q5, [sp, #320]\n" \
        "ldp q6, q7, [sp, #352]\n" \
        "ldp q8, q9, [sp, #384]\n" \
        "ldp q10, q11, [sp, #416]\n" \
        "ldp q12, q13, [sp, #448]\n" \
        "ldp q14, q15, [sp, #480]\n" \
        "ldp q16, q17, [sp, #512]\n" \
        "ldp q18, q19, [sp, #544]\n" \
        "ldp q20, q21, [sp, #576]\n" \
        "ldp q22, q23, [sp, #608]\n" \
        "ldp q24, q25, [sp, #640]\n" \
        "ldp q26, q27, [sp, #672]\n" \
        "ldp q28, q29, [sp, #704]\n" \
        "ldp q30, q31, [sp, #736]\n" \
        "ldp x0, x1, [sp, #0]\n" \
        "ldp x2, x3, [sp, #16]\n" \
        "ldp x4, x5, [sp, #32]\n" \
        "ldp x6, x7, [sp, #48]\n" \
        "ldr x15, [sp, #120]\n" \
        "ldp x18, x19, [sp, #144]\n" \
        "ldp x20, x21, [sp, #160]\n" \
        "ldp x22, x23, [sp, #176]\n" \
        "ldp x24, x25, [sp, #192]\n" \
        "ldp x26, x27, [sp, #208]\n" \
        "ldp x28, x29, [sp, #224]\n" \
        "ldr x30, [sp, #240]\n" \
        "ldr x16, [sp, #776]\n" \
        "mov sp, x16\n" \
        "ret\n" \
    ); \
}

#define LD_DART_INTERCEPTOR_GATED(name, gate_var, callback, original) \
LD_DART_INTERCEPTOR(name##_inner, callback, original) \
__attribute__((naked, used)) static void name(void) { \
    __asm__ volatile( \
        "adrp x16, " #gate_var "\n" \
        "add  x16, x16, :lo12:" #gate_var "\n" \
        "ldar w16, [x16]\n" \
        "cbz  w16, 1f\n" \
        "b    " #name "_inner\n" \
        "1:\n" \
        "adrp x16, " #original "\n" \
        "ldr  x16, [x16, :lo12:" #original "]\n" \
        "br   x16\n" \
    ); \
}

/* Uses shared ld_dart_call_raw from dart_observer.h. */

static inline uint32_t ld_dart_cid(uintptr_t obj)
{
    if (!(obj & 1)) return 0;
    uint64_t hdr = 0;
    if (!ld_read_heap(obj - 1, &hdr, sizeof hdr)) return 0;
    return (uint32_t)((hdr >> 12) & 0xfffffu);
}

static inline struct ld_w1x1_pos ld_w1x1_pos_key(int64_t screen, int64_t x, int64_t y)
{
    return (struct ld_w1x1_pos){ screen, x, y };
}

static void ld_w1x1_save_enlarged(void)
{
    /* Never truncate the last usable index if a write is interrupted. */
    const char *tmp = LD_ENLARGED_WIDGETS_FILE ".tmp";
    FILE *f = fopen(tmp, "w");
    if (!f) { ld_blog("widget resize: cannot open temporary index"); return; }
    int ok = 1;
    for (size_t i = 0; i < g_w1x1_enlarged_count; i++) {
        struct ld_w1x1_pos k = g_w1x1_enlarged[i].key;
        if (fprintf(f, "v2 %lld %lld %lld %d %d %lld\n",
                    (long long)k.screen, (long long)k.x, (long long)k.y,
                    g_w1x1_enlarged[i].orig_x, g_w1x1_enlarged[i].orig_y,
                    (long long)g_w1x1_enlarged[i].item_id) < 0) { ok = 0; break; }
    }
    if (fclose(f) != 0 || !ok || rename(tmp, LD_ENLARGED_WIDGETS_FILE) != 0) {
        remove(tmp);
        ld_blog("widget resize: failed to persist index");
    }
}

static inline void ld_w1x1_update_enlarged_gate(void)
{
    int has = (g_w1x1_enlarged_count > 0) ? 1 : 0;
    __atomic_store_n(&g_w1x1_has_enlarged, has, __ATOMIC_RELEASE);
    int maml_gate = (has || g_home_options.prismal.widget_corner > 0.0) ? 1 : 0;
    __atomic_store_n(&g_w1x1_maml_corner_gate, maml_gate, __ATOMIC_RELEASE);
}

static void ld_w1x1_load_enlarged(void)
{
    if (g_w1x1_enlarged_loaded) return;
    g_w1x1_enlarged_loaded = 1;
    FILE *f = fopen(LD_ENLARGED_WIDGETS_FILE, "r");
    if (!f) {
        ld_w1x1_update_enlarged_gate();
        return;
    }
    char line[128];
    while (g_w1x1_enlarged_count < LD_W1X1_MAX_ENLARGED &&
           fgets(line, sizeof line, f)) {
        unsigned long long k = 0;
        int ox = 0, oy = 0;
        long long id = 0;
        long long screen, x, y;
        if (sscanf(line, "v2 %lld %lld %lld %d %d %lld", &screen, &x, &y, &ox, &oy, &id) != 6) {
            int n = sscanf(line, "%llx %d %d %lld", &k, &ox, &oy, &id);
            if (n < 3) continue;
            screen = k >> 32;
            x = (k >> 16) & 0xffff;
            y = k & 0xffff;
            /* v1 encoded (0,0,0) and (0,0,1) as 1. Keep the record for an
             * exact ID match; never guess which cell owns an ambiguous row. */
            if (k == 1) y = -1;
            if (n < 4) id = 0;
        }
        size_t i = g_w1x1_enlarged_count++;
        g_w1x1_enlarged[i].key = ld_w1x1_pos_key(screen, x, y);
        g_w1x1_enlarged[i].orig_x = ox;
        g_w1x1_enlarged[i].orig_y = oy;
        g_w1x1_enlarged[i].item_id = id > 0 ? id : 0;
    }
    fclose(f);
    ld_w1x1_update_enlarged_gate();
}

/* An identified record belongs to its ID, even after a move. Only records
 * without an identity can be matched by position. Exact ID always wins. */
static size_t ld_w1x1_enlarged_index(struct ld_w1x1_pos key, int64_t id)
{
    ld_w1x1_load_enlarged();
    size_t fallback = LD_W1X1_MAX_ENLARGED;
    for (size_t i = 0; i < g_w1x1_enlarged_count; ++i) {
        int64_t saved_id = g_w1x1_enlarged[i].item_id;
        if (saved_id > 0) {
            if (saved_id == id) return i;
            continue;
        }
        struct ld_w1x1_pos k = g_w1x1_enlarged[i].key;
        if (k.y >= 0 && k.screen == key.screen && k.x == key.x && k.y == key.y)
            fallback = i;
    }
    return fallback;
}

static int ld_w1x1_find_enlarged(struct ld_w1x1_pos key, int64_t id, int32_t *ox, int32_t *oy)
{
    size_t i = ld_w1x1_enlarged_index(key, id);
    if (i == LD_W1X1_MAX_ENLARGED) return 0;
    if (ox) *ox = g_w1x1_enlarged[i].orig_x;
    if (oy) *oy = g_w1x1_enlarged[i].orig_y;
    return 1;
}

/* Migrate an unambiguous legacy record when a live, enlarged model supplies
 * its ID. It then follows the widget rather than the next occupant of its cell.
 * The resize transaction uses the read-only lookup above while planning. */
static int ld_w1x1_recognize_enlarged(struct ld_w1x1_pos key, int64_t id)
{
    size_t i = ld_w1x1_enlarged_index(key, id);
    if (i == LD_W1X1_MAX_ENLARGED) return 0;
    if (id > 0 && g_w1x1_enlarged[i].item_id <= 0) {
        g_w1x1_enlarged[i].item_id = id;
        ld_w1x1_save_enlarged();
    }
    return 1;
}

static void ld_w1x1_add_enlarged(struct ld_w1x1_pos key, int32_t ox, int32_t oy, int64_t id)
{
    size_t i = ld_w1x1_enlarged_index(key, id);
    if (i == LD_W1X1_MAX_ENLARGED) {
        if (g_w1x1_enlarged_count == LD_W1X1_MAX_ENLARGED) return;
        i = g_w1x1_enlarged_count++;
    }
    g_w1x1_enlarged[i].key = key;
    g_w1x1_enlarged[i].orig_x = ox;
    g_w1x1_enlarged[i].orig_y = oy;
    g_w1x1_enlarged[i].item_id = id > 0 ? id : 0;
    ld_w1x1_update_enlarged_gate();
    ld_w1x1_save_enlarged();
}

static void ld_w1x1_remove_enlarged(struct ld_w1x1_pos key, int64_t id)
{
    size_t i = ld_w1x1_enlarged_index(key, id);
    if (i == LD_W1X1_MAX_ENLARGED) return;
    g_w1x1_enlarged[i] = g_w1x1_enlarged[--g_w1x1_enlarged_count];
    ld_w1x1_update_enlarged_gate();
    ld_w1x1_save_enlarged();
}

enum {
    LD_WRESIZE_NONE = 0,
    LD_WRESIZE_1X1_TO_2X2 = 1,
    LD_WRESIZE_2X2_TO_1X1 = 2,
    LD_WRESIZE_2X1_TO_4X2 = 3,
    LD_WRESIZE_4X2_TO_2X1 = 4,
    LD_WRESIZE_2X2_TO_4X4 = 5,
    LD_WRESIZE_4X4_TO_2X2 = 6,
};

static inline int ld_w1x1_is_enlarged_item(struct ld_dart_context *c, uintptr_t widget,
                                          int64_t *orig_sx_out, int64_t *orig_sy_out)
{
    if (!__atomic_load_n(&g_w1x1_has_enlarged, __ATOMIC_ACQUIRE)) return 0;
    if (!widget || !(widget & 1) || widget == c->x[22] || ld_dart_is_ro_addr(widget)) return 0;
    int64_t sx = ld_heap_i64(widget, g_ld_off.item_span_x);
    int64_t sy = ld_heap_i64(widget, g_ld_off.item_span_y);
    int64_t osx = 0, osy = 0;
    if (sx == 2 && sy == 2) {
        osx = 1; osy = 1;
    } else if (sx == 4 && sy == 2) {
        osx = 2; osy = 1;
    } else if (sx == 4 && sy == 4) {
        osx = 2; osy = 2;
    } else {
        return 0;
    }
    int64_t sid = ld_heap_i64(widget, g_ld_off.item_screen);
    int64_t cx = ld_heap_i64(widget, g_ld_off.item_cell_x);
    int64_t cy = ld_heap_i64(widget, g_ld_off.item_cell_y);
    int64_t id = ld_heap_i64(widget, g_ld_off.item_id);
    if (!ld_w1x1_recognize_enlarged(ld_w1x1_pos_key(sid, cx, cy), id)) return 0;
    if (orig_sx_out) *orig_sx_out = osx;
    if (orig_sy_out) *orig_sy_out = osy;
    return 1;
}

static inline int ld_w1x1_is_toggle_target(struct ld_dart_context *c, uintptr_t widget, int *mode_out)
{
    if (!widget || !(widget & 1) || widget == c->x[22]) return 0;
    int64_t sx = ld_heap_i64(widget, g_ld_off.item_span_x);
    int64_t sy = ld_heap_i64(widget, g_ld_off.item_span_y);
    if (sx == 1 && sy == 1) {
        if (mode_out) *mode_out = LD_WRESIZE_1X1_TO_2X2;
        return 1;
    }
    if (sx == 2 && sy == 2) {
        int64_t sid = ld_heap_i64(widget, g_ld_off.item_screen);
        int64_t cx = ld_heap_i64(widget, g_ld_off.item_cell_x);
        int64_t cy = ld_heap_i64(widget, g_ld_off.item_cell_y);
        int64_t id = ld_heap_i64(widget, g_ld_off.item_id);
        if (ld_w1x1_recognize_enlarged(ld_w1x1_pos_key(sid, cx, cy), id)) {
            if (mode_out) *mode_out = LD_WRESIZE_2X2_TO_1X1;
            return 1;
        }
        return 0;
    }
    if (sx == 2 && sy == 1) {
        if (mode_out) *mode_out = LD_WRESIZE_2X1_TO_4X2;
        return 1;
    }
    if (sx == 4 && sy == 2) {
        int64_t sid = ld_heap_i64(widget, g_ld_off.item_screen);
        int64_t cx = ld_heap_i64(widget, g_ld_off.item_cell_x);
        int64_t cy = ld_heap_i64(widget, g_ld_off.item_cell_y);
        int64_t id = ld_heap_i64(widget, g_ld_off.item_id);
        int64_t min_sx = ld_heap_i64(widget, g_ld_off.item_min_span_x);
        int64_t min_sy = ld_heap_i64(widget, g_ld_off.item_min_span_y);
        if (ld_w1x1_recognize_enlarged(ld_w1x1_pos_key(sid, cx, cy), id)
                || (min_sx >= 1 && min_sx <= 2 && min_sy == 1)) {
            if (mode_out) *mode_out = LD_WRESIZE_4X2_TO_2X1;
            return 1;
        }
        return 0;
    }
    if (sx == 4 && sy == 4) {
        int64_t sid = ld_heap_i64(widget, g_ld_off.item_screen);
        int64_t cx = ld_heap_i64(widget, g_ld_off.item_cell_x);
        int64_t cy = ld_heap_i64(widget, g_ld_off.item_cell_y);
        int64_t id = ld_heap_i64(widget, g_ld_off.item_id);
        if (ld_w1x1_recognize_enlarged(ld_w1x1_pos_key(sid, cx, cy), id)) {
            if (mode_out) *mode_out = LD_WRESIZE_4X4_TO_2X2;
            return 1;
        }
    }
    return 0;
}

static inline int ld_w1x1_resolve_toggle_mode(struct ld_dart_context *c, uintptr_t widget, int *mode_out)
{
    if (ld_w1x1_is_toggle_target(c, widget, mode_out)) return 1;
    if (widget && (widget & 1u) && widget != c->x[22] && g_w1x1_last_valid &&
            g_w1x1_last_is_1x1 == LD_WRESIZE_2X2_TO_4X4 &&
            ld_heap_i64(widget, g_ld_off.item_id) == g_w1x1_last_widget_id) {
        if (mode_out) *mode_out = LD_WRESIZE_2X2_TO_4X4;
        return 1;
    }
    return 0;
}

static int ld_w1x1_native_supports_resize(struct ld_dart_context *c, uintptr_t menu, uintptr_t widget)
{
    if (!g_orig_w1x1_support) return 0;
    uint8_t prev = __atomic_exchange_n(&g_ld_widget_native_resize_probe, 1u, __ATOMIC_ACQ_REL);
    uint64_t args[8] = { 0, menu, widget, 0, 0, 0, 0, 0 };
    uint64_t res = ld_dart_call_raw(c, g_orig_w1x1_support, args, 0);
    __atomic_store_n(&g_ld_widget_native_resize_probe, prev, __ATOMIC_RELEASE);
    return (res && (res & 1u) && res != c->x[22] && !(res & 0x10u)) ? 1 : 0;
}


#endif /* LD_WIDGET_1X1_STORE_H */
