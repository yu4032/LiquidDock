#ifndef LD_ICON_EXTERIOR_CLIP_H
#define LD_ICON_EXTERIOR_CLIP_H
/* Exact 1383 native icon leaf clip proof. The prior ancestor is authoritative;
 * the current round clip may be expanded for the glass command only, not for
 * subsequent content or sibling rendering. No pointer retained after draw. */
#include <stdint.h>
#include <string.h>
#include <math.h>
struct ld_icon_clip_rect {float l,t,r,b;};
struct ld_icon_clip_proof {struct ld_icon_clip_rect base,parent,leaf;float ox,oy,clip[4],matrix[16];};
static inline int ld_icon_rect_ok(struct ld_icon_clip_rect v){return isfinite(v.l)&&isfinite(v.t)&&isfinite(v.r)&&isfinite(v.b)&&v.r>v.l&&v.b>v.t;}
static inline int ld_icon_rect_contains(struct ld_icon_clip_rect a,struct ld_icon_clip_rect b,float eps){return ld_icon_rect_ok(a)&&ld_icon_rect_ok(b)&&b.l>=a.l-eps&&b.t>=a.t-eps&&b.r<=a.r+eps&&b.b<=a.b+eps;}
static inline int ld_icon_rect_equal(struct ld_icon_clip_rect a,struct ld_icon_clip_rect b,float eps){return ld_icon_rect_contains(a,b,eps)&&ld_icon_rect_contains(b,a,eps);}
static inline struct ld_icon_clip_rect ld_icon_clip_intersect(struct ld_icon_clip_rect a,struct ld_icon_clip_rect b){
    return (struct ld_icon_clip_rect){fmaxf(a.l,b.l),fmaxf(a.t,b.t),fminf(a.r,b.r),fminf(a.b,b.b)};
}
static inline int ld_icon_affine(const float *m){
    for(unsigned i=0;i<16;i++)if(!isfinite(m[i]))return 0;
    /* Native TransformBounds divides by W. The observed animation has
     * a positive constant W=.9999, not position-dependent perspective.
     * Limit this to near-unit W, and reject ANY x/y projective term. */
    if(m[3]!=0.0f||m[7]!=0.0f||m[15]<.99f||m[15]>1.01f)return 0;
    /* The attested Vulkan swapchain pre-rotation supplies a proper signed
     * axis permutation. Preserve axis-aligned clip bounds in every proper
     * quarter turn, but refuse reflections, arbitrary skews or perspective. */
    float a=m[0],b=m[1],c=m[4],d=m[5];
    int diagonal=(a>0&&d>0)||(a<0&&d<0);
    int swapped=(b>0&&c<0)||(b<0&&c>0);
    return (diagonal&&fabsf(b)<=1e-4f*fabsf(a)&&fabsf(c)<=1e-4f*fabsf(d)) ||
           (swapped&&fabsf(a)<=1e-4f*fabsf(b)&&fabsf(d)<=1e-4f*fabsf(c));
}
static inline int ld_icon_bounds(const float *m,float l,float t,float r,float b,struct ld_icon_clip_rect *out){
    if(!ld_icon_affine(m)||!ld_icon_rect_ok((struct ld_icon_clip_rect){l,t,r,b}))return 0;
    *out=(struct ld_icon_clip_rect){INFINITY,INFINITY,-INFINITY,-INFINITY};
    for(unsigned i=0;i<4;i++){
        float x=(i&1)?r:l,y=(i&2)?b:t;
        float px=(m[0]*x+m[4]*y+m[12])/m[15],py=(m[1]*x+m[5]*y+m[13])/m[15];
        if(!isfinite(px)||!isfinite(py))return 0;
        out->l=fminf(out->l,px);out->t=fminf(out->t,py);out->r=fmaxf(out->r,px);out->b=fmaxf(out->b,py);
    }
    return ld_icon_rect_ok(*out);
}
/* ClipGeometry subtracts the current SaveLayer origin times the homogeneous
 * row from its global matrix. Coverage remains global; frozen replay is local. */
