#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "icon_paint_scale.h"

static void near(double a,double b){assert(isfinite(a)&&fabs(a-b)<1e-9);}
static void test_scale_once(void){
    near(ld_icon_paint_scale(60,60,0,1),1);
    near(ld_icon_paint_scale(60,60,6,1),1.2);
    near(ld_icon_paint_scale(60,60,-6,1),.8);
    /* Preserve each genuine animation baseline rather than replace it. */
    near(ld_icon_paint_scale(60,60,6,.8),.96);
    near(ld_icon_paint_scale(60,60,-6,1.2),.96);
    near(ld_icon_paint_scale(40,40,.1,1),1.005);
    near(ld_icon_paint_scale(100,100,40,1),1.8);
    near(ld_icon_paint_scale(100,100,-40,1),.2);
    /* Recomputed from native inputs on rebuild, never from prior output. */
    for(unsigned i=0;i<8;++i)near(ld_icon_paint_scale(60,60,6,.8),.96);
}

static void test_reject_bad_geometry(void){
    const double base=.75;
    near(ld_icon_paint_scale(0,60,6,base),base);
    near(ld_icon_paint_scale(60,-1,6,base),base);
    near(ld_icon_paint_scale(NAN,60,6,base),base);
    near(ld_icon_paint_scale(60,INFINITY,6,base),base);
    near(ld_icon_paint_scale(60,48,6,base),base);
    near(ld_icon_paint_scale(60,60,-30,base),base);
    near(ld_icon_paint_scale(60,60,-40,base),base);
    near(ld_icon_paint_scale(4,4,6,base),base);
    near(ld_icon_paint_scale(257,257,-6,base),base);
    near(ld_icon_paint_scale(60,60,-29.5,base),base);
    near(ld_icon_paint_scale(250,250,3.5,base),base);
    near(ld_icon_paint_scale(60,60,-27.5,1),5.0/60.0);
    near(ld_icon_paint_scale(250,250,3,1),256.0/250.0);
    near(ld_icon_paint_scale(60,60,NAN,base),base);
    near(ld_icon_paint_scale(60,60,INFINITY,base),base);
    near(ld_icon_paint_scale(60,60,6,0),0);
    assert(isnan(ld_icon_paint_scale(60,60,6,NAN)));
}

static void map_quarter_turn(unsigned q,double x,double y,double *u,double *v){
    const double m[4][4]={{1,0,0,1},{0,-1,1,0},{-1,0,0,-1},{0,1,-1,0}};
    *u=x*m[q][0]+y*m[q][1]+530;*v=x*m[q][2]+y*m[q][3]+320;
}
static void test_centered_transformed_bounds(void){
    /* Numeric invariant for a centered paint-only transform. It is not a
     * substitute for the installed hook's exact alignment/owner witness. */
    for(unsigned r=0;r<4;++r)for(int delta=-12;delta<=12;delta+=12){
        double size=60,density=2.75,base=.8,scale=ld_icon_paint_scale(size,size,delta,base);
        double cx=130,cy=110,half=size*scale*.5;
        double lo_x=INFINITY,hi_x=-INFINITY,lo_y=INFINITY,hi_y=-INFINITY;
        for(unsigned corner=0;corner<4;++corner){
            double x=cx+((corner&1)?half:-half),y=cy+((corner&2)?half:-half),u,v;
            map_quarter_turn(r,x*density,y*density,&u,&v);
            lo_x=fmin(lo_x,u);hi_x=fmax(hi_x,u);lo_y=fmin(lo_y,v);hi_y=fmax(hi_y,v);
        }
        double u,v;map_quarter_turn(r,cx*density,cy*density,&u,&v);
        near((lo_x+hi_x)*.5,u);near((lo_y+hi_y)*.5,v);
        near(hi_x-lo_x,(size+2*delta)*base*density);
        near(hi_y-lo_y,(size+2*delta)*base*density);
    }
}
int main(void){test_scale_once();test_reject_bad_geometry();test_centered_transformed_bounds();puts("icon_paint_scale_test: ok");}
