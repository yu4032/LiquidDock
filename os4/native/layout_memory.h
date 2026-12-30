#ifndef LD_LAYOUT_MEMORY_H
#define LD_LAYOUT_MEMORY_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#define LD_LAYOUT_MAX_ITEMS 1024
#define LD_LAYOUT_MAX_DIM 16   /* accepted grid dimension, matches the margin pipeline */
struct ld_layout_item { int64_t id, screen; int32_t x,y,sx,sy; };
struct ld_layout_memory {
    int32_t columns, rows;
    int32_t active_direction, reserved;
    uint32_t count[2];
    struct ld_layout_item items[2][LD_LAYOUT_MAX_ITEMS];
};

static inline int ld_layout_bounds(const struct ld_layout_item *a,int c,int r) {
    return a->id>=0 && a->screen>=0 && a->sx>0 && a->sy>0 && a->x>=0 && a->y>=0
        && (int64_t)a->x+a->sx<=c && (int64_t)a->y+a->sy<=r;
}
static inline int ld_layout_overlap(const struct ld_layout_item *a,const struct ld_layout_item *b) {
    return a->screen==b->screen && (int64_t)a->x+a->sx>b->x && (int64_t)b->x+b->sx>a->x
        && (int64_t)a->y+a->sy>b->y && (int64_t)b->y+b->sy>a->y;
}
static inline int ld_layout_valid(const struct ld_layout_item *a,size_t n,int c,int r) {
    if(n>LD_LAYOUT_MAX_ITEMS || c<2 || c>LD_LAYOUT_MAX_DIM || r<2 || r>LD_LAYOUT_MAX_DIM || (!a && n)) return 0;
    for(size_t i=0;i<n;i++) {
        if(!ld_layout_bounds(&a[i],c,r)) return 0;
        for(size_t j=0;j<i;j++) if(a[i].id==a[j].id || ld_layout_overlap(&a[i],&a[j])) return 0;
    }
    return 1;
}
static inline int ld_layout_free(const struct ld_layout_item *a,const struct ld_layout_item *out,
        const unsigned char *placed,size_t n) {
    for(size_t j=0;j<n;j++) if(placed[j] && ld_layout_overlap(a,&out[j])) return 0;
    return 1;
}
/* A batch must account for every ID in the last active snapshot before it
 * may replace that snapshot. Moving a known ID to another container is
 * evidence; omitting an ID is not. The inactive orientation may be stale.
 * For legacy files with no active slot, neither slot can safely be discarded. */
static inline int ld_layout_batch_covers(const struct ld_layout_memory *memory,
                                        const int64_t *ids,size_t n) {
    for(int d=0;d<2;d++) {
        if(memory->active_direction>=0 && d!=memory->active_direction) continue;
        for(size_t i=0;i<memory->count[d];i++) {
            size_t j=0;
            while(j<n && ids[j]!=memory->items[d][i].id) j++;
            if(j==n) return 0;
        }
    }
    return 1;
}

/* Runtime page lists do not carry evidence for items moved to another
 * container. Require coverage before replacing either remembered direction;
 * normal save/delete observers can establish actual removals separately. */
static inline int ld_layout_items_cover(const struct ld_layout_memory *memory,
                                       const struct ld_layout_item *items,size_t n) {
    for(int d=0;d<2;d++) {
        if(memory->active_direction>=0 && d!=memory->active_direction) continue;
        for(size_t i=0;i<memory->count[d];i++) {
            size_t j=0;
            while(j<n && items[j].id!=memory->items[d][i].id) j++;
            if(j==n) return 0;
        }
    }
    return 1;
}

/* Precondition: rectangles are valid and disjoint. A page has no gaps
 * iff its occupied area is exactly the prefix ending at its last cell. */
static inline int ld_layout_dense_pages(const struct ld_layout_item *a,size_t n,int cols) {
    for(size_t i=0;i<n;i++) {
        size_t j=0;
        while(j<i && a[j].screen!=a[i].screen) j++;
        if(j<i) continue;
        int area=0,end=0;
        for(j=i;j<n;j++) if(a[j].screen==a[i].screen) {
            area+=a[j].sx*a[j].sy;
            int last=(a[j].y+a[j].sy-1)*cols+a[j].x+a[j].sx;
            if(last>end) end=last;
        }
        if(area!=end) return 0;
    }
    return 1;
}