static inline int ld_icon_clip_local_matrix(const float global[16],float ox,float oy,float local[16]){
    if(!ld_icon_affine(global)||!isfinite(ox)||!isfinite(oy))return 0;
    memcpy(local,global,64);
    for(unsigned c=0;c<4;c++){
        unsigned k=c*4u;
        local[k]=fmaf(-ox,local[k+3],local[k]);
        local[k+1]=fmaf(-oy,local[k+3],local[k+1]);
    }
    return ld_icon_affine(local);
}
static inline uint64_t ld_icon_scissor_xy(int32_t x,int32_t y){return (uint32_t)x|((uint64_t)(uint32_t)y<<32);}
static inline struct ld_icon_clip_rect ld_icon_local_rect(struct ld_icon_clip_rect r,float x,float y){return (struct ld_icon_clip_rect){r.l-x,r.t-y,r.r-x,r.b-y};}
static inline int ld_icon_clip_scissor_checked(const struct ld_icon_clip_proof *p,const float *m,float x,float y,float w,float h,float gx,float gy,float pad,int64_t pw,int64_t ph,uint64_t lt,uint64_t rb,uint64_t *new_lt,uint64_t *new_rb,int *reason){
#define LD_ICON_MATH_DENY(n) do { if(reason)*reason=(n); return 0; } while(0)
    if(reason)*reason=0;
    if(!p||!m||!new_lt||!new_rb||pw<1||ph<1||pw>32768||ph>32768||!isfinite(pad)||pad<=0||!isfinite(gx)||!isfinite(gy)||gx<8||gy<8||!isfinite(w)||!isfinite(h)||w<8||h<8||!isfinite(p->ox)||!isfinite(p->oy)||!ld_icon_affine(m))LD_ICON_MATH_DENY(40);
    struct ld_icon_clip_rect target={0,0,(float)pw,(float)ph},parent=ld_icon_local_rect(p->parent,p->ox,p->oy),leaf=ld_icon_local_rect(p->leaf,p->ox,p->oy),clip,body,expanded;
    /* Never expand a clipped-off leaf, or beyond a true parent/target. */
    /* Native SaveLayer allocates ceil(R/B) - floor(L/T), and stores
     * floor(L/T) as its origin. Validate exact rounded extent; clipping
     * ancestors remain the original unrounded coverage. */
    struct ld_icon_clip_rect base=ld_icon_local_rect(p->base,p->ox,p->oy);
    struct ld_icon_clip_rect roundbase={floorf(base.l),floorf(base.t),ceilf(base.r),ceilf(base.b)};
    if(!ld_icon_rect_ok(base)||!ld_icon_rect_equal(target,roundbase,0)||!ld_icon_rect_contains(base,parent,0)||!ld_icon_rect_contains(target,parent,0)||!ld_icon_rect_contains(parent,leaf,0)||ld_icon_rect_equal(parent,leaf,.01f)||!ld_icon_bounds(p->matrix,p->clip[0],p->clip[1],p->clip[2],p->clip[3],&clip))LD_ICON_MATH_DENY(41);
    clip=ld_icon_local_rect(clip,p->ox,p->oy);
    /* Compare the uncropped body and leaf geometry first. Their visible
     * intersections must then match the actual retained clip coverage. */
    if(!ld_icon_bounds(m,x,y,x+w,y+h,&body)||!ld_icon_rect_equal(clip,body,.75f)||
       !ld_icon_rect_equal(ld_icon_clip_intersect(clip,parent),leaf,.75f)||
       !ld_icon_rect_equal(ld_icon_clip_intersect(body,parent),leaf,.75f))LD_ICON_MATH_DENY(42);
    if(lt!=ld_icon_scissor_xy((int32_t)floorf(leaf.l),(int32_t)floorf(leaf.t))||rb!=ld_icon_scissor_xy((int32_t)ceilf(leaf.r),(int32_t)ceilf(leaf.b)))LD_ICON_MATH_DENY(43);
    /* DrawHyperMaterial supplies geometry size using the raw 3D basis
     * norms, before the homogeneous divide. Render uses that same raw
     * qscale to expand its quad; projected bounds then divide by W. */
    float sx=sqrtf(m[0]*m[0]+m[1]*m[1]+m[2]*m[2]),sy=sqrtf(m[4]*m[4]+m[5]*m[5]+m[6]*m[6]),qs=gx/w;
    if(!isfinite(sx)||!isfinite(sy)||qs<.25f||qs>8||sx<=0||sy<=0||fabsf(sx-qs)>qs*.10f||fabsf(sy*h-gy)>gy*.10f||fabsf(qs-gy/h)>qs*.10f||fabsf(m[0]*m[4]+m[1]*m[5])>sx*sy*.02f)LD_ICON_MATH_DENY(44);
    float padq=pad/qs;
    if(!ld_icon_bounds(m,x-padq,y-padq,x+w+padq,y+h+padq,&expanded))LD_ICON_MATH_DENY(45);
    /* Keep the full padded quad and its SDF; crop only at the genuine
     * ancestor/target edge, so touching an edge doesn't toggle the entire
     * shadow. Inward-round the proved parent, never drop native body pixels. */
    struct ld_icon_clip_rect pixels={floorf(expanded.l),floorf(expanded.t),ceilf(expanded.r),ceilf(expanded.b)};
    struct ld_icon_clip_rect allowed={ceilf(parent.l),ceilf(parent.t),floorf(parent.r),floorf(parent.b)};
    pixels=ld_icon_clip_intersect(ld_icon_clip_intersect(pixels,allowed),target);
    struct ld_icon_clip_rect old={(float)(int32_t)(uint32_t)lt,(float)(int32_t)(lt>>32),
                                  (float)(int32_t)(uint32_t)rb,(float)(int32_t)(rb>>32)};
    if(!ld_icon_rect_contains(parent,pixels,0)||!ld_icon_rect_contains(target,pixels,0)||
       !ld_icon_rect_contains(pixels,old,0)||ld_icon_rect_equal(pixels,old,0))LD_ICON_MATH_DENY(46);
    *new_lt=ld_icon_scissor_xy((int32_t)pixels.l,(int32_t)pixels.t);*new_rb=ld_icon_scissor_xy((int32_t)pixels.r,(int32_t)pixels.b);return 1;
}
#undef LD_ICON_MATH_DENY
static inline int ld_icon_clip_scissor(const struct ld_icon_clip_proof *p,const float *m,float x,float y,float w,float h,float gx,float gy,float pad,int64_t pw,int64_t ph,uint64_t lt,uint64_t rb,uint64_t *new_lt,uint64_t *new_rb){return ld_icon_clip_scissor_checked(p,m,x,y,w,h,gx,gy,pad,pw,ph,lt,rb,new_lt,new_rb,NULL);}
/* Verified 1x1 small folder without a tight leaf ClipRRect: admit quad
 * expansion only when the active pass scissor and target already contain
 * the full padded quad (cropped to target), so no SetScissor expansion is needed. */
