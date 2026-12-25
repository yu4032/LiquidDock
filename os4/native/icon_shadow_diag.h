#ifndef LD_ICON_SHADOW_DIAG_H
#define LD_ICON_SHADOW_DIAG_H
/* Debug-only counters, indexed by delivered raw rotation, not inferred
 * portrait/landscape (framework dimensions may be absent). A worker writes
 * an aggregate snapshot off the raster thread; no pointers or icon names. */
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <stddef.h>
#define LD_ICON_SHADOW_ROTATIONS 5u
#define LD_ICON_SHADOW_REASONS 64u
#define LD_ICON_SHADOW_DIAG_TEXT_MAX 16384u
#define LD_SHADOW_COMPONENT_SCOPES 7u
enum ld_component_scissor_outcome {LD_COMPONENT_BALANCED=0,LD_COMPONENT_NO_TRACKER=1,LD_COMPONENT_BAD_TARGET=2,LD_COMPONENT_CMD_CHANGED=3};
enum ld_icon_owner_reason_bits {
    LD_ICON_OWNER_MISSING=1u, LD_ICON_OWNER_CONFLICT=2u, LD_ICON_OWNER_SCOPE=4u
};
/* Negative identity is sticky for the complete native draw; preserve that
 * decision while reporting why one or more filter observations invalidated it. */
