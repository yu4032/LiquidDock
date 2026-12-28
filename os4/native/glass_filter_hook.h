#ifndef LIQUIDDOCK_GLASS_FILTER_HOOK_H
#define LIQUIDDOCK_GLASS_FILTER_HOOK_H
#include "glass_sampling_policy.h"
/* Applies native_glass customization to every DlGlassImageFilter unwrapped by
 * MiGlassFilterHelper in Canvas::DrawHyperMaterial (icons, folders, dock, widgets). */
static void *(*g_orig_unwrap_glass)(void *filter, int depth);
/* Stock SaveLayer tests DrawHyperMaterial's bool and takes Canvas::Save
 * on true. Return handled only for an exact AllApps icon backdrop, never a
 * folder, Dock, popup, or an ambiguous/missing owner. No filter or layer
 * is mutated or retained, so a completed animation simply draws normally. */
static int ld_ws_motion_draw_skip(void *filter,uintptr_t caller,int alpha_known,float alpha){
    uintptr_t engine=__atomic_load_n(&g_ws_glass_motion_engine,__ATOMIC_ACQUIRE);
    if(!ld_ws_glass_pause_enabled()||!engine||caller!=engine+0xc3580cu||!filter||!g_orig_unwrap_glass||
       !__atomic_load_n(&g_ws_is_laptop_mode,__ATOMIC_ACQUIRE)||
       !g_home_options.glass_enabled||!g_home_options.glass_icons||
       !__atomic_load_n(&g_prismal_glass_active,__ATOMIC_ACQUIRE))return 0;
    unsigned motion=__atomic_load_n(&g_ws_glass_motion,__ATOMIC_ACQUIRE);
    if(!ld_ws_glass_suppress(1,1,motion,alpha_known,alpha))return 0;
    void *obj=g_orig_unwrap_glass(filter,0);
    if(!obj)return 0;
    unsigned owner=ld_icon_bg_owner_state((uintptr_t)obj);
    if(!ld_ws_glass_owner_allowed(owner,ld_preview_owner_get((uintptr_t)obj)))return 0;
    int scope=ld_glass_filter_scope_lookup((uintptr_t)obj);
    if(scope!=LD_GLASS_SCOPE_GLOBAL&&scope!=LD_GLASS_SCOPE_ICON)return 0;
    if(g_home_options.debug_logging){
        static __thread uint64_t last_report;
        struct timespec now;
        if(clock_gettime(CLOCK_MONOTONIC,&now)==0){
            uint64_t ms=(uint64_t)now.tv_sec*1000u+now.tv_nsec/1000000u;
            if(ms-last_report>=500u){last_report=ms;ld_blog("ws icon glass suppressed motion=%u alpha=%.3f",motion,(double)alpha);}
        }
    }
    return 1;
}
static bool (*g_orig_acquire_blur)(void *canvas, void *filter, void *a2, void *a3, void *a4, void *a5, int w6, float s0);
static void (*g_orig_glass_emplace_destroy)(void *ctrl);
static void (*g_orig_glass_dtor_d2)(void *self);
static void (*g_orig_glass_dtor_d0)(void *self);
#if defined(__aarch64__)
static void *g_orig_glass_shared __attribute__((used));
static int g_glass_shared_scope_ready;
#endif
static uintptr_t g_glass_vt_expect;
static uintptr_t g_preview_scene_shared_entry __attribute__((unused));
static int g_preview_scene_native_size_ready __attribute__((unused));
static uintptr_t g_glass_eng_base;
static int g_ld_glass_sampling_path_ready __attribute__((used));

static int ld_glass_fast_read(uintptr_t addr, void *buf, size_t n)
{
    if (addr < 4096u) return 0;
    memcpy(buf, (const void *)addr, n);
    return 1;
}

static int ld_glass_fast_write(const uintptr_t *addrs, const float *vals, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (addrs[i] < 4096u) return 0;
        memcpy((void *)addrs[i], &vals[i], sizeof(float));
    }
    return 1;
}

static int (*g_scroll_motion_shared_eligible_fn)(uint64_t sampling) __attribute__((unused));
static int (*g_scroll_motion_shared_eligible_for_fn)(uint64_t sampling, const void *filter) __attribute__((unused));

static inline int ld_glass_is_dock_target(int raw_scope, int scope)
{
    if (raw_scope == LD_GLASS_SCOPE_DOCK || scope == LD_GLASS_SCOPE_DOCK) return 1;
#ifdef LD_GLASS_SUPERELLIPSE_H
    if (g_ld_gse_tls_kind == LD_GLASS_KIND_DOCK) return 1;
#endif
    return 0;
}

static enum ld_glass_acquire_mode ld_glass_apply_obj_with_policy(void *obj, int from_unwrap, uint64_t sampling)
{
    if ((uintptr_t)obj < 4096u) return LD_GLASS_ACQUIRE_NATIVE;
    uintptr_t vt = 0;
    uintptr_t expect = __atomic_load_n(&g_glass_vt_expect, __ATOMIC_ACQUIRE);
    if (!expect) {
        if (!ld_read_heap((uintptr_t)obj, &vt, 8) || !vt) return LD_GLASS_ACQUIRE_NATIVE;
        /* Learn DlGlassImageFilter vtable dynamically from the first Unwrap or
         * AcquireGlassBlurTextures call (both pass a DlGlassImageFilter*), so
         * the very first shared-cache pass (e.g. large folder) is never skipped. */
        if (g_glass_eng_base && vt > g_glass_eng_base && vt < g_glass_eng_base + 0x4000000u) {
            __atomic_store_n(&g_glass_vt_expect, vt, __ATOMIC_RELEASE);
            expect = vt;
            ld_blog("glass filter vtable learned dynamically: %p (off=0x%lx from_unwrap=%d)",
                    (void *)vt, (unsigned long)(vt - g_glass_eng_base), from_unwrap);
        } else {
            return LD_GLASS_ACQUIRE_NATIVE;
        }
    } else {
        memcpy(&vt, obj, sizeof(vt));
    }
    if (vt != expect) return LD_GLASS_ACQUIRE_NATIVE;
    int prismal_active = __atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE);
    int raw_scope = ld_glass_filter_scope_lookup((uintptr_t)obj);
    int exact_icon_draw = 0;
