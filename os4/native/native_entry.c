#include "native_api.h"
#include "hook_page_pin.h"
#include "superellipse_blur.h"
#include "process_gate.h"
#include "sha256_region.h"

#include <android/log.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "LiquidDock4", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "LiquidDock4", __VA_ARGS__)

#include "bootlog.h"
#include "dart_field_offsets.h"
#include "grid_conf.h"
#include "layout_fingerprints.h"
#include "lib_base.h"
#include "pad_counts_wrapper.h"
#include "remote_views_components.h"
#include "rotation_fingerprint.h"
#include "layout_runtime_fingerprints.h"
#include "executable_range.h"
#include "aot_scanner.h"
#include "rust_symbol_resolver.h"
#include "home_options_fingerprints.h"
#include "home_geometry_fingerprints.h"
#include "dock_geometry_fingerprints.h"
#include "sync_trigger.h"
#include "screen_rotation.h"

#define LD_PRIMARY_CONF "/data/user/0/com.miui.home/files/liquiddock-native.conf"
#define LD_EARLY_CONF "/data/user_de/0/com.miui.home/files/liquiddock-native-early.conf"
#define LD_LAYOUT_MANAGED_MARKER \
    "/data/user_de/0/com.miui.home/files/liquiddock-layout-managed-v1"

static volatile int g_grid_cols;
static volatile int g_diag_logging; /* settings log switch for optional diagnostics */
static volatile int g_grid_rows;
static volatile int g_count_cols,g_count_rows;
static struct ld_grid_conf g_home_options;
#include "icon_sf_renderer.h"
/* Folder capture tracing reads the published native settings. */
#include "preview_lattice.h"
#include "preview_motion_native.h"
#include "glass_superellipse.h"
static double ld_ws_icon_ratio(int *out_pct);
#include "divider_paint.h"
static volatile unsigned g_pad_trace[5] __attribute__((used));
static volatile uintptr_t g_pad_pool __attribute__((used));
static void *g_orig_pad_counts;
static void *g_orig_orientation __attribute__((used));
static const struct native_api *g_api;
static bool g_installed;
static bool g_trace_started,g_profile_selected;
static pthread_mutex_t g_install_lock=PTHREAD_MUTEX_INITIALIZER;
static void *trace_thread(void *unused);
static int g_hook_pin_ok=1;
static void (*g_orig_rust_orientation)(void *);

#include "folder_grid.h"
#include "icon_glass.h"
#include "preview_diag.h"
#include "folder_size.h"
#include "maml_widget_materials.h"
#include "widget_resize.h"
#include "workstation.h"
/* The rotation provider is included before the helper implementation below. */
static void pin_installed_hook(uintptr_t site);
#include "phone_dock_glass.h"
#include "rotation_provider.h"
#include "widget_1x1_menu.h"

#define LD_BLOG_MAX_BYTES (512 * 1024)

static int ld_blog_open_capped(const char *path, const char *prev_path, mode_t mode,
                               off_t *bytes_out)
{
    struct stat st;
    if (stat(path, &st) == 0 && st.st_size >= LD_BLOG_MAX_BYTES) {
        (void)rename(path, prev_path);
    }
    int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, mode);
    if (fd >= 0 && fstat(fd, &st) == 0) {
        *bytes_out = st.st_size;
    } else {
        *bytes_out = 0;
    }
    return fd;
}

static void ld_blog_write_capped(int *fd, off_t *bytes, const char *path,
                                 const char *prev_path, mode_t mode,
                                 const char *line, size_t n)
{
    if (*fd < 0) return;
    if (*bytes + (off_t)n > LD_BLOG_MAX_BYTES) {
        close(*fd);
        (void)rename(path, prev_path);
        *fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, mode);
        *bytes = 0;
        if (*fd < 0) return;
    }
    ssize_t w = write(*fd, line, n);
    if (w > 0) *bytes += w;
}

void ld_blog(const char *fmt, ...)
{
    static pthread_mutex_t log_lock = PTHREAD_MUTEX_INITIALIZER;
    static int fd = -2;
    static int media_fd = -2;
    static off_t fd_bytes = 0;
    static off_t media_bytes = 0;
    static const char *const path = "/data/user_de/0/com.miui.home/files/liquiddock4-boot.log";
    static const char *const prev_path = "/data/user_de/0/com.miui.home/files/liquiddock4-boot.log.prev";
    static const char *const media_path = "/sdcard/Android/media/com.hellovoid.liquiddock/liquiddock4-boot.log";
    static const char *const media_prev = "/sdcard/Android/media/com.hellovoid.liquiddock/liquiddock4-boot.log.prev";

    char line[512];
    int n = 0;
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) == 0) {
        n += snprintf(line + n, sizeof line - n, "%ld.%03ld ",
                      (long)ts.tv_sec, (long)(ts.tv_nsec / 1000000));
    }
    if (n < (int)sizeof line - 2) {
        va_list ap;
        va_start(ap, fmt);
        int rem = (int)sizeof line - n - 2;
        int m = vsnprintf(line + n, (size_t)rem, fmt, ap);
        va_end(ap);
        if (m > 0) n += m;
    }
    if (n < 0) n = 0;
    if (n > (int)sizeof line - 2) n = (int)sizeof line - 2;
    line[n++] = '\n';

    pthread_mutex_lock(&log_lock);
    if (fd == -2) {
        mkdir("/data/user_de/0/com.miui.home/files", 0700);
        fd = ld_blog_open_capped(path, prev_path, 0600, &fd_bytes);
    }
    if (media_fd == -2) {
        mkdir("/sdcard/Android/media", 0775);
        mkdir("/sdcard/Android/media/com.hellovoid.liquiddock", 0775);
        media_fd = ld_blog_open_capped(media_path, media_prev, 0664, &media_bytes);
    }
    if (fd >= 0 || media_fd >= 0) {
        ld_blog_write_capped(&fd, &fd_bytes, path, prev_path, 0600, line, (size_t)n);
        ld_blog_write_capped(&media_fd, &media_bytes, media_path, media_prev, 0664, line, (size_t)n);
    }
    pthread_mutex_unlock(&log_lock);
}

/* Macro order is (columns, rows): the launcher's x0 receives the column count
 * and x2 the row count. Passing them inverted swapped landscape/portrait. */
LD_PAD_COUNTS_WRAPPER(repl_pad_rowcol_counts, g_count_cols, g_count_rows,
                     g_orig_pad_counts, g_pad_pool, g_pad_trace)
#include "layout_runtime.h"
#include "layout_profiles.h"
#include "layout_load.h"
#include "layout_save.h"
#include "frb_boundary_adapter.h"
#include "home_icons.h"
#include "home_margins.h"
#include "folder_layout_sync.h"
#include "folder_open_fix.h"
#include "folder_swipe_page.h"
#include "dock_icon_size.h"
#include "hook_reheal.h"
#include "safe_mode.h"
#include "home_indicator.h"
#include "home_widgets.h"
#include "dock_geometry.h"
#include "glass_gates.h"
#include "widget_dark_mode.h"
#include "glass_trace.h"
#include "prismal_glass.h"
#include "glass_filter.h"
#include "glass_filter_fingerprints.h"
#include "glass_filter_hook.h"
#include "preview_lattice_bridge.h"
#include "preview_render_owner.h"
#include "drawer_mask_ops.h"
#include "preview_initial_owner.h"
#include "preview_motion_ui.h"
#include "ws_glass_motion_ui.h"
#include "scroll_motion_cap.h"
#include "glass_scope.h"