static inline unsigned ld_icon_shadow_owner_reason(int identity, unsigned reasons) {
    if(identity==0)return 50u;
    if(identity==1)return 52u;
    if(reasons==LD_ICON_OWNER_MISSING)return 53u;
    if(reasons==LD_ICON_OWNER_CONFLICT)return 51u;
    if(reasons==LD_ICON_OWNER_SCOPE)return 54u;
    return 55u; /* mixed or unspecified negative observations */
}
enum ld_icon_shadow_outcome {LD_ICON_SHADOW_DENIED=0,LD_ICON_SHADOW_FITS=1,LD_ICON_SHADOW_EXPANDED=2};
struct ld_icon_shadow_diag_row {
    uint64_t counts[3], rejected[LD_ICON_SHADOW_REASONS];
    uint64_t accepted_identity[2][3]; /* exact/unknown/conflicting */
};
struct ld_icon_shadow_diag {
    struct ld_icon_shadow_diag_row row[LD_ICON_SHADOW_ROTATIONS];
    uint64_t component[LD_ICON_SHADOW_ROTATIONS][LD_SHADOW_COMPONENT_SCOPES][4];
    uint64_t generation;
};
static inline void ld_icon_shadow_record(struct ld_icon_shadow_diag *d,int rotation,
        enum ld_icon_shadow_outcome outcome,unsigned reason,int identity,int enabled){
    if(!enabled||!d||outcome<LD_ICON_SHADOW_DENIED||outcome>LD_ICON_SHADOW_EXPANDED)return;
    unsigned i=rotation>=0&&rotation<=3?(unsigned)rotation+1u:0u;
    struct ld_icon_shadow_diag_row *r=&d->row[i];
    __atomic_fetch_add(&r->counts[outcome],1u,__ATOMIC_RELAXED);
    if(outcome==LD_ICON_SHADOW_DENIED){
        if(reason>=LD_ICON_SHADOW_REASONS)reason=LD_ICON_SHADOW_REASONS-1u;
        __atomic_fetch_add(&r->rejected[reason],1u,__ATOMIC_RELAXED);
    }else{
        unsigned owner=identity==1?0u:(identity==0?1u:2u);
        __atomic_fetch_add(&r->accepted_identity[outcome-1][owner],1u,__ATOMIC_RELAXED);
    }
    __atomic_fetch_add(&d->generation,1u,__ATOMIC_RELEASE);
}
static inline void ld_component_scissor_record(struct ld_icon_shadow_diag *d,int rotation,unsigned scope,enum ld_component_scissor_outcome outcome){
    if(!d||scope>=LD_SHADOW_COMPONENT_SCOPES||(unsigned)outcome>LD_COMPONENT_CMD_CHANGED)return;
    unsigned i=rotation>=0&&rotation<=3?(unsigned)rotation+1u:0u;
    __atomic_fetch_add(&d->component[i][scope][outcome],1u,__ATOMIC_RELAXED);
    __atomic_fetch_add(&d->generation,1u,__ATOMIC_RELEASE);
}
static inline int ld_icon_shadow_append(char *buf,size_t cap,size_t *used,const char *fmt,...){
    if(!buf||!used||*used>=cap)return 0;
    va_list ap;va_start(ap,fmt);int n=vsnprintf(buf+*used,cap-*used,fmt,ap);va_end(ap);
    if(n<0||(size_t)n>=cap-*used)return 0;
    *used+=(size_t)n;return 1;
}
static inline size_t ld_icon_shadow_format(const struct ld_icon_shadow_diag *d,char *buf,size_t cap,int pid,uint64_t captured_ms,uint64_t *generation){
    if(!d||!buf||!cap||!generation)return 0;
    uint64_t gen=__atomic_load_n(&d->generation,__ATOMIC_ACQUIRE);size_t n=0;
#define LD_SD_APPEND(...) do{if(!ld_icon_shadow_append(buf,cap,&n,__VA_ARGS__))return 0;}while(0)
#define LD_SD_COUNT(x) ((unsigned long long)__atomic_load_n(&(x),__ATOMIC_RELAXED))
    LD_SD_APPEND("icon_exterior_v2 pid=%d events=%llu monotonic_ms=%llu (raw rotation; identity=exact/unknown/conflicting)\n",pid,(unsigned long long)gen,(unsigned long long)captured_ms);
    for(unsigned i=0;i<LD_ICON_SHADOW_ROTATIONS;i++){
        const struct ld_icon_shadow_diag_row *r=&d->row[i];
        LD_SD_APPEND("rotation=%d fits=%llu expanded=%llu rejected=%llu reasons=",(int)i-1,
            LD_SD_COUNT(r->counts[LD_ICON_SHADOW_FITS]),LD_SD_COUNT(r->counts[LD_ICON_SHADOW_EXPANDED]),
            LD_SD_COUNT(r->counts[LD_ICON_SHADOW_DENIED]));
        int seen=0;
        for(unsigned j=0;j<LD_ICON_SHADOW_REASONS;j++){
            unsigned long long count=LD_SD_COUNT(r->rejected[j]);
            if(count){LD_SD_APPEND("%s%u:%llu",seen?",":"",j,count);seen=1;}
        }
        if(!seen)LD_SD_APPEND("-");
        LD_SD_APPEND(" fits_identity=%llu/%llu/%llu expanded_identity=%llu/%llu/%llu\n",
            LD_SD_COUNT(r->accepted_identity[0][0]),LD_SD_COUNT(r->accepted_identity[0][1]),LD_SD_COUNT(r->accepted_identity[0][2]),
            LD_SD_COUNT(r->accepted_identity[1][0]),LD_SD_COUNT(r->accepted_identity[1][1]),LD_SD_COUNT(r->accepted_identity[1][2]));
    }
    for(unsigned i=0;i<LD_ICON_SHADOW_ROTATIONS;i++)for(unsigned j=0;j<LD_SHADOW_COMPONENT_SCOPES;j++){
        const uint64_t *c=d->component[i][j];
        unsigned long long a=LD_SD_COUNT(c[0]),b=LD_SD_COUNT(c[1]),k=LD_SD_COUNT(c[2]),e=LD_SD_COUNT(c[3]);
        if(a||b||k||e)LD_SD_APPEND("component rotation=%d scope=%u balanced=%llu no_tracker=%llu bad_target=%llu cmd_changed=%llu\n",(int)i-1,j,a,b,k,e);
    }
#undef LD_SD_APPEND
#undef LD_SD_COUNT
    *generation=gen;return n;
}
/* Bound expensive folder-detail logging by BOTH elapsed time and a finite
 * process total, separately for linked/unlinked observations. */
struct ld_icon_diag_burst {uint64_t last[2];unsigned count[2];};
static inline int ld_icon_diag_burst_claim(struct ld_icon_diag_burst *s,int linked,uint64_t now_ms,uint64_t interval,unsigned limit){
    if(!s||!now_ms||!limit)return 0;
    unsigned i=!!linked;unsigned count=__atomic_load_n(&s->count[i],__ATOMIC_RELAXED);
    if(count>=limit)return 0;
    uint64_t old=__atomic_load_n(&s->last[i],__ATOMIC_RELAXED);
    for(;;){
        if(old&&(now_ms<old||now_ms-old<interval))return 0;
        if(__atomic_compare_exchange_n(&s->last[i],&old,now_ms,1,__ATOMIC_RELAXED,__ATOMIC_RELAXED))break;
    }
    while(count<limit){if(__atomic_compare_exchange_n(&s->count[i],&count,count+1u,1,__ATOMIC_RELAXED,__ATOMIC_RELAXED))return 1;}
    return 0;
}
#endif
