#include "native_api.h"
#include "hook_page_pin.h"
#include "superellipse_blur.h"
#include "glass_superellipse.h"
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
#include "folder_size.h"
#include "maml_widget_materials.h"
#include "widget_resize.h"
#include "workstation.h"
/* The rotation provider is included before the helper implementation below. */
static void pin_installed_hook(uintptr_t site);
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
#include "dock_icon_size.h"
#include "safe_mode.h"
#include "home_indicator.h"
#include "home_widgets.h"
#include "dock_geometry.h"
#include "glass_gates.h"
#include "glass_trace.h"
#include "prismal_glass.h"
#include "glass_filter.h"
#include "glass_filter_fingerprints.h"
#include "glass_filter_hook.h"
#include "glass_scope.h"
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
    g_diag_logging=conf.debug_logging;
    LOGI("grid config %dx%d source=%s", conf.cols, conf.rows, source);
    ld_blog("grid config %dx%d source=%s", conf.cols, conf.rows, source);
    if (conf.cols > 0 && conf.rows > 0) {
        LOGI("grid DB repack skipped: orientation-aware layout is active");
        ld_blog("grid DB repack skipped: orientation-aware layout is active");
    }
}

static void pin_installed_hook(uintptr_t site) {
    int pin_rc=ld_pin_code_pages_status(site,16);
    if(pin_rc==LD_PIN_FAILED) {
        g_hook_pin_ok=0; g_layout_hooks_ready=0;
        g_grid_cols=0; g_grid_rows=0; g_count_cols=0; g_count_rows=0;
        ld_blog("hook pin failed; custom grid and placement disabled");
    } else {
        ld_record_hook_site(site);
    }
    ld_blog("hook page pinned site=%llx ok=%d pin=%s errno=%d",
            (unsigned long long)site, pin_rc!=LD_PIN_FAILED,
            pin_rc==LD_PIN_LOCKED?"locked":(pin_rc==LD_PIN_UNLOCKED_ENOMEM?"enomem":"failed"),
            pin_rc==LD_PIN_LOCKED?0:errno);
}

static void ld_install_os4_recents_blur_one(const struct native_api *api,
        const ld_lib_info *lib, uint64_t v, uint64_t len, void *repl, void **orig,
        const char *label)
{
    uintptr_t target = 0;
    if (!ld_vaddr_to_runtime(lib, (uintptr_t)v, &target) ||
            !executable_range(target, (size_t)len) ||
            *(const uint32_t *)target != 0xa9bf79fdu) {
        ld_blog("OS4 Recents %s skipped: target invalid or prologue mismatch", label);
        return;
    }
    if (g_home_options.hook_safety_enabled) {
        char apk[256];
        uint8_t file_bytes[2048];
        bool match = false;
        if (len <= sizeof(file_bytes) && ld_apk_real_path(ld_launcher_apk_substr(), apk, sizeof apk)) {
            int fd = open(apk, O_RDONLY | O_CLOEXEC);
            if (fd >= 0) {
                for (uint16_t j = 0; j < lib->phnum; j++) {
                    uint64_t off, base, sz, mem;
                    if (!ld_phdr_load(lib, j, &off, &base, &sz, &mem)) continue;
                    if (v < base || v - base > sz || len > sz - (v - base)) continue;
                    uint64_t at = lib->entry_off + off + (v - base);
                    ssize_t rd = pread(fd, file_bytes, (size_t)len, (off_t)at);
                    if (rd == (ssize_t)len && memcmp((const void *)target, file_bytes, (size_t)len) == 0) {
                        match = true;
                    }
                    break;
                }
                close(fd);
            }
        }
        if (!match) {
            ld_blog("OS4 Recents %s skipped: strict ELF body mismatch", label);
            return;
        }
    }
    int rc = api->hook((void *)target, repl, orig);
    if (rc == 0 && *orig && ld_pin_code_pages_soft(target, 16)) {
        g_recents_blur_installed = true;
        ld_blog("OS4 Recents %s installed: percent=%u", label,
                (unsigned)__atomic_load_n(&g_os4_recents_blur_percent, __ATOMIC_RELAXED));
    } else {
        ld_blog("OS4 Recents %s install failed rc=%d backup=%d", label, rc, *orig != NULL);
    }
}

static void ld_install_os4_recents_blur(const struct native_api *api, const ld_lib_info *lib)
{
    if (g_recents_blur_installed || g_recents_blur_attempted) return;
    g_recents_blur_attempted = true;
    int r_pct = g_home_options.recents_blur_percent;
    if (r_pct < 0 || r_pct > 100) r_pct = 100;
    int a_pct = g_home_options.allapps_blur_percent;
    if (a_pct < 0 || a_pct > 100) a_pct = 100;
    int wa_pct = g_home_options.ws_allapps_blur_percent;
    if (wa_pct < 0 || wa_pct > 100) wa_pct = 100;
    int f_pct = g_home_options.folder_blur_percent;
    if (f_pct < 0 || f_pct > 100) f_pct = 100;
    int s_pct = g_home_options.shortcut_blur_percent;
    if (s_pct < 0 || s_pct > 100) s_pct = 100;
    __atomic_store_n(&g_os4_recents_blur_percent, (uint32_t)r_pct, __ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_allapps_blur_percent, (uint32_t)a_pct, __ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_ws_allapps_blur_percent, (uint32_t)wa_pct, __ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_folder_blur_percent, (uint32_t)f_pct, __ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_shortcut_blur_percent, (uint32_t)s_pct, __ATOMIC_RELEASE);
    if (g_home_options.recents_blur_target_present && g_home_options.recents_blur_target_count > 0) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.recents_blur_vaddr[0], g_home_options.recents_blur_size[0],
                (void *)repl_os4_recents_blur_radius, &g_orig_recents_blur_radius, "blur gate");
        if (g_home_options.recents_blur_target_count >= 2) {
            ld_install_os4_recents_blur_one(api, lib,
                    g_home_options.recents_blur_vaddr[1], g_home_options.recents_blur_size[1],
                    (void *)repl_os4_recents_home_hold, &g_orig_recents_home_hold, "home-hold gate");
        }
    }
    if (g_home_options.allapps_blur_vaddr) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.allapps_blur_vaddr, g_home_options.allapps_blur_size,
                (void *)repl_os4_allapps_blur_radius, &g_orig_allapps_blur_radius, "allapps blur gate");
    }
    if (g_home_options.ws_allapps_blur_target_count >= 1) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.ws_allapps_blur_vaddr[0], g_home_options.ws_allapps_blur_size[0],
                (void *)repl_os4_ws_allapps_blur_build, &g_orig_ws_allapps_blur_build, "ws allapps blur gate");
    }
    if (g_home_options.ws_allapps_blur_target_count >= 2) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.ws_allapps_blur_vaddr[1], g_home_options.ws_allapps_blur_size[1],
                (void *)repl_os4_ws_allapps_fast_blur, &g_orig_ws_allapps_fast_blur, "ws allapps fast blur gate");
    }
    if (g_home_options.ws_allapps_blur_target_count >= 3) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.ws_allapps_blur_vaddr[2], g_home_options.ws_allapps_blur_size[2],
                (void *)repl_os4_ws_fast_blur, &g_orig_ws_fast_blur, "ws fast blur gate");
    }
    if (g_home_options.folder_blur_vaddr) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.folder_blur_vaddr, g_home_options.folder_blur_size,
                (void *)repl_os4_folder_blur_radius, &g_orig_folder_blur_radius, "folder blur gate");
    }
    if (g_home_options.shortcut_blur_target_count >= 1) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.shortcut_blur_vaddr[0], g_home_options.shortcut_blur_size[0],
                (void *)repl_os4_shortcut_blur_params, &g_orig_shortcut_blur_params, "shortcut params blur gate");
    }
    if (g_home_options.shortcut_blur_target_count >= 2) {
        ld_install_os4_recents_blur_one(api, lib,
                g_home_options.shortcut_blur_vaddr[1], g_home_options.shortcut_blur_size[1],
                (void *)repl_os4_shortcut_blur_radius, &g_orig_shortcut_blur_radius, "shortcut radius blur gate");
    }
}

