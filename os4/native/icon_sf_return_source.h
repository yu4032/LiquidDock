#ifndef LD_ICON_SF_RETURN_SOURCE_H
#define LD_ICON_SF_RETURN_SOURCE_H
/* Exact 1383 launcher adapter. See docs/os4/sf-return-1383.md.
 * No Dart calls or retained heap addresses, no SF transactions. */
#include "icon_sf_return.h"
#include "icon_sf_diagnostics.h"
#ifndef LD_RF_SOURCE_TEST
#include "dart_heap.h"
#endif
static uintptr_t g_rf_dart_base;
struct ld_rf_claim { int64_t owner,item,container; uint64_t ns,screen; unsigned live_epoch; };
static struct ld_rf_claim g_rf_claim;
static inline uint64_t ld_rf_clock(void) {
    struct timespec t;
    return clock_gettime(CLOCK_MONOTONIC,&t) ? 0 :
        (uint64_t)t.tv_sec*UINT64_C(1000000000)+(uint64_t)t.tv_nsec;
}
static inline int ld_rf_obj(const struct ld_dart_context*c,uintptr_t p) {
    return p>=4096 && (p&1) && p!=c->x[22] && p<UINTPTR_MAX-0x1000;
}
static int ld_rf_slot(uintptr_t fp,unsigned off,uintptr_t *out) {
    return fp>4096+off && !(fp&7) && ld_read_heap(fp-off,out,sizeof *out);
}
static int ld_rf_frame(uintptr_t fp,uintptr_t pair[2]) {
    return fp>=4096 && !(fp&7) && fp<UINTPTR_MAX-16 &&
           ld_read_heap(fp,pair,16) && pair[0]>fp && pair[0]-fp<65536;
}
static int ld_rf_pp_equal(const struct ld_dart_context*c,uintptr_t value,size_t off) {
    uintptr_t k;
    return c->x[27]>=4096 && c->x[27]<UINTPTR_MAX-off-8 &&
           ld_read_heap(c->x[27]+off,&k,8) && (uint32_t)value==(uint32_t)k;
}
static void ld_rf_claim_cb(const struct ld_dart_context*c) {
    struct ld_rf_claim cl={0};
    uintptr_t driver=0, item, argument, a[2], b[2]; unsigned char fields[72]; int64_t id,kind,x,y,container;
    if(c->x[30]!=g_rf_dart_base+0x19620e8)
        ld_rf_note(LD_RF_CLAIM_CALLER,"claim rejected: caller");
    else if(!ld_rf_slot(c->x[29],8,&driver) || !ld_rf_obj(c,driver))
        ld_rf_note(LD_RF_CLAIM_DRIVER,"claim rejected: driver");
    else if(!ld_rf_pp_equal(c,ld_heap_u32(driver,0x97),0x2b608))
        ld_rf_note(LD_RF_CLAIM_DIRECTION,"claim rejected: not return direction");
    /* Current startPop's _getItemInfo result, not driver+0xc7, which
       is written only after _initStrategy returns. Reject all other callers. */
    else if(!ld_rf_frame(c->x[29],a) || a[1]!=g_rf_dart_base+0x1b9eab4 ||
       !ld_rf_frame(a[0],b) || b[1]!=g_rf_dart_base+0x1f882c0)
        ld_rf_note(LD_RF_CLAIM_STACK,"claim rejected: startPop strategy stack");
    else if(!ld_rf_slot(b[0],0x1a0,&item) || !ld_rf_slot(a[0],0x38,&argument) ||
       item!=argument || !ld_rf_obj(c,item) || !ld_read_heap(item+7,fields,sizeof fields))
        ld_rf_note(LD_RF_CLAIM_TARGET,"claim rejected: target slot or model read");
    else {
        memcpy(&id,fields,8); memcpy(&kind,fields+8,8); memcpy(&x,fields+24,8);
        memcpy(&y,fields+32,8); memcpy(&container,fields+64,8);
        int is_ordinary = (container==-100 || container==-101);
        int is_lf_exposed = 0;
#ifdef LD_PREVIEW_LATTICE_H
        if(!is_ordinary && container>0)
            is_lf_exposed = ld_preview_is_exposed_child(container, id);
#endif
        if(id>0 && kind==0 && x==1 && y==1 && (is_ordinary || is_lf_exposed)) {
            cl=(struct ld_rf_claim){(int64_t)c->x[2],id,is_lf_exposed?container:0,ld_rf_clock(),atomic_load(&g_ld_screen_state),atomic_load(&g_ld_rf_live_epoch)};
            ld_rf_note(LD_RF_CLAIM_OK,is_lf_exposed?"claim accepted: large-folder exposed icon":"claim accepted: ordinary workspace/dock icon");
        } else ld_rf_note(LD_RF_CLAIM_MODEL,"claim rejected: not ordinary workspace/dock/folder icon");
    }
    pthread_mutex_lock(&g_ld_rf_lock);
    ld_rf_drop_locked(); g_rf_claim=cl;
    pthread_mutex_unlock(&g_ld_rf_lock);
}
static int ld_rf_session_owner(const struct ld_dart_context*c,int64_t *owner) {
    uintptr_t a[2],b[2],delegate=0,v;
    if(!ld_rf_frame(c->x[29],a) || a[1]!=g_rf_dart_base+0x1966740 ||
       !ld_rf_frame(a[0],b)) return 0;
    if(b[1]==g_rf_dart_base+0x196398c) {
        if(!ld_rf_slot(b[0],8,&delegate)) return 0;
    } else if(b[1]==g_rf_dart_base+0x1f25550) {
        if(!ld_rf_slot(b[0],0x138,&v)||!ld_rf_obj(c,v)) return 0;
        delegate=ld_heap_pointer(c,v,0xf);
    } else return 0;
    uint32_t smi;
    if(!ld_rf_obj(c,delegate)||!ld_read_heap(delegate+0x3b,&smi,4)||(smi&1)) return 0;
    *owner=((int32_t)smi)/2;
    return 1;
}
static void ld_rf_started_cb(const struct ld_dart_context*c) {
    if(c->x[30]!=g_rf_dart_base+0x1f280f0 || !ld_rf_obj(c,c->x[1])) {
        ld_rf_note(LD_RF_START_CALLER,"start rejected: callback caller or receiver"); return;
    }
    uintptr_t cfg=0; int64_t owner,type,session;
    if(!ld_rf_session_owner(c,&owner)) {
        ld_rf_note(LD_RF_START_OWNER,"start rejected: session owner stack"); return;
    }
    if(!ld_rf_slot(c->x[29],0x60,&cfg) || !ld_rf_obj(c,cfg) ||
       !ld_read_heap(cfg+0x8f,&type,8)) {
        ld_rf_note(LD_RF_START_CONFIG,"start rejected: config"); return;
    }
    if(type!=2) { ld_rf_note(LD_RF_START_TYPE,"start rejected: not return type"); return; }
    if(!ld_read_heap(c->x[1]+0xf,&session,8) || session<0) {
        ld_rf_note(LD_RF_START_SESSION,"start rejected: native session"); return;
    }
    uintptr_t p; double value[4][2];
    for(int i=0;i<4;i++) {
        p=ld_heap_pointer(c,cfg,0xf+(unsigned)i*4u);
        if(!ld_rf_obj(c,p)||!ld_read_heap(p+7,value[i],16)) {
            ld_rf_note(LD_RF_START_SPRINGS,"start rejected: spring endpoints"); return;
        }
    }
    uint64_t t=ld_rf_clock(),screen=atomic_load(&g_ld_screen_state);
    pthread_mutex_lock(&g_ld_rf_lock);
    struct ld_rf_claim cl=g_rf_claim;
    int match=cl.item>0 && cl.live_epoch==atomic_load(&g_ld_rf_live_epoch) && cl.owner==owner && cl.screen==screen && cl.ns && t>=cl.ns &&
              t-cl.ns<=UINT64_C(2000000000);
    if(match) g_rf_claim=(struct ld_rf_claim){0};
    if(match) ld_rf_begin_item_locked(session,2,(struct ld_rf_rect){value[0][0],value[1][0],value[2][0],value[3][0]},
                          (struct ld_rf_rect){value[0][1],value[1][1],value[2][1],value[3][1]},screen,t,cl.container,cl.item);
    int accepted=match&&ld_rf_tracking();
    pthread_mutex_unlock(&g_ld_rf_lock);
    if(!match) ld_rf_note(LD_RF_START_CLAIM,"start rejected: claim owner, age, or display");
    else if(!accepted) ld_rf_note(LD_RF_START_GEOMETRY,"start rejected: geometry or rotation");
    else if(!(screen>>16)) ld_rf_note(LD_RF_START_PENDING,"start accepted: pending verified root extent");
    else ld_rf_note(LD_RF_START_OK,"start accepted: known display extent");
}
static void ld_rf_sample_cb(const struct ld_dart_context*c) {
    if(!ld_rf_tracking()) return;
    if(c->x[30]!=g_rf_dart_base+0x196b5c8) {
        ld_rf_note(LD_RF_RECT_CALLER,"rect rejected: caller"); return;
    }
    uintptr_t self=0; int64_t id; double raw[7];
    if(!ld_rf_slot(c->x[29],8,&self)||!ld_rf_obj(c,self)||!ld_read_heap(self+0xf,&id,8)||
       !ld_rf_obj(c,c->x[2])||!ld_read_heap(c->x[2]+0x13,raw,sizeof raw)) {
        ld_rf_note(LD_RF_RECT_DATA,"rect rejected: receiver or values"); return;
    }
    int event=ld_rf_update(id,(struct ld_rf_rect){raw[0],raw[2],raw[4],raw[6]},ld_rf_clock());
    if(event==1) ld_rf_note(LD_RF_RECT_FIRST,"rect accepted: first actual sample");
    else if(event==-1) ld_rf_note(LD_RF_RECT_INVALID,"end: invalid or expired sample");
#ifdef LD_ICON_SF_RENDERER_H
    if(event>=0) {
        void (*kick)(void)=__atomic_load_n(&g_rf_ui_kick_fn,__ATOMIC_ACQUIRE);
        if(kick) kick();
    }
#endif
}
static inline void ld_rf_notify_rf_ramp(uint64_t epoch) {
#ifdef LD_ICON_SF_RENDERER_H
    void (*fn)(uint64_t) = __atomic_load_n(&g_scroll_ramp_from_rf_fn, __ATOMIC_ACQUIRE);
    if (fn && epoch) fn(epoch);
#else
    (void)epoch;
#endif
}
static void ld_rf_clear_cb(const struct ld_dart_context*c) {
    (void)c;
    uint64_t fly_epoch = ld_rf_flying_epoch();
    if(ld_rf_tracking() && ld_rf_end_flying()) {
        ld_rf_notify_rf_ramp(fly_epoch);
        ld_rf_note(LD_RF_END_RESET,"end: reset");
    }
}
#ifndef LD_RF_SOURCE_TEST
static void ld_rf_cancel_cb(const struct ld_dart_context*c) {
    (void)c;
    uint64_t fly_epoch = ld_rf_flying_epoch();
    if(ld_rf_tracking() && ld_rf_end(-1)) {
        if (fly_epoch) ld_rf_notify_rf_ramp(fly_epoch);
        ld_rf_note(LD_RF_END_CANCEL,"end: cancel");
    }
}
static void ld_rf_offset_cb(const struct ld_dart_context*c) {
    (void)c;
    uint64_t fly_epoch = ld_rf_flying_epoch();
    if(ld_rf_tracking() && ld_rf_end(-1)) {
        if (fly_epoch) ld_rf_notify_rf_ramp(fly_epoch);
        ld_rf_note(LD_RF_END_OFFSET,"end: target adjustment");
    }
}
#endif
static void ld_rf_status_cb(const struct ld_dart_context*c) {
    if(!ld_rf_tracking() || !ld_rf_obj(c,c->x[1])) return;
    int64_t id;
    if(ld_read_heap(c->x[1]+0xf,&id,8) && id>=0 && id==(int64_t)c->x[3] &&
       !ld_rf_pp_equal(c,c->x[2],0x2b658) && !ld_rf_pp_equal(c,c->x[2],0x2b660)) {
        uint64_t fly_epoch = ld_rf_flying_epoch();
        int armed = ld_rf_land(id,ld_rf_clock());
        if (fly_epoch && !ld_rf_is_flying()) ld_rf_notify_rf_ramp(fly_epoch);
        if(armed) {
            ld_rf_note(LD_RF_END_STATUS,"landing: armed post-SF fade");
#ifdef LD_ICON_SF_RENDERER_H
            void (*kick)(void)=__atomic_load_n(&g_rf_ui_kick_fn,__ATOMIC_ACQUIRE);
            if(kick) kick();
#endif
        }
    }
}
static inline int64_t ld_rf_local_id(uint32_t driver_hash) {
    return driver_hash ? (((int64_t)1 << 40) | (int64_t)driver_hash) : -1;
}
static int ld_rf_read_dp_rect(const struct ld_dart_context *c, uintptr_t rect_obj,
                              double dpr, struct ld_rf_rect *out) {
    double ltrb[4];
    if (!ld_rf_obj(c, rect_obj) || !(dpr >= 0.5 && dpr <= 10.0) ||
        !ld_read_heap(rect_obj + 7, ltrb, sizeof ltrb)) return 0;
    double l = ltrb[0], t = ltrb[1], r = ltrb[2], b = ltrb[3];
    if (!(isfinite(l) && isfinite(t) && isfinite(r) && isfinite(b) && r > l && b > t)) return 0;
    *out = (struct ld_rf_rect){
        .cx = 0.5 * (l + r) * dpr,
        .cy = 0.5 * (t + b) * dpr,
        .w  = (r - l) * dpr,
        .h  = (b - t) * dpr
    };
    return ld_rf_finite(*out);
}
static void ld_rf_local_start_cb(const struct ld_dart_context *c) {
    if (c->x[30] != g_rf_dart_base + 0x1f890d4) return;
    uintptr_t driver = c->x[1];
    if (!ld_rf_obj(c, driver)) return;
    if (!ld_rf_pp_equal(c, ld_heap_u32(driver, 0x97), 0x2b608)) return;
    uintptr_t strat = ld_heap_pointer(c, driver, 0xab);
    uint64_t hdr = 0;
    if (!ld_rf_obj(c, strat) || !ld_read_heap(strat - 1, &hdr, sizeof hdr)) return;
    uint32_t cid = (uint32_t)((hdr >> 12) & 0xfffffu);
    if (cid != 0xd2fu && cid != 0xd2eu) return; /* Local flight (0xd2f) or SF pre-flight hide (0xd2e) */
    int is_local = (cid == 0xd2fu);
    uintptr_t item = 0, end_rect = 0;
    unsigned char fields[72];
    if (!ld_rf_slot(c->x[29], 0x1a0, &item) || !ld_rf_obj(c, item) ||
        !ld_read_heap(item + 7, fields, sizeof fields)) {
        if (is_local) ld_rf_note(LD_RF_LOCAL_START_REJECT, "local start rejected: item read failed");
        return;
    }
    int64_t id, kind, x, y, container;
    memcpy(&id, fields, 8);
    memcpy(&kind, fields + 8, 8);
    memcpy(&x, fields + 24, 8);
    memcpy(&y, fields + 32, 8);
    memcpy(&container, fields + 64, 8);
    int is_ordinary = (container == -100 || container == -101);
    int is_lf_exposed = 0;
#ifdef LD_PREVIEW_LATTICE_H
    if (!is_ordinary && container > 0)
        is_lf_exposed = ld_preview_is_exposed_child(container, id);
#endif
    if (!(id > 0 && kind == 0 && x == 1 && y == 1 && (is_ordinary || is_lf_exposed))) {
        if (is_local) ld_rf_note(LD_RF_LOCAL_START_REJECT, "local start rejected: ineligible icon model");
        return;
    }
    if (!ld_rf_slot(c->x[29], 0x1c8, &end_rect)) {
        if (is_local) ld_rf_note(LD_RF_LOCAL_START_REJECT, "local start rejected: end rect slot");
        return;
    }
    double dpr = (double)ld_rf_get_dpr();
    struct ld_rf_rect start_px, end_px;
    if (!ld_rf_read_dp_rect(c, c->x[3], dpr, &start_px) ||
        !ld_rf_read_dp_rect(c, end_rect, dpr, &end_px)) {
        if (is_local) ld_rf_note(LD_RF_LOCAL_START_REJECT, "local start rejected: invalid dp rect or dpr");
        return;
    }
    uint64_t screen = atomic_load(&g_ld_screen_state), t = ld_rf_clock();
    pthread_mutex_lock(&g_ld_rf_lock);
    if (is_local) {
        g_rf_claim = (struct ld_rf_claim){0};
        ld_rf_begin_local_locked(start_px, end_px, screen, t,
                                 is_lf_exposed ? container : 0, id);
    } else {
        /* Preserve g_rf_claim so ld_rf_started_cb promotes this SF pre-flight hide. */
        ld_rf_begin_preflight_sf_locked(start_px, end_px, screen, t,
                                        is_lf_exposed ? container : 0, id);
    }
    int accepted = ld_rf_tracking();
    pthread_mutex_unlock(&g_ld_rf_lock);
    if (!accepted) {
#ifndef LD_RF_SOURCE_TEST
        if (g_home_options.debug_logging) {
            ld_blog("icon SF return start rejected: cid=0x%x dpr=%.4f screen=0x%llx folder=%lld item=%lld start=(%.1f,%.1f %.1fx%.1f) end=(%.1f,%.1f %.1fx%.1f)",
                    (unsigned)cid, dpr, (unsigned long long)screen,
                    (long long)(is_lf_exposed ? container : 0), (long long)id,
                    start_px.cx, start_px.cy, start_px.w, start_px.h,
                    end_px.cx, end_px.cy, end_px.w, end_px.h);
        }
#endif
    }
    if (is_local) {
        if (accepted)
            ld_rf_note(LD_RF_LOCAL_START_OK, is_lf_exposed ?
                       "local start accepted: large-folder dynamic icon" :
                       "local start accepted: ordinary dynamic icon");
        else
            ld_rf_note(LD_RF_LOCAL_START_REJECT, "local start rejected: geometry or rotation");
    }
}
static void ld_rf_local_frame_cb(const struct ld_dart_context *c) {
    if (!ld_rf_tracking()) return;
    if (c->x[30] != g_rf_dart_base + 0x1b92f74) return;
    uintptr_t driver = c->x[1];
    if (!ld_rf_obj(c, driver)) return;
    if (!ld_rf_pp_equal(c, ld_heap_u32(driver, 0x97), 0x2b608)) {
        ld_rf_end_local();
        return;
    }
    uintptr_t strat = ld_heap_pointer(c, driver, 0xab);
    uint64_t hdr = 0;
    if (!ld_rf_obj(c, strat) || !ld_read_heap(strat - 1, &hdr, sizeof hdr)) return;
    if (((hdr >> 12) & 0xfffffu) != 0xd2fu) return;
    uintptr_t rect_obj = 0;
    if (!ld_rf_slot(c->x[29], 0x78, &rect_obj)) return;
    struct ld_rf_rect pose_px;
    if (!ld_rf_read_dp_rect(c, rect_obj, (double)ld_rf_get_dpr(), &pose_px)) return;
    int event = ld_rf_update_local(pose_px, ld_rf_clock());
    if (event == 1) ld_rf_note(LD_RF_LOCAL_RECT_FIRST, "local rect accepted: first dynamic sample");
    else if (event == -1) ld_rf_note(LD_RF_RECT_INVALID, "end: invalid or expired sample");
}
static void ld_rf_local_complete_cb(const struct ld_dart_context *c) {
    if (!ld_rf_tracking()) return;
    if (c->x[30] != g_rf_dart_base + 0x1bbaf58) return;
    uintptr_t driver = c->x[1];
    if (!ld_rf_obj(c, driver)) return;
    uint64_t fly_epoch = ld_rf_flying_epoch();
    int armed = ld_rf_land_local(ld_rf_clock());
    if (fly_epoch && !ld_rf_is_flying()) ld_rf_notify_rf_ramp(fly_epoch);
    if (armed) {
        ld_rf_note(LD_RF_LOCAL_COMPLETE, "local complete: armed handoff/landing");
#ifdef LD_ICON_SF_RENDERER_H
        if (ld_rf_landing_needs_frame(ld_rf_clock(), atomic_load(&g_ld_screen_state))) {
            void (*kick)(void) = __atomic_load_n(&g_rf_ui_kick_fn, __ATOMIC_ACQUIRE);
            if (kick) kick();
        }
#endif
    }
}
#ifndef LD_RF_SOURCE_TEST
/* The generic observer preserves integer NZCV and SIMD registers. Preserve
 * FP status/control around scalar validation as well; no arithmetic afterward. */
