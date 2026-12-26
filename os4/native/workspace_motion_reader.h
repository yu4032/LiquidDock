#ifndef LD_WORKSPACE_MOTION_READER_H
#define LD_WORKSPACE_MOTION_READER_H
#include "preview_source.h"
#include "ws_glass_motion.h"
/* Known normal phase is independent of the folder preview feature and
 * current mode latches. Exact 1383 controller's live cached Rx is required. */
static inline uintptr_t ld_workspace_motion_static(const struct ld_preview_heap*h,uintptr_t fields,unsigned off){
    uintptr_t value=0;
    return fields&&h->read(fields+off,&value,8)&&(value&1u)&&value!=h->null_obj&&
       (value&~(uintptr_t)UINT32_MAX)==h->base&&ld_preview_source_cid(h,value)?value:0;
}
static inline uintptr_t ld_workspace_motion_controller(const struct ld_preview_heap*h,uintptr_t fields){
    return ld_workspace_motion_static(h,fields,0x3200);
}
static inline int ld_workspace_motion_normal_mode(const struct ld_preview_heap*h,uintptr_t fields,uintptr_t ws){
    uintptr_t laptop=ld_workspace_motion_static(h,fields,0x4ca0);
    if(!laptop||ld_preview_source_ref(h,ws,0x2f)!=laptop)return 0;
    uintptr_t rx=ld_preview_source_ref(h,laptop,0x2b);
    uint32_t raw=0;
    return rx&&h->read(rx+0x13,&raw,4)&&raw==(uint32_t)(h->null_obj+48);
}
static inline int ld_workspace_motion_boxed_double(const struct ld_preview_heap*h,uintptr_t p,double*out){
    return ld_preview_source_cid(h,p)==0x3eu&&h->read(p+7,out,8)&&isfinite(*out);
}
static inline int ld_workspace_motion_read(const struct ld_preview_heap*h,uintptr_t fields){
    uintptr_t ws=ld_workspace_motion_controller(h,fields),arr=0;
    if(!ws||!ld_workspace_motion_normal_mode(h,fields,ws))return -1;
    uintptr_t ctrl=ld_preview_source_ref(h,ws,0x2b);
    struct ld_preview_array_probe probe={0};unsigned n=0;
    if(!ld_preview_source_array(h,ld_preview_source_ref(h,ctrl,0x3b),&arr,&n,&probe)||n!=1)return -1;
    uintptr_t pos=ld_preview_source_ref(h,arr,0xf),notifier=ld_preview_source_ref(h,pos,0x63);
    uint32_t raw=0;
    if(ld_preview_source_cid(h,pos)!=0x1af1u||ld_preview_source_cid(h,notifier)!=0x1afeu||
       !h->read(notifier+0x27,&raw,4))return -1;
    int scrolling=raw==(uint32_t)(h->null_obj+32);
    if(!scrolling&&raw!=(uint32_t)(h->null_obj+48))return -1;
    double pixels,viewport,fraction,min,max;
    if(!ld_workspace_motion_boxed_double(h,ld_preview_source_ref(h,pos,0x3f),&pixels)||
       !ld_workspace_motion_boxed_double(h,ld_preview_source_ref(h,pos,0x43),&viewport)||
       !h->read(pos+0x87,&fraction,8)||!isfinite(fraction)||fraction<=0.||viewport<=0.||
       !ld_workspace_motion_boxed_double(h,ld_preview_source_ref(h,pos,0x2f),&min)||
       !ld_workspace_motion_boxed_double(h,ld_preview_source_ref(h,pos,0x33),&max)||max<min)return -1;
    if(!scrolling)return 0;
    if(pixels<min-.05||pixels>max+.05)return 1;
    return ld_ws_glass_page_moving(pixels,viewport,fraction);
}
#endif