static inline int ld_icon_clip_fits_current_scissor(const float *m,float x,float y,float w,float h,float gx,float gy,float pad,int64_t pw,int64_t ph,uint64_t lt,uint64_t rb){
    if(!m||pw<1||ph<1||pw>32768||ph>32768||!isfinite(pad)||pad<=0||
       !isfinite(gx)||!isfinite(gy)||gx<8||gy<8||!isfinite(w)||!isfinite(h)||w<8||h<8||
       !ld_icon_affine(m))return 0;
    float sx=sqrtf(m[0]*m[0]+m[1]*m[1]+m[2]*m[2]),sy=sqrtf(m[4]*m[4]+m[5]*m[5]+m[6]*m[6]),qs=gx/w;
    if(!isfinite(sx)||!isfinite(sy)||qs<.25f||qs>8||sx<=0||sy<=0||
       fabsf(sx-qs)>qs*.10f||fabsf(sy*h-gy)>gy*.10f||fabsf(qs-gy/h)>qs*.10f||
       fabsf(m[0]*m[4]+m[1]*m[5])>sx*sy*.02f)return 0;
    float padq=pad/qs;
    struct ld_icon_clip_rect body,expanded;
    if(!ld_icon_bounds(m,x,y,x+w,y+h,&body)||
       !ld_icon_bounds(m,x-padq,y-padq,x+w+padq,y+h+padq,&expanded))return 0;
    struct ld_icon_clip_rect target={0,0,(float)pw,(float)ph};
    struct ld_icon_clip_rect cur={(float)(int32_t)(uint32_t)lt,(float)(int32_t)(lt>>32),
                                  (float)(int32_t)(uint32_t)rb,(float)(int32_t)(rb>>32)};
    struct ld_icon_clip_rect pixels={floorf(expanded.l),floorf(expanded.t),ceilf(expanded.r),ceilf(expanded.b)};
    struct ld_icon_clip_rect clipped=ld_icon_clip_intersect(pixels,target);
    return ld_icon_rect_ok(clipped)&&ld_icon_rect_contains(target,cur,0)&&ld_icon_rect_contains(cur,clipped,0);
}
/* Small, validated vectors from the attested engine. These pointers belong to
 * live Canvas::DrawHyperMaterial, never to Dart or asynchronous state. */
