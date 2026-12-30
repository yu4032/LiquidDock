/* 安全模式：桌面短时间内连续启动（≈连续崩溃）达阈值后，禁用模块**全部** hook，
 * 直到用户手动退出。
 *
 * 两个文件通道：
 *   内部（launcher 自己的 DE 目录）——计数与最终裁决，/sdcard 不可用时也能守；
 *   外部（模块 app 的 external files）——app 无需 root 即可读；用户退出时写 .exit，
 *   下次启动据此清掉内部标记并恢复正常。
 */
#ifndef LD_SAFE_MODE_H
#define LD_SAFE_MODE_H
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <sys/inotify.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "bootlog.h"

#define LD_SM_DIR  "/data/user_de/0/com.miui.home/files"
#define LD_SM_FLAG LD_SM_DIR "/liquiddock-safe-mode.flag"
#define LD_SM_LOG  LD_SM_DIR "/liquiddock-boots.log"

#define LD_SM_EXT_DIR  "/sdcard/Android/media/com.hellovoid.liquiddock"
#define LD_SM_EXT_FLAG LD_SM_EXT_DIR "/safe_mode.flag"
#define LD_SM_EXT_EXIT LD_SM_EXT_DIR "/safe_mode.exit"
#define LD_SM_EXT_RESTART LD_SM_EXT_DIR "/restart.request"

#define LD_SM_WINDOW 20   /* 统计窗口（秒） */
#define LD_SM_LIMIT  8    /* 窗口内的启动次数上限，含本次 */

static int ld_sm_exists(const char *path) { return access(path, F_OK) == 0; }

static void ld_sm_touch(const char *path, int on)
{
    if (on) {
        mkdir(LD_SM_EXT_DIR, 0770);
        FILE *f = fopen(path, "w");
        if (f) { fputs("1\n", f); fclose(f); }
    } else {
        unlink(path);
    }
}


static void ld_sm_handle_requests(void)
{
    if (ld_sm_exists(LD_SM_EXT_EXIT)) {
        unlink(LD_SM_FLAG);
        unlink(LD_SM_LOG);
        unlink(LD_SM_EXT_FLAG);
        unlink(LD_SM_EXT_EXIT);
        unlink(LD_SM_EXT_RESTART);
        ld_blog("safe mode: exit requested -> restart home");
        kill(getpid(), SIGKILL);
    } else if (ld_sm_exists(LD_SM_EXT_RESTART)) {
        unlink(LD_SM_EXT_RESTART);
        ld_blog("restart requested -> restart home");
        kill(getpid(), SIGKILL);
    }
}

static volatile uint32_t g_ld_conf_inotify_active;
static volatile uint32_t g_ld_conf_inotify_gen = 1u;
static void (*g_ld_conf_inotify_cb)(void);
static void (*g_ld_conf_status_cb)(void);

/* 常驻看门狗线程：优先使用 inotify 监听请求目录与配置目录（CE/DE），并以目录 mtime 低频兜底
 * （避免 FUSE 跨进程写入漏通知），大幅降低 /sdcard FUSE access 唤醒次数；
 * 同时通过 g_ld_conf_inotify_gen 通知 RenderThread 热重载配置，消除每帧 stat 轮询。 */
