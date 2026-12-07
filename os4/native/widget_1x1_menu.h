#ifndef LD_WIDGET_1X1_MENU_H
#define LD_WIDGET_1X1_MENU_H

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

static volatile uintptr_t g_w1x1_last_widget;
static volatile int g_w1x1_last_valid;
static volatile int g_w1x1_last_is_1x1;
static volatile uintptr_t g_w1x1_ws_ctrl;
static volatile uint32_t g_w1x1_ws_ctrl_cid;
static volatile uint32_t g_w1x1_size_adapt_cid;
static volatile uint32_t g_w1x1_stock_title_comp;
static uint32_t g_w1x1_app_widget_cid = 0x877;
static volatile uint32_t g_w1x1_maml_cid;

static struct {
    int active;
    uintptr_t widget;
    int64_t cell_x;
    int64_t cell_y;
    int64_t span_x;
    int64_t span_y;
} g_w1x1_pending;

#define LD_W1X1_MAX_ENLARGED 64
static struct {
    uint64_t key;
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

static inline uint64_t ld_w1x1_pos_key(int64_t screen_id, int64_t x, int64_t y)
{
    uint64_t k = ((uint64_t)(uint32_t)screen_id << 32) |
                 ((uint64_t)(uint16_t)x << 16) |
                 (uint16_t)y;
    return k ? k : 1;
}

static void ld_w1x1_save_enlarged(void)
{
    FILE *f = fopen(LD_ENLARGED_WIDGETS_FILE, "w");
    if (!f) return;
    for (size_t i = 0; i < g_w1x1_enlarged_count; i++) {
        if (g_w1x1_enlarged[i].item_id > 0) {
            fprintf(f, "%llx %d %d %lld\n",
                    (unsigned long long)g_w1x1_enlarged[i].key,
                    g_w1x1_enlarged[i].orig_x,
                    g_w1x1_enlarged[i].orig_y,
                    (long long)g_w1x1_enlarged[i].item_id);
        } else {
            fprintf(f, "%llx %d %d\n",
                    (unsigned long long)g_w1x1_enlarged[i].key,
                    g_w1x1_enlarged[i].orig_x,
                    g_w1x1_enlarged[i].orig_y);
        }
    }
    fclose(f);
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
        int n = sscanf(line, "%llx %d %d %lld", &k, &ox, &oy, &id);
        if (n >= 3) {
            g_w1x1_enlarged[g_w1x1_enlarged_count].key = (uint64_t)k;
            g_w1x1_enlarged[g_w1x1_enlarged_count].orig_x = ox;
            g_w1x1_enlarged[g_w1x1_enlarged_count].orig_y = oy;
            g_w1x1_enlarged[g_w1x1_enlarged_count].item_id = (n >= 4 && id > 0) ? (int64_t)id : 0;
            g_w1x1_enlarged_count++;
        }
    }
    fclose(f);
    ld_w1x1_update_enlarged_gate();
}

static int ld_w1x1_find_enlarged(uint64_t key, int64_t item_id, int32_t *ox, int32_t *oy)
{
    ld_w1x1_load_enlarged();
    if (item_id > 0) {
        for (size_t i = 0; i < g_w1x1_enlarged_count; i++) {
            if (g_w1x1_enlarged[i].item_id == item_id) {
                if (ox) *ox = g_w1x1_enlarged[i].orig_x;
                if (oy) *oy = g_w1x1_enlarged[i].orig_y;
                if (key && g_w1x1_enlarged[i].key != key) {
                    g_w1x1_enlarged[i].key = key;
                    ld_w1x1_save_enlarged();
                }
                return 1;
            }
        }
    }
    for (size_t i = 0; i < g_w1x1_enlarged_count; i++) {
        if (g_w1x1_enlarged[i].key == key &&
                (g_w1x1_enlarged[i].item_id <= 0 || item_id <= 0)) {
            if (ox) *ox = g_w1x1_enlarged[i].orig_x;
            if (oy) *oy = g_w1x1_enlarged[i].orig_y;
            if (item_id > 0 && g_w1x1_enlarged[i].item_id <= 0) {
                g_w1x1_enlarged[i].item_id = item_id;
                ld_w1x1_save_enlarged();
            }
            return 1;
        }
    }
    return 0;
}

static void ld_w1x1_add_enlarged(uint64_t key, int32_t ox, int32_t oy, int64_t item_id)
{
    ld_w1x1_load_enlarged();
    for (size_t i = 0; i < g_w1x1_enlarged_count; i++) {
        if ((item_id > 0 && g_w1x1_enlarged[i].item_id == item_id) ||
                g_w1x1_enlarged[i].key == key) {
            g_w1x1_enlarged[i].key = key;
            g_w1x1_enlarged[i].orig_x = ox;
            g_w1x1_enlarged[i].orig_y = oy;
            if (item_id > 0) g_w1x1_enlarged[i].item_id = item_id;
            ld_w1x1_save_enlarged();
            return;
        }
    }
    if (g_w1x1_enlarged_count < LD_W1X1_MAX_ENLARGED) {
        g_w1x1_enlarged[g_w1x1_enlarged_count].key = key;
        g_w1x1_enlarged[g_w1x1_enlarged_count].orig_x = ox;
        g_w1x1_enlarged[g_w1x1_enlarged_count].orig_y = oy;
        g_w1x1_enlarged[g_w1x1_enlarged_count].item_id = item_id > 0 ? item_id : 0;
        g_w1x1_enlarged_count++;
        ld_w1x1_update_enlarged_gate();
        ld_w1x1_save_enlarged();
    }
}

static void ld_w1x1_remove_enlarged(uint64_t key, int64_t item_id)
{
    ld_w1x1_load_enlarged();
    int removed = 0;
    for (size_t i = 0; i < g_w1x1_enlarged_count; ) {
        if ((item_id > 0 && g_w1x1_enlarged[i].item_id == item_id) ||
                g_w1x1_enlarged[i].key == key) {
            g_w1x1_enlarged[i] = g_w1x1_enlarged[g_w1x1_enlarged_count - 1];
            g_w1x1_enlarged_count--;
            removed = 1;
            continue;
        }
        i++;
    }
    if (removed) {
        ld_w1x1_update_enlarged_gate();
        ld_w1x1_save_enlarged();
    }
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
    if (!ld_w1x1_find_enlarged(ld_w1x1_pos_key(sid, cx, cy), id, NULL, NULL)) return 0;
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
        if (ld_w1x1_find_enlarged(ld_w1x1_pos_key(sid, cx, cy), id, NULL, NULL)) {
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
        if (ld_w1x1_find_enlarged(ld_w1x1_pos_key(sid, cx, cy), id, NULL, NULL)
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
        if (ld_w1x1_find_enlarged(ld_w1x1_pos_key(sid, cx, cy), id, NULL, NULL)) {
            if (mode_out) *mode_out = LD_WRESIZE_4X4_TO_2X2;
            return 1;
        }
    }
    return 0;
}

static inline int ld_w1x1_resolve_toggle_mode(struct ld_dart_context *c, uintptr_t widget, int *mode_out)
{
    if (ld_w1x1_is_toggle_target(c, widget, mode_out)) return 1;
    if (widget && widget == g_w1x1_last_widget && g_w1x1_last_valid &&
            g_w1x1_last_is_1x1 == LD_WRESIZE_2X2_TO_4X4) {
        if (mode_out) *mode_out = LD_WRESIZE_2X2_TO_4X4;
        return 1;
    }
    return 0;
}

static int ld_w1x1_native_supports_resize(struct ld_dart_context *c, uintptr_t menu, uintptr_t widget)
{
    if (!g_orig_w1x1_support) return 0;
    __atomic_store_n(&g_ld_widget_native_resize_probe, 1u, __ATOMIC_RELEASE);
    uint64_t args[8] = { 0, menu, widget, 0, 0, 0, 0, 0 };
    uint64_t res = ld_dart_call_raw(c, g_orig_w1x1_support, args, 0);
    __atomic_store_n(&g_ld_widget_native_resize_probe, 0u, __ATOMIC_RELEASE);
    return (res && (res & 1u) && res != c->x[22] && !(res & 0x10u)) ? 1 : 0;
}

__attribute__((used)) static int ld_w1x1_on_is_valid(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled) return 0;
    uintptr_t widget = c->x[2];
    uintptr_t item = c->x[3];
    uint32_t cid = ld_dart_cid(item);
    if (cid) g_w1x1_size_adapt_cid = cid;
    if (widget && (widget & 1) && widget != c->x[22]) {
        int is_1x1 = 0;
        g_w1x1_last_widget = widget;
        g_w1x1_last_valid = ld_w1x1_is_toggle_target(c, widget, &is_1x1);
        g_w1x1_last_is_1x1 = is_1x1;
    }
    return 0;
}
LD_DART_INTERCEPTOR(repl_w1x1_is_valid, ld_w1x1_on_is_valid, g_orig_w1x1_is_valid)

__attribute__((used)) static int ld_w1x1_on_support(struct ld_dart_context *c)
{
    g_ld_widget_native_resize_probe = 0;
    if (!g_home_options.widget_1x1_to_2x2_enabled) return 0;
    uintptr_t widget = c->x[2];
    int is_1x1 = 0;
    int match = ld_w1x1_is_toggle_target(c, widget, &is_1x1);
    if (match) {
        g_w1x1_last_widget = widget;
        g_w1x1_last_valid = 1;
        g_w1x1_last_is_1x1 = is_1x1;
        c->x[0] = c->x[22] + 0x20; /* Dart TRUE */
        return 1;
    }
    /* Native 2x2 widget (not enlarged from 1x1): inject 2x2 -> 4x4 ONLY if it does not
     * support native HyperOS resizing. */
    if (widget && (widget & 1) && widget != c->x[22]) {
        int64_t sx = ld_heap_i64(widget, g_ld_off.item_span_x);
        int64_t sy = ld_heap_i64(widget, g_ld_off.item_span_y);
        if (sx == 2 && sy == 2) {
            int native_ok = ld_w1x1_native_supports_resize(c, c->x[1], widget);
            g_w1x1_last_widget = widget;
            if (!native_ok) {
                g_w1x1_last_valid = 1;
                g_w1x1_last_is_1x1 = LD_WRESIZE_2X2_TO_4X4;
                c->x[0] = c->x[22] + 0x20; /* Dart TRUE */
                return 1;
            }
            g_w1x1_last_valid = 0;
            g_w1x1_last_is_1x1 = 0;
            c->x[0] = c->x[22] + 0x20; /* Native TRUE — let HyperOS handle stock resize */
            return 1;
        }
    }
    return 0;
}
LD_DART_INTERCEPTOR(repl_w1x1_support, ld_w1x1_on_support, g_orig_w1x1_support)

