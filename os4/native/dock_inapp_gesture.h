/*
 * OS4 In-App Floating Dock Gesture Disable Hook (included by native_entry.c).
 *
 * Hooks GlobalHotseatWindowManager.isDockGestureEnabled:
 *   When dock_disable_in_app_gesture=1, returns Dart `false` (x22 + 0x30) so
 *   swiping up from the bottom inside apps no longer pulls up the Floating Dock
 *   and instead enters the standard Recents / Home gesture immediately.
 *
 * Supports live mtime hot-reload from /data/user/0/com.miui.home/files/liquiddock-native.conf.
 */
#ifndef LIQUIDDOCK_DOCK_INAPP_GESTURE_H
#define LIQUIDDOCK_DOCK_INAPP_GESTURE_H

static void *g_dig_orig __attribute__((used));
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

static void __attribute__((naked)) repl_dock_inapp_gesture(void)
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
        "adrp x16, g_dig_orig\n\t"
        "ldr x16, [x16, :lo12:g_dig_orig]\n\t"
        "br x16\n\t"
    );
}

static void ld_install_dock_inapp_gesture(const struct native_api *api, const ld_lib_info *lib)
{
    static int installed = 0;
    if (installed || !api || !api->hook || !lib) return;
    if (!g_home_options.dock_inapp_gesture_present ||
        !g_home_options.dock_inapp_gesture_vaddr ||
        g_home_options.dock_inapp_gesture_size < 16u) {
        return;
    }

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

    uintptr_t fn = 0;
    if (!ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.dock_inapp_gesture_vaddr, &fn) ||
        !executable_range(fn, 16u)) {
        ld_blog("dock in-app gesture hook skipped: non-exec 0x%llx",
                (unsigned long long)fn);
        return;
    }
    void *backup = NULL;
    int rc = ld_pin_code_pages_soft(fn, 16)
        ? api->hook((void *)fn, (void *)repl_dock_inapp_gesture, &backup)
        : -1;
    if (rc == 0 && backup) {
        g_dig_orig = backup;
        installed = 1;
        pin_installed_hook(fn);
        ld_blog("dock in-app gesture hook installed at 0x%llx disabled=%d",
                (unsigned long long)fn, g_home_options.dock_disable_in_app_gesture);
    } else {
        ld_blog("dock in-app gesture hook failed rc=%d at 0x%llx",
                rc, (unsigned long long)fn);
    }
}

#endif /* LIQUIDDOCK_DOCK_INAPP_GESTURE_H */