static inline uintptr_t ld_icon_clip_ptr(const void *p,unsigned off){uintptr_t r;memcpy(&r,(const uint8_t*)p+off,sizeof r);return r;}
static inline uint64_t ld_icon_clip_u64(const void *p,unsigned off){uint64_t r;memcpy(&r,(const uint8_t*)p+off,sizeof r);return r;}
static inline uint32_t ld_icon_clip_u32(const void *p,unsigned off){uint32_t r;memcpy(&r,(const uint8_t*)p+off,sizeof r);return r;}
static inline int ld_icon_clip_vector(const void *p,unsigned off,unsigned stride,unsigned max,uintptr_t *begin,unsigned *count){
    uintptr_t b=ld_icon_clip_ptr(p,off),e=ld_icon_clip_ptr(p,off+8),cap=ld_icon_clip_ptr(p,off+16);
    if(!b&&!e&&!cap){*count=0;*begin=0;return 1;}
    if(b<4096||(b&7)||e<b||cap<e||(e-b)%stride||(cap-b)%stride||(e-b)/stride>max||(cap-b)/stride>4096)return 0;
    *begin=b;*count=(unsigned)((e-b)/stride);return 1;
}
static inline struct ld_icon_clip_rect ld_icon_clip_read_rect(const void *v,unsigned off){struct ld_icon_clip_rect r;memcpy(&r,(const uint8_t*)v+off,sizeof r);return r;}

/* A FillRect may generate a GPU replay under Vulkan quarter-turn. Its
 * producer is observed synchronously only inside an attested root render.
 * No retained native buffer or shape object is dereferenced by the proof. */
struct ld_icon_rect_witness_tag {
    struct ld_icon_clip_rect raw;
    uint8_t buffers[0x40], tail[0x5c];
};
/* The root bank retains the fast path. Nested FillRect witnesses are sparse
 * (the drawer viewport usually adds one). Bound the same-frame pool rather
 * than allocating per icon or keeping a large bank for every possible depth. */