#ifdef LD_GSE_ICON_IDENTITY
    if(g_ld_gse_draw_kind&&g_ld_gse_draw_kind->known&&g_ld_gse_draw_kind->kind==LD_GLASS_KIND_SMALL_ICON){
        int bg=ld_icon_bg_owner_get((uintptr_t)obj);
        int other_scope=raw_scope==LD_GLASS_SCOPE_POPUP||raw_scope==LD_GLASS_SCOPE_LARGE_FOLDER||raw_scope==LD_GLASS_SCOPE_DOCK||raw_scope==LD_GLASS_SCOPE_RECENTS;
        if(bg!=1||other_scope){
            g_ld_gse_draw_kind->icon_identity=-1;
            if(g_home_options.debug_logging){
                unsigned reasons=bg==0?LD_ICON_OWNER_MISSING:bg!=1?LD_ICON_OWNER_CONFLICT:0u;
                if(other_scope)reasons|=LD_ICON_OWNER_SCOPE;
                g_ld_gse_draw_kind->icon_identity_reasons|=reasons;
            }
        }else if(g_ld_gse_draw_kind->icon_identity==0)g_ld_gse_draw_kind->icon_identity=1;
        exact_icon_draw=bg==1&&!other_scope&&g_ld_gse_draw_kind->icon_identity==1;
        if(!exact_icon_draw||!ld_icon_bg_owner_drawer((uintptr_t)obj))
            g_ld_gse_draw_kind->drawer_identity=-1;
        else if(!g_ld_gse_draw_kind->drawer_identity)
            g_ld_gse_draw_kind->drawer_identity=1;
    }
#endif
#ifdef LD_ICON_SF_RENDERER_H
    if (g_ld_gse_draw_kind && g_ld_gse_draw_kind->rf_match) {
        /* Scope 0 by geometry alone is never an ordinary-icon identity.
         * The verified clone metadata path is permitted. Any contradictory
         * filter observation invalidates the entire current draw. */
        if (!ld_glass_filter_is_icon((uintptr_t)obj,raw_scope) && !exact_icon_draw)
            g_ld_gse_draw_kind->rf_identity=-1;
        else if (g_ld_gse_draw_kind->rf_identity==0)
            g_ld_gse_draw_kind->rf_identity=1;
    }
#endif
    int scope = ld_glass_effective_scope(raw_scope,exact_icon_draw);
    uint8_t window_blur;
    memcpy(&window_blur, (const uint8_t *)obj + 0x38u, sizeof window_blur);
#ifdef LD_GLASS_SUPERELLIPSE_H
    ld_gse_set_filter_popup(scope == LD_GLASS_SCOPE_POPUP);
    if (scope == LD_GLASS_SCOPE_GLOBAL)
        scope = ld_prismal_scope_for_kind(g_ld_gse_tls_kind);
    if ((g_home_options.debug_logging || ld_gse_preview_active()) && scope == LD_GLASS_SCOPE_LARGE_FOLDER) {
        int32_t rate, group;
        memcpy(&rate, (const uint8_t *)obj + 0x34u, sizeof rate);
        memcpy(&group, (const uint8_t *)obj + 0x12cu, sizeof group);
        ld_gse_note_folder_filter((uintptr_t)obj, raw_scope, rate, window_blur, group, from_unwrap);
    }
#endif
    if (!prismal_active && g_home_options.soft_glass_enabled) {
        if (g_home_options.native_glass.mask) {
            ld_native_glass_apply((uintptr_t)obj, &g_home_options.native_glass, ld_glass_fast_read, ld_glass_fast_write);
        }
        if (scope > LD_GLASS_SCOPE_GLOBAL && scope < LD_GLASS_SCOPE_COUNT &&
            g_home_options.scoped_glass[scope].mask) {
            ld_native_glass_apply((uintptr_t)obj, &g_home_options.scoped_glass[scope], ld_glass_fast_read, ld_glass_fast_write);
        }
    }
    /* Geometry alone cannot distinguish 1x1 icons from a scaled folder or
     * popup. Require the original filter scope as well as the small-icon
     * geometry, then carry this decision through the whole Acquire call. */
    int is_small_icon = 0;
#ifdef LD_GLASS_SUPERELLIPSE_H
    is_small_icon = (g_ld_gse_tls_kind == LD_GLASS_KIND_SMALL_ICON);
#endif
    /* Lazy 1383 GlassWidget materialization occurs beyond its Dart scope;
     * an ordinary background with an exact owner witness can therefore have
     * raw GLOBAL even when its render geometry is known. The native clone
     * carries that stronger witness independently of the sampling marker.
     * Honor the existing opt-in only for the actual window-background path:
     * rate=0 uses stock PassBlurState; never invent the window flag, reclassify
     * the material scope, or admit other geometries and explicit scopes. */
    int exact_shared_icon = prismal_active && g_home_options.glass_enabled &&
        g_home_options.glass_icons && (sampling & LD_SAMPLING_OVERRIDE_ENABLED) &&
        raw_scope==LD_GLASS_SCOPE_GLOBAL && exact_icon_draw && window_blur;
    int drawer_live=0;
#ifdef LD_ICON_SF_RENDERER_H
    drawer_live=ld_prismal_drawer_live_draw();
#endif
    int downsample_icon = !drawer_live && is_small_icon &&
        (sampling & LD_SAMPLING_ICON_ENABLED) &&
        (ld_glass_filter_is_icon((uintptr_t)obj, raw_scope) || exact_shared_icon);
    int rf_flying_shared = 0;
#ifdef LD_ICON_SF_RENDERER_H
    rf_flying_shared = prismal_active &&
        (ld_glass_legacy_sampling_supported() || ld_glass_phone_motion_ready()) &&
        !drawer_live && !downsample_icon &&
        window_blur == 1 &&
        raw_scope != LD_GLASS_SCOPE_POPUP &&
        scope != LD_GLASS_SCOPE_POPUP && scope != LD_GLASS_SCOPE_RECENTS &&
        (sampling & LD_SAMPLING_OVERRIDE_ENABLED) &&
        atomic_load_explicit(&g_ld_rf_live, memory_order_acquire) &&
        (ld_rf_flying_full_shared_in_root() || (is_small_icon && ld_rf_flying_in_root()));
