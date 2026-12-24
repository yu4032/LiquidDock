#ifndef LD_LAYOUT_MEMBERSHIP_H
#define LD_LAYOUT_MEMBERSHIP_H
#include "layout_state.h"

/* Scope is one verified normal-HOME load. A partial Dart callback is not
 * deletion evidence; the independently queried vendor root set must match it
 * exactly. This is membership repair only, not a coordinate or vendor DB edit. */
struct ld_layout_membership_job {
    unsigned long long epoch, mutation;
    int columns, rows;
    size_t count;
    int64_t ids[LD_LAYOUT_MAX_ITEMS];
};
static unsigned long long g_layout_membership_epoch,g_layout_membership_mutation;
static int g_layout_membership_normal,g_layout_membership_ready;
static inline void ld_layout_membership_begin(int normal) {
    pthread_mutex_lock(&g_layout_io_lock);
    ++g_layout_membership_epoch;
    g_layout_membership_mutation=0;
    g_layout_membership_normal=normal;
    g_layout_membership_ready=0;
    pthread_mutex_unlock(&g_layout_io_lock);
}
static inline int ld_layout_membership_ready_locked(int slot) {
    return slot==LD_SLOT_NORMAL_HOME && g_layout_membership_normal && g_layout_membership_ready;
}
static inline void ld_layout_membership_note_mutation_locked(int slot) {
    if(slot==LD_SLOT_NORMAL_HOME) ++g_layout_membership_mutation;
}
static inline int ld_layout_membership_has(const int64_t *ids,size_t n,int64_t id) {
    for(size_t i=0;i<n;i++) if(ids[i]==id)return 1;
    return 0;
}
static inline int ld_layout_membership_unique(const int64_t *ids,size_t n) {
    if(!ids||!n||n>LD_LAYOUT_MAX_ITEMS)return 0;
    for(size_t i=0;i<n;i++) if(ids[i]<0||ld_layout_membership_has(ids,i,ids[i]))return 0;
    return 1;
}
static inline int ld_layout_membership_job_locked(struct ld_layout_membership_job *job,
        int cols,int rows,const int64_t *ids,size_t n) {
    if(!job||!g_layout_membership_normal||g_layout_membership_ready||
       !ld_layout_startup_rejected_locked(LD_SLOT_NORMAL_HOME)||
       !ld_layout_membership_unique(ids,n))return 0;
    job->epoch=g_layout_membership_epoch;job->mutation=g_layout_membership_mutation;
    job->columns=cols;job->rows=rows;job->count=n;
    memcpy(job->ids,ids,n*sizeof *ids);
    return 1;
}
static inline int ld_layout_membership_apply_locked(const struct ld_layout_membership_job *job,
        const int64_t *database_ids,size_t n) {
    if(!job||!g_layout_membership_normal||g_layout_membership_ready||
       job->epoch!=g_layout_membership_epoch||job->mutation!=g_layout_membership_mutation||
       !ld_layout_startup_rejected_locked(LD_SLOT_NORMAL_HOME)||
       n!=job->count||!ld_layout_membership_unique(database_ids,n))return 0;
    for(size_t i=0;i<n;i++)if(!ld_layout_membership_has(job->ids,n,database_ids[i]))return 0;
    struct ld_layout_memory *m=malloc(sizeof *m);
    if(!m)return 0;
    int ok=0;size_t removed=0;
    if(!ld_layout_load(LD_LAYOUT_FILE,m)||m->columns!=job->columns||m->rows!=job->rows||m->active_direction<0)goto done;
    for(int d=0;d<2;d++) {
        size_t keep=0;
        for(size_t i=0;i<m->count[d];i++)if(ld_layout_membership_has(database_ids,n,m->items[d][i].id))
            m->items[d][keep++]=m->items[d][i];
        removed+=m->count[d]-keep;
        memset(m->items[d]+keep,0,(m->count[d]-keep)*sizeof m->items[d][0]);
        m->count[d]=(uint32_t)keep;
    }
    /* Only repair a profile which already accounts for every active root
     * once the confirmed stale reservations are removed. New roots belong
     * to the complete ordinary startup/runtime planner, not this repair. */
    if(!removed||m->count[m->active_direction]!=n||!ld_layout_memory_valid(m))goto done;
    if(!ld_layout_save(LD_LAYOUT_FILE,m))goto done;
    ld_layout_invalidate_pending_locked(LD_SLOT_NORMAL_HOME);
    ld_layout_clear_quarantine_locked(LD_SLOT_NORMAL_HOME);
    g_layout_membership_ready=1;
    ld_blog("layout membership reconciled: provider and DTO agree roots=%zu retired_records=%zu",n,removed);
    ok=1;
done:
    free(m);
    return ok;
}
#endif
