#ifndef LD_WORKSPACE_MOTION_SCENE_H
#define LD_WORKSPACE_MOTION_SCENE_H
#include <stdint.h>
#include <pthread.h>
/* Separate bounded scalar transport. Consume on first matching on-screen
 * raster, erase on any submission of the same tree, never infer from time. */
#define LD_WORKSPACE_MOTION_SCENES 16u
struct ld_workspace_motion_scene {uintptr_t tree,root;int64_t view;uint64_t serial;int phase;};
static struct ld_workspace_motion_scene ld_workspace_motion_scenes[LD_WORKSPACE_MOTION_SCENES];
static pthread_mutex_t ld_workspace_motion_lock=PTHREAD_MUTEX_INITIALIZER;
static uint64_t ld_workspace_motion_serial;
static int g_workspace_motion_enabled;
static unsigned g_workspace_motion_reader_ready __attribute__((unused));
static __thread int g_workspace_motion_pending=-1,g_workspace_motion_paint=-1;
static inline void ld_workspace_motion_publish_enabled(int enabled){
    int previous=__atomic_exchange_n(&g_workspace_motion_enabled,!!enabled,__ATOMIC_ACQ_REL);
    if(previous!=!!enabled){
        pthread_mutex_lock(&ld_workspace_motion_lock);
        for(unsigned i=0;i<LD_WORKSPACE_MOTION_SCENES;i++)ld_workspace_motion_scenes[i].tree=0;
        pthread_mutex_unlock(&ld_workspace_motion_lock);
    }
}
static inline int ld_workspace_motion_enabled(void){
    return __atomic_load_n(&g_workspace_motion_enabled,__ATOMIC_ACQUIRE);
}
static inline int ld_workspace_motion_paint_phase(void){return g_workspace_motion_paint;}
static inline int ld_workspace_motion_paint_active(void){return ld_workspace_motion_paint_phase()==1;}
static inline void ld_workspace_motion_submit(uintptr_t tree,uintptr_t root,int64_t view,int exact){
    int phase=exact?g_workspace_motion_pending:-1;g_workspace_motion_pending=-1;
    if(!tree)return;
    pthread_mutex_lock(&ld_workspace_motion_lock);
    unsigned empty=LD_WORKSPACE_MOTION_SCENES,oldest=0;
    for(unsigned i=0;i<LD_WORKSPACE_MOTION_SCENES;i++){
        struct ld_workspace_motion_scene *p=&ld_workspace_motion_scenes[i];
        if(p->tree==tree)p->tree=0;
        if(!p->tree){if(empty==LD_WORKSPACE_MOTION_SCENES)empty=i;}
        else if(p->serial<ld_workspace_motion_scenes[oldest].serial)oldest=i;
    }
    if(phase>=0&&phase<=1&&root&&ld_workspace_motion_enabled()){
        if(!++ld_workspace_motion_serial)++ld_workspace_motion_serial;
        ld_workspace_motion_scenes[empty<LD_WORKSPACE_MOTION_SCENES?empty:oldest]=
            (struct ld_workspace_motion_scene){tree,root,view,ld_workspace_motion_serial,phase};
    }
    pthread_mutex_unlock(&ld_workspace_motion_lock);
}
static inline int ld_workspace_motion_consume(uintptr_t tree,uintptr_t root,int64_t view,int exact){
    if(!exact||!tree||!root)return -1;
    int phase=-1;
    pthread_mutex_lock(&ld_workspace_motion_lock);
    for(unsigned i=0;i<LD_WORKSPACE_MOTION_SCENES;i++){
        struct ld_workspace_motion_scene *p=&ld_workspace_motion_scenes[i];
        if(p->tree!=tree)continue;
        phase=p->root==root&&p->view==view?p->phase:-1;
        p->tree=0;break; /* discard mismatched or reused exact tree too */
    }
    pthread_mutex_unlock(&ld_workspace_motion_lock);return phase;
}
#endif
