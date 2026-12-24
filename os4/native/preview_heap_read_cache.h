#ifndef LD_PREVIEW_HEAP_READ_CACHE_H
#define LD_PREVIEW_HEAP_READ_CACHE_H
/* One synchronous read-only Dart-element traversal on the UI mutator thread.
 * Coalesce repeated checked reads from the same 4 KiB block. All tags are
 * invalidated at exit; never borrow a raw Dart pointer or bytes from a prior
 * frame, nor use this cache across Dart calls/safepoints. If a full block is
 * unreadable, use the original checked exact-range read instead. */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <pthread.h>
#include "preview_source.h"
#define LD_PREVIEW_READ_BLOCK 4096u
#define LD_PREVIEW_READ_SLOTS 64u
#define LD_PREVIEW_PREFETCH_BATCH 16u
#define LD_PREVIEW_PREFETCH_TRACE 4096u
/* Return complete prefix blocks only; partial/unreadable pages never enter cache. */
typedef unsigned (*ld_preview_read_batch_fn)(const uintptr_t*,unsigned,unsigned char*);
struct ld_preview_read_block {
    uintptr_t base;
    unsigned state; /* 0 empty, 1 valid block, 2 exact reads only */
    unsigned char bytes[LD_PREVIEW_READ_BLOCK];
};
struct ld_preview_read_storage {
    struct ld_preview_read_block block[LD_PREVIEW_READ_SLOTS];
    unsigned previous_count,current_count,cursor,staged_at,staged_count,complete;
    uintptr_t previous[LD_PREVIEW_PREFETCH_TRACE],current[LD_PREVIEW_PREFETCH_TRACE];
    unsigned char staged[LD_PREVIEW_PREFETCH_BATCH][LD_PREVIEW_READ_BLOCK];
};
/* Only the thread which actually searches allocates blocks. The pthread
 * destructor frees storage if that UI thread exits; unrelated engine threads
 * do not inherit a 256 KiB static TLS allocation. */
static pthread_key_t ld_preview_read_key;
static pthread_once_t ld_preview_read_once=PTHREAD_ONCE_INIT;
static int ld_preview_read_key_valid;
static __thread struct ld_preview_read_storage *ld_preview_read_storage;
static __thread struct ld_preview_read_block *ld_preview_read_blocks;
static __thread ld_preview_read_fn ld_preview_uncached_read;
static __thread ld_preview_read_batch_fn ld_preview_batch_read;
static __thread int ld_preview_record_trace,ld_preview_prediction;
struct ld_preview_read_stats { unsigned raw_reads,block_hits,batch_reads,prefetch_hits; };
static __thread struct ld_preview_read_stats ld_preview_read_stats;
static void ld_preview_read_make_key(void) {
    ld_preview_read_key_valid=pthread_key_create(&ld_preview_read_key,free)==0;
}
static inline int ld_preview_read_cache_begin(ld_preview_read_fn read) {
    if(!read||ld_preview_uncached_read)return 0;
    pthread_once(&ld_preview_read_once,ld_preview_read_make_key);
    if(!ld_preview_read_key_valid)return 0;
    struct ld_preview_read_storage *storage=pthread_getspecific(ld_preview_read_key);
    if(!storage){
        storage=calloc(1,sizeof *storage);
        if(!storage)return 0;
        if(pthread_setspecific(ld_preview_read_key,storage)){free(storage);return 0;}
    }
    ld_preview_read_storage=storage;ld_preview_read_blocks=storage->block;
    ld_preview_read_stats=(struct ld_preview_read_stats){0};
    ld_preview_uncached_read=read;return 1;
}
/* Enable prediction only when the actual full walk starts, after any cheap
 * route replay. Remember page addresses, never bytes or managed references. */
