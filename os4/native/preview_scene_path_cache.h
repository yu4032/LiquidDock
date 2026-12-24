#ifndef LD_PREVIEW_SCENE_PATH_CACHE_H
#define LD_PREVIEW_SCENE_PATH_CACHE_H
/* Non-authoritative navigation hints only. A hashed layer address selects a
 * child-ordinal route, not an Element, material, positive or negative owner.
 * Every replay starts at the current root and uses the original exact owner
 * matcher. Pointer reuse, relocation, reorder and hash collisions are safe
 * misses, never evidence. No Dart object pointers survive the invocation. */
#include "preview_scene_tree.h"
#define LD_PREVIEW_PATH_CACHE_SLOTS 64u
#define LD_PREVIEW_PATH_CACHE_WAYS 4u
struct ld_preview_path_entry {uint64_t tag,age;struct ld_preview_tree_path path;};
static __thread struct ld_preview_path_entry ld_preview_scene_paths[LD_PREVIEW_PATH_CACHE_SLOTS][LD_PREVIEW_PATH_CACHE_WAYS];
static __thread uint64_t ld_preview_path_age;
static __thread struct ld_preview_path_entry ld_preview_scene_recent_path;
static inline uint64_t ld_preview_path_tag(uintptr_t layer){
    if(!layer)return 0;
    uint64_t x=(uint64_t)layer;
    x^=x>>33;x*=UINT64_C(0xff51afd7ed558ccd);x^=x>>33;x*=UINT64_C(0xc4ceb9fe1a85ec53);x^=x>>33;
    return x?x:1u;
}
static inline int ld_preview_path_get(uintptr_t layer,struct ld_preview_tree_path *out) {
    uint64_t tag=ld_preview_path_tag(layer);if(!tag||!out)return 0;
    struct ld_preview_path_entry *bucket=ld_preview_scene_paths[tag&(LD_PREVIEW_PATH_CACHE_SLOTS-1u)];
    for(unsigned i=0;i<LD_PREVIEW_PATH_CACHE_WAYS;i++)if(bucket[i].tag==tag){*out=bucket[i].path;return 1;}
    /* Newly allocated/moved layer at the same route: one bounded speculative
     * replay, always checked exactly, never a series of unrelated guesses. */
    if(ld_preview_scene_recent_path.tag){*out=ld_preview_scene_recent_path.path;return 2;}
    return 0;
}
static inline void ld_preview_path_put(uintptr_t layer,const struct ld_preview_tree_path *path,int recent) {
    uint64_t tag=ld_preview_path_tag(layer);
    if(!tag||!path||path->depth>LD_PREVIEW_PATH_MAX)return;
    struct ld_preview_path_entry *bucket=ld_preview_scene_paths[tag&(LD_PREVIEW_PATH_CACHE_SLOTS-1u)];
    unsigned chosen=0;
    for(unsigned i=0;i<LD_PREVIEW_PATH_CACHE_WAYS;i++){
        if(bucket[i].tag==tag){chosen=i;break;}
        if(!bucket[i].tag||(bucket[chosen].tag&&bucket[i].age<bucket[chosen].age))chosen=i;
    }
    struct ld_preview_path_entry entry={tag,++ld_preview_path_age,*path};
    bucket[chosen]=entry;
    if(recent)ld_preview_scene_recent_path=entry;
}
static inline void ld_preview_path_forget(uintptr_t layer) {
    uint64_t tag=ld_preview_path_tag(layer);if(!tag)return;
    struct ld_preview_path_entry *bucket=ld_preview_scene_paths[tag&(LD_PREVIEW_PATH_CACHE_SLOTS-1u)];
    for(unsigned i=0;i<LD_PREVIEW_PATH_CACHE_WAYS;i++)if(bucket[i].tag==tag)bucket[i].tag=0;
    if(ld_preview_scene_recent_path.tag==tag)ld_preview_scene_recent_path.tag=0;
}
#endif