#endif
    int (*sm_shared)(uint64_t) = __atomic_load_n(&g_scroll_motion_shared_eligible_fn, __ATOMIC_ACQUIRE);
    int (*sm_shared_for)(uint64_t, const void *) = __atomic_load_n(&g_scroll_motion_shared_eligible_for_fn, __ATOMIC_ACQUIRE);
    int scroll_shared = prismal_active &&
        (ld_glass_legacy_sampling_supported() || ld_glass_phone_motion_ready()) &&
        !drawer_live && !downsample_icon && !rf_flying_shared &&
        window_blur == 1 &&
        raw_scope != LD_GLASS_SCOPE_POPUP &&
        scope != LD_GLASS_SCOPE_POPUP && scope != LD_GLASS_SCOPE_RECENTS &&
        !ld_glass_is_dock_target(raw_scope, scope) &&
        (sampling & LD_SAMPLING_OVERRIDE_ENABLED) &&
        (sm_shared_for ? sm_shared_for(sampling, obj) : (sm_shared ? sm_shared(sampling) : 0));
    int use_shared_cache = downsample_icon || scroll_shared || rf_flying_shared;
    if (is_small_icon && exact_icon_draw && raw_scope==LD_GLASS_SCOPE_GLOBAL &&
        g_home_options.debug_logging) {
        static unsigned reports;
        if(__atomic_load_n(&reports,__ATOMIC_RELAXED)<8u&&
           __atomic_fetch_add(&reports,1u,__ATOMIC_RELAXED)<8u) {
            int32_t rate=0;memcpy(&rate,(uint8_t*)obj+0x34u,sizeof rate);
            ld_blog("icon sampling exact owner window=%u override=%d enabled=%d admitted=%d stock_rate=%d",
                    window_blur,!!(sampling&LD_SAMPLING_OVERRIDE_ENABLED),
                    !!(sampling&LD_SAMPLING_ICON_ENABLED),downsample_icon,rate);
        }
    }
    if (!use_shared_cache && ld_glass_phone_high_quality_capture(sampling) && window_blur<=1u) {
        /* The phone's shared PassBlur path bypasses the attested Compose
         * scale. For an explicit >25% setting enter the native live path
         * before Draw's cache prelookup. Keep its original animation input. */
        int32_t rate=0;
        memcpy(&rate,(uint8_t*)obj+0x34u,4);
        if(rate>=0) {
            const int32_t live_rate=-1;
            memcpy((uint8_t*)obj+0x34u,&live_rate,4);
            static unsigned reports;
            if(__atomic_fetch_add(&reports,1u,__ATOMIC_RELAXED)<6u)
                ld_blog("phone stationary sampling live rate %d->-1 scale=%.2f",rate,
                        (double)ld_glass_sampling_target(sampling));
        }
    } else if (use_shared_cache && ld_glass_phone_motion_ready() && window_blur<=1u) {
        int32_t rate=0;
        memcpy(&rate,(uint8_t*)obj+0x34u,4);
        if(rate<0) {
            const int32_t shared_rate=0;
            memcpy((uint8_t*)obj+0x34u,&shared_rate,4);
        }
    }
    if (((sampling & LD_SAMPLING_OVERRIDE_ENABLED) && ld_glass_legacy_sampling_supported()) || drawer_live) {
        /* Set pass_blur_rate = -1 in BOTH UnwrapGlassFilter and AcquireGlassBlurTextures
         * (matching abae314f) so DrawHyperMaterial sees rate = -1 before choosing
         * the shared pass_blur cache path. Only use shared cache (rate = 0) for 1x1
         * icons when the user explicitly enables icon_downsample == 1. */
        int32_t rate_i = 0;
        uint8_t *rate_ptr = (uint8_t *)obj + 0x34u;
        memcpy(&rate_i, rate_ptr, sizeof(rate_i));
        if (!use_shared_cache && rate_i >= 0) {
            int32_t live_rate = -1;
            int change_rate=1;
#ifdef LD_ICON_SF_RENDERER_H
            if(drawer_live){
                /* FindGlassFilter returns a borrowed member of the current
                 * DrawHyperMaterial's live input. Restore its rate on return
                 * instead of permanently changing a retained drawer recipe. */
                if(!g_ld_gse_draw_kind->drawer_rate_filter){
                    g_ld_gse_draw_kind->drawer_rate_filter=obj;
                    g_ld_gse_draw_kind->drawer_saved_rate=rate_i;
                }else if(g_ld_gse_draw_kind->drawer_rate_filter!=obj){
                    g_ld_gse_draw_kind->drawer_identity=-1;
                    change_rate=0;
                }
            }
#endif
            if(change_rate)memcpy(rate_ptr, &live_rate, sizeof(live_rate));
        } else if (use_shared_cache && rate_i < 0) {
            int32_t shared_rate = 0;
            memcpy(rate_ptr, &shared_rate, sizeof(shared_rate));
        }
    }
    if (__atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE)) {
        uint8_t *base = (uint8_t *)obj;
        float blur_px = ld_prismal_current_blur_px_for_scope(scope);
        float br = blur_px >= 0.5f ? blur_px : 0.01f;
        float bg = 0.01f; /* always triggers MakeBaseBlurImage sharp bypass for +0x148 */
        static const unsigned zero_idx[] = { 24, 28, 30, 31, 32, 33 }; /* darker, bg_brightness, brightness, inner_white, inner_mix, luminance_amount */
        static const unsigned one_idx[] = { 27, 29, 38 }; /* bg_saturation, saturation, burn */
        const float z = 0.0f, o = 1.0f;
        memcpy(base + ld_native_glass_fields[22].offset, &br, sizeof(float));
        memcpy(base + ld_native_glass_fields[23].offset, &bg, sizeof(float));
        for (size_t i = 0; i < sizeof(zero_idx) / sizeof(zero_idx[0]); i++) {
            memcpy(base + ld_native_glass_fields[zero_idx[i]].offset, &z, sizeof(float));
        }
        for (size_t i = 0; i < sizeof(one_idx) / sizeof(one_idx[0]); i++) {
            memcpy(base + ld_native_glass_fields[one_idx[i]].offset, &o, sizeof(float));
        }
    }
    if (prismal_active && raw_scope == LD_GLASS_SCOPE_POPUP && window_blur == 0)
        return LD_GLASS_ACQUIRE_LIVE_POPUP;
    if (scroll_shared || rf_flying_shared)
        return LD_GLASS_ACQUIRE_SCROLL_SHARED;
    if (scope == LD_GLASS_SCOPE_LARGE_FOLDER)
        return LD_GLASS_ACQUIRE_FOLDER;
    if (downsample_icon)
        return LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON;