static void ld_scroll_motion_engine_render_bridge(uintptr_t tree, uintptr_t root, uintptr_t lr) {
    if (!tree || (tree & 7u)) return;
    uintptr_t base=ld_glass_phone_motion_ready()
        ? __atomic_load_n(&g_ld_phone_motion_attested_base,__ATOMIC_ACQUIRE) : g_preview_motion_engine_base;
    uintptr_t ret=ld_glass_phone_motion_ready()?LD_PHONE_ENGINE_RENDER_RETURN_VA:0xf338c4u;
    if (base && lr == base + ret && g_tls_scroll_pending_valid) {
        uint8_t ui_state = g_tls_scroll_pending_state;
        uint8_t s = (ui_state == LD_SCROLL_UI_ACTIVE) ? 1u : 0u;
        g_tls_scroll_pending_valid = 0;
        g_tls_scroll_pending_state = 0;
        if (ui_state == LD_SCROLL_UI_ACTIVE) {
            ld_scroll_ramp_cancel();
            g_ld_scroll_ui_last_scale = ld_scroll_sampling_scale(ld_scroll_sampling_snapshot());
        } else if (ui_state == LD_SCROLL_UI_START_RAMP) {
            if (ld_rf_pump_ready() &&
                __atomic_load_n(&g_ld_scroll_motion_native_ready, __ATOMIC_ACQUIRE) &&
                __atomic_load_n(&g_ld_compose_scale_verified, __ATOMIC_ACQUIRE)) {
                uint64_t gp = ld_glass_sampling_snapshot();
                if (gp & LD_SAMPLING_OVERRIDE_ENABLED) {
                    (void)ld_scroll_ramp_arm_at(g_ld_scroll_ui_last_scale,
                                                ld_glass_sampling_target(gp),
                                                ld_rf_render_now());
                }
            }
        }
        int ok = ld_scroll_scene_store(tree, root, s);
        if (__atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED)) {
            static __thread int last_s = -1;
            static unsigned logs;
            if ((int)s != last_s && __atomic_fetch_add(&logs, 1u, __ATOMIC_RELAXED) < 16u) {
                last_s = (int)s;
                ld_blog("scroll cap engine_render store s=%u ok=%d tree=0x%lx root=0x%lx",
                        s, ok, (unsigned long)tree, (unsigned long)root);
            }
        }
    } else {
        if (g_tls_scroll_pending_valid && __atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED)) {
            static unsigned lr_logs;
            if (__atomic_fetch_add(&lr_logs, 1u, __ATOMIC_RELAXED) < 4u) {
                ld_blog("scroll cap engine_render lr mismatch off=0x%lx",
                        (unsigned long)(lr - g_preview_motion_engine_base));
            }
        }
        (void)ld_scroll_scene_store(tree, 0, 0);
    }
}
static int ld_scroll_motion_raster_enter_bridge(uintptr_t tree, uintptr_t root, uintptr_t lr) {
    int prev = g_tls_scroll_motion_active;
    int lookup = 0;
    int pending = 0;
    g_tls_scroll_motion_active = 0;
    uintptr_t base=ld_glass_phone_motion_ready()
        ? __atomic_load_n(&g_ld_phone_motion_attested_base,__ATOMIC_ACQUIRE) : g_preview_motion_engine_base;
    uintptr_t ret=ld_glass_phone_motion_ready()?LD_PHONE_SCOPED_RASTER_RETURN_VA:0xe381ecu;
    g_tls_scroll_pending_raster_valid=0;
    g_tls_scroll_pending_raster_active=0;
    if (base && lr == base + ret && tree && root) {
        uint8_t scrolling = 0;
        lookup = ld_scroll_scene_lookup(tree, root, &scrolling);
        pending = (lookup && scrolling) ? 1 : 0;
        g_tls_scroll_pending_raster_active = pending;
        g_tls_scroll_pending_raster_valid = 1;
    } else if (__atomic_load_n(&g_ld_scroll_scene_serial, __ATOMIC_RELAXED) > 0 &&
               __atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED)) {
        static unsigned rlr_logs;
        if (__atomic_fetch_add(&rlr_logs, 1u, __ATOMIC_RELAXED) < 4u) {
            ld_blog("scroll cap raster_enter lr mismatch off=0x%lx",
                    (unsigned long)(lr - g_preview_motion_engine_base));
        }
    }
    if (__atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED)) {
        static __thread int last_pending = -1;
        static unsigned rlogs;
        if (pending != last_pending &&
            __atomic_fetch_add(&rlogs, 1u, __ATOMIC_RELAXED) < 16u) {
            last_pending = pending;
            ld_blog("scroll cap raster_enter pending=%d lookup=%d tid=0x%lx tree=0x%lx root=0x%lx",
                    pending, lookup, (unsigned long)pthread_self(),
                    (unsigned long)tree, (unsigned long)root);
        }
    }
    return prev;
}
static void ld_scroll_motion_raster_exit_bridge(int prev) {
    /* Keep g_tls_scroll_pending_raster_{valid,active} intact across
     * ScopedFrame::Raster exit so SurfaceFrame::Submit -> RenderToTarget
     * consumes the one-shot handoff (cleared in ld_scroll_motion_root_enter_at
     * and reset on every ld_scroll_motion_raster_enter_bridge entry). */
    g_tls_scroll_motion_active = prev;
}
static void ld_scroll_ramp_from_rf_bridge(uint64_t epoch) {
    if (!epoch ||
        !ld_rf_pump_ready() ||
        !__atomic_load_n(&g_ld_scroll_motion_native_ready, __ATOMIC_ACQUIRE) ||
        !__atomic_load_n(&g_ld_compose_scale_verified, __ATOMIC_ACQUIRE) ||
        !atomic_load_explicit(&g_ld_rf_live, memory_order_acquire)) return;
    uint64_t gp = ld_glass_sampling_snapshot();
    if (!(gp & LD_SAMPLING_OVERRIDE_ENABLED)) return;
    uint64_t now_ns = ld_rf_render_now();
    (void)ld_scroll_ramp_arm_rf_epoch_at(epoch, ld_glass_sampling_target(gp), now_ns);
    if (ld_scroll_ramp_needs_frame_at(now_ns)) {
        ld_rf_ui_kick();
    }
}
static int ld_scroll_motion_root_enter_bridge(void *ctx) {
    uint64_t now_ns = ld_rf_render_now();
    int rf_live = atomic_load_explicit(&g_ld_rf_live, memory_order_acquire);
    int rf_flying = rf_live && ld_rf_flying_in_root();
    int rf_full = rf_live && ld_rf_flying_full_shared_in_root();
    if (rf_flying && !rf_full &&
        ld_rf_pump_ready() &&
        __atomic_load_n(&g_ld_scroll_motion_native_ready, __ATOMIC_ACQUIRE) &&
        __atomic_load_n(&g_ld_compose_scale_verified, __ATOMIC_ACQUIRE)) {
        uint64_t gp = ld_glass_sampling_snapshot();
        if (gp & LD_SAMPLING_OVERRIDE_ENABLED) {
            (void)ld_scroll_ramp_arm_rf_epoch_at(ld_rf_current_epoch_in_root(),
                                                 ld_glass_sampling_target(gp),
                                                 now_ns);
        }
    }
    return ld_scroll_motion_root_enter_at(ctx, now_ns, rf_full);
}
static int ld_scroll_motion_acq_before_bridge(void *canvas, void *filter, uintptr_t id,
                                              uintptr_t engaged, uint64_t sampling, void *tx_buf) {
    _Static_assert(sizeof(struct ld_scroll_motion_tx) <= 128u, "scroll_tx_buf too small");
    float cap = 1.0f;
    if (g_tls_scroll_motion_active == LD_SCROLL_MODE_SCROLL) {
        uint64_t sp = ld_scroll_sampling_snapshot();
        if (!ld_scroll_sampling_effective_cap(sampling, sp, &cap)) {
            if (__atomic_load_n(&g_diag_logging, __ATOMIC_RELAXED)) {
                static unsigned slogs;
                if (__atomic_fetch_add(&slogs, 1u, __ATOMIC_RELAXED) < 8u) {
                    ld_blog("scroll cap acq_bridge skip: eff=0 sampling=0x%llx sp=0x%llx",
                            (unsigned long long)sampling, (unsigned long long)sp);
                }
            }
            return 0;
        }
    } else if (g_tls_scroll_motion_active == LD_SCROLL_MODE_RAMP) {
        if (!(sampling & LD_SAMPLING_OVERRIDE_ENABLED)) return 0;
        float normal = ld_glass_sampling_target(sampling);
        cap = g_tls_scroll_motion_cap;
        if (!(cap > 0.251f && cap < normal - 0.001f)) return 0;
    } else if (g_tls_scroll_motion_active == LD_SCROLL_MODE_FINISHING) {
        if (!(sampling & LD_SAMPLING_OVERRIDE_ENABLED)) return 0;
        cap = 0.50f; /* placeholder; key_before_mode reuses existing record's scale_bits */
    } else {
        return 0;
    }
    struct ld_scroll_motion_tx *tx = (struct ld_scroll_motion_tx *)tx_buf;
    memset(tx, 0, sizeof *tx);
    return ld_scroll_motion_key_before_mode(canvas, filter, id, engaged, cap, tx,
                                            g_tls_scroll_motion_active);
}
static int ld_scroll_motion_acq_after_bridge(void *tx_buf, bool ok, const void *result) {
    return ld_scroll_motion_key_after((struct ld_scroll_motion_tx *)tx_buf, ok, result);
}
static int ld_scroll_motion_remove_install_bridge(const struct native_api *api,
                                                  const struct ld_hyper_engine_info *eng) {
    if (g_orig_scroll_cache_remove) return 1;
    if (!api || !api->hook || !eng || eng->elf_base != g_ld_drawer_parent_engine_base) return 0;
    int rc = api->hook((void *)(eng->elf_base + 0xd63cd0u),
                       (void *)ld_scroll_cache_remove_hook,
                       (void **)&g_orig_scroll_cache_remove);
    if (rc == 0 && g_orig_scroll_cache_remove) {
        g_ld_drawer_parent_remove = g_orig_scroll_cache_remove;
        ld_blog("scroll cap MiGlassCache::Remove hook installed");
        return 1;
    }
    ld_blog("scroll cap MiGlassCache::Remove hook failed rc=%d", rc);
    return 0;
}
static void ld_scroll_motion_wire_callbacks(void) {
    __atomic_store_n(&g_scroll_motion_publish_fn, ld_scroll_sampling_publish, __ATOMIC_RELEASE);
    __atomic_store_n(&g_scroll_motion_init_fn, ld_scroll_sampling_initialize, __ATOMIC_RELEASE);
    __atomic_store_n(&g_scroll_motion_compose_cap_fn, ld_scroll_motion_compose_cap, __ATOMIC_RELEASE);
    __atomic_store_n(&g_scroll_motion_remove_install_fn, ld_scroll_motion_remove_install_bridge, __ATOMIC_RELEASE);
    __atomic_store_n(&g_scroll_motion_acq_before_fn, ld_scroll_motion_acq_before_bridge, __ATOMIC_RELEASE);
    __atomic_store_n(&g_scroll_motion_acq_after_fn, ld_scroll_motion_acq_after_bridge, __ATOMIC_RELEASE);
    __atomic_store_n(&g_scroll_motion_shared_eligible_fn, ld_scroll_motion_shared_eligible, __ATOMIC_RELEASE);
    __atomic_store_n(&g_scroll_motion_shared_eligible_for_fn, ld_scroll_motion_shared_eligible_for, __ATOMIC_RELEASE);
    __atomic_store_n(&g_scroll_motion_root_enter_hook, ld_scroll_motion_root_enter_bridge, __ATOMIC_RELEASE);
    __atomic_store_n(&g_scroll_motion_root_exit_hook, ld_scroll_motion_root_exit, __ATOMIC_RELEASE);
    __atomic_store_n(&g_scroll_ramp_needs_frame_fn, ld_scroll_ramp_needs_frame_at, __ATOMIC_RELEASE);
    __atomic_store_n(&g_scroll_ramp_from_rf_fn, ld_scroll_ramp_from_rf_bridge, __ATOMIC_RELEASE);
}
/* Phone motion transport is independent of the tablet folder-preview and
 * SF-return rendering hooks. The attested signatures match, but their
 * function addresses and verified caller return PCs are different. */
static void (*g_phone_scroll_engine_render_orig)(void*,int64_t,uintptr_t*,float);
static int (*g_phone_scroll_raster_orig)(void*,const void*,bool,void*,int64_t);
static ld_rf_render_target_fn g_phone_scroll_target_orig;
static __thread unsigned g_phone_scroll_root_depth;

