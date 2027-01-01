#ifndef LD_DOCK_RECENTS_FILTER_H
#define LD_DOCK_RECENTS_FILTER_H

#include <ctype.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "dart_heap.h"
#include "dart_observer.h"
#include "dart_field_offsets.h"
#include "executable_range.h"
#include "grid_conf_types.h"
#include "lib_base.h"

#define LD_DRF_MAX_BLACKLIST 256u
#define LD_DRF_MAX_PKG_LEN   128u
#define LD_CID_ONE_BYTE_STR  0x5eu
#define LD_CID_TWO_BYTE_STR  0x5fu

struct ld_drf_offsets {
    int ready;
    size_t card_multi;
    size_t card_t1;
    size_t card_t2;
    size_t task_key;
    size_t key_intent;
    size_t intent_comp;
    size_t comp_pkg;
    size_t task_fallback;
    size_t intent_pkg;
};

static struct ld_drf_offsets g_drf_off;
static pthread_mutex_t g_drf_lock = PTHREAD_MUTEX_INITIALIZER;
static char g_drf_blacklist[LD_DRF_MAX_BLACKLIST][LD_DRF_MAX_PKG_LEN];
static volatile uint32_t g_drf_blacklist_count;
static volatile int g_drf_hide_all;
static time_t g_drf_conf_mtime;
static long g_drf_conf_nsec;
static int g_drf_installed;

static uintptr_t g_drf_build_rec_start;
static uintptr_t g_drf_build_rec_end;
static void *g_orig_drf_max_count __attribute__((used));
static void *g_orig_drf_has_pending __attribute__((used));
static void *g_orig_drf_all_pending __attribute__((used));

