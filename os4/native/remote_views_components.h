#ifndef LD_REMOTE_VIEWS_COMPONENTS_H
#define LD_REMOTE_VIEWS_COMPONENTS_H

#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "dart_heap.h"
#include "dart_observer.h"

#define LD_REMOTE_VIEWS_FILE "/data/user_de/0/com.miui.home/files/liquiddock-remote-views.txt"
#define LD_REMOTE_HIDDEN_FILE "/data/user_de/0/com.miui.home/files/liquiddock-remote-hidden.conf"
#define LD_RV_MAX_SEEN 512
#define LD_RV_MAX_HIDDEN 256
#define LD_RV_MAX_ANON 256

#define LD_RV_KIND_VIEW  0
#define LD_RV_KIND_TEXT  1
#define LD_RV_KIND_IMAGE 2

#define LD_RV_FLAG_CLEAR_BG  1
#define LD_RV_FLAG_HIDE_VIEW 2
#define LD_RV_FLAG_WHITEN    4

/* Dart Smi encoding on 64-bit compressed-pointer isolate: value << 1 (bit 0 == 0).
 * View.INVISIBLE == 4 -> Smi 8.
 * ARGB 0xFFFFFFFF == (int32_t)-1 -> Smi(-1) == 0xFFFFFFFEu (sign-extended to -1,
 * whose low 32 bits are 0xFFFFFFFF: a=1, r=1, g=1, b=1; no heap alloc or GC barrier). */
#define LD_RV_SMI_INVISIBLE 8u
#define LD_RV_SMI_WHITE_ARGB 0xFFFFFFFEu

static void *g_orig_flutter_view_apply __attribute__((used));
static void *g_orig_flutter_view_bg __attribute__((used));
static void *g_orig_flutter_text_build __attribute__((used));
static void *g_orig_flutter_text_clock_build __attribute__((used));
static void *g_orig_flutter_image_build __attribute__((used));

struct ld_rv_entry {
    int64_t app_widget_id;
    int64_t view_id;
    int has_bg;
    int kind;
    int flags;
    int depth;
    double lp_w;
    double lp_h;
    double elev;
};

struct ld_rv_anon_entry {
    int64_t app_widget_id;
    int64_t unique_id;
    int kind;
    int64_t synth_id;
};

struct ld_rv_root_entry {
    int64_t app_widget_id;
    int64_t root_view_id;
    int64_t root_unique_id;
};

static pthread_mutex_t g_rv_lock = PTHREAD_MUTEX_INITIALIZER;
static struct ld_rv_entry g_rv_seen[LD_RV_MAX_SEEN];
static size_t g_rv_seen_count = 0;
static struct ld_rv_entry g_rv_hidden[LD_RV_MAX_HIDDEN];
static size_t g_rv_hidden_count = 0;
static struct ld_rv_anon_entry g_rv_anon[LD_RV_MAX_ANON];
static size_t g_rv_anon_count = 0;
static struct ld_rv_root_entry g_rv_roots[64];
static size_t g_rv_root_count = 0;
static time_t g_rv_hidden_mtime = 0;
static long g_rv_hidden_nsec = 0;
static int g_rv_log_reset = 0;
static size_t g_rv_props_app_widget_off = 0;
static size_t g_rv_props_unique_id_off = 0;
static size_t g_rv_props_view_id_off = 0;
static size_t g_rv_props_bg_override_off = 0;
static size_t g_rv_props_bg_default_off = 0;
static size_t g_rv_props_visibility_off = 0;
static size_t g_rv_props_parent_off = 0;
static size_t g_rv_props_lp_off = 0;
static size_t g_rv_props_elevation_off = 0;
static size_t g_rv_text_color_off = 0;
static size_t g_rv_text_csl_off = 0;
static size_t g_rv_img_color_off = 0;

static inline int64_t ld_rv_int(struct ld_dart_context *c, uintptr_t obj, size_t off) {
    if (!off) return 0;
    uint32_t word = ld_heap_u32(obj, off);
    if (!(word & 1)) return (int32_t)word / 2;
    uintptr_t ptr = ld_heap_pointer(c, obj, off);
    if (ptr && ((ld_heap_u32(ptr, (size_t)-1) >> 12) & 0xfffff) == 0x3d) {
        return ld_heap_i64(ptr, 7);
    }
    return 0;
}

