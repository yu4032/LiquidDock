#ifndef LD_LAYOUT_LOAD_H
#define LD_LAYOUT_LOAD_H
#include <stdbool.h>
#include "grid_orientation.h"
#include "layout_state.h"
static void *g_orig_load_items __attribute__((used));
static void *g_orig_filter_return __attribute__((used));
static int g_load_columns,g_load_rows,g_load_direction=-1;
static int g_load_prepared;
/* Published as one word: a new FRB load must not combine old rows with
 * new columns or use the preceding orientation's runtime geometry. */
static uint32_t g_frb_load_grid;
__attribute__((used)) static void ld_filter_grid(struct ld_dart_context *c) {
    g_load_columns=(int)ld_heap_i64(c->x[0],g_ld_off.gc_cols);
    g_load_rows=(int)ld_heap_i64(c->x[0],g_ld_off.gc_rows);
    int raw_dir=ld_grid_direction(c,c->x[0]);
    g_load_direction=(raw_dir==0 || raw_dir==1)?(1-raw_dir):-1;
}
#include <fcntl.h>
#include <unistd.h>

/* A positive pair is not necessarily a configured lattice. */
static inline int ld_configured_grid_direction(int cols,int rows,int hint) {
    if(g_grid_cols<=0 || g_grid_rows<=0) return -1;
    if(g_grid_cols==g_grid_rows)
        return cols==g_grid_cols && rows==g_grid_rows && (hint==0 || hint==1) ? hint : -1;
    if(cols==g_grid_cols && rows==g_grid_rows) return 0;
    if(cols==g_grid_rows && rows==g_grid_cols) return 1;
    return -1;
}
static inline void ld_publish_frb_load_grid(int cols,int rows,int direction) {
    uint32_t word=0;
    if(cols>0 && cols<=LD_LAYOUT_MAX_DIM && rows>0 && rows<=LD_LAYOUT_MAX_DIM &&
       (direction==0 || direction==1) && ld_configured_grid_direction(cols,rows,direction)==direction)
        word=((uint32_t)cols<<16)|((uint32_t)rows<<8)|(uint32_t)(direction+1);
    __atomic_store_n(&g_frb_load_grid,word,__ATOMIC_RELEASE);
}
static inline int ld_read_frb_load_grid(int *cols,int *rows) {
    uint32_t word=__atomic_load_n(&g_frb_load_grid,__ATOMIC_ACQUIRE);
    int c=(int)((word>>16)&0xffu),r=(int)((word>>8)&0xffu),hint=(int)(word&0xffu)-1;
    int d=ld_configured_grid_direction(c,r,hint);
    if(d>=0 && d==hint) { *cols=c; *rows=r; return d; }
    return -1;
}
static inline int ld_resolve_dart_load_grid(int *cols,int *rows) {
    int d=ld_read_frb_load_grid(cols,rows);
    if(d>=0) return d;
    d=ld_configured_grid_direction(g_runtime_columns,g_runtime_rows,g_runtime_direction);
    if(d>=0) { *cols=g_runtime_columns; *rows=g_runtime_rows; return d; }
    d=ld_configured_grid_direction(g_load_columns,g_load_rows,g_load_direction);
    if(d>=0) { *cols=g_load_columns; *rows=g_load_rows; }
    return d;
}

static void ld_write_4x2_widget_state(const struct ld_layout_item *items, size_t count) {
    bool has_4x2 = false;
    for (size_t i = 0; i < count; i++) {
        if (items[i].screen >= 0 &&
            ((items[i].sx == 4 && items[i].sy == 2) ||
             (items[i].sx == 2 && items[i].sy == 4) ||
             (items[i].sx == 4 && items[i].sy == 4))) {
            has_4x2 = true;
            break;
        }
    }
    int fd = open("/data/user/0/com.miui.home/files/liquiddock-grid-4x2.state",
                  O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd >= 0) {
        char buf[64];
        int len = snprintf(buf, sizeof(buf), "v1 %d %d\n", has_4x2 ? 1 : 0, (int)getpid());
        if (len > 0) {
            ssize_t wr = write(fd, buf, (size_t)len);
            (void)wr;
        }
        close(fd);
    }
}

/* Failed reads are not zero Smis. Nullable fields accept only the exact
 * Dart null object, not a malformed reference or inaccessible Mint payload. */