/* Direct Dart AOT gates, resolved by name from the installed Launcher ELF. */
static void ld_install_os4_glass(const struct native_api *api,const ld_lib_info *lib)
{
    if(g_os4_glass_installed || g_os4_glass_attempted) return;
    if(!g_home_options.glass_targets_present) {
        ld_blog("OS4 glass gate unavailable: glass_targets not published; requesting auto-sync");
        ld_request_os4_sync_async();
        return;
    }
    g_os4_glass_attempted=true;
    const char *symbols[3]={
        "BlurUtilities.isGlassMaterialSupported",
        "BlurUtilities.isHyperMaterialSupported",
        "BlurUtilities.isMaterialDisabled",
    };
    const char *render_symbols[9]={
        "BlurUtilities.isBlurSupported",
        "BlurUtilities.isMamlBlurSupported",
        "BlurUtilities.isAnyMaterialActive",
        "BlurUtilities.isWidgetMaterialActive",
        "BlurUtilities.isThreeLayerBlurSupported",
        "BlurUtilities.isFolderBlurSupported",
        "WidgetMaterialUtils.isGlassOs4SupportedSync",
        "GlassPressHighlightWidget.isSupported",
        "_HyperMaterialWidgetState._computeEffective",
    };
    void *replacements[3]={
        (void *)repl_os4_glass_supported,
        (void *)repl_os4_hyper_supported,
        (void *)repl_os4_material_enabled,
    };
    void *render_replacements[9]={
        (void *)repl_os4_blur_supported,
        (void *)repl_os4_maml_blur_supported,
        (void *)repl_os4_any_material_active,
        (void *)repl_os4_widget_material_active,
        (void *)repl_os4_three_layer_blur_supported,
        (void *)repl_os4_folder_blur_supported,
        (void *)repl_os4_widget_glass_supported,
        (void *)repl_os4_press_light_supported,
        (void *)repl_os4_hyper_material_effective,
    };
    uintptr_t targets[3]={0};
    uintptr_t render_targets[9]={0};
    bool render_ready[9]={0};
    uintptr_t pipeline[4]={0};
    bool pipeline_verified[4]={0};
    uintptr_t passblur_target=0;
    bool passblur_ready=false;
    bool strict=g_home_options.hook_safety_enabled;
    char path[256];
    struct stat st={0};
    void *mapping=MAP_FAILED;
    const unsigned char *apk=NULL;
    int ready=1;
    if(strict) {
        if(!ld_apk_real_path(ld_launcher_apk_substr(),path,sizeof path)) {
            ld_blog("OS4 glass safety check unavailable: APK path"); return;
        }
        int fd=open(path,O_RDONLY|O_CLOEXEC);
        if(fd<0) { ld_blog("OS4 glass safety check unavailable: APK read"); return; }
        if(fstat(fd,&st)==0 && st.st_size>0 && st.st_size<128*1024*1024)
            mapping=mmap(NULL,(size_t)st.st_size,PROT_READ,MAP_PRIVATE,fd,0);
        close(fd);
        if(mapping==MAP_FAILED) { ld_blog("OS4 glass safety check unavailable: mmap"); return; }
        apk=mapping;
        ready=lib->entry_off<(size_t)st.st_size;
    }
    for(size_t i=0;i<3 && ready;i++) {
        uint64_t vaddr=g_home_options.glass_vaddr[i];
        uint64_t len=g_home_options.glass_size[i];
        if(!ld_vaddr_to_runtime(lib,(uintptr_t)vaddr,&targets[i])
                || !executable_range(targets[i],(size_t)len)) {
            ld_blog("OS4 glass gate unavailable: target %s unmapped at %llx",
                    symbols[i],(unsigned long long)vaddr);
            ready=0; break;
        }
        /* Verify target function prologue; in strict mode compare to APK bytes. */
        int found = (*(const uint32_t *)targets[i] == 0xa9bf79fdu);
        if(strict) {
            found=0;
            for(uint16_t k=0;k<lib->phnum;k++) {
                uint64_t po,pv,pfs,pms;
                if(!ld_phdr_load(lib,k,&po,&pv,&pfs,&pms)) continue;
                if(vaddr<pv || vaddr-pv>pfs || len>pfs-(vaddr-pv)) continue;
                uint64_t off=lib->entry_off+po+(vaddr-pv);
                if(off>(uint64_t)st.st_size || len>(uint64_t)st.st_size-off) continue;
                if(memcmp((const void *)targets[i],apk+off,(size_t)len)==0
                        && *(const uint32_t *)targets[i]==0xa9bf79fdu) found=1;
                break;
            }
        }
        if(!found) {
            ld_blog("OS4 glass gate unavailable: function %s changed",symbols[i]);
            ready=0;
        }
    }
    if(ready && g_home_options.render_targets_present) {
        for(size_t i=0;i<9;i++) {
            uint64_t v=g_home_options.render_vaddr[i];
            uint64_t len=g_home_options.render_size[i];
            if(!ld_vaddr_to_runtime(lib,(uintptr_t)v,&render_targets[i])
                    || !executable_range(render_targets[i],(size_t)len)) {
                ld_blog("OS4 render gate skipped: %s unmapped at %llx",
                        render_symbols[i],(unsigned long long)v);
                continue;
            }
            render_ready[i] = (*(const uint32_t *)render_targets[i] == 0xa9bf79fdu);
            if(strict) {
                for(uint16_t j=0;j<lib->phnum;j++) {
                    uint64_t off,base,sz,mem;
                    if(!ld_phdr_load(lib,j,&off,&base,&sz,&mem)) continue;
                    if(v<base || v-base>sz || len>sz-(v-base)) continue;
                    uint64_t at=lib->entry_off+off+(v-base);
                    if(at<=(uint64_t)st.st_size && len<=(uint64_t)st.st_size-at) {
                        render_ready[i]=!memcmp((const void *)render_targets[i],apk+at,(size_t)len)
                            && *(const uint32_t *)render_targets[i]==0xa9bf79fdu;
                    }
                    break;
                }
            }
            if(!render_ready[i]) ld_blog("OS4 render gate skipped: %s body mismatch",render_symbols[i]);
        }
    } else if(ready) {
        ld_blog("OS4 extended render gates unavailable: render_targets was not published");
    }
    if(ready && g_home_options.passblur_target_present
            ) {
        uint64_t v=g_home_options.passblur_vaddr;
        uint64_t len=g_home_options.passblur_size;
        if(ld_vaddr_to_runtime(lib,(uintptr_t)v,&passblur_target)
                && executable_range(passblur_target,(size_t)len)) {
            passblur_ready = (*(const uint32_t *)passblur_target == 0xa9bf79fdu);
            if(strict) {
                for(uint16_t j=0;j<lib->phnum;j++) {
                    uint64_t off,base,sz,mem;
                    if(!ld_phdr_load(lib,j,&off,&base,&sz,&mem)) continue;
                    if(v<base || v-base>sz || len>sz-(v-base)) continue;
                    uint64_t at=lib->entry_off+off+(v-base);
                    if(at<=(uint64_t)st.st_size && len<=(uint64_t)st.st_size-at) {
                        passblur_ready=!memcmp((const void *)passblur_target,apk+at,(size_t)len)
                            && *(const uint32_t *)passblur_target==0xa9bf79fdu;
                    }
                    break;
                }
            }
            if(!passblur_ready) ld_blog("OS4 PassBlur gate skipped: target body mismatch");
        } else {
            ld_blog("OS4 PassBlur gate skipped: target unmapped at %llx",(unsigned long long)v);
        }
    } else if(ready) {
        ld_blog("OS4 PassBlur gate unavailable: passblur_target was not published");
    }
    if(ready && g_home_options.glass_observers_present) {
        for(size_t i=0;i<4;i++) {
            uint64_t v=g_home_options.glass_obs_vaddr[i];
            uint64_t len=g_home_options.glass_obs_size[i];
            if(!ld_vaddr_to_runtime(lib,(uintptr_t)v,&pipeline[i])
                    || !executable_range(pipeline[i],(size_t)len)) continue;
            if(!strict) {
                pipeline_verified[i] = (*(const uint32_t *)pipeline[i] == 0xa9bf79fdu);
                continue;
            }
            for(uint16_t j=0;j<lib->phnum;j++) {
                uint64_t off,base,sz,mem;
                if(!ld_phdr_load(lib,j,&off,&base,&sz,&mem)) continue;
                if(v<base || v-base>sz || len>sz-(v-base)) continue;
                uint64_t at=lib->entry_off+off+(v-base);
                if(at>(uint64_t)st.st_size || len>(uint64_t)st.st_size-at) continue;
                pipeline_verified[i]=!strict ||
                    (!memcmp((const void *)pipeline[i],apk+at,(size_t)len)
                    && *(const uint32_t *)pipeline[i]==0xa9bf79fdu);
                break;
            }
        }
    }
    if(mapping!=MAP_FAILED) munmap(mapping,(size_t)st.st_size);
    if(!ready) {
        ld_request_os4_sync_async();
        return;
    }
    for(size_t i=0;i<3;i++) {
        int rc=api->hook((void *)targets[i],replacements[i],&g_os4_glass_original[i]);
        if(rc!=0 || !g_os4_glass_original[i]
                || !ld_pin_code_pages_soft(targets[i],16)) {
            /* Any previously installed hooks still tail-call the original. */
            ld_blog("OS4 glass gate unavailable: hook/pin %zu rc=%d",i,rc);
            return;
        }
    }
    int any_glass_on = g_home_options.glass_enabled || g_home_options.soft_glass_enabled;
    __atomic_store_n(&g_os4_glass_override,
            any_glass_on ? 1u : 0u,__ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_widget_glass_override,
            (any_glass_on && g_home_options.glass_widgets) ? 1u : 0u,
            __ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_large_folder_glass_override,
            (any_glass_on && g_home_options.large_folder_glass) ? 1u : 0u,
            __ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_big_folder_enabled,
            g_home_options.big_folder_enabled ? 1u : 0u,__ATOMIC_RELEASE);
    __atomic_store_n(&g_os4_widget_1x1_to_2x2_enabled,
            g_home_options.widget_1x1_to_2x2_enabled ? 1u : 0u,__ATOMIC_RELEASE);
    g_os4_glass_installed=true;
    ld_blog("OS4 glass gates installed: 3 vendor predicates enabled=%d",
            g_home_options.glass_enabled);
    unsigned render_mask=0;
    for(size_t i=0;i<9;i++) {
        if(!render_ready[i]) continue;
        int rc=api->hook((void *)render_targets[i],render_replacements[i],
                &g_os4_render_gate_original[i]);
        if(rc==0 && g_os4_render_gate_original[i]
                && ld_pin_code_pages_soft(render_targets[i],16)) {
            g_os4_render_gate_mask|=(uint16_t)(1u<<i);
            render_mask|=1u<<i;
            ld_blog("OS4 render gate installed: %s enabled=%d",
                    render_symbols[i],g_home_options.glass_enabled);
        } else {
            ld_blog("OS4 render gate install failed: %s rc=%d backup=%d",
                    render_symbols[i],rc,g_os4_render_gate_original[i]!=NULL);
        }
    }
    g_os4_render_gates_installed=render_mask==((1u<<9)-1u);
    if(passblur_ready && !g_passblur_supported_installed) {
        int rc=api->hook((void *)passblur_target,(void *)repl_os4_passblur_supported,
                &g_orig_passblur_supported);
        if(rc==0 && g_orig_passblur_supported && ld_pin_code_pages_soft(passblur_target,16)) {
            g_passblur_supported_installed=true;
            ld_blog("OS4 PassBlur support gate installed: enabled=%d",
                    g_home_options.glass_enabled);
        } else {
            ld_blog("OS4 PassBlur gate install failed rc=%d backup=%d",rc,
                    g_orig_passblur_supported!=NULL);
        }
    }
    if(g_home_options.folder_target_present && g_home_options.big_folder_enabled && !g_folder_corner_drag_installed) {
        uintptr_t folder_target=0;
        if(ld_vaddr_to_runtime(lib,(uintptr_t)g_home_options.folder_target_vaddr,&folder_target)
                && executable_range(folder_target,(size_t)g_home_options.folder_target_size)) {
            int rc=api->hook((void *)folder_target,(void *)repl_os4_folder_corner_drag,
                    &g_orig_folder_corner_drag);
            if(rc==0 && g_orig_folder_corner_drag && ld_pin_code_pages_soft(folder_target,16)) {
                g_folder_corner_drag_installed=true;
                ld_blog("OS4 big folder gate installed: target=%p", (void *)folder_target);
            } else {
                ld_blog("OS4 big folder gate install failed rc=%d", rc);
            }
        } else {
            ld_blog("OS4 big folder gate unmapped at %llx",
                    (unsigned long long)g_home_options.folder_target_vaddr);
        }
    }
    if(g_home_options.folder_pad_targets_present && g_home_options.big_folder_enabled) {
        static bool g_folder_pad_bypass_installed = false;
        if(!g_folder_pad_bypass_installed) {
            int32_t pad_imm = -1;
            if (g_home_options.folder_pad_target_count >= 5) {
                uintptr_t fn_y = 0, fn_x = 0;
                size_t sz_y = g_home_options.folder_pad_size[3], sz_x = g_home_options.folder_pad_size[4];
                if (sz_y >= 8 && sz_x >= 8 &&
                        ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.folder_pad_vaddr[3], &fn_y) &&
                        ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.folder_pad_vaddr[4], &fn_x) &&
                        executable_range(fn_y, sz_y) && executable_range(fn_x, sz_x)) {
                    for (size_t oy = 0; oy + 8 <= sz_y && pad_imm < 0; oy += 4) {
                        uint32_t y0 = *(volatile uint32_t *)(fn_y + oy);
                        if ((y0 & 0xffe00c00u) != 0xb8400000u) continue;
                        uint32_t yrt = y0 & 0x1fu;
                        uint32_t y1 = *(volatile uint32_t *)(fn_y + oy + 4);
                        if (y1 != (0x8b1c8000u | (yrt << 5) | yrt)) continue;
                        int32_t cand = (int32_t)((y0 >> 12) & 0x1ffu);
                        for (size_t ox = 0; ox + 8 <= sz_x; ox += 4) {
                            uint32_t x0 = *(volatile uint32_t *)(fn_x + ox);
                            if ((x0 & 0xfffffc00u) != (0xb8400000u | ((uint32_t)cand << 12))) continue;
                            uint32_t xrt = x0 & 0x1fu;
                            uint32_t x1 = *(volatile uint32_t *)(fn_x + ox + 4);
                            if (x1 == (0x8b1c8000u | (xrt << 5) | xrt)) {
                                pad_imm = cand;
                                break;
                            }
                        }
                    }
                }
            }
            if (pad_imm < 0) pad_imm = 0xe7;
            uint32_t pad_ldur_mask = 0xb8400000u | ((uint32_t)(pad_imm & 0x1ff) << 12);
            size_t patched = 0;
            for(size_t i = 0; i < g_home_options.folder_pad_target_count && i < 16; i++) {
                uintptr_t fn_rt = 0;
                size_t fn_sz = g_home_options.folder_pad_size[i];
                if(fn_sz < 8 || !ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.folder_pad_vaddr[i], &fn_rt)
                        || !executable_range(fn_rt, fn_sz)) {
                    continue;
                }
                for(size_t off = 0; off + 8 <= fn_sz; off += 4) {
                    uintptr_t site = fn_rt + off;
                    uint32_t w0 = *(volatile uint32_t *)site;
                    if((w0 & 0xfffffc00u) != pad_ldur_mask) continue; /* ldur wRt, [xRn, #pad_imm] */
                    uint32_t rt_reg = w0 & 0x1fu;
                    uint32_t w1 = *(volatile uint32_t *)(site + 4);
                    if(w1 != (0x8b1c8000u | (rt_reg << 5) | rt_reg)) continue; /* add xRt, xRt, x28, lsl #32 */
                    uint32_t patch = 0x1100c2c0u | rt_reg; /* add wRt, w22, #0x30 (Dart false) */
                    if(ld_patch_text_word(site, w0, patch) == 0) {
                        ld_pin_code_pages_soft(site, 4);
                        ld_record_hook_site_words(site, 1u);
                        patched++;
                    }
                }
            }
            g_folder_pad_bypass_installed = true;
            ld_blog("OS4 big folder Pad bypass installed: patched=%zu targets=%zu pad_imm=0x%x",
                    patched, g_home_options.folder_pad_target_count, (unsigned)pad_imm);
        }
    }
    if (g_home_options.use_drag_material || g_home_options.prismal.disable_stationary_downsample) {
        static bool g_blur_degrade_hook_installed = false;
        if (!g_blur_degrade_hook_installed) {
            uintptr_t deg_rt = 0, bet_rt = 0;
            if (g_home_options.blur_degrade_vaddr &&
                ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.blur_degrade_vaddr, &deg_rt) &&
                executable_range(deg_rt, 16) && *(const uint32_t *)deg_rt == 0xa9bf79fdu) {
                void *bak = NULL;
                if (api->hook((void *)deg_rt, (void *)repl_ws_skip_blur_degrade, &bak) == 0 && bak) {
                    ld_pin_code_pages_soft(deg_rt, 16);
                    ld_blog("OS4 skip blur degrade installed at %p", (void *)deg_rt);
                }
            }
            if (g_home_options.blur_better_down_vaddr &&
                ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.blur_better_down_vaddr, &bet_rt) &&
                executable_range(bet_rt, 16) && *(const uint32_t *)bet_rt == 0xa9bf79fdu) {
                void *bak = NULL;
                if (api->hook((void *)bet_rt, (void *)repl_ws_skip_blur_degrade, &bak) == 0 && bak) {
                    ld_pin_code_pages_soft(bet_rt, 16);
                    ld_blog("OS4 skip blur better down installed at %p", (void *)bet_rt);
                }
            }
            g_blur_degrade_hook_installed = true;
        }
    }
    g_widget_enforced_radius_override = g_home_options.prismal.widget_corner > 0.0
        ? g_home_options.prismal.widget_corner : 0.0;
    {
        static bool g_widget_corner_hook_installed = false;
        if (!g_widget_corner_hook_installed && g_home_options.widget_corner_vaddr) {
            uintptr_t wc_rt = 0;
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.widget_corner_vaddr, &wc_rt) &&
                executable_range(wc_rt, 16) && *(const uint32_t *)wc_rt == 0xa9bf79fdu) {
                void *bak = NULL;
                if (api->hook((void *)wc_rt, (void *)repl_widget_enforced_radius, &bak) == 0 && bak) {
                    g_orig_widget_enforced_radius = bak;
                    ld_pin_code_pages_soft(wc_rt, 16);
                    ld_blog("OS4 widget enforced radius hook installed at %p (override=%.1f)",
                            (void *)wc_rt, g_widget_enforced_radius_override);
                }
            }
            g_widget_corner_hook_installed = true;
        }
    }
    const char *label[4]={"Dock.light","Dock.dark","ImageFilter.glass","LightConfig.applyTo"};
    void *wrapper[4]={(void *)repl_os4_trace_light,(void *)repl_os4_trace_dark,
        (void *)repl_os4_trace_filter,(void *)repl_os4_trace_apply};
    void **original[4]={&g_os4_trace_light_original,&g_os4_trace_dark_original,
        &g_os4_trace_filter_original,&g_os4_trace_apply_original};
    if(!g_home_options.glass_observers_present)
        ld_blog("OS4 glass pipeline unavailable: observer addresses not published");
    for(size_t i=0;i<4 && g_home_options.glass_observers_present;i++) {
        if(!pipeline_verified[i]) {
            ld_blog("OS4 glass pipeline skipped %s: complete AOT body mismatch",label[i]);
            continue;
        }
        int rc=api->hook((void *)pipeline[i],wrapper[i],original[i]);
        if(rc==0 && *original[i] && ld_pin_code_pages_soft(pipeline[i],16)) {
            g_os4_pipeline_mask|=1u<<i;
            ld_blog("OS4 glass pipeline installed %s",label[i]);
        } else ld_blog("OS4 glass pipeline skipped %s: hook/pin rc=%d",label[i],rc);
    }
}

/* Widget scope, RemoteViews component hiding, and widget container glass hooks
 * use AOT / rv_targets resolution and must stay decoupled from glass_targets. */
static bool g_rv_hook_installed = false;
static bool g_pad_widget_glass_installed = false;

/* Probe a Dart field offset from a small getter/setter function, supporting both
 * unscaled ldur (offset < 0x100) and movz x?, #imm16 (offset >= 0x100). */