static void ld_rv_reload_hidden_locked(void) {
    struct stat st;
    if (stat(LD_REMOTE_HIDDEN_FILE, &st) != 0) {
        g_rv_hidden_count = 0;
        g_rv_hidden_mtime = 0;
        g_rv_hidden_nsec = 0;
        return;
    }
    if (st.st_mtime == g_rv_hidden_mtime && st.st_mtim.tv_nsec == g_rv_hidden_nsec) {
        return;
    }
    g_rv_hidden_mtime = st.st_mtime;
    g_rv_hidden_nsec = st.st_mtim.tv_nsec;
    g_rv_hidden_count = 0;
    FILE *fp = fopen(LD_REMOTE_HIDDEN_FILE, "r");
    if (!fp) return;
    char line[128];
    while (fgets(line, sizeof line, fp) && g_rv_hidden_count < LD_RV_MAX_HIDDEN) {
        long long wid = 0, vid = 0;
        int flags = LD_RV_FLAG_CLEAR_BG;
        int n = sscanf(line, "%lld %lld %d", &wid, &vid, &flags);
        if (n >= 2 && wid > 0 && vid != 0) {
            if (n == 2) flags = LD_RV_FLAG_CLEAR_BG;
            g_rv_hidden[g_rv_hidden_count++] = (struct ld_rv_entry){
                .app_widget_id = (int64_t)wid,
                .view_id = (int64_t)vid,
                .has_bg = 1,
                .kind = LD_RV_KIND_VIEW,
                .flags = flags,
            };
        }
    }
    fclose(fp);
}

static void ld_rv_measure_meta(struct ld_dart_context *c, uintptr_t props,
                               int *depth_out, double *lp_w_out, double *lp_h_out, double *elev_out) {
    int depth = -1;
    double lp_w = 0.0, lp_h = 0.0, elev = 0.0;
    if (props && (props & 1) && props != c->x[22]) {
        if (g_rv_props_parent_off) {
            depth = 0;
            uintptr_t cur = props;
            for (int hop = 0; hop < 32; hop++) {
                uintptr_t par = ld_heap_pointer(c, cur, g_rv_props_parent_off);
                if (!par || par == cur) break;
                depth++;
                cur = par;
            }
        }
        uintptr_t lp = g_rv_props_lp_off ? ld_heap_pointer(c, props, g_rv_props_lp_off) : 0;
        if (lp) {
            double w = 0.0, h = 0.0;
            if (ld_read_heap(lp + 7, &w, sizeof w) && isfinite(w) && w >= -2.0 && w <= 10000.0) {
                lp_w = w;
            }
            if (ld_read_heap(lp + 15, &h, sizeof h) && isfinite(h) && h >= -2.0 && h <= 10000.0) {
                lp_h = h;
            }
        }
        if (g_rv_props_elevation_off) {
            uint32_t ew = ld_heap_u32(props, g_rv_props_elevation_off);
            if (!(ew & 1)) {
                elev = (double)((int32_t)ew / 2);
            } else {
                uintptr_t ep = ld_heap_pointer(c, props, g_rv_props_elevation_off);
                double ev = 0.0;
                if (ep && ld_read_heap(ep + 7, &ev, sizeof ev) && isfinite(ev) && ev >= -1000.0 && ev <= 1000.0) {
                    elev = ev;
                }
            }
        }
    }
    if (depth_out) *depth_out = depth;
    if (lp_w_out) *lp_w_out = lp_w;
    if (lp_h_out) *lp_h_out = lp_h;
    if (elev_out) *elev_out = elev;
}