static void ld_phone_scroll_engine_render(void *engine,int64_t view,uintptr_t *unique_tree,float dpr) {
    uintptr_t lr=(uintptr_t)__builtin_return_address(0);
    if(ld_glass_phone_motion_ready()&&unique_tree) {
        uintptr_t tree=*unique_tree,root=0;
        if(tree&&!(tree&7u)) memcpy(&root,(const void*)tree,sizeof root);
        ld_scroll_motion_engine_render_bridge(tree,root,lr);
    }
    g_phone_scroll_engine_render_orig(engine,view,unique_tree,dpr);
#ifdef LD_ICON_SF_RENDERER_H
    ld_rf_set_dpr(dpr);
    void (*rf_render)(void *)=__atomic_load_n(&g_rf_engine_render_hook,__ATOMIC_ACQUIRE);
    if(rf_render&&engine) rf_render(engine);
#endif
}
static int ld_phone_scroll_raster(void *frame,const void *tree,bool ignore,void *damage,int64_t view) {
    if(!ld_glass_phone_motion_ready())
        return g_phone_scroll_raster_orig(frame,tree,ignore,damage,view);
    uintptr_t root=0,lr=(uintptr_t)__builtin_return_address(0);
    if(tree)memcpy(&root,tree,sizeof root);
    int prev=ld_scroll_motion_raster_enter_bridge((uintptr_t)tree,root,lr);
    int result=g_phone_scroll_raster_orig(frame,tree,ignore,damage,view);
    ld_scroll_motion_raster_exit_bridge(prev);
    return result;
}
static void ld_phone_scroll_target(void *ctx,void *target,void *list,
                                  struct ld_rf_hfa4 rect,unsigned flag,const float *matrix) {
    if(!ld_glass_phone_motion_ready()) {
        g_phone_scroll_target_orig(ctx,target,list,rect,flag,matrix);return;
    }
    uintptr_t lr=(uintptr_t)__builtin_return_address(0);
    uintptr_t base=__atomic_load_n(&g_ld_phone_motion_attested_base,__ATOMIC_ACQUIRE);
    int prev=g_tls_scroll_motion_active;
    int root=g_phone_scroll_root_depth++==0 && ld_phone_root_return(base,lr);
    if(root) {
        (void)ld_scroll_motion_root_enter(ctx);
    } else {
        /* Offscreen/nested render must not inherit an on-screen frame. */
        g_tls_scroll_motion_active=0;
    }
    g_phone_scroll_target_orig(ctx,target,list,rect,flag,matrix);
    --g_phone_scroll_root_depth;
    ld_scroll_motion_root_exit(prev);
}
static int ld_phone_scroll_ui_verified(const ld_lib_info *lib) {
    static const struct {uintptr_t va;size_t size;unsigned char sha[32];} aot[]={
        {0xa3a744u,0x70u,{0x75,0xc9,0xc5,0x03,0x1e,0xd3,0xfb,0xa5,0xd7,0x9d,0xa6,0x32,0x6b,0xc5,0xfd,0x9d,0xd8,0x4a,0x2f,0xbe,0x1e,0xa8,0x2d,0x57,0x46,0x99,0x79,0x20,0xf3,0xd6,0xbd,0xf3}},
        {0xa3a7b4u,0xa0u,{0xf2,0xa0,0xd9,0xe5,0x3a,0xb0,0x7a,0xa3,0x4c,0xf0,0xa7,0x0a,0x82,0xf4,0xc1,0x11,0x8a,0x57,0x51,0x95,0x31,0x8b,0x18,0xfe,0xca,0x4a,0xed,0x65,0xd1,0xde,0xbf,0x6a}},
        {0x100fc60u,0x64u,{0xfe,0x4c,0xba,0x95,0x98,0xfb,0xf5,0x28,0xfc,0xf7,0x5e,0x7b,0x6c,0x4f,0xf1,0x1b,0xfe,0x39,0x86,0x3a,0x1d,0xe3,0x58,0xb3,0x4c,0xd8,0xd7,0x34,0x5c,0xf9,0xd1,0xd7}},
        {0x980150u,0x218u,{0x5e,0x63,0x5a,0xe0,0x74,0x25,0x54,0xf6,0xb0,0xfa,0xce,0x8a,0x54,0xd3,0x5e,0xda,0xe4,0x8d,0x8f,0xe1,0xa3,0xa7,0xbc,0xfb,0x95,0x9b,0x53,0xe1,0x2b,0x51,0xe5,0x73}},
        {0x9824b0u,0xecu,{0x23,0x21,0xa2,0xb3,0x50,0x79,0xfd,0xfc,0x9f,0xd9,0x17,0xad,0xa3,0x60,0xb7,0x82,0x95,0xd0,0x55,0x29,0x5a,0xf7,0x09,0x09,0x3a,0xa9,0x38,0x8b,0x6f,0xb1,0xb8,0x88}},
        {0x985c0cu,0x134u,{0x23,0x7d,0x1e,0x90,0xad,0xe9,0x1f,0xc7,0x65,0x0a,0x4e,0xe5,0x84,0x5e,0xd0,0x97,0x89,0x76,0xc5,0xba,0x7d,0xae,0x96,0x22,0x0c,0xda,0x97,0xb2,0xfe,0x76,0x1d,0x2d}},
    };
    for(size_t i=0;i<sizeof aot/sizeof aot[0];++i)
        if(!ld_preview_diag_body(lib,aot[i].va,aot[i].size,aot[i].sha,NULL)) {
            ld_blog("phone scroll UI disabled: ABI mismatch +0x%lx",(unsigned long)aot[i].va);return 0;
        }
    return 1;
}
static int ld_phone_scroll_motion_install(const struct native_api *api,const ld_lib_info *lib) {
    static int attempted;
    if(attempted||!api||!api->hook) return 0;
    uintptr_t base=__atomic_load_n(&g_ld_phone_motion_attested_base,__ATOMIC_ACQUIRE);
    if(!base||!__atomic_load_n(&g_ld_glass_sampling_path_ready,__ATOMIC_ACQUIRE))return 0;
    attempted=1;
    if(!ld_phone_scroll_ui_verified(lib)||!ld_shared_scene_render_install(api,lib))return 0;
    struct {uintptr_t va;void *replacement;void **original;} hooks[]={
        {LD_PHONE_ENGINE_RENDER_VA,(void*)ld_phone_scroll_engine_render,(void**)&g_phone_scroll_engine_render_orig},
        {LD_PHONE_SCOPED_RASTER_VA,(void*)ld_phone_scroll_raster,(void**)&g_phone_scroll_raster_orig},
        {LD_PHONE_ROOT_RENDER_VA,(void*)ld_phone_scroll_target,(void**)&g_phone_scroll_target_orig},
        {LD_PHONE_REMOVE_VA,(void*)ld_scroll_cache_remove_hook,(void**)&g_orig_scroll_cache_remove},
    };
    for(size_t i=0;i<sizeof hooks/sizeof hooks[0];++i) {
        if(hooks[i].va==LD_PHONE_ROOT_RENDER_VA && ld_rf_root_hooks_ready()) continue;
        if(api->hook((void*)(base+hooks[i].va),hooks[i].replacement,hooks[i].original)!=0||!*hooks[i].original) {
            ld_blog("phone scroll install failed +0x%lx",(unsigned long)hooks[i].va);return 0;
        }
    }
    __atomic_store_n(&g_scroll_motion_ui_pre_hook,ld_scroll_motion_ui_pre,__ATOMIC_RELEASE);
    __atomic_store_n(&g_scroll_motion_ui_post_hook,ld_scroll_motion_ui_post,__ATOMIC_RELEASE);
    __atomic_store_n(&g_ld_scroll_motion_ui_ready,1,__ATOMIC_RELEASE);
    __atomic_store_n(&g_ld_scroll_motion_native_ready,1,__ATOMIC_RELEASE);
    __atomic_store_n(&g_ld_compose_sampling_capability,LD_SAMPLING_PHONE_MOTION,__ATOMIC_RELEASE);
    ld_blog("phone scroll sampling ready: isolated motion cache and attested UI/frame transport");
    return 1;
}
static void ld_scroll_motion_install_transport(const struct native_api *api, const ld_lib_info *lib) {
    if (__atomic_load_n(&g_ld_scroll_motion_native_ready, __ATOMIC_ACQUIRE)) return;
    if (!g_home_options.glass_enabled) return;
    if(ld_glass_phone_sampling_profile()) {
        (void)ld_phone_scroll_motion_install(api,lib);return;
    }
    if (!g_home_options.glass_icons) return;
    int shared_ready = __atomic_load_n(&g_glass_shared_scope_ready, __ATOMIC_ACQUIRE);
    if (!shared_ready) return;
    if (!g_orig_scroll_cache_remove && g_ld_drawer_parent_engine_base) {
        struct ld_hyper_engine_info eng;
        if (ld_hyper_engine_locate(&eng) && eng.elf_base == g_ld_drawer_parent_engine_base) {
            (void)ld_scroll_motion_remove_install_bridge(api, &eng);
        }
    }
    if (!g_orig_scroll_cache_remove) return;
    if (!ld_preview_motion_native_install(api, shared_ready)) return;
    if (!ld_shared_scene_render_install(api, lib)) return;
    __atomic_store_n(&g_scroll_motion_engine_render_hook, ld_scroll_motion_engine_render_bridge, __ATOMIC_RELEASE);
    __atomic_store_n(&g_scroll_motion_raster_enter_hook, ld_scroll_motion_raster_enter_bridge, __ATOMIC_RELEASE);
    __atomic_store_n(&g_scroll_motion_raster_exit_hook, ld_scroll_motion_raster_exit_bridge, __ATOMIC_RELEASE);
    __atomic_store_n(&g_scroll_motion_ui_pre_hook, ld_scroll_motion_ui_pre, __ATOMIC_RELEASE);
    __atomic_store_n(&g_scroll_motion_ui_post_hook, ld_scroll_motion_ui_post, __ATOMIC_RELEASE);
    __atomic_store_n(&g_ld_scroll_motion_ui_ready, 1, __ATOMIC_RELEASE);
    __atomic_store_n(&g_ld_scroll_motion_native_ready, 1, __ATOMIC_RELEASE);
    ld_blog("scroll motion cap ready: UI PageController -> LayerTree -> isolated cache");
}
static void *g_orig_home_pipeline __attribute__((used));
__attribute__((used)) static void ld_post_home_pipeline(struct ld_ws_ctx *ws)
{
    if (!ws) return;
    struct ld_dart_context ctx = {0};
    ctx.x[22] = ws->x[22]; ctx.x[26] = ws->x[26];
    ctx.x[27] = ws->x[27]; ctx.x[28] = ws->x[28];
    struct ld_dart_context *c = &ctx;
    uintptr_t grid = (uintptr_t)ws->ret_x0;
    if (!(grid & 1u) || grid == c->x[22]) return;
    uintptr_t variables = ld_heap_pointer(c, grid, g_ld_off.gc_variables);
    if (!variables || variables == c->x[22]) return;
    struct ld_home_baseline baseline={0};
    int direction=ld_grid_direction(c,grid);
    if(direction==0 || direction==1)
        ld_home_margins_note(variables,direction,(int)ld_heap_i64(grid,g_ld_off.gc_cols),(int)ld_heap_i64(grid,g_ld_off.gc_rows));
    uintptr_t icons=ld_heap_pointer(c,grid,g_ld_off.gc_icons);
    uint32_t layout=0;
    bool is_fs = (ld_read_heap(variables+g_ld_off.gv_layout_mode,&layout,4) && ld_is_fullscreen_layout(c, layout));
    if(g_count_cols>0 && direction>=0 && direction<=1 && icons
            && ld_heap_i64(grid,g_ld_off.gc_cols)==(direction?g_grid_cols:g_grid_rows)
            && ld_heap_i64(grid,g_ld_off.gc_rows)==(direction?g_grid_rows:g_grid_cols)
            && (is_fs || 1)
            && ld_read_heap(grid+g_ld_off.gc_cell_w,&baseline.cell_width,8)
            && ld_read_heap(grid+g_ld_off.gc_cell_h,&baseline.cell_height,8)
            && ld_read_heap(icons+g_ld_off.ic_icon_size,&baseline.icon_size,8)) {
        baseline.direction=direction; baseline.valid=1;
    }
    ld_apply_home_icons(c,grid);
    if(baseline.valid && ld_read_heap(grid+g_ld_off.gc_cell_w,&baseline.current_width,8)
            && ld_read_heap(grid+g_ld_off.gc_cell_h,&baseline.current_height,8)
            && ld_read_heap(icons+g_ld_off.ic_icon_size,&baseline.current_icon,8)) {
        for(size_t i=0;i<sizeof g_home_baseline/sizeof *g_home_baseline;i++) {
            if(!g_home_baseline[i].valid || (g_home_baseline[i].direction==direction
                    && !memcmp(&g_home_baseline[i],&baseline,6*sizeof(double)))) {
                g_home_baseline[i]=baseline; break;
            }
        }
    }
}
LD_WS_POST_OBSERVER(repl_home_pipeline,ld_post_home_pipeline,g_orig_home_pipeline)
#include "free_place_wrapper.h"
static void *g_orig_no_vacant __attribute__((used));
static volatile unsigned g_free_place_calls __attribute__((used));
LD_FREE_PLACE_WRAPPER(repl_free_place, g_count_cols, g_orig_no_vacant, g_free_place_calls)
static void *g_orig_widget_lattice __attribute__((used));
LD_WIDGET_LATTICE_WRAPPER(repl_widget_lattice, g_count_cols, g_orig_widget_lattice)

static void load_grid_config(void)
{
    struct ld_grid_conf conf={0};
    const char *source = LD_PRIMARY_CONF;
    int ok = ld_grid_conf_parse_file(LD_PRIMARY_CONF, &conf);
    /* The CE directory may exist before the module has published its primary
     * snapshot (for example, immediately after a Launcher restart). Always
     * fall back to the DE snapshot when the primary file is missing/invalid. */
    if (!ok) {
        ok = ld_grid_conf_parse_file(LD_EARLY_CONF, &conf);
        if (ok) source = LD_EARLY_CONF;
    }
    if (!ok) {
        g_grid_cols = 0;
        g_grid_rows = 0;
        LOGI("grid config rejected/missing; stock counts");
        ld_blog("grid config rejected/missing; stock counts");
        return;
    }

    g_grid_cols = conf.cols;
    g_grid_rows = conf.rows;
    g_home_options=conf;
    __atomic_store_n(&g_diag_logging, conf.debug_logging, __ATOMIC_RELAXED);
    LOGI("grid config %dx%d source=%s", conf.cols, conf.rows, source);
    ld_blog("grid config %dx%d source=%s", conf.cols, conf.rows, source);
    if (conf.cols > 0 && conf.rows > 0) {
        LOGI("grid DB repack skipped: orientation-aware layout is active");
        ld_blog("grid DB repack skipped: orientation-aware layout is active");
    }
}

static void pin_installed_hook(uintptr_t site) {
    uint8_t existing_state = LD_PIN_SITE_UNKNOWN;
    if (ld_get_hook_site_pin_state(site, &existing_state) && existing_state == LD_PIN_SITE_LOCKED) {
        return;
    }
    int pin_rc=ld_pin_code_pages_status(site,16);
    if(pin_rc==LD_PIN_FAILED) {
        g_hook_pin_ok=0; g_layout_hooks_ready=0;
        g_grid_cols=0; g_grid_rows=0; g_count_cols=0; g_count_rows=0;
        ld_blog("hook pin failed; custom grid and placement disabled");
    } else if (existing_state != LD_PIN_SITE_UNKNOWN) {
        ld_update_hook_site_pin(site, ld_pin_status_to_site_state(pin_rc));
    } else {
        ld_record_hook_site_full(site, NULL, 4u, ld_pin_status_to_site_state(pin_rc));
    }
    ld_blog("hook page pinned site=%llx ok=%d pin=%s errno=%d",
            (unsigned long long)site, pin_rc!=LD_PIN_FAILED,
            pin_rc==LD_PIN_LOCKED?"locked":(pin_rc==LD_PIN_UNLOCKED_ENOMEM?"enomem":"failed"),
            pin_rc==LD_PIN_LOCKED?0:errno);
}

#include "glass_install.h"
#include "widget_hooks_install.h"

