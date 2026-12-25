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
struct ld_preview_read_block {
    uintptr_t base;
    unsigned state; /* 0 empty, 1 valid block, 2 exact reads only */
    unsigned char bytes[LD_PREVIEW_READ_BLOCK];
};
/* Only the thread which actually searches allocates blocks. The pthread
 * destructor frees storage if that UI thread exits; unrelated engine threads
 * do not inherit a 256 KiB static TLS allocation. */
static pthread_key_t ld_preview_read_key;
static pthread_once_t ld_preview_read_once=PTHREAD_ONCE_INIT;
static int ld_preview_read_key_valid;
static __thread struct ld_preview_read_block *ld_preview_read_blocks;
static __thread ld_preview_read_fn ld_preview_uncached_read;
struct ld_preview_read_stats { unsigned raw_reads,block_hits; };
static __thread struct ld_preview_read_stats ld_preview_read_stats;
static void ld_preview_read_make_key(void) {
    ld_preview_read_key_valid=pthread_key_create(&ld_preview_read_key,free)==0;
}
static inline int ld_preview_read_cache_begin(ld_preview_read_fn read) {
    if(!read||ld_preview_uncached_read)return 0;
    pthread_once(&ld_preview_read_once,ld_preview_read_make_key);
    if(!ld_preview_read_key_valid)return 0;
    struct ld_preview_read_block *blocks=pthread_getspecific(ld_preview_read_key);
    if(!blocks){
        blocks=calloc(LD_PREVIEW_READ_SLOTS,sizeof *blocks);
        if(!blocks)return 0;
        if(pthread_setspecific(ld_preview_read_key,blocks)){free(blocks);return 0;}
    }
    ld_preview_read_blocks=blocks;ld_preview_read_stats=(struct ld_preview_read_stats){0};
    ld_preview_uncached_read=read;return 1;
}
static inline void ld_preview_read_cache_end(void) {
    ld_preview_uncached_read=NULL;
    if(ld_preview_read_blocks)memset(ld_preview_read_blocks,0,LD_PREVIEW_READ_SLOTS*sizeof *ld_preview_read_blocks);
    ld_preview_read_blocks=NULL;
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
        ++ld_preview_read_stats.raw_reads;
        slot->state=raw(base,slot->bytes,sizeof slot->bytes)?1u:2u;
    }
    if(slot->state==1){++ld_preview_read_stats.block_hits;memcpy(out,slot->bytes+off,n);return 1;}
    ++ld_preview_read_stats.raw_reads;return raw(address,out,n);
}
#endif
