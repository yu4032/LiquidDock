#ifndef LD_WIDGET_1X1_MENU_H
#define LD_WIDGET_1X1_MENU_H

#include "widget_1x1_store.h"

__attribute__((used)) static int ld_w1x1_on_is_valid(struct ld_dart_context *c)
{
    if (!g_home_options.widget_1x1_to_2x2_enabled) return 0;
    uintptr_t widget = c->x[2];
    uintptr_t item = c->x[3];
    uint32_t cid = ld_dart_cid(item);
    if (cid) g_w1x1_size_adapt_cid = cid;
    if (widget && (widget & 1) && widget != c->x[22]) {
        int is_1x1 = 0;
        g_w1x1_last_widget_id = ld_heap_i64(widget, g_ld_off.item_id);
        g_w1x1_last_valid = ld_w1x1_is_toggle_target(c, widget, &is_1x1);
        g_w1x1_last_is_1x1 = is_1x1;
    }
    return 0;
}
LD_DART_INTERCEPTOR(repl_w1x1_is_valid, ld_w1x1_on_is_valid, g_orig_w1x1_is_valid)

__attribute__((used)) static int ld_w1x1_on_support(struct ld_dart_context *c)
{
    __atomic_store_n(&g_ld_widget_native_resize_probe, 0, __ATOMIC_RELEASE);
    if (!g_home_options.widget_1x1_to_2x2_enabled) return 0;
    uintptr_t widget = c->x[2];
    int is_1x1 = 0;
    int match = ld_w1x1_is_toggle_target(c, widget, &is_1x1);
    if (match) {
        g_w1x1_last_widget_id = ld_heap_i64(widget, g_ld_off.item_id);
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
            g_w1x1_last_widget_id = ld_heap_i64(widget, g_ld_off.item_id);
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
    if (!g_w1x1_last_valid) return 0;
    int is_1x1 = g_w1x1_last_is_1x1;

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
    if (!g_w1x1_last_valid) return 0;
    int is_1x1 = g_w1x1_last_is_1x1;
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
    if (!ws_ctrl || (ws_ctrl & 7u) != 1u || !g_w1x1_rt[LD_W1X1_I_ON_ITEM_CLICK] ||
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

static void ld_w1x1_write_geometry(uintptr_t widget, int64_t x, int64_t y, int64_t sx, int64_t sy)
{
    memcpy((void *)(widget + g_ld_off.item_cell_x), &x, sizeof x);
    memcpy((void *)(widget + g_ld_off.item_cell_y), &y, sizeof y);
    memcpy((void *)(widget + g_ld_off.item_span_x), &sx, sizeof sx);
    memcpy((void *)(widget + g_ld_off.item_span_y), &sy, sizeof sy);
}

static int ld_w1x1_geometry_matches(uintptr_t widget, int64_t x, int64_t y, int64_t sx, int64_t sy)
{
    return ld_heap_i64(widget, g_ld_off.item_cell_x) == x &&
           ld_heap_i64(widget, g_ld_off.item_cell_y) == y &&
           ld_heap_i64(widget, g_ld_off.item_span_x) == sx &&
           ld_heap_i64(widget, g_ld_off.item_span_y) == sy;
}

static int ld_w1x1_resize_cell_available(struct ld_dart_context *c, uintptr_t cl, uintptr_t widget,
                                         int64_t x, int64_t y, int64_t sx, int64_t sy)
{
    if (x < 0 || y < 0) return 0;
    uint64_t a[8] = { 0, cl, (uint64_t)x, (uint64_t)y, 0, (uint64_t)(sx << 1), (uint64_t)(sy << 1), 0 };
    if (ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_IS_LEGAL_XY], a, 0) != c->x[22] + 0x20) return 0;
    a[7] = widget;
    return ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_IS_CELL_OCCUPIED_EXCEPT], a, 0) == c->x[22] + 0x30;
}

static void ld_w1x1_frame_offsets(size_t offsets[4])
{
    offsets[0] = g_ld_off.rfc_cell_x;
    offsets[1] = g_ld_off.rfc_cell_y;
    offsets[2] = g_ld_off.rfc_span_x;
    offsets[3] = g_ld_off.rfc_span_y;
}

