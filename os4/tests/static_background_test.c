#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../native/static_background_policy.h"
int main(void) {
    /* Only a positively witnessed ordinary desktop root and matching owner
     * can select the native wallpaper source. Unknown/editor/nested roots
     * are intentionally kept live. */
    assert(ld_static_bg_select(1, 1, 1, LD_GLASS_SCOPE_ICON, 1, 0));
    assert(ld_static_bg_select(1, 1, 1, LD_GLASS_SCOPE_WIDGET, 0, 0));
    assert(ld_static_bg_select(1, 1, 1, LD_GLASS_SCOPE_LARGE_FOLDER, 0, 1));
    assert(!ld_static_bg_select(0, 1, 1, LD_GLASS_SCOPE_ICON, 1, 0));
    assert(!ld_static_bg_select(1, 0, 1, LD_GLASS_SCOPE_ICON, 1, 0));
    assert(!ld_static_bg_select(1, 1, 0, LD_GLASS_SCOPE_ICON, 1, 0));
    assert(!ld_static_bg_select(1, 1, 1, LD_GLASS_SCOPE_GLOBAL, 0, 0));
    assert(!ld_static_bg_select(1, 1, 1, LD_GLASS_SCOPE_DOCK, 1, 1));
    assert(!ld_static_bg_select(1, 1, 1, LD_GLASS_SCOPE_POPUP, 1, 1));
    assert(!ld_static_bg_select(1, 1, 1, LD_GLASS_SCOPE_RECENTS, 1, 1));
    assert(!ld_static_bg_select(1, 1, 1, LD_GLASS_SCOPE_ICON, 0, 0));
    assert(!ld_static_bg_select(1, 1, 1, LD_GLASS_SCOPE_LARGE_FOLDER, 0, 0));
    int32_t rate=-1;
    struct ld_static_bg_tx tx={0};
    assert(ld_static_bg_set_rate(&tx,&rate,0)&&rate==0);
    assert(ld_static_bg_set_rate(&tx,&rate,0)&&rate==0);
    int32_t another=-1;
    assert(!ld_static_bg_set_rate(&tx,&another,0)&&another==-1);
    ld_static_bg_restore(&tx);
    assert(rate==-1&&!tx.rate);
    assert(ld_static_bg_set_rate(&tx,&rate,0)&&rate==0);
    ld_static_bg_restore(&tx);
    assert(rate==-1);
    assert(ld_static_bg_rate_mismatch(0,-1));
    assert(ld_static_bg_rate_mismatch(-1,0));
    assert(!ld_static_bg_rate_mismatch(-1,-1));
    assert(!ld_static_bg_rate_mismatch(0,0));
    assert(!ld_static_bg_rate_mismatch(-1,-2));
    assert(ld_static_bg_rate_mismatch(0,-2));
    assert(ld_static_bg_rate_mismatch(0,1));
    puts("static background policy tests passed");
}
