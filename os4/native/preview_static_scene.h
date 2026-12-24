#ifndef LD_PREVIEW_STATIC_SCENE_H
#define LD_PREVIEW_STATIC_SCENE_H
#include "preview_motion.h"
/* Freeze stationary, actual-build geometry at the same attested UI scene
 * submit as animated items. A pre-arm LayerTree must retain its own geometry
 * after the global arm changes; never substitute its newer page's lattice. */
static inline void ld_preview_scene_append_static(struct ld_preview_scene_packet *p){
    if(!p||p->count>LD_PREVIEW_MOTION_ITEMS||
       !__atomic_load_n(&g_preview_lattice_enabled,__ATOMIC_ACQUIRE))return;
    pthread_mutex_lock(&g_preview_views_lock);
    for(unsigned i=0;i<LD_PREVIEW_LATTICE_SLOTS&&p->count<LD_PREVIEW_MOTION_ITEMS;i++){
        const struct ld_preview_view *v=&g_preview_views[i];
        unsigned d=v->direction;
        if(v->id<=0||!v->generation||!v->actual_build||d<1||d>2||
           !g_preview_encoded_ok[i][d-1]||!isfinite(v->fw)||!isfinite(v->fh)||
           v->fw<10||v->fh<10||v->fw>2048||v->fh>2048||
           ld_preview_motion_is_tracked(v->id))continue;
        int represented=0;
        for(unsigned j=0;j<p->count;j++)if(p->item[j].id==v->id){represented=1;break;}
        if(represented)continue;
        struct ld_preview_motion_item *item=&p->item[p->count++];
        memset(item,0,sizeof *item);
        item->id=v->id;item->layout_generation=v->generation;item->valid=1;
        item->fw=(float)v->fw;item->fh=(float)v->fh;
        float ref=v->reference_icon_dp;
        item->reference_dp=isfinite(ref)&&ref>=5&&ref<=256?ref:0;
        item->lattice=g_preview_encoded[i][d-1];item->lattice.dims=(item->lattice.dims&0xffffu)|0xffff0000u;
        item->mini=g_preview_encoded_mini[i];
    }
    pthread_mutex_unlock(&g_preview_views_lock);
}
#endif
