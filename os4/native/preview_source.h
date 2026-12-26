#ifndef LD_PREVIEW_SOURCE_H
#define LD_PREVIEW_SOURCE_H
/* Read the exact 1383 FolderPreviewIconItem array, produced by
 * runLoadAction and consumed by FolderPreviewContainer. No Dart refs retained. */
#include "preview_lattice.h"
typedef int (*ld_preview_read_fn)(uintptr_t,void*,size_t);
/* Snapshot ABI for exact uploaded 1383, not older Dart VM IDs.
 * Mutable Array at 1faef54 stores tag 0x5a01c|size; GrowableList
 * at 1fade88 stores 0x5c21c and receives this Array at +0xf. */
#define LD_PREVIEW_1383_ARRAY_CID 0x5au
#define LD_PREVIEW_1383_GROWABLE_CID 0x5cu
enum ld_preview_parse_stage {
    LD_PREVIEW_PARSE_MODEL=1,LD_PREVIEW_PARSE_STRATEGY,LD_PREVIEW_PARSE_LIVE_LIST,
    LD_PREVIEW_PARSE_COPY_LIST,LD_PREVIEW_PARSE_LENGTH,LD_PREVIEW_PARSE_GEO_LIST,
    LD_PREVIEW_PARSE_GEO_LENGTH,LD_PREVIEW_PARSE_COPY_ITEM,LD_PREVIEW_PARSE_GEO_ITEM,
    LD_PREVIEW_PARSE_DONE
};
struct ld_preview_array_probe { unsigned cid,backing_cid;uint32_t length,capacity; };
struct ld_preview_parse_probe {
    enum ld_preview_parse_stage stage;
    struct ld_preview_array_probe live,copy,geo;
    unsigned index,geo_cid;
};
struct ld_preview_heap {
    uintptr_t base,null_obj;
    ld_preview_read_fn read;
    unsigned id_off,type_off,sx_off,sy_off;
};
static inline uintptr_t ld_preview_source_decode(const struct ld_preview_heap *h,uint32_t r) {
    return (r&1u)&&r!=(uint32_t)h->null_obj ? h->base+r:0;
}
static inline uintptr_t ld_preview_source_ref(const struct ld_preview_heap *h,uintptr_t p,unsigned off) {
    uint32_t r=0;
    return (p&1u)&&p!=h->null_obj&&h->read(p+off,&r,4)?ld_preview_source_decode(h,r):0;
}
static inline unsigned ld_preview_source_cid(const struct ld_preview_heap *h,uintptr_t p) {
    uint32_t t=0;return (p&1u)&&h->read(p-1u,&t,4)?(t>>12)&0xfffffu:0;
}
static inline int ld_preview_source_array(const struct ld_preview_heap *h,uintptr_t list,uintptr_t *a,unsigned *n,
                                            struct ld_preview_array_probe *p) {
    uint32_t len=0,cap=0;
    unsigned cid=ld_preview_source_cid(h,list);
    p->cid=cid;
    if(!list || !h->read(list+0xb,&len,4))return 0;
    p->length=len;
    if((len&1u)||len>64u)return 0;
    *n=len>>1;*a=list;
    if(cid==LD_PREVIEW_1383_GROWABLE_CID){
        *a=ld_preview_source_ref(h,list,0xf);
        p->backing_cid=ld_preview_source_cid(h,*a);
        if(p->backing_cid!=LD_PREVIEW_1383_ARRAY_CID||!h->read(*a+0xb,&cap,4))return 0;
        p->capacity=cap;
        if((cap&1u)||cap<len||cap>1024)return 0;
        return 1;
    }
    return cid==LD_PREVIEW_1383_ARRAY_CID;
}
/* Return a complete current-page snapshot. The runLoadAction list contains
 * model refs even when fallback rendering occurs; blanks/non-item entries
 * and nonordinary types are never promoted to occupied slots.
 * mini aggregate geometries are excluded in the encoder using all rects. */
