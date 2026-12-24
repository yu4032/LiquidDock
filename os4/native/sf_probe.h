#ifndef LD_OS4_SF_PROBE_H
#define LD_OS4_SF_PROBE_H
/* Deliberately diagnostic-only, exact 8.01.03.1383 ABI.
 * No Dart calls, object mutations, rendering changes or SF transactions. */
#include "sf_probe_policy.h"
#include "dart_observer.h"
#include "dart_heap.h"
#include "sha256_region.h"

#define LD_SF_PROBE_MARKER "/data/user_de/0/com.miui.home/files/liquiddock-sf-probe-1383.flag"
#define LD_SF_PROBE_ELF_SIZE 34073936u

struct ld_sf_probe_sample {
    uint64_t ns;
    const char *event; /* static diagnostic label only */
    double raw[8]; /* copied scalars; decoded by logger, never the Dart thread */
    unsigned ready;
};
static struct ld_sf_probe_budget g_sf_probe_budget;
static struct ld_sf_probe_sample g_sf_probe_samples[LD_SF_PROBE_CAPACITY];

static uint64_t ld_sf_probe_now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) return 0;
    return (uint64_t)ts.tv_sec*1000000000u + (uint64_t)ts.tv_nsec;
}
static struct ld_sf_probe_sample *ld_sf_probe_begin_sample(void) {
    if (!__atomic_load_n(&g_sf_probe_budget.arm_ms, __ATOMIC_ACQUIRE)) return NULL;
    uint64_t ns = ld_sf_probe_now_ns();
    unsigned slot;
    if (!ns || !ld_sf_probe_reserve(&g_sf_probe_budget, ns/1000000u, &slot)) return NULL;
    struct ld_sf_probe_sample *sample=&g_sf_probe_samples[slot];
    sample->ns=ns;
    return sample;
}
static void ld_sf_probe_publish(struct ld_sf_probe_sample *sample, const char *name) {
    sample->event=name;
    __atomic_store_n(&sample->ready, 1u, __ATOMIC_RELEASE);
}
static void ld_sf_probe_note(const char *name) {
    struct ld_sf_probe_sample *sample=ld_sf_probe_begin_sample();
    if (sample) ld_sf_probe_publish(sample, name);
}
__attribute__((used)) static void ld_sf_probe_on_rect(struct ld_dart_context *c) {
    struct ld_sf_probe_sample *sample=ld_sf_probe_begin_sample();
    if (!sample) return;
    /* Verified entry: x2 is a tagged object carrying FRB physical-pixel
     * center-x, center-y, width, height at +0x13,+0x23,+0x33,+0x43.
     * Do not dereference an object directly or keep a pointer after callback. */
    uintptr_t src=(uintptr_t)c->x[2];
    if (src == c->x[22] || !(src&1u) || src < 4096u ||
        src > UINTPTR_MAX-0x13u-sizeof sample->raw ||
        !ld_read_heap(src+0x13u, sample->raw, sizeof sample->raw)) {
        ld_sf_probe_publish(sample, "rect_rejected");
        return;
    }
    /* The shared entry observer preserves NZCV and SIMD registers, but not
     * FPSR/FPCR. Defer all floating-point comparisons and rect arithmetic to
     * the logger thread so this Dart-entry probe only copies bytes. */
    ld_sf_probe_publish(sample, "rect_raw");
}