#define LD_ICON_NESTED_RECT_SLOTS 32u
struct ld_icon_nested_rect_tag {
    struct ld_icon_rect_witness_tag tag;
    unsigned depth,index;
};
struct ld_icon_rect_witness_scope {
    void *canvas;
    uint64_t valid;
    struct ld_icon_rect_witness_tag tags[64];
    uint32_t nested_valid;
    unsigned nested_ready;
    struct ld_icon_nested_rect_tag nested[LD_ICON_NESTED_RECT_SLOTS];
};
static __thread struct ld_icon_rect_witness_scope *g_ld_icon_rect_witness;
static inline void ld_icon_rect_witness_prune(struct ld_icon_rect_witness_scope *s,unsigned index){
    if(s&&index<64)s->valid&=(UINT64_C(1)<<index)-1u;
}
static inline void ld_icon_rect_witness_prune_depth(struct ld_icon_rect_witness_scope *s,unsigned depth,unsigned index){
    if(!s)return;
    if(!depth)ld_icon_rect_witness_prune(s,index);
    else for(uint32_t bits=s->nested_valid;bits;bits&=bits-1u){
        unsigned i=(unsigned)__builtin_ctz(bits);uint32_t bit=UINT32_C(1)<<i;
        if(s->nested[i].depth==depth&&s->nested[i].index>=index)s->nested_valid&=~bit;
    }
}
/* Push/pop invalidate all descendants regardless of allocator/address reuse.
 * Root replay remains valid through a nested pass lifetime. */
static inline void ld_icon_rect_witness_invalidate_from(struct ld_icon_rect_witness_scope *s,unsigned depth){
    if(!s)return;
    if(!depth)s->valid=0;
    for(uint32_t bits=s->nested_valid;bits;bits&=bits-1u){
        unsigned i=(unsigned)__builtin_ctz(bits);uint32_t bit=UINT32_C(1)<<i;
        if(s->nested[i].depth>=depth)s->nested_valid&=~bit;
    }
}
static inline int ld_icon_rect_witness_fill(struct ld_icon_rect_witness_tag *t,const uint8_t *entry,struct ld_icon_clip_rect raw){
    if(!entry||!ld_icon_rect_ok(raw)||entry[0x118]!=1||ld_icon_clip_u32(entry,0xc4)!=1||
       (!ld_icon_clip_u64(entry,8)&&!ld_icon_clip_u64(entry,0x18)))return 0;
    t->raw=raw;memcpy(t->buffers,entry,sizeof t->buffers);memcpy(t->tail,entry+0xc4,sizeof t->tail);return 1;
}
static inline int ld_icon_rect_witness_record(struct ld_icon_rect_witness_scope *s,unsigned index,const uint8_t *entry,struct ld_icon_clip_rect raw){
    if(!s||!s->canvas||index>=64||!ld_icon_rect_witness_fill(&s->tags[index],entry,raw))return 0;
    s->valid|=UINT64_C(1)<<index;return 1;
}
static inline int ld_icon_rect_witness_record_depth(struct ld_icon_rect_witness_scope *s,unsigned depth,unsigned index,const uint8_t *entry,struct ld_icon_clip_rect raw){
    if(!depth)return ld_icon_rect_witness_record(s,index,entry,raw);
    if(!s||!s->canvas||!s->nested_ready||depth>=8||index>=64)return 0;
    ld_icon_rect_witness_prune_depth(s,depth,index);
    uint32_t free_bits=~s->nested_valid;
    if(!free_bits)return 0;
    unsigned i=(unsigned)__builtin_ctz(free_bits);
    if(i>=LD_ICON_NESTED_RECT_SLOTS)return 0;
    struct ld_icon_nested_rect_tag *t=&s->nested[i];
    if(!ld_icon_rect_witness_fill(&t->tag,entry,raw))return 0;
    t->depth=depth;t->index=index;s->nested_valid|=UINT32_C(1)<<i;return 1;
}
static inline int ld_icon_rect_witness_match(const void *canvas,unsigned depth,unsigned index,const uint8_t *entry,
       struct ld_icon_clip_rect previous,struct ld_icon_clip_rect *bound){
    struct ld_icon_rect_witness_scope *s=g_ld_icon_rect_witness;
    if(!s||s->canvas!=canvas||index>=64||depth>=8)return 0;
    const struct ld_icon_rect_witness_tag *t=NULL;
    if(!depth){if(s->valid&(UINT64_C(1)<<index))t=&s->tags[index];}
    else if(s->nested_ready)for(uint32_t bits=s->nested_valid;bits;bits&=bits-1u){
        unsigned i=(unsigned)__builtin_ctz(bits);
        if(s->nested[i].depth==depth&&s->nested[i].index==index){t=&s->nested[i].tag;break;}
    }
    if(!t||memcmp(t->buffers,entry,sizeof t->buffers)||memcmp(t->tail,entry+0xc4,sizeof t->tail))return 0;
    struct ld_icon_clip_rect actual=ld_icon_clip_read_rect(entry,0x108);
    struct ld_icon_clip_rect expected=ld_icon_clip_intersect(t->raw,previous);
    if(!ld_icon_rect_equal(expected,actual,.01f))return 0;
    *bound=ld_icon_clip_intersect(*bound,t->raw);
    return ld_icon_rect_ok(*bound);
}
/* Earlier subpasses retain their cumulative clip and are composited as
 * ancestors. Admit only rectangular coverage (GPU replay needs an exact FillRect witness). */