static int ld_dto_number_checked(struct ld_dart_context *c,uintptr_t object,size_t offset,
                                 int nullable,int64_t *out) {
    uint32_t word=0,header=0;
    if(!ld_read_heap(object+offset,&word,4))return 0;
    if(!(word&1u)){*out=(int32_t)word/2;return 1;}
    if(word==(uint32_t)c->x[22]){if(!nullable)return 0;*out=INT64_MIN;return 1;}
    uintptr_t ptr=(c->x[28]<<32)+word;
    return ld_read_heap(ptr-1,&header,4)&&((header>>12)&0xfffff)==LD_CID_MINT&&
        ld_read_heap(ptr+7,out,8);
}
static int64_t ld_dto_number(struct ld_dart_context *c,uintptr_t object,size_t offset) {
    int64_t result=INT64_MIN;
    return ld_dto_number_checked(c,object,offset,0,&result)?result:INT64_MIN;
}
/* The attested LauncherModel save/delete entry points and ItemInfo SSE
 * serializer receive the same DTO. Read only its identity for deletion:
 * a copied record may have stale geometry, which is irrelevant to removal. */
static int ld_read_dto_identity(struct ld_dart_context *c,uintptr_t dto,
                                int64_t *id,int64_t *container) {
    uint32_t header=0;
    if(!(dto&1) || (uint32_t)dto==(uint32_t)c->x[22] ||
       !ld_read_heap(dto-1,&header,sizeof header)) return 0;
    uint32_t cid=(header>>12)&0xfffff;
    /* ItemInfoDto CID relocates with AOT builds (8604=0xf26, 1383=0xfe7).
     * The matching observer/serializer supplies the record type. */
    if(cid<0x100) return 0;
    return ld_dto_number_checked(c,dto,7,0,id) && *id>=0 &&
           ld_dto_number_checked(c,dto,0x2b,0,container);
}
static int ld_read_dto_item_ex(struct ld_dart_context *c,uintptr_t dto,struct ld_layout_item *item,int64_t *out_container) {
    int64_t id=0,container=0;
    if(!ld_read_dto_identity(c,dto,&id,&container)) return 0;
    if(out_container) *out_container=container;
    if(container!=-100 && container!=-104) {
        *item=(struct ld_layout_item){.id=id,.screen=-1}; return 1;
    }
    int64_t extend_container=INT64_MIN;
    if(!ld_dto_number_checked(c,dto,0x2f,1,&extend_container))return 0;
    if(extend_container!=INT64_MIN && extend_container>0) {
        *item=(struct ld_layout_item){.id=id,.screen=-1}; return 1;
    }
    int64_t page=ld_dto_number(c,dto,0x1f),x=ld_dto_number(c,dto,0x23),y=ld_dto_number(c,dto,0x27);
    int64_t sx=ld_dto_number(c,dto,0x17),sy=ld_dto_number(c,dto,0x1b);
    if(page<0 || page>INT32_MAX/2 || x<INT32_MIN+1LL || x>INT32_MAX
            || y<INT32_MIN+1LL || y>INT32_MAX || sx<1 || sx>LD_LAYOUT_MAX_DIM || sy<1 || sy>LD_LAYOUT_MAX_DIM) return 0;
    *item=(struct ld_layout_item){id,page,(int)x,(int)y,(int)sx,(int)sy}; return 1;
}
static inline int ld_read_dto_item(struct ld_dart_context *c,uintptr_t dto,struct ld_layout_item *item) {
    int64_t cont=0;
    if(!ld_read_dto_item_ex(c,dto,item,&cont)) return 0;
    if(cont!=-100 && item->screen>=0) {
        *item=(struct ld_layout_item){.id=item->id,.screen=-1};
    }
    return 1;
}
__attribute__((used)) static void ld_load_items(struct ld_dart_context *c) {
    if(__atomic_load_n(&g_load_prepared, __ATOMIC_ACQUIRE) || !g_layout_hooks_ready || g_grid_cols<=0 || g_grid_rows<=0) return;
    uintptr_t list=c->x[2];
    int n=(int32_t)ld_heap_u32(list,0xb)/2;
    uintptr_t data=ld_heap_pointer(c,list,0xf);
    if(n<0 || n>LD_LAYOUT_MAX_ITEMS || !data || (ld_heap_u32(list,(size_t)-1)>>12&0xfffff)!=LD_CID_GROWABLE_LIST) return;
    /* Active GOC geometry wins over filter calls for inactive configurations.
     * During cold boot both orientations may be enumerated after GOC is ready. */
    int cols=0,rows=0;
    int direction=ld_resolve_dart_load_grid(&cols,&rows);
    if(direction<0) return;
    struct ld_layout_item *source=calloc(LD_LAYOUT_MAX_ITEMS,sizeof *source),*target=calloc(LD_LAYOUT_MAX_ITEMS,sizeof *target);
    uintptr_t *objects=calloc(LD_LAYOUT_MAX_ITEMS,sizeof *objects);
    struct ld_layout_memory *memory=calloc(1,sizeof *memory);
    int64_t *ids=calloc(n?n:1,sizeof *ids);
    uint32_t (*old_coords)[3]=calloc(LD_LAYOUT_MAX_ITEMS,sizeof *old_coords);
    size_t count=0;
    if(!source || !target || !objects || !memory || !ids || !old_coords) goto done;
    for(int i=0;i<n;i++) {
        uintptr_t dto=ld_heap_pointer(c,data,0xf+4*i);
        if(!ld_read_dto_item(c,dto,&source[count])) {
            int64_t bad_id=0, bad_cont=0;
            if(ld_read_dto_identity(c,dto,&bad_id,&bad_cont) &&
               (bad_cont==-100 || bad_cont==-104)) {
                int64_t bad_sx=ld_dto_number(c,dto,0x17), bad_sy=ld_dto_number(c,dto,0x1b),
                        bad_pg=ld_dto_number(c,dto,0x1f);
                /* Isolate a single corrupt widget/icon with invalid span or page
                 * instead of aborting startup restore for all healthy items. */
                if(bad_sx!=INT64_MIN && bad_sy!=INT64_MIN && bad_pg!=INT64_MIN &&
                   (bad_sx<1 || bad_sx>LD_LAYOUT_MAX_DIM || bad_sy<1 || bad_sy>LD_LAYOUT_MAX_DIM || bad_pg<0)) {
                    ids[i]=bad_id;
                    ld_blog("load-items isolated corrupt DTO id=%lld cont=%lld page=%lld sx=%lld sy=%lld",
                            (long long)bad_id,(long long)bad_cont,(long long)bad_pg,
                            (long long)bad_sx,(long long)bad_sy);
                    continue;
                }
            }
            ld_blog("load-items bail read_dto i=%d dto=%llx cid=%x id=%lld cont=%lld ext=%lld page=%lld x=%lld y=%lld sx=%lld sy=%lld",
                i,(unsigned long long)dto,(ld_heap_u32(dto,(size_t)-1)>>12)&0xfffff,
                (long long)ld_dto_number(c,dto,7),(long long)ld_dto_number(c,dto,0x2b),
                (long long)ld_dto_number(c,dto,0x2f),(long long)ld_dto_number(c,dto,0x1f),
                (long long)ld_dto_number(c,dto,0x23),(long long)ld_dto_number(c,dto,0x27),
                (long long)ld_dto_number(c,dto,0x17),(long long)ld_dto_number(c,dto,0x1b));
            goto done;
        }
        ids[i]=source[count].id;
        if(source[count].screen<0) {
            int64_t cont=ld_dto_number(c,dto,0x2b),ext=ld_dto_number(c,dto,0x2f);
            /* Keep ID-level evidence of a HOME-tagged item excluded by the
             * Dart extended-container predicate. Avoid unbounded logging. */
            if((cont==-100 || cont==-104) && ext>0) {
                static unsigned g_dto_ext_trace_count;
                if(__atomic_fetch_add(&g_dto_ext_trace_count,1u,__ATOMIC_RELAXED)<64u)
                    ld_blog("DTO excluded extended member: id=%lld cont=%lld ext=%lld screen=%lld x=%lld y=%lld sx=%lld sy=%lld",
                        (long long)ids[i],(long long)cont,(long long)ext,
                        (long long)ld_dto_number(c,dto,0x1f),(long long)ld_dto_number(c,dto,0x23),
                        (long long)ld_dto_number(c,dto,0x27),(long long)ld_dto_number(c,dto,0x17),
                        (long long)ld_dto_number(c,dto,0x1b));
            }
            continue;
        }
        objects[count++]=dto;
    }
    int is_ws=ld_is_workstation_layout_active();
    int slot=is_ws?LD_SLOT_WS_DESK:LD_SLOT_NORMAL_HOME;
    const char *layout_file=ld_layout_slot_path(slot);
    pthread_mutex_lock(&g_layout_io_lock);
    int is_legacy=0;
    int have=ld_layout_load_ex(layout_file,memory,&is_legacy);
    if(is_legacy && have && count>0 &&
       memory->columns==g_grid_cols && memory->rows==g_grid_rows &&
       !ld_layout_batch_covers(memory,ids,(size_t)n)) {
        struct ld_layout_memory *pruned=malloc(sizeof *pruned);
        if(pruned) {
            *pruned=*memory;
            if(ld_layout_prune_to_ids(pruned,ids,(size_t)n)) {
                *memory=*pruned;
                ld_blog("layout legacy snapshot auto-repaired: pruned stale IDs slot=%d counts=%u/%u",
                        slot,memory->count[0],memory->count[1]);
            }
            free(pruned);
        }
    }
    /* processItems may run before HOME arrives. An empty callback cannot
     * establish an empty HOME; only resume an already-confirmed empty slot. */
    int covered=ld_layout_startup_covers_locked(slot,memory,have,
                                                g_grid_cols,g_grid_rows,ids,(size_t)n);
    if((!count && (n || !have || memory->count[0] || memory->count[1])) || !covered) {
        /* Coverage rejection is a deliberate safety decision, not a successful
         * startup. Keep it observable: it also gates subsequent save capture. */
        ld_blog("layout startup deferred slot=%d dto=%d roots=%zu covered=%d active=%d remembered=%u/%u",
                slot,n,count,covered,memory->active_direction,memory->count[0],memory->count[1]);
        pthread_mutex_unlock(&g_layout_io_lock);
        goto done;
    }
    int known=have && memory->columns==g_grid_cols && memory->rows==g_grid_rows;
    int checkpoint=0;
    if (known) {
        checkpoint=ld_layout_checkpoint_stock_repage_locked(slot,layout_file,memory,
                source,count,direction,g_grid_cols,g_grid_rows);
        if (checkpoint) ld_blog("layout startup stock repage candidate: checkpoint=%d slot=%d",checkpoint,slot);
        if (checkpoint<0) { pthread_mutex_unlock(&g_layout_io_lock); goto done; }
    }
    if(!known) { memset(memory,0,sizeof *memory); memory->active_direction=-1; }
    int source_direction=memory->active_direction;
    if(source_direction<0) {
        int p=ld_layout_valid(source,count,g_grid_cols,g_grid_rows),l=ld_layout_valid(source,count,g_grid_rows,g_grid_cols);
        source_direction=p&&!l?0:l&&!p?1:direction;
    }
    int sc=source_direction?g_grid_rows:g_grid_cols,sr=source_direction?g_grid_cols:g_grid_rows;
    memory->columns=g_grid_cols; memory->rows=g_grid_rows;
    if(!known && ld_layout_valid(source,count,sc,sr)) {
        memcpy(memory->items[source_direction],source,count*sizeof *source);
        memory->count[source_direction]=(uint32_t)count;
    }
    int repaired_oob = !ld_layout_valid(source,count,cols,rows) &&
                       !ld_layout_valid(source,count,rows,cols);
    int recovered_repage = (checkpoint > 0 && slot == LD_SLOT_NORMAL_HOME &&
        ld_layout_recover_stock_repage(memory,source,count,direction,cols,rows,target));
    unsigned char *isolated_mask = NULL;
    size_t isolated_valid = count;
    if (recovered_repage) {
        ld_blog("layout startup authoritative stock-repage recovery: %zu items restored to %dx%d",
                count,cols,rows);
    } else if(!ld_layout_plan(source,count,cols,rows,memory->items[direction],memory->count[direction],target)) {
        isolated_mask = calloc(count ? count : 1, 1);
        if(!isolated_mask ||
           !ld_layout_plan_isolated(source,count,cols,rows,memory->items[direction],memory->count[direction],
                                    target,isolated_mask,&isolated_valid)) {
            free(isolated_mask);
            pthread_mutex_unlock(&g_layout_io_lock);
            ld_blog("load-items bail plan count=%zu cols=%d rows=%d dir=%d known=%d mem_cnt=%u",
                count,cols,rows,direction,known,memory->count[direction]);
            goto done;
        }
        ld_blog("load-items isolated %zu illegal item(s); restored %zu healthy items to %dx%d",
                count - isolated_valid, isolated_valid, cols, rows);
    } else if (repaired_oob) {
        ld_blog("layout startup auto-repaired invalid old DB coordinates: %zu items -> %dx%d",
                count,cols,rows);
    }
    for(size_t i=0;i<count;i++) if((!isolated_mask || isolated_mask[i]) && target[i].screen>INT32_MAX/2) {
        free(isolated_mask);
        pthread_mutex_unlock(&g_layout_io_lock);
        ld_blog("load-items bail screen i=%zu scr=%lld",i,(long long)target[i].screen);
        goto done;
    }
    /* Capture exact original compressed payloads (including Mint references)
     * and refuse a changed readonly object before changing any other DTO. */
    for(size_t i=0;i<count;i++) {
        if(isolated_mask && !isolated_mask[i]) continue;
        if(!ld_read_heap(objects[i]+0x23,&old_coords[i][0],4)||
           !ld_read_heap(objects[i]+0x27,&old_coords[i][1],4)||
           !ld_read_heap(objects[i]+0x1f,&old_coords[i][2],4)||
           (ld_dart_is_ro_addr(objects[i])&&(source[i].x!=target[i].x||source[i].y!=target[i].y||
            (recovered_repage&&source[i].screen!=target[i].screen)))) {
            free(isolated_mask);
            pthread_mutex_unlock(&g_layout_io_lock);goto done;
        }
    }
    for(size_t i=0;i<count;i++) {
        if((isolated_mask && !isolated_mask[i]) || ld_dart_is_ro_addr(objects[i]))continue;
        int32_t x=target[i].x*2,y=target[i].y*2;
        memcpy((void *)(objects[i]+0x23),&x,4);memcpy((void *)(objects[i]+0x27),&y,4);
        if(recovered_repage && source[i].screen!=target[i].screen) {
            int32_t scr=(int32_t)target[i].screen*2;
            memcpy((void *)(objects[i]+0x1f),&scr,4);
        }
    }
    int verified=1;
    for(size_t i=0;i<count;i++) {
        if(isolated_mask && !isolated_mask[i]) continue;
        if(ld_dto_number(c,objects[i],0x23)!=target[i].x||
           ld_dto_number(c,objects[i],0x27)!=target[i].y||
           (recovered_repage&&ld_dto_number(c,objects[i],0x1f)!=target[i].screen)){verified=0;break;}
    }
    if(isolated_mask) {
        size_t w=0;
        for(size_t i=0;i<count;i++) if(isolated_mask[i]) memory->items[direction][w++]=target[i];
        memory->count[direction]=(uint32_t)w;
    } else {
        memcpy(memory->items[direction],target,count*sizeof *target);memory->count[direction]=(uint32_t)count;
    }
    memory->active_direction=direction;
    int saved=verified&&ld_layout_save(layout_file,memory);
    if(saved) {
        if(is_legacy) ld_layout_cleanup_legacy_files(layout_file);
        ld_layout_invalidate_pending_locked(slot);
        ld_layout_clear_quarantine_locked(slot);
    }else {
        /* Restore exactly what this invocation observed, never synthesize
         * coordinates or pointer fields on a failed memory transaction. */
        for(size_t i=0;i<count;i++)if((!isolated_mask || isolated_mask[i]) && !ld_dart_is_ro_addr(objects[i])){
            memcpy((void *)(objects[i]+0x23),&old_coords[i][0],4);
            memcpy((void *)(objects[i]+0x27),&old_coords[i][1],4);
            if(recovered_repage && source[i].screen!=target[i].screen)
                memcpy((void *)(objects[i]+0x1f),&old_coords[i][2],4);
        }
    }
    free(isolated_mask);
    pthread_mutex_unlock(&g_layout_io_lock);
    if(!saved) {ld_blog("load-items bail readback or save");goto done;}
    if(!is_ws) ld_write_4x2_widget_state(source,count);
    g_initial_columns=cols; g_initial_rows=rows;
    g_initial_direction=direction;
    __atomic_store_n(&g_initial_restore_mask, 1, __ATOMIC_RELEASE);
    __atomic_store_n(&g_initial_restore, 1, __ATOMIC_RELEASE);
    __atomic_store_n(&g_load_prepared, 1, __ATOMIC_RELEASE);
    ld_blog("startup DTO restored %zu HOME items (slot=%d) %dx%d source-direction=%d",count,slot,cols,rows,source_direction);
done:
    free(source); free(target); free(objects); free(memory); free(ids); free(old_coords);
}
LD_DART_OBSERVER(repl_load_items,ld_load_items,g_orig_load_items)
LD_DART_OBSERVER(repl_filter_grid,ld_filter_grid,g_orig_filter_return)
#endif