static void *ld_sm_watchdog(void *arg)
{
    (void)arg;
    int inofd = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
    int wd = -1, wd_ce = -1, wd_de = -1;
    const uint32_t mask = IN_CREATE | IN_MOVED_TO | IN_CLOSE_WRITE;
    struct stat prev_dir_st;
    int have_dir_st = (stat(LD_SM_EXT_DIR, &prev_dir_st) == 0);
    if (have_dir_st) {
        ld_sm_handle_requests();
        if (inofd >= 0) wd = inotify_add_watch(inofd, LD_SM_EXT_DIR, mask);
    }
    if (inofd >= 0) {
        wd_ce = inotify_add_watch(inofd, "/data/user/0/com.miui.home/files", mask);
        wd_de = inotify_add_watch(inofd, "/data/user_de/0/com.miui.home/files", mask);
        __atomic_store_n(&g_ld_conf_inotify_active, (wd_ce >= 0 || wd_de >= 0) ? 1u : 0u, __ATOMIC_RELEASE);
    }
    struct timespec last_ext_check = {0, 0};
    clock_gettime(CLOCK_MONOTONIC, &last_ext_check);
    for (;;) {
        if (inofd >= 0 && (wd >= 0 || wd_ce >= 0 || wd_de >= 0)) {
            struct pollfd pfd = { inofd, POLLIN, 0 };
            int rc = poll(&pfd, 1, 5000);
            if (wd_ce < 0) {
                wd_ce = inotify_add_watch(inofd, "/data/user/0/com.miui.home/files", mask);
                if (wd_ce >= 0) {
                    __atomic_store_n(&g_ld_conf_inotify_active, 1u, __ATOMIC_RELEASE);
                    __atomic_fetch_add(&g_ld_conf_inotify_gen, 1u, __ATOMIC_RELEASE);
                }
            }
            if (wd_de < 0) {
                wd_de = inotify_add_watch(inofd, "/data/user_de/0/com.miui.home/files", mask);
                if (wd_de >= 0) {
                    __atomic_store_n(&g_ld_conf_inotify_active, 1u, __ATOMIC_RELEASE);
                    __atomic_fetch_add(&g_ld_conf_inotify_gen, 1u, __ATOMIC_RELEASE);
                }
            }
            if (rc > 0 && (pfd.revents & (POLLERR | POLLNVAL))) {
                close(inofd);
                inofd = -1;
                wd = wd_ce = wd_de = -1;
                __atomic_store_n(&g_ld_conf_inotify_active, 0u, __ATOMIC_RELEASE);
            } else if (rc > 0 && (pfd.revents & POLLIN)) {
                char buf[1024] __attribute__((aligned(8)));
                int ext_hit = 0, conf_hit = 0;
                ssize_t n;
                while ((n = read(inofd, buf, sizeof buf)) > 0) {
                    ssize_t off = 0;
                    while (off + (ssize_t)sizeof(struct inotify_event) <= n) {
                        const struct inotify_event *ev = (const struct inotify_event *)(buf + off);
                        ssize_t ev_size = (ssize_t)sizeof(struct inotify_event) + (ssize_t)ev->len;
                        if (ev_size <= 0 || off + ev_size > n) break;
                        if (ev->mask & IN_Q_OVERFLOW) {
                            ext_hit = 1;
                            conf_hit = 1;
                        } else if (ev->mask & IN_IGNORED) {
                            if (ev->wd == wd) wd = -1;
                            if (ev->wd == wd_ce) wd_ce = -1;
                            if (ev->wd == wd_de) wd_de = -1;
                            __atomic_store_n(&g_ld_conf_inotify_active,
                                             (wd_ce >= 0 || wd_de >= 0) ? 1u : 0u,
                                             __ATOMIC_RELEASE);
                        } else if (ev->wd >= 0) {
                            if (ev->wd == wd) ext_hit = 1;
                            if ((ev->wd == wd_ce || ev->wd == wd_de) &&
                                ev->len > 0 &&
                                ev->name[ev->len - 1] == '\0' &&
                                (strcmp(ev->name, "liquiddock-native.conf") == 0 ||
                                 strcmp(ev->name, "liquiddock-native-early.conf") == 0)) {
                                conf_hit = 1;
                            }
                        }
                        off += ev_size;
                    }
                }
                if (conf_hit) {
                    __atomic_fetch_add(&g_ld_conf_inotify_gen, 1u, __ATOMIC_RELEASE);
                    unsigned healed = 0u, hfailed = 0u;
                    if (ld_count_reverted_hook_sites_lockfree() > 0u) {
                        healed = ld_reheal_reverted_hook_sites("conf_sync", &healed, &hfailed);
                    }
                    unsigned repinned = ld_repin_unpinned_hook_sites();
                    if (healed > 0u || hfailed > 0u || repinned > 0u) {
                        void (*scb)(void) = __atomic_load_n(&g_ld_conf_status_cb, __ATOMIC_ACQUIRE);
                        if (scb) scb();
                    }
                    void (*cb)(void) = __atomic_load_n(&g_ld_conf_inotify_cb, __ATOMIC_ACQUIRE);
                    if (cb) cb();
                }
                if (ext_hit) {
                    ld_sm_handle_requests();
                    if (stat(LD_SM_EXT_DIR, &prev_dir_st) == 0) have_dir_st = 1;
                    clock_gettime(CLOCK_MONOTONIC, &last_ext_check);
                }
            }
        } else {
            sleep(5);
            if (inofd >= 0) {
                if (wd_ce < 0) wd_ce = inotify_add_watch(inofd, "/data/user/0/com.miui.home/files", mask);
                if (wd_de < 0) wd_de = inotify_add_watch(inofd, "/data/user_de/0/com.miui.home/files", mask);
                if (wd_ce >= 0 || wd_de >= 0) {
                    __atomic_store_n(&g_ld_conf_inotify_active, 1u, __ATOMIC_RELEASE);
                    __atomic_fetch_add(&g_ld_conf_inotify_gen, 1u, __ATOMIC_RELEASE);
                }
            }
        }
        uint32_t reheal_hint = __atomic_exchange_n(&g_ld_reheal_hint, 0u, __ATOMIC_ACQ_REL);
        if (reheal_hint || ld_count_reverted_hook_sites_lockfree() > 0u) {
            if (ld_count_reverted_hook_sites_lockfree() > 0u) {
                unsigned healed = 0u, hfailed = 0u;
                healed = ld_reheal_reverted_hook_sites(reheal_hint ? "madvise" : "watchdog",
                                                       &healed, &hfailed);
                if (healed > 0u || hfailed > 0u) {
                    void (*scb)(void) = __atomic_load_n(&g_ld_conf_status_cb, __ATOMIC_ACQUIRE);
                    if (scb) scb();
                }
            }
        }
        if (__atomic_load_n(&g_pin_enomem_count, __ATOMIC_ACQUIRE) > 0u) {
            struct rlimit rl = {0, 0};
            if (getrlimit(RLIMIT_MEMLOCK, &rl) == 0 && rl.rlim_cur > 65536u) {
                unsigned repinned = ld_repin_unpinned_hook_sites();
                if (repinned > 0u) {
                    ld_blog("OS4 watchdog: repinned %u site(s) after memlock raise (locked=%u enomem=%u)",
                            repinned,
                            __atomic_load_n(&g_pin_locked_count, __ATOMIC_RELAXED),
                            __atomic_load_n(&g_pin_enomem_count, __ATOMIC_RELAXED));
                    void (*scb)(void) = __atomic_load_n(&g_ld_conf_status_cb, __ATOMIC_ACQUIRE);
                    if (scb) scb();
                }
            }
        }
        struct timespec now = {0, 0};
        clock_gettime(CLOCK_MONOTONIC, &now);
        if (now.tv_sec - last_ext_check.tv_sec < 5) continue;
        last_ext_check = now;
        struct stat st;
        if (stat(LD_SM_EXT_DIR, &st) == 0) {
            if (inofd >= 0 && wd < 0) wd = inotify_add_watch(inofd, LD_SM_EXT_DIR, mask);
            if (!have_dir_st ||
                st.st_mtime != prev_dir_st.st_mtime ||
                st.st_mtim.tv_nsec != prev_dir_st.st_mtim.tv_nsec) {
                prev_dir_st = st;
                have_dir_st = 1;
                ld_sm_handle_requests();
            }
        } else {
            have_dir_st = 0;
        }
    }
    return NULL;
}