static size_t ld_probe_dart_field_off(uintptr_t fn, size_t max_bytes,
                                      size_t min_off, size_t max_off, int skip) {
    if (!fn || !executable_range(fn, max_bytes)) return 0;
    int seen = 0;
    for (size_t off = 0; off < max_bytes; off += 4u) {
        uint32_t insn = *(const uint32_t *)(fn + off);
        size_t cand = 0;
        if ((insn & 0xffe00c00u) == 0xb8400000u) {
            int32_t imm9 = (int32_t)((insn >> 12) & 0x1ffu);
            if (!(imm9 & 0x100)) cand = (size_t)imm9;
        } else if ((insn & 0xffe00000u) == 0xd2800000u) {
            cand = (size_t)((insn >> 5) & 0xffffu);
        }
        if (cand >= min_off && cand <= max_off) {
            if (seen == skip) return cand;
            seen++;
        }
    }
    return 0;
}

static void ld_install_os4_widget_hooks(const struct native_api *api, const ld_lib_info *lib) {
    if (!api || !api->hook || !lib) return;
    if (!g_widget_init_miui_attr_installed) {
        static const uint32_t init_miui_attr_pat[20]={
            0xa9bf79fdu, 0xaa0f03fdu, 0xd10061efu, 0xf81f83b6u,
            0xf81f03a1u, 0xaa0203f0u, 0xaa0103e2u, 0xaa1003e1u,
            0xf81e83a1u, 0xf9402f60u, 0x97fdf66eu, 0xf85e83a1u,
            0x94000040u, 0xaa0003e1u, 0xf81e83a1u, 0x97fdf5dau,
            0xaa0003e2u, 0x6b16005fu, 0x54000700u, 0xf85f03a3u,
        };
        uintptr_t init_fn = ld_resolve_sym_or_aot(
            lib, g_home_options.widget_glass_targets_present,
            g_home_options.widget_glass_vaddr[0], g_home_options.widget_glass_size[0],
            0x19f399cu, init_miui_attr_pat, 20, "widget glass scope");
        if(init_fn) {
            int rc=api->hook((void *)init_fn,(void *)repl_widget_init_miui_attr,
                    &g_orig_widget_init_miui_attr);
            if(rc==0 && g_orig_widget_init_miui_attr && ld_pin_code_pages_soft(init_fn,16)) {
                g_widget_init_miui_attr_installed=true;
                ld_blog("OS4 widget glass scope hook installed at %p",(void *)init_fn);
            } else {
                ld_blog("OS4 widget glass scope hook failed rc=%d",(int)rc);
            }
        } else {
            ld_blog("OS4 widget glass scope target not found");
        }
    }
    if(!g_rv_hook_installed) {
        static const uint32_t flutter_view_pat[16]={
            0xa9bf79fdu, 0xaa0f03fdu, 0xd10581efu, 0xf81f83a1u,
            0xf81f03a2u, 0xd28004e1u, 0x942f9e01u, 0xaa0003e4u,
            0xf85f83a3u, 0xf81e83a4u, 0xb800f083u, 0xf85f03a0u,
            0xb8013080u, 0xb840b060u, 0x8b1c8000u, 0xf9402370u,
        };
        uintptr_t fv_fn = 0;
        if (g_home_options.rv_targets_present && g_home_options.rv_vaddr[0]) {
            uintptr_t sym_fv = 0;
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_vaddr[0], &sym_fv) &&
                executable_range(sym_fv, 16) && *(const uint32_t *)sym_fv == 0xa9bf79fdu) {
                fv_fn = sym_fv;
                ld_blog("OS4 RemoteViews component resolved via symbol at %p (vaddr 0x%lx)",
                        (void *)fv_fn, (unsigned long)g_home_options.rv_vaddr[0]);
            }
        }
        if (!fv_fn) fv_fn=ld_find_aot_pattern(lib,0x1059398u,flutter_view_pat,16);
        if(fv_fn) {
            int rc=api->hook((void *)fv_fn,(void *)repl_flutter_view_apply,
                    &g_orig_flutter_view_apply);
            if(rc==0 && g_orig_flutter_view_apply && ld_pin_code_pages_soft(fv_fn,16)) {
                g_rv_hook_installed=true;
                ld_blog("OS4 RemoteViews component hook installed at %p",(void *)fv_fn);
            } else {
                ld_blog("OS4 RemoteViews component hook failed rc=%d",(int)rc);
            }
        } else {
            ld_blog("OS4 RemoteViews component target not found");
        }
        static const uint32_t flutter_view_bg_pat[16]={
            0xb840b022u, 0x8b1c8042u, 0xf9402370u, 0x6b10005fu,
            0x54000160u, 0xb84eb041u, 0x8b1c8021u, 0x6b16003fu,
            0x540000a1u, 0xb84d7043u, 0x8b1c8063u, 0xaa0303e0u,
            0x14000002u, 0xaa0103e0u, 0xd65f03c0u, 0xa9bf79fdu,
        };
        uintptr_t fv_bg_fn = 0;
        if (g_home_options.rv_targets_present && g_home_options.rv_vaddr[1]) {
            uintptr_t sym_bg = 0;
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_vaddr[1], &sym_bg) &&
                executable_range(sym_bg, 16)) {
                fv_bg_fn = sym_bg;
                ld_blog("OS4 RemoteViews bg resolved via symbol at %p (vaddr 0x%lx)",
                        (void *)fv_bg_fn, (unsigned long)g_home_options.rv_vaddr[1]);
            }
        }
        if (!fv_bg_fn) fv_bg_fn=ld_find_aot_pattern(lib,0x17f5580u,flutter_view_bg_pat,16);
        if(fv_bg_fn && executable_range(fv_bg_fn, 0x60u)) {
            size_t bg_ov = ld_probe_dart_field_off(fv_bg_fn, 0x50u, 0x80u, 0x180u, 0);
            size_t bg_df = ld_probe_dart_field_off(fv_bg_fn, 0x50u, 0x80u, 0x180u, 1);
            if (bg_ov) g_rv_props_bg_override_off = bg_ov;
            if (bg_df) g_rv_props_bg_default_off = bg_df;
            int rc=api->hook((void *)fv_bg_fn,(void *)repl_flutter_view_bg,
                    &g_orig_flutter_view_bg);
            if(rc==0 && g_orig_flutter_view_bg && ld_pin_code_pages_soft(fv_bg_fn,16)) {
                ld_blog("OS4 RemoteViews bg hook installed at %p (bg=0x%zx/0x%zx)",
                        (void *)fv_bg_fn, g_rv_props_bg_override_off, g_rv_props_bg_default_off);
            }
        }
        if (g_home_options.rv_extra_targets_present) {
            /* Probe all FlutterView / TextView / ImageView field offsets dynamically from symbols. */
            uintptr_t probe_vis = 0, probe_tc = 0, probe_stc = 0, probe_ic = 0;
            size_t v = 0;
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[3], &probe_vis) &&
                (v = ld_probe_dart_field_off(probe_vis, 0x38u, 0x20u, 0x180u, 0)) != 0) {
                g_rv_props_visibility_off = v;
            }
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[5], &probe_stc)) {
                if ((v = ld_probe_dart_field_off(probe_stc, 0x58u, 0x40u, 0x400u, 0)) != 0) {
                    g_rv_text_color_off = v;
                }
                if ((v = ld_probe_dart_field_off(probe_stc, 0x58u, 0x40u, 0x400u, 1)) != 0) {
                    g_rv_text_csl_off = v;
                }
            }
            if (!g_rv_text_color_off &&
                ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[4], &probe_tc) &&
                (v = ld_probe_dart_field_off(probe_tc, 0x90u, 0x40u, 0x400u, 0)) != 0) {
                g_rv_text_color_off = v;
            }
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[6], &probe_ic) &&
                (v = ld_probe_dart_field_off(probe_ic, 0x80u, 0x40u, 0x400u, 0)) != 0) {
                g_rv_img_color_off = v;
            }
            if (g_home_options.rv_extra_target_count >= 9u) {
                uintptr_t probe_vid = 0, probe_uid = 0;
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[7], &probe_vid) &&
                    (v = ld_probe_dart_field_off(probe_vid, 0x48u, 0x40u, 0x180u, 0)) != 0) {
                    g_rv_props_view_id_off = v;
                }
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[8], &probe_uid) &&
                    (v = ld_probe_dart_field_off(probe_uid, 0x48u, 0x40u, 0x180u, 0)) != 0) {
                    g_rv_props_unique_id_off = v;
                }
            }
            if (g_home_options.rv_extra_target_count >= 12u) {
                uintptr_t probe_par = 0, probe_lp = 0, probe_el = 0;
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[9], &probe_par) &&
                    (v = ld_probe_dart_field_off(probe_par, 0x38u, 0x20u, 0x180u, 0)) != 0) {
                    g_rv_props_parent_off = v;
                }
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[10], &probe_lp) &&
                    (v = ld_probe_dart_field_off(probe_lp, 0x38u, 0x20u, 0x180u, 0)) != 0) {
                    g_rv_props_lp_off = v;
                }
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[11], &probe_el) &&
                    (v = ld_probe_dart_field_off(probe_el, 0x38u, 0x20u, 0x180u, 0)) != 0) {
                    g_rv_props_elevation_off = v;
                }
            }
            if (g_home_options.rv_extra_target_count >= 13u) {
                uintptr_t probe_awid = 0;
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[12], &probe_awid) &&
                    (v = ld_probe_dart_field_off(probe_awid, 0x48u, 0x40u, 0x180u, 0)) != 0) {
                    g_rv_props_app_widget_off = v;
                }
            }
            uintptr_t fn_txt = 0, fn_clk = 0, fn_img = 0;
            int ok_txt = 0, ok_clk = 0, ok_img = 0;
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[0], &fn_txt) &&
                executable_range(fn_txt, 16) && *(const uint32_t *)fn_txt == 0xa9bf79fdu) {
                int rc = api->hook((void *)fn_txt, (void *)repl_flutter_text_build, &g_orig_flutter_text_build);
                ok_txt = (rc == 0 && g_orig_flutter_text_build && ld_pin_code_pages_soft(fn_txt, 16));
            }
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[1], &fn_clk) &&
                executable_range(fn_clk, 16) && *(const uint32_t *)fn_clk == 0xa9bf79fdu) {
                int rc = api->hook((void *)fn_clk, (void *)repl_flutter_text_clock_build, &g_orig_flutter_text_clock_build);
                ok_clk = (rc == 0 && g_orig_flutter_text_clock_build && ld_pin_code_pages_soft(fn_clk, 16));
            }
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.rv_extra_vaddr[2], &fn_img) &&
                executable_range(fn_img, 16) && *(const uint32_t *)fn_img == 0xa9bf79fdu) {
                int rc = api->hook((void *)fn_img, (void *)repl_flutter_image_build, &g_orig_flutter_image_build);
                ok_img = (rc == 0 && g_orig_flutter_image_build && ld_pin_code_pages_soft(fn_img, 16));
            }
            ld_blog("OS4 RemoteViews extra hooks txt=%d clk=%d img=%d "
                    "(awid=0x%zx vid=0x%zx uid=0x%zx par=0x%zx lp=0x%zx el=0x%zx vis=0x%zx tc=0x%zx csl=0x%zx ic=0x%zx)",
                    ok_txt, ok_clk, ok_img,
                    g_rv_props_app_widget_off, g_rv_props_view_id_off, g_rv_props_unique_id_off,
                    g_rv_props_parent_off, g_rv_props_lp_off, g_rv_props_elevation_off,
                    g_rv_props_visibility_off, g_rv_text_color_off,
                    g_rv_text_csl_off, g_rv_img_color_off);
        }
    }
    if(!g_pad_widget_glass_installed) {
        static const uint32_t pad_wc_pat[80]={
            0xa9bf79fdu, 0xaa0f03fdu, 0xd10081efu, 0xf81f83a1u,
            0xf81f03a2u, 0xfc1e03a0u, 0xd2800061u, 0x941eb79du,
            0xaa0003e1u, 0xf85f83a0u, 0xf81e83a1u, 0xb800f020u,
            0xf85f03a0u, 0xb8013020u, 0xfc5e03a0u, 0xa9460b40u,
            0x91004000u, 0xeb00005fu, 0x54000289u, 0xf9003340u,
            0xd1003c00u, 0xd29c2b82u, 0xf2a00062u, 0xf81ff002u,
            0xfc007000u, 0xb8017020u, 0x9419190du, 0xf85e83a2u,
            0x9141fb61u, 0xf9451021u, 0xf81f83a0u, 0x941eb876u,
            0xaa0003e1u, 0xf85f83a0u, 0xb800b001u, 0xaa1d03efu,
            0xa8c179fdu, 0xd65f03c0u, 0x3c9f0de0u, 0xf81f8de1u,
            0x941ebb76u, 0xf84085e1u, 0x3cc105e0u, 0x17ffffedu,
            0xa9bf79fdu, 0xaa0f03fdu, 0xd10161efu, 0xf9400ba0u,
            0xb8417001u, 0x8b1c8021u, 0xf81f83a1u, 0xd28000e1u,
            0x941eb770u, 0xaa0003e2u, 0xf85f83a0u, 0xf81f03a2u,
            0xb800b040u, 0xb840f001u, 0x8b1c8021u, 0xb8413023u,
            0x8b1c8063u, 0xaa0303e1u, 0x97fff736u, 0xaa0003e1u,
            0xf85f83a0u, 0xb840f002u, 0x8b1c8042u, 0xb8413043u,
            0x8b1c8063u, 0xaa0103e2u, 0xaa0303e1u, 0x97fabb11u,
            0xaa0003e3u, 0xf85f83a2u, 0xf81d83a3u, 0xb8413041u,
            0x8b1c8021u, 0xfc407021u, 0xfc1b03a1u, 0xa9460344u,
        };
        static const uint32_t phone_wc_pat[80]={
            0xa9bf79fdu, 0xaa0f03fdu, 0xd10081efu, 0xf81f83a1u,
            0xf81f03a2u, 0xfc1e03a0u, 0xd2800061u, 0x941ec468u,
            0xaa0003e1u, 0xf85f83a0u, 0xf81e83a1u, 0xb800f020u,
            0xf85f03a0u, 0xb8013020u, 0xfc5e03a0u, 0xa9460b40u,
            0x91004000u, 0xeb00005fu, 0x54000289u, 0xf9003340u,
            0xd1003c00u, 0xd29c2b82u, 0xf2a00062u, 0xf81ff002u,
            0xfc007000u, 0xb8017020u, 0x941925d8u, 0xf85e83a2u,
            0x9141fb61u, 0xf943a421u, 0xf81f83a0u, 0x941ec541u,
            0xaa0003e1u, 0xf85f83a0u, 0xb800b001u, 0xaa1d03efu,
            0xa8c179fdu, 0xd65f03c0u, 0x3c9f0de0u, 0xf81f8de1u,
            0x941ec841u, 0xf84085e1u, 0x3cc105e0u, 0x17ffffedu,
            0xa9bf79fdu, 0xaa0f03fdu, 0xd10201efu, 0xf9400ba0u,
            0xb8417001u, 0x8b1c8021u, 0xf81f83a1u, 0xd28000a1u,
            0x941ec43bu, 0xaa0003e2u, 0xf85f83a0u, 0xf81f03a2u,
            0xb800b040u, 0xb840f001u, 0x8b1c8021u, 0xb8413023u,
            0x8b1c8063u, 0xaa0303e1u, 0x94000401u, 0xaa0003e1u,
            0xf85f83a0u, 0xb840f002u, 0x8b1c8042u, 0xb8413043u,
            0x8b1c8063u, 0xaa0103e2u, 0xaa0303e1u, 0x97fac7dcu,
            0xaa0003e2u, 0xf85f83a0u, 0xf81e83a2u, 0xb840f001u,
            0x8b1c8021u, 0xb8413023u, 0x8b1c8063u, 0xaa0303e1u,
        };
        uintptr_t wc_fn = ld_resolve_sym_or_aot(
            lib, g_home_options.widget_glass_targets_present,
            g_home_options.widget_glass_vaddr[1], g_home_options.widget_glass_size[1],
            0x1492d24u, pad_wc_pat, 80, "pad widget container");
        if(wc_fn) {
            int rc=api->hook((void *)wc_fn,(void *)repl_pad_widget_container,
                    &g_orig_pad_widget_container);
            if(rc==0 && g_orig_pad_widget_container && ld_pin_code_pages_soft(wc_fn,16)) {
                g_pad_widget_glass_installed=true;
                ld_blog("OS4 Pad widget container glass hook installed at %p",(void *)wc_fn);
            } else {
                ld_blog("OS4 Pad widget container glass hook failed rc=%d",(int)rc);
            }
        } else {
            ld_blog("OS4 Pad widget container glass target not found");
        }
        uintptr_t phone_wc_fn = ld_resolve_sym_or_aot(
            lib, g_home_options.widget_glass_targets_present,
            g_home_options.widget_glass_vaddr[2], g_home_options.widget_glass_size[2],
            0x148f9f8u, phone_wc_pat, 80, "phone widget container");
        if(phone_wc_fn) {
            int rc=api->hook((void *)phone_wc_fn,(void *)repl_phone_widget_container,
                    &g_orig_phone_widget_container);
            if(rc==0 && g_orig_phone_widget_container && ld_pin_code_pages_soft(phone_wc_fn,16)) {
                ld_blog("OS4 Phone widget container glass hook installed at %p",(void *)phone_wc_fn);
            }
        } else {
            ld_blog("OS4 Phone widget container glass target not found");
        }
    }
}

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
static void update_layout_ready(void) {
    /* GridConfig can be constructed before RustLib.init. Publish the Dart
     * lattice independently; keep Rust transpose/persistence gated separately. */
    int dart_ready=g_grid_cols>0 && g_grid_rows>0 && g_orig_pad_counts
        && g_page_fields.layout && g_hook_pin_ok && g_layout_mid_ready
        && g_orig_orientation && g_orig_filter_return && g_orig_load_items
        && g_orig_save_batch && g_orig_save_single && g_orig_delete_item
        && g_orig_process_screen && g_orig_widget_lattice && g_orig_no_vacant;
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

/* The icon-glass hook windows are not symbol-addressable; they are pinned per
 * Launcher build. Enable only after re-pinning the windows for this build. */
#define LD_PIN_ICON_GLASS 1

static const uint32_t ld_pat_bdi[16] = {
    0xa9bf79fdu, 0xaa0f03fdu, 0xd10081efu, 0xaa0103e2u, 0xf81f03a1u, 0xb842b040u,
    0x8b1c8000u, 0xf9402370u, 0x6b10001fu, 0x54000d80u, 0xf81f83a0u, 0x94106f9cu,
    0xaa0003e3u, 0xf85f83a0u, 0xf81e83a3u, 0xb800b060u,
};
static const uint32_t ld_pat_wrap[20] = {
    0xa9bf79fdu, 0xaa0f03fdu, 0xd10061efu, 0xaa0203e0u, 0xaa0103e3u, 0xf81f83a1u,
    0xb800b060u, 0x385ff070u, 0x385ff011u, 0x8a500a30u, 0xea5c821fu, 0x54000040u,
    0x941134ccu, 0xaa0303e1u, 0x97ffed15u, 0xf85f83a0u, 0xb842b001u, 0x8b1c8021u,
    0xf9402370u, 0x6b10003fu,
};
static const uint32_t ld_pat_common[16] = {
    0xa9bf79fdu, 0xaa0f03fdu, 0xd10121efu, 0xf9400ba0u, 0xb8417002u, 0x8b1c8042u,
    0xf81f83a2u, 0xb8413040u, 0x8b1c8000u, 0xd28020f1u, 0xb8716801u, 0x8b1c8021u,
    0x97ea078au, 0xaa0003e2u, 0xf85f83a0u, 0xf81f03a2u,
};
static const uint32_t ld_pat_body[48] = {
    0xa9bf79fdu, 0xaa0f03fdu, 0xd10121efu, 0xf9400ba0u, 0xb8417002u, 0x8b1c8042u,
    0xf81f83a2u, 0xb840f040u, 0x8b1c8000u, 0xb842b001u, 0x8b1c8021u, 0xf9402370u,
    0x6b10003fu, 0x540012e0u, 0xd2802171u, 0xb8716820u, 0x8b1c8000u, 0xaa0003e1u,
    0x97df6dcbu, 0xaa0003e2u, 0xf85f83a0u, 0xf81f03a2u, 0xb840f001u, 0x8b1c8021u,
    0xb842b023u, 0x8b1c8063u, 0xf9402370u, 0x6b10007fu, 0x54001160u, 0xd2802271u,
    0xb8716861u, 0x8b1c8021u, 0x97df6dbdu, 0xaa0003e2u, 0xf85f83a0u, 0xf81e83a2u,
    0xb840f001u, 0x8b1c8021u, 0xb842b023u, 0x8b1c8063u, 0xf9402370u, 0x6b10007fu,
    0x54001000u, 0xd28021f1u, 0xb8716861u, 0x8b1c8021u, 0x97df6dafu, 0xaa0003e2u,
};
static const uint32_t ld_pat_sys_radius[48] = {
    0xa9bf79fdu, 0xaa0f03fdu, 0xd100a1efu, 0xf94013a0u, 0xb8417001u, 0x8b1c8021u,
    0xf81f83a1u, 0xd2800021u, 0x94114a95u, 0xaa0003e1u, 0xf85f83a0u, 0xf81f03a1u,
    0xb800b020u, 0xf9403f40u, 0xf952bc00u, 0xf9402370u, 0x6b10001fu, 0x54000081u,
    0x9140ab62u, 0xf9453c42u, 0x941146ffu, 0xaa0003e1u, 0x97df6ce7u, 0xaa0003e1u,
    0xf9400ba0u, 0xf81f83a1u, 0x372000c0u, 0x97c6791fu, 0x37200080u, 0xf85f83a0u,
    0x7100081fu, 0x54000160u, 0xf9400ba0u, 0x37200080u, 0xd2800041u, 0x97c678d3u,
    0x362000c0u, 0x9142b760u, 0xf941a400u, 0xaa1d03efu, 0xa8c179fdu, 0xd65f03c0u,
    0xf85f03a2u, 0xf9400fb0u, 0xf90001f0u, 0xf9405364u, 0x97c67889u, 0xf81f83a0u,
};
static const uint32_t ld_pat_child_orig[9] = {
    0x940c68ecu, 0xf85f03a2u, 0x9142b761u, 0xf941a821u, 0xf81f83a0u,
    0x94114b35u, 0xaa0003e1u, 0xf85f83a0u, 0xb800b001u,
};

static uintptr_t ld_find_sysa(const ld_lib_info *lib, uintptr_t sysb_rt)
{
    const size_t word_count = sizeof ld_pat_sys_radius / sizeof(uint32_t);
    uintptr_t hint_rt = 0;
    if (ld_vaddr_to_runtime(lib, 0x1789ad8u, &hint_rt) && hint_rt != sysb_rt &&
        executable_range(hint_rt, sizeof ld_pat_sys_radius)) {
        if (ld_aot_match_words((const uint32_t *)hint_rt, ld_pat_sys_radius, word_count))
            return hint_rt;
    }
    uint32_t m0 = ld_aot_inst_mask(ld_pat_sys_radius[0]);
    uint32_t exp0 = ld_pat_sys_radius[0];
    for (uint16_t i = 0; i < lib->phnum; i++) {
        const unsigned char *ph = ld_phdr_at(lib, i);
        uint32_t p_type, p_flags;
        uint64_t p_vaddr, p_filesz;
        memcpy(&p_type, ph + 0, 4);
        memcpy(&p_flags, ph + 4, 4);
        if (p_type != 1 || !(p_flags & 1)) continue;
        memcpy(&p_vaddr, ph + 16, 8);
        memcpy(&p_filesz, ph + 32, 8);
        uintptr_t seg_start = lib->elf_base + (uintptr_t)p_vaddr;
        size_t seg_len = (size_t)p_filesz;
        if (seg_len < sizeof ld_pat_sys_radius) continue;
        size_t max_scan = seg_len - sizeof ld_pat_sys_radius;
        for (size_t off = 0; off <= max_scan; off += 4) {
            const uint32_t *live = (const uint32_t *)(seg_start + off);
            if (((live[0] ^ exp0) & m0) != 0) continue;
            if ((uintptr_t)live != sysb_rt && ld_aot_match_words(live, ld_pat_sys_radius, word_count)) {
                return (uintptr_t)live;
            }
        }
    }
    return 0;
}

static bool ld_icon_is_dart_prologue(uintptr_t addr)
{
    if (!executable_range(addr, 8u)) return false;
    const uint32_t *w = (const uint32_t *)addr;
    return w[0] == 0xa9bf79fdu && w[1] == 0xaa0f03fdu;
}

static uintptr_t ld_icon_find_sysb(uintptr_t common_rt)
{
    if (!common_rt) return 0;
    const size_t word_count = sizeof ld_pat_sys_radius / sizeof(uint32_t);
    /* Scan forward from common_rt for the adjacent radius closure (was fixed +0x2c0). */
    for (size_t off = 0x180u; off <= 0x480u; off += 4u) {
        uintptr_t cand = common_rt + off;
        if (executable_range(cand, sizeof ld_pat_sys_radius) &&
            ld_aot_match_words((const uint32_t *)cand, ld_pat_sys_radius, word_count)) {
            return cand;
        }
    }
    return 0;
}

static bool ld_icon_find_closure_bfg(uintptr_t sysb_rt,
                                     uint32_t *out_pool_add,
                                     uint32_t *out_pool_ldr,
                                     uintptr_t *out_bfg)
{
    if (!sysb_rt) return false;
    /* Find the closure immediately following sysb_rt's `ret` (0xd65f03c0). */
    uintptr_t closure = 0;
    for (size_t off = 0x140u; off <= 0x260u; off += 4u) {
        uintptr_t p = sysb_rt + off;
        if (!executable_range(p, 12u)) break;
        const uint32_t *w = (const uint32_t *)p;
        if (w[0] == 0xd65f03c0u && w[1] == 0xa9bf79fdu && w[2] == 0xaa0f03fdu) {
            closure = p + 4u;
            break;
        }
    }
    if (!closure || !executable_range(closure, 0xc0u)) return false;
    const uint32_t *cw = (const uint32_t *)closure;
    /* Match:
     *   add x4, x27, #imm, lsl #12   ((w & 0xffc003ff) == 0x91400364)
     *   ldr x4, [x4, #uimm]          ((w & 0xffc003ff) == 0xf9400084)
     *   bl  FolderBlurUtils.buildFolderGlass
     *   b   epilogue
     */
    for (size_t i = 4u; i + 3u < 0xc0u / 4u; i++) {
        if ((cw[i] & 0xffc003ffu) == 0x91400364u &&
            (cw[i + 1] & 0xffc003ffu) == 0xf9400084u &&
            (cw[i + 2] & 0xfc000000u) == 0x94000000u &&
            (cw[i + 3] & 0xfc000000u) == 0x14000000u) {
            int32_t imm26 = (int32_t)(cw[i + 2] & 0x03ffffffu);
            if (imm26 & 0x02000000) imm26 |= (int32_t)0xfc000000;
            uintptr_t bl_pc = closure + (i + 2u) * 4u;
            uintptr_t bfg = (uintptr_t)((intptr_t)bl_pc + ((intptr_t)imm26 << 2));
            if (ld_icon_is_dart_prologue(bfg)) {
                if (out_pool_add) *out_pool_add = cw[i];
                if (out_pool_ldr) *out_pool_ldr = cw[i + 1];
                if (out_bfg) *out_bfg = bfg;
                return true;
            }
        }
    }
    return false;
}

static uintptr_t ld_icon_find_child_site(uintptr_t sys_rt, uint32_t pool_add)
{
    if (!sys_rt || !executable_range(sys_rt, 0x200u)) return 0;
    for (size_t off = 0x110u; off <= 0x1b0u; off += 4u) {
        uintptr_t cand = sys_rt + off;
        if (!executable_range(cand, LD_ICON_GLASS_CHILD_WORDS * 4u)) break;
        const uint32_t *w = (const uint32_t *)cand;
        if ((pool_add && w[0] == pool_add && w[3] == 0xf81f83a0u && w[4] == 0x14000005u) ||
            ld_aot_match_words(w, ld_pat_child_orig, 9u)) {
            return cand;
        }
    }
    return 0;
}

static uintptr_t ld_icon_find_radius_site(uintptr_t sys_rt)
{
    if (!sys_rt || !executable_range(sys_rt, 0x180u)) return 0;
    const uint32_t *w = (const uint32_t *)sys_rt;
    for (size_t i = 0x20u; i + 4u < 0x180u / 4u; i++) {
        if (w[i] == 0xd2800041u && /* mov x1, #2 */
            (w[i + 1] & 0xfc000000u) == 0x94000000u && /* bl */
            (w[i + 2] & 0xffe00fffu) == 0xfc0003a0u && /* stur d0, [x29, #-imm] */
            (w[i + 3] & 0xfc000000u) == 0x94000000u && /* bl */
            (w[i + 4] & 0xffe00fffu) == 0xfc4003a0u) { /* ldur d0, [x29, #-imm] */
            return sys_rt + (i + 2u) * 4u;
        }
    }
    return 0;
}

static uintptr_t ld_icon_find_body_flag_site(uintptr_t body_rt)
{
    if (!body_rt || !executable_range(body_rt, 0xc0u)) return 0;
    const uint32_t *w = (const uint32_t *)body_rt;
    for (size_t i = 4u; i + 3u < 0xc0u / 4u; i++) {
        if ((w[i] & 0xfc000000u) == 0x94000000u && /* bl */
            w[i + 1] == 0xaa0003e2u && /* mov x2, x0 */
            w[i + 2] == 0xf85f83a0u && /* ldur x0, [x29, #-8] */
            w[i + 3] == 0xf81f03a2u) { /* stur x2, [x29, #-16] */
            return body_rt + (i + 1u) * 4u;
        }
    }
    return 0;
}

static uintptr_t ld_icon_find_body_size_site(uintptr_t body_rt)
{
    if (!body_rt || !executable_range(body_rt, 0x240u)) return 0;
    const uint32_t *w = (const uint32_t *)body_rt;
    for (size_t i = 0x30u; i + 1u < 0x240u / 4u; i++) {
        if (w[i] == 0xfc5c03a1u && /* ldur d1, [x29, #-0x40] */
            w[i + 1] == 0xfc5b83a0u) { /* ldur d0, [x29, #-0x48] */
            return body_rt + i * 4u;
        }
    }
    return 0;
}

static bool ld_icon_find_ble_bypass(uintptr_t fn_rt, size_t max_bytes,
                                    uintptr_t *out_site, uint32_t *out_old, uint32_t *out_new)
{
    if (!fn_rt || !executable_range(fn_rt, max_bytes)) return false;
    const uint32_t *w = (const uint32_t *)fn_rt;
    size_t n = max_bytes / 4u;
    for (size_t i = 4u; i + 2u < n; i++) {
        if ((w[i] & 0xffe00fffu) == 0xf8400041u && /* ldur x1, [x2, #imm] */
            w[i + 1] == 0xf100003fu) { /* cmp x1, #0 */
            uint32_t br = w[i + 2];
            if ((br & 0xff00001fu) == 0x5400000du) { /* b.le <target> */
                int32_t imm19 = (int32_t)((br >> 5) & 0x7ffffu);
                if (imm19 & 0x40000) imm19 -= 0x80000;
                *out_site = fn_rt + (i + 2u) * 4u;
                *out_old = br;
                *out_new = 0x14000000u | ((uint32_t)imm19 & 0x03ffffffu);
                return true;
            }
            if ((br & 0xfc000000u) == 0x14000000u) { /* already patched to b */
                *out_site = fn_rt + (i + 2u) * 4u;
                *out_old = br;
                *out_new = br;
                return true;
            }
        }
    }
    return false;
}

static bool ld_icon_find_rad_branch(uintptr_t fn_rt, size_t max_bytes,
                                    uintptr_t *out_site, uint32_t *out_old, uint32_t *out_new)
{
    if (!fn_rt || !executable_range(fn_rt, max_bytes)) return false;
    const uint32_t *w = (const uint32_t *)fn_rt;
    size_t n = max_bytes / 4u;
    for (size_t i = 8u; i + 2u < n; i++) {
        if (w[i] == 0xf85f03a0u && /* ldur x0, [x29, #-0x10] */
            w[i + 1] == 0xfc1b83a0u && /* stur d0, [x29, #-0x48] */
            ((w[i + 2] & 0xfff8001fu) == 0x37200000u || w[i + 2] == 0xd503201fu)) {
            *out_site = fn_rt + (i + 2u) * 4u;
            *out_old = w[i + 2];
            *out_new = 0xd503201fu; /* nop */
            return true;
        }
    }
    return false;
}

static bool ld_icon_find_scale_site(uintptr_t fn_rt, size_t max_bytes,
                                    uintptr_t *out_site, uint32_t *out_old, uint32_t *out_new)
{
    if (!fn_rt || !executable_range(fn_rt, max_bytes)) return false;
    const uint32_t *w = (const uint32_t *)fn_rt;
    size_t n = max_bytes / 4u;
    for (size_t i = 0x20u; i + 2u < n; i++) {
        if (w[i] == 0xf85e83a0u && /* ldur x0, [x29, #-0x18] */
            (w[i + 1] == 0xfc407000u || w[i + 1] == 0x1e6e1000u) &&
            w[i + 2] == 0xfc1c03a0u) { /* stur d0, [x29, #-0x40] */
            *out_site = fn_rt + (i + 1u) * 4u;
            *out_old = w[i + 1];
            *out_new = 0x1e6e1000u; /* fmov d0, #1.0 */
            return true;
        }
    }
    return false;
}

static bool ld_icon_find_opacity_site(uintptr_t fn_rt, size_t max_bytes,
                                      uintptr_t *out_site, uint32_t *out_old, uint32_t *out_new)
{
    if (!fn_rt || !executable_range(fn_rt, max_bytes)) return false;
    const uint32_t *w = (const uint32_t *)fn_rt;
    size_t n = max_bytes / 4u;
    for (size_t i = 0x20u; i + 2u < n; i++) {
        if (w[i] == 0xf85d83a1u && /* ldur x1, [x29, #-0x28] */
            (w[i + 1] == 0xfc407020u || w[i + 1] == 0x1e6e1000u) &&
            w[i + 2] == 0xfc027000u) { /* stur d0, [x0, #0x27] */
            *out_site = fn_rt + (i + 1u) * 4u;
            *out_old = w[i + 1];
            *out_new = 0x1e6e1000u; /* fmov d0, #1.0 */
            return true;
        }
    }
    return false;
}

static bool ld_icon_find_sys_rad_check(uintptr_t sys_rt,
                                       uintptr_t *out_site, uint32_t *out_old, uint32_t *out_new)
{
    if (!sys_rt || !executable_range(sys_rt, 0x100u)) return false;
    const uint32_t *w = (const uint32_t *)sys_rt;
    size_t n = 0x100u / 4u;
    for (size_t i = 8u; i + 4u < n; i++) {
        if (w[i] == 0xf9400ba0u && /* ldr x0, [x29, #0x10] */
            w[i + 1] == 0xf81f83a1u && /* stur x1, [x29, #-8] */
            ((w[i + 2] & 0xfff8001fu) == 0x37200000u || (w[i + 2] & 0xfc000000u) == 0x14000000u)) {
            /* Find the early-return `ret` (0xd65f03c0); jump target is right after `ret`. */
            for (size_t j = i + 3u; j + 1u < n && j <= i + 24u; j++) {
                if (w[j] == 0xd65f03c0u) {
                    int32_t delta = (int32_t)((j + 1u) - (i + 2u));
                    *out_site = sys_rt + (i + 2u) * 4u;
                    *out_old = w[i + 2];
                    *out_new = 0x14000000u | ((uint32_t)delta & 0x03ffffffu);
                    return true;
                }
            }
        }
    }
    return false;
}

static void ld_install_icon_materials(const struct native_api *api,const ld_lib_info *lib)
{
    if(!LD_PIN_ICON_GLASS) { (void)api; (void)lib; return; }
    if(!g_hook_pin_ok || !api || !api->hook || !lib)
        return;
    int need_radius = g_home_options.glass_icon_corner > 0.0;
    int need_container = g_home_options.glass_icon_size > 0.0;
    if (g_icon_glass_installed &&
        (!need_radius || (g_icon_glass_radius_installed && g_orig_icon_glass_dock_scale)) &&
        (!need_container || g_icon_glass_container_patched)) {
        return;
    }
    static unsigned s_attempts = 0;
    if (s_attempts >= 8u) return;
    ++s_attempts;

    uintptr_t bdi_rt = ld_resolve_sym_or_aot(
        lib, g_home_options.icon_glass_targets_present,
        g_home_options.icon_glass_vaddr[0], g_home_options.icon_glass_size[0],
        0x1789520u, ld_pat_bdi, 16, "icon glass bdi");
    uintptr_t wrap_rt = ld_resolve_sym_or_aot(
        lib, g_home_options.icon_glass_targets_present,
        g_home_options.icon_glass_vaddr[1], g_home_options.icon_glass_size[1],
        0x178e9acu, ld_pat_wrap, 20, "icon glass wrap");
    uintptr_t common_rt = ld_resolve_sym_scan_or_aot(
        lib, g_home_options.icon_glass_targets_present,
        g_home_options.icon_glass_vaddr[3], g_home_options.icon_glass_size[3], 0x300u,
        0x14e3074u, ld_pat_common, 16, "icon glass common");
    uintptr_t body_rt = ld_resolve_sym_scan_or_aot(
        lib, g_home_options.icon_glass_targets_present,
        g_home_options.icon_glass_vaddr[2], g_home_options.icon_glass_size[2], 0x100u,
        0x1789758u, ld_pat_body, 24, "icon glass body");
    if (!body_rt && bdi_rt) {
        for (size_t off = 0x180u; off <= 0x380u; off += 4u) {
            uintptr_t cand = bdi_rt + off;
            if (executable_range(cand, sizeof ld_pat_body) &&
                ld_aot_match_words((const uint32_t *)cand, ld_pat_body, 48)) {
                body_rt = cand;
                ld_blog("AOT pattern relocated (bdi+0x%zx): live 0x%lx (vaddr 0x%lx)",
                        off, (unsigned long)body_rt, (unsigned long)(body_rt - lib->elf_base));
                break;
            }
        }
    }
    uintptr_t sysb_rt = ld_icon_find_sysb(common_rt);
    uintptr_t sysa_rt = sysb_rt ? ld_find_sysa(lib, sysb_rt) : 0;

    uint32_t bfg_pool_add = 0, bfg_pool_ldr = 0;
    uintptr_t bfg_fn = 0;
    bool bfg_ok = ld_icon_find_closure_bfg(sysb_rt, &bfg_pool_add, &bfg_pool_ldr, &bfg_fn);
    if (sysb_rt && !g_scope_build_folder_glass) {
        g_scope_sysa_start = sysa_rt;
        g_scope_sysa_end = sysa_rt ? sysa_rt + 0x300u : 0;
        g_scope_sysb_start = sysb_rt;
        g_scope_sysb_end = sysb_rt + 0x300u;
        if (bfg_ok && bfg_fn) {
            g_scope_build_folder_glass = bfg_fn;
        }
    }

    if (!body_rt || !common_rt || !sysb_rt || !sysa_rt) {
        ld_blog("icon glass: core functions unavailable: bdi=%p wrap=%p common=%p body=%p sysb=%p sysa=%p",
                (void *)bdi_rt, (void *)wrap_rt, (void *)common_rt, (void *)body_rt, (void *)sysb_rt, (void *)sysa_rt);
        return;
    }

    if(!g_icon_glass_installed) {
        ld_resolve_icon_field_offsets(bdi_rt, body_rt);
        uintptr_t flag_site = ld_icon_find_body_flag_site(body_rt);
        uintptr_t size_site = ld_icon_find_body_size_site(body_rt);
        if (!flag_site || !size_site) {
            ld_blog("icon glass body sites unavailable: flag=%p size=%p body=%p",
                    (void *)flag_site, (void *)size_site, (void *)body_rt);
            return;
        }
        uintptr_t sites[2] = { flag_site, size_site };
        void *const replacements[] = { (void*)repl_icon_glass_enabled, (void*)repl_icon_glass_size };
        void **const originals[] = { &g_orig_icon_glass_enabled, &g_orig_icon_glass_size };
        for (size_t i = 0; i < 2; i++) {
            if (*originals[i]) continue;
            void *backup = NULL;
            int rc = ld_pin_code_pages_soft(sites[i], 16)
                    ? api->hook((void*)sites[i], replacements[i], &backup) : -1;
            if (rc != 0 || !backup) {
                ld_blog("icon glass hook install failed at %p rc=%d backup=%d", (void *)sites[i], rc, backup != NULL);
                return;
            }
            *originals[i] = backup;
        }
        if (g_orig_icon_glass_enabled && g_orig_icon_glass_size) {
            g_icon_glass_installed = 1;
            ld_blog("icon glass hooks installed dynamically at body=%p (flag=+0x%zx size=+0x%zx)",
                    (void *)body_rt, (size_t)(flag_site - body_rt), (size_t)(size_site - body_rt));
        }
    }
    if (g_icon_glass_installed && bdi_rt && !g_orig_icon_glass_bdi && ld_pin_code_pages_soft(bdi_rt, 16)) {
        void *backup = NULL;
        if (api->hook((void *)bdi_rt, (void *)repl_icon_glass_bdi, &backup) == 0 && backup) {
            g_orig_icon_glass_bdi = backup;
            ld_blog("icon glass owner observer (bdi) installed at %p", (void *)bdi_rt);
        }
    }
    if (g_icon_glass_installed && wrap_rt && !g_orig_icon_glass_wrap && ld_pin_code_pages_soft(wrap_rt, 16)) {
        void *backup = NULL;
        if (api->hook((void *)wrap_rt, (void *)repl_icon_glass_wrap, &backup) == 0 && backup) {
            g_orig_icon_glass_wrap = backup;
            ld_blog("icon glass owner observer (wrap) installed at %p", (void *)wrap_rt);
        }
    }
    /* Keep HyperOS 4's native SurfaceFlinger bitmap flight (canUseSfMode) enabled:
     * forcing Dart's local Hero flight scales the live icon glass up to full screen
     * during app launch/return animations and causes severe frame drops. */
    if(g_icon_glass_installed && g_home_options.glass_icon_corner > 0.0 && !g_orig_icon_glass_dock_scale) {
        if (!g_getstream_add_rt) {
            if (g_home_options.getstream_add_target_present &&
                g_home_options.getstream_add_vaddr &&
                g_home_options.getstream_add_size >= 16u) {
                uintptr_t sym_rt = 0;
                if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.getstream_add_vaddr, &sym_rt) &&
                    executable_range(sym_rt, g_home_options.getstream_add_size)) {
                    const uint32_t *w = (const uint32_t *)sym_rt;
                    if (w[0] == 0xa9bf79fdu && w[1] == 0xaa0f03fdu) {
                        g_getstream_add_rt = sym_rt;
                        ld_blog("icon glass GetStream.add resolved via sym at %p", (void *)sym_rt);
                    }
                }
            }
            if (!g_getstream_add_rt && !g_home_options.getstream_add_target_present &&
                !g_home_options.hook_safety_enabled) {
                g_getstream_add_rt = ld_find_aot_pattern(lib, LD_ICON_GLASS_GETSTREAM_ADD_START,
                        ld_pat_getstream_add, sizeof(ld_pat_getstream_add) / sizeof(ld_pat_getstream_add[0]));
            }
        }
        uintptr_t dock_scale_rt = ld_resolve_sym_scan_or_aot(
            lib, g_home_options.icon_glass_targets_present,
            g_home_options.icon_glass_vaddr[4], g_home_options.icon_glass_size[4], 0x200u,
            LD_ICON_GLASS_DOCK_SCALE_START,
            ld_pat_dock_scaled_size, sizeof(ld_pat_dock_scaled_size) / sizeof(ld_pat_dock_scaled_size[0]),
            "icon glass dock scale");
        if(dock_scale_rt && ld_pin_code_pages_soft(dock_scale_rt + 0x08u, 16)) {
            void *backup = NULL;
            if(api->hook((void *)(dock_scale_rt + 0x08u), (void *)repl_icon_glass_dock_scale, &backup) == 0 && backup) {
                g_orig_icon_glass_dock_scale = backup;
                ld_blog("icon glass dock scale observer installed at %p (vaddr 0x%lx) gs=%p",
                        (void *)(dock_scale_rt + 0x08u), (unsigned long)(dock_scale_rt + 0x08u - lib->elf_base),
                        (void *)g_getstream_add_rt);
            }
        }
        if (g_getstream_add_rt && !g_orig_icon_glass_begin_frame && !g_home_options.hook_safety_enabled) {
            uintptr_t bf_rt = ld_find_aot_pattern(lib, LD_ICON_GLASS_BEGIN_FRAME_START,
                    ld_pat_begin_frame, sizeof(ld_pat_begin_frame) / sizeof(ld_pat_begin_frame[0]));
            if (bf_rt && ld_pin_code_pages_soft(bf_rt, 16)) {
                void *backup = NULL;
                if (api->hook((void *)bf_rt, (void *)repl_icon_glass_begin_frame, &backup) == 0 && backup) {
                    g_orig_icon_glass_begin_frame = backup;
                    ld_blog("icon glass beginFrame hook installed at %p (vaddr 0x%lx)",
                            (void *)bf_rt, (unsigned long)(bf_rt - lib->elf_base));
                }
            }
        }
    }
    if(g_icon_glass_installed && g_home_options.glass_icon_corner > 0.0 && !g_icon_glass_radius_installed) {
        struct { uintptr_t site; void *replace; void **orig; } rad[] = {
            { ld_icon_find_radius_site(sysb_rt), (void*)repl_icon_glass_radius, &g_orig_icon_glass_radius },
            { ld_icon_find_radius_site(sysa_rt), (void*)repl_icon_glass_radius_b, &g_orig_icon_glass_radius_b },
        };
        for (size_t i = 0; i < 2; i++) {
            if (*rad[i].orig || !rad[i].site) continue;
            void *backup = NULL;
            if (ld_pin_code_pages_soft(rad[i].site, 16) &&
                api->hook((void*)rad[i].site, rad[i].replace, &backup) == 0 && backup) {
                *rad[i].orig = backup;
                g_icon_glass_radius_installed = 1;
                ld_blog("icon glass radius hook %zu installed at %p corner=%.1f",
                        i, (void *)rad[i].site, g_home_options.glass_icon_corner);
            }
        }
    }
    if((g_home_options.glass_enabled || g_home_options.soft_glass_enabled) && g_home_options.glass_icons && !g_icon_glass_container_patched) {
        struct {
            uintptr_t target;
            uint32_t expected;
            uint32_t patch;
            const char *name;
        } container_bypass[10] = {
            { 0, 0, 0, "buildDesktopIcon" },
            { 0, 0, 0, "wrapWithFolderCreateAnim" },
            { 0, 0, 0, "body_radius_branch" },
            { 0, 0, 0, "body_scale_1.0" },
            { 0, 0, 0, "body_opacity_1.0" },
            { 0, 0, 0, "common_radius_branch" },
            { 0, 0, 0, "common_scale_1.0" },
            { 0, 0, 0, "common_opacity_1.0" },
            { 0, 0, 0, "a_radius_check_bypass" },
            { 0, 0, 0, "b_radius_check_bypass" },
        };
        ld_icon_find_ble_bypass(bdi_rt, 0x1c0u, &container_bypass[0].target, &container_bypass[0].expected, &container_bypass[0].patch);
        ld_icon_find_ble_bypass(wrap_rt, 0x120u, &container_bypass[1].target, &container_bypass[1].expected, &container_bypass[1].patch);
        ld_icon_find_rad_branch(body_rt, 0x1e0u, &container_bypass[2].target, &container_bypass[2].expected, &container_bypass[2].patch);
        ld_icon_find_scale_site(body_rt, 0x2c0u, &container_bypass[3].target, &container_bypass[3].expected, &container_bypass[3].patch);
        ld_icon_find_opacity_site(body_rt, 0x2c0u, &container_bypass[4].target, &container_bypass[4].expected, &container_bypass[4].patch);
        ld_icon_find_rad_branch(common_rt, 0x1a0u, &container_bypass[5].target, &container_bypass[5].expected, &container_bypass[5].patch);
        ld_icon_find_scale_site(common_rt, 0x260u, &container_bypass[6].target, &container_bypass[6].expected, &container_bypass[6].patch);
        ld_icon_find_opacity_site(common_rt, 0x260u, &container_bypass[7].target, &container_bypass[7].expected, &container_bypass[7].patch);
        ld_icon_find_sys_rad_check(sysa_rt, &container_bypass[8].target, &container_bypass[8].expected, &container_bypass[8].patch);
        ld_icon_find_sys_rad_check(sysb_rt, &container_bypass[9].target, &container_bypass[9].expected, &container_bypass[9].patch);

        int patched_count = 0;
        for (size_t i = 0; i < sizeof container_bypass / sizeof *container_bypass; i++) {
            uintptr_t target = container_bypass[i].target;
            if (!target || !executable_range(target, 4)) {
                ld_blog("icon glass container bypass site unavailable: %s", container_bypass[i].name);
                continue;
            }
            uint32_t curr = *(volatile uint32_t *)target;
            if (curr == container_bypass[i].patch) {
                patched_count++;
                continue;
            }
            if (curr != container_bypass[i].expected) {
                ld_blog("icon glass container bypass mismatch at %s (%p): curr=%08x expected=%08x",
                        container_bypass[i].name, (void *)target, curr, container_bypass[i].expected);
                continue;
            }
            int rc = ld_patch_text_word(target, container_bypass[i].expected, container_bypass[i].patch);
            if (rc == 0) {
                ld_pin_code_pages_soft(target, 4);
                ld_record_hook_site_words(target, 1u);
                patched_count++;
                ld_blog("icon glass container bypass patched at %s (%p) now=%08x",
                        container_bypass[i].name, (void *)target, *(volatile uint32_t *)target);
            }
        }

        /* Dynamically extracted buildFolderGlass from sysb closure */
        if (bfg_ok && bfg_fn) {
            g_scope_sysa_start = sysa_rt;
            g_scope_sysa_end = sysa_rt ? sysa_rt + 0x300u : 0;
            g_scope_sysb_start = sysb_rt;
            g_scope_sysb_end = sysb_rt ? sysb_rt + 0x300u : 0;
            if (!g_scope_build_folder_glass) g_scope_build_folder_glass = bfg_fn;

            struct {
                uintptr_t site;
                const char *sys_name;
            } child_sites[] = {
                { ld_icon_find_child_site(sysa_rt, bfg_pool_add), "SysA" },
                { ld_icon_find_child_site(sysb_rt, bfg_pool_add), "SysB" },
            };
            for (size_t s = 0; s < 2; s++) {
                uintptr_t site = child_sites[s].site;
                if (!site || !executable_range(site, LD_ICON_GLASS_CHILD_WORDS * 4)) {
                    ld_blog("icon glass %s child site unavailable; skipping", child_sites[s].sys_name);
                    continue;
                }
                int32_t delta = (int32_t)((intptr_t)bfg_fn - (intptr_t)(site + 2 * 4)) >> 2;
                uint32_t bl_call = 0x94000000u | ((uint32_t)delta & 0x03ffffffu);
                uint32_t new_words[LD_ICON_GLASS_CHILD_WORDS] = {
                    bfg_pool_add, bfg_pool_ldr, bl_call,
                    0xf81f83a0u, /* stur x0, [x29, #-8] */
                    0x14000005u, /* b #+0x14 */
                    0xd503201fu, 0xd503201fu, 0xd503201fu, 0xd503201fu
                };
                for (size_t w = 0; w < LD_ICON_GLASS_CHILD_WORDS; w++) {
                    uintptr_t word_target = site + w * 4;
                    uint32_t curr = *(volatile uint32_t *)word_target;
                    if (curr == new_words[w]) {
                        patched_count++;
                        continue;
                    }
                    int rc = ld_patch_text_word(word_target, curr, new_words[w]);
                    if (rc == 0) {
                        ld_pin_code_pages_soft(word_target, 4);
                        ld_record_hook_site_words(word_target, 1u);
                        patched_count++;
                    } else {
                        ld_blog("icon glass %s child word %zu patch failed rc=%d", child_sites[s].sys_name, w, rc);
                    }
                }
            }
        } else {
            ld_blog("icon glass buildFolderGlass closure decode failed at sysb=%p; skipping child patches", (void *)sysb_rt);
        }

        int total_expected = (int)(sizeof container_bypass / sizeof *container_bypass + 2 * LD_ICON_GLASS_CHILD_WORDS);
        if (patched_count == total_expected) {
            g_icon_glass_container_patched = 1;
            ld_blog("icon glass material & container patches all %d sites OK (bfg=0x%lx)",
                    patched_count, (unsigned long)(bfg_fn ? bfg_fn - lib->elf_base : 0));
        } else {
            ld_blog("icon glass material & container patches partial: %d/%d", patched_count, total_expected);
        }
    }
    if(!g_icon_glass_state_logged) {
        g_icon_glass_state_logged=1;
        ld_blog("icon glass state enabled=%d icons=%d installed=%d radius=%d container=%d size=%.1f corner=%.1f",
                g_home_options.glass_enabled,g_home_options.glass_icons,g_icon_glass_installed,
                g_icon_glass_radius_installed,g_icon_glass_container_patched,
                g_home_options.glass_icon_size,g_home_options.glass_icon_corner);
    }
}