static int ld_rv_record_and_lookup(int64_t app_widget_id, int64_t view_id, int has_bg, int kind,
                                   int depth, double lp_w, double lp_h, double elev) {
    int flags = 0;
    pthread_mutex_lock(&g_rv_lock);
    if (!g_rv_log_reset) {
        g_rv_log_reset = 1;
        FILE *fp = fopen(LD_REMOTE_VIEWS_FILE, "w");
        if (fp) fclose(fp);
    }
    int found = 0;
    int changed = 0;
    int out_has_bg = has_bg;
    int out_kind = kind;
    int out_depth = depth;
    double out_w = lp_w;
    double out_h = lp_h;
    double out_elev = elev;
    for (size_t i = 0; i < g_rv_seen_count; i++) {
        if (g_rv_seen[i].app_widget_id == app_widget_id && g_rv_seen[i].view_id == view_id) {
            found = 1;
            if (has_bg && !g_rv_seen[i].has_bg) {
                g_rv_seen[i].has_bg = 1;
                changed = 1;
            }
            if (kind > g_rv_seen[i].kind) {
                g_rv_seen[i].kind = kind;
                changed = 1;
            }
            if (depth >= 0 && g_rv_seen[i].depth < 0) {
                g_rv_seen[i].depth = depth;
                changed = 1;
            }
            if (lp_w != 0.0 && g_rv_seen[i].lp_w == 0.0) {
                g_rv_seen[i].lp_w = lp_w;
                changed = 1;
            }
            if (lp_h != 0.0 && g_rv_seen[i].lp_h == 0.0) {
                g_rv_seen[i].lp_h = lp_h;
                changed = 1;
            }
            if (elev != 0.0 && g_rv_seen[i].elev == 0.0) {
                g_rv_seen[i].elev = elev;
                changed = 1;
            }
            out_has_bg = g_rv_seen[i].has_bg;
            out_kind = g_rv_seen[i].kind;
            out_depth = g_rv_seen[i].depth;
            out_w = g_rv_seen[i].lp_w;
            out_h = g_rv_seen[i].lp_h;
            out_elev = g_rv_seen[i].elev;
            break;
        }
    }
    if (!found && g_rv_seen_count < LD_RV_MAX_SEEN) {
        g_rv_seen[g_rv_seen_count++] = (struct ld_rv_entry){
            .app_widget_id = app_widget_id,
            .view_id = view_id,
            .has_bg = has_bg,
            .kind = kind,
            .flags = 0,
            .depth = depth,
            .lp_w = lp_w,
            .lp_h = lp_h,
            .elev = elev,
        };
        changed = 1;
    }
    if (changed) {
        FILE *fp = fopen(LD_REMOTE_VIEWS_FILE, "a");
        if (fp) {
            fprintf(fp, "%lld\t%lld\t%d\t%d\t%d\t%.1f\t%.1f\t%.1f\n",
                    (long long)app_widget_id, (long long)view_id, out_has_bg, out_kind,
                    out_depth, out_w, out_h, out_elev);
            fclose(fp);
        }
    }
    ld_rv_reload_hidden_locked();
    for (size_t i = 0; i < g_rv_hidden_count; i++) {
        if (g_rv_hidden[i].app_widget_id == app_widget_id && g_rv_hidden[i].view_id == view_id) {
            flags |= g_rv_hidden[i].flags;
        }
    }
    pthread_mutex_unlock(&g_rv_lock);
    return flags;
}

static void ld_rv_apply_common(struct ld_dart_context *c, uintptr_t props, int flags) {
    if (!props || ld_dart_is_ro_addr(props)) return;
    if (flags & LD_RV_FLAG_CLEAR_BG) {
        uint32_t dart_null = (uint32_t)c->x[22];
        if (g_rv_props_bg_override_off) {
            memcpy((void *)(props + g_rv_props_bg_override_off), &dart_null, 4);
            if (g_rv_props_bg_override_off >= 8) {
                memcpy((void *)(props + g_rv_props_bg_override_off - 8), &dart_null, 4);
            }
        }
        if (g_rv_props_bg_default_off) {
            memcpy((void *)(props + g_rv_props_bg_default_off), &dart_null, 4);
        }
    }
    if ((flags & LD_RV_FLAG_HIDE_VIEW) && g_rv_props_visibility_off) {
        uint32_t smi_invisible = LD_RV_SMI_INVISIBLE;
        memcpy((void *)(props + g_rv_props_visibility_off), &smi_invisible, 4);
    }
}

/* Track each widget's first named view's uniqueId; if it changes on a later
 * updateAppWidget re-inflate, clear anonymous ordinals for that widget so
 * anonymous TextView/ImageView nodes keep stable -1001..-100N / -2001..-200N IDs. */
static void ld_rv_note_named_view(int64_t app_widget_id, int64_t view_id, int64_t unique_id) {
    if (app_widget_id <= 0 || view_id <= 0 || unique_id <= 0) return;
    pthread_mutex_lock(&g_rv_lock);
    for (size_t i = 0; i < g_rv_root_count; i++) {
        if (g_rv_roots[i].app_widget_id == app_widget_id) {
            if (g_rv_roots[i].root_view_id == view_id &&
                g_rv_roots[i].root_unique_id != unique_id) {
                g_rv_roots[i].root_unique_id = unique_id;
                size_t w = 0;
                for (size_t j = 0; j < g_rv_anon_count; j++) {
                    if (g_rv_anon[j].app_widget_id != app_widget_id) {
                        g_rv_anon[w++] = g_rv_anon[j];
                    }
                }
                g_rv_anon_count = w;
            }
            pthread_mutex_unlock(&g_rv_lock);
            return;
        }
    }
    if (g_rv_root_count < 64) {
        g_rv_roots[g_rv_root_count++] = (struct ld_rv_root_entry){
            .app_widget_id = app_widget_id,
            .root_view_id = view_id,
            .root_unique_id = unique_id,
        };
    }
    pthread_mutex_unlock(&g_rv_lock);
}