#ifdef LD_GSE_ICON_IDENTITY
    /* Do not infer transition from draw cadence, workspace page latches or
     * a timer. The actual draw's partial opacity is a synchronous witness.
     * Only exact ordinary icon ownership and the verified engine qualify.
     * Keep rate=-1 and all native capture inputs untouched. */
    if (prismal_active && g_home_options.glass_enabled && g_home_options.glass_icons &&
        (sampling & LD_SAMPLING_OVERRIDE_ENABLED) &&
        __atomic_load_n(&g_ld_ws_icon_fade_sampling_ready,__ATOMIC_ACQUIRE) &&
        __atomic_load_n(&g_ws_is_laptop_mode,__ATOMIC_ACQUIRE) &&
        (raw_scope==LD_GLASS_SCOPE_GLOBAL || raw_scope==LD_GLASS_SCOPE_ICON) &&
        exact_icon_draw && g_ld_gse_draw_kind->opacity_known &&
        g_ld_gse_draw_kind->effective_opacity >= 0.f &&
        g_ld_gse_draw_kind->effective_opacity < 1.f)
        return LD_GLASS_ACQUIRE_WS_FADE_ICON;
#endif
    return LD_GLASS_ACQUIRE_NATIVE;
}

static inline enum ld_glass_acquire_mode ld_glass_apply_obj(void *obj, int from_unwrap)
{
    return ld_glass_apply_obj_with_policy(obj, from_unwrap, ld_glass_sampling_current());
}

static int (*g_scroll_motion_acq_before_fn)(void *canvas, void *filter, uintptr_t id, uintptr_t engaged, uint64_t sampling, void *tx_buf) __attribute__((unused));
static int (*g_scroll_motion_acq_after_fn)(void *tx_buf, bool ok, const void *result) __attribute__((unused));

/* Canvas::AcquireGlassBlurTextures reads blur_refract/blur_background straight from the
 * filter; apply the customization right before it so icon/folder blur follows it. */
static bool ld_acquire_blur_hook(void *canvas, void *filter, void *a2, void *a3, void *a4, void *a5, int w6, float s0)
{
    enum ld_glass_acquire_mode mode = LD_GLASS_ACQUIRE_NATIVE;
    uint64_t sampling = ld_glass_sampling_effective_snapshot();
    if (filter && (g_home_options.soft_glass_enabled ||
                   __atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE))) {
        mode = ld_glass_apply_obj_with_policy(filter, 0, sampling);
#ifdef LD_GSE_ICON_IDENTITY
        /* A nested Acquire on a different Canvas is not the witnessed draw. */
        if (mode==LD_GLASS_ACQUIRE_WS_FADE_ICON &&
            (!canvas || canvas!=g_ld_gse_draw_kind->canvas))
            mode=LD_GLASS_ACQUIRE_NATIVE;
#endif
#ifdef LD_PREVIEW_DIAG_H
        /* Observe producer-side Acquire even outside DrawHyperMaterial.
         * Its caller offset is raw evidence, not an inferred folder model ID. */
        int64_t owner=0;
        if (__atomic_load_n(&g_diag_logging,__ATOMIC_RELAXED) &&
            ((owner=ld_preview_owner_get((uintptr_t)filter))>0 || mode==LD_GLASS_ACQUIRE_FOLDER)) {
            static unsigned preview_acquires;
            if (__atomic_load_n(&preview_acquires,__ATOMIC_RELAXED)<128u) {
                int32_t group = 0, rate = 0;
                memcpy(&group, (const uint8_t *)filter + 0x12cu, sizeof group);
                memcpy(&rate, (const uint8_t *)filter + 0x34u, sizeof rate);
                uintptr_t lr = (uintptr_t)__builtin_return_address(0);
                uintptr_t off = g_glass_eng_base && lr >= g_glass_eng_base &&
                    lr - g_glass_eng_base < 0x4000000u ? lr - g_glass_eng_base : 0;
                int scope=ld_glass_filter_scope_lookup((uintptr_t)filter);
                struct ld_preview_diag_sample sample={.id=group,.index=(int64_t)off,
                    .sx=scope,.sy=rate,.status=LD_PREVIEW_OK,.values={(uint64_t)owner}};
                static __thread struct ld_preview_diag_seen seen[LD_PREVIEW_DIAG_SEEN_MAX];
                if (ld_preview_diag_new_sample(seen,&sample) &&
                    ld_preview_diag_claim(&preview_acquires,1,128))
                    LD_PREVIEW_RECORD("preview diag folder-acquire scope=%d native_lr_off=0x%lx effective_rate=%d group=%d model_id=%lld",
                         scope,(unsigned long)off,rate,group,(long long)owner);
            }
        }
#endif
        static unsigned calls;
        unsigned n = __atomic_fetch_add(&calls, 1u, __ATOMIC_RELAXED);
        float orig_s0 = s0;
        if (mode==LD_GLASS_ACQUIRE_WS_FADE_ICON) {
            if (g_home_options.debug_logging) {
                /* Time is only a debug-log throttle, never a rendering
                 * decision. Keep later transitions observable after startup. */
                static __thread int64_t last_report_ns;
                struct timespec now;
                if (clock_gettime(CLOCK_MONOTONIC,&now)==0) {
                    int64_t ns=(int64_t)now.tv_sec*1000000000LL+now.tv_nsec;
                    if (!last_report_ns || ns-last_report_ns>=500000000LL) {
                        last_report_ns=ns;
                        ld_blog("ws icon native fade: opacity=%.3f native_alpha=%.3f",
                            (double)g_ld_gse_draw_kind->effective_opacity,(double)s0);
                    }
                }
            }
        }
        if (mode != LD_GLASS_ACQUIRE_DOWNSAMPLED_ICON &&
            mode != LD_GLASS_ACQUIRE_SCROLL_SHARED &&
            mode != LD_GLASS_ACQUIRE_WS_FADE_ICON &&
#ifdef LD_ICON_SF_RENDERER_H
            !ld_prismal_drawer_live_draw() &&
#endif
            (sampling & LD_SAMPLING_OVERRIDE_ENABLED) &&
            ld_glass_legacy_sampling_supported() &&
            s0 > 0.0f && s0 < 1.0f) {
            s0 = 1.0f;
        }
        if (n < 8u || (orig_s0 > 0.0f && orig_s0 < 0.99f && n < 32u)) {
            ld_blog("glass AcquireBlur hook active f=%p s0=%.3f->%.3f", filter, (double)orig_s0, (double)s0);
        }
    }
    int prev_acq = g_tls_in_glass_acquire;
    uint64_t prev_sampling = g_tls_glass_sampling_policy;
    g_tls_in_glass_acquire = mode;
    g_tls_glass_sampling_policy = sampling;
    /* Separate synchronous native capture work from the Element walk and
     * GPU completion interval. Count actual Compose/reflect calls, rather
     * than assuming a negative rate always misses the engine cache. */
    struct ld_ws_icon_capture_sample sample={0};
    struct ld_ws_icon_capture_sample *previous_sample=g_tls_ws_icon_capture_sample;
    int measuring=0,exact_owner=0,live=0;
    struct timespec begin={0},end={0};
