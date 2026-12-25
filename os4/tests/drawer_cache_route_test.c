#include <assert.h>
#include <stdio.h>
#define LD_DRAWER_CACHE_ROUTE_HOST_TEST
#include "../native/drawer_cache_route.h"
int main(void){
    uintptr_t b=0x10000000u;
    assert(ld_drawer_cache_pre_try(b,b+0xc3e82c));
    assert(ld_drawer_cache_pre_try(b,b+0xc3e9dc));
    assert(!ld_drawer_cache_pre_try(b,b+0xc84978));
    assert(ld_drawer_cache_pre_query(b,b+0xc3eea4));
    assert(!ld_drawer_cache_pre_query(b,b+0xc45c04));
    assert(ld_drawer_cache_private_lookup(b,b+0xc84978));
    assert(!ld_drawer_cache_private_lookup(b,b+0xc3e82c));
    assert(!ld_drawer_cache_pre_query(0,0xc3eea4));
    puts("PASS drawer-only stock pre-Acquire miss and private retry caller policy");
}
