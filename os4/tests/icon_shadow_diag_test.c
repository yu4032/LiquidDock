#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "icon_shadow_diag.h"
int main(void){
    struct ld_icon_shadow_diag d={0};
    char b[LD_ICON_SHADOW_DIAG_TEXT_MAX];
    uint64_t generation=0;
    ld_icon_shadow_record(&d,3,LD_ICON_SHADOW_DENIED,29,1,1);
    ld_icon_shadow_record(&d,3,LD_ICON_SHADOW_DENIED,29,1,1);
    ld_icon_shadow_record(&d,2,LD_ICON_SHADOW_FITS,0,0,1);
    ld_icon_shadow_record(&d,2,LD_ICON_SHADOW_EXPANDED,0,1,1);
    ld_icon_shadow_record(&d,2,LD_ICON_SHADOW_DENIED,50,0,1);
    ld_icon_shadow_record(&d,-1,LD_ICON_SHADOW_DENIED,999,-1,1);
    ld_icon_shadow_record(&d,2,LD_ICON_SHADOW_FITS,0,1,0); /* off -> no update */
    size_t n=ld_icon_shadow_format(&d,b,sizeof b,123,456,&generation);
    assert(n>0 && n<sizeof b && b[n]=='\0' && generation==6);
    assert(strstr(b,"pid=123") && strstr(b,"monotonic_ms=456") && strstr(b,"rotation=3 fits=0 expanded=0 rejected=2 reasons=29:2"));
    assert(strstr(b,"rotation=2 fits=1 expanded=1 rejected=1 reasons=50:1"));
    assert(strstr(b,"fits_identity=0/1/0 expanded_identity=1/0/0"));
    assert(strstr(b,"rotation=-1 fits=0 expanded=0 rejected=1 reasons=63:1"));
    assert(!ld_icon_shadow_format(&d,b,8,123,456,&generation));
    /* Each orientation and reason has an independent, bounded counter. */
    for(int rot=-1;rot<=3;rot++)for(unsigned reason=0;reason<64;reason++)
        ld_icon_shadow_record(&d,rot,LD_ICON_SHADOW_DENIED,reason,0,1);
    n=ld_icon_shadow_format(&d,b,sizeof b,123,456,&generation);
    assert(n>0 && generation==326);
    /* Burst guard permits one sample/key per interval with a finite total. */
    struct ld_icon_diag_burst s={0};
    assert(ld_icon_diag_burst_claim(&s,1,1000,200,3));
    assert(!ld_icon_diag_burst_claim(&s,1,1100,200,3));
    assert(ld_icon_diag_burst_claim(&s,1,1200,200,3));
    assert(ld_icon_diag_burst_claim(&s,0,1200,200,3));
    assert(ld_icon_diag_burst_claim(&s,1,1400,200,3));
    assert(!ld_icon_diag_burst_claim(&s,1,1600,200,3));
    puts("PASS icon shadow diagnostic rotation aggregation and bounded samples");
}
