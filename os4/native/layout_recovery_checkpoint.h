#ifndef LD_LAYOUT_RECOVERY_CHECKPOINT_H
#define LD_LAYOUT_RECOVERY_CHECKPOINT_H

#include "layout_memory.h"
#include <sys/stat.h>

#define LD_RECOVERY_CHECKPOINT_SUFFIX ".pre-stock-reflow"

/* Normal HOME only. Same known base grid and same direction; the FRB bind
 * lattice maps 6x4 -> direction 0 and 4x6 -> direction 1. A matching candidate
 * does not prove why a page changed. Use it to preserve evidence, never to
 * infer that the user wants a cross-page move. */
static inline int ld_layout_suspect_stock_repage(const struct ld_layout_memory *old,
        const struct ld_layout_item *source, size_t n, int d, int configured_cols, int configured_rows) {
    if (!old || !source || !n || n>LD_LAYOUT_MAX_ITEMS || (d!=0 && d!=1) ||
            (old->active_direction!=d && old->count[d]!=n) ||
            old->columns!=configured_cols || old->rows!=configured_rows ||
            old->count[d]!=n || !ld_layout_memory_valid(old)) return 0;
    int sc=d?4:6, sr=d?6:4;
    if (!ld_layout_valid(source,n,sc,sr)) return 0;
    const struct ld_layout_item *prior=old->items[d];
    int outer=0,moved=0;
    for (size_t i=0;i<n;++i) {
        size_t j=0;
        while (j<n && source[j].id!=prior[i].id) ++j;
        if (j==n || source[j].sx!=prior[i].sx || source[j].sy!=prior[i].sy) return 0;
        outer |= !ld_layout_bounds(&prior[i],sc,sr);
        moved |= prior[i].screen!=source[j].screen;
    }
    return outer && moved;
}

/* When stock 6x4/4x6 reflowed a known custom-grid layout across pages,
 * restore authoritative (screen, x, y) from LiquidDock's snapshot if and
 * only if every remembered screen ID still exists in the live DB batch. */
static inline int ld_layout_recover_stock_repage(const struct ld_layout_memory *old,
        const struct ld_layout_item *source, size_t n, int d,
        int cols, int rows, struct ld_layout_item *target) {
    if (!old || !source || !target || !n || n > LD_LAYOUT_MAX_ITEMS || (d != 0 && d != 1))
        return 0;
    int expected_cols = d ? old->rows : old->columns;
    int expected_rows = d ? old->columns : old->rows;
    if (cols != expected_cols || rows != expected_rows ||
        old->count[d] != n || !ld_layout_memory_valid(old))
        return 0;
    const struct ld_layout_item *prior = old->items[d];
    for (size_t i = 0; i < n; ++i) {
        int64_t want_scr = prior[i].screen;
        size_t s = 0;
        while (s < n && source[s].screen != want_scr) ++s;
        if (s == n) return 0;
    }
    for (size_t i = 0; i < n; ++i) {
        size_t j = 0;
        while (j < n && prior[j].id != source[i].id) ++j;
        if (j == n || prior[j].sx != source[i].sx || prior[j].sy != source[i].sy)
            return 0;
        target[i] = prior[j];
    }
    return ld_layout_valid(target, n, cols, rows);
}

/* Verify the existing checkpoint in the pinned directory, rather than merely
 * accepting a regular file. A stale/truncated file must not authorize replacing
 * the current known layout. */
static inline int ld_layout_checkpoint_valid_at(int dir, const char *name) {
    int fd=openat(dir,name,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0) return 0;
    struct stat st;
    if(fstat(fd,&st) || !S_ISREG(st.st_mode) ||
       st.st_size!=(off_t)(8+sizeof(uint32_t)+sizeof(struct ld_layout_memory))) {
        close(fd); return 0;
    }
    FILE *fp=fdopen(fd,"rb");
    if(!fp) { close(fd); return 0; }
    struct ld_layout_memory *m=malloc(sizeof *m);
    unsigned char magic[8]; uint32_t checksum=0;
    int ok=m && fread(magic,1,8,fp)==8 && !memcmp(magic,"LDLAY03",8) &&
        fread(&checksum,sizeof checksum,1,fp)==1 && fread(m,sizeof *m,1,fp)==1 &&
        fgetc(fp)==EOF && !ferror(fp) && checksum==ld_layout_checksum(m,sizeof *m) &&
        ld_layout_memory_valid(m);
    free(m); fclose(fp); return ok;
}