static void ld_widget_inventory_reset_once(void)
{
    if(g_widget_inventory_reset) return;
    int fd=open(LD_WIDGET_INVENTORY,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC|O_NOFOLLOW,0600);
    if(fd<0) return;
    struct stat st; int ok=fstat(fd,&st)==0 && S_ISREG(st.st_mode);
    if(close(fd)!=0) ok=0;
    if(ok) g_widget_inventory_reset=1;
}

static int (*g_orig_madvise)(void *addr, size_t length, int advice) = NULL;
static uint64_t g_madvise_guard_hits = 0;

static int repl_madvise(void *addr, size_t length, int advice)
{
    if (!g_orig_madvise) return 0;
    if ((advice != MADV_DONTNEED
#ifdef MADV_REMOVE
         && advice != MADV_REMOVE
#endif
        ) || length == 0 || !addr) {
        return g_orig_madvise(addr, length, advice);
    }
    static uintptr_t cached_page = 0;
    uintptr_t page = __atomic_load_n(&cached_page, __ATOMIC_RELAXED);
    if (!page) {
        long raw = sysconf(_SC_PAGESIZE);
        page = (raw > 0 && (raw & (raw - 1)) == 0) ? (uintptr_t)raw : 4096u;
        __atomic_store_n(&cached_page, page, __ATOMIC_RELAXED);
    }
    uintptr_t mask = ~(page - 1u);
    uintptr_t raw_start = (uintptr_t)addr;
    if (raw_start > UINTPTR_MAX - length - page) {
        return g_orig_madvise(addr, length, advice);
    }
    uintptr_t start = raw_start & mask;
    uintptr_t end = (raw_start + length + page - 1u) & mask;
    if (end <= start || !ld_range_has_protected_page_lockfree(start, end, mask)) {
        return g_orig_madvise(addr, length, advice);
    }

    size_t skipped = 0;
    int rc = 0;
    uintptr_t run_start = 0;
    for (uintptr_t cur = start; cur < end; cur += page) {
        if (ld_is_page_protected_lockfree(cur, mask)) {
            if (run_start) {
                int r = g_orig_madvise((void *)run_start, cur - run_start, advice);
                if (r != 0) rc = r;
                run_start = 0;
            }
            skipped++;
        } else if (!run_start) {
            run_start = cur;
        }
    }
    if (run_start) {
        int r = g_orig_madvise((void *)run_start, end - run_start, advice);
        if (r != 0) rc = r;
    }
    if (skipped > 0) {
        uint64_t hit = __atomic_add_fetch(&g_madvise_guard_hits, 1u, __ATOMIC_RELAXED);
        if (hit <= 16 || (hit & (hit - 1u)) == 0) {
            ld_blog("OS4 madvise guard #%llu: skipped %zu protected page(s) advice=%d range=%p+0x%zx",
                    (unsigned long long)hit, skipped, advice, addr, length);
        }
    }
    return rc;
}

