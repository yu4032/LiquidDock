/*
 * OS4 In-App Floating Dock Gesture Disable Hook (included by native_entry.c).
 *
 * Hooks 4 Dart AOT functions when dock_disable_in_app_gesture=1:
 *   0. GlobalHotseatWindowManager.isDockGestureEnabled -> returns Dart false (x22 + 0x30)
 *      so bottom swipe-up skips Pad dock height and enters Recents/Home immediately.
 *   1. AppState.handleEvent -> consumes GestureStarted (CID dynamically decoded from
 *      AppState.handleEvent's own `ubfx x1, x1, #12, #20; cmp x1, #imm12`) and returns
 *      Dart true (x22 + 0x20), preventing Floating Dock from promoting to AboveApp or
 *      entering gesture-follow state.
 *   2. AppState._handleScroll -> returns Dart null (x22) immediately (belt-and-suspenders).
 *   3. AppState._handleRelease -> returns Dart null (x22) immediately (prevents snapping
 *      Floating Dock open on gesture cancel or release).
 *
 * Supports live mtime hot-reload from /data/user/0/com.miui.home/files/liquiddock-native.conf.
 */
#ifndef LIQUIDDOCK_DOCK_INAPP_GESTURE_H
#define LIQUIDDOCK_DOCK_INAPP_GESTURE_H

static void *g_dig_orig_enabled __attribute__((used));
static void *g_dig_orig_handle_event __attribute__((used));
static void *g_dig_orig_handle_scroll __attribute__((used));
static void *g_dig_orig_handle_release __attribute__((used));
static uint32_t g_dig_gesture_started_cid __attribute__((used));
static int g_dig_disabled __attribute__((used));
static pthread_mutex_t g_dig_lock = PTHREAD_MUTEX_INITIALIZER;
static time_t g_dig_conf_mtime;
static long g_dig_conf_nsec;

static int ld_dig_is_disabled(void) __attribute__((used));
static int ld_dig_is_disabled(void)
{
    const char *path = "/data/user/0/com.miui.home/files/liquiddock-native.conf";
    struct stat st;
    if (stat(path, &st) == 0 &&
        (st.st_mtime != g_dig_conf_mtime || st.st_mtim.tv_nsec != g_dig_conf_nsec)) {
        pthread_mutex_lock(&g_dig_lock);
        if (st.st_mtime != g_dig_conf_mtime || st.st_mtim.tv_nsec != g_dig_conf_nsec) {
            FILE *fp = fopen(path, "r");
            if (fp) {
                int disabled = 0;
                char line[256];
                while (fgets(line, sizeof line, fp)) {
                    if (strncmp(line, "dock_disable_in_app_gesture=", 28) == 0) {
                        disabled = (line[28] == '1') ? 1 : 0;
                    }
                }
                fclose(fp);
                __atomic_store_n(&g_dig_disabled, disabled, __ATOMIC_RELEASE);
                g_dig_conf_mtime = st.st_mtime;
                g_dig_conf_nsec = st.st_mtim.tv_nsec;
            }
        }
        pthread_mutex_unlock(&g_dig_lock);
    }
    return __atomic_load_n(&g_dig_disabled, __ATOMIC_ACQUIRE);
}

static int ld_dig_should_swallow_event(uintptr_t event_obj, uintptr_t null_obj) __attribute__((used));
static int ld_dig_should_swallow_event(uintptr_t event_obj, uintptr_t null_obj)
{
    if (!ld_dig_is_disabled()) return 0;
    uint32_t target_cid = g_dig_gesture_started_cid;
    if (!target_cid || !event_obj || event_obj == null_obj || !(event_obj & 1u)) return 0;
    uint32_t hdr = ld_heap_u32(event_obj, (size_t)-1);
    uint32_t cid = (hdr >> 12) & 0xfffffu;
    return (cid == target_cid) ? 1 : 0;
}