static void ld_w1x1_frame_target(uint32_t target[4])
{
    target[0] = (uint32_t)g_w1x1_pending.cell_x << 1;
    target[1] = (uint32_t)g_w1x1_pending.cell_y << 1;
    target[2] = (uint32_t)g_w1x1_pending.span_x << 1;
    target[3] = (uint32_t)g_w1x1_pending.span_y << 1;
}

static void ld_w1x1_rollback_frame(struct ld_dart_context *c)
{
    /* The manager owns frame creation/removal. Only undo our own geometry
     * writes if the same frame controller still refers to this widget. */
    uintptr_t ctrl = g_w1x1_pending.frame;
    uintptr_t rx = ld_heap_pointer(c, ctrl, g_ld_off.rfc_widget_rx);
    if (!rx || rx != g_w1x1_pending.frame_rx ||
        ld_heap_pointer(c, rx, 0x7) != g_w1x1_pending.widget ||
        ld_dart_cid(ctrl) != g_w1x1_pending.frame_cid || ld_dart_is_ro_addr(ctrl)) return;

    size_t offsets[4];
    uint32_t target[4];
    ld_w1x1_frame_offsets(offsets);
    ld_w1x1_frame_target(target);
    for (size_t i = 0; i < 4; ++i) {
        uint32_t live;
        uintptr_t field = ctrl + offsets[i];
        /* Do not overwrite anything the launcher changed while committing. */
        if (ld_read_heap(field, &live, sizeof live) && live == target[i])
            memcpy((void *)field, &g_w1x1_pending.previous_frame[i], sizeof live);
    }
}