/* The Rust pre-load transpose assumes the stock lattice and can index past
 * a three-column grid before Dart receives any DTOs. Our DTO planner handles
 * orientation and bounds; retain the original path unless the complete native
 * layout pipeline was installed successfully. Rust uses normal AAPCS64. */
static void repl_rust_orientation(void *grid) {
    if(g_layout_hooks_ready && g_grid_cols>0 && g_grid_rows>0) {
        ld_blog("vendor pre-load transpose delegated to DTO planner");
        return;
    }
    g_orig_rust_orientation(grid);
}
static int layout_dart_observers_ready(void) {
    return g_orig_pad_counts
        && g_page_fields.layout && g_hook_pin_ok && g_layout_mid_ready
        && g_orig_orientation && g_orig_filter_return && g_orig_load_items
        && g_orig_save_batch && g_orig_save_single && g_orig_delete_item
        && g_orig_process_screen && g_orig_widget_lattice && g_orig_no_vacant;
}
static void update_layout_ready(void) {
    /* GridConfig can be constructed before RustLib.init. Publish the Dart
     * lattice independently; keep Rust transpose/persistence gated separately. */
    int dart_ready=g_grid_cols>0 && g_grid_rows>0 && layout_dart_observers_ready();
    if(dart_ready && !g_profile_selected) {
        if(ld_layout_select_profile(LD_LAYOUT_FILE,g_grid_cols,g_grid_rows)) {
            (void)ld_layout_select_profile(LD_WS_LAYOUT_FILE,g_grid_cols,g_grid_rows);
            (void)ld_layout_select_profile(LD_WS_DESK_LAYOUT_FILE,g_grid_cols,g_grid_rows);
            g_profile_selected=true;
        } else {
            dart_ready=0; g_grid_cols=0; g_grid_rows=0;
            ld_blog("layout profile archive failed; custom grid disabled");
        }
    }
    g_layout_hooks_ready=dart_ready && g_orig_rust_orientation;
    __atomic_store_n(&g_count_rows,dart_ready?g_grid_rows:0,__ATOMIC_RELEASE);
    __atomic_store_n(&g_count_cols,dart_ready?g_grid_cols:0,__ATOMIC_RELEASE);
    ld_blog("complete layout pipeline ready=%d dart_grid_ready=%d frb_ready=%d",
            g_layout_hooks_ready,dart_ready,ld_frb_adapter_ready());
}

#include "icon_materials_install.h"
#include "madvise_guard.h"

/* This is called under the existing install lock, including after the engine
 * arrives. Its independent outcome explains missing native/parent events. */
static void ld_preview_diag_report_hooks(void)
{
    if (!__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)) return;
    unsigned mask= (!!g_home_options.glass_enabled) |
        ((!!g_home_options.soft_glass_enabled)<<1) |
        ((!!g_home_options.large_folder_glass)<<2) |
        ((!!g_glass_scope_installed)<<3) |
        ((g_orig_folder_light_gate!=NULL &&
          g_scope_folder_light_start==g_preview_diag_parent_site)<<4) |
        ((g_orig_unwrap_glass!=NULL)<<5) |
        ((g_orig_acquire_blur!=NULL)<<6) |
        ((g_ld_gse_orig_dhm!=NULL)<<7) |
        ((!!__atomic_load_n(&g_prismal_glass_active,__ATOMIC_ACQUIRE))<<8) |
        ((!!__atomic_load_n(&g_preview_diag_ready,__ATOMIC_ACQUIRE))<<9) |
        ((g_orig_preview_render_owner!=NULL)<<10);
    static unsigned prev=~0u,reports;
    if (mask==prev || reports>=8u) return;
    prev=mask;
    ++reports;
    LD_PREVIEW_RECORD("preview diag hook-status glass=%u soft=%u folder_glass=%u scope=%u light_gate_exact=%u unwrap=%u acquire=%u draw=%u prismal=%u child_observer=%u owner_observer=%u",
        (mask>>0)&1u,(mask>>1)&1u,(mask>>2)&1u,(mask>>3)&1u,(mask>>4)&1u,
        (mask>>5)&1u,(mask>>6)&1u,(mask>>7)&1u,(mask>>8)&1u,(mask>>9)&1u,(mask>>10)&1u);
}


/* Track the original verified process-screen body, not its patched prologue.
 * Accessed only while g_install_lock is held. */
static uintptr_t g_layout_process_target;

/* Non-null alone is not sufficient evidence of a successful API patch.
 * Preserve a returned trampoline for pass-through, but never publish custom
 * grid state after an inconsistent result or partial code modification. */
static bool layout_hook_uncertain(int rc, void *original, uintptr_t site,
                                  const uint32_t *words, size_t bytes)
{
    if (rc == 0 && original) return false;
    return rc == 0 || original || !executable_range(site, bytes) ||
           memcmp(words, (const void *)site, bytes) != 0;
}

static void install_layout_continuation(const struct native_api *api)
{
    static uintptr_t mid_site, resume_site;
    static uint32_t mid_words[5];
    static bool blocked;
    if (g_orig_process_mid || blocked || !g_orig_process_screen ||
        !g_layout_process_target || !g_hook_pin_ok) return;
    uintptr_t target = g_layout_process_target;
    if (!mid_site) {
        size_t t_lim = ld_executable_extent(target, 0x304u);
        for (size_t k = 0; ; k++) {
            size_t off;
            if (k == 0) {
                off = 0x218u;
            } else {
                off = 0x180u + (k - 1) * 4u;
                if (off > 0x300u) break;
                if (off == 0x218u) continue;
            }
            if (off + 4u > t_lim) continue;
            uint32_t w_prev = *(const uint32_t *)(target + off - 4u);
            uint32_t w_cbz = *(const uint32_t *)(target + off);
            if (w_prev == 0xb840b020u && (w_cbz & 0xff00001fu) == 0x34000000u) {
                int32_t imm19 = (int32_t)((w_cbz >> 5) & 0x7ffffu);
                if (imm19 & 0x40000) imm19 -= 0x80000;
                int64_t delta = (int64_t)imm19 << 2;
                if (delta >= 0x40 && delta <= 0x400) {
                    mid_site = target + off;
                    resume_site = (uintptr_t)((intptr_t)mid_site + delta);
                    break;
                }
            }
        }
        if (!mid_site || !resume_site || !executable_range(mid_site - 4u, sizeof mid_words) ||
            !executable_range(resume_site, 16u)) {
            mid_site = resume_site = 0;
            ld_blog("layout continuation verification failed near target=%p", (void *)target);
            return;
        }
        memcpy(mid_words, (const void *)(mid_site - 4u), sizeof mid_words);
    }
    /* A failed attempt must not be retried on altered instructions or a
     * success result that did not yield the expected trampoline. */
    if (!executable_range(mid_site - 4u, sizeof mid_words) ||
        !executable_range(resume_site, 16u) ||
        memcmp(mid_words, (const void *)(mid_site - 4u), sizeof mid_words)) {
        blocked = true;
        ld_blog("layout continuation retry rejected: target changed");
        return;
    }
    g_process_resume = resume_site;
    int result = api->hook((void *)mid_site, (void *)repl_process_mid, &g_orig_process_mid);
    g_layout_mid_ready = result == 0 && g_orig_process_mid != NULL;
    if (g_layout_mid_ready) pin_installed_hook(mid_site);
    else if (layout_hook_uncertain(result, g_orig_process_mid, mid_site - 4u,
                                   mid_words, sizeof mid_words)) {
        blocked = true;
        g_hook_pin_ok = 0;
    }
    ld_blog("layout continuation installed at %p (resume=%p) result=%d",
            (void *)mid_site, (void *)g_process_resume, result);
}

/* On an installation failure, retry only the same pristine site. Never
 * attempt a second patch after an uncertain/partial API result. */
struct ld_layout_hook_attempt {
    uintptr_t site;
    uint32_t words[4];
    bool blocked;
};

static int retry_layout_hook(const struct native_api *api, struct ld_layout_hook_attempt *attempt,
                             uintptr_t target, void *replacement, void **original)
{
    if (attempt->blocked || *original || !executable_range(target, sizeof attempt->words))
        return -1;
    if (attempt->site && (target != attempt->site ||
            memcmp(attempt->words, (const void *)target, sizeof attempt->words))) {
        attempt->blocked = true;
        ld_blog("layout observer retry rejected: target changed");
        return -1;
    }
    if (!attempt->site) {
        attempt->site = target;
        memcpy(attempt->words, (const void *)target, sizeof attempt->words);
    }
    int rc = api->hook((void *)target, replacement, original);
    if (rc == 0 && *original) attempt->blocked = true;
    else if (layout_hook_uncertain(rc, *original, target, attempt->words, sizeof attempt->words)) {
        attempt->blocked = true;
        g_hook_pin_ok = 0;
    }
    return rc;
}