static inline int ld_icon_clip_outer(const void *canvas,unsigned depth,const void *sub,uint64_t inherited,struct ld_icon_clip_rect *last,uint64_t *height){
    uintptr_t cov=0,replay=0;unsigned nc=0,nr=0;
    if(!ld_icon_clip_vector(sub,0x18,0x20,64,&cov,&nc)||!nc||
       !ld_icon_clip_vector(sub,0,0x120,64,&replay,&nr)||nr>nc-1)return 0;
    struct ld_icon_clip_rect prev={0},bound={0};uint64_t h=inherited;
    for(unsigned i=0;i<nc;i++){
        const uint8_t *e=(const uint8_t*)(cov+0x20u*i);
        struct ld_icon_clip_rect r=ld_icon_clip_read_rect(e,0);uint64_t q=ld_icon_clip_u64(e,0x18);
        if(e[0x10]!=1||!ld_icon_rect_ok(r)||(i?(!ld_icon_rect_contains(prev,r,.01f)||h==UINT64_MAX||q!=h+1):q!=inherited))return 0;
        bound=i?ld_icon_clip_intersect(bound,r):r;
        if(!ld_icon_rect_ok(bound))return 0;
        prev=r;h=q;
    }
    unsigned at=1;
    for(unsigned i=0;i<nr;i++){
        const uint8_t *e=(const uint8_t*)(replay+0x120u*i);
        struct ld_icon_clip_rect r=ld_icon_clip_read_rect(e,0x108);
        if(e[0x118]!=1||ld_icon_clip_u32(e,0xc4)!=1||!ld_icon_rect_ok(r))return 0;
        while(at<nc&&!ld_icon_rect_equal(ld_icon_clip_read_rect((void*)(cov+at*0x20u),0),r,.75f))at++;
        if(at>=nc)return 0;
        if((ld_icon_clip_u64(e,8)||ld_icon_clip_u64(e,0x18))&&
           !ld_icon_rect_witness_match(canvas,depth,i,e,ld_icon_clip_read_rect((void*)(cov+(at-1)*0x20u),0),&bound))return 0;
        at++;
    }
    *last=bound;*height=h;return 1;
}
/* Bounded diagnostic stage codes accompany failed safety validation. */
static inline int ld_icon_clip_snapshot_depth_checked(const void *canvas,unsigned depth,struct ld_icon_clip_proof *out,int *reason){
#define LD_ICON_CLIP_DENY(n) do { if(reason)*reason=(n); return 0; } while(0)
    if(reason)*reason=0;
    if(!canvas||!out)LD_ICON_CLIP_DENY(21);
    uintptr_t sub=0,cov=0,replay=0,origins=0;unsigned ns=0,nc=0,nr=0,no=0;
    if(!depth||depth>8||!ld_icon_clip_vector(canvas,0xf8,0x30,8,&sub,&ns)||ns!=depth||
       !ld_icon_clip_vector(canvas,0x178,0x138,7,&origins,&no))LD_ICON_CLIP_DENY(22);
    memset(out,0,sizeof *out);
    /* Exact SaveLayer/Restore pushes/pops one config, subpass, and state.
     * SaveLayerState's last 16 bytes contain the physical target origin. */
    if(no+1!=ns)LD_ICON_CLIP_DENY(23);
    if(no){
        memcpy(&out->ox,(void*)(origins+0x138u*(no-1)+0x128u),8);
        if(!isfinite(out->ox)||!isfinite(out->oy))LD_ICON_CLIP_DENY(23);
    }
    uint64_t inherited=0;
    struct ld_icon_clip_rect outer={0};
    for(unsigned i=0;i+1<ns;i++){
        struct ld_icon_clip_rect last;
        if(!ld_icon_clip_outer(canvas,i,(void*)(sub+i*0x30u),inherited,&last,&inherited))LD_ICON_CLIP_DENY(37);
        outer=i?ld_icon_clip_intersect(outer,last):last;
        if(!ld_icon_rect_ok(outer))LD_ICON_CLIP_DENY(37);
    }
    sub+=(ns-1u)*0x30u;
    if(!ld_icon_clip_vector((void*)sub,0x18,0x20,64,&cov,&nc)||nc<2||
       !ld_icon_clip_vector((void*)sub,0,0x120,64,&replay,&nr)||!nr)LD_ICON_CLIP_DENY(22);
    uint64_t start=ld_icon_clip_u64(canvas,0x138),count=ld_icon_clip_u64(canvas,0x140);
    uintptr_t pages=ld_icon_clip_ptr(canvas,0x120),pages_end=ld_icon_clip_ptr(canvas,0x128);
    if(!pages||pages<4096||!count||count>0x10000||start>0x100000||start+count>0x100000)LD_ICON_CLIP_DENY(24);
    uint64_t idx=start+count-1;
    if(pages_end<pages||(pages_end-pages)%sizeof(uintptr_t)||(idx>>4)>=(pages_end-pages)/sizeof(uintptr_t))LD_ICON_CLIP_DENY(25);
    uintptr_t page=ld_icon_clip_ptr((void*)pages,(unsigned)(idx>>4)*sizeof(uintptr_t));if(page<4096)LD_ICON_CLIP_DENY(26);
    const uint8_t *rec=(const uint8_t*)(page+(idx&15u)*0x260u);
    if(rec[0x63]!=1)LD_ICON_CLIP_DENY(27);
    float radii[2];memcpy(radii,rec+0x64,8);if(!isfinite(radii[0])||!isfinite(radii[1])||(radii[0]<=.5f&&radii[1]<=.5f))LD_ICON_CLIP_DENY(28);
    memcpy(out->clip,rec+0x7c,16);memcpy(out->matrix,rec+0x8c,64);
    /* A later Canvas transform cannot change the frozen clip; the actual
     * draw entity's matrix is separately checked by the scissor proof. */
    if(!ld_icon_affine(out->matrix))LD_ICON_CLIP_DENY(29);
    struct ld_icon_clip_rect prev={0};uint64_t height=0;
    for(unsigned i=0;i<nc;i++){
        const uint8_t *entry=(const uint8_t*)(cov+i*0x20u);struct ld_icon_clip_rect r=ld_icon_clip_read_rect(entry,0);
        uint64_t h=ld_icon_clip_u64(entry,0x18);
        if(entry[0x10]!=1||!ld_icon_rect_ok(r)||(i?(!ld_icon_rect_contains(prev,r,.01f)||height==UINT64_MAX||h!=height+1):h!=inherited))LD_ICON_CLIP_DENY(31);
        if(i==0){out->base=r;out->parent=r;}
        if(i>0&&i<nc-1)out->parent=ld_icon_clip_intersect(out->parent,r);
        if(i==nc-1)out->leaf=r;
        prev=r;height=h;
    }
    if(ld_icon_rect_equal(out->parent,out->leaf,.01f)||ld_icon_clip_u64(rec,0x48)!=height||nr>nc-1)LD_ICON_CLIP_DENY(32);
    if(ns>1){
        out->parent=ld_icon_clip_intersect(out->parent,outer);
        if(!ld_icon_rect_contains(out->parent,out->leaf,0)||ld_icon_rect_equal(out->parent,out->leaf,.01f))LD_ICON_CLIP_DENY(39);
    }
    /* Earlier GPU geometry means an ancestor may be nonrectangular. Since the
     * glass pipeline ignores stencil, do not broaden those clips. */
    unsigned ancestor=1;
    for(unsigned i=0;i+1<nr;i++){
        const uint8_t *entry=(const uint8_t*)(replay+i*0x120u);
        struct ld_icon_clip_rect r=ld_icon_clip_read_rect(entry,0x108);
        if(entry[0x118]!=1||ld_icon_clip_u32(entry,0xc4)!=1||!ld_icon_rect_ok(r))LD_ICON_CLIP_DENY(33);
        while(ancestor<nc-1&&!ld_icon_rect_equal(ld_icon_clip_read_rect((void*)(cov+ancestor*0x20u),0),r,.75f))ancestor++;
        if(ancestor>=nc-1)LD_ICON_CLIP_DENY(34);
        if((ld_icon_clip_u64(entry,8)||ld_icon_clip_u64(entry,0x18))&&
           !ld_icon_rect_witness_match(canvas,ns-1,i,entry,ld_icon_clip_read_rect((void*)(cov+(ancestor-1)*0x20u),0),&out->parent))LD_ICON_CLIP_DENY(33);
        ancestor++;
    }
    const uint8_t *last=(const uint8_t*)(replay+(nr-1)*0x120u);
    if(last[0x118]!=1||ld_icon_clip_u32(last,0xc4)!=1||!ld_icon_rect_equal(ld_icon_clip_read_rect(last,0x108),out->leaf,.75f))LD_ICON_CLIP_DENY(35);
    /* ClipGeometry freezes its pass-local matrix in ReplayResult+0xc8.
     * SetLastClipRoundRect4 preserves the original global matrix in the
     * arena. Match the actual replay, not a child transform performed later.
     * Native origin removal subtracts origin * homogeneous row per column. */
    float frozen[16],expected[16];memcpy(frozen,last+0xc8,64);
    if(!ld_icon_clip_local_matrix(out->matrix,out->ox,out->oy,expected)||!ld_icon_affine(frozen))LD_ICON_CLIP_DENY(30);
    for(unsigned k=0;k<16;k++)if(!isfinite(expected[k])||fabsf(frozen[k]-expected[k])>.001f)LD_ICON_CLIP_DENY(30);
    /* Native Save (including elided SaveLayer) copies clip identity and
     * logical coverage height, but recomputes the stencil draw depth. Tie
     * the last replay to an actual inherited record, not necessarily the
     * current Save's depth. Stop immediately on any different clip. */
    uint32_t replay_depth=ld_icon_clip_u32(last,0x11c);
    for(uint64_t step=0;step<count&&step<8u;step++){
        uint64_t k=idx-step;
        if((k>>4)>=(pages_end-pages)/sizeof(uintptr_t))break;
        uintptr_t pg=ld_icon_clip_ptr((void*)pages,(unsigned)(k>>4)*sizeof(uintptr_t));if(pg<4096)break;
        const uint8_t *cand=(const uint8_t*)(pg+(k&15u)*0x260u);
        if(cand[0x63]!=1||ld_icon_clip_u64(cand,0x48)!=height||memcmp(cand+0x7c,rec+0x7c,16)||memcmp(cand+0x8c,rec+0x8c,64))break;
        if(ld_icon_clip_u32(cand,0x40)==replay_depth)return 1;
    }
    LD_ICON_CLIP_DENY(36);
}
#undef LD_ICON_CLIP_DENY
static inline int ld_icon_clip_snapshot_checked(const void *canvas,struct ld_icon_clip_proof *out,int *reason){return ld_icon_clip_snapshot_depth_checked(canvas,1,out,reason);}
static inline int ld_icon_clip_snapshot(const void *canvas,struct ld_icon_clip_proof *out){return ld_icon_clip_snapshot_checked(canvas,out,NULL);}

#endif
