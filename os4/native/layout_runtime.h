#ifndef LD_LAYOUT_RUNTIME_H
#define LD_LAYOUT_RUNTIME_H
#include <sys/uio.h>
#include <sys/syscall.h>
#include "dart_observer.h"
#include "layout_state.h"
#include "dart_heap.h"
#include "grid_orientation.h"
#include "page_fields.h"
static int g_restore_ready;
static int g_initial_restore,g_initial_columns,g_initial_rows,g_initial_direction;
static int g_rotation_direction=-1;
static int g_runtime_columns,g_runtime_rows,g_runtime_direction;
static int g_layout_mid_ready;
static int g_layout_hooks_ready;
static uintptr_t g_process_resume;
static void *g_orig_process_mid __attribute__((used));
static void *g_process_mid_next __attribute__((used));

static void *g_orig_process_screen __attribute__((used));

/* Only rewrite item coordinates after proving every target object is a cell of
 * the same class: a page can briefly expose a non-cell object (matrix/list)
 * while it is rebuilt, and an 8-byte x/y store would clobber its header. */
static unsigned ld_layout_object_cid(uintptr_t object)
{
    uint64_t header = 0;
    if (!object || !ld_read_heap(object - 1, &header, sizeof header)) return 0;
    return (unsigned)((header >> 12) & 0xfffffu);
}

static void ld_layout_write_items(const uintptr_t *cells, const uintptr_t *models,
                                  const struct ld_layout_item *items, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        int64_t x = items[i].x, y = items[i].y;
        if (!ld_dart_is_ro_addr(cells[i])) {
            memcpy((void *)(cells[i] + 0xb), &x, 8);
            memcpy((void *)(cells[i] + 0x13), &y, 8);
        }
        if (!ld_dart_is_ro_addr(models[i])) {
            memcpy((void *)(models[i] + g_ld_off.item_cell_x), &x, 8);
            memcpy((void *)(models[i] + g_ld_off.item_cell_y), &y, 8);
        }
    }
}

/* Read the fields back so the vendor continuation only ever sees coordinates
 * that are proven to be the ones we computed. */
static int ld_layout_write_verified(const uintptr_t *cells, const uintptr_t *models,
                                    const struct ld_layout_item *want, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (ld_heap_i64(cells[i], 0xb) != want[i].x ||
            ld_heap_i64(cells[i], 0x13) != want[i].y ||
            ld_heap_i64(models[i], g_ld_off.item_cell_x) != want[i].x ||
            ld_heap_i64(models[i], g_ld_off.item_cell_y) != want[i].y) return 0;
    }
    return 1;
}

/* Publish a HOME placement only after both actual coordinate owners agree
 * with the source and every target write is witnessed. This is shared by
 * complete and transient-subset restores; a failed durable save rolls back
 * the actual cells/models and never authorizes the vendor continuation. */
static int ld_layout_publish_verified_locked(int slot,const char *path,
        const struct ld_layout_memory *memory,const uintptr_t *cells,const uintptr_t *models,
        const struct ld_layout_item *source,const struct ld_layout_item *target,size_t n)
{
    if(!n)return 0;
    unsigned cell_cid=ld_layout_object_cid(cells[0]);
    if(!cell_cid)return 0;
    for(size_t i=0;i<n;i++) {
        if(ld_layout_object_cid(cells[i])!=cell_cid||!ld_layout_object_cid(models[i]))return 0;
        if((source[i].x!=target[i].x||source[i].y!=target[i].y)&&
           (ld_dart_is_ro_addr(cells[i])||ld_dart_is_ro_addr(models[i])))return 0;
    }
    if(!ld_layout_write_verified(cells,models,source,n))return 0;
    ld_layout_write_items(cells,models,target,n);
    if(!ld_layout_write_verified(cells,models,target,n)||!ld_layout_save(path,memory)) {
        ld_layout_write_items(cells,models,source,n);
        ld_blog("layout transaction rolled back: readback or save failed (source=%d)",
                ld_layout_write_verified(cells,models,source,n));
        return 0;
    }
    ld_layout_invalidate_pending_locked(slot);
    return 1;
}