/* Preserve a validated LDLAY03 image before replacing an active snapshot.
 * 1=created, 0=existing valid checkpoint kept, -1=failure.
 * Never open the live snapshot or follow an existing checkpoint/temp symlink.
 * Scratch and final names are relative to the same pinned app-files dir.
 * Unlike rename, linkat publishes atomically without replacing another writer. */
static inline int ld_layout_preserve_recovery_checkpoint(const char *path,
        const struct ld_layout_memory *old) {
    if (!path || !old || !ld_layout_memory_valid(old)) return -1;
    const char *slash=strrchr(path,'/'),*base=slash?slash+1:path;
    char directory[512], final[256], tmp[96];
    size_t dl=slash?(size_t)(slash-path):0;
    if (!*base || dl>=sizeof directory) return -1;
    int z=snprintf(final,sizeof final,"%s%s",base,LD_RECOVERY_CHECKPOINT_SUFFIX);
    if (z<0 || (size_t)z>=sizeof final) return -1;
    if (dl) { memcpy(directory,path,dl);directory[dl]=0; }
    else strcpy(directory,slash?"/":".");
    int dir=open(directory,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if (dir<0) return -1;
    int result=-1; struct stat st;
    if (!fstatat(dir,final,&st,AT_SYMLINK_NOFOLLOW)) {
        result=S_ISREG(st.st_mode) && ld_layout_checkpoint_valid_at(dir,final)?0:-1;
        goto finish;
    }
    if (errno!=ENOENT) goto finish;
    static unsigned seq;
    int fd=-1;
    for (int i=0;i<32 && fd<0;++i) {
        unsigned serial=__atomic_fetch_add(&seq,1,__ATOMIC_RELAXED);
        snprintf(tmp,sizeof tmp,".ld-recovery-%ld-%u.tmp",(long)getpid(),serial);
        fd=openat(dir,tmp,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
        if (fd<0 && errno!=EEXIST) goto finish;
    }
    if (fd<0) goto finish;
    FILE *fp=fdopen(fd,"wb");
    if (fp) {
        uint32_t h=ld_layout_checksum(old,sizeof *old);
        int ok=fwrite("LDLAY03",1,8,fp)==8 && fwrite(&h,sizeof h,1,fp)==1 &&
            fwrite(old,sizeof *old,1,fp)==1 && !fflush(fp) && !fsync(fd);
        if (fclose(fp)) ok=0;
        if (ok) {
            int moved = 0;
            if (!linkat(dir,tmp,dir,final,0)) {
                result=fsync(dir)?-1:1;
            } else if (errno==EEXIST && ld_layout_checkpoint_valid_at(dir,final)) {
                result=0;
            } else if (errno==EACCES || errno==EPERM) {
                /* Android SELinux denies { link } on app_data_file; re-verify
                 * final is still absent (never clobbering a symlink or prior
                 * checkpoint) and publish atomically via renameat(). */
                struct stat st2;
                if (!fstatat(dir,final,&st2,AT_SYMLINK_NOFOLLOW)) {
                    result=S_ISREG(st2.st_mode) && ld_layout_checkpoint_valid_at(dir,final)?0:-1;
                } else if (errno==ENOENT && !renameat(dir,tmp,dir,final)) {
                    moved=1;
                    result=fsync(dir)?-1:1;
                }
            }
            if (!moved) unlinkat(dir,tmp,0);
        } else {
            unlinkat(dir,tmp,0);
        }
    } else {
        close(fd);
        unlinkat(dir,tmp,0);
    }
finish:
    close(dir);
    return result;
}
#endif