#ifdef LD_GSE_ICON_IDENTITY
    if(g_home_options.debug_logging&&filter&&
       __atomic_load_n(&g_ws_is_laptop_mode,__ATOMIC_ACQUIRE)&&
       g_ld_gse_draw_kind&&g_ld_gse_draw_kind->kind==LD_GLASS_KIND_SMALL_ICON){
        uintptr_t vt=0;memcpy(&vt,filter,sizeof vt);
        if(vt&&vt==__atomic_load_n(&g_glass_vt_expect,__ATOMIC_ACQUIRE)){
            int32_t rate=0;memcpy(&rate,(const uint8_t*)filter+0x34u,sizeof rate);
            live=rate<0;exact_owner=g_ld_gse_draw_kind->icon_identity==1;
            measuring=clock_gettime(CLOCK_MONOTONIC,&begin)==0;
        }
    }
#endif
    g_tls_ws_icon_capture_sample=measuring?&sample:NULL;
#if defined(LD_ICON_SF_RENDERER_H) && defined(LD_GSE_ICON_IDENTITY)
    struct ld_drawer_parent_key_tx drawer_tx={0};
    struct ld_gse_draw_kind *draw=g_ld_gse_draw_kind;
    int drawer_private=0;
    if(ld_prismal_drawer_live_draw()&&mode==LD_GLASS_ACQUIRE_NATIVE&&filter&&a5&&w6==0&&
       (uintptr_t)__builtin_return_address(0)==g_ld_drawer_parent_engine_base+0xc3f2a0u&&
       draw&&draw->canvas==canvas&&ld_icon_bg_owner_drawer((uintptr_t)filter)&&
       !ld_preview_owner_get((uintptr_t)filter)){
        drawer_private=ld_drawer_parent_key_before(canvas,filter,(uintptr_t)a3,(uintptr_t)a4,&drawer_tx);
        if(!drawer_private)
            drawer_private=ld_drawer_root_key_before(canvas,filter,(uintptr_t)a3,(uintptr_t)a4,&drawer_tx);
    }
    int scroll_private=0;
    _Alignas(16) uint8_t scroll_tx_buf[128];
    uintptr_t acq_lr=(uintptr_t)__builtin_return_address(0);
    int (*sm_before)(void*,void*,uintptr_t,uintptr_t,uint64_t,void*)=
        __atomic_load_n(&g_scroll_motion_acq_before_fn,__ATOMIC_ACQUIRE);
    int (*sm_after)(void*,bool,const void*)=
        __atomic_load_n(&g_scroll_motion_acq_after_fn,__ATOMIC_ACQUIRE);
    int sm_pa=__atomic_load_n(&g_prismal_glass_active,__ATOMIC_ACQUIRE);
    int sm_cv=__atomic_load_n(&g_ld_compose_scale_verified,__ATOMIC_ACQUIRE);
    int scroll_callsite=ld_glass_phone_motion_ready()
        ? ld_phone_acquire_return(__atomic_load_n(&g_ld_phone_motion_attested_base,__ATOMIC_ACQUIRE),acq_lr,w6)
        : ((w6==0&&acq_lr==g_ld_drawer_parent_engine_base+0xc3f2a0u)||
           (w6==1&&acq_lr==g_ld_drawer_parent_engine_base+0xc35bb0u));
    int scroll_raw_scope=filter?ld_glass_filter_scope_lookup((uintptr_t)filter):LD_GLASS_SCOPE_GLOBAL;
    int scroll_dock=ld_glass_is_dock_target(scroll_raw_scope,scroll_raw_scope);
    if(!drawer_private&&sm_before&&sm_after&&
       (mode==LD_GLASS_ACQUIRE_NATIVE||mode==LD_GLASS_ACQUIRE_FOLDER)&&
       sm_pa&&sm_cv&&filter&&a5&&scroll_callsite&&!scroll_dock){
        scroll_private=sm_before(canvas,filter,(uintptr_t)a3,(uintptr_t)a4,sampling,scroll_tx_buf);
    }
#endif
    bool ok = g_orig_acquire_blur(canvas, filter, a2, a3, a4, a5, w6, s0);