/* Assign or look up a deterministic negative synthetic view_id for anonymous
 * TextView/ImageView/background-View nodes (view_id == 0) using per-(appWidgetId, bucket)
 * inflate ordinal, deduplicated within a session by FlutterViewController.uniqueId. */
static int64_t ld_rv_resolve_anon_id(int64_t app_widget_id, int64_t unique_id, int kind, int create) {
    if (app_widget_id <= 0 || unique_id <= 0) return 0;
    int64_t result = 0;
    int bucket = (kind == LD_RV_KIND_VIEW) ? 3 : kind;
    pthread_mutex_lock(&g_rv_lock);
    for (size_t i = 0; i < g_rv_anon_count; i++) {
        if (g_rv_anon[i].app_widget_id == app_widget_id &&
            g_rv_anon[i].unique_id == unique_id) {
            result = g_rv_anon[i].synth_id;
            break;
        }
    }
    if (result == 0 && create && g_rv_anon_count < LD_RV_MAX_ANON) {
        int ordinal = 1;
        for (size_t i = 0; i < g_rv_anon_count; i++) {
            if (g_rv_anon[i].app_widget_id == app_widget_id && g_rv_anon[i].kind == bucket) {
                ordinal++;
            }
        }
        result = -((int64_t)bucket * 1000 + ordinal);
        g_rv_anon[g_rv_anon_count++] = (struct ld_rv_anon_entry){
            .app_widget_id = app_widget_id,
            .unique_id = unique_id,
            .kind = bucket,
            .synth_id = result,
        };
    }
    pthread_mutex_unlock(&g_rv_lock);
    return result;
}

static inline int ld_rv_has_bg(struct ld_dart_context *c, uintptr_t props) {
    if (!props) return 0;
    uintptr_t bg_override = g_rv_props_bg_override_off
        ? ld_heap_pointer(c, props, g_rv_props_bg_override_off) : 0;
    uintptr_t bg_default = g_rv_props_bg_default_off
        ? ld_heap_pointer(c, props, g_rv_props_bg_default_off) : 0;
    uint32_t bg_extra = g_rv_props_bg_override_off >= 8
        ? ld_heap_u32(props, g_rv_props_bg_override_off - 8) : 0;
    return (bg_override != 0 || bg_default != 0 ||
            (bg_extra != 0 && bg_extra != (uint32_t)c->x[22])) ? 1 : 0;
}

__attribute__((used)) static void ld_observe_flutter_view(struct ld_dart_context *c) {
    if (!c) return;
    uintptr_t view = c->x[1];
    if (!(view & 1) || view == c->x[22]) return;
    uintptr_t props = ld_heap_pointer(c, view, 0xb);
    if (!props) return;
    int64_t app_widget_id = ld_rv_int(c, props, g_rv_props_app_widget_off);
    int64_t view_id = ld_rv_int(c, props, g_rv_props_view_id_off);
    int64_t unique_id = ld_rv_int(c, props, g_rv_props_unique_id_off);
    if (app_widget_id <= 0) return;

    int has_bg = ld_rv_has_bg(c, props);
    if (view_id > 0) {
        ld_rv_note_named_view(app_widget_id, view_id, unique_id);
    } else {
        view_id = ld_rv_resolve_anon_id(app_widget_id, unique_id, LD_RV_KIND_VIEW, has_bg);
        if (view_id == 0) return;
    }

    int depth = -1;
    double lp_w = 0.0, lp_h = 0.0, elev = 0.0;
    ld_rv_measure_meta(c, props, &depth, &lp_w, &lp_h, &elev);
    int flags = ld_rv_record_and_lookup(app_widget_id, view_id, has_bg, LD_RV_KIND_VIEW,
                                        depth, lp_w, lp_h, elev);
    if (flags) {
        ld_rv_apply_common(c, props, flags);
    }
}

