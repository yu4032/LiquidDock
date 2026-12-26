#include <assert.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include "preview_style.h"
static int closef(float a,float b){return fabsf(a-b)<.02f;}
int main(void) {
    const struct ld_preview_icon_material m={
        .radius=30,.edge=8,.highlight=1.5f,.lens=20,.reach=28,
        .front=.36f,.opposite=.25f,.outline=2,.backlit=.2f,.lx=.6f,.ly=-.8f,.continuous=1,
        .shadow_radius=12,.shadow_offset=-6,.shadow_follow=.5f,.shadow_rgba={.2f,.4f,.6f,.8f}};
    struct ld_preview_icon_style a,b;
    assert(closef(ld_preview_style_reference_px(60,3,1,120,2),228));
    assert(closef(ld_preview_style_reference_px(60,3,0,120,0),180));
    assert(closef(ld_preview_style_reference_px(60,3,0,100,-40),180));
    assert(closef(ld_preview_style_reference_px(60,3,0,100,-6),144));
    assert(closef(ld_preview_style_reference_px(60,3,0,100,6),216));
    assert(!ld_preview_style_reference_px(0,3,1,100,0));
    assert(ld_preview_style_make(100,200,&m,&a));
    assert(ld_preview_style_make(50,200,&m,&b));
    assert(closef(ld_preview_style_radius(a),15)&&closef(ld_preview_style_radius(b),7.5f));
    assert(closef(ld_preview_style_edge(a),4)&&closef(ld_preview_style_edge(b),2));
    assert(closef(ld_preview_style_lens(a),10)&&closef(ld_preview_style_lens(b),5));
    assert(closef(ld_preview_style_reach(a),14)&&closef(ld_preview_style_reach(b),7));
    assert(closef(ld_preview_style_shadow_radius(a.shadow_params),6));
    assert(closef(ld_preview_style_shadow_radius(b.shadow_params),3));
    assert(closef(ld_preview_style_shadow_offset(a.shadow_params),-3));
    assert(closef(ld_preview_style_shadow_offset(b.shadow_params),-1.5f));
    assert(closef(ld_preview_style_shadow_follow(a.shadow_params),.5f));
    assert(a.shadow_rgba==0xcc996633u);
    struct ld_preview_icon_material no_shadow=m;no_shadow.shadow_radius=0;
    struct ld_preview_icon_style disabled;
    assert(ld_preview_style_make(100,200,&no_shadow,&disabled));
    assert(disabled.shadow_rgba==0 && disabled.shadow_params==0);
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
    assert(ld_preview_style_radius(a)<=20&&ld_preview_style_radius(b)<=10&&closef(ld_preview_style_radius(a),2*ld_preview_style_radius(b)));
    assert(ld_preview_style_edge(a)<=40*.035f&&ld_preview_style_edge(b)<=20*.035f&&closef(ld_preview_style_edge(a),2*ld_preview_style_edge(b)));
    assert(fabsf(ld_preview_style_lens(a)-m.lens*(40*.18f/m.reach))<=1./32+.001);
    assert(fabsf(ld_preview_style_lens(b)-m.lens*(20*.18f/m.reach))<=1./32+.001);
    assert(ld_preview_style_outline(a.outline)<=40*.025f+.004f);
    assert(ld_preview_style_make(40,NAN,&m,&a));
    struct ld_preview_icon_material big=m;big.radius=1e9;big.edge=1e9;big.lens=1e9;big.reach=1e9;big.outline=1e9;
    assert(ld_preview_style_make(30,100,&big,&a));
    assert(ld_preview_style_radius(a)<=15&&ld_preview_style_edge(a)<=30*.18f+.001f&&ld_preview_style_lens(a)<=30*.85f+.001f&&ld_preview_style_reach(a)<=30*.49f+.001f);
    /* The ordinary icon amplitude is capped at .85 of the full dimension.
     * Default-scale children must still respond to the same lens gain rather
     * than saturating at .16 long before the ordinary icon reaches its cap. */
    struct ld_preview_icon_material gain=m;
    const float ratios[]={0,.5f,1,1.3f,2,8};
    const float raw_per_gain=8*3*(1+.55f*1.3f)*2*1.15f,reference=58*3;
    float previous=-1;
    for(size_t i=0;i<sizeof ratios/sizeof *ratios;i++) {
        gain.lens=raw_per_gain*ratios[i];
        assert(ld_preview_style_make(80,reference,&gain,&a));
        assert(ld_preview_style_make(40,reference,&gain,&b));
        float expected=fminf(gain.lens*80/reference,80*.85f);
        float main=ld_preview_style_lens(a),mini=ld_preview_style_lens(b);
        assert(fabsf(main-expected)<=1./32+.001);
        assert(fabsf(mini-main*.5f)<=1./16+.001);
        if(i<=4) assert(main>previous); else assert(main==previous);
        previous=main;
    }
    assert(!ld_preview_style_make(NAN,200,&m,&a));
    assert(!ld_preview_style_make(4,200,&m,&a));
    assert(sizeof a==28 && offsetof(struct ld_preview_icon_style,outline)==20);
    assert((LD_PREVIEW_STYLE_CONTINUOUS&32u)==0);
    puts("PASS per-child material reference scaling, proportional fallback, packing, toggle and caps");
}
