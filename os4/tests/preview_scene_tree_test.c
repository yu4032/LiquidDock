#include "preview_scene_tree.h"
#include "preview_heap_read_cache.h"
#include "preview_scene_path_cache.h"
#include <assert.h>
#include <stdio.h>
static unsigned char mem[2u*1024u*1024u];
#define BASE UINT64_C(0x100000000)
#define GDT UINT64_C(0x200000000)
#define OBJ(o) (BASE+(o)+1u)
static const struct ld_preview_visit_method methods[]={
    {0x1100,LD_PV_CHILD_3B},{0x2200,LD_PV_CHILD_ARRAY_43},
    {0x3300,LD_PV_CHILD_SPLAY_47},{0x4400,LD_PV_CHILD_43}};
static unsigned reads,batch_limit=LD_PREVIEW_PREFETCH_BATCH;
static int full_dispatch;
static int rd(uintptr_t p,void *out,size_t n){
    ++reads;
    if(full_dispatch&&p==GDT+0x7000&&n==4096){
        memset(out,0,n);for(unsigned i=1;i<=4;i++)memcpy((unsigned char*)out+(0xeefu+i)*8-0x7000,&methods[i-1].target,8);
        return 1;
    }
    if(p>=GDT+0xeef*8&&p<=GDT+(0xeef+8)*8&&n==8){
        unsigned cid=(p-GDT)/8-0xeef;uintptr_t rt=cid>=1&&cid<=4?methods[cid-1].target:0;
        memcpy(out,&rt,8);return 1;
    }
    if(p<BASE||p-BASE>sizeof mem||n>sizeof mem-(p-BASE))return 0;
    memcpy(out,mem+p-BASE,n);return 1;
}
/* Simulate one process_vm_readv scatter syscall. A short result only
 * reports the completed prefix; unfilled staging bytes must not be used. */
static unsigned rd_batch(const uintptr_t *pages,unsigned count,unsigned char *out){
    unsigned before=reads,complete=0;
    for(unsigned i=0;i<count&&i<batch_limit;i++){
        if(!rd(pages[i],out+(size_t)i*LD_PREVIEW_READ_BLOCK,LD_PREVIEW_READ_BLOCK))break;
        ++complete;
    }
    reads=before+1;return complete;
}
static void w32(uintptr_t p,uint32_t x){memcpy(mem+p-BASE,&x,4);}
static void ref(uintptr_t p,uintptr_t q){w32(p,(uint32_t)q);}
static void cid(uintptr_t p,unsigned c){w32(p-1u,c<<12);}
static struct ld_preview_tree tree(void){return (struct ld_preview_tree){
    .heap={.base=BASE,.null_obj=OBJ(32),.read=rd},.dispatch=GDT,.method=methods,.methods=4};}