/* Keep each page's visible reading order, even when its Dart list is unordered.
 * Each item's original array index is retained for the verified heap write. */
static inline int ld_layout_reflow_allapps(const struct ld_layout_item *source, size_t count,
                                    int cols, int rows, struct ld_layout_item *target)
{
    if (!source || !target || count > LD_LAYOUT_MAX_ITEMS || cols < 2 || cols > LD_LAYOUT_MAX_DIM || rows < 2 || rows > LD_LAYOUT_MAX_DIM)
        return 0;
    unsigned char placed[LD_LAYOUT_MAX_ITEMS] = {0};
    int next_slot = 0;
    int64_t screen = -1;
    for (size_t n = 0; n < count; n++) {
        size_t i = count;
        for (size_t j = 0; j < count; j++) {
            if (placed[j]) continue;
            if (i == count || source[j].screen < source[i].screen ||
                (source[j].screen == source[i].screen &&
                 (source[j].y < source[i].y ||
                  (source[j].y == source[i].y && source[j].x < source[i].x)))) {
                i = j;
            }
        }
        if (screen != source[i].screen) {
            screen = source[i].screen;
            next_slot = 0;
        }
        target[i] = source[i];
        for (; next_slot < cols * rows; next_slot++) {
            target[i].x = next_slot % cols;
            target[i].y = next_slot / cols;
            if (ld_layout_bounds(&target[i], cols, rows) &&
                ld_layout_free(&target[i], target, placed, count)) break;
        }
        if (next_slot == cols * rows) return 0;
        placed[i] = 1;
        next_slot++;
    }
    return 1;
}