static uintptr_t ld_w1x1_make_dart_string(struct ld_dart_context *c, int mode)
{
    if (!g_w1x1_rt[LD_W1X1_ALLOC_TWO_BYTE_STRING]) return 0;
    /* UTF-16LE (7 chars each): "放大到 2×2" / "还原为 1×1" / "放大到 4×2" / "还原为 2×1" / "放大到 4×4" / "还原为 2×2" */
    static const uint16_t k_expand_2x2[7] = { 0x653E, 0x5927, 0x5230, 0x0020, 0x0032, 0x00D7, 0x0032 };
    static const uint16_t k_shrink_1x1[7] = { 0x8FD8, 0x539F, 0x4E3A, 0x0020, 0x0031, 0x00D7, 0x0031 };
    static const uint16_t k_expand_4x2[7] = { 0x653E, 0x5927, 0x5230, 0x0020, 0x0034, 0x00D7, 0x0032 };
    static const uint16_t k_shrink_2x1[7] = { 0x8FD8, 0x539F, 0x4E3A, 0x0020, 0x0032, 0x00D7, 0x0031 };
    static const uint16_t k_expand_4x4[7] = { 0x653E, 0x5927, 0x5230, 0x0020, 0x0034, 0x00D7, 0x0034 };
    static const uint16_t k_shrink_2x2[7] = { 0x8FD8, 0x539F, 0x4E3A, 0x0020, 0x0032, 0x00D7, 0x0032 };
    const uint16_t *chars = k_expand_2x2;
    if (mode == LD_WRESIZE_2X2_TO_1X1) chars = k_shrink_1x1;
    else if (mode == LD_WRESIZE_2X1_TO_4X2) chars = k_expand_4x2;
    else if (mode == LD_WRESIZE_4X2_TO_2X1) chars = k_shrink_2x1;
    else if (mode == LD_WRESIZE_2X2_TO_4X4) chars = k_expand_4x4;
    else if (mode == LD_WRESIZE_4X4_TO_2X2) chars = k_shrink_2x2;
    uint64_t args[8] = {0};
    uintptr_t s = (uintptr_t)ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_ALLOC_TWO_BYTE_STRING], args, (uint64_t)(7u << 1));
    if (!s || !(s & 1)) return 0;
    memcpy((void *)(s + 0xf), chars, sizeof k_expand_2x2);
    return s;
}

__attribute__((used)) static int ld_w1x1_on_title(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_w1x1_rt[LD_W1X1_ALLOC_TWO_BYTE_STRING]) return 0;
    uintptr_t item = c->x[1];
    uint32_t cid = ld_dart_cid(item);
    if (!cid || cid != g_w1x1_size_adapt_cid) return 0;
    int is_1x1 = 0;
    if (!ld_w1x1_is_toggle_target(c, g_w1x1_last_widget, &is_1x1)) {
        if (!g_w1x1_last_valid) return 0;
        is_1x1 = g_w1x1_last_is_1x1;
    }

    if (g_orig_w1x1_title) {
        uint64_t args[8] = { 0, c->x[1], c->x[2], 0, 0, 0, 0, 0 };
        uintptr_t orig = (uintptr_t)ld_dart_call_raw(c, g_orig_w1x1_title, args, 0);
        if (orig && (orig & 1) && orig != c->x[22]) {
            g_w1x1_stock_title_comp = (uint32_t)(orig & 0xFFFFFFFFu);
        }
    }

    uintptr_t s = ld_w1x1_make_dart_string(c, is_1x1);
    if (!s) return 0;
    c->x[0] = s;
    return 1;
}
LD_DART_INTERCEPTOR(repl_w1x1_title, ld_w1x1_on_title, g_orig_w1x1_title)

__attribute__((used)) static int ld_w1x1_on_menu_item_build(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_w1x1_stock_title_comp) return 0;
    uintptr_t widget = ld_heap_pointer(c, c->x[1], 0xb);
    if (!widget || widget == c->x[22]) return 0;
    uint32_t title_comp = ld_heap_u32(widget, 0xf);
    if (title_comp != g_w1x1_stock_title_comp) return 0;
    int is_1x1 = 0;
    if (!ld_w1x1_is_toggle_target(c, g_w1x1_last_widget, &is_1x1)) {
        if (!g_w1x1_last_valid) return 0;
        is_1x1 = g_w1x1_last_is_1x1;
    }
    uintptr_t s = ld_w1x1_make_dart_string(c, is_1x1);
    if (s && (s & 1) && !ld_dart_is_ro_addr(widget)) {
        uint32_t s_comp = (uint32_t)(s & 0xFFFFFFFFu);
        memcpy((void *)(widget + 0xf), &s_comp, sizeof s_comp);
    }
    return 0;
}
LD_DART_INTERCEPTOR(repl_w1x1_menu_item_build, ld_w1x1_on_menu_item_build, g_orig_w1x1_menu_item_build)

__attribute__((used)) static int ld_w1x1_on_ws_init(struct ld_dart_context *c)
{
    if (c->x[1] && (c->x[1] & 1) && c->x[1] != c->x[22]) {
        g_w1x1_ws_ctrl = c->x[1];
        g_w1x1_ws_ctrl_cid = ld_dart_cid(c->x[1]);
    }
    return 0;
}
LD_DART_INTERCEPTOR(repl_w1x1_ws_on_init, ld_w1x1_on_ws_init, g_orig_w1x1_ws_on_init)

static void ld_w1x1_execute_toggle(struct ld_dart_context *c, uintptr_t ws_ctrl, uintptr_t widget, int is_1x1);

__attribute__((used)) static int ld_w1x1_on_item_click(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled) return 0;
    uintptr_t item = c->x[3];
    uintptr_t widget = item ? ld_heap_pointer(c, item, g_ld_off.menu_item_widget) : 0;
    int is_1x1 = 0;
    if (!ld_w1x1_resolve_toggle_mode(c, widget, &is_1x1)) return 0;
    uintptr_t ws_ctrl = g_w1x1_ws_ctrl;
    if (!ws_ctrl || !g_w1x1_rt[LD_W1X1_I_ON_ITEM_CLICK] ||
        (g_w1x1_ws_ctrl_cid && ld_dart_cid(ws_ctrl) != g_w1x1_ws_ctrl_cid)) {
        ld_blog("widget 1x1 onItemClick: ws_ctrl=%#lx invalid (cid=%u)",
                (unsigned long)ws_ctrl, (unsigned)g_w1x1_ws_ctrl_cid);
        return 0;
    }

    uint64_t dismiss_args[8] = { 0, c->x[1], c->x[2], c->x[3], 0, 0, 0, 0 };
    (void)ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_I_ON_ITEM_CLICK], dismiss_args, 0);

    ld_w1x1_execute_toggle(c, g_w1x1_ws_ctrl, widget, is_1x1);
    c->x[0] = c->x[22];
    return 1;
}
LD_DART_INTERCEPTOR(repl_w1x1_item_click, ld_w1x1_on_item_click, g_orig_w1x1_item_click)

static uintptr_t ld_w1x1_find_cell_layout(struct ld_dart_context *c, uintptr_t ws_ctrl, uintptr_t widget)
{
    if (!g_w1x1_rt[LD_W1X1_GET_CELL_LAYOUT_BY_ID]) return 0;
    int64_t screen_id = ld_heap_i64(widget, g_ld_off.item_screen);
    uint64_t args[8] = { 0, ws_ctrl, (uint64_t)screen_id, 0, 0, 0, 0, 0 };
    uintptr_t cl = (uintptr_t)ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_GET_CELL_LAYOUT_BY_ID], args, 0);
    if (!cl || !(cl & 1) || cl == c->x[22]) return 0;
    return cl;
}

static int ld_w1x1_list_contains(struct ld_dart_context *c, uintptr_t list, uintptr_t target)
{
    if (!list || !(list & 1) || list == c->x[22]) return 0;
    /* Dart compressed-pointer _GrowableList: +0xb length (Smi), +0xf data (_List).
     * Backing _List: +0xb length/capacity (Smi), +0xf element[0] (4-byte compressed). */
    uint32_t len_smi = ld_heap_u32(list, 0xb);
    if ((len_smi & 1) != 0) return 0;
    uint32_t len = len_smi >> 1;
    if (len == 0 || len > 256) return 0;
    uintptr_t data = ld_heap_pointer(c, list, 0xf);
    if (!data || !(data & 1) || data == c->x[22]) return 0;
    uint32_t cap_smi = ld_heap_u32(data, 0xb);
    if ((cap_smi & 1) != 0 || (cap_smi >> 1) < len) return 0;
    for (uint32_t i = 0; i < len; i++) {
        if (ld_heap_pointer(c, data, 0xf + (size_t)i * 4) == target) return 1;
    }
    return 0;
}

static uintptr_t ld_w1x1_find_cl_items(struct ld_dart_context *c, uintptr_t cl, uintptr_t widget)
{
    for (size_t off = 0x4b; off <= 0x93; off += 4) {
        uintptr_t cand = ld_heap_pointer(c, cl, off);
        if (!cand || !(cand & 1) || cand == c->x[22]) continue;
        if (ld_w1x1_list_contains(c, cand, widget)) return cand;
        /* RxList wraps an inner _GrowableList (at +0xf on 8.01.03.308); return the
         * plain _GrowableList so updateCellOccupiedMarks iterates without GetX proxy. */
        static const size_t rx_offs[3] = { 0xb, 0xf, 0x13 };
        for (size_t j = 0; j < 3; j++) {
            uintptr_t inner = ld_heap_pointer(c, cand, rx_offs[j]);
            if (ld_w1x1_list_contains(c, inner, widget)) return inner;
        }
    }
    return 0;
}

static const uint8_t ld_w1x1_empty_args_desc[64] __attribute__((aligned(16))) = { 0 };