static inline void ld_preview_read_cache_full_walk(ld_preview_read_batch_fn batch){
    struct ld_preview_read_storage *s=ld_preview_read_storage;
    if(!s||!ld_preview_uncached_read)return;
    s->current_count=s->cursor=s->staged_at=s->staged_count=s->complete=0;
    ld_preview_record_trace=1;ld_preview_batch_read=batch;
    ld_preview_prediction=batch&&s->previous_count;
}
static inline void ld_preview_read_cache_end_walk(int capped_full_walk) {
    struct ld_preview_read_storage *s=ld_preview_read_storage;
    ld_preview_uncached_read=NULL;
    if(s){
        if(capped_full_walk&&ld_preview_record_trace){
            /* A truncated trace is not used as a new prediction. */
            s->previous_count=s->current_count<=LD_PREVIEW_PREFETCH_TRACE?s->current_count:0;
            if(s->previous_count)memcpy(s->previous,s->current,s->previous_count*sizeof s->previous[0]);
        }
        memset(s->block,0,sizeof s->block);memset(s->staged,0,sizeof s->staged);
    }
    ld_preview_read_blocks=NULL;ld_preview_read_storage=NULL;
    ld_preview_record_trace=ld_preview_prediction=0;ld_preview_batch_read=NULL;
}
static inline void ld_preview_read_cache_end(void){ld_preview_read_cache_end_walk(0);}
static inline int ld_preview_prefetch_block(uintptr_t base,unsigned char *out){
    struct ld_preview_read_storage *s=ld_preview_read_storage;
    if(!ld_preview_record_trace||!s)return 0;
    if(s->current_count<LD_PREVIEW_PREFETCH_TRACE)s->current[s->current_count]=base;
    if(s->current_count<=LD_PREVIEW_PREFETCH_TRACE)++s->current_count;
    /* Demand order may change after GC/rebuild; abandon speculation on the
     * first divergence and read the actual requested range as before. */
    if(!ld_preview_prediction)return 0;
    unsigned i=s->cursor;
    if(i>=s->previous_count||s->previous[i]!=base){ld_preview_prediction=0;return 0;}
    if(i>=s->staged_at+s->staged_count){
        unsigned count=s->previous_count-i;
        if(count>LD_PREVIEW_PREFETCH_BATCH)count=LD_PREVIEW_PREFETCH_BATCH;
        s->staged_at=i;s->staged_count=count;
        ++ld_preview_read_stats.raw_reads;++ld_preview_read_stats.batch_reads;
        s->complete=ld_preview_batch_read(s->previous+i,count,s->staged[0]);
        if(s->complete>count)s->complete=0;
    }
    ++s->cursor;
    unsigned j=i-s->staged_at;
    if(j>=s->complete)return 0;
    memcpy(out,s->staged[j],LD_PREVIEW_READ_BLOCK);++ld_preview_read_stats.prefetch_hits;
    return 1;
}
static inline int ld_preview_read_cache_read(uintptr_t address,void *out,size_t n) {
    ld_preview_read_fn raw=ld_preview_uncached_read;
    if(!raw||!out||!n)return 0;
    uintptr_t base=address&~(uintptr_t)(LD_PREVIEW_READ_BLOCK-1u);
    size_t off=(size_t)(address-base);
    if(address<4096u||n>LD_PREVIEW_READ_BLOCK-off){++ld_preview_read_stats.raw_reads;return raw(address,out,n);}
    uintptr_t page=base/LD_PREVIEW_READ_BLOCK;
    struct ld_preview_read_block *slot=&ld_preview_read_blocks[(page^(page>>7)^(page>>16))&(LD_PREVIEW_READ_SLOTS-1u)];
    if(!slot->state||slot->base!=base){
        slot->base=base;
        if(ld_preview_prefetch_block(base,slot->bytes))slot->state=1u;
        else {
            ++ld_preview_read_stats.raw_reads;
            slot->state=raw(base,slot->bytes,sizeof slot->bytes)?1u:2u;
        }
    }
    if(slot->state==1){++ld_preview_read_stats.block_hits;memcpy(out,slot->bytes+off,n);return 1;}
    ++ld_preview_read_stats.raw_reads;return raw(address,out,n);
}
#endif