static void install_layout_observers(const struct native_api *api, ld_lib_info *lib, bool strict)
{
    /* Observe active geometry; startup positions use the DTO load boundary. */
    static struct ld_layout_hook_attempt filter_attempt, orientation_attempt;
    int result;
    void *backup;
    uintptr_t filter = g_orig_filter_return ? 0 : ld_resolve_sym_or_aot(
        lib, g_home_options.layout_extra_targets_present,
        g_home_options.layout_extra_vaddr[0], g_home_options.layout_extra_size[0],
        LD_FILTER_VADDR, ld_filter_words,
        sizeof ld_filter_words / sizeof(uint32_t), "filter_grid");
    if (filter && !g_orig_filter_return) {
        uintptr_t fsite = 0;
        size_t fsz = (g_home_options.layout_extra_targets_present && g_home_options.layout_extra_size[0] >= 0x2c0u)
            ? g_home_options.layout_extra_size[0] : 0x400u;
        if (sizeof ld_filter_words / sizeof(uint32_t) >= (0x2a4u / 4u + 4u)) {
            const uint32_t *fpat = &ld_filter_words[0x2a4u / 4u];
            size_t f_lim = ld_executable_extent(filter, fsz);
            for (size_t off = 0; off + 16u <= f_lim; off += 4u) {
                if (ld_aot_match_words((const uint32_t *)(filter + off), fpat, 4u)) {
                    fsite = filter + off;
                    break;
                }
            }
        }
        if (fsite && executable_range(fsite, 16)) {
            result = retry_layout_hook(api, &filter_attempt, fsite, (void *)repl_filter_grid, &g_orig_filter_return);
            if (result == 0 && g_orig_filter_return) pin_installed_hook(fsite);
            ld_blog("read-only grid selection installed at %p result=%d", (void *)fsite, result);
        } else {
            ld_blog("read-only grid selection skipped: site pattern not found in %p", (void *)filter);
        }
    }
    struct { uintptr_t vaddr; const void *words; size_t size; void *replace; void **orig; } observers[] = {
        {LD_DELETE_ITEM_VADDR, ld_delete_item_words, sizeof ld_delete_item_words, (void *)repl_delete_item, &g_orig_delete_item},
        {LD_SAVE_BATCH_VADDR, ld_save_batch_words, sizeof ld_save_batch_words, (void *)repl_save_batch, &g_orig_save_batch},
        {LD_SAVE_SINGLE_VADDR, ld_save_single_words, sizeof ld_save_single_words, (void *)repl_save_single, &g_orig_save_single},
        {LD_LOAD_ITEMS_VADDR, ld_load_items_words, sizeof ld_load_items_words, (void *)repl_load_items, &g_orig_load_items},
        {LD_WIDGET_LATTICE_VADDR, ld_widget_lattice_words, sizeof ld_widget_lattice_words, (void *)repl_widget_lattice, &g_orig_widget_lattice},
        {LD_NO_VACANT_VADDR, ld_no_vacant_words, sizeof ld_no_vacant_words, (void *)repl_free_place, &g_orig_no_vacant},
        {LD_PROCESS_SCREEN_VADDR, ld_process_screen_words, sizeof ld_process_screen_words, (void *)repl_process_screen, &g_orig_process_screen},
    };
    const size_t n_obs = sizeof observers / sizeof *observers;
    static struct ld_layout_hook_attempt attempts[sizeof observers / sizeof *observers];
    uintptr_t obs_targets[sizeof observers / sizeof *observers] = {0};
    /* Phase 1: resolve all targets before patching any prologue so twin/shared scans see clean code. */
    for (size_t i = 0; i < n_obs; i++) {
        if (*observers[i].orig) continue;
        if (attempts[i].blocked) continue;
        uintptr_t target = 0;
        if (g_home_options.layout_targets_present &&
            (observers[i].vaddr == LD_DELETE_ITEM_VADDR || observers[i].vaddr == LD_SAVE_SINGLE_VADDR)) {
            size_t sym_idx = (observers[i].vaddr == LD_DELETE_ITEM_VADDR) ? 0 : 1;
            uintptr_t sym_rt = 0;
            size_t word_count = observers[i].size / sizeof(uint32_t);
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.layout_vaddr[sym_idx], &sym_rt) &&
                executable_range(sym_rt, observers[i].size) &&
                ld_aot_match_words((const uint32_t *)sym_rt, (const uint32_t *)observers[i].words, word_count)) {
                target = sym_rt;
                ld_blog("layout observer %lx resolved via symbol at %p (vaddr 0x%lx)",
                        (unsigned long)observers[i].vaddr, (void *)target,
                        (unsigned long)g_home_options.layout_vaddr[sym_idx]);
            }
        }
        if (!target && g_home_options.layout_extra_targets_present) {
            int extra_idx = -1;
            if (observers[i].vaddr == LD_SAVE_BATCH_VADDR) extra_idx = 1;
            else if (observers[i].vaddr == LD_LOAD_ITEMS_VADDR) extra_idx = 2;
            else if (observers[i].vaddr == LD_WIDGET_LATTICE_VADDR) extra_idx = 3;
            else if (observers[i].vaddr == LD_NO_VACANT_VADDR) extra_idx = 4;
            else if (observers[i].vaddr == LD_PROCESS_SCREEN_VADDR) extra_idx = 5;
            if (extra_idx == 3 || extra_idx == 4) {
                /* Leaf functions (isLegalXY / _usesNoVacantMode) have no stp x29,x30 prologue. */
                target = ld_resolve_sym_or_aot(
                    lib, 1, g_home_options.layout_extra_vaddr[extra_idx],
                    g_home_options.layout_extra_size[extra_idx],
                    observers[i].vaddr, (const uint32_t *)observers[i].words,
                    observers[i].size / sizeof(uint32_t), "layout extra");
            } else if (extra_idx >= 0) {
                target = ld_resolve_sym_prologue_or_aot(
                    lib, 1, g_home_options.layout_extra_vaddr[extra_idx],
                    g_home_options.layout_extra_size[extra_idx],
                    observers[i].vaddr, (const uint32_t *)observers[i].words,
                    observers[i].size / sizeof(uint32_t), "layout extra");
            }
        }
        if (!target) {
            target = ld_find_aot_pattern(lib, observers[i].vaddr,
                                         (const uint32_t *)observers[i].words,
                                         observers[i].size / sizeof(uint32_t));
        }
        if (!target) {
            ld_blog("layout observer %zu (%lx) not found/ambiguous; safely skipped",
                    i, (unsigned long)observers[i].vaddr);
            continue;
        }
        if (!executable_range(target, 16)) {
            ld_blog("layout observer %zu (%lx) not executable at %p; safely skipped",
                    i, (unsigned long)observers[i].vaddr, (void *)target);
            continue;
        }
        obs_targets[i] = target;
    }
    /* Phase 2: install hooks on all resolved targets. */
    for (size_t i = 0; i < n_obs; i++) {
        uintptr_t target = obs_targets[i];
        if (!target || *observers[i].orig) continue;
        result = retry_layout_hook(api, &attempts[i], target, observers[i].replace, observers[i].orig);
        if (result == 0 && *observers[i].orig) pin_installed_hook(target);
        ld_blog("layout observer %lx installed at %p result=%d", (unsigned long)observers[i].vaddr, (void *)target, result);
        if (observers[i].vaddr == LD_PROCESS_SCREEN_VADDR && result == 0 && g_orig_process_screen)
            g_layout_process_target = target;
    }
    install_layout_continuation(api);
    uintptr_t orientation = g_orig_orientation ? 0 : ld_resolve_sym_or_aot(
        lib, g_home_options.layout_extra_targets_present,
        g_home_options.layout_extra_vaddr[6], g_home_options.layout_extra_size[6],
        LD_ORIENTATION_VADDR, ld_orientation_words,
        sizeof ld_orientation_words / sizeof(uint32_t), "orientation");
    if (orientation && !g_orig_orientation && *(const uint32_t *)orientation == 0xa9bf79fdu) {
        backup = NULL;
        result = retry_layout_hook(api, &orientation_attempt, orientation, (void *)repl_orientation_observed, &backup);
        if (backup) g_orig_orientation = backup;
        if (result == 0 && backup) {
            pin_installed_hook(orientation);
            ld_blog("orientation layout transaction installed at %p safety=%d", (void *)orientation, strict);
        }
    }
}

#include "icon_sf_return_source.h"