static void ld_w1x1_execute_toggle(struct ld_dart_context *c, uintptr_t ws_ctrl, uintptr_t widget, int mode)
{
    int64_t screen_id = ld_heap_i64(widget, g_ld_off.item_screen);
    int64_t cx = ld_heap_i64(widget, g_ld_off.item_cell_x);
    int64_t cy = ld_heap_i64(widget, g_ld_off.item_cell_y);

    int is_expand = (mode == LD_WRESIZE_1X1_TO_2X2 || mode == LD_WRESIZE_2X1_TO_4X2 || mode == LD_WRESIZE_2X2_TO_4X4);
    int is_4x2_pair = (mode == LD_WRESIZE_2X1_TO_4X2 || mode == LD_WRESIZE_4X2_TO_2X1);
    int is_4x4_pair = (mode == LD_WRESIZE_2X2_TO_4X4 || mode == LD_WRESIZE_4X4_TO_2X2);
    int64_t target_sx = is_expand ? ((is_4x2_pair || is_4x4_pair) ? 4 : 2) : ((is_4x2_pair || is_4x4_pair) ? 2 : 1);
    int64_t target_sy = is_expand ? (is_4x4_pair ? 4 : 2) : (is_4x4_pair ? 2 : 1);
    int64_t target_x = cx, target_y = cy;

    uintptr_t cl = ld_w1x1_find_cell_layout(c, ws_ctrl, widget);

    if (is_expand) {
        if (!cl || !g_w1x1_rt[LD_W1X1_IS_LEGAL_XY] || !g_w1x1_rt[LD_W1X1_IS_CELL_OCCUPIED_EXCEPT]) {
            ld_blog("widget resize: cellLayout not found");
            return;
        }
        static const int dx_2x2[4] = { 0, -1, 0, -1 };
        static const int dy_2x2[4] = { 0, 0, -1, -1 };
        static const int dx_4x2[6] = { 0, -1, -2, 0, -1, -2 };
        static const int dy_4x2[6] = { 0, 0, 0, -1, -1, -1 };
        static const int dx_4x4[9] = { 0, -1, 0, -1, -2, 0, -2, -1, -2 };
        static const int dy_4x4[9] = { 0, 0, -1, -1, 0, -2, -1, -2, -2 };
        const int *dx = is_4x4_pair ? dx_4x4 : (is_4x2_pair ? dx_4x2 : dx_2x2);
        const int *dy = is_4x4_pair ? dy_4x4 : (is_4x2_pair ? dy_4x2 : dy_2x2);
        int n_cand = is_4x4_pair ? 9 : (is_4x2_pair ? 6 : 4);
        int found = 0;
        for (int i = 0; i < n_cand; i++) {
            int64_t nx = cx + dx[i];
            int64_t ny = cy + dy[i];
            if (nx < 0 || ny < 0) continue;
            uint64_t a_legal[8] = { 0, cl, (uint64_t)nx, (uint64_t)ny, 0, (uint64_t)(target_sx << 1), (uint64_t)(target_sy << 1), 0 };
            uint64_t legal = ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_IS_LEGAL_XY], a_legal, 0);
            if (legal & 0x10u) continue; /* FALSE */
            uint64_t a_occ[8] = { 0, cl, (uint64_t)nx, (uint64_t)ny, 0, (uint64_t)(target_sx << 1), (uint64_t)(target_sy << 1), widget };
            uint64_t occ = ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_IS_CELL_OCCUPIED_EXCEPT], a_occ, 0);
            if (!(occ & 0x10u)) continue; /* TRUE = occupied */
            target_x = nx;
            target_y = ny;
            found = 1;
            break;
        }
        if (!found) {
            ld_blog("widget resize: no %lldx%lld space around (%lld,%lld)",
                    (long long)target_sx, (long long)target_sy, (long long)cx, (long long)cy);
            return;
        }
        int64_t item_id = ld_heap_i64(widget, g_ld_off.item_id);
        ld_w1x1_add_enlarged(ld_w1x1_pos_key(screen_id, target_x, target_y),
                             (int32_t)cx, (int32_t)cy, item_id);
    } else {
        uint64_t cur_key = ld_w1x1_pos_key(screen_id, cx, cy);
        int64_t item_id = ld_heap_i64(widget, g_ld_off.item_id);
        int32_t ox = (int32_t)cx, oy = (int32_t)cy;
        int has_saved = ld_w1x1_find_enlarged(cur_key, item_id, &ox, &oy);
        const int64_t restore_cand[10][2] = {
            { has_saved ? (int64_t)ox : cx, has_saved ? (int64_t)oy : cy },
            { cx, cy },
            { cx + 1, cy },
            { cx + 2, cy },
            { cx, cy + 1 },
            { cx + 1, cy + 1 },
            { cx + 2, cy + 1 },
            { cx, cy + 2 },
            { cx + 1, cy + 2 },
            { cx + 2, cy + 2 }
        };
        int n_restore = is_4x4_pair ? 10 : (is_4x2_pair ? 6 : 5);
        if (cl && g_w1x1_rt[LD_W1X1_IS_LEGAL_XY] && g_w1x1_rt[LD_W1X1_IS_CELL_OCCUPIED_EXCEPT]) {
            for (int i = 0; i < n_restore; i++) {
                int64_t rx = restore_cand[i][0], ry = restore_cand[i][1];
                if (rx < 0 || ry < 0) continue;
                uint64_t a_legal[8] = { 0, cl, (uint64_t)rx, (uint64_t)ry, 0, (uint64_t)(target_sx << 1), (uint64_t)(target_sy << 1), 0 };
                uint64_t legal = ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_IS_LEGAL_XY], a_legal, 0);
                if (legal & 0x10u) continue; /* FALSE */
                uint64_t a_occ[8] = { 0, cl, (uint64_t)rx, (uint64_t)ry, 0, (uint64_t)(target_sx << 1), (uint64_t)(target_sy << 1), widget };
                uint64_t occ = ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_IS_CELL_OCCUPIED_EXCEPT], a_occ, 0);
                if (!(occ & 0x10u)) continue; /* TRUE = occupied */
                target_x = rx;
                target_y = ry;
                break;
            }
        }
        if (has_saved) ld_w1x1_remove_enlarged(cur_key, item_id);
    }

    uint32_t cid = ld_dart_cid(widget);
    int64_t type_id = ld_heap_i64(widget, g_ld_off.item_type_id);
    uint32_t maml_cid = __atomic_load_n(&g_w1x1_maml_cid, __ATOMIC_RELAXED);
    int is_maml = (maml_cid != 0 && cid == maml_cid) || (cid != g_w1x1_app_widget_cid && type_id == 19);
    if (cid == g_w1x1_app_widget_cid) {
        uintptr_t mgr = ld_heap_pointer(c, ws_ctrl, g_ld_off.ws_ctrl_resize_mgr);
        if (!mgr || !g_w1x1_rt[LD_W1X1_ADD_RESIZE_FRAME] || !g_w1x1_rt[LD_W1X1_COMMIT_WIDGET_RESIZE]) {
            ld_blog("widget 1x1->2x2: resize manager unavailable");
            return;
        }

        g_w1x1_pending.active = 1;
        g_w1x1_pending.widget = widget;
        g_w1x1_pending.cell_x = target_x;
        g_w1x1_pending.cell_y = target_y;
        g_w1x1_pending.span_x = target_sx;
        g_w1x1_pending.span_y = target_sy;

        uint64_t a_add[8] = { 0, mgr, widget, c->x[22] + 0x20, 0, 0, 0, 0 };
        (void)ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_ADD_RESIZE_FRAME], a_add, 0);

        uint64_t a_commit[8] = { 0, mgr, 0, 0, 0, 0, 0, 0 };
        (void)ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_COMMIT_WIDGET_RESIZE], a_commit, 0);

        g_w1x1_pending.active = 0;
    } else if (!ld_dart_is_ro_addr(widget)) {
        memcpy((void *)(widget + g_ld_off.item_cell_x), &target_x, sizeof target_x);
        memcpy((void *)(widget + g_ld_off.item_cell_y), &target_y, sizeof target_y);
        memcpy((void *)(widget + g_ld_off.item_span_x), &target_sx, sizeof target_sx);
        memcpy((void *)(widget + g_ld_off.item_span_y), &target_sy, sizeof target_sy);

        if (cl && g_w1x1_rt[LD_W1X1_UPDATE_OCCUPIED_MARKS]) {
            uintptr_t items = ld_w1x1_find_cl_items(c, cl, widget);
            if (items) {
                uint64_t a_occ[8] = {
                    0, cl, items, 0,
                    (uint64_t)(uintptr_t)(ld_w1x1_empty_args_desc + 1),
                    0, 0, 0
                };
                (void)ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_UPDATE_OCCUPIED_MARKS], a_occ, 0);
            }
        }
        if (cl && g_w1x1_rt[LD_W1X1_REQUEST_UPDATE_GRID_CELLS]) {
            uint64_t a_req[8] = { 0, cl, 0, 0, 0, 0, 0, 0 };
            (void)ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_REQUEST_UPDATE_GRID_CELLS], a_req, 0);
        }
        void *copy_fn = is_maml ? g_w1x1_rt[LD_W1X1_MAML_WIDGET_COPY] : g_w1x1_rt[LD_W1X1_APP_WIDGET_COPY];
        if (copy_fn && g_w1x1_rt[LD_W1X1_UPDATE_ITEM_DATABASE]) {
            uint64_t a_copy[8] = { 0, widget, 0, 0, 0, 0, 0, 0 };
            uint64_t bundle = ld_dart_call_raw(c, copy_fn, a_copy, 0);
            if (bundle && (bundle & 1) && bundle != c->x[22]) {
                uint64_t a_db[8] = { 0, widget, bundle, 0, 0, 0, 0, 0 };
                (void)ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_UPDATE_ITEM_DATABASE], a_db, 0);
            }
        }
    }

    ld_blog("widget 1x1<->2x2 toggled (%lld,%lld) -> (%lld,%lld) span %lldx%lld cid=0x%x type=%lld maml=%d",
            (long long)cx, (long long)cy, (long long)target_x, (long long)target_y,
            (long long)target_sx, (long long)target_sy, (unsigned)cid, (long long)type_id, is_maml);
}

__attribute__((used)) static int ld_w1x1_on_drop(struct ld_dart_context *c)
{
    uintptr_t ws_ctrl = c->x[1];
    if (ws_ctrl && (ws_ctrl & 1) && ws_ctrl != c->x[22]) {
        uint32_t cid = ld_dart_cid(ws_ctrl);
        if (cid && (!g_w1x1_ws_ctrl_cid || cid == g_w1x1_ws_ctrl_cid)) {
            g_w1x1_ws_ctrl = ws_ctrl;
            g_w1x1_ws_ctrl_cid = cid;
        }
    }
    if (!g_home_options.widget_1x1_to_2x2_enabled) return 0;
    /* Only intercept when invoked from popup menu (fromMenu == TRUE: !(x3 & 0x10)) */
    if (c->x[3] & 0x10u) return 0;

    uintptr_t widget = c->x[2];
    int is_1x1 = 0;
    if (!ld_w1x1_resolve_toggle_mode(c, widget, &is_1x1)) return 0;

    ld_w1x1_execute_toggle(c, ws_ctrl, widget, is_1x1);
    c->x[0] = c->x[22];
    return 1;
}
LD_DART_INTERCEPTOR(repl_w1x1_drop, ld_w1x1_on_drop, g_orig_w1x1_drop)

__attribute__((used)) static int ld_w1x1_on_resize_needed(struct ld_dart_context *c)
{
    if (!g_w1x1_pending.active) return 0;
    uintptr_t ctrl = c->x[1];
    uintptr_t rx = ld_heap_pointer(c, ctrl, g_ld_off.rfc_widget_rx);
    uintptr_t widget = rx ? ld_heap_pointer(c, rx, 0x7) : 0;
    if (!widget || widget != g_w1x1_pending.widget) return 0;

    int64_t cx = g_w1x1_pending.cell_x;
    int64_t cy = g_w1x1_pending.cell_y;
    int64_t sx = g_w1x1_pending.span_x;
    int64_t sy = g_w1x1_pending.span_y;
    g_w1x1_pending.active = 0;

    if (!ld_dart_is_ro_addr(widget)) {
        memcpy((void *)(widget + g_ld_off.item_cell_x), &cx, sizeof cx);
        memcpy((void *)(widget + g_ld_off.item_cell_y), &cy, sizeof cy);
        memcpy((void *)(widget + g_ld_off.item_span_x), &sx, sizeof sx);
        memcpy((void *)(widget + g_ld_off.item_span_y), &sy, sizeof sy);
    }

    uint32_t smi_cx = (uint32_t)(cx << 1);
    uint32_t smi_cy = (uint32_t)(cy << 1);
    uint32_t smi_sx = (uint32_t)(sx << 1);
    uint32_t smi_sy = (uint32_t)(sy << 1);
    if (!ld_dart_is_ro_addr(ctrl)) {
        memcpy((void *)(ctrl + g_ld_off.rfc_cell_x), &smi_cx, sizeof smi_cx);
        memcpy((void *)(ctrl + g_ld_off.rfc_cell_y), &smi_cy, sizeof smi_cy);
        memcpy((void *)(ctrl + g_ld_off.rfc_span_x), &smi_sx, sizeof smi_sx);
        memcpy((void *)(ctrl + g_ld_off.rfc_span_y), &smi_sy, sizeof smi_sy);
    }

    c->x[0] = c->x[22];
    return 1;
}
LD_DART_INTERCEPTOR(repl_w1x1_resize_needed, ld_w1x1_on_resize_needed, g_orig_w1x1_resize_needed)

static inline uint64_t ld_w1x1_decode_bl_target(uint32_t insn, uintptr_t pc)
{
    if ((insn & 0xfc000000u) != 0x94000000u) return 0;
    int32_t imm26 = (int32_t)(insn & 0x03ffffffu);
    if (imm26 & (1 << 25)) imm26 |= ~0x03ffffff;
    return (uint64_t)((int64_t)pc + ((int64_t)imm26 << 2));
}

static inline int ld_w1x1_decode_ldur_w(uint32_t insn, uint32_t *rt, uint32_t *rn, size_t *off)
{
    if ((insn & 0xffe00c00u) != 0xb8400000u) return 0;
    int32_t imm9 = (int32_t)((insn >> 12) & 0x1ffu);
    if (imm9 & 0x100) return 0; /* expecting positive object field offset */
    if (rt) *rt = insn & 31u;
    if (rn) *rn = (insn >> 5) & 31u;
    if (off) *off = (size_t)imm9;
    return 1;
}