static void ld_drf_parse_blacklist_csv_locked(const char *csv)
{
    uint32_t cnt = 0;
    if (csv && *csv) {
        const char *p = csv;
        while (*p && cnt < LD_DRF_MAX_BLACKLIST) {
            while (*p == ',' || *p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
            if (!*p) break;
            const char *start = p;
            while (*p && *p != ',' && *p != '\r' && *p != '\n') p++;
            size_t len = (size_t)(p - start);
            while (len > 0 && (start[len - 1] == ' ' || start[len - 1] == '\t')) len--;
            if (len > 0 && len < LD_DRF_MAX_PKG_LEN) {
                memcpy(g_drf_blacklist[cnt], start, len);
                g_drf_blacklist[cnt][len] = '\0';
                cnt++;
            }
        }
    }
    __atomic_store_n(&g_drf_blacklist_count, cnt, __ATOMIC_RELEASE);
}

static void ld_drf_maybe_reload(void)
{
    const char *path = "/data/user/0/com.miui.home/files/liquiddock-native.conf";
    struct stat st;
    if (stat(path, &st) != 0) return;
    if (st.st_mtime == g_drf_conf_mtime && st.st_mtim.tv_nsec == g_drf_conf_nsec) return;

    pthread_mutex_lock(&g_drf_lock);
    if (st.st_mtime == g_drf_conf_mtime && st.st_mtim.tv_nsec == g_drf_conf_nsec) {
        pthread_mutex_unlock(&g_drf_lock);
        return;
    }
    FILE *fp = fopen(path, "r");
    if (fp) {
        int hide_all = 0;
        char bl_buf[4096];
        bl_buf[0] = '\0';
        char line[4200];
        while (fgets(line, sizeof line, fp)) {
            if (strncmp(line, "dock_hide_recent_tasks=", 23) == 0) {
                hide_all = (line[23] == '1') ? 1 : 0;
            } else if (strncmp(line, "dock_recent_blacklist=", 22) == 0) {
                const char *v = line + 22;
                size_t len = strcspn(v, "\r\n");
                if (len >= sizeof bl_buf) len = sizeof bl_buf - 1;
                memcpy(bl_buf, v, len);
                bl_buf[len] = '\0';
            }
        }
        fclose(fp);
        __atomic_store_n(&g_drf_hide_all, hide_all, __ATOMIC_RELEASE);
        ld_drf_parse_blacklist_csv_locked(bl_buf);
        g_drf_conf_mtime = st.st_mtime;
        g_drf_conf_nsec = st.st_mtim.tv_nsec;
    }
    pthread_mutex_unlock(&g_drf_lock);
}

static int ld_drf_decode_offsets(uintptr_t fn, size_t sz)
{
    if (!fn || sz < 0x200u || !executable_range(fn, sz)) return 0;
    const uint32_t *w = (const uint32_t *)fn;
    size_t n = sz / 4u;
    struct ld_drf_offsets o;
    memset(&o, 0, sizeof o);
    /* Sequence of ldur wRt, [xRn, #imm9] in HotSeatsRecentsProvider._allAppsPendingUninstall:
     *   card_multi: w1 = [x0 + 0x23]
     *   card_t1:    w4 = [x0 + 0x0f]
     *   card_t2:    w3 = [x0 + 0x1b]
     *   (inside task loop):
     *   task_key:      w1 = [x0 + 0x07]
     *   key_intent:    w2 = [x1 + 0x1f]
     *   intent_comp:   w3 = [x2 + 0x1f]
     *   comp_pkg:      w4 = [x3 + 0x07]
     *   task_fallback: w3 = [x0 + 0x7f]
     *   intent_pkg:    w0 = [x2 + 0x23]
     */
    size_t loop_start = 0;
    for (size_t i = 0; i < n; i++) {
        if ((w[i] & 0xffe00c00u) != 0xb8400000u) continue;
        uint32_t rt = w[i] & 31u;
        uint32_t rn = (w[i] >> 5) & 31u;
        int imm = (int)((w[i] >> 12) & 0x1ffu);
        if (imm & 0x100) imm -= 0x200;
        if (rn == 29u || imm < 7 || imm > 0x1ff) continue;
        if (!o.card_multi && rt == 1u && rn == 0u) {
            o.card_multi = (size_t)imm;
        } else if (o.card_multi && !o.card_t1 && rt == 4u && rn == 0u) {
            o.card_t1 = (size_t)imm;
        } else if (o.card_t1 && !o.card_t2 && rt == 3u && rn == 0u) {
            o.card_t2 = (size_t)imm;
            loop_start = i + 1;
            break;
        }
    }
    if (!o.card_multi || !o.card_t1 || !o.card_t2) return 0;

    for (size_t i = loop_start; i + 6 < n; i++) {
        if ((w[i] & 0xffe00c00u) != 0xb8400000u) continue;
        uint32_t rt0 = w[i] & 31u, rn0 = (w[i] >> 5) & 31u;
        int imm0 = (int)((w[i] >> 12) & 0x1ffu);
        if (imm0 & 0x100) imm0 -= 0x200;
        if (rt0 != 1u || rn0 != 0u || imm0 < 7 || imm0 > 0x40) continue;
        /* Look ahead for w2=[x1+off], w3=[x2+off], w4=[x3+off] */
        size_t key_int = 0, int_comp = 0, comp_pkg = 0, t_fb = 0, int_pkg = 0;
        size_t lim = (i + 48 < n) ? (i + 48) : n;
        for (size_t j = i + 1; j < lim; j++) {
            if ((w[j] & 0xffe00c00u) != 0xb8400000u) continue;
            uint32_t rt = w[j] & 31u, rn = (w[j] >> 5) & 31u;
            int imm = (int)((w[j] >> 12) & 0x1ffu);
            if (imm & 0x100) imm -= 0x200;
            if (rn == 29u || imm < 7 || imm > 0x1ff) continue;
            if (!key_int && rt == 2u && rn == 1u) key_int = (size_t)imm;
            else if (key_int && !int_comp && rt == 3u && rn == 2u) int_comp = (size_t)imm;
            else if (int_comp && !comp_pkg && rt == 4u && rn == 3u) comp_pkg = (size_t)imm;
            else if (comp_pkg && !t_fb && rt == 3u && rn == 0u && imm >= 0x20) t_fb = (size_t)imm;
            else if (t_fb && !int_pkg && rt == 0u && rn == 2u) { int_pkg = (size_t)imm; break; }
        }
        if (key_int && int_comp && comp_pkg && t_fb && int_pkg) {
            o.task_key = (size_t)imm0;
            o.key_intent = key_int;
            o.intent_comp = int_comp;
            o.comp_pkg = comp_pkg;
            o.task_fallback = t_fb;
            o.intent_pkg = int_pkg;
            o.ready = 1;
            g_drf_off = o;
            return 1;
        }
    }
    return 0;
}

static int ld_drf_read_dart_pkg(uintptr_t s, char *out, size_t cap)
{
    if (!s || !(s & 1u) || cap < 2) return 0;
    uint32_t hdr = ld_heap_u32(s, (size_t)-1);
    uint32_t cid = (hdr >> 12) & 0xfffffu;
    if (cid != LD_CID_ONE_BYTE_STR && cid != LD_CID_TWO_BYTE_STR) return 0;
    int32_t len = (int32_t)ld_heap_u32(s, 0x7u) >> 1;
    if (len <= 0 || (size_t)len >= cap) return 0;
    if (cid == LD_CID_ONE_BYTE_STR) {
        if (!ld_read_heap(s + 0xfu, out, (size_t)len)) return 0;
        out[len] = '\0';
    } else {
        uint16_t tmp[LD_DRF_MAX_PKG_LEN];
        if ((size_t)len >= LD_DRF_MAX_PKG_LEN) return 0;
        if (!ld_read_heap(s + 0xfu, tmp, (size_t)len * 2u)) return 0;
        for (int32_t i = 0; i < len; i++) {
            if (tmp[i] == 0 || tmp[i] > 0x7fu) return 0;
            out[i] = (char)tmp[i];
        }
        out[len] = '\0';
    }
    return 1;
}

static int ld_drf_pkg_in_blacklist(const char *pkg)
{
    if (!pkg || !*pkg) return 0;
    uint32_t cnt = __atomic_load_n(&g_drf_blacklist_count, __ATOMIC_ACQUIRE);
    if (!cnt) return 0;
    pthread_mutex_lock(&g_drf_lock);
    cnt = __atomic_load_n(&g_drf_blacklist_count, __ATOMIC_RELAXED);
    int hit = 0;
    for (uint32_t i = 0; i < cnt && i < LD_DRF_MAX_BLACKLIST; i++) {
        if (strcmp(g_drf_blacklist[i], pkg) == 0) {
            hit = 1;
            break;
        }
    }
    pthread_mutex_unlock(&g_drf_lock);
    return hit;
}

static int ld_drf_task_is_blacklisted(struct ld_dart_context *c, uintptr_t task)
{
    uintptr_t null_obj = c->x[22];
    if (!task || task == null_obj || !(task & 1u)) return 0;
    uintptr_t pkg_obj = 0;
    uintptr_t key = ld_heap_pointer(c, task, g_drf_off.task_key);
    uintptr_t intent = (key && key != null_obj) ? ld_heap_pointer(c, key, g_drf_off.key_intent) : 0;
    if (intent && intent != null_obj) {
        uintptr_t comp = ld_heap_pointer(c, intent, g_drf_off.intent_comp);
        if (comp && comp != null_obj) {
            pkg_obj = ld_heap_pointer(c, comp, g_drf_off.comp_pkg);
        }
    }
    if (!pkg_obj || pkg_obj == null_obj) {
        uintptr_t fb = ld_heap_pointer(c, task, g_drf_off.task_fallback);
        if (fb && fb != null_obj) {
            pkg_obj = ld_heap_pointer(c, fb, g_drf_off.comp_pkg);
        }
    }
    if ((!pkg_obj || pkg_obj == null_obj) && intent && intent != null_obj) {
        pkg_obj = ld_heap_pointer(c, intent, g_drf_off.intent_pkg);
    }
    if (!pkg_obj || pkg_obj == null_obj) return 0;
    char pkg[LD_DRF_MAX_PKG_LEN];
    if (!ld_drf_read_dart_pkg(pkg_obj, pkg, sizeof pkg)) return 0;
    return ld_drf_pkg_in_blacklist(pkg);
}

__attribute__((used)) static int ld_drf_should_hide_all(void)
{
    ld_drf_maybe_reload();
    return __atomic_load_n(&g_drf_hide_all, __ATOMIC_ACQUIRE) ? 1 : 0;
}

__attribute__((used)) static int ld_drf_force_has_pending(uintptr_t lr)
{
    ld_drf_maybe_reload();
    if (!__atomic_load_n(&g_drf_blacklist_count, __ATOMIC_ACQUIRE)) return 0;
    return (lr >= g_drf_build_rec_start && lr < g_drf_build_rec_end) ? 1 : 0;
}

__attribute__((used)) static int ld_drf_is_card_blacklisted(struct ld_dart_context *c)
{
    ld_drf_maybe_reload();
    if (!g_drf_off.ready || !__atomic_load_n(&g_drf_blacklist_count, __ATOMIC_ACQUIRE)) return 0;
    uintptr_t card = c->x[2];
    uintptr_t null_obj = c->x[22];
    if (!card || card == null_obj || !(card & 1u)) return 0;

    uintptr_t multi = ld_heap_pointer(c, card, g_drf_off.card_multi);
    if (multi && multi != null_obj && (multi & 1u)) {
        uint32_t cid = (ld_heap_u32(multi, (size_t)-1) >> 12) & 0xfffffu;
        int32_t n = 0;
        uintptr_t data = 0;
        if (cid == LD_CID_GROWABLE_LIST) {
            n = (int32_t)ld_heap_u32(multi, 0xbu) >> 1;
            data = ld_heap_pointer(c, multi, 0xfu);
        } else if (cid == LD_CID_ARRAY || cid == LD_CID_IMMUTABLE_ARRAY) {
            n = (int32_t)ld_heap_u32(multi, 0xbu) >> 1;
            data = multi;
        }
        if (data && n > 0 && n <= 16) {
            for (int32_t i = 0; i < n; i++) {
                uintptr_t t = ld_heap_pointer(c, data, 0xfu + (size_t)i * 4u);
                if (ld_drf_task_is_blacklisted(c, t)) return 1;
            }
            return 0;
        }
    }
    uintptr_t t1 = ld_heap_pointer(c, card, g_drf_off.card_t1);
    if (ld_drf_task_is_blacklisted(c, t1)) return 1;
    uintptr_t t2 = ld_heap_pointer(c, card, g_drf_off.card_t2);
    if (ld_drf_task_is_blacklisted(c, t2)) return 1;
    return 0;
}

__attribute__((naked, used)) static void repl_drf_max_count(void)
{
    __asm__ volatile(
        "stp x29, x30, [sp, #-16]!\n"
        "stp x0, x1, [sp, #-16]!\n"
        "stp x2, x3, [sp, #-16]!\n"
        "stp x4, x5, [sp, #-16]!\n"
        "stp x6, x7, [sp, #-16]!\n"
        "stp x8, x9, [sp, #-16]!\n"
        "stp x10, x11, [sp, #-16]!\n"
        "stp x12, x13, [sp, #-16]!\n"
        "stp x14, x15, [sp, #-16]!\n"
        "stp q0, q1, [sp, #-32]!\n"
        "stp q2, q3, [sp, #-32]!\n"
        "stp q4, q5, [sp, #-32]!\n"
        "stp q6, q7, [sp, #-32]!\n"
        "bl ld_drf_should_hide_all\n"
        "mov w16, w0\n"
        "ldp q6, q7, [sp], #32\n"
        "ldp q4, q5, [sp], #32\n"
        "ldp q2, q3, [sp], #32\n"
        "ldp q0, q1, [sp], #32\n"
        "ldp x14, x15, [sp], #16\n"
        "ldp x12, x13, [sp], #16\n"
        "ldp x10, x11, [sp], #16\n"
        "ldp x8, x9, [sp], #16\n"
        "ldp x6, x7, [sp], #16\n"
        "ldp x4, x5, [sp], #16\n"
        "ldp x2, x3, [sp], #16\n"
        "ldp x0, x1, [sp], #16\n"
        "ldp x29, x30, [sp], #16\n"
        "cbz w16, 1f\n"
        "mov x0, #0\n"
        "ret\n"
        "1:\n"
        "adrp x17, g_orig_drf_max_count\n"
        "ldr x17, [x17, :lo12:g_orig_drf_max_count]\n"
        "br x17\n"
    );
}

__attribute__((naked, used)) static void repl_drf_has_pending(void)
{
    __asm__ volatile(
        "stp x29, x30, [sp, #-16]!\n"
        "stp x0, x1, [sp, #-16]!\n"
        "stp x2, x3, [sp, #-16]!\n"
        "stp x4, x5, [sp, #-16]!\n"
        "stp x6, x7, [sp, #-16]!\n"
        "stp x8, x9, [sp, #-16]!\n"
        "stp x10, x11, [sp, #-16]!\n"
        "stp x12, x13, [sp, #-16]!\n"
        "stp x14, x15, [sp, #-16]!\n"
        "stp q0, q1, [sp, #-32]!\n"
        "stp q2, q3, [sp, #-32]!\n"
        "stp q4, q5, [sp, #-32]!\n"
        "stp q6, q7, [sp, #-32]!\n"
        "mov x0, x30\n"
        "bl ld_drf_force_has_pending\n"
        "mov w16, w0\n"
        "ldp q6, q7, [sp], #32\n"
        "ldp q4, q5, [sp], #32\n"
        "ldp q2, q3, [sp], #32\n"
        "ldp q0, q1, [sp], #32\n"
        "ldp x14, x15, [sp], #16\n"
        "ldp x12, x13, [sp], #16\n"
        "ldp x10, x11, [sp], #16\n"
        "ldp x8, x9, [sp], #16\n"
        "ldp x6, x7, [sp], #16\n"
        "ldp x4, x5, [sp], #16\n"
        "ldp x2, x3, [sp], #16\n"
        "ldp x0, x1, [sp], #16\n"
        "ldp x29, x30, [sp], #16\n"
        "cbz w16, 1f\n"
        "add x0, x22, #0x20\n"
        "ret\n"
        "1:\n"
        "adrp x17, g_orig_drf_has_pending\n"
        "ldr x17, [x17, :lo12:g_orig_drf_has_pending]\n"
        "br x17\n"
    );
}

__attribute__((naked, used)) static void repl_drf_all_pending(void)
{
    __asm__ volatile(
        "sub sp, sp, #272\n"
        "stp x0, x1, [sp, #0]\n"
        "stp x2, x3, [sp, #16]\n"
        "stp x4, x5, [sp, #32]\n"
        "stp x6, x7, [sp, #48]\n"
        "stp x8, x9, [sp, #64]\n"
        "stp x10, x11, [sp, #80]\n"
        "stp x12, x13, [sp, #96]\n"
        "stp x14, x15, [sp, #112]\n"
        "stp x16, x17, [sp, #128]\n"
        "stp x18, x19, [sp, #144]\n"
        "stp x20, x21, [sp, #160]\n"
        "stp x22, x23, [sp, #176]\n"
        "stp x24, x25, [sp, #192]\n"
        "stp x26, x27, [sp, #208]\n"
        "stp x28, x29, [sp, #224]\n"
        "str x30, [sp, #240]\n"
        "stp q0, q1, [sp, #-32]!\n"
        "stp q2, q3, [sp, #-32]!\n"
        "stp q4, q5, [sp, #-32]!\n"
        "stp q6, q7, [sp, #-32]!\n"
        "add x0, sp, #128\n"
        "bl ld_drf_is_card_blacklisted\n"
        "mov w16, w0\n"
        "ldp q6, q7, [sp], #32\n"
        "ldp q4, q5, [sp], #32\n"
        "ldp q2, q3, [sp], #32\n"
        "ldp q0, q1, [sp], #32\n"
        "ldp x0, x1, [sp, #0]\n"
        "ldp x2, x3, [sp, #16]\n"
        "ldp x4, x5, [sp, #32]\n"
        "ldp x6, x7, [sp, #48]\n"
        "ldp x8, x9, [sp, #64]\n"
        "ldp x10, x11, [sp, #80]\n"
        "ldp x12, x13, [sp, #96]\n"
        "ldp x14, x15, [sp, #112]\n"
        "ldp x28, x29, [sp, #224]\n"
        "ldr x30, [sp, #240]\n"
        "add sp, sp, #272\n"
        "cbz w16, 1f\n"
        "add x0, x22, #0x20\n"
        "ret\n"
        "1:\n"
        "adrp x17, g_orig_drf_all_pending\n"
        "ldr x17, [x17, :lo12:g_orig_drf_all_pending]\n"
        "br x17\n"
    );
}

static void ld_install_dock_recents_filter(const struct native_api *api, const ld_lib_info *lib)
{
    if (g_drf_installed || !api || !api->hook || !lib) return;
    if (!g_home_options.dock_recents_targets_present) return;

    pthread_mutex_lock(&g_drf_lock);
    __atomic_store_n(&g_drf_hide_all, g_home_options.dock_hide_recent_tasks ? 1 : 0, __ATOMIC_RELEASE);
    ld_drf_parse_blacklist_csv_locked(g_home_options.dock_recent_blacklist);
    pthread_mutex_unlock(&g_drf_lock);

    int ok_max = 0, ok_bl = 0;
    uintptr_t max_rt = 0;
    if (g_home_options.dock_recents_vaddr[0] &&
        ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.dock_recents_vaddr[0], &max_rt) &&
        executable_range(max_rt, 16u)) {
        void *backup = NULL;
        if (ld_pin_code_pages_soft(max_rt, 16) &&
            api->hook((void *)max_rt, (void *)repl_drf_max_count, &backup) == 0 && backup) {
            g_orig_drf_max_count = backup;
            pin_installed_hook(max_rt);
            ok_max = 1;
        }
    }

    uintptr_t build_rt = 0, has_rt = 0, all_rt = 0;
    size_t build_sz = g_home_options.dock_recents_size[1];
    size_t all_sz = g_home_options.dock_recents_size[3];
    if (g_home_options.dock_recents_vaddr[1] && build_sz >= 64u &&
        g_home_options.dock_recents_vaddr[2] &&
        g_home_options.dock_recents_vaddr[3] && all_sz >= 0x200u &&
        ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.dock_recents_vaddr[1], &build_rt) &&
        ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.dock_recents_vaddr[2], &has_rt) &&
        ld_vaddr_to_runtime(lib, (uintptr_t)g_home_options.dock_recents_vaddr[3], &all_rt) &&
        executable_range(has_rt, 16u) &&
        ld_drf_decode_offsets(all_rt, all_sz)) {
        g_drf_build_rec_start = build_rt;
        g_drf_build_rec_end = build_rt + build_sz;
        void *b1 = NULL, *b2 = NULL;
        if (ld_pin_code_pages_soft(has_rt, 16) && ld_pin_code_pages_soft(all_rt, 16) &&
            api->hook((void *)has_rt, (void *)repl_drf_has_pending, &b1) == 0 && b1 &&
            api->hook((void *)all_rt, (void *)repl_drf_all_pending, &b2) == 0 && b2) {
            g_orig_drf_has_pending = b1;
            g_orig_drf_all_pending = b2;
            pin_installed_hook(has_rt);
            pin_installed_hook(all_rt);
            ok_bl = 1;
        }
    }

    if (ok_max || ok_bl) {
        g_drf_installed = 1;
        ld_blog("dock recents filter installed: max=%d bl=%d hide_all=%d bl_cnt=%u off=(m=0x%zx t1=0x%zx t2=0x%zx k=0x%zx i=0x%zx c=0x%zx p=0x%zx fb=0x%zx ip=0x%zx)",
                ok_max, ok_bl, __atomic_load_n(&g_drf_hide_all, __ATOMIC_RELAXED),
                __atomic_load_n(&g_drf_blacklist_count, __ATOMIC_RELAXED),
                g_drf_off.card_multi, g_drf_off.card_t1, g_drf_off.card_t2,
                g_drf_off.task_key, g_drf_off.key_intent, g_drf_off.intent_comp,
                g_drf_off.comp_pkg, g_drf_off.task_fallback, g_drf_off.intent_pkg);
    }
}

#endif /* LD_DOCK_RECENTS_FILTER_H */