#define LD_SF_NOTE_OBSERVER(suffix, label) \
    static void *g_sf_probe_orig_##suffix __attribute__((used)); \
    __attribute__((used)) static void ld_sf_probe_cb_##suffix(struct ld_dart_context *c) { \
        (void)c; ld_sf_probe_note(label); \
    } \
    LD_DART_OBSERVER(ld_sf_probe_repl_##suffix, ld_sf_probe_cb_##suffix, g_sf_probe_orig_##suffix)
LD_SF_NOTE_OBSERVER(receipt, "callback_receipt")
LD_SF_NOTE_OBSERVER(claim, "claim_request")
LD_SF_NOTE_OBSERVER(create, "icon_create_request")
LD_SF_NOTE_OBSERVER(draw, "icon_draw_request")
LD_SF_NOTE_OBSERVER(release, "icon_release_request")
#undef LD_SF_NOTE_OBSERVER
static void *g_sf_probe_orig_rect __attribute__((used));
LD_DART_OBSERVER(ld_sf_probe_repl_rect, ld_sf_probe_on_rect, g_sf_probe_orig_rect)

static void ld_sf_probe_emit(unsigned slot, const struct ld_sf_probe_sample *s) {
    const char *name=s->event;
    if (!strcmp(name, "rect_raw")) {
        struct ld_sf_probe_rect rect;
        if (ld_sf_probe_decode_rect(s->raw, &rect)) {
            LOGI("SFPROBE seq=%u t_ns=%llu event=rect_px l=%.3f t=%.3f r=%.3f b=%.3f",
                 slot, (unsigned long long)s->ns, rect.left,rect.top,rect.right,rect.bottom);
            return;
        }
        name="rect_rejected";
    }
    LOGI("SFPROBE seq=%u t_ns=%llu event=%s",slot,(unsigned long long)s->ns,name);
}
/* Logging must never happen synchronously on a Dart animation callback. */
static void *ld_sf_probe_logger(void *unused) {
    (void)unused;
    unsigned next=0;
    unsigned emitted=0;
    for (;;) {
        unsigned n=__atomic_load_n(&g_sf_probe_budget.reserved, __ATOMIC_RELAXED);
        uint64_t now=ld_sf_probe_now_ns()/1000000u;
        while (next<n && __atomic_load_n(&g_sf_probe_samples[next].ready,__ATOMIC_ACQUIRE)) {
            ld_sf_probe_emit(next, &g_sf_probe_samples[next]);
            ++next; ++emitted;
        }
        bool expired=!now || ld_sf_probe_expired(&g_sf_probe_budget,now);
        if (expired || n>=LD_SF_PROBE_CAPACITY) {
            ld_sf_probe_disarm(&g_sf_probe_budget);
            /* Briefly wait for a callback already reserving its slot. */
            usleep(50000);
            n=__atomic_load_n(&g_sf_probe_budget.reserved, __ATOMIC_RELAXED);
            for (;next<n;++next) {
                if (__atomic_load_n(&g_sf_probe_samples[next].ready,__ATOMIC_ACQUIRE)) {
                    ld_sf_probe_emit(next, &g_sf_probe_samples[next]);
                    ++emitted;
                }
            }
            LOGI("SFPROBE event=summary reserved=%u emitted=%u dropped=%u truncated=%d",
                 n, emitted, n-emitted, n>=LD_SF_PROBE_CAPACITY);
            return NULL;
        }
        usleep(250000);
    }
}

static bool ld_sf_probe_hex_matches(const unsigned char sha[32], const char *expected) {
    static const char digit[]="0123456789abcdef";
    for (size_t i=0;i<32;++i)
        if (expected[i*2]!=digit[sha[i]>>4] || expected[i*2+1]!=digit[sha[i]&15])
            return false;
    return expected[64]=='\0';
}
static void ld_sf_probe_install(const struct native_api *api, const ld_lib_info *lib) {
    static bool attempted;
    if (attempted) return;
    attempted=true;
    /* Explicit, root-created private marker. Never arm from a shared-media
     * flag or general diagnostics preference. */
    struct stat marker;
    if (lstat(LD_SF_PROBE_MARKER,&marker) || !S_ISREG(marker.st_mode) ||
        marker.st_uid!=0 || (marker.st_mode & (S_IWGRP|S_IWOTH))) return;
    unsigned char digest[32];
    if (!ld_sha256_region(lib->apk_path, lib->entry_off, LD_SF_PROBE_ELF_SIZE, digest) ||
        !ld_sf_probe_hex_matches(digest, "ed093eae5f3469ea2ee090afa3db7f29015b2fe9ad2b8b0e8b7825ad6212ddb0")) {
        ld_blog("SFPROBE rejected: unsupported ELF");
        return;
    }
    struct target {
        uintptr_t va;
        size_t bytes;
        const char *hash;
        void *replacement;
        void **original;
    } sites[]={
        {0x196b514,240,"5c728c8600a876804accbf19bc11f817542aa89ce19d78abe042a779366ed5ee",(void *)ld_sf_probe_repl_receipt,&g_sf_probe_orig_receipt},
        {0x196b604,340,"ff4b1fc964257c572218dc2d4a7489490a309979496312da0a7800c4a922e9f4",(void *)ld_sf_probe_repl_rect,&g_sf_probe_orig_rect},
        {0x1962524,176,"0c80485ac46ad18926cb25e4da404f3fe5271c02d9f0fb05618b5d246aa2ceec",(void *)ld_sf_probe_repl_claim,&g_sf_probe_orig_claim},
        {0x102fda4,156,"e0d4b6eea0b4640577612856eeda584bc233041058612c9381617049334e6a2b",(void *)ld_sf_probe_repl_create,&g_sf_probe_orig_create},
        {0x102f26c,140,"df7e2d5c914b3838acb1d79e77550163b8a8455bc111c15da03411ff113f25de",(void *)ld_sf_probe_repl_draw,&g_sf_probe_orig_draw},
        {0xa5a8c4,124,"75fc75f05ad611058906c1539dc75076b1b4e884d5df61dcd73c0a878396267f",(void *)ld_sf_probe_repl_release,&g_sf_probe_orig_release}
    };
    uintptr_t addresses[sizeof(sites)/sizeof(sites[0])];
    for (size_t i=0;i<sizeof(sites)/sizeof(sites[0]);++i) {
        uintptr_t begin=0, end=0;
        if (!ld_vaddr_to_runtime(lib,sites[i].va,&begin) ||
            !ld_vaddr_to_runtime(lib,sites[i].va+sites[i].bytes-1,&end) ||
            end-begin!=sites[i].bytes-1 ||
            !executable_range(begin,sites[i].bytes)) {
            ld_blog("SFPROBE rejected: target range index=%zu",i);
            return;
        }
        struct ld_sha256 sha;
        ld_sha256_init(&sha);
        ld_sha256_update(&sha,(const void *)begin,sites[i].bytes);
        ld_sha256_final(&sha,digest);
        if (!ld_sf_probe_hex_matches(digest,sites[i].hash)) {
            ld_blog("SFPROBE rejected: ABI body hash index=%zu",i);
            return;
        }
        addresses[i]=begin;
    }
    /* Never arm on partial installation, retry or change the grid latch. */
    for (size_t i=0;i<sizeof(sites)/sizeof(sites[0]);++i) {
        unsigned char before[16];
        memcpy(before,(const void *)addresses[i],sizeof before);
        int rc=api->hook((void *)addresses[i],sites[i].replacement,sites[i].original);
        if (rc!=0 || !*sites[i].original) {
            /* The API has no unhook/rollback method. Successful earlier hooks
             * remain inert through their original trampolines. Never claim an
             * uncertain backend with a changed site and no original is safe. */
            bool pristine=executable_range(addresses[i],sizeof before) &&
                !memcmp(before,(const void *)addresses[i],sizeof before);
            ld_blog("SFPROBE disabled: partial install index=%zu rc=%d original=%d entry_pristine=%d",
                    i,rc,*sites[i].original!=NULL,pristine);
            if (!*sites[i].original && !pristine)
                ld_blog("SFPROBE uncertain: hook backend changed entry without trampoline; do not retry");
            return;
        }
    }
    uint64_t now=ld_sf_probe_now_ns()/1000000u;
    if (!now) return;
    LOGI("SFPROBE event=arm build=1383 capacity=%u deadline_ms=%u active_ms=%u",
         LD_SF_PROBE_CAPACITY,LD_SF_PROBE_WINDOW_MS,LD_SF_PROBE_ACTIVE_MS);
    ld_sf_probe_arm(&g_sf_probe_budget,now);
    pthread_t logger;
    if (pthread_create(&logger,NULL,ld_sf_probe_logger,NULL)) {
        ld_sf_probe_disarm(&g_sf_probe_budget);
        ld_blog("SFPROBE disabled: logger thread unavailable");
        return;
    }
    pthread_detach(logger);
}
#endif