static inline int ld_w1x1_decode_stur_w(uint32_t insn, uint32_t *rt, uint32_t *rn, size_t *off)
{
    if ((insn & 0xffe00c00u) != 0xb8000000u) return 0;
    int32_t imm9 = (int32_t)((insn >> 12) & 0x1ffu);
    if (imm9 & 0x100) return 0;
    if (rt) *rt = insn & 31u;
    if (rn) *rn = (insn >> 5) & 31u;
    if (off) *off = (size_t)imm9;
    return 1;
}

static inline int ld_w1x1_decode_pp_load(const uint32_t *ws, size_t n, size_t i,
                                         uint32_t *reg_out, uintptr_t *pp_off_out, size_t *adv_out)
{
    uint32_t w0 = ws[i];
    if ((w0 & 0xffc003e0u) == 0xf9400360u) {
        *reg_out = w0 & 31u;
        *pp_off_out = (uintptr_t)(((w0 >> 10) & 0xfffu) * 8u);
        *adv_out = 1;
        return 1;
    }
    if (i + 1 < n && (w0 & 0xffc003e0u) == 0x91400360u) {
        uint32_t rd = w0 & 31u;
        uintptr_t hi = (uintptr_t)(((w0 >> 10) & 0xfffu) << 12);
        uint32_t w1 = ws[i + 1];
        if ((w1 & 0xffc003e0u) == (0xf9400000u | (rd << 5))) {
            uintptr_t lo = (uintptr_t)(((w1 >> 10) & 0xfffu) * 8u);
            *reg_out = w1 & 31u;
            *pp_off_out = hi + lo;
            *adv_out = 2;
            return 1;
        }
    }
    return 0;
}

static uintptr_t ld_w1x1_find_obx_closure(uintptr_t fn_rt, size_t fn_size)
{
    if (!fn_rt) return 0;
    size_t scan_bytes = fn_size + 0x80u;
    if (scan_bytes > 0x300u) scan_bytes = 0x300u;
    if (!executable_range(fn_rt, scan_bytes)) return 0;
    const uint32_t *ws = (const uint32_t *)fn_rt;
    size_t n = scan_bytes / 4u;
    for (size_t i = 0x40u / 4u; i < n; i++) {
        if (ws[i] == 0xa9bf79fdu) { /* stp x29, x30, [x15, #-0x10]! */
            uintptr_t c = fn_rt + i * 4u;
            return executable_range(c, 16u) ? c : 0;
        }
    }
    return 0;
}