__attribute__((used)) static void ld_observe_flutter_text(struct ld_dart_context *c) {
    if (!c) return;
    uintptr_t state = c->x[1];
    if (!(state & 1) || state == c->x[22]) return;
    uintptr_t view = ld_heap_pointer(c, state, 0xb);
    if (!view) return;
    uintptr_t props = ld_heap_pointer(c, view, 0xb);
    uintptr_t text_ctrl = ld_heap_pointer(c, view, 0xf);
    uintptr_t id_obj = props ? props : text_ctrl;
    if (!id_obj) return;
    int64_t app_widget_id = ld_rv_int(c, id_obj, g_rv_props_app_widget_off);
    int64_t view_id = ld_rv_int(c, id_obj, g_rv_props_view_id_off);
    int64_t unique_id = ld_rv_int(c, id_obj, g_rv_props_unique_id_off);
    if (app_widget_id <= 0 && text_ctrl && text_ctrl != id_obj) {
        app_widget_id = ld_rv_int(c, text_ctrl, g_rv_props_app_widget_off);
        view_id = ld_rv_int(c, text_ctrl, g_rv_props_view_id_off);
        unique_id = ld_rv_int(c, text_ctrl, g_rv_props_unique_id_off);
    }
    if (app_widget_id <= 0) return;
    if (view_id == 0) {
        view_id = ld_rv_resolve_anon_id(app_widget_id, unique_id, LD_RV_KIND_TEXT, 1);
        if (view_id == 0) return;
    }

    int has_bg = ld_rv_has_bg(c, props);

    int depth = -1;
    double lp_w = 0.0, lp_h = 0.0, elev = 0.0;
    ld_rv_measure_meta(c, props, &depth, &lp_w, &lp_h, &elev);
    int flags = ld_rv_record_and_lookup(app_widget_id, view_id, has_bg, LD_RV_KIND_TEXT,
                                        depth, lp_w, lp_h, elev);
    if (!flags) return;
    ld_rv_apply_common(c, props, flags);
    if ((flags & LD_RV_FLAG_WHITEN) && !(flags & LD_RV_FLAG_HIDE_VIEW) &&
        text_ctrl && !ld_dart_is_ro_addr(text_ctrl)) {
        uint32_t smi_white = LD_RV_SMI_WHITE_ARGB;
        uint32_t dart_null = (uint32_t)c->x[22];
        if (g_rv_text_color_off) {
            memcpy((void *)(text_ctrl + g_rv_text_color_off), &smi_white, 4);
        }
        if (g_rv_text_csl_off) {
            memcpy((void *)(text_ctrl + g_rv_text_csl_off), &dart_null, 4);
        }
    }
}

__attribute__((used)) static void ld_observe_flutter_image(struct ld_dart_context *c) {
    if (!c) return;
    uintptr_t state = c->x[1];
    if (!(state & 1) || state == c->x[22]) return;
    uintptr_t view = ld_heap_pointer(c, state, 0xb);
    if (!view) return;
    uintptr_t props = ld_heap_pointer(c, view, 0xb);
    if (!props) return;
    int64_t app_widget_id = ld_rv_int(c, props, g_rv_props_app_widget_off);
    int64_t view_id = ld_rv_int(c, props, g_rv_props_view_id_off);
    if (app_widget_id <= 0) return;
    if (view_id == 0) {
        int64_t unique_id = ld_rv_int(c, props, g_rv_props_unique_id_off);
        view_id = ld_rv_resolve_anon_id(app_widget_id, unique_id, LD_RV_KIND_IMAGE, 1);
        if (view_id == 0) return;
    }

    int has_bg = ld_rv_has_bg(c, props);

    int depth = -1;
    double lp_w = 0.0, lp_h = 0.0, elev = 0.0;
    ld_rv_measure_meta(c, props, &depth, &lp_w, &lp_h, &elev);
    int flags = ld_rv_record_and_lookup(app_widget_id, view_id, has_bg, LD_RV_KIND_IMAGE,
                                        depth, lp_w, lp_h, elev);
    if (!flags) return;
    ld_rv_apply_common(c, props, flags);
    if ((flags & LD_RV_FLAG_WHITEN) && !(flags & LD_RV_FLAG_HIDE_VIEW) &&
        g_rv_img_color_off && !ld_dart_is_ro_addr(props)) {
        uint32_t smi_white = LD_RV_SMI_WHITE_ARGB;
        memcpy((void *)(props + g_rv_img_color_off), &smi_white, 4);
    }
}

LD_DART_OBSERVER(repl_flutter_view_apply, ld_observe_flutter_view, g_orig_flutter_view_apply)
LD_DART_OBSERVER(repl_flutter_view_bg, ld_observe_flutter_view, g_orig_flutter_view_bg)
LD_DART_OBSERVER(repl_flutter_text_build, ld_observe_flutter_text, g_orig_flutter_text_build)
LD_DART_OBSERVER(repl_flutter_text_clock_build, ld_observe_flutter_text, g_orig_flutter_text_clock_build)
LD_DART_OBSERVER(repl_flutter_image_build, ld_observe_flutter_image, g_orig_flutter_image_build)

#endif