static void ld_sm_start_watchdog(void)
{
    static int started = 0;
    if (__atomic_exchange_n(&started, 1, __ATOMIC_ACQ_REL)) return;
    pthread_t t;
    if (pthread_create(&t, NULL, ld_sm_watchdog, NULL) == 0) {
        pthread_detach(t);
    } else {
        __atomic_store_n(&started, 0, __ATOMIC_RELEASE);
    }
}

/* 返回 1 = 安全模式，调用方必须跳过所有 hook 安装。 */
static int ld_safe_mode_tick(void)
{
    /* 用户在 app 里点了退出：清掉一切标记，恢复正常。 */
    if (ld_sm_exists(LD_SM_EXT_EXIT)) {
        unlink(LD_SM_FLAG);
        unlink(LD_SM_LOG);
        unlink(LD_SM_EXT_FLAG);
        unlink(LD_SM_EXT_EXIT);
        ld_blog("safe mode: exited by user");
        return 0;
    }
    if (ld_sm_exists(LD_SM_FLAG) || ld_sm_exists(LD_SM_EXT_FLAG)) {
        ld_blog("safe mode: active, all hooks disabled");
        if (!ld_sm_exists(LD_SM_FLAG)) ld_sm_touch(LD_SM_FLAG, 1);
        if (!ld_sm_exists(LD_SM_EXT_FLAG)) ld_sm_touch(LD_SM_EXT_FLAG, 1); /* 外置通道丢失时补写 */
        return 1;
    }
    time_t now = time(NULL);
    if (now < 1600000000) return 0;   /* 时钟未同步，不做统计，避免误判 */

    long stamps[32];
    int n = 0;
    FILE *fp = fopen(LD_SM_LOG, "r");
    if (fp) {
        long t;
        while (n < 32 && fscanf(fp, "%ld", &t) == 1)
            if (t > now - LD_SM_WINDOW && t <= now) stamps[n++] = t;
        fclose(fp);
    }
    if (n + 1 >= LD_SM_LIMIT) {
        ld_sm_touch(LD_SM_FLAG, 1);
        ld_sm_touch(LD_SM_EXT_FLAG, 1);
        ld_blog("safe mode: %d starts within %ds -> enabled", n + 1, LD_SM_WINDOW);
        return 1;
    }
    stamps[n++] = now;
    FILE *out = fopen(LD_SM_LOG, "w");
    if (out) {
        for (int i = 0; i < n; i++) fprintf(out, "%ld\n", stamps[i]);
        fclose(out);
    }
    return 0;
}

#endif /* LD_SAFE_MODE_H */
