#ifndef LD_ENGINE_REGION_ATTESTATION_H
#define LD_ENGINE_REGION_ATTESTATION_H
#include "hyper_engine_resolver.h"
#include "sha256_region.h"
#include "bootlog.h"
struct ld_engine_region {
    const char *name;
    uintptr_t va;
    size_t length;
    const char *sha256;
    unsigned features;
};
static inline int ld_engine_region_hash_match(const struct ld_hyper_engine_info *eng,
        uintptr_t va,size_t len,const char *expected) {
    if(!eng||!expected||strlen(expected)!=64u||!len||va>UINTPTR_MAX-eng->elf_base)return 0;
    uintptr_t p=eng->elf_base+va;
    if(p<eng->text_start||p>=eng->text_end||len>eng->text_end-p) return 0;
    struct ld_sha256 sha;
    unsigned char digest[32];
    static const char hex[]="0123456789abcdef";
    ld_sha256_init(&sha);ld_sha256_update(&sha,(const void*)p,len);ld_sha256_final(&sha,digest);
    for(unsigned i=0;i<32;i++)
        if(expected[i*2]!=hex[digest[i]>>4]||expected[i*2+1]!=hex[digest[i]&15]) return 0;
    return expected[64]==0;
}
static inline int ld_engine_regions_match(const struct ld_hyper_engine_info *eng,
        const struct ld_engine_region *regions,size_t count,unsigned feature,const char *name){
    unsigned seen=0;
    for(size_t i=0;i<count;i++){
        const struct ld_engine_region *r=&regions[i];
        if(!(r->features&feature))continue;
        ++seen;
        if(!ld_engine_region_hash_match(eng,r->va,r->length,r->sha256)){
            ld_blog("%s skipped: %s ABI mismatch (+0x%lx)",name,r->name,(unsigned long)r->va);
            return 0;
        }
    }
    return seen!=0;
}
#endif