#if defined(LD_ICON_SF_RENDERER_H) && defined(LD_GSE_ICON_IDENTITY)
    if(scroll_private){
        int scroll_res=sm_after(scroll_tx_buf,ok,a5);
        if(g_scroll_motion_debug_acq_fn)g_scroll_motion_debug_acq_fn(1,scroll_res>0);
        if(scroll_res<0)
            ok=g_orig_acquire_blur(canvas,filter,a2,a3,a4,a5,w6,s0);
    }
    /* The original rate is restored even on a capture failure. If a private
     * cache hit cannot be proven to belong to this mask/frame, discard it
     * using native Acquire's existing result ownership path. */
    int drawer_result=drawer_private?ld_drawer_parent_key_after(&drawer_tx,ok,a5):0;
    if(drawer_result<0)
        ok=g_orig_acquire_blur(canvas,filter,a2,a3,a4,a5,w6,s0);
    if(g_home_options.debug_logging&&ld_prismal_drawer_live_draw()){
        static __thread unsigned proven,fallback,retry,endpass,elided,recovered,reuse_failed;
        static __thread uint64_t last;
        proven+=drawer_result>0;fallback+=drawer_result<=0;retry+=drawer_result<0;
        endpass+=drawer_tx.endpass_seen;
        elided+=drawer_result>0&&drawer_tx.reuse.phase==LD_DRAWER_PASS_CLIP_DEFERRED;
        recovered+=drawer_tx.reuse.phase==LD_DRAWER_PASS_RECOVERED;
        reuse_failed+=drawer_tx.reuse.phase==LD_DRAWER_PASS_FAILED;
        struct timespec now;
        if(!clock_gettime(CLOCK_MONOTONIC,&now)){
            uint64_t ms=(uint64_t)now.tv_sec*1000u+now.tv_nsec/1000000u;
            if(ms-last>=500u){last=ms;ld_blog("drawer capture batch: proven=%u fallback=%u retry=%u endpass_seen=%u endpass_elided=%u recovered=%u reuse_failed=%u",proven,fallback,retry,endpass,elided,recovered,reuse_failed);proven=fallback=retry=endpass=elided=recovered=reuse_failed=0;}
        }
    }
#endif
    g_tls_ws_icon_capture_sample=previous_sample;
    if(measuring&&clock_gettime(CLOCK_MONOTONIC,&end)==0){
        static __thread struct {unsigned n,exact,live,compose,reflect,failed;uint64_t us,max_us;} batch;
        static __thread uint64_t report_ms;
        uint64_t ns=(uint64_t)(end.tv_sec-begin.tv_sec)*1000000000u+end.tv_nsec-begin.tv_nsec;
        uint64_t us=ns/1000u,now_ms=(uint64_t)end.tv_sec*1000u+end.tv_nsec/1000000u;
        ++batch.n;batch.exact+=exact_owner;batch.live+=live;batch.failed+=!ok;
        batch.compose+=sample.compose;batch.reflect+=sample.reflect;
        batch.us+=us;if(us>batch.max_us)batch.max_us=us;
        if(now_ms-report_ms>=500u){
            ld_blog("ws icon acquire batch: n=%u exact=%u live=%u compose=%u reflect=%u failed=%u cpu_us=%llu max_us=%llu",
                batch.n,batch.exact,batch.live,batch.compose,batch.reflect,batch.failed,
                (unsigned long long)batch.us,(unsigned long long)batch.max_us);
            memset(&batch,0,sizeof batch);report_ms=now_ms;
        }
    }
    g_tls_glass_sampling_policy = prev_sampling;
    g_tls_in_glass_acquire = prev_acq;
    return ok;
}

static void *ld_unwrap_glass_hook(void *filter, int depth)
{
    void *res = g_orig_unwrap_glass(filter, depth);
    if (res && (g_home_options.soft_glass_enabled ||
                __atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE))) {
        ld_glass_apply_obj(res, 1);
        static unsigned calls;
        unsigned n = __atomic_fetch_add(&calls, 1u, __ATOMIC_RELAXED);
        if (n == 0) ld_blog("glass Unwrap hook active res=%p", res);
    }
    return res;
}

#if defined(__aarch64__)
/* AArch64 nontrivial std::shared_ptr return uses x8 (not x0/x1).
 * Call the verified original with its own return storage, then propagate
 * only identity metadata; do not keep a borrowed pointer or retain a ref. */
__attribute__((used,noinline)) static void ld_glass_shared_scope_impl(
        const void *src, struct ld_cpp_shared_ptr *out, uintptr_t caller_lr)
{
    register const void *x0_arg __asm__("x0") = src;
    register void *x8_ret __asm__("x8") = out;
    register uintptr_t x16_fn __asm__("x16") = (uintptr_t)g_orig_glass_shared;
    __asm__ volatile(
        "blr x16\n"
        : "+r"(x0_arg), "+r"(x8_ret), "+r"(x16_fn)
        :
        : "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x9", "x10", "x11",
          "x12", "x13", "x14", "x15", "x17", "x30",
          "v0", "v1", "v2", "v3", "v4", "v5", "v6", "v7",
          "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23",
          "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31", "cc", "memory");
    if (!__atomic_load_n(&g_glass_shared_scope_ready, __ATOMIC_ACQUIRE) ||
        !src || !out || !out->ptr || out->ptr==src) return;
    uintptr_t srcvt=0, dstvt=0;
    /* The verified shared() constructor embeds the filter at ctrl+24.
     * A different lifetime layout must not leave a stale identity. */
    if (!out->ctrl || (uintptr_t)out->ptr < (uintptr_t)out->ctrl ||
        (uintptr_t)out->ptr - (uintptr_t)out->ctrl != 0x18u ||
        ((uintptr_t)src & LD_FILTER_SCOPE_MASK) ||
        ((uintptr_t)out->ptr & LD_FILTER_SCOPE_MASK)) {
        ld_glass_filter_scope_erase((uintptr_t)out->ptr);
        return;
    }
    /* Both objects are live during this verified native copy call; avoid
     * process_vm_readv syscalls on the display-list construction path. */
    memcpy(&srcvt,src,sizeof srcvt);
    memcpy(&dstvt,out->ptr,sizeof dstvt);
    if (!srcvt || srcvt!=dstvt) {
        ld_glass_filter_scope_erase((uintptr_t)out->ptr);
        return;
    }
    ld_preview_owner_copy((uintptr_t)src,(uintptr_t)out->ptr);
    if(g_home_options.glass_enabled&&g_home_options.glass_icons)ld_icon_bg_owner_copy((uintptr_t)src,(uintptr_t)out->ptr);
    else ld_icon_bg_owner_erase((uintptr_t)out->ptr);
#ifdef LD_PREVIEW_MOTION_NATIVE_H
    ld_preview_motion_clone_bind((uintptr_t)src,(uintptr_t)out->ptr,caller_lr,ld_preview_owner_get((uintptr_t)out->ptr));
#else
    (void)caller_lr;
#endif
    if ((ld_glass_sampling_current() & (LD_SAMPLING_OVERRIDE_ENABLED|LD_SAMPLING_ICON_ENABLED))
            == (LD_SAMPLING_OVERRIDE_ENABLED|LD_SAMPLING_ICON_ENABLED))
        ld_glass_filter_scope_clone((uintptr_t)src,(uintptr_t)out->ptr);
    else
        ld_glass_filter_icon_clone_erase((uintptr_t)out->ptr);
    if(g_home_options.debug_logging) {
        static unsigned reports;
        if(__atomic_fetch_add(&reports,1u,__ATOMIC_RELAXED)<16u)
            ld_blog("glass shared scope: src=%p clone=%p icon=%d",src,out->ptr,
                    ld_glass_filter_icon_clone_lookup((uintptr_t)out->ptr));
    }
}

