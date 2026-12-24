#include "preview_owner_table.h"
#include <assert.h>
int main(void) {
    uintptr_t a=0x1000,b=0x2128,c=a+8u;
    while(ld_preview_owner_bucket(c)!=ld_preview_owner_bucket(a))c+=8u;
    assert(ld_preview_probe_once(a));
    assert(!ld_preview_probe_once(a));
    assert(!ld_preview_probe_once(c));
    ld_preview_probe_erase(c);
    assert(!ld_preview_probe_once(a));
    ld_preview_probe_erase(a);
    assert(ld_preview_probe_once(c));
    ld_preview_probe_erase(c);
    ld_preview_owner_put(a,42);
    assert(!ld_preview_owner_get(a));
    __atomic_store_n(&ld_preview_owner_active,1,__ATOMIC_RELEASE);
    ld_preview_owner_put(a,42);
    ld_preview_owner_copy(a,b);
    assert(ld_preview_owner_get(a)==42 && ld_preview_owner_get(b)==42);
    ld_preview_owner_put(c,7);
    assert(ld_preview_owner_get(a)==42 && !ld_preview_owner_get(c));
    ld_preview_owner_put(a,0);
    ld_preview_owner_put(c,7);
    assert(ld_preview_owner_get(c)==7);
    ld_preview_owner_copy(a,b);
    assert(!ld_preview_owner_get(b));
    ld_preview_owner_put(c,71);
    assert(ld_preview_owner_get(c)==-1); /* same live key, two owners */
    ld_preview_owner_copy(c,b);
    assert(ld_preview_owner_get(b)==-1);
    ld_preview_owner_put(c,0);
    assert(!ld_preview_owner_get(c));
    assert(ld_icon_bg_owner_get(a)==0);
    ld_icon_bg_owner_mark(a,1);assert(ld_icon_bg_owner_get(a)==1);
    ld_icon_bg_owner_copy(a,b);assert(ld_icon_bg_owner_get(b)==1);
    ld_icon_bg_owner_mark(a,0);assert(ld_icon_bg_owner_get(a)==-1);
    ld_icon_bg_owner_mark(a,1);assert(ld_icon_bg_owner_get(a)==-1);
    ld_icon_bg_owner_copy(a,b);assert(ld_icon_bg_owner_get(b)==-1);
    ld_icon_bg_owner_erase(a);assert(ld_icon_bg_owner_get(a)==0);
    ld_icon_bg_owner_copy(a,b);assert(ld_icon_bg_owner_get(b)==0);
    assert(ld_icon_bg_probe_once(a));assert(!ld_icon_bg_probe_once(a));
    ld_icon_bg_owner_erase(a);assert(ld_icon_bg_probe_once(a));
    ld_icon_bg_owner_erase(a);
    return 0;
}