static void ld_w1x1_decode_scale_helpers(void)
{
    memset(&g_w1x1_scale, 0, sizeof g_w1x1_scale);
    g_w1x1_scale.tlab_top_off = 0x60u;
    g_w1x1_scale.off_wc_item = 0x0bu;
    g_w1x1_scale.off_obx_wc = 0x0fu;
    g_w1x1_scale.off_maml_ctrl_item = g_ld_off.maml_ctrl_item;
    /* Dynamically refine off_wc_item from WidgetContainerWidget.widgetContainerWidth prologue. */
    uintptr_t wc_w_rt = (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_CONTAINER_WIDTH];
    if (wc_w_rt && executable_range(wc_w_rt, 0x48u)) {
        const uint32_t *wcw = (const uint32_t *)wc_w_rt;
        for (size_t i = 0; i < 16u; i++) {
            uint32_t rt = 0, rn = 0;
            size_t imm = 0;
            if (ld_dfo_decode_ldur_w(wcw[i], &rt, &rn, &imm) &&
                rn == 1u && imm >= 0x07u && imm <= 0x3fu) {
                g_w1x1_scale.off_wc_item = imm;
                break;
            }
        }
    }

    uintptr_t pad_wrap_rt = (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_PAD_WRAP];
    size_t pad_wrap_sz = (size_t)g_home_options.widget_scale_size[LD_WSCALE_PAD_WRAP];
    if (!pad_wrap_rt || pad_wrap_sz < 0x100u || !executable_range(pad_wrap_rt, pad_wrap_sz)) return;

    const uint32_t *ws = (const uint32_t *)pad_wrap_rt;
    size_t n = pad_wrap_sz / 4u;

    /* 1. TLAB top offset & alloc_double_slow stub */
    for (size_t i = 0; i < n; i++) {
        if ((ws[i] & 0xffc003e0u) == 0xa9400340u) {
            size_t tlab_off = (size_t)(((ws[i] >> 15) & 0x7fu) * 8u);
            for (size_t k = i + 1; k < n && k < i + 5; k++) {
                if ((ws[k] & 0xff00001fu) == 0x54000009u) { /* b.ls */
                    int32_t imm19 = (int32_t)((ws[k] >> 5) & 0x7ffffu);
                    if (imm19 & (1 << 18)) imm19 |= ~0x7ffff;
                    uintptr_t slow_pc = pad_wrap_rt + k * 4u + (uintptr_t)((int64_t)imm19 << 2);
                    if (executable_range(slow_pc, 24u)) {
                        for (size_t j = 0; j < 6; j++) {
                            uintptr_t blt = ld_w1x1_decode_bl_target(*(const uint32_t *)(slow_pc + j * 4u),
                                                                     slow_pc + j * 4u);
                            if (blt && executable_range(blt, 16u)) {
                                g_w1x1_scale.tlab_top_off = tlab_off;
                                g_w1x1_scale.alloc_double_slow = (void *)blt;
                                break;
                            }
                        }
                    }
                    break;
                }
            }
            if (g_w1x1_scale.alloc_double_slow) break;
        }
    }

    /* 2. WidgetContainerWidget.item field offset (wc+off_wc_item -> reads item+span_x) */
    for (size_t i = 0; i + 2 < n; i++) {
        uint32_t rd = 0, rn = 0;
        size_t off = 0;
        if (ld_w1x1_decode_ldur_w(ws[i], &rd, &rn, &off) && off > 0 && off < 0x40u &&
            ws[i + 1] == (0x8b1c8000u | (rd << 5) | rd)) {
            uint32_t want_ldur = 0xf8400000u | ((uint32_t)(g_ld_off.item_span_x & 0x1ffu) << 12) | (rd << 5);
            for (size_t j = i + 2; j < n && j < i + 40; j++) {
                if ((ws[j] & 0xffe00fe0u) == want_ldur) {
                    g_w1x1_scale.off_wc_item = off;
                    break;
                }
            }
            if (g_w1x1_scale.off_wc_item == off) break;
        }
    }

    /* 3. SizedBox + FittedBox alloc stubs, PP enum offsets, and field offsets */
    for (size_t i = 0; i < n; i++) {
        uintptr_t pc = pad_wrap_rt + i * 4u;
        uintptr_t fb_bl = ld_w1x1_decode_bl_target(ws[i], pc);
        if (!fb_bl) continue;

        uintptr_t pp_offs[3] = { 0, 0, 0 };
        size_t fb_offs[4] = { 0, 0, 0, 0 };
        int pp_cnt = 0;
        size_t k = i + 1;
        while (k < n && k < i + 16 && pp_cnt < 3) {
            uint32_t reg = 0;
            uintptr_t ppoff = 0;
            size_t adv = 0;
            if (!ld_w1x1_decode_pp_load(ws, n, k, &reg, &ppoff, &adv) || k + adv >= n) break;
            uint32_t srt = 0, srn = 0;
            size_t soff = 0;
            if (!ld_w1x1_decode_stur_w(ws[k + adv], &srt, &srn, &soff) || srn != 0 || srt != reg) break;
            pp_offs[pp_cnt] = ppoff;
            fb_offs[pp_cnt] = soff;
            pp_cnt++;
            k += adv + 1;
        }
        if (pp_cnt != 3) continue;

        size_t child_off = 0;
        for (; k < n && k < i + 20; k++) {
            uint32_t srt = 0, srn = 0;
            size_t soff = 0;
            if (ld_w1x1_decode_stur_w(ws[k], &srt, &srn, &soff) && srn == 0) {
                child_off = soff;
                break;
            }
        }
        if (!child_off) continue;

        /* Decode SizedBox alloc stub & field offsets (from _wrapPadHostViewWithFullSizeScale) */
        uintptr_t sb_bl = 0;
        size_t sb_idx = 0;
        for (size_t j = i; j > 0 && j + 25 > i; j--) {
            uintptr_t b = ld_w1x1_decode_bl_target(ws[j - 1], pad_wrap_rt + (j - 1) * 4u);
            if (b) {
                sb_bl = b;
                sb_idx = j - 1;
                break;
            }
        }
        if (!sb_bl) continue;

        size_t sb_offs[3] = { 0, 0, 0 };
        int sb_cnt = 0;
        for (size_t m = sb_idx + 1; m < i && sb_cnt < 3; m++) {
            uint32_t srt = 0, srn = 0;
            size_t soff = 0;
            if (ld_w1x1_decode_stur_w(ws[m], &srt, &srn, &soff) && soff >= 0x0bu && soff <= 0x1bu) {
                sb_offs[sb_cnt++] = soff;
            }
        }
        if (sb_cnt != 3) continue;

        if (executable_range(sb_bl, 16u)) {
            g_w1x1_scale.alloc_sized_box = (void *)sb_bl;
            g_w1x1_scale.off_sb_w = sb_offs[0];
            g_w1x1_scale.off_sb_h = sb_offs[1];
            g_w1x1_scale.off_sb_child = sb_offs[2];
            break;
        }
    }

    /* 3b. Decode Transform.scale + OverflowBox from WidgetContainerWidget.padSplitScaleContainer */
    uintptr_t pss_rt = (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_PAD_SPLIT_SCALE];
    size_t pss_sz = (size_t)g_home_options.widget_scale_size[LD_WSCALE_PAD_SPLIT_SCALE];
    if (pss_rt && pss_sz >= 0x100u && executable_range(pss_rt, pss_sz)) {
        const uint32_t *pws = (const uint32_t *)pss_rt;
        size_t pn = pss_sz / 4u;
        size_t bl_idx[32];
        uintptr_t bl_tgt[32];
        size_t nb = 0;
        for (size_t i = 0; i < pn && nb < 32u; i++) {
            uintptr_t t = ld_w1x1_decode_bl_target(pws[i], pss_rt + i * 4u);
            if (t) {
                bl_idx[nb] = i;
                bl_tgt[nb] = t;
                nb++;
            }
        }
        for (size_t k = 2; k + 1 < nb; k++) {
            size_t i0 = bl_idx[k - 2], i1 = bl_idx[k - 1], i2 = bl_idx[k], i3 = bl_idx[k + 1];
            if (i2 != i1 + 1 || i1 <= i0 + 1 || (i1 - i0) > 10u) continue;
            if (!executable_range(bl_tgt[k - 2], 16u) ||
                !executable_range(bl_tgt[k - 1], 16u) ||
                !executable_range(bl_tgt[k], 16u)) {
                continue;
            }
            uintptr_t ts_args_pp = 0;
            int ts_boxed_stack = 0;
            for (size_t m = i0 + 1u; m < i1; m++) {
                uint32_t reg = 0;
                uintptr_t ppoff = 0;
                size_t adv = 0;
                if (ld_w1x1_decode_pp_load(pws, pn, m, &reg, &ppoff, &adv) && reg == 4u) {
                    ts_args_pp = ppoff;
                }
                /* [LEGACY-COMPAT] 检测旧版桌面（如 9261）对 [x15] 压入装箱 scale 参数的指令。 */
                if ((pws[m] & 0xffc003e0u) == 0xf90001e0u) {
                    ts_boxed_stack = 1;
                }
            }
            uintptr_t pp_offs[2] = { 0, 0 };
            size_t st_offs[5] = { 0, 0, 0, 0, 0 };
            int st_cnt = 0;
            int pp_cnt = 0;
            for (size_t m = i2 + 1; m < i3; ) {
                uint32_t reg = 0;
                uintptr_t ppoff = 0;
                size_t adv = 0;
                if (pp_cnt < 2 && ld_w1x1_decode_pp_load(pws, pn, m, &reg, &ppoff, &adv)) {
                    pp_offs[pp_cnt++] = ppoff;
                    m += adv;
                    continue;
                }
                uint32_t srt = 0, srn = 0;
                size_t soff = 0;
                if (st_cnt < 5 && ld_w1x1_decode_stur_w(pws[m], &srt, &srn, &soff)) {
                    st_offs[st_cnt++] = soff;
                }
                m++;
            }
            if (ts_args_pp && pp_cnt == 2 && st_cnt == 5) {
                g_w1x1_scale.alloc_transform = (void *)bl_tgt[k - 2];
                g_w1x1_scale.ctor_transform_scale = (void *)bl_tgt[k - 1];
                g_w1x1_scale.alloc_overflow_box = (void *)bl_tgt[k];
                g_w1x1_scale.ts_args_pp_off = ts_args_pp;
                g_w1x1_scale.ts_scale_boxed_stack = ts_boxed_stack;
                g_w1x1_scale.ob_align_pp_off = pp_offs[0];
                g_w1x1_scale.ob_fit_pp_off = pp_offs[1];
                g_w1x1_scale.off_ob_align = st_offs[0];
                g_w1x1_scale.off_ob_maxw = st_offs[1];
                g_w1x1_scale.off_ob_maxh = st_offs[2];
                g_w1x1_scale.off_ob_fit = st_offs[3];
                g_w1x1_scale.off_ob_child = st_offs[4];
                break;
            }
        }
        /* [LEGACY-COMPAT] 旧版桌面（如 8.01.02.8604）：OverflowBox 在 Transform.scale 之前构造，
         * BL 序列为 (alloc_overflow_box, alloc_transform, ctor_transform_scale, alloc_sized_box)。 */
        if (!g_w1x1_scale.alloc_overflow_box) {
            for (size_t k = 2; k + 1 < nb; k++) {
                size_t i0 = bl_idx[k - 2], i1 = bl_idx[k - 1], i2 = bl_idx[k], i3 = bl_idx[k + 1];
                if (i3 != i2 + 1 || i2 <= i1 + 1 || (i2 - i1) > 12u || i1 <= i0 + 5 || (i1 - i0) > 24u) continue;
                if (!executable_range(bl_tgt[k - 2], 16u) ||
                    !executable_range(bl_tgt[k - 1], 16u) ||
                    !executable_range(bl_tgt[k], 16u)) {
                    continue;
                }
                uintptr_t pp_offs[2] = { 0, 0 };
                size_t st_offs[5] = { 0, 0, 0, 0, 0 };
                int st_cnt = 0;
                int pp_cnt = 0;
                for (size_t m = i0 + 1u; m < i1; ) {
                    uint32_t reg = 0;
                    uintptr_t ppoff = 0;
                    size_t adv = 0;
                    if (pp_cnt < 2 && ld_w1x1_decode_pp_load(pws, pn, m, &reg, &ppoff, &adv)) {
                        pp_offs[pp_cnt++] = ppoff;
                        m += adv;
                        continue;
                    }
                    uint32_t srt = 0, srn = 0;
                    size_t soff = 0;
                    if (st_cnt < 5 && ld_w1x1_decode_stur_w(pws[m], &srt, &srn, &soff)) {
                        st_offs[st_cnt++] = soff;
                    }
                    m++;
                }
                uintptr_t ts_args_pp = 0;
                int ts_boxed_stack = 0;
                for (size_t m = i1 + 1u; m < i2; m++) {
                    uint32_t reg = 0;
                    uintptr_t ppoff = 0;
                    size_t adv = 0;
                    if (ld_w1x1_decode_pp_load(pws, pn, m, &reg, &ppoff, &adv) && reg == 4u) {
                        ts_args_pp = ppoff;
                    }
                    if ((pws[m] & 0xffc003e0u) == 0xf90001e0u) {
                        ts_boxed_stack = 1;
                    }
                }
                if (ts_args_pp && pp_cnt == 2 && st_cnt == 5) {
                    g_w1x1_scale.alloc_overflow_box = (void *)bl_tgt[k - 2];
                    g_w1x1_scale.alloc_transform = (void *)bl_tgt[k - 1];
                    g_w1x1_scale.ctor_transform_scale = (void *)bl_tgt[k];
                    g_w1x1_scale.ts_args_pp_off = ts_args_pp;
                    g_w1x1_scale.ts_scale_boxed_stack = ts_boxed_stack;
                    g_w1x1_scale.ob_align_pp_off = pp_offs[0];
                    g_w1x1_scale.ob_fit_pp_off = pp_offs[1];
                    g_w1x1_scale.off_ob_align = st_offs[0];
                    g_w1x1_scale.off_ob_maxw = st_offs[1];
                    g_w1x1_scale.off_ob_maxh = st_offs[2];
                    g_w1x1_scale.off_ob_fit = st_offs[3];
                    g_w1x1_scale.off_ob_child = st_offs[4];
                    break;
                }
            }
        }
    }

    /* 4. Obx closure prologues for Phone/Pad AppWidget and MAML Widget */
    g_w1x1_scale.pad_obx_rt = ld_w1x1_find_obx_closure(
        (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_PAD_BUILD],
        (size_t)g_home_options.widget_scale_size[LD_WSCALE_PAD_BUILD]);
    g_w1x1_scale.phone_obx_rt = ld_w1x1_find_obx_closure(
        (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_PHONE_BUILD],
        (size_t)g_home_options.widget_scale_size[LD_WSCALE_PHONE_BUILD]);
    g_w1x1_scale.maml_obx_rt = ld_w1x1_find_obx_closure(
        (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_MAML_BUILD],
        (size_t)g_home_options.widget_scale_size[LD_WSCALE_MAML_BUILD]);

    /* 5. Decode MamlWidgetGetxController.mamlWidget field offset in pushUpdateScale */
    uintptr_t push_rt = (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_MAML_PUSH_UPDATE_SCALE];
    size_t push_sz = (size_t)g_home_options.widget_scale_size[LD_WSCALE_MAML_PUSH_UPDATE_SCALE];
    if (push_rt && push_sz >= 0x40u && executable_range(push_rt, push_sz)) {
        const uint32_t *pws = (const uint32_t *)push_rt;
        size_t pn = push_sz / 4u;
        for (size_t i = 0; i + 1 < pn && i < 32u; i++) {
            uint32_t rd = 0, rn = 0;
            size_t off = 0;
            if (ld_w1x1_decode_ldur_w(pws[i], &rd, &rn, &off) && rn == 1u && off > 0x20u &&
                pws[i + 1] == (0x8b1c8000u | (rd << 5) | rd)) {
                g_w1x1_scale.off_maml_ctrl_item = off;
                break;
            }
        }
        for (size_t i = 3; i + 4 < pn; i++) {
            uintptr_t blt = ld_ft_decode_bl(push_rt + i * 4u, pws[i]);
            if (blt &&
                (pws[i - 3] & 0xffe00fffu) == 0xfc4003a0u &&
                (pws[i - 2] & 0xffe00fffu) == 0xfc4003a1u &&
                (pws[i - 1] & 0xffe00fffu) == 0xfc4003a2u &&
                pws[i + 1] == 0xaa1603e0u &&
                pws[i + 2] == 0xaa1d03efu &&
                pws[i + 3] == 0xa8c179fdu &&
                pws[i + 4] == 0xd65f03c0u &&
                executable_range(blt, 16) && *(const uint32_t *)blt == 0xa9bf79fdu) {
                g_w1x1_scale.maml_update_scale_rt = blt;
                break;
            }
        }
    }

    g_w1x1_scale.ready = (g_w1x1_scale.alloc_double_slow != NULL &&
                          g_w1x1_scale.alloc_sized_box != NULL &&
                          g_w1x1_scale.alloc_transform != NULL &&
                          g_w1x1_scale.ctor_transform_scale != NULL &&
                          g_w1x1_scale.alloc_overflow_box != NULL &&
                          g_w1x1_scale.pad_obx_rt != 0 &&
                          g_w1x1_scale.phone_obx_rt != 0 &&
                          g_w1x1_scale.maml_obx_rt != 0);

    ld_blog("OS4 widget scale decode ready=%d sb=%p(%zu,%zu,%zu) ts=%p/%p(boxed=%d) ob=%p(%zu,%zu,%zu,%zu,%zu) obx=%p/%p/%p maml_off=0x%zx",
            g_w1x1_scale.ready,
            g_w1x1_scale.alloc_sized_box, g_w1x1_scale.off_sb_w, g_w1x1_scale.off_sb_h, g_w1x1_scale.off_sb_child,
            g_w1x1_scale.alloc_transform, g_w1x1_scale.ctor_transform_scale, g_w1x1_scale.ts_scale_boxed_stack,
            g_w1x1_scale.alloc_overflow_box, g_w1x1_scale.off_ob_align, g_w1x1_scale.off_ob_maxw,
            g_w1x1_scale.off_ob_maxh, g_w1x1_scale.off_ob_fit, g_w1x1_scale.off_ob_child,
            (void *)g_w1x1_scale.pad_obx_rt, (void *)g_w1x1_scale.phone_obx_rt, (void *)g_w1x1_scale.maml_obx_rt,
            g_w1x1_scale.off_maml_ctrl_item);
}

static inline size_t ld_w1x1_tlab_avail(const struct ld_dart_context *c)
{
    if (!c || !c->x[26]) return 0;
    uintptr_t top = *(const uintptr_t *)(c->x[26] + g_w1x1_scale.tlab_top_off);
    uintptr_t end = *(const uintptr_t *)(c->x[26] + g_w1x1_scale.tlab_top_off + sizeof(uintptr_t));
    return end > top ? (size_t)(end - top) : 0;
}

static inline void ld_w1x1_prewarm_tlab(struct ld_dart_context *c, size_t min_bytes)
{
    if (!g_w1x1_scale.ready || !g_w1x1_scale.alloc_double_slow) return;
    size_t target = min_bytes < 4096u ? min_bytes : 4096u;
    if (ld_w1x1_tlab_avail(c) >= target) return;
    uint64_t dummy_args[8] = { 0 };
    for (int i = 0; i < 64 && ld_w1x1_tlab_avail(c) < target; i++) {
        (void)ld_dart_call_raw(c, g_w1x1_scale.alloc_double_slow, dummy_args, 0);
    }
}

static inline uintptr_t ld_w1x1_make_sized_box(struct ld_dart_context *c, uintptr_t child, uintptr_t dw, uintptr_t dh)
{
    uint64_t empty[8] = { 0 };
    uintptr_t sb = (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale.alloc_sized_box, empty, 0);
    if (!(sb & 1) || sb == c->x[22]) return 0;
    uint32_t dw32 = (uint32_t)dw, dh32 = (uint32_t)dh, ch32 = (uint32_t)child;
    memcpy((void *)(sb + g_w1x1_scale.off_sb_w), &dw32, sizeof dw32);
    memcpy((void *)(sb + g_w1x1_scale.off_sb_h), &dh32, sizeof dh32);
    memcpy((void *)(sb + g_w1x1_scale.off_sb_child), &ch32, sizeof ch32);
    return sb;
}

