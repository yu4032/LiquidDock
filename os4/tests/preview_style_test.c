#include <assert.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include "preview_style.h"
static int closef(float a,float b){return fabsf(a-b)<.02f;}
int main(void) {
    const struct ld_preview_icon_material m={
        .radius=30,.edge=8,.highlight=1.5f,.lens=20,.reach=28,
        .front=.36f,.opposite=.25f,.outline=2,.backlit=.2f,.lx=.6f,.ly=-.8f,.continuous=1};
    struct ld_preview_icon_style a,b;
    assert(closef(ld_preview_style_reference_px(60,3,1,120,2),228));
    assert(closef(ld_preview_style_reference_px(60,3,0,120,0),180));
    assert(!ld_preview_style_reference_px(0,3,1,100,0));
    assert(ld_preview_style_make(100,200,&m,&a));
    assert(ld_preview_style_make(50,200,&m,&b));
    assert(closef(a.radius,15)&&closef(b.radius,7.5f));
    assert(closef(a.edge,4)&&closef(b.edge,2));
    assert(closef(a.lens,10)&&closef(b.lens,5));
    assert(closef(a.reach,14)&&closef(b.reach,7));
    assert(closef(ld_preview_style_outline(a.outline),1));
    assert(closef(ld_preview_style_outline(b.outline),.5f));
    assert(closef(ld_preview_style_backlit(a.outline),.2f));
    assert(closef(ld_preview_style_front(a.light),.36f));
    assert(closef(ld_preview_style_opposite(a.light),.25f));
    assert(closef(ld_preview_style_highlight(a.light),1.5f));
    assert(closef(ld_preview_style_light_coord(a.direction,0),.6f));
    assert(closef(ld_preview_style_light_coord(a.direction,1),-.8f));
    struct ld_preview_icon_material off=m;off.backlit=0;
    assert(ld_preview_style_make(50,200,&off,&b));
    assert(b.outline==0);
    assert(ld_preview_style_make(40,0,&m,&a));
    assert(ld_preview_style_make(20,0,&m,&b));
    assert(a.radius<=20&&b.radius<=10&&closef(a.radius,2*b.radius));
    assert(a.edge<=40*.035f&&b.edge<=20*.035f&&closef(a.edge,2*b.edge));
    assert(a.lens<=40*.16f+.0001f&&b.lens<=20*.16f+.0001f&&closef(a.lens,2*b.lens));
    assert(ld_preview_style_outline(a.outline)<=40*.025f+.004f);
    assert(ld_preview_style_make(40,NAN,&m,&a));
    struct ld_preview_icon_material big=m;big.radius=1e9;big.edge=1e9;big.lens=1e9;big.reach=1e9;big.outline=1e9;
    assert(ld_preview_style_make(30,100,&big,&a));
    assert(a.radius<=15&&a.edge<=30*.18f+.001f&&a.lens<=30*.16f+.001f&&a.reach<=30*.49f+.001f);
    assert(!ld_preview_style_make(NAN,200,&m,&a));
    assert(!ld_preview_style_make(4,200,&m,&a));
    assert(sizeof a==28 && offsetof(struct ld_preview_icon_style,outline)==20);
    assert((LD_PREVIEW_STYLE_CONTINUOUS&32u)==0);
    puts("PASS per-child material reference scaling, proportional fallback, packing, toggle and caps");
}