__attribute__((naked,used)) static void ld_glass_shared_scope_hook(void)
{
    __asm__ volatile(
        "mov x1, x8\n"
        "mov x2, x30\n"
        "b ld_glass_shared_scope_impl\n");
}

#endif

/* Pin the proven 1383 allocation and destruction ABI, not merely a
 * symbol name: shared() saves the x8 output pointer, allocates 344 bytes,
 * embeds the filter at +24 and writes the object/control pair to *out.
 * The emplace destructor accesses the four owned vectors at +24 relative
 * to D2, so cleanup can erase exactly the copied object's address. */
static bool ld_glass_shared_lifetime_verified(const struct ld_hyper_engine_info *eng,
        uintptr_t shared, uintptr_t emplace, uintptr_t d2, uintptr_t d0)
{
    if(!shared || !emplace || !d2 || !d0 || shared==emplace || shared==d2 ||
       shared==d0 || emplace==d2 || emplace==d0 || d2==d0) return false;
    if(shared<eng->text_start || shared>eng->text_end || eng->text_end-shared<0x200u ||
       emplace<eng->text_start || emplace>eng->text_end || eng->text_end-emplace<84u ||
       d2<eng->text_start || d2>eng->text_end || eng->text_end-d2<84u ||
       d0<eng->text_start || d0>eng->text_end || eng->text_end-d0<84u) return false;
    static const uint32_t pat_head[5]={0xa9bc67feu,0xa9015ff8u,0xa90257f6u,
        0xa9034ff4u,0xaa0003f4u};
    const uint32_t *sw=(const uint32_t *)shared;
    int is_pad344 = (sw[5]==0x52802b00u && sw[126]==0xd65f03c0u);
    int is_phone352 = (sw[5]==0x52802c00u && eng->text_end-shared>=0x208u && sw[128]==0xd65f03c0u);
    if(memcmp(sw,pat_head,sizeof pat_head) ||
       (!is_pad344 && !is_phone352) ||
       sw[6]!=0xaa0803f3u ||
       (sw[7]&0xfc000000u)!=0x94000000u ||
       sw[20]!=0xf8018f08u || sw[101]!=0xa9005678u) return false;
    /* Check distinct destructor bodies and their ABI-specific member offsets. */
    const uint32_t *ew=(const uint32_t *)emplace,*dw=(const uint32_t *)d2,*zw=(const uint32_t *)d0;
    static const uint32_t di[]={2,6,10,14};
    static const uint32_t member[]={200u,168u,120u,80u};
    if(ew[0]!=0xa9bf4ffeu || dw[0]!=ew[0] || zw[0]!=ew[0] ||
       ew[1]!=0xaa0003f3u || dw[1]!=ew[1] || zw[1]!=ew[1]) return false;
    for(size_t i=0;i<4;i++) {
        uint32_t reg=i?19u:0u;
        uint32_t base=0xf9400000u|(reg<<5);
        uint32_t direct=base|((member[i]/8u)<<10);
        uint32_t embedded=base|(((member[i]+24u)/8u)<<10);
        if(dw[di[i]]!=direct || zw[di[i]]!=direct || ew[di[i]]!=embedded) return false;
    }
    return true;
}

static void ld_glass_emplace_destroy_hook(void *ctrl)
{
    if (ctrl) {
        ptrdiff_t off = __atomic_load_n(&g_ld_glass_emplace_offset, __ATOMIC_ACQUIRE);
#if defined(__aarch64__)
        if(__atomic_load_n(&g_glass_shared_scope_ready,__ATOMIC_ACQUIRE)) off=0x18;
#endif
        ld_glass_filter_scope_erase((uintptr_t)ctrl + (uintptr_t)off);
    }
    g_orig_glass_emplace_destroy(ctrl);
}

static void ld_glass_dtor_d2_hook(void *self)
{
    if (self) ld_glass_filter_scope_erase((uintptr_t)self);
    g_orig_glass_dtor_d2(self);
}

static void ld_glass_dtor_d0_hook(void *self)
{
    if (self) ld_glass_filter_scope_erase((uintptr_t)self);
    g_orig_glass_dtor_d0(self);
}