static void ld_madvise_guard_install(const struct native_api *api)
{
    if (!api || !api->hook || g_orig_madvise) return;
    void *sym = dlsym(RTLD_DEFAULT, "madvise");
    if (!sym) {
        void *libc = dlopen("libc.so", RTLD_NOLOAD);
        if (libc) sym = dlsym(libc, "madvise");
    }
    if (!sym || !executable_range((uintptr_t)sym, 16)) {
        ld_blog("OS4 madvise guard unavailable sym=%p", sym);
        return;
    }
    int rc = api->hook(sym, (void *)repl_madvise, (void **)&g_orig_madvise);
    if (rc == 0 && g_orig_madvise) {
        pin_installed_hook((uintptr_t)sym);
    }
    ld_blog("OS4 madvise guard installed sym=%p rc=%d orig=%p", sym, rc, (void *)g_orig_madvise);
}

static int (*g_real_hook)(void *target, void *replace, void **original) = NULL;
static struct native_api g_guarded_api;

static int ld_guarded_hook(void *target, void *replace, void **original)
{
    if (!g_real_hook) return -1;
    int rc = g_real_hook(target, replace, original);
    if (rc == 0 && target) {
        ld_record_hook_site((uintptr_t)target);
    }
    return rc;
}

static void ld_install_dart_site_hook(const struct native_api *api, uintptr_t fn,
        uintptr_t start, uintptr_t site_vaddr, const uint32_t *words, size_t size,
        void *replace, void **orig)
{
    if (!fn || !orig || *orig || size < 16) return;
    uintptr_t site = 0;
    int had_pat = 0;
    if (site_vaddr >= start) {
        uintptr_t orig_delta = site_vaddr - start;
        if (orig_delta + 16 <= size) {
            had_pat = 1;
            const uint32_t *site_pat = (const uint32_t *)((const char *)words + orig_delta);
            for (size_t off = 0; off < 0x1000 && executable_range(fn + off, 16); off += 4) {
                if (ld_aot_match_words((const uint32_t *)(fn + off), site_pat, 4)) {
                    site = fn + off;
                    break;
                }
            }
        }
    }
    if (!site) {
        if (had_pat) {
            ld_blog("home options observer %lx skipped: site pattern not found in %p",
                    (unsigned long)site_vaddr, (void *)fn);
            return;
        }
        site = fn + (site_vaddr - start);
    }
    if (!executable_range(site, 16)) return;
    int status = api->hook((void *)site, replace, orig);
    if (status == 0 && *orig) pin_installed_hook(site);
    ld_blog("home options observer %lx installed at %p result=%d", (unsigned long)site_vaddr, (void *)site, status);
}

