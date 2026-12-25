#include <assert.h>
#include <stdio.h>
#include "../native/glass_sampling_policy.h"
int main(void){
    assert(ld_glass_effective_scope(LD_GLASS_SCOPE_WIDGET,1)==LD_GLASS_SCOPE_ICON);
    assert(ld_glass_effective_scope(LD_GLASS_SCOPE_GLOBAL,1)==LD_GLASS_SCOPE_ICON);
    assert(ld_glass_effective_scope(LD_GLASS_SCOPE_WIDGET,0)==LD_GLASS_SCOPE_WIDGET);
    assert(ld_glass_effective_scope(LD_GLASS_SCOPE_GLOBAL,0)==LD_GLASS_SCOPE_GLOBAL);
    assert(ld_glass_effective_scope(LD_GLASS_SCOPE_ICON,0)==LD_GLASS_SCOPE_ICON);
    const int other[]={LD_GLASS_SCOPE_DOCK,LD_GLASS_SCOPE_LARGE_FOLDER,LD_GLASS_SCOPE_POPUP,LD_GLASS_SCOPE_RECENTS};
    for(unsigned i=0;i<sizeof(other)/sizeof(other[0]);i++)
        assert(ld_glass_effective_scope(other[i],1)==other[i]);
    puts("PASS exact icon owner normalizes ONLY effective material scope");
}