/* Output remains untouched unless every item fits on its existing page. */
static inline int ld_layout_plan_once(const struct ld_layout_item *source,size_t n,int c,int r,
        const struct ld_layout_item *remembered,size_t rn,int first_fit,struct ld_layout_item *output) {
    if(!source || !output || n>LD_LAYOUT_MAX_ITEMS || rn>LD_LAYOUT_MAX_ITEMS
            || c<2 || c>LD_LAYOUT_MAX_DIM || r<2 || r>LD_LAYOUT_MAX_DIM || (rn && !remembered)) return 0;
    struct ld_layout_item *tmp=calloc(n?n:1,sizeof *tmp);
    unsigned char *placed=calloc(n?n:1,1);
    if(!tmp || !placed) { free(tmp); free(placed); return 0; }
    int ok=0;
    for(size_t i=0;i<n;i++) {
        if(source[i].id<0 || source[i].screen<0 || source[i].sx<=0 || source[i].sy<=0
                || source[i].sx>c || source[i].sy>r) goto done;
        for(size_t j=0;j<i;j++) if(source[i].id==source[j].id) goto done;
        tmp[i]=source[i];
    }
    if(ld_layout_valid(remembered,rn,c,r)) for(size_t i=0;i<n;i++) for(size_t j=0;j<rn;j++) {
        if(source[i].id==remembered[j].id && source[i].screen==remembered[j].screen
                && source[i].sx==remembered[j].sx && source[i].sy==remembered[j].sy) {
            tmp[i]=remembered[j]; placed[i]=1; break;
        }
    }
    for(size_t pass=0;pass<n;pass++) {
        size_t best=n;
        for(size_t i=0;i<n;i++) if(!placed[i] && (best==n
                || tmp[i].sx*tmp[i].sy>tmp[best].sx*tmp[best].sy
                || (tmp[i].sx*tmp[i].sy==tmp[best].sx*tmp[best].sy && tmp[i].id<tmp[best].id))) best=i;
        if(best==n) break;
        struct ld_layout_item a=tmp[best], winner=a;
        uint64_t distance=UINT64_MAX;
        for(int y=0;y+a.sy<=r && distance;y++) for(int x=0;x+a.sx<=c && distance;x++) {
            a.x=x; a.y=y;
            if(!ld_layout_free(&a,tmp,placed,n)) continue;
            int64_t dx=(int64_t)x-source[best].x, dy=(int64_t)y-source[best].y;
            /* A single squared int32 coordinate delta fits int64; the sum
             * may not. First-fit accepts the first free cell in row order. */
            uint64_t d=first_fit?0:(uint64_t)(dx*dx)+(uint64_t)(dy*dy);
            if(d<distance) { distance=d; winner=a; }
        }
        if(distance==UINT64_MAX) goto done;
        tmp[best]=winner; placed[best]=1;
    }
    if(!ld_layout_valid(tmp,n,c,r)) goto done;
    memcpy(output,tmp,n*sizeof *tmp); ok=1;
done:
    free(tmp); free(placed);
    return ok;
}
static inline int ld_layout_plan(const struct ld_layout_item *source,size_t n,int c,int r,
        const struct ld_layout_item *remembered,size_t rn,struct ld_layout_item *output) {
    if(!source || !output || n>LD_LAYOUT_MAX_ITEMS || rn>LD_LAYOUT_MAX_ITEMS
            || c<2 || c>LD_LAYOUT_MAX_DIM || r<2 || r>LD_LAYOUT_MAX_DIM || (rn && !remembered)) return 0;
    /* Keep the existing two nearest policies ahead of any packing fallback.
     * A full but feasible page may fragment under nearest-first placement.
     * Retry independently on each page, preserving its nearest solution
     * where possible; last resort is a bounded row-major first-fit pass. */
    if(ld_layout_plan_once(source,n,c,r,remembered,rn,0,output)) return 1;
    if(rn && ld_layout_plan_once(source,n,c,r,NULL,0,0,output)) return 1;
    if(!ld_layout_valid(remembered,rn,c,r)) rn=0;
    struct ld_layout_item *plan=calloc(n?n:1,sizeof *plan),
        *page=calloc(n?n:1,sizeof *page),*packed=calloc(n?n:1,sizeof *packed),
        *saved=calloc(rn?rn:1,sizeof *saved);
    size_t *indices=calloc(n?n:1,sizeof *indices);
    unsigned char *done=calloc(n?n:1,1);
    int ok=0;
    if(!plan || !page || !packed || !saved || !indices || !done) goto finish;
    for(size_t i=0;i<n;i++) {
        if(done[i]) continue;
        size_t count=0,sc=0;
        for(size_t j=i;j<n;j++) if(source[j].screen==source[i].screen) {
            indices[count]=j;page[count++]=source[j];done[j]=1;
        }
        for(size_t j=0;j<rn;j++) if(remembered[j].screen==source[i].screen)
            saved[sc++]=remembered[j];
        if(!ld_layout_plan_once(page,count,c,r,saved,sc,0,packed)
                && !(sc && ld_layout_plan_once(page,count,c,r,NULL,0,0,packed))
                && !ld_layout_plan_once(page,count,c,r,NULL,0,1,packed)) goto finish;
        for(size_t j=0;j<count;j++) plan[indices[j]]=packed[j];
    }
    /* Validate across pages too (e.g. duplicated IDs on different pages).
     * Never publish a partial plan if one page did not fit. */
    if(ld_layout_valid(plan,n,c,r)) {memcpy(output,plan,n*sizeof *plan);ok=1;}
finish:
    free(plan);free(page);free(packed);free(saved);free(indices);free(done);
    return ok;
}
/* Fault-isolating fallback planner used only when ld_layout_plan fails (e.g. a
 * corrupt/oversized widget with sx>c, sy>r, sx<=0, duplicate ID, or page
 * overflow). Plans all healthy items into valid non-overlapping positions in
 * c x r and sets valid_mask[i]=1 for placed items, 0 for isolated bad items. */