static void ld_w1x1_execute_toggle(struct ld_dart_context *c, uintptr_t ws_ctrl, uintptr_t widget, int mode)
{
    if (g_w1x1_pending.active || g_w1x1_pending.frame) return;
    if (!widget || !(widget & 1) || widget == c->x[22] || ld_dart_is_ro_addr(widget)) return;
    int64_t item_id, screen_id;
    if (!ld_read_heap(widget + g_ld_off.item_id, &item_id, sizeof item_id) ||
        !ld_read_heap(widget + g_ld_off.item_screen, &screen_id, sizeof screen_id)) return;
    int64_t cx = ld_heap_i64(widget, g_ld_off.item_cell_x);
    int64_t cy = ld_heap_i64(widget, g_ld_off.item_cell_y);

    int is_expand = (mode == LD_WRESIZE_1X1_TO_2X2 || mode == LD_WRESIZE_2X1_TO_4X2 || mode == LD_WRESIZE_2X2_TO_4X4);
    int is_4x2_pair = (mode == LD_WRESIZE_2X1_TO_4X2 || mode == LD_WRESIZE_4X2_TO_2X1);
    int is_4x4_pair = (mode == LD_WRESIZE_2X2_TO_4X4 || mode == LD_WRESIZE_4X4_TO_2X2);
    int64_t target_sx = is_expand ? ((is_4x2_pair || is_4x4_pair) ? 4 : 2) : ((is_4x2_pair || is_4x4_pair) ? 2 : 1);
    int64_t target_sy = is_expand ? (is_4x4_pair ? 4 : 2) : (is_4x4_pair ? 2 : 1);
    int64_t target_x = cx, target_y = cy;

    /* Reject stale menu state and failed field reads before changing anything. */
    int64_t old_sx = is_expand ? target_sx / 2 : target_sx * 2;
    int64_t old_sy = is_expand ? target_sy / 2 : target_sy * 2;
    if (mode < LD_WRESIZE_1X1_TO_2X2 || mode > LD_WRESIZE_4X4_TO_2X2 ||
        cx < 0 || cy < 0 || cx > INT32_MAX - 2 || cy > INT32_MAX - 2 ||
        !ld_w1x1_geometry_matches(widget, cx, cy, old_sx, old_sy)) return;
    struct ld_w1x1_pos cur_key = ld_w1x1_pos_key(screen_id, cx, cy);
    uintptr_t cl = ld_w1x1_find_cell_layout(c, ws_ctrl, widget);
    if (!cl || !g_w1x1_rt[LD_W1X1_IS_LEGAL_XY] || !g_w1x1_rt[LD_W1X1_IS_CELL_OCCUPIED_EXCEPT]) {
        ld_blog("widget resize: cellLayout not found");
        return;
    }

    if (is_expand) {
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
            if (!ld_w1x1_resize_cell_available(c, cl, widget, nx, ny, target_sx, target_sy)) continue;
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
        if (ld_w1x1_enlarged_index(ld_w1x1_pos_key(screen_id, target_x, target_y), item_id)
                == LD_W1X1_MAX_ENLARGED && g_w1x1_enlarged_count == LD_W1X1_MAX_ENLARGED) {
            ld_blog("widget resize: index full");
            return;
        }
    } else {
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
        int found = 0;
        for (int i = 0; i < n_restore; i++) {
            int64_t rx = restore_cand[i][0], ry = restore_cand[i][1];
            if (!ld_w1x1_resize_cell_available(c, cl, widget, rx, ry, target_sx, target_sy)) continue;
            target_x = rx;
            target_y = ry;
            found = 1;
            break;
        }
        if (!found) return;
    }

    uint32_t cid = ld_dart_cid(widget);
    int64_t type_id = ld_heap_i64(widget, g_ld_off.item_type_id);
    uint32_t maml_cid = __atomic_load_n(&g_w1x1_maml_cid, __ATOMIC_RELAXED);
    int is_maml = (maml_cid != 0 && cid == maml_cid) || (cid != g_w1x1_app_widget_cid && type_id == 19);
    if (cid == g_w1x1_app_widget_cid) {
        if (!g_w1x1_resize_mgr_off_ok ||
            !g_w1x1_rt[LD_W1X1_ADD_RESIZE_FRAME] || !g_w1x1_rt[LD_W1X1_COMMIT_WIDGET_RESIZE]) {
            ld_blog("widget 1x1->2x2: resize manager unavailable (off_ok=%d off=%#zx)",
                    g_w1x1_resize_mgr_off_ok, g_ld_off.ws_ctrl_resize_mgr);
            return;
        }
        uintptr_t mgr = ld_heap_pointer(c, ws_ctrl, g_ld_off.ws_ctrl_resize_mgr);
        if (!mgr || (mgr & 7u) != 1u || mgr == c->x[22] || ld_dart_is_ro_addr(mgr)) {
            ld_blog("widget 1x1->2x2: invalid resize manager ptr=%#lx (off=%#zx)",
                    (unsigned long)mgr, g_ld_off.ws_ctrl_resize_mgr);
            return;
        }

        g_w1x1_pending.active = 1;
        g_w1x1_pending.widget = widget;
        g_w1x1_pending.cell_x = target_x;
        g_w1x1_pending.cell_y = target_y;
        g_w1x1_pending.span_x = target_sx;
        g_w1x1_pending.span_y = target_sy;

        uint64_t a_add[8] = { 0, mgr, widget, c->x[22] + 0x20, 0, 0, 0, 0 };
        uint64_t ret = ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_ADD_RESIZE_FRAME], a_add, 0);
        if (ret != c->x[22] + 0x30) {
            uint64_t a_commit[8] = { 0, mgr, c->x[22] + 0x20, 0, 0, 0, 0, 0 };
            ret = ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_COMMIT_WIDGET_RESIZE], a_commit, 0);
        }
        int applied = g_w1x1_pending.frame != 0;
        g_w1x1_pending.active = 0;
        if (applied && ret == c->x[22] + 0x30) {
            if (ld_heap_i64(widget, g_ld_off.item_id) == item_id &&
                ld_heap_i64(widget, g_ld_off.item_screen) == screen_id) {
                ld_w1x1_rollback_frame(c);
                if (!ld_dart_is_ro_addr(widget) &&
                    ld_w1x1_geometry_matches(widget, target_x, target_y, target_sx, target_sy))
                    ld_w1x1_write_geometry(widget, cx, cy, old_sx, old_sy);
            }
        }
        g_w1x1_pending.frame = 0;
        if (!applied || ret == c->x[22] + 0x30) return;
    } else {
        void *copy_fn = is_maml ? g_w1x1_rt[LD_W1X1_MAML_WIDGET_COPY] : g_w1x1_rt[LD_W1X1_APP_WIDGET_COPY];
        if (!copy_fn || !g_w1x1_rt[LD_W1X1_UPDATE_ITEM_DATABASE]) return;
        ld_w1x1_write_geometry(widget, target_x, target_y, target_sx, target_sy);
        uint64_t a_copy[8] = { 0, widget, 0, 0, 0, 0, 0, 0 };
        uint64_t bundle = ld_dart_call_raw(c, copy_fn, a_copy, 0);
        if (!(bundle & 1) || bundle == c->x[22]) {
            ld_w1x1_write_geometry(widget, cx, cy, old_sx, old_sy);
            return;
        }
        uint64_t a_db[8] = { 0, widget, bundle, 0, 0, 0, 0, 0 };
        uint64_t ret = ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_UPDATE_ITEM_DATABASE], a_db, 0);
        if (ret == c->x[22] + 0x30) {
            ld_w1x1_write_geometry(widget, cx, cy, old_sx, old_sy);
            return;
        }
    }

    /* The Dart calls may return void or dispatch asynchronously. This checks
     * the live launcher model after dispatch, not durable SQLite completion. */
    if (ld_heap_i64(widget, g_ld_off.item_id) != item_id ||
        ld_heap_i64(widget, g_ld_off.item_screen) != screen_id ||
        !ld_w1x1_geometry_matches(widget, target_x, target_y, target_sx, target_sy)) return;
    if (is_expand)
        ld_w1x1_add_enlarged(ld_w1x1_pos_key(screen_id, target_x, target_y), (int32_t)cx, (int32_t)cy, item_id);
    else
        ld_w1x1_remove_enlarged(cur_key, item_id);

    /* Grid rebuilds may synchronously query the enlarged-widget gate. */
    if (cid != g_w1x1_app_widget_cid) {
        if (g_w1x1_rt[LD_W1X1_UPDATE_OCCUPIED_MARKS]) {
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
        if (g_w1x1_rt[LD_W1X1_REQUEST_UPDATE_GRID_CELLS]) {
            uint64_t a_req[8] = { 0, cl, 0, 0, 0, 0, 0, 0 };
            (void)ld_dart_call_raw(c, g_w1x1_rt[LD_W1X1_REQUEST_UPDATE_GRID_CELLS], a_req, 0);
        }
    }

    ld_blog("widget resize committed (%lld,%lld) -> (%lld,%lld) span %lldx%lld cid=0x%x type=%lld maml=%d",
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
    if (!(ctrl & 1u) || ctrl == c->x[22]) return 0;
    uintptr_t rx = ld_heap_pointer(c, ctrl, g_ld_off.rfc_widget_rx);
    uintptr_t widget = rx ? ld_heap_pointer(c, rx, 0x7) : 0;
    if (!widget || widget != g_w1x1_pending.widget) return 0;

    int64_t cx = g_w1x1_pending.cell_x;
    int64_t cy = g_w1x1_pending.cell_y;
    int64_t sx = g_w1x1_pending.span_x;
    int64_t sy = g_w1x1_pending.span_y;
    if (ld_dart_is_ro_addr(widget) || ld_dart_is_ro_addr(ctrl)) return 0;
    uint32_t cid = ld_dart_cid(ctrl);
    if (!cid) return 0;
    size_t offsets[4];
    uint32_t before[4], target[4];
    ld_w1x1_frame_offsets(offsets);
    ld_w1x1_frame_target(target);
    for (size_t i = 0; i < 4; ++i) {
        /* Snapshot all four fields before writing either object. Only Smis
         * may be restored across the Dart call without a GC write barrier. */
        if (!ld_read_heap(ctrl + offsets[i], &before[i], sizeof before[i]) || (before[i] & 1u))
            return 0;
    }

    g_w1x1_pending.frame = ctrl;
    g_w1x1_pending.frame_rx = rx;
    g_w1x1_pending.frame_cid = cid;
    memcpy(g_w1x1_pending.previous_frame, before, sizeof before);
    ld_w1x1_write_geometry(widget, cx, cy, sx, sy);
    for (size_t i = 0; i < 4; ++i)
        memcpy((void *)(ctrl + offsets[i]), &target[i], sizeof target[i]);
    g_w1x1_pending.active = 0;

    c->x[0] = c->x[22];
    return 1;
}
LD_DART_INTERCEPTOR(repl_w1x1_resize_needed, ld_w1x1_on_resize_needed, g_orig_w1x1_resize_needed)


#include "widget_1x1_scale_decode.h"
#include "widget_1x1_scale_hooks.h"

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

    /* Dynamically decode WorkspaceGetxController.widgetResizeFrameManager offset
     * (drifts across launcher builds, e.g. 0x1d7 on 8.01.03.1036 -> 0x1eb on .1383).
     * Fail closed if unresolved so enlarging an AppWidget never passes a wrong object. */
    g_w1x1_resize_mgr_off_ok = 0;
    {
        uintptr_t add_rt = (uintptr_t)g_w1x1_rt[LD_W1X1_ADD_RESIZE_FRAME];
        size_t pre_bytes = 0x400u;
        while (pre_bytes >= 0x40u) {
            if (add_rt >= pre_bytes && executable_range(add_rt - pre_bytes, pre_bytes)) {
                size_t mgr_off = 0;
                if (ld_dfo_decode_ws_ctrl_resize_mgr((const uint32_t *)(add_rt - pre_bytes),
                                                     pre_bytes / sizeof(uint32_t), &mgr_off)) {
                    g_ld_off.ws_ctrl_resize_mgr = mgr_off;
                    g_w1x1_resize_mgr_off_ok = 1;
                }
                break;
            }
            pre_bytes >>= 1;
        }
    }
    /* Dynamically refine ResizeFrameController.widgetRx and cellX/Y/spanX/Y offsets. */
    {
        uintptr_t rfc_rt = (uintptr_t)g_w1x1_rt[LD_W1X1_RESIZE_WIDGET_IF_NEEDED];
        size_t rfc_sz = (size_t)g_home_options.widget_resize_size[LD_W1X1_RESIZE_WIDGET_IF_NEEDED];
        size_t rx_off = 0;
        if (rfc_sz >= 32u &&
            ld_dfo_decode_rfc_widget_rx((const uint32_t *)rfc_rt, rfc_sz / sizeof(uint32_t), &rx_off)) {
            g_ld_off.rfc_widget_rx = rx_off;
        }
        uintptr_t com_rt = (uintptr_t)g_w1x1_rt[LD_W1X1_COMMIT_WIDGET_RESIZE];
        size_t com_sz = (size_t)g_home_options.widget_resize_size[LD_W1X1_COMMIT_WIDGET_RESIZE];
        const uint32_t *cw = (const uint32_t *)com_rt;
        size_t cn = com_sz / sizeof(uint32_t);
        for (size_t i = 0; i < cn; i++) {
            if ((cw[i] & 0xfc000000u) != 0x94000000u) continue;
            int32_t imm26 = (int32_t)(cw[i] & 0x03ffffffu);
            if (imm26 & (1 << 25)) imm26 |= ~0x03ffffff;
            int64_t delta = (int64_t)imm26 << 2;
            if (delta <= -0x2000 || delta >= 0x2000) continue;
            uintptr_t callee = (uintptr_t)((int64_t)(com_rt + i * sizeof(uint32_t)) + delta);
            size_t cell_offs[4] = {0};
            if (executable_range(callee, 0x800u) &&
                ld_dfo_decode_rfc_cell_offsets((const uint32_t *)callee, 0x800u / sizeof(uint32_t), cell_offs)) {
                g_ld_off.rfc_cell_x = cell_offs[0];
                g_ld_off.rfc_cell_y = cell_offs[1];
                g_ld_off.rfc_span_x = cell_offs[2];
                g_ld_off.rfc_span_y = cell_offs[3];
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
    ld_blog("OS4 widget 1x1<->2x2 menu installed=%d/8 mgr=%#zx(ok=%d) rfc=(rx=%#zx cell=%#zx)",
            ok, g_ld_off.ws_ctrl_resize_mgr, g_w1x1_resize_mgr_off_ok,
            g_ld_off.rfc_widget_rx, g_ld_off.rfc_cell_x);
}

#endif