static uintptr_t ld_w1x1_wrap_scale_2x(struct ld_dart_context *c, uintptr_t child, double target_w, double target_h)
{
    if (!g_w1x1_scale.ready || !child || !(child & 1) || child == c->x[22]) return 0;
    if (!isfinite(target_w) || !isfinite(target_h) || target_w <= 0.0 || target_h <= 0.0) return 0;
    if (ld_w1x1_tlab_avail(c) < 640u) {
        ld_blog("OS4 widget scale skipped: low TLAB=%zu", ld_w1x1_tlab_avail(c));
        return 0;
    }

    double hw = target_w * 0.5;
    double hh = target_h * 0.5;
    uint64_t args[8] = { 0 };
    uintptr_t dw_in = (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale.alloc_double_slow, args, 0);
    uintptr_t dh_in = (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale.alloc_double_slow, args, 0);
    uintptr_t dw_out = (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale.alloc_double_slow, args, 0);
    uintptr_t dh_out = (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale.alloc_double_slow, args, 0);
    if (!(dw_in & 1) || !(dh_in & 1) || !(dw_out & 1) || !(dh_out & 1) ||
        dw_in == c->x[22] || dh_in == c->x[22] || dw_out == c->x[22] || dh_out == c->x[22]) {
        return 0;
    }
    memcpy((void *)(dw_in + 7), &hw, sizeof hw);
    memcpy((void *)(dh_in + 7), &hh, sizeof hh);
    memcpy((void *)(dw_out + 7), &target_w, sizeof target_w);
    memcpy((void *)(dh_out + 7), &target_h, sizeof target_h);

    uintptr_t sb_in = ld_w1x1_make_sized_box(c, child, dw_in, dh_in);
    if (!sb_in) return 0;

    uintptr_t tr = (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale.alloc_transform, args, 0);
    if (!(tr & 1) || tr == c->x[22]) return 0;
    uint64_t ts_args_desc = *(const uint64_t *)(c->x[27] + g_w1x1_scale.ts_args_pp_off);
    uint64_t ts_args[8] = { 0, tr, sb_in, 0, ts_args_desc, 0, 0, 0 };
    if (g_w1x1_scale.ts_scale_boxed_stack) {
        /* [LEGACY-COMPAT] 旧版桌面（如 8.01.02.9261）：Transform.scale 要求装箱 Double 压入 Dart 栈 [x15]。 */
        uintptr_t d_scale = (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale.alloc_double_slow, args, 0);
        if (!(d_scale & 1) || d_scale == c->x[22]) return 0;
        double sv = 2.0;
        memcpy((void *)(d_scale + 7), &sv, sizeof sv);
        (void)ld_dart_call_raw(c, g_w1x1_scale.ctor_transform_scale, ts_args, d_scale);
    } else {
        (void)ld_dart_call_raw_d0(c, g_w1x1_scale.ctor_transform_scale, ts_args, 2.0);
    }

    uintptr_t ob = (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale.alloc_overflow_box, args, 0);
    if (!(ob & 1) || ob == c->x[22]) return 0;
    uintptr_t pp = c->x[27];
    uint32_t align32 = (uint32_t)(*(const uint64_t *)(pp + g_w1x1_scale.ob_align_pp_off));
    uint32_t fit32 = (uint32_t)(*(const uint64_t *)(pp + g_w1x1_scale.ob_fit_pp_off));
    uint32_t hw32 = (uint32_t)dw_in;
    uint32_t hh32 = (uint32_t)dh_in;
    uint32_t tr32 = (uint32_t)tr;
    memcpy((void *)(ob + g_w1x1_scale.off_ob_align), &align32, sizeof align32);
    /* Constrain inner Transform+SizedBox cleanly to exact (hw, hh) even inside tight parent (w, h). */
    memcpy((void *)(ob + g_w1x1_scale.off_ob_maxw - 4u), &hw32, sizeof hw32);
    memcpy((void *)(ob + g_w1x1_scale.off_ob_maxw), &hw32, sizeof hw32);
    memcpy((void *)(ob + g_w1x1_scale.off_ob_maxh - 4u), &hh32, sizeof hh32);
    memcpy((void *)(ob + g_w1x1_scale.off_ob_maxh), &hh32, sizeof hh32);
    memcpy((void *)(ob + g_w1x1_scale.off_ob_fit), &fit32, sizeof fit32);
    memcpy((void *)(ob + g_w1x1_scale.off_ob_child), &tr32, sizeof tr32);

    return ld_w1x1_make_sized_box(c, ob, dw_out, dh_out);
}

static inline uintptr_t ld_w1x1_obx_container(struct ld_dart_context *c)
{
    uintptr_t closure = c->x[15] ? *(const uintptr_t *)c->x[15] : 0;
    if (!closure || !(closure & 1) || closure == c->x[22]) return 0;
    uintptr_t ctx = ld_heap_pointer(c, closure, 0x17u);
    if (!ctx) return 0;
    return ld_heap_pointer(c, ctx, g_w1x1_scale.off_obx_wc);
}

static inline double ld_w1x1_read_boxed_double(struct ld_dart_context *c, uintptr_t boxed, double fallback)
{
    if (!boxed || !(boxed & 1) || boxed == c->x[22]) return fallback;
    double v = fallback;
    if (!ld_read_heap(boxed + 7, &v, sizeof v) || !isfinite(v)) return fallback;
    return v;
}

__attribute__((used)) static int ld_w1x1_on_pad_wrap(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_w1x1_scale.ready) return 0;
    uintptr_t container = c->x[1];
    if (!container || !(container & 1) || container == c->x[22]) return 0;
    uintptr_t item = ld_heap_pointer(c, container, g_w1x1_scale.off_wc_item);
    int64_t osx = 0, osy = 0;
    if (!ld_w1x1_is_enlarged_item(c, item, &osx, &osy)) return 0;

    double target_w = 0.0, target_h = 0.0;
    memcpy(&target_h, c->q[0], sizeof target_h); /* d0 = height */
    memcpy(&target_w, c->q[1], sizeof target_w); /* d1 = width */
    if (!isfinite(target_w) || !isfinite(target_h) || target_w <= 0.0 || target_h <= 0.0) return 0;

    uintptr_t wrapped = ld_w1x1_wrap_scale_2x(c, c->x[2], target_w, target_h);
    if (!wrapped) return 0;

    static unsigned logged;
    if (__atomic_fetch_add(&logged, 1u, __ATOMIC_RELAXED) < 8u) {
        ld_blog("OS4 widget scale pad 2x: orig=%lldx%lld box=%.1fx%.1f -> child=%.1fx%.1f",
                (long long)osx, (long long)osy, target_w, target_h, target_w * 0.5, target_h * 0.5);
    }
    c->x[0] = wrapped;
    return 1;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_pad_wrap, g_w1x1_has_enlarged, ld_w1x1_on_pad_wrap, g_orig_w1x1_pad_wrap)

__attribute__((used)) static int ld_w1x1_on_pad_obx(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_w1x1_scale.ready) return 0;
    uintptr_t wc = ld_w1x1_obx_container(c);
    uintptr_t item = wc ? ld_heap_pointer(c, wc, g_w1x1_scale.off_wc_item) : 0;
    if (ld_w1x1_is_enlarged_item(c, item, NULL, NULL)) {
        ld_w1x1_prewarm_tlab(c, 4096u);
    }
    return 0;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_pad_obx, g_w1x1_has_enlarged, ld_w1x1_on_pad_obx, g_orig_w1x1_pad_obx)

__attribute__((used)) static int ld_w1x1_on_phone_obx(struct ld_dart_context *c)
{
    g_w1x1_pending_wrap.active = 0;
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_w1x1_scale.ready) return 0;
    uintptr_t wc = ld_w1x1_obx_container(c);
    uintptr_t item = wc ? ld_heap_pointer(c, wc, g_w1x1_scale.off_wc_item) : 0;
    int64_t osx = 0, osy = 0;
    if (!ld_w1x1_is_enlarged_item(c, item, &osx, &osy)) return 0;

    ld_w1x1_prewarm_tlab(c, 4096u);
    uint64_t a_wc[8] = { 0, wc, 0, 0, 0, 0, 0, 0 };
    double w = ld_w1x1_read_boxed_double(
        c, (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale_rt[LD_WSCALE_CONTAINER_WIDTH], a_wc, 0), 0.0);
    double h = ld_w1x1_read_boxed_double(
        c, (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale_rt[LD_WSCALE_CONTAINER_HEIGHT], a_wc, 0), 0.0);
    double top_pad = ld_dart_call_raw_f64(c, g_w1x1_scale_rt[LD_WSCALE_TOP_PADDING], a_wc, 0);
    if (isfinite(top_pad) && top_pad > 0.0 && top_pad < h) h -= top_pad;
    if (w > 0.0 && h > 0.0) {
        g_w1x1_pending_wrap.active = 1;
        g_w1x1_pending_wrap.w = w;
        g_w1x1_pending_wrap.h = h;
        g_w1x1_pending_wrap.item = item;
    }
    return 0;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_phone_obx, g_w1x1_has_enlarged, ld_w1x1_on_phone_obx, g_orig_w1x1_phone_obx)

__attribute__((used)) static int ld_w1x1_on_maml_obx(struct ld_dart_context *c)
{
    g_w1x1_pending_wrap.active = 0;
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_w1x1_scale.ready) return 0;
    if (!g_orig_w1x1_maml_update_scale) return 0;
    uintptr_t wc = ld_w1x1_obx_container(c);
    uintptr_t item = wc ? ld_heap_pointer(c, wc, g_w1x1_scale.off_wc_item) : 0;
    int64_t osx = 0, osy = 0;
    if (!ld_w1x1_is_enlarged_item(c, item, &osx, &osy)) return 0;

    ld_w1x1_prewarm_tlab(c, 4096u);
    uint64_t a_wc[8] = { 0, wc, 0, 0, 0, 0, 0, 0 };
    double w = ld_w1x1_read_boxed_double(
        c, (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale_rt[LD_WSCALE_CONTAINER_WIDTH], a_wc, 0), 0.0);
    double h = ld_w1x1_read_boxed_double(
        c, (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale_rt[LD_WSCALE_CONTAINER_HEIGHT], a_wc, 0), 0.0);
    uint32_t is_miui_bool = 0;
    if (ld_read_heap(item + g_ld_off.item_widget_flags, &is_miui_bool, sizeof is_miui_bool) && !(is_miui_bool & 0x10u)) {
        uint64_t a_empty[8] = { 0 };
        double top_pad = ld_dart_call_raw_f64(c, g_w1x1_scale_rt[LD_WSCALE_MIUI_PADDING_TOP], a_empty, 0);
        if (isfinite(top_pad) && top_pad > 0.0 && top_pad < h) h -= top_pad;
    }
    if (w > 0.0 && h > 0.0) {
        g_w1x1_pending_wrap.active = 1;
        g_w1x1_pending_wrap.w = w;
        g_w1x1_pending_wrap.h = h;
        g_w1x1_pending_wrap.item = item;
    }
    return 0;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_maml_obx, g_w1x1_has_enlarged, ld_w1x1_on_maml_obx, g_orig_w1x1_maml_obx)

__attribute__((used)) static int ld_w1x1_on_wrap_stack_bg(struct ld_dart_context *c)
{
    if (!g_w1x1_pending_wrap.active) return 0;
    double cw = g_w1x1_pending_wrap.w;
    double ch = g_w1x1_pending_wrap.h;
    g_w1x1_pending_wrap.active = 0;
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_w1x1_scale.ready) return 0;

    uintptr_t wrapped = ld_w1x1_wrap_scale_2x(c, c->x[3], cw, ch);
    if (wrapped) {
        c->x[3] = wrapped;
    }
    return 0;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_wrap_stack_bg, g_w1x1_has_enlarged, ld_w1x1_on_wrap_stack_bg, g_orig_w1x1_wrap_stack_bg)