struct query{uintptr_t layer,recipe;ld_preview_read_fn read;};
static int64_t match(void *opaque,uintptr_t el){
    struct query *q=opaque;uint32_t id=0;struct ld_preview_tree t=tree();
    if(q->read)t.heap.read=q->read;
    if(ld_preview_source_ref(&t.heap,el,0x93)!=q->layer||ld_preview_source_ref(&t.heap,el,0x97)!=q->recipe)return 0;
    return t.heap.read(el+0x9b,&id,4)?id:0;
}
static int64_t index_match(void *opaque,uintptr_t el,const struct ld_preview_tree_path *path,int index_only){
    struct query *q=opaque;struct ld_preview_tree t=tree();
    uintptr_t layer=ld_preview_source_ref(&t.heap,el,0x93);
    if(layer&&path)ld_preview_path_put(layer,path,0);
    if(index_only)return 0;
    int64_t id=match(q,el);
    if(id&&path)ld_preview_path_put(layer,path,1);
    return id;
}
struct workload {ld_preview_read_fn read;unsigned checks;};
static int64_t workload_match(void *opaque,uintptr_t el){
    struct workload *w=opaque;struct ld_preview_heap h={.base=BASE,.null_obj=OBJ(32),.read=w->read};
    uintptr_t widget=ld_preview_source_ref(&h,el,0x17);
    ++w->checks;
    return ld_preview_source_cid(&h,widget)==0x21ddu?47:0;
}
static void check_full_walk(void){
    const unsigned nodes=6000;const uintptr_t start=OBJ(16384);const size_t stride=256;
    memset(mem,0,sizeof mem);full_dispatch=1;
    for(unsigned i=0;i<nodes;i++){
        uintptr_t e=start+i*stride,widget=e+128;
        cid(e,1);cid(widget,0x2486);ref(e+0x17,widget);
        if(i){ref(e+7,e-stride);ref(e-stride+0x3b,e);}
    }
    struct workload w={rd,0};struct ld_preview_tree t=tree();reads=0;
    assert(!ld_preview_tree_find(&t,start,workload_match,&w)&&t.visited==nodes&&w.checks==nodes);
    unsigned vanilla=reads;w.checks=0;reads=0;t=tree();
    assert(ld_preview_read_cache_begin(rd));t.heap.read=w.read=ld_preview_read_cache_read;
    assert(!ld_preview_tree_find(&t,start,workload_match,&w)&&t.visited==nodes&&w.checks==nodes);
    struct ld_preview_read_stats stats=ld_preview_read_stats;ld_preview_read_cache_end();
    assert(reads==stats.raw_reads&&reads<vanilla/8u);
    printf("owner 6000-node miss: checked reads %u -> %u; cache hits %u\n",vanilla,reads,stats.block_hits);
    /* Record only a capped full walk, then use fresh scatter prediction. */
    w=(struct workload){ld_preview_read_cache_read,0};t=tree();reads=0;
    assert(ld_preview_read_cache_begin(rd));t.heap.read=w.read;
    ld_preview_read_cache_full_walk(rd_batch);
    assert(!ld_preview_tree_find(&t,start,workload_match,&w)&&t.visited==nodes);
    unsigned cold=ld_preview_read_stats.raw_reads;
    assert(cold==reads&&!ld_preview_read_stats.batch_reads);
    ld_preview_read_cache_end_walk(1);
    w.checks=0;t=tree();reads=0;
    assert(ld_preview_read_cache_begin(rd));t.heap.read=w.read;
    ld_preview_read_cache_full_walk(rd_batch);
    assert(!ld_preview_tree_find(&t,start,workload_match,&w)&&t.visited==nodes);
    unsigned warm=ld_preview_read_stats.raw_reads;
    assert(warm==reads&&warm<cold/3&&ld_preview_read_stats.prefetch_hits>100);
    ld_preview_read_cache_end_walk(1);
    printf("fresh scatter: full walk checked syscalls %u -> %u\n",cold,warm);
    /* Cheap path-only calls must not overwrite the last capped full trace. */
    assert(ld_preview_read_cache_begin(rd));
    uint32_t path_value=0;assert(ld_preview_read_cache_read(BASE+4096,&path_value,4));
    ld_preview_read_cache_end_walk(0);
    w.checks=0;t=tree();reads=0;
    assert(ld_preview_read_cache_begin(rd));t.heap.read=w.read;
    ld_preview_read_cache_full_walk(rd_batch);
    assert(!ld_preview_tree_find(&t,start,workload_match,&w)&&t.visited==nodes);
    assert(ld_preview_read_stats.batch_reads&&ld_preview_read_stats.prefetch_hits>100);
    ld_preview_read_cache_end_walk(1);
    /* A partial batch cannot authorize any missing suffix. */
    batch_limit=2;w.checks=0;t=tree();reads=0;
    assert(ld_preview_read_cache_begin(rd));t.heap.read=w.read;
    ld_preview_read_cache_full_walk(rd_batch);
    assert(!ld_preview_tree_find(&t,start,workload_match,&w)&&t.visited==nodes);
    assert(ld_preview_read_stats.raw_reads==reads&&reads>warm);
    ld_preview_read_cache_end_walk(1);
    batch_limit=0;w.checks=0;t=tree();reads=0;
    assert(ld_preview_read_cache_begin(rd));t.heap.read=w.read;
    ld_preview_read_cache_full_walk(rd_batch);
    assert(!ld_preview_tree_find(&t,start,workload_match,&w)&&t.visited==nodes);
    assert(!ld_preview_read_stats.prefetch_hits&&ld_preview_read_stats.batch_reads&&reads>cold);
    ld_preview_read_cache_end_walk(1);batch_limit=LD_PREVIEW_PREFETCH_BATCH;
    /* Divergence abandons prediction and still checks the actual bytes. */
    assert(ld_preview_read_cache_begin(rd));ld_preview_read_cache_full_walk(rd_batch);
    uint32_t changed=0;assert(ld_preview_read_cache_read(BASE+4096,&changed,4));
    assert(!ld_preview_read_stats.batch_reads);ld_preview_read_cache_end_walk(0);
    /* Next walk must see a newly built target, not a cached negative result. */
    cid(start+(nodes-1)*stride+128,0x21dd);
    w=(struct workload){ld_preview_read_cache_read,0};t=tree();
    assert(ld_preview_read_cache_begin(rd));t.heap.read=w.read;
    ld_preview_read_cache_full_walk(rd_batch);
    assert(ld_preview_tree_find(&t,start,workload_match,&w)==47&&t.visited==nodes);
    ld_preview_read_cache_end();
    /* Overflowing a bounded demand trace must disable its next prediction,
     * not silently publish a truncated sequence. Force identical cache
     * bucket pages to alternate past capacity. */
    uintptr_t page_a=BASE+0x1000,page_b=page_a+4096;
    uintptr_t hash=page_a/LD_PREVIEW_READ_BLOCK;
    hash=(hash^(hash>>7)^(hash>>16))&(LD_PREVIEW_READ_SLOTS-1u);
    for(;;page_b+=4096){uintptr_t k=page_b/LD_PREVIEW_READ_BLOCK;if(((k^(k>>7)^(k>>16))&(LD_PREVIEW_READ_SLOTS-1u))==hash)break;}
    assert(page_b<BASE+sizeof mem);
    assert(ld_preview_read_cache_begin(rd));ld_preview_read_cache_full_walk(NULL);
    for(unsigned i=0;i<LD_PREVIEW_PREFETCH_TRACE+1u;i++)assert(ld_preview_read_cache_read(i&1?page_a:page_b,&path_value,4));
    ld_preview_read_cache_end_walk(1);
    assert(ld_preview_read_cache_begin(rd));ld_preview_read_cache_full_walk(rd_batch);
    assert(ld_preview_read_cache_read(page_b,&path_value,4)&&!ld_preview_read_stats.batch_reads);
    ld_preview_read_cache_end();full_dispatch=0;
}
static void check_indexed_scene(void){
    /* A realistic broad tree: 30 branches / 199 levels, one native layer at
     * each leaf. A cold full-index walk can serve subsequent distinct layers
     * without traversing the 5,971-node scene again. */
    const unsigned branches=30,depth=199;const uintptr_t root=OBJ(1024),arr=OBJ(2048),first=OBJ(16384);
    const size_t stride=256;memset(mem,0,sizeof mem);full_dispatch=1;
    cid(root,2);cid(arr,0x5a);ref(root+0x43,arr);w32(arr+0xb,branches*2);
    for(unsigned branch=0;branch<branches;branch++){
        uintptr_t start=first+branch*depth*stride;ref(arr+0xf+4*branch,start);ref(start+7,root);
        for(unsigned i=0;i<depth;i++){
            uintptr_t e=start+i*stride;cid(e,1);
            if(i){ref(e+7,e-stride);ref(e-stride+0x3b,e);}
            if(i==depth-1){ref(e+0x93,OBJ(4096+branch*16));ref(e+0x97,OBJ(8192));w32(e+0x9b,branch+1);}
        }
    }
    struct query q={OBJ(4096+(branches-1)*16),OBJ(8192),NULL};struct ld_preview_tree t=tree();
    assert(ld_preview_tree_walk_indexed(&t,root,index_match,&q,1)==branches&&t.visited==1+branches*depth);
    unsigned hits=0,replayed=0;
    for(unsigned branch=0;branch<branches;branch++){
        struct ld_preview_tree_path path;q.layer=OBJ(4096+branch*16);
        if(ld_preview_path_get(q.layer,&path)!=1)continue; /* collisions are misses */
        t=tree();uintptr_t e=ld_preview_tree_replay_path(&t,root,&path);
        assert(e&&match(&q,e)==branch+1&&t.visited==depth+1);
        ++hits;replayed+=t.visited;
    }
    assert(hits>=28&&replayed==hits*(depth+1));
    printf("owner indexed scene: %u distinct layers replayed in %u nodes (cold scan=%u)\n",hits,replayed,1+branches*depth);
    full_dispatch=0;
}
int main(void){
    uintptr_t root=OBJ(256),multi=OBJ(512),arr=OBJ(768),a=OBJ(1024),b=OBJ(1280),splay=OBJ(1536),map=OBJ(1792),node=OBJ(2048),c=OBJ(2304),gone=OBJ(2560);
    uintptr_t layer1=OBJ(4096),layer2=OBJ(4224),recipe=OBJ(4352),other=OBJ(4480);
    cid(root,1);cid(multi,2);cid(arr,0x5a);cid(a,4);cid(b,4);cid(splay,3);cid(c,4);cid(gone,4);
    ref(root+0x3b,multi);ref(multi+7,root);ref(multi+0x43,arr);w32(arr+0xb,8);
    ref(arr+0xf,a);ref(arr+0x13,splay);ref(arr+0x17,b);ref(arr+0x1b,gone);
    ref(a+7,multi);ref(b+7,multi);ref(splay+7,multi);
    ref(splay+0x47,map);ref(map+0x23,node);ref(node+0x17,c);ref(c+7,splay);
    ref(a+0x93,layer1);ref(a+0x97,recipe);w32(a+0x9b,117);
    ref(b+0x93,layer2);ref(b+0x97,recipe);w32(b+0x9b,1);
    ref(c+0x93,layer2);ref(c+0x97,other);w32(c+0x9b,8);
    ref(gone+0x93,layer2);ref(gone+0x97,recipe);w32(gone+0x9b,77);
    ref(gone+7,root); /* invalid stale branch, not current child of multi */
    struct query q={layer2,recipe,NULL};struct ld_preview_tree t=tree();
    assert(ld_preview_tree_find(&t,root,match,&q)==1);
    q.layer=layer1;t=tree();assert(ld_preview_tree_find(&t,root,match,&q)==117);
    q.layer=layer2;q.recipe=other;t=tree();assert(ld_preview_tree_find(&t,root,match,&q)==8);
    q.layer=layer1;t=tree();assert(!ld_preview_tree_find(&t,root,match,&q));
    /* A recorded path is a traversal hint only: it contains child indices,
     * never an Element pointer or a cached positive/negative owner. */
    struct ld_preview_tree_path path={0};t=tree();q.layer=layer2;q.recipe=recipe;
    assert(ld_preview_tree_find_indexed(&t,root,index_match,&q)==1);
    assert(ld_preview_path_get(layer2,&path)==1&&path.depth==2);
    t=tree();uintptr_t replay=ld_preview_tree_replay_path(&t,root,&path);
    assert(replay==b&&match(&q,replay)==1&&t.visited==3);
    /* Reordering can send the old path to another valid Element; it must
     * still pass exact current layer+recipe, or ordinary DFS resolves it. */
    ref(arr+0xf,b);ref(arr+0x17,a);
    t=tree();replay=ld_preview_tree_replay_path(&t,root,&path);
    assert(replay==a&&!match(&q,replay));
    t=tree();assert(ld_preview_tree_find_indexed(&t,root,index_match,&q)==1);
    assert(ld_preview_path_get(layer2,&path)==1);
    /* A relocated/rebuilt Element at the same verified live route remains
     * discoverable without retaining any Dart object from the earlier walk. */
    uintptr_t replacement=OBJ(2816);cid(replacement,4);ref(replacement+7,multi);
    ref(replacement+0x93,layer2);ref(replacement+0x97,recipe);w32(replacement+0x9b,23);
    ref(arr+0xf,replacement);ref(b+7,root);
    t=tree();replay=ld_preview_tree_replay_path(&t,root,&path);
    assert(replay==replacement&&match(&q,replay)==23);
    ref(replacement+7,root);t=tree();replay=ld_preview_tree_replay_path(&t,root,&path);
    assert(replay!=replacement&&(!replay||!match(&q,replay)));
    ref(arr+0xf,a);ref(arr+0x17,b);ref(b+7,multi);
    /* One cold traversal opportunistically indexes each verified route.
     * Neither a cached path nor a layer hash asserts material ownership. */
    q.layer=layer2;q.recipe=recipe;t=tree();
    assert(ld_preview_tree_walk_indexed(&t,root,index_match,&q,1)==1);
    assert(t.visited>=5); /* continue indexing past the first exact target */
    assert(ld_preview_path_get(layer1,&path)==1); /* later sibling now indexed */
    q.layer=OBJ(4992);q.recipe=recipe;t=tree();
    assert(!ld_preview_tree_find_indexed(&t,root,index_match,&q));
    q.layer=layer1;q.recipe=recipe;
    assert(ld_preview_path_get(layer1,&path)==1);
    t=tree();replay=ld_preview_tree_replay_path(&t,root,&path);
    assert(replay==a&&match(&q,replay)==117);
    /* New native recipe on the retained layer uses the same navigation
     * route, but must be revalidated against the actual current recipe. */
    ref(a+0x97,other);q.recipe=other;t=tree();
    replay=ld_preview_tree_replay_path(&t,root,&path);
    assert(match(&q,replay)==117);q.recipe=recipe;assert(!match(&q,replay));
    ref(a+0x97,recipe);
    /* Hash-table collisions may evict hints, never grant an owner. */
    uintptr_t collision=layer1+8;
    while((ld_preview_path_tag(collision)&(LD_PREVIEW_PATH_CACHE_SLOTS-1))!=
          (ld_preview_path_tag(layer1)&(LD_PREVIEW_PATH_CACHE_SLOTS-1)))collision+=8;
    ld_preview_path_put(collision,&path,1);assert(ld_preview_path_get(layer1,&path)==1);
    q.layer=collision;q.recipe=recipe;t=tree();replay=ld_preview_tree_replay_path(&t,root,&path);
    assert(!match(&q,replay));ld_preview_path_forget(collision);
    /* The cache exists for one synchronous search only. It may coalesce
     * read-only heap pages, but inaccessible page reads fall back to exact
     * field reads. A new observation must see changed objects. */
    q.layer=layer2;q.recipe=recipe;
    reads=0;t=tree();assert(ld_preview_tree_find(&t,root,match,&q)==1);
    unsigned uncached=reads;
    reads=0;t=tree();assert(ld_preview_read_cache_begin(rd));
    t.heap.read=ld_preview_read_cache_read;q.read=ld_preview_read_cache_read;
    assert(ld_preview_tree_find(&t,root,match,&q)==1);
    ld_preview_read_cache_end();q.read=NULL;
    assert(reads<uncached);
    assert(ld_preview_read_cache_begin(rd));
    uint32_t val=0;assert(ld_preview_read_cache_read(b+0x9b,&val,4)&&val==1);
    ld_preview_read_cache_end();w32(b+0x9b,23);
    assert(ld_preview_read_cache_begin(rd));
    assert(ld_preview_read_cache_read(b+0x9b,&val,4)&&val==23);
    assert(!ld_preview_read_cache_begin(rd)); /* nested search does not replace the live cache */
    ld_preview_read_cache_end();
    assert(!ld_preview_read_cache_read(b+0x9b,&val,4));
    /* Unknown dispatch cannot invent a child from a guessed layout. */
    cid(splay,8);q.layer=layer2;q.recipe=other;t=tree();assert(!ld_preview_tree_find(&t,root,match,&q)&&t.unsupported);
    check_full_walk();
    check_indexed_scene();
    return 0;
}