static void install_grid_hook_unlocked(const struct native_api *api)
{
    if (!api || !api->hook) return;
    if (!g_real_hook) {
        g_real_hook = api->hook;
        g_guarded_api = *api;
        g_guarded_api.hook = ld_guarded_hook;
    }
    api = &g_guarded_api;
    ld_madvise_guard_install(api);
    bool strict=g_home_options.hook_safety_enabled;
    ld_aot_set_strict(strict);
    if(g_grid_cols>0 && g_grid_rows>0 && (!g_orig_rust_orientation || !ld_frb_adapter_ready())) {
        ld_lib_info rust; uintptr_t target=0; const char *source="none";
        if(ld_resolve_lib(ld_launcher_apk_substr(),"lib/arm64-v8a/libapp_launcher.so",&rust)) {
            ld_frb_adapter_init(api->hook, &rust, ld_launcher_apk_substr());
            if (!g_orig_rust_orientation) {
                static const char kRustOrientPath[] =
                    "12app_launcher8launcher4data23launcher_model_internal44check_database_data_orientation_when_loading";
                ld_rust_sym_result_t sym_res;
                if (ld_resolve_rust_symbol(&rust, ld_launcher_apk_substr(), kRustOrientPath, &sym_res)) {
                    if (ld_verify_rust_orientation_fn(&rust, &sym_res)) {
                        target = sym_res.runtime;
                        source = "sym+semantic";
                    } else {
                        ld_blog("Rust orientation symbol %p (size=%zu) failed semantic/strict check; disabling",
                                (void *)sym_res.vaddr, sym_res.size);
                    }
                } else {
                    ld_blog("Rust orientation symbol unavailable; disabling");
                }
                if(target && executable_range(target,16)) {
                    int result=api->hook((void *)target,(void *)repl_rust_orientation,(void **)&g_orig_rust_orientation);
                    if(result==0 && g_orig_rust_orientation) pin_installed_hook(target);
                    ld_blog("Rust pre-load orientation guard installed at %p via %s result=%d",
                            (void *)target, source, result);
                }
            }
        }
    }
    static ld_lib_info lib;
    if (!ld_resolve_lib(ld_launcher_apk_substr(), "lib/arm64-v8a/libapp.so", &lib)) {
        LOGI("libapp.so not mapped yet");
        return;
    }
    if (g_home_options.launcher_apk_path[0] != '\0' && lib.apk_path[0] != '\0' &&
        strcmp(g_home_options.launcher_apk_path, lib.apk_path) != 0) {
        static int stale_logged;
        if (!stale_logged) {
            stale_logged = 1;
            ld_blog("STALE symbol targets rejected: conf=%s live=%s (waiting for Os4ConfigSync)",
                    g_home_options.launcher_apk_path, lib.apk_path);
        }
        return;
    }
    /* Install first: decode shared Dart field offsets and install rotation provider. */
    ld_dart_offsets_decode(&lib, g_home_options.home_opt_targets_present,
                           g_home_options.home_opt_vaddr, g_home_options.home_opt_size,
                           g_home_options.layout_extra_targets_present,
                           g_home_options.layout_extra_vaddr, g_home_options.layout_extra_size,
                           g_home_options.widget_scale_targets_present,
                           g_home_options.widget_scale_vaddr, g_home_options.widget_scale_size);
    if (g_ld_off.grid_ctrl_global_off && !g_grid_ctrl_offset) {
        g_grid_ctrl_offset = g_ld_off.grid_ctrl_global_off;
    }
    ld_rotation_provider_install(api, &lib);
    ld_install_mirror_shortcut(api, &lib);
    /* Retry independent rendering/feature modules on every entry regardless of g_installed. */
    ld_preview_lattice_install(api,&lib);
    ld_preview_owner_install(api,&lib);
    ld_preview_initial_owner_install(api,&lib);
    if(g_home_options.glass_enabled&&g_home_options.glass_icons&&
       !__atomic_load_n(&g_prismal_drawer_replay_query,__ATOMIC_ACQUIRE)&&
       ld_drawer_mask_owner_install(api,&lib)){
        struct ld_hyper_engine_info drawer_eng;
        if(ld_hyper_engine_locate(&drawer_eng)&&ld_drawer_mask_ops_install(api,&drawer_eng)){
            __atomic_store_n(&g_drawer_mask_after_save,ld_prismal_drawer_after_save,__ATOMIC_RELEASE);
            __atomic_store_n(&g_drawer_mask_after_restore,ld_prismal_drawer_after_restore,__ATOMIC_RELEASE);
            __atomic_store_n(&g_prismal_drawer_replay_query,ld_drawer_mask_replay_active,__ATOMIC_RELEASE);
        }
    }
    ld_preview_diag_install(api,&lib);
    ld_folder_grid_install(api,&lib,g_home_options.folder_grid_cols,g_home_options.folder_grid_rows);
    ld_folder_size_install(api,&lib,&g_home_options);
    ld_install_icon_materials(api,&lib);
    ld_rf_install_source(api,&lib);
    ld_install_os4_glass_filter_and_scope(api,&lib);
    ld_widget_inventory_reset_once();
    (void)ld_maml_install(api);
    ld_install_os4_glass(api,&lib);
    ld_install_os4_widget_hooks(api,&lib);
    ld_install_os4_recents_blur(api,&lib);
    ld_widget_resize_install(api,&lib);
    ld_w1x1_menu_install(api,&lib);
    ld_ws_resolve_page_fields(&lib);
    ld_workstation_install(api,&lib);
    ld_ws_motion_ui_install(api,&lib);
    ld_dock_geometry_install_shared(api,&lib);
    ld_install_phone_dock_glass(api,&lib);
    int any_glass = g_home_options.glass_enabled || g_home_options.soft_glass_enabled;
    int se_on = any_glass && g_home_options.prismal.continuous_corners;
    ld_scroll_motion_wire_callbacks();
    ld_prismal_glass_install_ex(api, g_home_options.glass_enabled,
                                &g_home_options.prismal);
    int soft_corner_on = !g_home_options.glass_enabled && g_home_options.soft_glass_enabled &&
                         (g_home_options.large_folder_corner > 0.0 ||
                          g_home_options.large_folder_2x1_corner > 0.0 ||
                          g_home_options.prismal.widget_corner > 0.0 ||
                          g_home_options.prismal.small_folder_corner > 0.0);
    ld_soft_glass_se_install(api, !g_home_options.glass_enabled &&
                                  g_home_options.soft_glass_enabled &&
                                  g_home_options.prismal.continuous_corners);
    ld_soft_glass_corner_install(api, soft_corner_on);
    ld_prismal_publish_scoped_opts(&g_home_options.prismal, g_home_options.prismal_scopes);
    ld_prismal_set_large_folder_bg_offsets(
        g_home_options.large_folder_2x1_bg_offset_x, g_home_options.large_folder_2x1_bg_offset_y,
        g_home_options.large_folder_2x2_bg_offset_x, g_home_options.large_folder_2x2_bg_offset_y,
        g_home_options.large_folder_1x2_bg_offset_x, g_home_options.large_folder_1x2_bg_offset_y,
        g_home_options.large_folder_4x2_bg_offset_x, g_home_options.large_folder_4x2_bg_offset_y);
    ld_prismal_set_widget_bg_offsets(
        g_home_options.widget_2x2_bg_offset_x, g_home_options.widget_2x2_bg_offset_y,
        g_home_options.widget_4x2_bg_offset_x, g_home_options.widget_4x2_bg_offset_y,
        g_home_options.widget_4x4_bg_offset_x, g_home_options.widget_4x4_bg_offset_y);
    ld_superellipse_blur_install(se_on);
    ld_rf_renderer_install(api, g_home_options.glass_enabled && g_home_options.glass_icons);
    ld_glass_superellipse_install(api, se_on, g_home_options.glass_enabled && g_home_options.shortcut_popup_glass,
                                  (float)g_home_options.large_folder_corner,
                                  (float)g_home_options.large_folder_2x1_corner,
                                  (float)g_home_options.prismal.widget_corner,
                                  (float)g_home_options.prismal.small_folder_corner);
    ld_glass_filter_hook_install(api);
    if(!__atomic_load_n(&g_prismal_drawer_capture_ready,__ATOMIC_ACQUIRE)&&
       __atomic_load_n(&g_prismal_drawer_replay_query,__ATOMIC_ACQUIRE)&&
       g_ld_drawer_parent_engine_base&&__atomic_load_n(&g_drawer_cache_route_ready,__ATOMIC_ACQUIRE)&&
       g_orig_canvas_savelayer&&g_orig_compose_textures&&g_orig_acquire_blur&&
       __atomic_load_n(&g_ld_icon_rect_witness_base,__ATOMIC_ACQUIRE)&&ld_rf_root_hooks_ready()&&
       __atomic_load_n(&g_prismal_glass_active,__ATOMIC_ACQUIRE)){
        __atomic_store_n(&g_prismal_drawer_capture_ready,1,__ATOMIC_RELEASE);
        ld_blog("drawer parent capture ready: exact mask operation + root resolve");
    }
    ld_preview_diag_report_hooks();
    ld_he_release_debugdata_cache();
    ld_home_margins_install(api,&lib);
    ld_folder_layout_sync_install(api,&lib);
    ld_folder_open_fix_install(api,&lib);
    ld_folder_swipe_page_install(api,&lib);
    if(__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE)&&
       __atomic_load_n(&g_fsp_enabled,__ATOMIC_ACQUIRE)&&
       !__atomic_load_n(&g_preview_motion_enabled,__ATOMIC_ACQUIRE)&&
       ld_preview_motion_native_install(api,__atomic_load_n(&g_glass_shared_scope_ready,__ATOMIC_ACQUIRE))&&
       ld_preview_motion_ui_install(api,&lib)) {
        __atomic_store_n(&g_preview_motion_enabled,1,__ATOMIC_RELEASE);
        ld_blog("preview motion enabled: actual UI pose → submitted LayerTree → exact clone");
    }
    ld_scroll_motion_install_transport(api, &lib);
    ld_wdm_install(api, &lib, &g_home_options);
    ld_dock_icon_size_install(api,&lib);
    if (g_installed) {
        /* Count authority is installed, but an earlier pass may have missed
         * a required observer. Retry only the missing layout pieces. */
        if (g_grid_cols > 0 && g_grid_rows > 0 && g_hook_pin_ok &&
            !layout_dart_observers_ready())
            install_layout_observers(api, &lib, strict);
        update_layout_ready();
        return;
    }

    uintptr_t entry = ld_resolve_sym_or_aot(
        &lib, g_home_options.home_opt_targets_present,
        g_home_options.home_opt_vaddr[0], g_home_options.home_opt_size[0],
        LD_PAD_ROWCOL_VADDR, ld_pad_rowcol_words,
        sizeof ld_pad_rowcol_words / sizeof(uint32_t), "pad rowcol");
    if (!entry || !executable_range(entry, 16)) {
        LOGE("PadRowColHandler address unavailable or safety check failed");
        ld_blog("PadRowColHandler address unavailable or safety check failed");
        return;
    }

    if (!g_orig_home_pipeline) {
        uintptr_t pipe_fn = ld_resolve_sym_or_aot(
            &lib, g_home_options.home_opt_targets_present,
            g_home_options.home_opt_vaddr[1], g_home_options.home_opt_size[1],
            LD_HOME_PIPELINE_FUNCTION_OFFSET, ld_home_pipeline_words,
            sizeof ld_home_pipeline_words / sizeof(uint32_t), "home pipeline");
        if (pipe_fn) {
            /* Decode gc_variables offset from the last GridConfig store before return:
             *   ldur x0, [x29, #-simm9]; stur w0, [x1, #gc_variables]; mov x0, x1 */
            size_t pipe_lim = ld_executable_extent(pipe_fn, 0x408u);
            for (size_t off = 0; off < 0x400 && off + 12u <= pipe_lim; off += 4) {
                const uint32_t *p = (const uint32_t *)(pipe_fn + off);
                if ((p[0] & 0xffe00fffu) == 0xf84003a0u &&
                    (p[1] & 0xffe00fffu) == 0xb8000020u &&
                    p[2] == 0xaa0103e0u) {
                    int32_t v_s9 = (int32_t)((p[1] >> 12) & 0x1ffu);
                    if (!(v_s9 & 0x100) && v_s9 >= 0x70 && v_s9 <= 0xb0) {
                        g_ld_off.gc_variables = (size_t)v_s9;
                        break;
                    }
                }
            }
            if (executable_range(pipe_fn, 16u)) {
                int rc = api->hook((void *)pipe_fn, (void *)repl_home_pipeline, &g_orig_home_pipeline);
                if (rc == 0 && g_orig_home_pipeline) pin_installed_hook(pipe_fn);
                ld_blog("home pipeline prologue observer installed at %p (vars=0x%zx) result=%d",
                        (void *)pipe_fn, g_ld_off.gc_variables, rc);
            }
        }
    }

    if (!g_orig_home_widget) {
        uintptr_t hw_fn = ld_resolve_sym_or_aot(
            &lib, g_home_options.home_opt_targets_present,
            g_home_options.home_opt_vaddr[2], g_home_options.home_opt_size[2],
            LD_HOME_WIDGET_FUNCTION_OFFSET, ld_home_widget_words,
            sizeof ld_home_widget_words / sizeof(uint32_t), "home widget");
        if (hw_fn) {
        size_t hw_sz = (g_home_options.home_opt_targets_present && g_home_options.home_opt_size[2] >= 0x200u)
            ? g_home_options.home_opt_size[2] : 0x300u;
        uintptr_t hw_hook = 0, hw_alloc = 0;
        const size_t hw_words_n = sizeof ld_home_widget_words / sizeof(uint32_t);
        if (hw_words_n >= (0x4cu / 4u + 4u) && hw_words_n >= (0x1c4u / 4u + 4u)) {
            const uint32_t *hook_pat = &ld_home_widget_words[0x4cu / 4u];
            const uint32_t *alloc_pat = &ld_home_widget_words[0x1c4u / 4u];
            size_t hw_lim = ld_executable_extent(hw_fn, hw_sz);
            for (size_t off = 0; off + 16u <= hw_lim; off += 4u) {
                if (!hw_hook && ld_aot_match_words((const uint32_t *)(hw_fn + off), hook_pat, 4u))
                    hw_hook = hw_fn + off;
                if (!hw_alloc && ld_aot_match_words((const uint32_t *)(hw_fn + off), alloc_pat, 4u))
                    hw_alloc = hw_fn + off;
            }
        }
        /* Semantically decode DeviceConfig global offset from ldr x0, [x26, #0x78]; ldr x0, [x0, #uimm]
         * near hw_hook instead of indexing hw_w[0x54/4]. */
        if (hw_hook && executable_range(hw_hook, 0x40u)) {
            const uint32_t *w = (const uint32_t *)hw_hook;
            for (size_t i = 0; i + 1 < 16u; i++) {
                if (w[i] == 0xf9403f40u && (w[i + 1] & 0xffc003ffu) == 0xf9400000u) {
                    g_dev_config_offset = ((w[i + 1] >> 10) & 0xfffu) << 3;
                    ld_blog("home widget: dynamically decoded DeviceConfig offset=0x%lx", (unsigned long)g_dev_config_offset);
                    break;
                }
            }
        }
        if (hw_hook && hw_alloc) {
            int rc = api->hook((void *)hw_hook, (void *)repl_home_widget, &g_orig_home_widget);
            if (rc == 0 && g_orig_home_widget) {
                pin_installed_hook(hw_hook);
                g_home_widget_allocate = hw_alloc;
            }
            ld_blog("home widget observer installed at %p (alloc=%p) result=%d", (void *)hw_hook, (void *)hw_alloc, rc);
        } else {
            ld_blog("home widget observer skipped: site scan miss hook=%p alloc=%p", (void *)hw_hook, (void *)hw_alloc);
        }
        }
    }
    if (g_home_options.widget_geometry_targets_present &&
        g_home_options.widget_prevent_stretch_enabled &&
        !g_orig_home_widget_height && !g_orig_home_widget_content && !g_orig_home_widget_spec) {
        uintptr_t height_fn = 0, content_fn = 0, spec_fn = 0;
        uintptr_t height_site = 0, height_alloc = 0, content_site = 0, spec_site = 0;
        if (ld_vaddr_to_runtime(&lib, g_home_options.widget_geometry_vaddr[0], &height_fn) &&
                executable_range(height_fn, g_home_options.widget_geometry_size[0]) &&
                g_home_options.widget_geometry_size[0] >= 0x100u) {
            size_t hsz = g_home_options.widget_geometry_size[0];
            uintptr_t found_site = 0, found_alloc = 0;
            for (size_t off = 0x20; off + 16 <= hsz && off < 0x100; off += 4) {
                if (*(const uint32_t *)(height_fn + off) == 0xf81f83a0u) {
                    found_site = height_fn + off;
                    break;
                }
            }
            const uint32_t *insns = (const uint32_t *)height_fn;
            size_t count = hsz / sizeof(uint32_t);
            for (size_t idx = 0x20; idx + 6 <= count; idx++) {
                /* Match register-agnostic Dart Double allocation fast-path:
                 *   ldp  xRt1, xRt2, [x26, #0x60]
                 *   add  xRt1, xRt1, #0x10
                 *   cmp  xRt2, xRt1
                 * followed shortly by `stur d1, [xRt1, #7]`. */
                uint32_t w0 = insns[idx];
                if ((w0 & 0xffff83e0u) != 0xa9460340u) continue;
                uint32_t rt1 = w0 & 0x1fu;
                uint32_t rt2 = (w0 >> 10) & 0x1fu;
                if (rt1 == rt2 || rt1 >= 31u || rt2 >= 31u) continue;
                uint32_t expect_add = 0x91004000u | (rt1 << 5) | rt1;
                uint32_t expect_cmp = 0xeb00001fu | (rt1 << 16) | (rt2 << 5);
                if (insns[idx + 1] != expect_add || insns[idx + 2] != expect_cmp) continue;
                uint32_t expect_stur_d1 = 0xfc007001u | (rt1 << 5);
                int stores_d1 = 0;
                for (size_t k = 3; k < 14 && idx + k < count; k++) {
                    if (insns[idx + k] == expect_stur_d1) {
                        stores_d1 = 1;
                        break;
                    }
                }
                if (stores_d1) {
                    found_alloc = height_fn + idx * sizeof(uint32_t);
                    break;
                }
            }
            if (found_site && found_alloc) {
                height_site = found_site;
                height_alloc = found_alloc;
            }
        }
        if (ld_vaddr_to_runtime(&lib, g_home_options.widget_geometry_vaddr[1], &content_fn) &&
                executable_range(content_fn, g_home_options.widget_geometry_size[1])) {
            const uint32_t *insns = (const uint32_t *)content_fn;
            size_t count = g_home_options.widget_geometry_size[1] / sizeof(uint32_t);
            for (size_t i = 0; i + 4 <= count; i++) {
                /* ldur dRt1, [x29, #-0x38] ; stur dRt1, [xRn, #7]
                 * ldur dRt2, [x29, #-0x30] ; stur dRt2, [xRn, #0xf] */
                uint32_t w0 = insns[i], w1 = insns[i + 1], w2 = insns[i + 2], w3 = insns[i + 3];
                if ((w0 & 0xffffffe0u) != 0xfc5c83a0u) continue;
                uint32_t rt1 = w0 & 0x1fu;
                if ((w1 & 0xfffffc00u) != 0xfc007000u || (w1 & 0x1fu) != rt1) continue;
                uint32_t rn = (w1 >> 5) & 0x1fu;
                if ((w2 & 0xffffffe0u) != 0xfc5d03a0u) continue;
                uint32_t rt2 = w2 & 0x1fu;
                if (w3 != (0xfc00f000u | (rn << 5) | rt2)) continue;
                content_site = content_fn + i * sizeof(uint32_t);
                break;
            }
        }
        if (ld_vaddr_to_runtime(&lib, g_home_options.widget_geometry_vaddr[2], &spec_fn) &&
                executable_range(spec_fn, g_home_options.widget_geometry_size[2])) {
            const uint32_t *insns = (const uint32_t *)spec_fn;
            size_t count = g_home_options.widget_geometry_size[2] / sizeof(uint32_t);
            for (size_t i = 0; i + 8 <= count; i++) {
                /* ldur dRt1, [xRn, #0x2b] ; stur dRt1, [x29, #-0x38]
                 * ldur dRt2, [xRn, #0x33] ; stur dRt2, [x29, #-0x30] */
                uint32_t w0 = insns[i], w1 = insns[i + 1], w2 = insns[i + 2], w3 = insns[i + 3];
                if ((w0 & 0xfffffc00u) != 0xfc42b000u) continue;
                uint32_t rt1 = w0 & 0x1fu;
                uint32_t rn = (w0 >> 5) & 0x1fu;
                if (w1 != (0xfc1c83a0u | rt1)) continue;
                if ((w2 & 0xfffffc00u) != 0xfc433000u || ((w2 >> 5) & 0x1fu) != rn) continue;
                uint32_t rt2 = w2 & 0x1fu;
                if (w3 != (0xfc1d03a0u | rt2)) continue;
                spec_site = spec_fn + (i + 4u) * sizeof(uint32_t);
                break;
            }
        }
        if (content_site && spec_site) {
            int height_ok = height_site
                    ? api->hook((void *)height_site, (void *)repl_home_widget_height,
                                &g_orig_home_widget_height)
                    : -1;
            int content_ok = api->hook((void *)content_site, (void *)repl_home_widget_content,
                                       &g_orig_home_widget_content);
            int spec_ok = api->hook((void *)spec_site, (void *)repl_home_widget_spec,
                                    &g_orig_home_widget_spec);
            if (height_ok == 0 && g_orig_home_widget_height) {
                pin_installed_hook(height_site);
                g_home_widget_height_allocate = height_alloc;
            }
            if (content_ok == 0 && spec_ok == 0 &&
                    g_orig_home_widget_content && g_orig_home_widget_spec) {
                pin_installed_hook(content_site);
                pin_installed_hook(spec_site);
                g_home_widget_stretch_ready = 1;
            }
        }
        ld_blog("widget stretch ready=%d height=%p content=%p spec=%p", g_home_widget_stretch_ready,
                (void *)height_site, (void *)content_site, (void *)spec_site);
    }

    struct { uintptr_t start,site; const void *words; size_t size; void *replace; void **orig; } home_hooks[] = {
        {LD_GLASS_FILTER_START,LD_GLASS_FILTER_SITE,ld_glass_filter_words,sizeof ld_glass_filter_words,(void*)repl_glass_filter,&g_orig_glass_filter},
        {LD_DOCK_FUNCTION_SIZE_START,LD_DOCK_FUNCTION_SIZE_SITE,
            ld_dock_function_size_body,sizeof ld_dock_function_size_body,(void *)repl_dock_function_size,&g_orig_dock_function_size},
        {LD_DOCK_ICON_PADDING_START,LD_DOCK_ICON_PADDING_SITE,
            ld_dock_icon_padding_body,sizeof ld_dock_icon_padding_body,(void *)repl_dock_icon_padding,&g_orig_dock_icon_padding},
        {LD_DOCK_BOTTOM_START,LD_DOCK_BOTTOM_SITE,
            ld_dock_bottom_body,sizeof ld_dock_bottom_body,(void *)repl_dock_bottom,&g_orig_dock_bottom},
        /* _DockLightContentState._stableHeight is intentionally excluded: hooking it
         * makes the Workstation Floating Dock invisible until a popup menu rebuilds it. */
        {LD_DOCK_WINDOW_HEIGHT_START,LD_DOCK_WINDOW_HEIGHT_SITE,
            ld_dock_window_height_words,sizeof ld_dock_window_height_words,(void *)repl_dock_window_height,&g_orig_dock_window_height},
        {LD_DOCK_BACKGROUND_START,LD_DOCK_BACKGROUND_SITE,
            ld_dock_background_words,sizeof ld_dock_background_words,(void *)repl_dock_background,&g_orig_dock_background},
        {LD_DOCK_DIFF_BG_START,LD_DOCK_DIFF_BG_SITE,
            ld_dock_diff_bg_words,sizeof ld_dock_diff_bg_words,(void *)repl_dock_diff_bg,&g_orig_dock_diff_bg},
        {LD_DOCK_SPACING_START,LD_DOCK_SPACING_SITE,
            ld_dock_spacing_words,sizeof ld_dock_spacing_words,(void *)repl_dock_spacing,&g_orig_dock_spacing},
    };
    for(size_t i=0;i<sizeof home_hooks/sizeof *home_hooks;i++) {
        if(*home_hooks[i].orig) continue;
        if(home_hooks[i].size < 16) continue;
        /* Unconditionally skip duplicate mid-function Dock hooks whenever the
         * unified prologue hooks (ws_margin_bottom / dock_bg_sync) are active,
         * even if home_opt_targets_present == 0 (AOT fallback path). */
        if (i == 3 && g_orig_ws_margin_bottom) continue;
        if ((i == 5 || i == 6) && g_orig_dock_bg_sync) continue;
        uintptr_t fn = 0;
        if (i == 0 && g_home_options.glass_scope_targets_present) {
            fn = ld_resolve_sym_or_aot(
                &lib, 1, g_home_options.glass_scope_vaddr[4], g_home_options.glass_scope_size[4],
                home_hooks[i].start, (const uint32_t *)home_hooks[i].words,
                home_hooks[i].size / 4, "home_opt glass_v7");
        } else if (i == 3 && g_home_options.home_opt_targets_present) {
            fn = ld_resolve_sym_scan_or_aot(
                &lib, 1, g_home_options.home_opt_vaddr[5], g_home_options.home_opt_size[5], 0x100u,
                home_hooks[i].start, (const uint32_t *)home_hooks[i].words,
                home_hooks[i].size / 4, "home_opt margin_bottom");
        } else if (g_home_options.home_opt_targets_present &&
                   (i == 1 || i == 2 || i == 4 || i == 5 || i == 6 || i == 7)) {
            int opt_idx = (i == 1) ? 3 : (i == 2) ? 4 : (i == 4) ? 6 : (i == 5) ? 7 : (i == 6) ? 8 : 9;
            if (i == 1 && g_home_options.home_opt_vaddr[opt_idx]) {
                /* HotSeatsConstants2.calcScaledIconSize prologue may already be hooked by
                 * dock_icon_size.h; repl_dock_function_size hooks a mid-function site (+0x5c). */
                uintptr_t sym_rt = 0;
                if (ld_vaddr_to_runtime(&lib, (uintptr_t)g_home_options.home_opt_vaddr[opt_idx], &sym_rt) &&
                    executable_range(sym_rt, g_home_options.home_opt_size[opt_idx] >= 16u
                                             ? g_home_options.home_opt_size[opt_idx] : 16u)) {
                    fn = sym_rt;
                    ld_blog("home_opt[1] resolved via symbol at %p (vaddr 0x%lx)",
                            (void *)fn, (unsigned long)g_home_options.home_opt_vaddr[opt_idx]);
                }
            }
            if (!fn) {
                fn = ld_resolve_sym_prologue_or_aot(
                    &lib, 1, g_home_options.home_opt_vaddr[opt_idx], g_home_options.home_opt_size[opt_idx],
                    home_hooks[i].start, (const uint32_t *)home_hooks[i].words,
                    home_hooks[i].size / 4, "home_opt");
            }
        } else {
            fn = ld_find_aot_pattern(&lib, home_hooks[i].start,
                                     (const uint32_t *)home_hooks[i].words, home_hooks[i].size / 4);
        }
        if (!fn) continue;
        if (i == 4 || i == 7) {
            /* dockWindowHeight & _defaultIconSize use prologue post-observers (no mid-function site). */
            if (executable_range(fn, 16u)) {
                int rc = api->hook((void *)fn, home_hooks[i].replace, home_hooks[i].orig);
                if (rc == 0 && *home_hooks[i].orig) {
                    pin_installed_hook(fn);
                    ld_blog("home_opt[%zu] prologue observer installed at %p", i, (void *)fn);
                }
            }
            continue;
        }
        ld_install_dart_site_hook(api, fn, home_hooks[i].start, home_hooks[i].site,
                (const uint32_t *)home_hooks[i].words, home_hooks[i].size,
                home_hooks[i].replace, home_hooks[i].orig);
    }
    if(!g_grid_cols || !g_grid_rows || !g_hook_pin_ok) { update_layout_ready(); return; }
    uintptr_t pad_site = 0;
    size_t pad_sz = (g_home_options.home_opt_targets_present && g_home_options.home_opt_size[0] >= 0x90u)
        ? g_home_options.home_opt_size[0] : 0x180u;
    if (sizeof ld_pad_rowcol_words / sizeof(uint32_t) >= (0x80u / 4u + 4u)) {
        const uint32_t *pad_pat = &ld_pad_rowcol_words[0x80u / 4u];
        size_t pad_lim = ld_executable_extent(entry, pad_sz);
        for (size_t off = 0; off + 16u <= pad_lim; off += 4u) {
            if (ld_aot_match_words((const uint32_t *)(entry + off), pad_pat, 4u)) {
                pad_site = entry + off;
                break;
            }
        }
    }
    if (!pad_site) {
        ld_blog("PadRowColHandler hook skipped: site pattern not found in %p", (void *)entry);
        return;
    }
    void *site = (void *)pad_site;
    void *backup = NULL;
    static struct ld_layout_hook_attempt count_attempt;
    int result = retry_layout_hook(api, &count_attempt, (uintptr_t)site, (void *)repl_pad_rowcol_counts, &backup);
    if (result != 0 || !backup) {
        LOGE("PadRowColHandler hook failed result=%d backup=%p", result, backup);
        ld_blog("PadRowColHandler hook failed result=%d", result);
        if (backup) {
            g_orig_pad_counts = backup;
            g_installed = true;
        }
        update_layout_ready();
        return;
    }

    g_orig_pad_counts = backup;
    pin_installed_hook((uintptr_t)site);
    g_installed = true;
    LOGI("PadRowColHandler count authority installed");
    ld_blog("PadRowColHandler count authority installed");
    if (g_grid_cols > 0 && g_grid_rows > 0 && g_hook_pin_ok)
        install_layout_observers(api, &lib, strict);
    update_layout_ready();
}