__attribute__((used)) static int ld_w1x1_on_get_default_options(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled || g_w1x1_in_opt || !g_orig_w1x1_get_default_options) return 0;
    uintptr_t item = c->x[2];
    int64_t osx = 0, osy = 0;
    if (!ld_w1x1_is_enlarged_item(c, item, &osx, &osy)) return 0;

    int64_t saved_sx = ld_heap_i64(item, g_ld_off.item_span_x);
    int64_t saved_sy = ld_heap_i64(item, g_ld_off.item_span_y);
    g_w1x1_in_opt = 1;
    memcpy((void *)(item + g_ld_off.item_span_x), &osx, sizeof osx);
    memcpy((void *)(item + g_ld_off.item_span_y), &osy, sizeof osy);
    uint64_t args[8] = { c->x[0], c->x[1], item, c->x[3], c->x[4], c->x[5], c->x[6], c->x[7] };
    uint64_t res = ld_dart_call_raw(c, g_orig_w1x1_get_default_options, args, 0);
    memcpy((void *)(item + g_ld_off.item_span_x), &saved_sx, sizeof saved_sx);
    memcpy((void *)(item + g_ld_off.item_span_y), &saved_sy, sizeof saved_sy);
    g_w1x1_in_opt = 0;

    static unsigned logged;
    if (__atomic_fetch_add(&logged, 1u, __ATOMIC_RELAXED) < 8u) {
        ld_blog("OS4 widget options spoofed %lldx%lld -> %lldx%lld",
                (long long)saved_sx, (long long)saved_sy, (long long)osx, (long long)osy);
    }
    c->x[0] = res;
    return 1;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_get_default_options, g_w1x1_has_enlarged, ld_w1x1_on_get_default_options, g_orig_w1x1_get_default_options)

__attribute__((used)) static int ld_w1x1_on_maml_get_resize_scale(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled || g_w1x1_in_maml_scale || !g_orig_w1x1_maml_get_resize_scale) return 0;
    uintptr_t item = c->x[2];
    if (item && (item & 1) && item != c->x[22]) {
        uint32_t mcid = ld_dart_cid(item);
        if (mcid) __atomic_store_n(&g_w1x1_maml_cid, mcid, __ATOMIC_RELAXED);
    }
    int64_t osx = 0, osy = 0;
    if (!ld_w1x1_is_enlarged_item(c, item, &osx, &osy)) return 0;

    ld_w1x1_prewarm_tlab(c, 2048u);
    int64_t saved_sx = ld_heap_i64(item, g_ld_off.item_span_x);
    int64_t saved_sy = ld_heap_i64(item, g_ld_off.item_span_y);
    g_w1x1_in_maml_scale = 1;
    memcpy((void *)(item + g_ld_off.item_span_x), &osx, sizeof osx);
    memcpy((void *)(item + g_ld_off.item_span_y), &osy, sizeof osy);
    uint64_t args[8] = { c->x[0], c->x[1], item, c->x[3], c->x[4], c->x[5], c->x[6], c->x[7] };
    double scale = ld_dart_call_raw_f64(c, g_orig_w1x1_maml_get_resize_scale, args, 0);
    memcpy((void *)(item + g_ld_off.item_span_x), &saved_sx, sizeof saved_sx);
    memcpy((void *)(item + g_ld_off.item_span_y), &saved_sy, sizeof saved_sy);
    g_w1x1_in_maml_scale = 0;

    memcpy(c->q[0], &scale, sizeof scale);
    return 1;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_maml_get_resize_scale, g_w1x1_has_enlarged, ld_w1x1_on_maml_get_resize_scale, g_orig_w1x1_maml_get_resize_scale)

__attribute__((used)) static int ld_w1x1_on_maml_push_update_scale(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled || g_w1x1_in_maml_push || !g_orig_w1x1_maml_push_update_scale) return 0;
    uintptr_t ctrl = c->x[1];
    uintptr_t item = (ctrl && (ctrl & 1) && ctrl != c->x[22] && g_w1x1_scale.off_maml_ctrl_item)
        ? ld_heap_pointer(c, ctrl, g_w1x1_scale.off_maml_ctrl_item) : 0;
    int64_t osx = 0, osy = 0;
    if (!ld_w1x1_is_enlarged_item(c, item, &osx, &osy)) return 0;

    if (g_orig_w1x1_maml_update_scale) {
        /* Compute exact enlarged 2x2 / 4x2 widgetWidthPx & widgetHeightPx (including cell gap),
         * then halve them in MamlController.updateScale so MAML renders at exact (w/2, h/2)
         * and Flutter Transform.scale(2.0) scales all fixed-size text & graphics cleanly to (w, h). */
        g_w1x1_in_maml_push = 1;
        g_w1x1_halve_maml_update_scale = 1;
        uint64_t args[8] = { c->x[0], ctrl, c->x[2], c->x[3], c->x[4], c->x[5], c->x[6], c->x[7] };
        (void)ld_dart_call_raw(c, g_orig_w1x1_maml_push_update_scale, args, 0);
        g_w1x1_halve_maml_update_scale = 0;
        g_w1x1_in_maml_push = 0;
        c->x[0] = c->x[22];
        return 1;
    }

    /* [LEGACY-COMPAT] 未匹配到 MamlController.updateScale 时的旧版回退：伪造原始 span 调用 pushUpdateScale。 */
    int64_t saved_sx = ld_heap_i64(item, g_ld_off.item_span_x);
    int64_t saved_sy = ld_heap_i64(item, g_ld_off.item_span_y);
    g_w1x1_in_maml_push = 1;
    memcpy((void *)(item + g_ld_off.item_span_x), &osx, sizeof osx);
    memcpy((void *)(item + g_ld_off.item_span_y), &osy, sizeof osy);
    uint64_t args[8] = { c->x[0], ctrl, c->x[2], c->x[3], c->x[4], c->x[5], c->x[6], c->x[7] };
    (void)ld_dart_call_raw(c, g_orig_w1x1_maml_push_update_scale, args, 0);
    memcpy((void *)(item + g_ld_off.item_span_x), &saved_sx, sizeof saved_sx);
    memcpy((void *)(item + g_ld_off.item_span_y), &saved_sy, sizeof saved_sy);
    g_w1x1_in_maml_push = 0;

    c->x[0] = c->x[22];
    return 1;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_maml_push_update_scale, g_w1x1_has_enlarged, ld_w1x1_on_maml_push_update_scale, g_orig_w1x1_maml_push_update_scale)

__attribute__((used)) static int ld_w1x1_on_maml_update_scale(struct ld_dart_context *c)
{
    if (!g_w1x1_halve_maml_update_scale) return 0;
    double h_px = 0.0, w_px = 0.0;
    memcpy(&h_px, c->q[1], sizeof h_px);
    memcpy(&w_px, c->q[2], sizeof w_px);
    if (isfinite(h_px) && h_px > 0.0) {
        h_px *= 0.5;
        memcpy(c->q[1], &h_px, sizeof h_px);
    }
    if (isfinite(w_px) && w_px > 0.0) {
        w_px *= 0.5;
        memcpy(c->q[2], &w_px, sizeof w_px);
    }
    int64_t tsw = (int64_t)c->x[2];
    if (tsw > 0) {
        c->x[2] = (uint64_t)(tsw / 2);
    }
    return 0;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_maml_update_scale, g_w1x1_halve_maml_update_scale, ld_w1x1_on_maml_update_scale, g_orig_w1x1_maml_update_scale)

static int g_w1x1_in_gadget_scale;

__attribute__((used)) static int ld_w1x1_on_gadget_wrap(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_w1x1_scale.ready) return 0;
    uintptr_t wc = c->x[1];
    if (!wc || !(wc & 1) || wc == c->x[22]) return 0;
    uintptr_t item = ld_heap_pointer(c, wc, g_w1x1_scale.off_wc_item);
    int64_t osx = 0, osy = 0;
    if (!ld_w1x1_is_enlarged_item(c, item, &osx, &osy)) return 0;

    ld_w1x1_prewarm_tlab(c, 4096u);
    uint64_t a_wc[8] = { 0, wc, 0, 0, 0, 0, 0, 0 };
    double w = ld_w1x1_read_boxed_double(
        c, (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale_rt[LD_WSCALE_CONTAINER_WIDTH], a_wc, 0), 0.0);
    double h = ld_w1x1_read_boxed_double(
        c, (uintptr_t)ld_dart_call_raw(c, g_w1x1_scale_rt[LD_WSCALE_CONTAINER_HEIGHT], a_wc, 0), 0.0);
    double top_pad = ld_dart_call_raw_f64(c, g_w1x1_scale_rt[LD_WSCALE_TOP_PADDING], a_wc, 0);
    if (isfinite(top_pad) && top_pad > 0.0 && top_pad < h) h -= top_pad;
    if (w <= 0.0 || h <= 0.0) return 0;

    uintptr_t wrapped = ld_w1x1_wrap_scale_2x(c, c->x[2], w, h);
    if (!wrapped) return 0;
    static unsigned logged;
    if (__atomic_fetch_add(&logged, 1u, __ATOMIC_RELAXED) < 8u) {
        ld_blog("OS4 widget scale gadget 2x: orig=%lldx%lld box=%.1fx%.1f -> child=%.1fx%.1f",
                (long long)osx, (long long)osy, w, h, w * 0.5, h * 0.5);
    }
    c->x[2] = wrapped;
    return 0;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_gadget_wrap, g_w1x1_has_enlarged, ld_w1x1_on_gadget_wrap, g_orig_w1x1_gadget_wrap)

__attribute__((used)) static int ld_w1x1_on_gadget_get_resize_scale(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled || g_w1x1_in_gadget_scale || !g_orig_w1x1_gadget_get_resize_scale) return 0;
    uintptr_t item = c->x[2];
    if (!(item & 1u) || ld_dart_is_ro_addr(item)) return 0;
    int64_t osx = 0, osy = 0;
    if (!ld_w1x1_is_enlarged_item(c, item, &osx, &osy)) return 0;

    ld_w1x1_prewarm_tlab(c, 2048u);
    int64_t saved_sx = ld_heap_i64(item, g_ld_off.item_span_x);
    int64_t saved_sy = ld_heap_i64(item, g_ld_off.item_span_y);
    g_w1x1_in_gadget_scale = 1;
    memcpy((void *)(item + g_ld_off.item_span_x), &osx, sizeof osx);
    memcpy((void *)(item + g_ld_off.item_span_y), &osy, sizeof osy);
    uint64_t args[8] = { c->x[0], c->x[1], item, c->x[3], c->x[4], c->x[5], c->x[6], c->x[7] };
    double scale = ld_dart_call_raw_f64(c, g_orig_w1x1_gadget_get_resize_scale, args, 0);
    if (!ld_dart_is_ro_addr(item)) {
        memcpy((void *)(item + g_ld_off.item_span_x), &saved_sx, sizeof saved_sx);
        memcpy((void *)(item + g_ld_off.item_span_y), &saved_sy, sizeof saved_sy);
    }
    g_w1x1_in_gadget_scale = 0;

    memcpy(c->q[0], &scale, sizeof scale);
    return 1;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_gadget_get_resize_scale, g_w1x1_has_enlarged, ld_w1x1_on_gadget_get_resize_scale, g_orig_w1x1_gadget_get_resize_scale)