static inline int ld_layout_plan_isolated(const struct ld_layout_item *source,size_t n,int c,int r,
        const struct ld_layout_item *remembered,size_t rn,struct ld_layout_item *output,
        unsigned char *valid_mask,size_t *out_valid_count) {
    if(out_valid_count) *out_valid_count=0;
    if(!source || !output || !valid_mask || !n || n>LD_LAYOUT_MAX_ITEMS || rn>LD_LAYOUT_MAX_ITEMS
            || c<2 || c>LD_LAYOUT_MAX_DIM || r<2 || r>LD_LAYOUT_MAX_DIM || (rn && !remembered)) return 0;
    memset(valid_mask,0,n);
    memcpy(output,source,n*sizeof *output);
    struct ld_layout_item *good=calloc(n,sizeof *good),*good_out=calloc(n,sizeof *good_out);
    size_t *good_idx=calloc(n,sizeof *good_idx);
    unsigned char *placed=calloc(n,1);
    int ok=0;
    if(!good || !good_out || !good_idx || !placed) goto done;
    size_t gn=0;
    for(size_t i=0;i<n;i++) {
        if(source[i].id<0 || source[i].screen<0 || source[i].sx<=0 || source[i].sy<=0
                || source[i].sx>c || source[i].sy>r) continue;
        int dup=0;
        for(size_t j=0;j<gn;j++) if(good[j].id==source[i].id) { dup=1; break; }
        if(dup) continue;
        good[gn]=source[i]; good_idx[gn]=i; gn++;
    }
    if(!gn) goto done;
    if(ld_layout_plan(good,gn,c,r,remembered,rn,good_out)) {
        for(size_t k=0;k<gn;k++) {
            output[good_idx[k]]=good_out[k];
            valid_mask[good_idx[k]]=1;
        }
        if(out_valid_count) *out_valid_count=gn;
        ok=1;
        goto done;
    }
    /* Page overflow fallback: preserve remembered healthy items first, then
     * greedily place remaining healthy items so one overflowing widget never
     * forces the entire page back to vendor reflow. */
    size_t pn=0;
    if(ld_layout_valid(remembered,rn,c,r)) {
        for(size_t k=0;k<gn;k++) {
            for(size_t j=0;j<rn;j++) {
                if(good[k].id==remembered[j].id && good[k].screen==remembered[j].screen
                        && good[k].sx==remembered[j].sx && good[k].sy==remembered[j].sy) {
                    if(ld_layout_free(&remembered[j],good_out,placed,gn)) {
                        good_out[k]=remembered[j]; placed[k]=1; pn++;
                    }
                    break;
                }
            }
        }
    }
    for(size_t k=0;k<gn;k++) {
        if(placed[k]) continue;
        struct ld_layout_item a=good[k], winner=a;
        uint64_t best_d=UINT64_MAX;
        for(int y=0;y+a.sy<=r && best_d;y++) for(int x=0;x+a.sx<=c && best_d;x++) {
            a.x=x; a.y=y;
            if(!ld_layout_free(&a,good_out,placed,gn)) continue;
            int64_t dx=(int64_t)x-good[k].x, dy=(int64_t)y-good[k].y;
            uint64_t d=(uint64_t)(dx*dx)+(uint64_t)(dy*dy);
            if(d<best_d) { best_d=d; winner=a; }
        }
        if(best_d!=UINT64_MAX) { good_out[k]=winner; placed[k]=1; pn++; }
    }
    if(pn>0) {
        size_t vc=0;
        for(size_t k=0;k<gn;k++) {
            if(!placed[k]) continue;
            output[good_idx[k]]=good_out[k];
            valid_mask[good_idx[k]]=1;
            vc++;
        }
        if(out_valid_count) *out_valid_count=vc;
        ok=1;
    }
done:
    free(good); free(good_out); free(good_idx); free(placed);
    return ok;
}
static inline uint32_t ld_layout_checksum(const void *p,size_t n) {
    const unsigned char *b=p; uint32_t h=2166136261u;
    for(size_t i=0;i<n;i++) { h^=b[i]; h*=16777619u; }
    return h;
}
static inline int ld_layout_memory_valid(const struct ld_layout_memory *m) {
    return m->active_direction>=-1 && m->active_direction<=1
        && ld_layout_valid(m->items[0],m->count[0],m->columns,m->rows)
        && ld_layout_valid(m->items[1],m->count[1],m->rows,m->columns);
}
static inline int ld_layout_load_ex(const char *path,struct ld_layout_memory *out,int *out_legacy) {
    if(out_legacy) *out_legacy=0;
    int from_legacy_file=0;
    FILE *f=fopen(path,"rb");
    if(!f) {
        size_t len=strlen(path);
        if(len>=4 && len+4<512 && !strcmp(path+len-4,".bin")) {
            char legacy[512];
            static const char *const suffixes[]={"-v3.bin","-v2.bin"};
            for(size_t i=0;i<2 && !f;i++) {
                memcpy(legacy,path,len-4);
                strcpy(legacy+len-4,suffixes[i]);
                f=fopen(legacy,"rb");
                if(f) from_legacy_file=1;
            }
        }
        if(!f) return 0;
    }
    unsigned char magic[8]; uint32_t checksum=0;
    struct ld_layout_memory *m=malloc(sizeof *m); int ok=0; int legacy_fmt=from_legacy_file;
    if(m && fread(magic,1,8,f)==8 && fread(&checksum,4,1,f)==1) {
        if(!memcmp(magic,"LDLAY03",8)) {
            if(fread(m,sizeof *m,1,f)==1 && checksum==ld_layout_checksum(m,sizeof *m)) ok=1;
        } else if(!memcmp(magic,"LDLAY02",8)) {
            /* [LEGACY-COMPAT] 旧版布局持久化格式 LDLAY02 迁移兼容（升级至 LDLAY03）。 */
            struct legacy { int32_t columns,rows; uint32_t count[2]; struct ld_layout_item items[2][LD_LAYOUT_MAX_ITEMS]; };
            struct legacy *old=malloc(sizeof *old);
            if(old && fread(old,sizeof *old,1,f)==1 && checksum==ld_layout_checksum(old,sizeof *old)) {
                memset(m,0,sizeof *m); m->columns=old->columns; m->rows=old->rows; m->active_direction=-1;
                memcpy(m->count,old->count,sizeof m->count); memcpy(m->items,old->items,sizeof m->items);
                ok=1; legacy_fmt=1;
            }
            free(old);
        }
        if(ok && fgetc(f)==EOF && !ferror(f) && ld_layout_memory_valid(m)) {
            *out=*m;
            if(out_legacy) *out_legacy=legacy_fmt;
        }
        else ok=0;
    }
    free(m); fclose(f); return ok;
}
static inline int ld_layout_load(const char *path,struct ld_layout_memory *out) {
    return ld_layout_load_ex(path,out,NULL);
}
/* Auto-repair a legacy snapshot (LDLAY02 or -v2/-v3.bin) on update by pruning
 * deleted IDs no longer present in the full launcher DB batch. Requires at
 * least half of remembered items to survive so partial batches cannot wipe it. */