/* A rotating HOME can temporarily omit a wide widget from the occupied-cell
 * list. Do not re-plan the survivors (which would consume the widget's slot),
 * nor synthesize a cell for the detached widget. A complete, identical-ID,
 * same-page, two-direction profile is required to reserve the missing root.
 * Live old-grid coordinates can be newer than that profile after a user edit;
 * only a valid full old-grid union is evidence sufficient to reconcile it. */
static int ld_layout_rotation_subset(struct ld_layout_memory *memory,
        const struct ld_layout_item *source, size_t count, int direction,
        int oldcols, int oldrows, int cols, int rows, struct ld_layout_item *target)
{
    if (direction < 0 || direction > 1 || !count ||
        memory->columns == memory->rows || memory->active_direction != 1-direction ||
        cols != (direction ? memory->rows : memory->columns) ||
        rows != (direction ? memory->columns : memory->rows) ||
        oldcols != rows || oldrows != cols ||
        !ld_layout_memory_valid(memory)) return 0;
    size_t full_count = memory->count[direction];
    if (count >= full_count || full_count != memory->count[1-direction]) return 0;
    struct ld_layout_item *old = memory->items[1-direction];
    const struct ld_layout_item *want = memory->items[direction];
    int drift=0;
    for (size_t k=0;k<count;k++) target[k].id=-1;
    for (size_t i=0; i<full_count; i++) {
        size_t j=0; while(j<full_count && want[j].id!=old[i].id) j++;
        if(j==full_count || old[i].screen!=want[j].screen ||
           old[i].sx!=want[j].sx || old[i].sy!=want[j].sy) return 0;
        size_t k=0; while(k<count && source[k].id!=old[i].id) k++;
        if(k == count) {
            /* Reserve any missing root (1x1 or multi-cell) during a verified
             * rotation so vendor _processScreenList never evicts surviving
             * icons, while still refusing to treat an entire missing page as
             * valid evidence. */
            size_t p=0; while(p<count && source[p].screen!=old[i].screen) p++;
            if(p==count) return 0; /* An entire missing page is not evidence. */
            continue;
        }
        const struct ld_layout_item *live=&source[k];
        if(live->screen!=old[i].screen || live->sx!=old[i].sx || live->sy!=old[i].sy) return 0;
        int matches_old=live->x==old[i].x && live->y==old[i].y;
        int matches_target=live->x==want[j].x && live->y==want[j].y;
        if(!matches_old && !matches_target) drift=1;
        target[k]=want[j];
    }
    /* Each actual live ID must be present exactly once in the full profile.
     * Target validity for the full profile above reserves missing rectangles. */
    for(size_t k=0;k<count;k++) if(target[k].id!=source[k].id) return 0;
    if(!ld_layout_valid(target,count,cols,rows)) return 0;
    if(drift) {
        /* The actual old-grid cell list plus remembered detached rectangles
         * must account for every root, without overlap or an out-of-bounds
         * rectangle. Do not guess missing coordinates, create a cell, or
         * discard an ID. The prior opposite profile still reserves its slot. */
        struct ld_layout_item *complete=malloc(full_count*sizeof *complete);
        if(!complete) return 0;
        memcpy(complete,old,full_count*sizeof *complete);
        for(size_t i=0;i<full_count;i++) {
            size_t k=0;while(k<count && source[k].id!=old[i].id) k++;
            if(k<count) {
                /* A coordinate matching the opposite profile is ambiguous:
                 * retain the last witnessed old placement rather than infer
                 * an edit from a partly applied vendor rotation. */
                if(source[k].x!=target[k].x || source[k].y!=target[k].y) complete[i]=source[k];
            }
        }
        int valid=ld_layout_valid(complete,full_count,oldcols,oldrows);
        /* A profile newly collapsed into the vendor stock grid is not proof
         * of a user edit. Do not persist a potentially already clipped image. */
        int sc=direction?6:4,sr=direction?4:6;
        if(valid && !ld_layout_valid(old,full_count,sc,sr) &&
                     ld_layout_valid(complete,full_count,sc,sr)) valid=0;
        if(valid) memcpy(old,complete,full_count*sizeof *complete);
        free(complete);
        if(!valid) return 0;
    }
    return 1;
}