static int g_w1x1_in_maml_corner_radius;

__attribute__((used)) static int ld_w1x1_on_maml_corner_radius(struct ld_dart_context *c)
{
    if (g_w1x1_in_maml_corner_radius || !g_orig_w1x1_maml_corner_radius) {
        return 0;
    }
    double override_dp = g_home_options.prismal.widget_corner;
    uintptr_t ctrl = c->x[1];
    uintptr_t item = (ctrl && (ctrl & 1) && ctrl != c->x[22] && g_w1x1_scale.off_maml_ctrl_item)
        ? ld_heap_pointer(c, ctrl, g_w1x1_scale.off_maml_ctrl_item) : 0;
    if (item && (item & 1) && item != c->x[22]) {
        uint32_t mcid = ld_dart_cid(item);
        if (mcid) __atomic_store_n(&g_w1x1_maml_cid, mcid, __ATOMIC_RELAXED);
    }
    int64_t osx = 0, osy = 0;
    int enlarged = (g_home_options.widget_1x1_to_2x2_enabled &&
                    ld_w1x1_is_enlarged_item(c, item, &osx, &osy));
    if (!(override_dp > 0.0) && !enlarged) return 0;

    g_w1x1_in_maml_corner_radius = 1;
    uint64_t args[8] = { c->x[0], ctrl, c->x[2], c->x[3], c->x[4], c->x[5], c->x[6], c->x[7] };
    double r = ld_dart_call_raw_f64(c, g_orig_w1x1_maml_corner_radius, args, 0);
    g_w1x1_in_maml_corner_radius = 0;
    if (override_dp > 0.0 && isfinite(r) && r > 0.0 && r < 55.0) {
        r = override_dp;
    }
    if (enlarged && isfinite(r) && r > 0.0) {
        r *= 0.5;
    }
    memcpy(c->q[0], &r, sizeof r);
    return 1;
}
LD_DART_INTERCEPTOR_GATED(repl_w1x1_maml_corner_radius, g_w1x1_maml_corner_gate, ld_w1x1_on_maml_corner_radius, g_orig_w1x1_maml_corner_radius)

static void ld_w1x1_scale_install(const struct native_api *api, const ld_lib_info *lib)
{
    if (!api || !api->hook || !lib) return;
    ld_w1x1_load_enlarged();
    ld_w1x1_update_enlarged_gate();
    if (g_home_options.widget_scale_targets_present &&
        g_home_options.widget_scale_target_count > LD_WSCALE_MAML_CORNER_RADIUS &&
        !g_orig_w1x1_maml_corner_radius) {
        uintptr_t rt = 0;
        if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.widget_scale_vaddr[LD_WSCALE_MAML_CORNER_RADIUS], &rt) &&
            executable_range(rt, (size_t)g_home_options.widget_scale_size[LD_WSCALE_MAML_CORNER_RADIUS])) {
            g_w1x1_scale_rt[LD_WSCALE_MAML_CORNER_RADIUS] = (void *)rt;
            if (api->hook((void *)rt, (void *)repl_w1x1_maml_corner_radius, &g_orig_w1x1_maml_corner_radius) == 0 &&
                g_orig_w1x1_maml_corner_radius) {
                ld_pin_code_pages_soft(rt, 16);
                ld_blog("OS4 MAML corner radius hook installed at %p (override=%.1f)",
                        (void *)rt, g_home_options.prismal.widget_corner);
            }
        }
    }
    if (g_w1x1_scale_installed) return;
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_home_options.widget_scale_targets_present) return;

    for (size_t i = 0; i < LD_WSCALE_REQUIRED_COUNT; i++) {
        if (i == LD_WSCALE_MAML_PUSH_UPDATE_SCALE && g_home_options.widget_scale_vaddr[i] == 0) {
            g_w1x1_scale_rt[i] = NULL;
            continue;
        }
        uintptr_t rt = 0;
        if (!ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.widget_scale_vaddr[i], &rt) ||
            !executable_range(rt, (size_t)g_home_options.widget_scale_size[i])) {
            ld_blog("OS4 widget scale target %zu unavailable", i);
            return;
        }
        g_w1x1_scale_rt[i] = (void *)rt;
    }
    for (size_t opt = LD_WSCALE_MAML_CORNER_RADIUS; opt < LD_WSCALE_TARGET_COUNT; opt++) {
        g_w1x1_scale_rt[opt] = NULL;
        if (g_home_options.widget_scale_target_count > opt && g_home_options.widget_scale_vaddr[opt] != 0) {
            uintptr_t rt = 0;
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.widget_scale_vaddr[opt], &rt) &&
                executable_range(rt, (size_t)g_home_options.widget_scale_size[opt])) {
                g_w1x1_scale_rt[opt] = (void *)rt;
            }
        }
    }

    ld_w1x1_decode_scale_helpers();
    if (!g_w1x1_scale.ready) return;

    int ok = 0;
    struct { uintptr_t rt; void *repl; void **orig; } hooks[12] = {
        { (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_PAD_WRAP], (void *)repl_w1x1_pad_wrap, &g_orig_w1x1_pad_wrap },
        { g_w1x1_scale.pad_obx_rt, (void *)repl_w1x1_pad_obx, &g_orig_w1x1_pad_obx },
        { g_w1x1_scale.phone_obx_rt, (void *)repl_w1x1_phone_obx, &g_orig_w1x1_phone_obx },
        { g_w1x1_scale.maml_obx_rt, (void *)repl_w1x1_maml_obx, &g_orig_w1x1_maml_obx },
        { (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_WRAP_STACK_BG], (void *)repl_w1x1_wrap_stack_bg, &g_orig_w1x1_wrap_stack_bg },
        { (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_GET_DEFAULT_OPTIONS], (void *)repl_w1x1_get_default_options, &g_orig_w1x1_get_default_options },
        { (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_MAML_GET_RESIZE_SCALE], (void *)repl_w1x1_maml_get_resize_scale, &g_orig_w1x1_maml_get_resize_scale },
        { (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_MAML_PUSH_UPDATE_SCALE], (void *)repl_w1x1_maml_push_update_scale, &g_orig_w1x1_maml_push_update_scale },
        { g_w1x1_scale.maml_update_scale_rt, (void *)repl_w1x1_maml_update_scale, &g_orig_w1x1_maml_update_scale },
        { (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_MAML_CORNER_RADIUS], (void *)repl_w1x1_maml_corner_radius, &g_orig_w1x1_maml_corner_radius },
        { (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_GADGET_WRAP], (void *)repl_w1x1_gadget_wrap, &g_orig_w1x1_gadget_wrap },
        { (uintptr_t)g_w1x1_scale_rt[LD_WSCALE_GADGET_GET_RESIZE_SCALE], (void *)repl_w1x1_gadget_get_resize_scale, &g_orig_w1x1_gadget_get_resize_scale },
    };
    size_t total = 0;
    for (size_t i = 0; i < 12; i++) {
        if (!hooks[i].rt) continue;
        total++;
        if (*hooks[i].orig) {
            ok++;
            continue;
        }
        if (api->hook((void *)hooks[i].rt, hooks[i].repl, hooks[i].orig) == 0 &&
            *hooks[i].orig && ld_pin_code_pages_soft(hooks[i].rt, 16)) {
            ok++;
        }
    }
    g_w1x1_scale_installed = (ok >= 8);
    ld_blog("OS4 widget proportional 2x scale installed=%d/%zu (maml_us=%p maml_rad=%p)",
            ok, total, (void *)g_w1x1_scale.maml_update_scale_rt, g_w1x1_scale_rt[LD_WSCALE_MAML_CORNER_RADIUS]);
}

static void ld_w1x1_menu_install(const struct native_api *api, const ld_lib_info *lib)
{
    if (!g_w1x1_scale_installed) {
        ld_w1x1_scale_install(api, lib);
    }
    if (g_w1x1_menu_installed || !api || !api->hook || !lib) return;
    if (!g_home_options.widget_1x1_to_2x2_enabled || !g_home_options.widget_resize_targets_present) return;

    for (size_t i = 0; i < LD_W1X1_REQUIRED_COUNT; i++) {
        uintptr_t rt = 0;
        if (!ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.widget_resize_vaddr[i], &rt) ||
            !executable_range(rt, (size_t)g_home_options.widget_resize_size[i])) {
            ld_blog("OS4 widget 1x1<->2x2 menu target %zu unavailable", i);
            return;
        }
        g_w1x1_rt[i] = (void *)rt;
    }
    g_w1x1_rt[LD_W1X1_APP_WIDGET_COPY] = NULL;
    if (g_home_options.widget_resize_target_count > LD_W1X1_APP_WIDGET_COPY) {
        uintptr_t rt = 0;
        if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.widget_resize_vaddr[LD_W1X1_APP_WIDGET_COPY], &rt) &&
            executable_range(rt, (size_t)g_home_options.widget_resize_size[LD_W1X1_APP_WIDGET_COPY])) {
            g_w1x1_rt[LD_W1X1_APP_WIDGET_COPY] = (void *)rt;
        }
    }

    /* Decode LauncherAppWidgetInfoModel cid dynamically from supportSizeAdapt (cmp x1, #imm12) */
    const uint32_t *sup_insns = (const uint32_t *)g_w1x1_rt[LD_W1X1_SUPPORT_SIZE_ADAPT];
    size_t sup_limit = g_home_options.widget_resize_size[LD_W1X1_SUPPORT_SIZE_ADAPT] / sizeof(uint32_t);
    if (sup_limit > 16u) sup_limit = 16u;
    for (size_t i = 0; i < sup_limit; i++) {
        uint32_t insn = sup_insns[i];
        if ((insn & 0xffc003ffu) == 0xf100003fu) {
            uint32_t imm = (insn >> 10) & 0xfffu;
            if (imm > 0x100u) {
                g_w1x1_app_widget_cid = imm;
                break;
            }
        }
    }

    int ok = 0;
    struct { size_t idx; void *repl; void **orig; } hooks[8] = {
        { LD_W1X1_IS_VALID, (void *)repl_w1x1_is_valid, &g_orig_w1x1_is_valid },
        { LD_W1X1_SUPPORT_SIZE_ADAPT, (void *)repl_w1x1_support, &g_orig_w1x1_support },
        { LD_W1X1_RESOLVE_MENU_TITLE, (void *)repl_w1x1_title, &g_orig_w1x1_title },
        { LD_W1X1_CHECK_RESIZE_ON_DROP, (void *)repl_w1x1_drop, &g_orig_w1x1_drop },
        { LD_W1X1_RESIZE_WIDGET_IF_NEEDED, (void *)repl_w1x1_resize_needed, &g_orig_w1x1_resize_needed },
        { LD_W1X1_ON_ITEM_CLICK, (void *)repl_w1x1_item_click, &g_orig_w1x1_item_click },
        { LD_W1X1_MENU_ITEM_BUILD, (void *)repl_w1x1_menu_item_build, &g_orig_w1x1_menu_item_build },
        { LD_W1X1_WS_ON_INIT, (void *)repl_w1x1_ws_on_init, &g_orig_w1x1_ws_on_init },
    };
    for (size_t i = 0; i < 8; i++) {
        if (*hooks[i].orig) {
            ok++;
            continue;
        }
        uintptr_t rt = (uintptr_t)g_w1x1_rt[hooks[i].idx];
        if (api->hook((void *)rt, hooks[i].repl, hooks[i].orig) == 0 &&
            *hooks[i].orig && ld_pin_code_pages_soft(rt, 16)) {
            ok++;
        }
    }

    g_w1x1_menu_installed = (ok == 8);
    ld_blog("OS4 widget 1x1<->2x2 menu installed=%d/8", ok);
}

#endif