static inline int ld_layout_prune_to_ids(struct ld_layout_memory *m,const int64_t *ids,size_t n) {
    if(!m || !ids || !n || !ld_layout_memory_valid(m)) return 0;
    size_t total_before=0, total_after=0;
    for(int d=0;d<2;d++) {
        size_t kept=0;
        total_before+=m->count[d];
        for(size_t i=0;i<m->count[d];i++) {
            size_t j=0;
            while(j<n && ids[j]!=m->items[d][i].id) j++;
            if(j<n) m->items[d][kept++]=m->items[d][i];
        }
        m->count[d]=(uint32_t)kept;
        total_after+=kept;
    }
    if(total_before>0 && total_after*2<total_before) return 0;
    return ld_layout_memory_valid(m);
}
static inline void ld_layout_cleanup_legacy_files(const char *path) {
    size_t len=path?strlen(path):0;
    if(len<4 || len+4>=512 || strcmp(path+len-4,".bin")!=0) return;
    char legacy[512];
    static const char *const suffixes[]={"-v3.bin","-v2.bin"};
    for(size_t i=0;i<2;i++) {
        memcpy(legacy,path,len-4);
        strcpy(legacy+len-4,suffixes[i]);
        unlink(legacy);
    }
}
static inline int ld_layout_save(const char *path,const struct ld_layout_memory *m) {
    if(!ld_layout_memory_valid(m)) return 0;
    char temp[512]; int k=snprintf(temp,sizeof temp,"%s.tmp",path);
    if(k<0 || (size_t)k>=sizeof temp) return 0;
    int fd=open(temp,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600); if(fd<0) return 0;
    FILE *f=fdopen(fd,"wb"); if(!f) { close(fd); unlink(temp); return 0; }
    uint32_t checksum=ld_layout_checksum(m,sizeof *m);
    int ok=fwrite("LDLAY03",1,8,f)==8 && fwrite(&checksum,4,1,f)==1
        && fwrite(m,sizeof *m,1,f)==1 && !fflush(f) && !fsync(fd);
    if(fclose(f)) ok=0;
    if(ok && !rename(temp,path)) return 1;
    unlink(temp); return 0;
}
#endif