#include "hook_status.h"

static void install_grid_hook(const struct native_api *api) {
    if (!api || !api->hook) return;
    pthread_mutex_lock(&g_install_lock);
    ld_aot_set_strict(g_home_options.hook_safety_enabled);
    /* The divider needs to work when it is the sole enabled feature, and
     * must already be hooked when the user switches it on at runtime.
     * Install its two protected observers ahead of nonessential AOT hooks,
     * before the process's small RLIMIT_MEMLOCK budget is exhausted. */
    ld_lib_info divider_lib = {0};
    int app_loaded = ld_resolve_lib(ld_launcher_apk_substr(), "lib/arm64-v8a/libapp.so", &divider_lib);
    if (app_loaded)
        ld_divider_paint_install(api, &divider_lib);
    if (((g_grid_cols > 0 && g_grid_rows > 0) || g_home_options.icon_size_enabled
            || g_home_options.big_folder_enabled || g_home_options.widget_1x1_to_2x2_enabled
            || g_home_options.folder_swipe_page_enabled || g_home_options.widget_force_dark_mode
            || g_home_options.folder_grid_cols > 0 || g_home_options.folder_grid_rows > 0
            || g_home_options.dock.enabled || g_home_options.ws.dock_custom
            || g_home_options.phone_dock_glass
            || g_home_options.dock_icon_size_percent != 100
            || g_home_options.ws_dock_icon_size_percent != 100
            || g_home_options.glass_enabled || g_home_options.soft_glass_enabled
            || g_home_options.prismal.continuous_corners
            || g_home_options.prismal.widget_corner > 0.0
            || g_home_options.widget_prevent_stretch_enabled
            || g_home_options.hide_mirror_shortcut
            || g_home_options.widget_overrides || g_home_options.recents_blur_percent != 100
            || g_home_options.allapps_blur_percent != 100
            || g_home_options.ws_allapps_blur_percent != 100
            || g_home_options.folder_blur_percent != 100
            || g_home_options.shortcut_blur_percent != 100
            || g_home_options.shortcut_popup_dark_mode
            || ld_hm_has_any_offsets()))
        install_grid_hook_unlocked(api);
    if (app_loaded) ld_write_hook_status();
    ld_rust_release_debugdata_cache();
    if((g_installed || g_os4_glass_installed || g_hm_cc_orig != NULL || g_pd_installed) && !g_trace_started) {
        pthread_t thread;
        if(pthread_create(&thread,NULL,trace_thread,NULL)==0) {
            pthread_detach(thread); g_trace_started=true;
        }
    }
    pthread_mutex_unlock(&g_install_lock);
}
static void on_library_loaded(const char *name, void *handle)
{
    (void)handle;
    if(name) {
        const char *base=strrchr(name,'/'); base=base?base+1:name;
        if(!strcmp(base,"libapp.so") || !strcmp(base,"libapp_launcher.so")) install_grid_hook(g_api);
        else if(!strcmp(base,"libhyper_os_flutter.so")) {
            pthread_mutex_lock(&g_install_lock);
            int se_on = (g_home_options.glass_enabled || g_home_options.soft_glass_enabled) && g_home_options.prismal.continuous_corners;
            ld_scroll_motion_wire_callbacks();
            ld_prismal_glass_install_ex(g_api, g_home_options.glass_enabled,
                                        &g_home_options.prismal);
            ld_prismal_publish_scoped_opts(&g_home_options.prismal, g_home_options.prismal_scopes);
            int soft_corner_on = !g_home_options.glass_enabled && g_home_options.soft_glass_enabled &&
                                 (g_home_options.large_folder_corner > 0.0 ||
                                  g_home_options.large_folder_2x1_corner > 0.0 ||
                                  g_home_options.prismal.widget_corner > 0.0 ||
                                  g_home_options.prismal.small_folder_corner > 0.0);
            ld_soft_glass_se_install(g_api, !g_home_options.glass_enabled &&
                                            g_home_options.soft_glass_enabled &&
                                            g_home_options.prismal.continuous_corners);
            ld_soft_glass_corner_install(g_api, soft_corner_on);
            ld_superellipse_blur_install(se_on);
            ld_rf_renderer_install(g_api, g_home_options.glass_enabled && g_home_options.glass_icons);
            ld_glass_superellipse_install(g_api, se_on, g_home_options.glass_enabled && g_home_options.shortcut_popup_glass,
                                          (float)g_home_options.large_folder_corner,
                                          (float)g_home_options.large_folder_2x1_corner,
                                          (float)g_home_options.prismal.widget_corner,
                                          (float)g_home_options.prismal.small_folder_corner);
            ld_glass_filter_hook_install(g_api);
            ld_preview_diag_report_hooks();
            ld_he_release_debugdata_cache();
            ld_write_hook_status(); /* engine may load after libapp; refresh capability */
            pthread_mutex_unlock(&g_install_lock);
        }
        else if(!strcmp(base,"librust_maml_sdk.so")) {
            pthread_mutex_lock(&g_install_lock);
            ld_widget_inventory_reset_once();
            ld_wdm_refresh_maml_range();
            (void)ld_maml_install(g_api);
            ld_wdm_install(g_api, NULL, &g_home_options);
            ld_write_hook_status();
            pthread_mutex_unlock(&g_install_lock);
        }
        else if(!strcmp(base,"libhyper_os_app_public.so")
                || !strcmp(base,"libhyper_os_resources_public.so")
                || !strcmp(base,"libresources_frb.so")) {
            pthread_mutex_lock(&g_install_lock);
            ld_wdm_refresh_maml_range();
            ld_wdm_install(g_api, NULL, &g_home_options);
            ld_write_hook_status();
            pthread_mutex_unlock(&g_install_lock);
        }
    }
}