static inline int ld_preview_source_page_checked(const struct ld_preview_heap *h,uintptr_t ctrl,
                                         uintptr_t actual_list,struct ld_preview_view *v,
                                         struct ld_preview_parse_probe *probe) {
    memset(v,0,sizeof *v);memset(probe,0,sizeof *probe);int64_t sx=0,sy=0;
    probe->stage=LD_PREVIEW_PARSE_MODEL;
    uintptr_t model=ld_preview_source_ref(h,ctrl,0x83);
    if(!model || !h->read(model+h->id_off,&v->id,8)||v->id<=0||
       !h->read(model+h->sx_off,&sx,8)||!h->read(model+h->sy_off,&sy,8)||!ld_preview_large_span(sx,sy))return 0;
    probe->stage=LD_PREVIEW_PARSE_STRATEGY;
    uintptr_t strat=ld_preview_source_ref(h,ctrl,0x1a3);
    if(!strat || !h->read(strat+0xf,&v->fw,8)||!h->read(strat+0x17,&v->fh,8)||
       !h->read(strat+0x37,&v->ph,8)||!h->read(strat+0x2f,&v->pv,8)||
       !isfinite(v->fw)||!isfinite(v->fh)||!isfinite(v->ph)||!isfinite(v->pv)||
       v->fw<10||v->fh<10||v->fw>2048||v->fh>2048||fabs(v->ph)>2048||fabs(v->pv)>2048)return 0;
    uintptr_t rx=ld_preview_source_ref(h,ctrl,0x163),live=ld_preview_source_ref(h,rx,0xf);
    uintptr_t live_arr=0,active=0,geo=0;unsigned live_count=0,gcount=0;
    probe->stage=LD_PREVIEW_PARSE_LIVE_LIST;
    if(!ld_preview_source_array(h,live,&live_arr,&live_count,&probe->live))return 0;
    if(!actual_list)actual_list=live;
    probe->stage=LD_PREVIEW_PARSE_COPY_LIST;
    if(!ld_preview_source_array(h,actual_list,&active,&v->count,&probe->copy))return 0;
    probe->stage=LD_PREVIEW_PARSE_LENGTH;
    if(v->count!=live_count)return 0;
    probe->stage=LD_PREVIEW_PARSE_GEO_LIST;
    if(!ld_preview_source_array(h,ld_preview_source_ref(h,strat,0x4b),&geo,&gcount,&probe->geo))return 0;
    probe->stage=LD_PREVIEW_PARSE_GEO_LENGTH;
    if(v->count>gcount)return 0;
    for(unsigned i=0;i<v->count;i++){
        probe->index=i;probe->stage=LD_PREVIEW_PARSE_COPY_ITEM;
        uintptr_t e=ld_preview_source_ref(h,active,0xf+4*i),le=ld_preview_source_ref(h,live_arr,0xf+4*i);
        /* toList copies references, not model values. This check binds exact
         * actually-built children to the current published controller list. */
        if(e!=le)return 0;
        uintptr_t g=ld_preview_source_ref(h,geo,0xf+4*i);
        double whxy[4];
        probe->stage=LD_PREVIEW_PARSE_GEO_ITEM;probe->geo_cid=ld_preview_source_cid(h,g);
        if(probe->geo_cid!=0xa99u||!h->read(g+7,whxy,sizeof whxy)||
           !isfinite(whxy[0])||!isfinite(whxy[1])||!isfinite(whxy[2])||!isfinite(whxy[3])||
           whxy[0]<0||whxy[1]<0||whxy[0]>512||whxy[1]>512||fabs(whxy[2])>4096||fabs(whxy[3])>4096)return 0;
        v->rect[i]=(struct ld_preview_rect){whxy[2],whxy[3],whxy[0],whxy[1]};
        uint32_t bit=1u<<i;v->seen|=bit;
        if(ld_preview_source_cid(h,e)!=0xa9eu)continue;
        int64_t t=-1,mt=-1,isx=-1,isy=-1,id=-1;
        uintptr_t item=ld_preview_source_ref(h,e,0x1f);
        int have_id=item&&h->read(item+h->id_off,&id,8)&&id>0;
        if(have_id)v->item_id[i]=id;
        if(!item || ld_preview_source_cid(h,item)==0x8dau ||
           !h->read(e+0xf,&t,8)||(t!=0&&t!=1)||
           !h->read(item+h->type_off,&mt,8)||mt!=t||
           !have_id||
           !h->read(item+h->sx_off,&isx,8)||isx!=1||
           !h->read(item+h->sy_off,&isy,8)||isy!=1)continue;
        v->normal|=bit;
    }
    probe->stage=LD_PREVIEW_PARSE_DONE;
    return 1;
}
static inline int ld_preview_source_page(const struct ld_preview_heap *h,uintptr_t ctrl,
                                         uintptr_t actual_list,struct ld_preview_view *v) {
    struct ld_preview_parse_probe probe;
    return ld_preview_source_page_checked(h,ctrl,actual_list,v,&probe);
}
#endif