static void ld_install_os4_glass_filter_and_scope(const struct native_api *api, const ld_lib_info *lib)
{
    if (!api || !api->hook || !lib) return;
    if (g_orig_glass_filter && g_glass_scope_installed) return;
    uintptr_t v7_entry = ld_resolve_sym_or_aot(
        lib, g_home_options.glass_scope_targets_present,
        g_home_options.glass_scope_vaddr[4], g_home_options.glass_scope_size[4],
        LD_GLASS_FILTER_START, ld_glass_filter_words,
        sizeof ld_glass_filter_words / sizeof(uint32_t), "home_opt glass_v7");
    if (v7_entry && !g_orig_glass_filter) {
        ld_install_dart_site_hook(api, v7_entry, LD_GLASS_FILTER_START, LD_GLASS_FILTER_SITE,
                ld_glass_filter_words, sizeof ld_glass_filter_words,
                (void *)repl_glass_filter, &g_orig_glass_filter);
    }
    if ((g_home_options.glass_enabled || g_home_options.soft_glass_enabled) && !g_glass_scope_installed) {
        uintptr_t dock_light_start = 0, dock_light_end = 0;
        uintptr_t dock_dark_start = 0, dock_dark_end = 0;
        if (g_home_options.glass_observers_present) {
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.glass_obs_vaddr[0], &dock_light_start)) {
                dock_light_end = dock_light_start + (uintptr_t)g_home_options.glass_obs_size[0];
            }
            if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.glass_obs_vaddr[1], &dock_dark_start)) {
                dock_dark_end = dock_dark_start + (uintptr_t)g_home_options.glass_obs_size[1];
            }
        }
        ld_glass_scope_install(api, lib, v7_entry, g_scope_build_folder_glass,
                g_scope_sysa_start, g_scope_sysb_start,
                dock_light_start, dock_light_end, dock_dark_start, dock_dark_end);
    }
}