/* Worker-only atomic snapshot: survives bootlog rollover and requires no
 * raster-thread filesystem I/O. Keep it small and replace, never append. */
static void ld_write_icon_shadow_diag(uint64_t *written){
    uint64_t now=__atomic_load_n(&g_icon_shadow_diag.generation,__ATOMIC_ACQUIRE);
    if(now==*written)return;
    char data[LD_ICON_SHADOW_DIAG_TEXT_MAX],tmp[192];uint64_t captured=0;
    struct timespec ts={0};(void)clock_gettime(CLOCK_MONOTONIC,&ts);
    uint64_t ms=(uint64_t)ts.tv_sec*1000u+(uint64_t)ts.tv_nsec/1000000u;
    size_t n=ld_icon_shadow_format(&g_icon_shadow_diag,data,sizeof data,(int)getpid(),ms,&captured);
    if(!n)return;
    const char *path="/sdcard/Android/media/com.hellovoid.liquiddock/liquiddock-icon-shadow-diagnostics.log";
    int k=snprintf(tmp,sizeof tmp,"%s.%d.tmp",path,(int)getpid());
    if(k<0||(size_t)k>=sizeof tmp)return;
    int fd=open(tmp,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC|O_NOFOLLOW,0664);
    if(fd<0)return;
    size_t done=0;
    while(done<n){ssize_t m=write(fd,data+done,n-done);if(m<0&&errno==EINTR)continue;if(m<=0)break;done+=(size_t)m;}
    int closed=close(fd);
    if(done==n&&!closed&&!rename(tmp,path))*written=captured;
    else unlink(tmp);
}

static void *trace_thread(void *unused)
{
    (void)unused;
    unsigned last_calls = 0, last_glass_calls = 0;
    unsigned last_pipeline[3]={0};
    int last_hm_state = __atomic_load_n(&g_hm_status, __ATOMIC_RELAXED);
    int last_hm_hit_seen = __atomic_load_n(&g_hm_context_hits, __ATOMIC_RELAXED) > 0 ? 1 : 0;
    unsigned last_hm_scopes = __atomic_load_n(&g_hm_scope_mask, __ATOMIC_RELAXED);
    unsigned last_hm_dirs = __atomic_load_n(&g_hm_dir_mask, __ATOMIC_RELAXED);
    unsigned idle_ticks = 0;
    uint64_t shadow_written=UINT64_MAX;
    for (;;) {
        int dirty = 0;
        int shadow_diag=__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED)&&
                        g_home_options.glass_enabled&&g_home_options.glass_icons;
        if(shadow_diag)ld_write_icon_shadow_diag(&shadow_written);
        int cur_hm_state = __atomic_load_n(&g_hm_status, __ATOMIC_RELAXED);
        int cur_hm_hit_seen = __atomic_load_n(&g_hm_context_hits, __ATOMIC_RELAXED) > 0 ? 1 : 0;
        unsigned cur_hm_scopes = __atomic_load_n(&g_hm_scope_mask, __ATOMIC_RELAXED);
        unsigned cur_hm_dirs = __atomic_load_n(&g_hm_dir_mask, __ATOMIC_RELAXED);
        if (cur_hm_state != last_hm_state || cur_hm_hit_seen != last_hm_hit_seen
                || cur_hm_scopes != last_hm_scopes || cur_hm_dirs != last_hm_dirs) {
            last_hm_state = cur_hm_state;
            last_hm_hit_seen = cur_hm_hit_seen;
            last_hm_scopes = cur_hm_scopes;
            last_hm_dirs = cur_hm_dirs;
            ld_write_hook_status();
            dirty = 1;
        }
        unsigned calls = __atomic_load_n(&g_pad_trace[0], __ATOMIC_RELAXED);
        if (calls != last_calls) {
            last_calls = calls;
            dirty = 1;
            int raw_rows = (int)__atomic_load_n(&g_pad_trace[1], __ATOMIC_RELAXED);
            int raw_cols = (int)__atomic_load_n(&g_pad_trace[2], __ATOMIC_RELAXED);
            int final_rows = (int)__atomic_load_n(&g_pad_trace[3], __ATOMIC_RELAXED);
            int final_cols = (int)__atomic_load_n(&g_pad_trace[4], __ATOMIC_RELAXED);
            LOGI("PadRowCol calls=%u raw=%dx%d final=%dx%d",
                 calls, raw_cols, raw_rows, final_cols, final_rows);
            ld_blog("PadRowCol calls=%u raw(cols=%d,rows=%d) final(cols=%d,rows=%d)",
                    calls, raw_cols, raw_rows, final_cols, final_rows);
        }
        unsigned gc=__atomic_load_n(&g_os4_glass_calls[0],__ATOMIC_RELAXED)
            + __atomic_load_n(&g_os4_glass_calls[1],__ATOMIC_RELAXED)
            + __atomic_load_n(&g_os4_glass_calls[2],__ATOMIC_RELAXED);
        if(last_glass_calls==0 && gc>0) {
            last_glass_calls=gc;
            dirty = 1;
            ld_blog("OS4 glass gate calls=%u",gc);
        }
        const char *labels[3]={"Dock.light","Dock.dark","ImageFilter.glass"};
        for(size_t i=0;i<3;i++) {
            if(!(g_os4_pipeline_mask & (1u<<i))) continue;
            unsigned now=__atomic_load_n(&g_os4_pipeline_counts[i],__ATOMIC_RELAXED);
            if(last_pipeline[i]==0 && now>0) {
                last_pipeline[i]=now;
                dirty = 1;
                ld_blog("OS4 glass pipeline %s calls=%u",labels[i],now);
            }
        }
        if (dirty) {
            idle_ticks = 0;
        } else {
            idle_ticks++;
        }
        if (idle_ticks < 6u) usleep(500000);
        else if (idle_ticks < 12u || shadow_diag) {sleep(2);if(idle_ticks>=12u)idle_ticks=12u;}
        else break;
    }
    return NULL;
}

__attribute__((visibility("default"), used))
on_library_loaded_t native_init(struct native_api *api)
{
    if (!os4_is_launcher_process()) return NULL;
    ld_blog("native_init enter pid=%d", (int)getpid());
    __atomic_store_n(&g_ld_conf_status_cb, ld_write_hook_status, __ATOMIC_RELEASE);
    ld_sm_start_watchdog();
    if (!api || api->version != 2 || !api->hook) {
        LOGE("unknown native injection ABI");
        return NULL;
    }
    /* 连续崩溃保护：安全模式下不装任何 hook，直接返回。 */
    if (ld_safe_mode_tick()) return NULL;

    g_real_hook = api->hook;
    g_guarded_api = *api;
    g_guarded_api.hook = ld_guarded_hook;
    g_api = &g_guarded_api;
    ld_madvise_guard_install(g_api);
    load_grid_config();
    ld_prepare_native_glass();
    pthread_mutex_lock(&g_install_lock);
    ld_scroll_motion_wire_callbacks();
    ld_prismal_glass_install_ex(g_api, g_home_options.glass_enabled,
                                &g_home_options.prismal);
    ld_prismal_publish_scoped_opts(&g_home_options.prismal, g_home_options.prismal_scopes);
    ld_soft_glass_se_install(g_api, !g_home_options.glass_enabled &&
                                    g_home_options.soft_glass_enabled &&
                                    g_home_options.prismal.continuous_corners);
    ld_soft_glass_corner_install(g_api, !g_home_options.glass_enabled &&
                                        g_home_options.soft_glass_enabled &&
                                        (g_home_options.large_folder_corner > 0.0 ||
                                         g_home_options.large_folder_2x1_corner > 0.0 ||
                                         g_home_options.prismal.widget_corner > 0.0 ||
                                         g_home_options.prismal.small_folder_corner > 0.0));
    pthread_mutex_unlock(&g_install_lock);
    install_grid_hook(g_api);
    return on_library_loaded;
}
