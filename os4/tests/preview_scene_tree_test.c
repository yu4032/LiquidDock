#include "preview_scene_tree.h"
#include <assert.h>
static unsigned char mem[16384];
#define BASE UINT64_C(0x100000000)
#define GDT UINT64_C(0x200000000)
#define OBJ(o) (BASE+(o)+1u)
static const struct ld_preview_visit_method methods[]={
    {0x1100,LD_PV_CHILD_3B},{0x2200,LD_PV_CHILD_ARRAY_43},
    {0x3300,LD_PV_CHILD_SPLAY_47},{0x4400,LD_PV_CHILD_43}};
static int rd(uintptr_t p,void *out,size_t n){
    if(p>=GDT+0xeef*8&&p<=GDT+(0xeef+8)*8&&n==8){
        unsigned cid=(p-GDT)/8-0xeef;uintptr_t rt=cid>=1&&cid<=4?methods[cid-1].target:0;
        memcpy(out,&rt,8);return 1;
    }
    if(p<BASE||p-BASE>sizeof mem||n>sizeof mem-(p-BASE))return 0;
    memcpy(out,mem+p-BASE,n);return 1;
}
static void w32(uintptr_t p,uint32_t x){memcpy(mem+p-BASE,&x,4);}
static void ref(uintptr_t p,uintptr_t q){w32(p,(uint32_t)q);}
static void cid(uintptr_t p,unsigned c){w32(p-1u,c<<12);}
static struct ld_preview_tree tree(void){return (struct ld_preview_tree){
    .heap={.base=BASE,.null_obj=OBJ(32),.read=rd},.dispatch=GDT,.method=methods,.methods=4};}
struct query{uintptr_t layer,recipe;};
static int64_t match(void *opaque,uintptr_t el){
    struct query *q=opaque;uint32_t id=0;struct ld_preview_tree t=tree();
    if(ld_preview_source_ref(&t.heap,el,0x93)!=q->layer||ld_preview_source_ref(&t.heap,el,0x97)!=q->recipe)return 0;
    return rd(el+0x9b,&id,4)?id:0;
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
    struct query q={layer2,recipe};struct ld_preview_tree t=tree();
    assert(ld_preview_tree_find(&t,root,match,&q)==1);
    q.layer=layer1;t=tree();assert(ld_preview_tree_find(&t,root,match,&q)==117);
    q.layer=layer2;q.recipe=other;t=tree();assert(ld_preview_tree_find(&t,root,match,&q)==8);
    q.layer=layer1;t=tree();assert(!ld_preview_tree_find(&t,root,match,&q));
    /* Unknown dispatch cannot invent a child from a guessed layout. */
    cid(splay,8);q.layer=layer2;t=tree();assert(!ld_preview_tree_find(&t,root,match,&q)&&t.unsupported);
    return 0;
}
