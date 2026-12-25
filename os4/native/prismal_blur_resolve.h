#ifndef LD_PRISMAL_BLUR_RESOLVE_H
#define LD_PRISMAL_BLUR_RESOLVE_H
#include <stddef.h>
#include <stdint.h>

/* Base and reflection blur have the same ABI and hook policy. Only an
 * unambiguous pair is admissible; a previously resolved symbol must be one
 * of the two candidates, never an alias for the second hook. */
static inline int ld_prismal_blur_pair(uintptr_t pair[2],const uintptr_t *hits,size_t count){
    if(pair[0]&&pair[1])return pair[0]!=pair[1];
    if(!hits||count!=2||!hits[0]||!hits[1]||hits[0]==hits[1])return 0;
    if(pair[0]||pair[1]){
        unsigned known=pair[0]?0u:1u;
        uintptr_t k=pair[known];
        if(k!=hits[0]&&k!=hits[1])return 0;
        pair[1u-known]=k==hits[0]?hits[1]:hits[0];
    }else{
        pair[0]=hits[0];pair[1]=hits[1];
    }
    return 1;
}
#endif