/* Mirror registration is scoped to the Dock manager, not the device/relay
 * service. Install only at restart when the feature is requested. Resolve
 * the named Dart method for the installed APK, without a pinned fallback. */
static void *g_orig_mirror_dock_visible __attribute__((used));
__attribute__((naked, used)) static void repl_mirror_dock_visible(void)
{
    __asm__ volatile("mov x0, x22\nret\n");
}

static void ld_install_mirror_shortcut(const struct native_api *api, const ld_lib_info *lib)
{
    if (!g_home_options.hide_mirror_shortcut || g_orig_mirror_dock_visible) return;
    uintptr_t target=0;
    size_t len=g_home_options.mirror_dock_visible_size;
    if (!g_home_options.mirror_dock_visible_vaddr || len<16 ||
        !ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.mirror_dock_visible_vaddr, &target) ||
        !executable_range(target, len) ||
        *(const uint32_t *)target != 0xa9bf79fdu) {
        ld_blog("OS4 mirror Dock callback unresolved; keeping stock behavior");
        return;
    }
    if (!ld_pin_code_pages_soft(target,16)) return;
    int rc=api->hook((void *)target,(void *)repl_mirror_dock_visible,&g_orig_mirror_dock_visible);
    if (rc==0 && g_orig_mirror_dock_visible) ld_blog("OS4 mirror Dock callback suppressed at %p",(void *)target);
    else ld_blog("OS4 mirror Dock callback hook failed rc=%d",rc);
}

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
    ld_folder_grid_install(api,&lib,g_home_options.folder_grid_cols,g_home_options.folder_grid_rows);
    ld_folder_size_install(api,&lib,&g_home_options);
    ld_install_icon_materials(api,&lib);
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
    ld_dock_geometry_install_shared(api,&lib);
    int any_glass = g_home_options.glass_enabled || g_home_options.soft_glass_enabled;
    int se_on = any_glass && g_home_options.prismal.continuous_corners;
    ld_prismal_glass_install_ex(api, g_home_options.glass_enabled,
                                &g_home_options.prismal);
    ld_prismal_publish_scoped_opts(&g_home_options.prismal, g_home_options.prismal_scopes);
    ld_superellipse_blur_install(se_on);
    ld_glass_superellipse_install(api, se_on,
                                  (float)g_home_options.large_folder_corner,
                                  (float)g_home_options.large_folder_2x1_corner,
                                  (float)g_home_options.prismal.widget_corner);
    ld_glass_filter_hook_install(api);
    ld_home_margins_install(api,&lib);
    ld_folder_layout_sync_install(api,&lib);
    ld_folder_open_fix_install(api,&lib);
    ld_dock_icon_size_install(api,&lib);
    if (g_installed) { update_layout_ready(); return; }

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

    uintptr_t pipe_fn = ld_resolve_sym_or_aot(
        &lib, g_home_options.home_opt_targets_present,
        g_home_options.home_opt_vaddr[1], g_home_options.home_opt_size[1],
        LD_HOME_PIPELINE_FUNCTION_OFFSET, ld_home_pipeline_words,
        sizeof ld_home_pipeline_words / sizeof(uint32_t), "home pipeline");
    if (pipe_fn && !g_orig_home_pipeline) {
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

    uintptr_t hw_fn = ld_resolve_sym_or_aot(
        &lib, g_home_options.home_opt_targets_present,
        g_home_options.home_opt_vaddr[2], g_home_options.home_opt_size[2],
        LD_HOME_WIDGET_FUNCTION_OFFSET, ld_home_widget_words,
        sizeof ld_home_widget_words / sizeof(uint32_t), "home widget");
    if (hw_fn && !g_orig_home_widget) {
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
    if (g_home_options.widget_geometry_targets_present &&
        g_home_options.widget_prevent_stretch_enabled &&
        !g_orig_home_widget_height && !g_orig_home_widget_content && !g_orig_home_widget_spec) {
        uintptr_t height_fn = 0, content_fn = 0, spec_fn = 0;
        uintptr_t height_site = 0, height_alloc = 0, content_site = 0, spec_site = 0;
        if (ld_vaddr_to_runtime(&lib, g_home_options.widget_geometry_vaddr[0], &height_fn) &&
                executable_range(height_fn, g_home_options.widget_geometry_size[0]) &&
                g_home_options.widget_geometry_size[0] >= 0x100u) {
            static const uint32_t height_alloc_words[] = {0xa9460341u, 0x91004021u, 0xeb01005fu};
            size_t hsz = g_home_options.widget_geometry_size[0];
            uintptr_t found_site = 0, found_alloc = 0;
            for (size_t off = 0x20; off + 16 <= hsz && off < 0x100; off += 4) {
                if (*(const uint32_t *)(height_fn + off) == 0xf81f83a0u) {
                    found_site = height_fn + off;
                    break;
                }
            }
            for (size_t off = 0x80; off + sizeof height_alloc_words + 0x30 <= hsz; off += 4) {
                if (memcmp((void *)(height_fn + off), height_alloc_words, sizeof height_alloc_words) == 0) {
                    found_alloc = height_fn + off;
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
            static const uint32_t size_stores[] = {0xfc5c83a0u, 0xfc007000u, 0xfc5d03a0u, 0xfc00f000u};
            size_t size = g_home_options.widget_geometry_size[1];
            for (size_t off = 0; off + sizeof size_stores <= size; off += 4) {
                if (memcmp((void *)(content_fn + off), size_stores, sizeof size_stores) == 0) {
                    content_site = content_fn + off;
                    break;
                }
            }
        }
        if (ld_vaddr_to_runtime(&lib, g_home_options.widget_geometry_vaddr[2], &spec_fn) &&
                executable_range(spec_fn, g_home_options.widget_geometry_size[2])) {
            static const uint32_t strides[] = {0xfc42b001u, 0xfc1c83a1u, 0xfc433002u, 0xfc1d03a2u};
            size_t size = g_home_options.widget_geometry_size[2];
            for (size_t off = 0; off + sizeof strides + 16 <= size; off += 4) {
                if (memcmp((void *)(spec_fn + off), strides, sizeof strides) == 0) {
                    spec_site = spec_fn + off + sizeof strides;
                    break;
                }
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
        {LD_HOME_INDICATOR_FUNCTION_OFFSET,LD_HOME_INDICATOR_HOOK_OFFSET,
            ld_home_indicator_words,sizeof ld_home_indicator_words,(void *)repl_home_indicator,&g_orig_home_indicator},
        {LD_DOCK_FUNCTION_SIZE_START,LD_DOCK_FUNCTION_SIZE_SITE,
            ld_dock_function_size_body,sizeof ld_dock_function_size_body,(void *)repl_dock_function_size,&g_orig_dock_function_size},
        {LD_DOCK_ICON_PADDING_START,LD_DOCK_ICON_PADDING_SITE,
            ld_dock_icon_padding_body,sizeof ld_dock_icon_padding_body,(void *)repl_dock_icon_padding,&g_orig_dock_icon_padding},
        {LD_DOCK_BOTTOM_START,LD_DOCK_BOTTOM_SITE,
            ld_dock_bottom_body,sizeof ld_dock_bottom_body,(void *)repl_dock_bottom,&g_orig_dock_bottom},
        {LD_DOCK_CONTAINER_HEIGHT_START,LD_DOCK_CONTAINER_HEIGHT_SITE,
            ld_dock_container_height_body,sizeof ld_dock_container_height_body,(void *)repl_dock_container_height,&g_orig_dock_container_height},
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
        uintptr_t fn = 0;
        if (i == 0 && g_home_options.glass_scope_targets_present) {
            fn = ld_resolve_sym_or_aot(
                &lib, 1, g_home_options.glass_scope_vaddr[4], g_home_options.glass_scope_size[4],
                home_hooks[i].start, (const uint32_t *)home_hooks[i].words,
                home_hooks[i].size / 4, "home_opt glass_v7");
        } else if (i == 4 && g_home_options.home_opt_targets_present) {
            /* When ws_margin_bottom is installed at prologue, it handles both
             * Workstation and Normal-mode dock.bottom; skip the duplicate mid-hook. */
            if (g_orig_ws_margin_bottom) continue;
            fn = ld_resolve_sym_scan_or_aot(
                &lib, 1, g_home_options.home_opt_vaddr[5], g_home_options.home_opt_size[5], 0x100u,
                home_hooks[i].start, (const uint32_t *)home_hooks[i].words,
                home_hooks[i].size / 4, "home_opt margin_bottom");
        } else if (g_home_options.home_opt_targets_present &&
                   (i == 2 || i == 3 || i == 6 || i == 7 || i == 8 || i == 9)) {
            /* When dock_bg_sync (_DockBackgroundViewState._syncSpringToTarget) is hooked
             * at prologue, it already handles all DockBgParams producers cleanly; skip
             * the brittle mid-function repl_dock_background / repl_dock_diff_bg hooks. */
            if ((i == 7 || i == 8) && g_orig_dock_bg_sync) continue;
            int opt_idx = (i == 2) ? 3 : (i == 3) ? 4 : (i == 6) ? 6 : (i == 7) ? 7 : (i == 8) ? 8 : 9;
            if (i == 2 && g_home_options.home_opt_vaddr[opt_idx]) {
                /* HotSeatsConstants2.calcScaledIconSize prologue may already be hooked by
                 * dock_icon_size.h; repl_dock_function_size hooks a mid-function site (+0x5c). */
                uintptr_t sym_rt = 0;
                if (ld_vaddr_to_runtime(&lib, (uintptr_t)g_home_options.home_opt_vaddr[opt_idx], &sym_rt) &&
                    executable_range(sym_rt, g_home_options.home_opt_size[opt_idx] >= 16u
                                             ? g_home_options.home_opt_size[opt_idx] : 16u)) {
                    fn = sym_rt;
                    ld_blog("home_opt[2] resolved via symbol at %p (vaddr 0x%lx)",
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
        if (i == 6 || i == 9) {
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
    if(!g_grid_cols || !g_grid_rows) return;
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
    int result = api->hook(site, (void *)repl_pad_rowcol_counts, &backup);
    if (result != 0 || !backup) {
        LOGE("PadRowColHandler hook failed result=%d backup=%p", result, backup);
        ld_blog("PadRowColHandler hook failed result=%d", result);
        return;
    }

    g_orig_pad_counts = backup;
    pin_installed_hook((uintptr_t)site);
    g_installed = true;
    LOGI("PadRowColHandler count authority installed");
    ld_blog("PadRowColHandler count authority installed");
    /* Observe active geometry; startup positions use the DTO load boundary. */
    uintptr_t filter = ld_resolve_sym_or_aot(
        &lib, g_home_options.layout_extra_targets_present,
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
            result = api->hook((void *)fsite, (void *)repl_filter_grid, &g_orig_filter_return);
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
    uintptr_t obs_targets[sizeof observers / sizeof *observers] = {0};
    /* Phase 1: resolve all targets before patching any prologue so twin/shared scans see clean code. */
    for (size_t i = 0; i < n_obs; i++) {
        if (*observers[i].orig) continue;
        uintptr_t target = 0;
        if (g_home_options.layout_targets_present &&
            (observers[i].vaddr == LD_DELETE_ITEM_VADDR || observers[i].vaddr == LD_SAVE_SINGLE_VADDR)) {
            size_t sym_idx = (observers[i].vaddr == LD_DELETE_ITEM_VADDR) ? 0 : 1;
            uintptr_t sym_rt = 0;
            size_t word_count = observers[i].size / sizeof(uint32_t);
            if (ld_vaddr_to_runtime(&lib, (uintptr_t)g_home_options.layout_vaddr[sym_idx], &sym_rt) &&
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
                    &lib, 1, g_home_options.layout_extra_vaddr[extra_idx],
                    g_home_options.layout_extra_size[extra_idx],
                    observers[i].vaddr, (const uint32_t *)observers[i].words,
                    observers[i].size / sizeof(uint32_t), "layout extra");
            } else if (extra_idx >= 0) {
                target = ld_resolve_sym_prologue_or_aot(
                    &lib, 1, g_home_options.layout_extra_vaddr[extra_idx],
                    g_home_options.layout_extra_size[extra_idx],
                    observers[i].vaddr, (const uint32_t *)observers[i].words,
                    observers[i].size / sizeof(uint32_t), "layout extra");
            }
        }
        if (!target) {
            target = ld_find_aot_pattern(&lib, observers[i].vaddr,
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
        result = api->hook((void *)target, observers[i].replace, observers[i].orig);
        if (result == 0 && *observers[i].orig) pin_installed_hook(target);
        ld_blog("layout observer %lx installed at %p result=%d", (unsigned long)observers[i].vaddr, (void *)target, result);
        if (observers[i].vaddr == LD_PROCESS_SCREEN_VADDR && result == 0) {
            uintptr_t mid_site = 0;
            uintptr_t resume_site = 0;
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
            if (mid_site && resume_site &&
                executable_range(mid_site, 16u) && executable_range(resume_site, 16u)) {
                g_process_resume = resume_site;
                int mid_result = api->hook((void *)mid_site, (void *)repl_process_mid, &g_orig_process_mid);
                g_layout_mid_ready = mid_result == 0 && g_orig_process_mid != NULL;
                if (g_layout_mid_ready) pin_installed_hook(mid_site);
                ld_blog("layout continuation installed at %p (resume=%p) result=%d",
                        (void *)mid_site, (void *)g_process_resume, mid_result);
            } else {
                g_layout_mid_ready = 0;
                ld_blog("layout continuation verification failed near target=%p", (void *)target);
            }
        }
    }
    uintptr_t orientation = ld_resolve_sym_or_aot(
        &lib, g_home_options.layout_extra_targets_present,
        g_home_options.layout_extra_vaddr[6], g_home_options.layout_extra_size[6],
        LD_ORIENTATION_VADDR, ld_orientation_words,
        sizeof ld_orientation_words / sizeof(uint32_t), "orientation");
    if (orientation && !g_orig_orientation && *(const uint32_t *)orientation == 0xa9bf79fdu) {
        backup = NULL;
        result = api->hook((void *)orientation, (void *)repl_orientation_observed, &backup);
        if (result == 0 && backup) {
            g_orig_orientation = backup;
            pin_installed_hook(orientation);
            ld_blog("orientation layout transaction installed at %p safety=%d", (void *)orientation, strict);
        }
    }
    update_layout_ready();
}

static void ld_read_proc_starttime(char *out, size_t cap) {
    if (!out || !cap) return;
    snprintf(out, cap, "0");
    FILE *sf = fopen("/proc/self/stat", "r");
    if (!sf) return;
    char buf[512];
    size_t n = fread(buf, 1, sizeof(buf) - 1, sf);
    fclose(sf);
    if (!n) return;
    buf[n] = '\0';
    const char *rp = strrchr(buf, ')');
    if (!rp) return;
    const char *p = rp + 1;
    int field = 0;
    while (*p) {
        while (*p == ' ') ++p;
        if (!*p) break;
        ++field;
        const char *start = p;
        while (*p && *p != ' ') ++p;
        if (field == 20) {
            size_t len = (size_t)(p - start);
            if (len >= cap) len = cap - 1;
            memcpy(out, start, len);
            out[len] = '\0';
            return;
        }
    }
}

static void ld_write_hook_status(void) {
    mkdir(LD_SM_EXT_DIR, 0770);
    const char *tmp = LD_SM_EXT_DIR "/hook_status.conf.tmp";
    const char *dst = LD_SM_EXT_DIR "/hook_status.conf";
    FILE *fp = fopen(tmp, "w");
    if (!fp) return;
    char starttime[32];
    ld_read_proc_starttime(starttime, sizeof(starttime));
    unsigned patch_total = 0, patch_intact = 0;
    ld_verify_hook_sites(&patch_total, &patch_intact);
    unsigned pin_locked = __atomic_load_n(&g_pin_locked_count, __ATOMIC_RELAXED);
    unsigned pin_enomem = __atomic_load_n(&g_pin_enomem_count, __ATOMIC_RELAXED);
    unsigned pin_failed = __atomic_load_n(&g_pin_failed_count, __ATOMIC_RELAXED);
    int glass_ok = g_os4_glass_installed ? 1 : 0;
    int icons_ok = g_icon_glass_installed ? 1 : 0;
    int radius_ok = (g_icon_glass_radius_installed && g_getstream_add_rt != 0) ? 1 : 0;
    int widgets_ok = (g_widget_init_miui_attr_installed && g_rv_hook_installed
            && g_pad_widget_glass_installed) ? 1 : 0;
    int grid_ok = g_layout_hooks_ready ? 1 : 0;
    int dock_ok = ((g_orig_dock_background != NULL || g_orig_dock_bg_sync != NULL)
            && g_orig_dock_spacing != NULL) ? 1 : 0;
    int divider_ok = (g_dp_inner_orig != NULL && g_dp_bg_orig != NULL) ? 1 : 0;
    int recents_ok = g_recents_blur_installed ? 1 : 0;
    int home_icons_ok = (g_home_options.icon_size_enabled && g_orig_home_pipeline != NULL) ? 1 : 0;
    int home_margins_ok = g_hm_cc_orig != NULL ? 1 : 0;
    int home_margins_state = __atomic_load_n(&g_hm_status, __ATOMIC_RELAXED);
    unsigned home_margins_hits = __atomic_load_n(&g_hm_context_hits, __ATOMIC_RELAXED);
    unsigned home_margins_scopes = __atomic_load_n(&g_hm_scope_mask, __ATOMIC_RELAXED);
    unsigned home_margins_dirs = __atomic_load_n(&g_hm_dir_mask, __ATOMIC_RELAXED);
    int big_folder_ok = g_folder_corner_drag_installed ? 1 : 0;
    int widget_1x1_ok = g_w1x1_menu_installed ? 1 : 0;
    int folder_cols_ready = (g_home_options.folder_grid_cols > 0 && g_folder_grid_cols > 0) ? 1 : 0;
    int folder_rows_ready = (g_home_options.folder_grid_rows > 0 && g_folder_grid_rows > 0) ? 1 : 0;
    int folder_grid_ok = ((g_home_options.folder_grid_cols <= 0 || folder_cols_ready)
            && (g_home_options.folder_grid_rows <= 0 || folder_rows_ready)
            && (folder_cols_ready || folder_rows_ready)) ? 1 : 0;
    int ws_hooks = __atomic_load_n(&g_ws_hooks_installed_count, __ATOMIC_ACQUIRE);
    int workstation_ok = ws_hooks > 0 ? 1 : 0;

    int boot_glass = (g_home_options.glass_enabled || g_home_options.soft_glass_enabled) ? 1 : 0;
    int boot_glass_icons = (boot_glass && g_home_options.glass_icons) ? 1 : 0;
    int boot_glass_icon_radius = (boot_glass_icons && g_home_options.glass_icon_corner > 0.0) ? 1 : 0;
    int boot_glass_widgets = (boot_glass && g_home_options.glass_widgets) ? 1 : 0;
    int boot_grid = (g_grid_cols > 0 && g_grid_rows > 0) ? 1 : 0;
    int boot_dock = g_home_options.dock.enabled ? 1 : 0;
    int boot_divider = 1;
    int boot_recents = (g_home_options.recents_blur_percent != 100
            || g_home_options.allapps_blur_percent != 100
            || g_home_options.ws_allapps_blur_percent != 100
            || g_home_options.folder_blur_percent != 100
            || g_home_options.shortcut_blur_percent != 100) ? 1 : 0;
    int boot_home_icons = g_home_options.icon_size_enabled ? 1 : 0;
    int boot_home_margins = ld_hm_has_any_offsets() ? 1 : 0;
    int boot_big_folder = g_home_options.big_folder_enabled ? 1 : 0;
    int boot_widget_1x1 = g_home_options.widget_1x1_to_2x2_enabled ? 1 : 0;
    int boot_folder_grid = (g_home_options.folder_grid_cols > 0
            || g_home_options.folder_grid_rows > 0) ? 1 : 0;
    int boot_workstation = g_home_options.ws.dock_custom ? 1 : 0;

    fprintf(fp,
            "pid=%d\n"
            "proc_starttime=%s\n"
            "pin_locked=%u\n"
            "pin_enomem=%u\n"
            "pin_failed=%u\n"
            "patch_total=%u\n"
            "patch_intact=%u\n"
            "glass=%d\n"
            "glass_icons=%d\n"
            "glass_icon_radius=%d\n"
            "glass_widgets=%d\n"
            "grid=%d\n"
            "dock=%d\n"
            "divider=%d\n"
            "recents=%d\n"
            "home_icons=%d\n"
            "home_margins=%d\n"
            "home_margins_state=%d\n"
            "home_margins_detail=%s\n"
            "home_margins_context_hits=%u\n"
            "home_margins_scope_mask=%u\n"
            "home_margins_dir_mask=%u\n"
            "big_folder=%d\n"
            "widget_1x1=%d\n"
            "frb_adapter=%d\n"
            "folder_grid=%d\n"
            "folder_cols_ready=%d\n"
            "folder_rows_ready=%d\n"
            "folder_open_fix=%d\n"
            "workstation=%d\n"
            "workstation_hooks=%d\n"
            "boot_glass=%d\n"
            "boot_glass_icons=%d\n"
            "boot_glass_icon_radius=%d\n"
            "boot_glass_widgets=%d\n"
            "boot_grid=%d\n"
            "boot_dock=%d\n"
            "boot_divider=%d\n"
            "boot_recents=%d\n"
            "boot_home_icons=%d\n"
            "boot_home_margins=%d\n"
            "boot_big_folder=%d\n"
            "boot_widget_1x1=%d\n"
            "boot_folder_grid=%d\n"
            "boot_workstation=%d\n",
            (int)getpid(), starttime,
            pin_locked, pin_enomem, pin_failed,
            patch_total, patch_intact,
            glass_ok, icons_ok, radius_ok, widgets_ok,
            grid_ok, dock_ok, divider_ok, recents_ok,
            home_icons_ok, home_margins_ok, home_margins_state,
            ld_hm_status_name(home_margins_state), home_margins_hits,
            home_margins_scopes, home_margins_dirs,
            big_folder_ok, widget_1x1_ok, ld_frb_adapter_ready(),
            folder_grid_ok, folder_cols_ready, folder_rows_ready,
            g_fof.installed_count,
            workstation_ok, ws_hooks,
            boot_glass, boot_glass_icons, boot_glass_icon_radius, boot_glass_widgets,
            boot_grid, boot_dock, boot_divider, boot_recents,
            boot_home_icons, boot_home_margins, boot_big_folder, boot_widget_1x1,
            boot_folder_grid, boot_workstation);
    fclose(fp);
    rename(tmp, dst);
}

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
            || g_home_options.folder_grid_cols > 0 || g_home_options.folder_grid_rows > 0
            || g_home_options.dock.enabled || g_home_options.ws.dock_custom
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
            || ld_hm_has_any_offsets()))
        install_grid_hook_unlocked(api);
    if (app_loaded) ld_write_hook_status();
    ld_rust_release_debugdata_cache();
    if((g_installed || g_os4_glass_installed || g_hm_cc_orig != NULL) && !g_trace_started) {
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
            ld_prismal_glass_install_ex(g_api, g_home_options.glass_enabled,
                                        &g_home_options.prismal);
            ld_superellipse_blur_install(se_on);
            ld_glass_superellipse_install(g_api, se_on,
                                          (float)g_home_options.large_folder_corner,
                                          (float)g_home_options.large_folder_2x1_corner,
                                          (float)g_home_options.prismal.widget_corner);
            ld_glass_filter_hook_install(g_api);
            pthread_mutex_unlock(&g_install_lock);
        }
        else if(!strcmp(base,"librust_maml_sdk.so")) {
            pthread_mutex_lock(&g_install_lock);
            ld_widget_inventory_reset_once();
            (void)ld_maml_install(g_api);
            pthread_mutex_unlock(&g_install_lock);
        }
    }
}

static void *trace_thread(void *unused)
{
    (void)unused;
    unsigned last_calls = 0, last_glass_calls = 0;
    unsigned last_pipeline[4]={0};
    int light_sample_reported=0;
    int last_hm_state = __atomic_load_n(&g_hm_status, __ATOMIC_RELAXED);
    int last_hm_hit_seen = __atomic_load_n(&g_hm_context_hits, __ATOMIC_RELAXED) > 0 ? 1 : 0;
    unsigned last_hm_scopes = __atomic_load_n(&g_hm_scope_mask, __ATOMIC_RELAXED);
    unsigned last_hm_dirs = __atomic_load_n(&g_hm_dir_mask, __ATOMIC_RELAXED);
    unsigned idle_ticks = 0;
    for (;;) {
        int dirty = 0;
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
        const char *labels[4]={"Dock.light","Dock.dark","ImageFilter.glass","LightConfig.applyTo"};
        for(size_t i=0;i<4;i++) {
            if(!(g_os4_pipeline_mask & (1u<<i))) continue;
            unsigned now=__atomic_load_n(&g_os4_pipeline_counts[i],__ATOMIC_RELAXED);
            if(last_pipeline[i]==0 && now>0) {
                last_pipeline[i]=now;
                dirty = 1;
                ld_blog("OS4 glass pipeline %s calls=%u",labels[i],now);
            }
        }
        (void)light_sample_reported;
        if (dirty) {
            idle_ticks = 0;
        } else {
            idle_ticks++;
        }
        if (idle_ticks < 6u) usleep(500000);
        else if (idle_ticks < 12u) sleep(2);
        else break;
    }
    return NULL;
}

__attribute__((visibility("default"), used))
on_library_loaded_t native_init(struct native_api *api)
{
    if (!os4_is_launcher_process()) return NULL;
    ld_blog("native_init enter pid=%d", (int)getpid());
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
    ld_prismal_glass_install_ex(g_api, g_home_options.glass_enabled,
                                &g_home_options.prismal);
    pthread_mutex_unlock(&g_install_lock);
    install_grid_hook(g_api);
    return on_library_loaded;
}