static void ld_glass_filter_hook_install(const struct native_api *api)
{
    static bool unwrap_installed;
    static bool acq_installed;
    static bool destroy_attempted;
    if ((unwrap_installed && acq_installed && destroy_attempted) || !api || !api->hook ||
        (!g_home_options.glass_enabled && !g_home_options.soft_glass_enabled &&
         !__atomic_load_n(&g_prismal_glass_active, __ATOMIC_ACQUIRE))) return;
    struct ld_hyper_engine_info eng;
    if (!ld_hyper_engine_locate(&eng)) return;
    g_glass_eng_base = eng.elf_base;
    if (!unwrap_installed) {
        static const uint32_t pat[8] = {
            0xa9bd5ffeu, 0xa90157f6u, 0xa9024ff4u, 0x2a0103f3u,
            0xaa0003f4u, 0xaa1f03e0u, 0xb4000ad4u, 0x7100427fu,
        };
        uintptr_t target = ld_he_resolve_sym_or_unique(&eng, "_ZN8impeller6Canvas15FindGlassFilterE",
                                                       0xc42840u, pat, NULL, 8);
        if (!target) {
            ld_blog("glass Unwrap pattern not found");
        } else {
            void *backup = NULL;
            if (api->hook((void *)target, (void *)ld_unwrap_glass_hook, &backup) == 0 && backup) {
                g_orig_unwrap_glass = (void *(*)(void *, int))backup;
                unwrap_installed = true;
                __atomic_store_n(&g_ws_motion_draw_skip_fn,ld_ws_motion_draw_skip,__ATOMIC_RELEASE);
                ld_blog("glass Unwrap hook installed at %p (off=0x%lx)",
                        (void *)target, (unsigned long)(target - eng.elf_base));
            } else {
                ld_blog("glass Unwrap hook failed");
            }
        }
    }
    if (!acq_installed) {
        static const uint32_t pat_acq[8] = {
            0x6db63befu, 0x6d0133edu, 0x6d022bebu, 0x6d0323e9u,
            0xa9047bfdu, 0xa9056ffcu, 0xa90667fau, 0xa9075ff8u,
        };
        uintptr_t acq = ld_he_resolve_sym_or_unique(&eng, "_ZN8impeller6Canvas24AcquireGlassBlurTexturesE",
                                                    0xc45964u, pat_acq, NULL, 8);
        if (!acq) {
            ld_blog("glass AcquireBlur pattern not found");
        } else {
            void *abak = NULL;
            if (api->hook((void *)acq, (void *)ld_acquire_blur_hook, &abak) == 0 && abak) {
                g_orig_acquire_blur = (bool (*)(void *, void *, void *, void *, void *, void *, int, float))abak;
                acq_installed = true;
                ld_blog("glass AcquireBlur hook installed at %p (off=0x%lx)",
                        (void *)acq, (unsigned long)(acq - eng.elf_base));
            } else {
                ld_blog("glass AcquireBlur hook failed");
            }
        }
    }
    __atomic_store_n(&g_ld_glass_sampling_path_ready,
                     unwrap_installed && acq_installed, __ATOMIC_RELEASE);
    if (!destroy_attempted) {
        destroy_attempted = true;
        int e_rc = -1, d2_rc = -1, d0_rc = -1;
        uintptr_t emplace_addr = ld_he_resolve_sym_prefix(
            &eng, "_ZNSt3_fl20__shared_ptr_emplaceIN7flutter18DlGlassImageFilterENS_9allocatorIS2_EEE16__on_zero_sharedEv");
        uintptr_t d2_addr = ld_he_resolve_sym_prefix(&eng, "_ZN7flutter18DlGlassImageFilterD2Ev");
        uintptr_t d0_addr = ld_he_resolve_sym_prefix(&eng, "_ZN7flutter18DlGlassImageFilterD0Ev");
#if defined(__aarch64__)
        uintptr_t shared_addr=ld_he_resolve_sym_prefix(&eng,"_ZNK7flutter18DlGlassImageFilter6sharedEv");
        bool clone_lifetime_ok=ld_glass_shared_lifetime_verified(&eng,shared_addr,emplace_addr,d2_addr,d0_addr);
#endif
        if (emplace_addr) {
            void *bak = NULL;
            if (api->hook((void *)emplace_addr, (void *)ld_glass_emplace_destroy_hook, &bak) == 0 && bak) {
                g_orig_glass_emplace_destroy = (void (*)(void *))bak;
                e_rc = 0;
            }
        }
        if (d2_addr) {
            void *bak = NULL;
            if (api->hook((void *)d2_addr, (void *)ld_glass_dtor_d2_hook, &bak) == 0 && bak) {
                g_orig_glass_dtor_d2 = (void (*)(void *))bak;
                d2_rc = 0;
            }
        }
        if (d0_addr) {
            void *bak = NULL;
            if (api->hook((void *)d0_addr, (void *)ld_glass_dtor_d0_hook, &bak) == 0 && bak) {
                g_orig_glass_dtor_d0 = (void (*)(void *))bak;
                d0_rc = 0;
            }
        }
        ld_blog("glass destroy hooks installed: emplace=%d d2=%d d0=%d", e_rc, d2_rc, d0_rc);
#if defined(__aarch64__)
        if(clone_lifetime_ok && e_rc==0 && d2_rc==0 && d0_rc==0 && !g_orig_glass_shared) {
            int rc=api->hook((void *)shared_addr,(void *)ld_glass_shared_scope_hook,&g_orig_glass_shared);
            /* A returned trampoline is retained even on an uncertain result:
             * forward stock behavior, never publish metadata on failure. */
            if(rc==0 && g_orig_glass_shared) {
                __atomic_store_n(&g_preview_scene_shared_entry,shared_addr,__ATOMIC_RELEASE);
                /* Optional old no-rect scene branch: exact FFI dispatcher
                 * stores actual width/height as float2 at filter+0x10. */
                static const uint32_t size_words[]={0xf9401808u,0xb4000248u,0x6e180420u,0x2f044401u,0xd2effe09u,0x6f07e7e2u,0x2ea0f824u,0x0e616803u,0x6ee0f842u,0x2ea4e465u,0x4e221c00u,0x4e080d22u,0x2ee51c64u,0x2ea3e425u,0x4ee23c00u,0x0ea12800u,0x2ee51c81u,0x2e611c60u,0xfd000900u,0xd65f03c0u};
                uintptr_t sf=ld_he_resolve_sym_prefix(&eng,"_ZN5tonic13FfiDispatcherIN7flutter11ImageFilterEMS2_FvddEXadL_ZNS2_13setActualSizeEddEEE4Call");
                uint32_t w[sizeof size_words/sizeof size_words[0]];
                int size_ok=sf>=eng.text_start&&sf<=eng.text_end&&eng.text_end-sf>=sizeof w&&ld_read_heap(sf,w,sizeof w)&&!memcmp(w,size_words,sizeof w);
                __atomic_store_n(&g_preview_scene_native_size_ready,size_ok,__ATOMIC_RELEASE);
            }
            __atomic_store_n(&g_glass_shared_scope_ready,rc==0 && g_orig_glass_shared,__ATOMIC_RELEASE);
            ld_blog("glass shared scope hook result=%d ready=%d",rc,g_glass_shared_scope_ready);
        } else {
            ld_blog("glass shared scope disabled: clone/destruction ABI or cleanup unverified");
        }
#endif
    }
}
#endif