__attribute__((used)) static void ld_observe_orientation(struct ld_dart_context *c)
{
    uintptr_t receiver = c->x[1];
    int raw_dir=ld_grid_direction(c,c->x[2]);
    /* layout_memory slots: 0=landscape(g_grid_cols x g_grid_rows), 1=portrait; ld_grid_direction is 1=landscape, 0=portrait. */
    int direction=(raw_dir==0 || raw_dir==1)?(1-raw_dir):-1;
    int livecols=(int)ld_heap_i64(c->x[2],g_ld_off.gc_cols),liverows=(int)ld_heap_i64(c->x[2],g_ld_off.gc_rows);
    if(g_grid_cols>0 && g_grid_rows>0 && g_grid_cols!=g_grid_rows) {
        if(livecols==g_grid_cols && liverows==g_grid_rows) direction=0;
        else if(livecols==g_grid_rows && liverows==g_grid_cols) direction=1;
    }
    int prev_cols = g_runtime_columns;
    int prev_rows = g_runtime_rows;
#ifdef LD_ICON_GLASS_H
    int prev_dir = g_runtime_direction;
#endif
    g_rotation_direction=direction;
    if(direction>=0 && direction<=1 && livecols==(direction?g_grid_rows:g_grid_cols)
            && liverows==(direction?g_grid_cols:g_grid_rows)) {
        g_runtime_columns=livecols; g_runtime_rows=liverows; g_runtime_direction=direction;
    }
#ifdef LD_ICON_GLASS_H
    if (direction >= 0 && direction <= 1 && prev_dir >= 0 && prev_dir != direction &&
        g_icon_glass_radius_installed) {
        ld_icon_mark_refresh_needed(2u);
    }
#endif
    int square=g_grid_cols>0 && g_grid_cols==g_grid_rows,changed_square=0;
    if(square && direction>=0 && g_layout_hooks_ready) {
        const char *sq_path = ld_is_workstation_layout_active() ? LD_WS_DESK_LAYOUT_FILE : LD_LAYOUT_FILE;
        struct ld_layout_memory *m=calloc(1,sizeof *m);
        if(m) {
            pthread_mutex_lock(&g_layout_io_lock);
            int sq_ok = ld_layout_load(sq_path,m) && m->columns==g_grid_cols && m->rows==g_grid_rows;
            pthread_mutex_unlock(&g_layout_io_lock);
            if(sq_ok) changed_square=m->active_direction>=0 && m->active_direction!=direction;
            free(m);
        }
    }
    int init_state = __atomic_load_n(&g_initial_restore, __ATOMIC_ACQUIRE);
    int initial = init_state==1 && direction==g_initial_direction
            && ld_heap_i64(c->x[2],g_ld_off.gc_cols)==g_initial_columns
            && ld_heap_i64(c->x[2],g_ld_off.gc_rows)==g_initial_rows;
    if (g_layout_hooks_ready && init_state == 1 && !initial && livecols > 0 && liverows > 0 &&
        (livecols != g_initial_columns || liverows != g_initial_rows || direction != g_initial_direction)) {
        __atomic_store_n(&g_initial_restore, 0, __ATOMIC_RELEASE);
        __atomic_store_n(&g_initial_restore_mask, 0, __ATOMIC_RELEASE);
    }
    int stale_old = (prev_cols > 0 && prev_rows > 0 &&
                     (prev_cols != livecols || prev_rows != liverows) &&
                     ld_heap_i64(receiver, 7) == livecols &&
                     ld_heap_i64(receiver, 15) == liverows);
    if(g_layout_hooks_ready && (initial || changed_square || stale_old)) {
        /* Reuse the existing orientation transaction and its Dart frames to
         * publish the fully loaded layout through the vendor's save callbacks. */
        int64_t oldcols=stale_old ? prev_cols
            : (square ? (g_grid_cols<LD_LAYOUT_MAX_DIM ? g_grid_cols+1 : g_grid_cols-1)
                      : ld_heap_i64(c->x[2],g_ld_off.gc_rows));
        int64_t oldrows=stale_old ? prev_rows : (square?g_grid_rows:ld_heap_i64(c->x[2],g_ld_off.gc_cols));
        if (!ld_dart_is_ro_addr(receiver)) {
            memcpy((void *)(receiver+7),&oldcols,8); memcpy((void *)(receiver+15),&oldrows,8);
        }
        if(initial) __atomic_store_n(&g_initial_restore, 2, __ATOMIC_RELEASE);
        ld_blog("vendor layout transaction requested direction=%d initial=%d stale_old=%d",direction,initial,stale_old);
    }
}
__attribute__((used)) static void ld_observe_process(struct ld_dart_context *c)
{
    g_restore_ready=0;
    if(!g_layout_hooks_ready || !g_page_fields.layout) return;
    uintptr_t list = ld_heap_pointer(c, c->x[2], g_page_fields.rx_value);
    int n = (int32_t)ld_heap_u32(list, 0xb) >> 1;
    uintptr_t data = ld_heap_pointer(c, list, 0xf);
    struct ld_layout_item *source=calloc(LD_LAYOUT_MAX_ITEMS,sizeof *source);
    struct ld_layout_item *target=calloc(LD_LAYOUT_MAX_ITEMS,sizeof *target);
    uintptr_t *cells=calloc(LD_LAYOUT_MAX_ITEMS,sizeof *cells), *models=calloc(LD_LAYOUT_MAX_ITEMS,sizeof *models);
    int64_t list_cont=0;
    size_t count=0;
    if(!source || !target || !cells || !models || n<=0 || n>=100) goto done;
    for (int i = 0; i < n; i++) {
        uintptr_t screen = ld_heap_pointer(c, data, 0xf + i * 4);
        uintptr_t layout = ld_heap_pointer(c, screen, g_page_fields.layout);
        uintptr_t items = ld_heap_pointer(c, layout, g_page_fields.items);
        if (!items || (ld_heap_u32(items, (size_t)-1) >> 12 & 0xfffff) != LD_CID_GROWABLE_LIST) goto done;
        int size=(int32_t)ld_heap_u32(items,0xb)>>1;
        uintptr_t array=ld_heap_pointer(c,items,0xf);
        if(!layout || !array || size<0 || count+(size_t)size>LD_LAYOUT_MAX_ITEMS) goto done;
        for(int j=0;j<size;j++) {
            uintptr_t cell=ld_heap_pointer(c,array,0xf+j*4), model=ld_heap_pointer(c,cell,g_page_fields.model);
            if(!cell || !model) goto done;
            int64_t cont=ld_heap_i64(model,g_page_fields.container);
            if(cont!=-100 && cont!=-104) goto done;
            if(!list_cont) list_cont=cont;
            else if(cont!=list_cont) goto done;
            source[count]=(struct ld_layout_item){ld_heap_i64(model,g_ld_off.item_id),ld_heap_i64(model,g_ld_off.item_screen),
                (int)ld_heap_i64(cell,0xb),(int)ld_heap_i64(cell,0x13),
                (int)ld_heap_i64(model,g_ld_off.item_span_x),(int)ld_heap_i64(model,g_ld_off.item_span_y)};
            cells[count]=cell; models[count]=model; count++;
        }
    }
    int cols=(int)c->x[3], rows=(int)c->x[5];
    int oldcols=(int)ld_heap_i64(c->x[1],7), oldrows=(int)ld_heap_i64(c->x[1],15);
    int square=g_grid_cols==g_grid_rows;
    int is_ws_allapps=(list_cont==-104);
    if(!count) goto done;
    if(is_ws_allapps) {
        int source_grid_changed = cols != oldcols || rows != oldrows;
        int target_valid = ld_layout_valid(source, count, cols, rows);
        int valid_source = source_grid_changed && ld_layout_valid(source, count, oldcols, oldrows);
        /* In bounds is not packed. Only bypass the vendor's stale-grid
         * transform unchanged when each live page is already a dense prefix. */
        int dense = target_valid && ld_layout_dense_pages(source,count,cols);
        int retain_live = source_grid_changed && !valid_source && dense;
        int need_reflow = valid_source || !dense;
        if (retain_live) {
            memcpy(target, source, count * sizeof *target);
        }
        if (retain_live || (need_reflow &&
            ld_layout_reflow_allapps(source, count, cols, rows, target) &&
            ld_layout_valid(target, count, cols, rows) &&
            ld_layout_dense_pages(target, count, cols))) {
            /* Rebuilding screens can briefly expose non-cell objects. Model
             * subclasses may differ, but their position fields are shared. */
            unsigned cell_cid = ld_layout_object_cid(cells[0]);
            int targets_are_cells = cell_cid != 0;
            for (size_t i = 0; targets_are_cells && i < count; i++) {
                targets_are_cells = ld_layout_object_cid(cells[i]) == cell_cid &&
                    ld_layout_object_cid(models[i]) != 0;
            }
            int changed = 0;
            for (size_t i = 0; i < count; i++)
                changed |= target[i].x != source[i].x || target[i].y != source[i].y;
            if (targets_are_cells && (changed || retain_live) &&
                ld_layout_write_verified(cells, models, source, count)) {
                /* With already-live cells, confirm both coordinate owners
                 * agree before bypassing the stock old-grid transform. */
                if (changed) ld_layout_write_items(cells, models, target, count);
                if (ld_layout_write_verified(cells, models, target, count)) {
                    g_restore_ready = 1;
                    ld_blog("allapps %s %zu items from %dx%d to %dx%d (verified)",
                            retain_live ? "retained" : "reflowed", count, oldcols, oldrows, cols, rows);
                } else if (changed) {
                    ld_layout_write_items(cells, models, source, count);
                    ld_blog("allapps transform rolled back: readback mismatch");
                } else {
                    ld_blog("allapps live cell/model coordinates disagree at startup");
                }
            }
        }
        if (!g_restore_ready)
            ld_blog("allapps mid path kept: %zu items live %dx%d config %dx%d source_valid=%d live_positions=%d",
                    count, cols, rows, oldcols, oldrows, valid_source, retain_live);
        goto done;
    }
    int direction=square?g_rotation_direction:(cols==g_grid_cols && rows==g_grid_rows?0:1);
    if(direction<0 || direction>1) goto done;
    if((direction && (cols!=g_grid_rows || rows!=g_grid_cols)) || (oldcols==cols && oldrows==rows)) goto done;
    int bit = is_ws_allapps ? 2 : 1;
    int init_state = __atomic_load_n(&g_initial_restore, __ATOMIC_ACQUIRE);
    int init_mask = __atomic_load_n(&g_initial_restore_mask, __ATOMIC_ACQUIRE);
    int initial = (init_state == 2) && ((init_mask & bit) != 0) &&
                  cols == g_initial_columns && rows == g_initial_rows &&
                  direction == g_initial_direction;
    if (init_state == 2 && !initial &&
        (cols != g_initial_columns || rows != g_initial_rows || direction != g_initial_direction)) {
        __atomic_store_n(&g_initial_restore, 0, __ATOMIC_RELEASE);
        __atomic_store_n(&g_initial_restore_mask, 0, __ATOMIC_RELEASE);
    }
    int other=1-direction;
    int other_cols=other?g_grid_rows:g_grid_cols;
    int other_rows=other?g_grid_cols:g_grid_rows;
    int source_corrupt=0;
    if(!is_ws_allapps) {
        int check_c=(initial||square)?cols:oldcols;
        int check_r=(initial||square)?rows:oldrows;
        if(!ld_layout_valid(source,count,check_c,check_r)) {
            if(!initial && !square && (oldcols!=other_cols || oldrows!=other_rows) &&
               ld_layout_valid(source,count,other_cols,other_rows)) {
                ld_blog("layout rotation recovered stale old grid %dx%d -> %dx%d",
                        oldcols,oldrows,other_cols,other_rows);
                oldcols=other_cols; oldrows=other_rows;
            } else if(!initial && !square &&
                      g_rotation_direction==direction && g_runtime_direction==direction &&
                      g_runtime_columns==cols && g_runtime_rows==rows) {
                /* Do not surrender the whole page to vendor reflow when a single
                 * corrupt/oversized/overlapping widget invalidates source[]. */
                source_corrupt=1;
                if(oldcols!=other_cols || oldrows!=other_rows) {
                    oldcols=other_cols; oldrows=other_rows;
                }
            } else {
                goto done;
            }
        }
    }
    int is_laptop = ld_is_workstation_layout_active();
    int slot = is_ws_allapps ? LD_SLOT_WS_ALLAPPS
             : (is_laptop ? LD_SLOT_WS_DESK : LD_SLOT_NORMAL_HOME);
    const char *layout_file = ld_layout_slot_path(slot);
    struct ld_layout_memory *memory=calloc(1,sizeof *memory);
    if(!memory) goto done;
    pthread_mutex_lock(&g_layout_io_lock);
    int startup_rejected=ld_layout_startup_rejected_locked(slot);
    int known=ld_layout_load(layout_file,memory) &&
              memory->columns==g_grid_cols && memory->rows==g_grid_rows;
    if(known && !ld_layout_items_cover(memory,source,count)) {
        int actual_rotation = !initial && !square &&
            g_rotation_direction==direction && g_runtime_direction==direction &&
            g_runtime_columns==cols && g_runtime_rows==rows && oldcols==rows && oldrows==cols;
        if(slot==LD_SLOT_NORMAL_HOME && actual_rotation) {
            /* Never alter the last-good memory used by the recovery checkpoint
             * until the complete candidate and actual live writes are proven. */
            struct ld_layout_memory *candidate=malloc(sizeof *candidate);
            if(candidate) {
                *candidate=*memory;
                if(ld_layout_rotation_subset(candidate,source,count,direction,oldcols,oldrows,cols,rows,target)) {
                    size_t missing=candidate->count[direction]-count;
                    int reconciled=memcmp(candidate->items[1-direction],memory->items[1-direction],
                                          candidate->count[1-direction]*sizeof(struct ld_layout_item))!=0;
                    candidate->active_direction=direction;
                    if(ld_layout_publish_verified_locked(slot,layout_file,candidate,cells,models,source,target,count)) {
                        pthread_mutex_unlock(&g_layout_io_lock);
                        free(candidate);free(memory);
                        g_restore_ready=1;
                        ld_blog("layout rotation subset restored live=%zu reserved=%zu to %dx%d reconciled=%d; vendor occupancy continuation",
                                count,missing,cols,rows,reconciled);
                        goto done;
                    }
                    ld_blog("layout rotation subset rejected: live coordinate transaction failed");
                } else ld_blog("layout rotation subset rejected: incompatible profile or live union");
                free(candidate);
            }
        }
        /* If the evidence is insufficient, do not invent missing items or
         * suppress arbitrary future user edits. Preserve the last good image
         * before vendor fallback as we do for the stock cold-reflow case. */
        if(slot==LD_SLOT_NORMAL_HOME && actual_rotation) {
            int preserved=ld_layout_preserve_recovery_checkpoint(layout_file,memory);
            if(preserved<0) ld_layout_quarantine_slot_locked(slot);
            ld_blog("layout partial rotation checkpoint=%d slot=%d",preserved,slot);
        }
        static unsigned g_missing_runtime_trace_count;
        ld_blog("layout restore skipped: runtime batch missing remembered IDs slot=%d live=%zu active=%d counts=%u/%u",
                slot,count,memory->active_direction,memory->count[0],memory->count[1]);
        for(int d=0;d<2;d++) {
            if(memory->active_direction>=0 && memory->active_direction!=d) continue;
            for(size_t i=0;i<memory->count[d];i++) {
                const struct ld_layout_item *old=&memory->items[d][i];
                size_t j=0; while(j<count && source[j].id!=old->id) j++;
                if(j==count && __atomic_fetch_add(&g_missing_runtime_trace_count,1u,__ATOMIC_RELAXED)<64u)
                    ld_blog("runtime missing: id=%lld screen=%lld x=%d y=%d sx=%d sy=%d dir=%d",
                            (long long)old->id,(long long)old->screen,old->x,old->y,old->sx,old->sy,d);
            }
        }
        pthread_mutex_unlock(&g_layout_io_lock);
        free(memory);
        goto done;
    }
    /* A verified runtime subset may preserve a quarantined complete image,
     * but cannot clear startup quarantine. Full startup load remains the only
     * authority to permit previously rejected startup save callbacks. */
    if(startup_rejected) {
        pthread_mutex_unlock(&g_layout_io_lock);
        ld_blog("layout restore skipped: startup batch incomplete slot=%d",slot);
        free(memory);
        goto done;
    }
    if(known) {
        int checkpoint=ld_layout_checkpoint_stock_repage_locked(slot,layout_file,memory,
                source,count,memory->active_direction,g_grid_cols,g_grid_rows);
        if(checkpoint) ld_blog("layout runtime stock repage candidate: checkpoint=%d slot=%d",checkpoint,slot);
        if(checkpoint<0) { pthread_mutex_unlock(&g_layout_io_lock); free(memory); goto done; }
    } else memset(memory,0,sizeof *memory);
    memory->columns=g_grid_cols; memory->rows=g_grid_rows;
    /* A stock-to-custom resize is not an orientation switch. Square-grid
     * transactions intentionally synthesize old dimensions. */
    if(!initial && !source_corrupt && (square || (oldcols==other_cols && oldrows==other_rows))
            && ld_layout_valid(source,count,other_cols,other_rows)) {
        memcpy(memory->items[other],source,count*sizeof *source);
        memory->count[other]=(uint32_t)count;
    }
    int saved=0;
    if(!ld_layout_plan(source,count,cols,rows,memory->items[direction],memory->count[direction],target)) {
        unsigned char *valid_mask=calloc(count,1);
        size_t valid_count=0;
        if(!valid_mask ||
           !ld_layout_plan_isolated(source,count,cols,rows,memory->items[direction],memory->count[direction],
                                    target,valid_mask,&valid_count)) {
            free(valid_mask);
            pthread_mutex_unlock(&g_layout_io_lock);
            ld_blog("layout restore cannot fit same-page items; no changes");
            free(memory);
            goto done;
        }
        struct ld_layout_item *v_src=calloc(valid_count,sizeof *v_src),
                              *v_tgt=calloc(valid_count,sizeof *v_tgt);
        uintptr_t *v_cells=calloc(valid_count,sizeof *v_cells),
                  *v_models=calloc(valid_count,sizeof *v_models);
        if(v_src && v_tgt && v_cells && v_models) {
            size_t w=0;
            for(size_t i=0;i<count;i++) {
                if(!valid_mask[i]) continue;
                v_src[w]=source[i]; v_tgt[w]=target[i];
                v_cells[w]=cells[i]; v_models[w]=models[i];
                w++;
            }
            memcpy(memory->items[direction],v_tgt,valid_count*sizeof *v_tgt);
            memory->count[direction]=(uint32_t)valid_count;
            memory->active_direction=direction;
            saved=ld_layout_publish_verified_locked(slot,layout_file,memory,v_cells,v_models,v_src,v_tgt,valid_count);
            if(saved) {
                ld_blog("layout rotation isolated %zu illegal item(s); restored %zu healthy items to %dx%d",
                        count - valid_count, valid_count, cols, rows);
            }
        }
        free(v_src); free(v_tgt); free(v_cells); free(v_models); free(valid_mask);
        pthread_mutex_unlock(&g_layout_io_lock);
        free(memory);
        if(!saved) goto done;
        g_restore_ready=1;
        goto done;
    }
    memcpy(memory->items[direction],target,count*sizeof *target); memory->count[direction]=(uint32_t)count;
    memory->active_direction=direction;
    /* Let the original Dart continuation publish through the launcher's own
     * database engine. Never open or rewrite its live database here. */
    saved=ld_layout_publish_verified_locked(slot,layout_file,memory,cells,models,source,target,count);
    pthread_mutex_unlock(&g_layout_io_lock);
    free(memory);
    if(!saved) goto done;
    g_restore_ready=1;
    if(initial) {
        int rem = __atomic_and_fetch(&g_initial_restore_mask, ~bit, __ATOMIC_ACQ_REL);
        if(!rem) __atomic_store_n(&g_initial_restore, 0, __ATOMIC_RELEASE);
    }
    ld_blog("layout restored %zu items (cont=%lld slot=%d) to %dx%d; vendor occupancy continuation",
            count,(long long)list_cont,slot,cols,rows);
done:
    free(source); free(target); free(cells); free(models);
}
__attribute__((used)) static void ld_process_mid(struct ld_dart_context *c)
{
    (void)c;
    g_process_mid_next=g_restore_ready ? (void *)g_process_resume : g_orig_process_mid;
}
LD_DART_OBSERVER(repl_orientation_observed, ld_observe_orientation, g_orig_orientation)
LD_DART_OBSERVER(repl_process_screen, ld_observe_process, g_orig_process_screen)
LD_DART_OBSERVER(repl_process_mid, ld_process_mid, g_process_mid_next)
#endif
