#ifndef LD_WS_ICON_BATCH_NATIVE_H
#define LD_WS_ICON_BATCH_NATIVE_H
/* 1383 exact native cache ABI. Uses native Acquire once to seed the native
 * pool-owned textures, then the same QueryGlassCache used by Acquire's
 * fast return. No raw texture is retained by our frame state. The producer
 * private negative rate keeps original live capture and native crop/padding
 * semantics; absent optional ID makes contained requests share that key.
 * The private key is evicted before the next producer, never while current
 * frame consumers can still draw it. */
typedef void (*ld_ws_native_query_fn)(void*,void*,void*,const void*,uint64_t,uint64_t,const void*,const void*,int);
typedef void (*ld_ws_native_remove_fn)(void*,const void*);
#ifndef LD_WS_BATCH_QUERY_FN
#define LD_WS_BATCH_QUERY_FN(base) ((ld_ws_native_query_fn)((base)+0xc8461cu))
#endif
#ifndef LD_WS_BATCH_REMOVE_FN
#define LD_WS_BATCH_REMOVE_FN(base) ((ld_ws_native_remove_fn)((base)+0xd63cd0u))
#endif
static inline void ld_ws_batch_result_release(uint8_t *r){
    for(unsigned i=0;i<3;i++){
        const unsigned offsets[]={16,48,160};uint8_t *ctrl=NULL;
        memcpy(&ctrl,r+offsets[i],8);ld_sp_release_shared(ctrl);
    }
    memset(r,0,LD_WS_BATCH_RESULT_BYTES);
}
static inline int ld_ws_batch_result_textures(const uint8_t *r){
    uintptr_t a=0,b=0;memcpy(&a,r+40,8);memcpy(&b,r+152,8);return a&&b;
}
static inline void ld_ws_batch_material(const void *filter,uint32_t out[8]){
    static const unsigned offsets[]={0x28,0x2c,0x30,0x38,0x44,0x48,0x90,0x12c};
    for(unsigned i=0;i<8;i++)memcpy(&out[i],(const uint8_t*)filter+offsets[i],4);
}
static inline int ld_ws_batch_draw_rect(struct ld_ws_batch_frame *f,void *canvas,const void *a2,struct ld_icon_clip_rect *r){
    if(!f||!canvas||f->canvas!=canvas||!a2||ld_icon_clip_ptr(canvas,0)!=(uintptr_t)f->context)return 0;
    /* Capture does not widen the draw's clip. It does require the exact
     * root pass and its physical coordinate domain. Unlike exterior shadow
     * expansion, a nonrectangular ancestor clip is not itself a rejection. */
    uintptr_t sub=0,origins=0,passes=0;unsigned ns=0,no=0,np=0;
    if(!ld_icon_clip_vector(canvas,0xf8,0x30,8,&sub,&ns)||ns!=1||
       !ld_icon_clip_vector(canvas,0x178,0x138,7,&origins,&no)||no!=0||
       !ld_icon_clip_vector(canvas,0x160,8,8,&passes,&np)||np!=1||
       !ld_icon_clip_ptr((void*)passes,0))return 0;
    uint64_t start=ld_icon_clip_u64(canvas,0x138),count=ld_icon_clip_u64(canvas,0x140);
    uintptr_t pages=ld_icon_clip_ptr(canvas,0x120),end=ld_icon_clip_ptr(canvas,0x128);
    if(pages<4096||end<pages||(end-pages)%8||!count||count>0x10000||start>0x100000||start+count>0x100000)return 0;
    uint64_t idx=start+count-1;
    if((idx>>4)>=(end-pages)/8)return 0;
    uintptr_t page=ld_icon_clip_ptr((void*)pages,(unsigned)(idx>>4)*8);
    if(page<4096)return 0;
    const uint8_t *rec=(const uint8_t*)(page+(idx&15u)*0x260u);
    float clip[4],matrix[16];
    if(rec[0x63]!=1)return 0;
    memcpy(clip,rec+0x7c,16);memcpy(matrix,rec+0x8c,64);
    struct ld_icon_clip_rect leaf;
    if(!ld_icon_bounds(matrix,clip[0],clip[1],clip[2],clip[3],&leaf))return 0;
    memcpy(r,a2,sizeof *r);
    struct ld_icon_clip_rect intersect=ld_icon_clip_intersect(*r,leaf);
    if(!ld_icon_rect_ok(*r)||!ld_icon_rect_ok(intersect)||
       ld_ws_batch_area(intersect)<.5f*ld_ws_batch_area(leaf))return 0;
    f->current_linear[0]=matrix[0]/matrix[15];
    f->current_linear[1]=matrix[1]/matrix[15];
    f->current_linear[2]=matrix[4]/matrix[15];
    f->current_linear[3]=matrix[5]/matrix[15];
    return ld_ws_batch_observe(f,*r);
}
static inline int ld_ws_batch_key_equal(const uint8_t *a,const uint8_t *b){
    /* Native equality ignores alignment padding. */
    return !memcmp(a,b,4)&&!memcmp(a+8,b+8,8)&&a[16]==b[16]&&
           !memcmp(a+20,b+20,8);
}
static inline int ld_ws_batch_transform_equal(const struct ld_ws_batch_frame *f){
    for(unsigned i=0;i<4;i++)if(!(fabsf(f->linear[i]-f->current_linear[i])<=0.0001f))return 0;
    return 1;
}
static inline int ld_ws_batch_query_hit(struct ld_ws_batch_frame *f,void *canvas,void *filter,
                                      const void *rect,void *dst){
    if(!f||!dst||!g_ld_ws_batch_engine_base)return 0;
    _Alignas(16) uint8_t result[LD_WS_BATCH_RESULT_BYTES]={0};
    int32_t old_rate=0,private_rate=LD_WS_BATCH_RATE;
    memcpy(&old_rate,(uint8_t*)filter+0x34,4);
    memcpy((uint8_t*)filter+0x34,&private_rate,4);
    LD_WS_BATCH_QUERY_FN(g_ld_ws_batch_engine_base)(
        result,filter,(void*)f->context,rect,0,0,f->key,(uint8_t*)canvas+1424u,0);
    memcpy((uint8_t*)filter+0x34,&old_rate,4);
    struct ld_icon_clip_rect actual;memcpy(&actual,result+24,sizeof actual);
    if(result[0]!=1||!ld_ws_batch_result_textures(result)||
       !ld_ws_batch_key_equal(result+88,f->key)||!ld_icon_rect_equal(actual,f->captured,.75f)){
        ld_ws_batch_result_release(result);return 0;
    }
    /* Acquire's cache-hit branch c45c04..c45e3c moves the full result and
     * releases the three previously owned control blocks. Use exactly that
     * ownership transfer; geometry/key/UV remain native-produced. */
    uint8_t *old[3];const unsigned offsets[]={16,48,160};
    for(unsigned i=0;i<3;i++)memcpy(&old[i],(uint8_t*)dst+offsets[i],8);
    memcpy(dst,result,sizeof result);
    memset(result,0,sizeof result);
    for(unsigned i=0;i<3;i++)ld_sp_release_shared(old[i]);
    return 1;
}
static inline int ld_ws_batch_seed(struct ld_ws_batch_frame *f,void *canvas,void *filter,
        struct ld_icon_clip_rect r,void *original_result,float alpha){
    f->attempted=1;
    struct ld_icon_clip_rect plan;
    if(!ld_ws_batch_plan(f,r,&plan)||!ld_ws_batch_result_textures(original_result))return 0;
    memcpy(f->key,(const uint8_t*)original_result+88,sizeof f->key);
    int32_t stored_rate=0,private_rate=LD_WS_BATCH_RATE;
    memcpy(&stored_rate,f->key,4);
    if(stored_rate!=-1)return 0;
    memcpy(f->key,&private_rate,4);
    memset(f->key+8,0,8); /* absent native optional op ID */
    /* Only the module-owned negative-rate namespace and exact present
     * ContentContext cache are touched. No previous frame pointer is used. */
    LD_WS_BATCH_REMOVE_FN(g_ld_ws_batch_engine_base)(
        (uint8_t*)f->context+872u,f->key);
    _Alignas(16) uint8_t scratch[LD_WS_BATCH_RESULT_BYTES]={0};
    int32_t old_rate;
    memcpy(&old_rate,(uint8_t*)filter+0x34,4);
    memcpy((uint8_t*)filter+0x34,&private_rate,4);
    bool seeded=g_orig_acquire_blur(canvas,filter,&plan,NULL,NULL,scratch,0,alpha);
    memcpy((uint8_t*)filter+0x34,&old_rate,4);
    memcpy(&f->captured,scratch+24,sizeof f->captured);
    int valid=seeded&&ld_ws_batch_result_textures(scratch)&&
       ld_ws_batch_key_equal(scratch+88,f->key)&&
       ld_icon_rect_contains(f->captured,ld_ws_batch_pad(r,f->w,f->h),.75f);
    /* Cache owns and leases its textures; scratch has only shared owners. */
    ld_ws_batch_result_release(scratch);
    if(!valid){++f->rejected;return 0;}
    ld_ws_batch_material(filter,f->material);memcpy(f->linear,f->current_linear,sizeof f->linear);f->seeded=1;return 1;
}
#endif
