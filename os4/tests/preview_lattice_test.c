#include "preview_lattice.h"
#include <assert.h>
int main(void) {
    assert(ld_preview_direction_result(0x1001,0x1021)==2);
    assert(ld_preview_direction_result(0x1001,0x1031)==1);
    assert(ld_preview_direction_result(0x1001,0x1001)==0);
    struct ld_preview_view v={.id=1,.fw=400,.fh=180,.ph=26,.pv=27,.count=6,.seen=63,.normal=63};
    v.rect[0]=(struct ld_preview_rect){36,37,50,50};
    v.rect[1]=(struct ld_preview_rect){116,37,50,50};
    v.rect[2]=(struct ld_preview_rect){196,37,50,50};
    v.rect[3]=(struct ld_preview_rect){36,117,50,50};
    v.rect[4]=(struct ld_preview_rect){196,117,50,50};
    v.rect[5]=(struct ld_preview_rect){290,120,20,20};
    struct ld_preview_lattice l;
    assert(ld_preview_encode(&v,1,400,180,&l) && l.dims==0x203 && l.mask==0x2f);
    assert(ld_preview_encode(&v,2,400,180,&l) && l.mask==0x2f);
    assert(!ld_preview_encode(&v,0,400,180,&l));
    assert(!ld_preview_encode(&v,1,401,180,&l));
    v.seen=31;
    assert(!ld_preview_encode(&v,1,400,180,&l));
    v.seen=63;
    v.rect[2].x=193;
    assert(!ld_preview_encode(&v,1,400,180,&l));
    __atomic_store_n(&g_preview_lattice_enabled,1,__ATOMIC_RELEASE);
    g_preview_views[ld_preview_slot(1)]=v;
    ld_preview_lattice_reset(1);
    assert(!ld_preview_lattice_get(1,400,180,&l));
}
