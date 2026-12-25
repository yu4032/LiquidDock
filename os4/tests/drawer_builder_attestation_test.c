#include <stdio.h>
#include <assert.h>
#include <stdint.h>
#include <string.h>
static void ld_blog(const char *fmt,...){(void)fmt;}
#include "engine_1383_regions.h"
int main(void){
    (void)ld_hyper_engine_locate;
    static unsigned char body[0xa58];
    for(unsigned i=0;i<sizeof body;i++)body[i]=(unsigned char)(i*13u);
    struct ld_hyper_engine_info eng={0};
    eng.elf_base=(uintptr_t)body-0x7db8b4u;
    eng.text_start=(uintptr_t)body;eng.text_end=(uintptr_t)body+sizeof body;
    /* Installer records only after exact pristine verification and known hook.
     * Here synthesize the post-hook body to exercise full digest verification. */
    assert(ld_engine_1383_record_drawer_builder_hook(&eng));
    assert(g_ld_drawer_builder_hook_base==eng.elf_base);
    assert(ld_engine_region_hash_match(&eng,0x7db8b4u,sizeof body,g_ld_drawer_builder_hook_sha));
    body[0x500]^=1u; /* Later modification is not authorized by the record */
    assert(!ld_engine_region_hash_match(&eng,0x7db8b4u,sizeof body,g_ld_drawer_builder_hook_sha));
    puts("PASS shared builder post-hook digest detects subsequent modification");
}