#define LD_RF_OBS(name, callback) \
static void *g_rf_orig_##name __attribute__((used)); \
__attribute__((used,noinline)) static void ld_rf_bridge_##name(struct ld_dart_context*c) { \
    if(!ld_rf_source_ready()) return; \
    uint64_t stat,ctrl; \
    __asm__ volatile("mrs %0, fpsr\n\tmrs %1, fpcr":"=r"(stat),"=r"(ctrl)::"memory"); \
    callback(c); \
    __asm__ volatile("msr fpsr, %0\n\tmsr fpcr, %1"::"r"(stat),"r"(ctrl):"memory"); \
} \
LD_DART_OBSERVER(ld_rf_observer_##name,ld_rf_bridge_##name,g_rf_orig_##name) \
__attribute__((used,naked)) static void ld_rf_repl_##name(void) { \
    __asm__ volatile("adrp x16, g_ld_rf_live\n\tldr w16, [x16, :lo12:g_ld_rf_live]\n\t" \
                     "cbnz w16, ld_rf_observer_" #name "\n\t" \
                     "adrp x16, g_rf_orig_" #name "\n\t" \
                     "ldr x16, [x16, :lo12:g_rf_orig_" #name "]\n\tbr x16"); \
}
LD_RF_OBS(claim,ld_rf_claim_cb)
LD_RF_OBS(success,ld_rf_started_cb)
LD_RF_OBS(rect,ld_rf_sample_cb)
LD_RF_OBS(status,ld_rf_status_cb)
LD_RF_OBS(reset,ld_rf_clear_cb)
LD_RF_OBS(cancel,ld_rf_cancel_cb)
LD_RF_OBS(offset,ld_rf_offset_cb)
LD_RF_OBS(local_start,ld_rf_local_start_cb)
LD_RF_OBS(local_frame,ld_rf_local_frame_cb)
LD_RF_OBS(local_complete,ld_rf_local_complete_cb)
#undef LD_RF_OBS

static int ld_rf_digest_equal(const unsigned char d[32],const char *hex) {
    static const char digit[]="0123456789abcdef";
    for(size_t i=0;i<32;i++) if(digit[d[i]>>4]!=hex[2*i]||digit[d[i]&15]!=hex[2*i+1]) return 0;
    return hex[64]==0;
}
static void ld_rf_install_source(const struct native_api *api,const ld_lib_info*lib) {
    static int attempted;
    if(attempted || !g_home_options.glass_enabled ||
       !g_home_options.glass_icons) return;
    attempted=1;
    unsigned char d[32];
    if(!ld_sha256_region(lib->apk_path,lib->entry_off,34073936,d) ||
       !ld_rf_digest_equal(d,"ed093eae5f3469ea2ee090afa3db7f29015b2fe9ad2b8b0e8b7825ad6212ddb0")) return;
    struct site {uintptr_t off;size_t size;const char*hash;void*repl;void**orig;};
#define RF_SITE(n,o,s,h) {o,s,h,(void*)ld_rf_repl_##n,&g_rf_orig_##n}
    static const struct site sites[]={
        RF_SITE(claim,0x1962524,0xb0,"0c80485ac46ad18926cb25e4da404f3fe5271c02d9f0fb05618b5d246aa2ceec"),
        RF_SITE(success,0x19669c4,0x94,"13b4fabb09745f5d35c5444300facf69b6d966af235cd182361c3c9699471a65"),
        RF_SITE(rect,0x196b604,0x154,"ff4b1fc964257c572218dc2d4a7489490a309979496312da0a7800c4a922e9f4"),
        RF_SITE(status,0x196b8d8,0x750,"89dbbf4fba9c13af457abbc01f5c1945dee0aef3354fe5102718b39894501186"),
        RF_SITE(reset,0x196733c,0x18,"a44a1f5ddabcaac9d2cd5dc771ea841355ec32b0323e472d0ab45a4cdeda4629"),
        RF_SITE(cancel,0xa5b748,0x8c,"f040e8614c8b0b5a41f36dde7e83fa5ae805d135c4bb919f4ab47d0a39964291"),
        RF_SITE(offset,0xa5aca8,0x8c,"c8938541ff52534a11c8e2174a5224422cc8b8467a894910fb3983b3e3ba1379"),
        {0x1f87bb4,0x2148,"c1e8313e0f1ee1e8d010f8f0dd84359fb8979086f45366e2ff3d015623a1c2a8",NULL,NULL},
        {0x1b9e560,0x61c,"f0caad7355b2d642e1ab77c56e1e3f6c927c255ee1e65b04ea8031a71ff14738",NULL,NULL},
        {0xa6d340,0x220,"34b4c53e923c6b18cf944c21f996fa5e55400a69828222a29b74b4268f81c49c",NULL,NULL},
        {0x1962028,0x2ac,"1ecf65450af002a26384edef90bda4d2df45b87afb64a145df71a0285fd495b4",NULL,NULL},
        {0x1f28048,0x208,"2a5660a62d1eb514236c553626b7403b03471ae82e21eb115c2af0fe31a406ce",NULL,NULL},
        {0x196b514,0xf0,"5c728c8600a876804accbf19bc11f817542aa89ce19d78abe042a779366ed5ee",NULL,NULL},
        {0x1965900,0x1060,"fc8f3732ef5e1b684ab52f4eb3b8b40e4c9802f879e72f5869923e5948779504",NULL,NULL},
        {0x19627d4,0x187c,"8b8de9c46ed79edf57a371b45ce70ee693f546640693324c5bed51bcb6f80927",NULL,NULL},
        {0x1f24da8,0x9e4,"aee1152ca9931e9d020b992a92ef9c67acbb1f806a7a5010608d5b63da468b84",NULL,NULL},
        {0x10ce184,0x1a8,"62b670f6b4a2348479070a77939dfb12b91bfd01e1b54855adbd5e6037981427",NULL,NULL},
        {0xa5af68,0x18c,"87663c6338a7e9165e278e18f72247ffb0e1c6fad7e7bfa7d0270a30cb0a6cbb",NULL,NULL},
        {0x19679a8,0x19e0,"7246a0c536d7323e858b1bba1e88cd883b843f5a4357dd5310f24918304281c1",NULL,NULL},
        {0x1969650,0x1f0,"d6000686edc33312cc2762b3a04de0ca45f6feb06f6f133a02a48fb8a2e51659",NULL,NULL},
        {0x1b935bc,0x168,"557d01b69fdf9efec742446467aff48cc217a2f2d77ac9fa7aeb5f7f5e115cb7",NULL,NULL},
        RF_SITE(local_complete,0x1ba5608,0x120,"3f5f13b098680f4384f76203749204cd45d530c7245dde0ba85a2988844d0014"),
        RF_SITE(local_start,0x1ba58cc,0x33c,"e3ebe6b084bba00d2b10673e7ade85beaa955dd9e49ffa7f85ca97237fdff921"),
        RF_SITE(local_frame,0x1b955ac,0x2c4,"5059557bab857e87697907ff875b466c5220f453fa50dfb08581bdee1bb5bad3"),
        {0x1b922b0,0x1040,"fd452dddb123df85883340e21cd8ee795c8c0b79f4a4921b7c0f88dfc49d48c9",NULL,NULL},
        {0x1bbab24,0x1020,"c62e45679fa59a23037f46ae4152fbf1059e97e1232188d67a5110f30dffb9ad",NULL,NULL},
        {0x1cc10e8,0xbc,"13298bdab9625642ff5d33fe758d35f0492e3dd6e4bcc774b67b61a053f2a202",NULL,NULL},
    };
#undef RF_SITE
    uintptr_t addr[sizeof sites/sizeof sites[0]];
    for(size_t i=0;i<sizeof addr/sizeof addr[0];i++) {
        uintptr_t end;
        if(!ld_vaddr_to_runtime(lib,sites[i].off,&addr[i]) ||
           !ld_vaddr_to_runtime(lib,sites[i].off+sites[i].size-1,&end) || end-addr[i]!=sites[i].size-1 ||
           !executable_range(addr[i],sites[i].size)) return;
        if(i && addr[i]-sites[i].off!=addr[0]-sites[0].off) return;
        struct ld_sha256 h; ld_sha256_init(&h); ld_sha256_update(&h,(const void*)addr[i],sites[i].size);
        ld_sha256_final(&h,d); if(!ld_rf_digest_equal(d,sites[i].hash)) return;
    }
    g_rf_dart_base=addr[0]-sites[0].off;
    for(size_t i=0;i<sizeof addr/sizeof addr[0];i++) {
        if(!sites[i].orig) continue; /* a proof-body/call-site, not a hook */
        if(api->hook((void*)addr[i],sites[i].repl,sites[i].orig)!=0 || !*sites[i].orig) {
            ld_blog("icon return 1383: incomplete source installation at %zu; inactive",i);
            return;
        }
    }
    atomic_store_explicit(&g_ld_rf_ready,1,memory_order_release);
    ld_blog("icon return 1383: verified SF progress source installed");
}
#endif /* !LD_RF_SOURCE_TEST */
#endif