static uint32_t ld_dig_decode_gesture_started_cid(uintptr_t fn, size_t sz)
{
    if (!fn || sz < 0x80u || !executable_range(fn, 0x100u)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = (sz < 0x100u ? sz : 0x100u) / 4u;
    for (size_t i = 0; i + 2 < n; i++) {
        /* ubfx x1, x1, #12, #20 -> 0xd34c7c21 */
        if (w[i] == 0xd34c7c21u) {
            size_t lim = (i + 4 < n) ? (i + 4) : n;
            for (size_t j = i + 1; j < lim; j++) {
                /* cmp x1, #imm12 -> (w & 0xffc003ff) == 0xf100003f */
                if ((w[j] & 0xffc003ffu) == 0xf100003fu) {
                    return (w[j] >> 10) & 0xfffu;
                }
            }
        }
    }
    return 0;
}

static void __attribute__((naked)) repl_dock_inapp_enabled(void)
{
    __asm__ volatile(
        "stp x29, x30, [sp, #-96]!\n\t"
        "stp x0, x1, [sp, #16]\n\t"
        "stp x2, x3, [sp, #32]\n\t"
        "stp x4, x5, [sp, #48]\n\t"
        "stp x15, x22, [sp, #64]\n\t"
        "stp x26, x27, [sp, #80]\n\t"
        "bl ld_dig_is_disabled\n\t"
        "mov w16, w0\n\t"
        "ldp x26, x27, [sp, #80]\n\t"
        "ldp x15, x22, [sp, #64]\n\t"
        "ldp x4, x5, [sp, #48]\n\t"
        "ldp x2, x3, [sp, #32]\n\t"
        "ldp x0, x1, [sp, #16]\n\t"
        "ldp x29, x30, [sp], #96\n\t"
        "cbz w16, 1f\n\t"
        "add x0, x22, #0x30\n\t"
        "ret\n\t"
        "1:\n\t"
        "adrp x16, g_dig_orig_enabled\n\t"
        "ldr x16, [x16, :lo12:g_dig_orig_enabled]\n\t"
        "br x16\n\t"
    );
}

static void __attribute__((naked)) repl_dock_inapp_handle_event(void)
{
    __asm__ volatile(
        "stp x29, x30, [sp, #-96]!\n\t"
        "stp x0, x1, [sp, #16]\n\t"
        "stp x2, x3, [sp, #32]\n\t"
        "stp x4, x5, [sp, #48]\n\t"
        "stp x15, x22, [sp, #64]\n\t"
        "stp x26, x27, [sp, #80]\n\t"
        "mov x0, x2\n\t"
        "mov x1, x22\n\t"
        "bl ld_dig_should_swallow_event\n\t"
        "mov w16, w0\n\t"
        "ldp x26, x27, [sp, #80]\n\t"
        "ldp x15, x22, [sp, #64]\n\t"
        "ldp x4, x5, [sp, #48]\n\t"
        "ldp x2, x3, [sp, #32]\n\t"
        "ldp x0, x1, [sp, #16]\n\t"
        "ldp x29, x30, [sp], #96\n\t"
        "cbz w16, 1f\n\t"
        "add x0, x22, #0x20\n\t"
        "ret\n\t"
        "1:\n\t"
        "adrp x16, g_dig_orig_handle_event\n\t"
        "ldr x16, [x16, :lo12:g_dig_orig_handle_event]\n\t"
        "br x16\n\t"
    );
}

static void __attribute__((naked)) repl_dock_inapp_handle_scroll(void)
{
    __asm__ volatile(
        "stp x29, x30, [sp, #-128]!\n\t"
        "stp x0, x1, [sp, #16]\n\t"
        "stp x2, x3, [sp, #32]\n\t"
        "stp x4, x5, [sp, #48]\n\t"
        "stp x15, x22, [sp, #64]\n\t"
        "stp x26, x27, [sp, #80]\n\t"
        "stp q0, q1, [sp, #96]\n\t"
        "bl ld_dig_is_disabled\n\t"
        "mov w16, w0\n\t"
        "ldp q0, q1, [sp, #96]\n\t"
        "ldp x26, x27, [sp, #80]\n\t"
        "ldp x15, x22, [sp, #64]\n\t"
        "ldp x4, x5, [sp, #48]\n\t"
        "ldp x2, x3, [sp, #32]\n\t"
        "ldp x0, x1, [sp, #16]\n\t"
        "ldp x29, x30, [sp], #128\n\t"
        "cbz w16, 1f\n\t"
        "mov x0, x22\n\t"
        "ret\n\t"
        "1:\n\t"
        "adrp x16, g_dig_orig_handle_scroll\n\t"
        "ldr x16, [x16, :lo12:g_dig_orig_handle_scroll]\n\t"
        "br x16\n\t"
    );
}

static void __attribute__((naked)) repl_dock_inapp_handle_release(void)
{
    __asm__ volatile(
        "stp x29, x30, [sp, #-128]!\n\t"
        "stp x0, x1, [sp, #16]\n\t"
        "stp x2, x3, [sp, #32]\n\t"
        "stp x4, x5, [sp, #48]\n\t"
        "stp x15, x22, [sp, #64]\n\t"
        "stp x26, x27, [sp, #80]\n\t"
        "stp q0, q1, [sp, #96]\n\t"
        "bl ld_dig_is_disabled\n\t"
        "mov w16, w0\n\t"
        "ldp q0, q1, [sp, #96]\n\t"
        "ldp x26, x27, [sp, #80]\n\t"
        "ldp x15, x22, [sp, #64]\n\t"
        "ldp x4, x5, [sp, #48]\n\t"
        "ldp x2, x3, [sp, #32]\n\t"
        "ldp x0, x1, [sp, #16]\n\t"
        "ldp x29, x30, [sp], #128\n\t"
        "cbz w16, 1f\n\t"
        "mov x0, x22\n\t"
        "ret\n\t"
        "1:\n\t"
        "adrp x16, g_dig_orig_handle_release\n\t"
        "ldr x16, [x16, :lo12:g_dig_orig_handle_release]\n\t"
        "br x16\n\t"
    );
}

static int ld_dig_hook_one(const struct native_api *api, const ld_lib_info *lib,
                           uint64_t vaddr, size_t sz, void *repl, void **orig_out)
{
    uintptr_t fn = 0;
    if (!vaddr || sz < 16u ||
        !ld_vaddr_to_runtime(lib, (uintptr_t)vaddr, &fn) ||
        !executable_range(fn, 16u)) {
        return 0;
    }
    void *backup = NULL;
    if (ld_pin_code_pages_soft(fn, 16) &&
        api->hook((void *)fn, repl, &backup) == 0 && backup) {
        *orig_out = backup;
        pin_installed_hook(fn);
        return 1;
    }
    return 0;
}

static void ld_install_dock_inapp_gesture(const struct native_api *api, const ld_lib_info *lib)
{
    static int installed = 0;
    if (installed || !api || !api->hook || !lib) return;
    int n = g_home_options.dock_inapp_gesture_present;
    if (n <= 0) return;

    __atomic_store_n(&g_dig_disabled,
                     g_home_options.dock_disable_in_app_gesture ? 1 : 0,
                     __ATOMIC_RELEASE);
    {
        struct stat st;
        if (stat("/data/user/0/com.miui.home/files/liquiddock-native.conf", &st) == 0) {
            g_dig_conf_mtime = st.st_mtime;
            g_dig_conf_nsec = st.st_mtim.tv_nsec;
        }
    }

    int ok_en = ld_dig_hook_one(api, lib,
        g_home_options.dock_inapp_gesture_vaddr[0],
        g_home_options.dock_inapp_gesture_size[0],
        (void *)repl_dock_inapp_enabled, &g_dig_orig_enabled);

    int ok_ev = 0, ok_sc = 0, ok_rl = 0;
    if (n >= 2 && g_home_options.dock_inapp_gesture_vaddr[1]) {
        uintptr_t ev_fn = 0;
        if (ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.dock_inapp_gesture_vaddr[1], &ev_fn)) {
            uint32_t cid = ld_dig_decode_gesture_started_cid(ev_fn, g_home_options.dock_inapp_gesture_size[1]);
            if (cid) {
                g_dig_gesture_started_cid = cid;
                ok_ev = ld_dig_hook_one(api, lib,
                    g_home_options.dock_inapp_gesture_vaddr[1],
                    g_home_options.dock_inapp_gesture_size[1],
                    (void *)repl_dock_inapp_handle_event, &g_dig_orig_handle_event);
            }
        }
    }
    if (n >= 3) {
        ok_sc = ld_dig_hook_one(api, lib,
            g_home_options.dock_inapp_gesture_vaddr[2],
            g_home_options.dock_inapp_gesture_size[2],
            (void *)repl_dock_inapp_handle_scroll, &g_dig_orig_handle_scroll);
    }
    if (n >= 4) {
        ok_rl = ld_dig_hook_one(api, lib,
            g_home_options.dock_inapp_gesture_vaddr[3],
            g_home_options.dock_inapp_gesture_size[3],
            (void *)repl_dock_inapp_handle_release, &g_dig_orig_handle_release);
    }

    if (ok_en || ok_ev || ok_sc || ok_rl) installed = 1;
    ld_blog("dock in-app gesture hooks installed: en=%d ev=%d(cid=0x%x) sc=%d rl=%d disabled=%d",
            ok_en, ok_ev, g_dig_gesture_started_cid, ok_sc, ok_rl,
            g_home_options.dock_disable_in_app_gesture);
}

#endif /* LIQUIDDOCK_DOCK_INAPP_GESTURE_H */
