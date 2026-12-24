#ifndef LD_PREVIEW_SCENE_TREE_H
#define LD_PREVIEW_SCENE_TREE_H
/* Observe only current live Element references during a synchronous UI-thread
 * scene submission. Dispatch target, not a guessed Element CID or geometry,
 * selects child layout. Every traversed child independently links to parent. */
#include "preview_source.h"
#define LD_PREVIEW_TREE_LIMIT 6000u
#define LD_PREVIEW_TREE_STACK 256u
enum ld_preview_child_kind {
    LD_PV_CHILD_NONE=0,LD_PV_CHILD_3B,LD_PV_CHILD_43,LD_PV_CHILD_47,
    LD_PV_CHILD_ARRAY_43,LD_PV_CHILD_LIST_3B,LD_PV_CHILD_TWO_43_47,
    LD_PV_CHILD_SPLAY_47,LD_PV_CHILD_MAP_47
};
struct ld_preview_visit_method { uintptr_t target; unsigned kind; };
struct ld_preview_tree {
    struct ld_preview_heap heap;
    uintptr_t dispatch;
    const struct ld_preview_visit_method *method;
    unsigned methods;
    unsigned visited,unsupported;
};
typedef int64_t (*ld_preview_element_match_fn)(void*,uintptr_t);
static inline unsigned ld_preview_element_kind(struct ld_preview_tree *tree,uintptr_t el) {
    unsigned cid=ld_preview_source_cid(&tree->heap,el);
    uintptr_t address=0;
    if(!cid || cid>0x10000||!tree->heap.read(tree->dispatch+((uintptr_t)cid+0xeefu)*8,&address,8))return 0;
    for(unsigned i=0;i<tree->methods;i++)
        if(address==tree->method[i].target)return tree->method[i].kind;
    return 0;
}
static inline int ld_preview_tree_push(struct ld_preview_tree *t,uintptr_t parent,uintptr_t child,
                                       uintptr_t stack[LD_PREVIEW_TREE_STACK],unsigned *n) {
    if(!child || child==parent || ld_preview_source_ref(&t->heap,child,7)!=parent)return 1;
    if(*n>=LD_PREVIEW_TREE_STACK)return 0;
    stack[(*n)++]=child;return 1;
}
static inline int ld_preview_tree_array(struct ld_preview_tree *t,uintptr_t el,uintptr_t list,
                                        uintptr_t stack[LD_PREVIEW_TREE_STACK],unsigned *n) {
    const struct ld_preview_heap *h=&t->heap;
    if(!list)return 1;
    unsigned cid=ld_preview_source_cid(h,list);uint32_t len=0;
    if(!h->read(list+0xb,&len,4)||(len&1u)||len>2048u)return 0;
    uintptr_t arr=list;
    if(cid==LD_PREVIEW_1383_GROWABLE_CID){
        arr=ld_preview_source_ref(h,list,0xf);
        uint32_t cap=0;
        if(ld_preview_source_cid(h,arr)!=LD_PREVIEW_1383_ARRAY_CID||
            !h->read(arr+0xb,&cap,4)||(cap&1u)||cap<len||cap>4096)return 0;
    }else if(cid!=LD_PREVIEW_1383_ARRAY_CID){++t->unsupported;return 1;}
    for(unsigned i=0;i<len/2;i++)
        if(!ld_preview_tree_push(t,el,ld_preview_source_ref(h,arr,0xf+4*i),stack,n))return 0;
    return 1;
}
static inline int ld_preview_tree_splay(struct ld_preview_tree *t,uintptr_t el,uintptr_t map,
                                        uintptr_t stack[LD_PREVIEW_TREE_STACK],unsigned *n) {
    const struct ld_preview_heap *h=&t->heap;
    uintptr_t nodes[128];
    unsigned pending=0,seen=0;
    uintptr_t node=ld_preview_source_ref(h,map,0x23);
    if(node)nodes[pending++]=node;
    /* Exact _SplayTreeIterator.moveNext root +23, left +f, right +13;
     * _SplayTreeMapEntryIterator._getValue obtains node.value +17. */
    while(pending){
        node=nodes[--pending];
        if(++seen>512)return 0;
        if(!ld_preview_tree_push(t,el,ld_preview_source_ref(h,node,0x17),stack,n))return 0;
        uintptr_t l=ld_preview_source_ref(h,node,0xf),r=ld_preview_source_ref(h,node,0x13);
        if(l&&l!=node){if(pending>=128)return 0;nodes[pending++]=l;}
        if(r&&r!=node){if(pending>=128)return 0;nodes[pending++]=r;}
    }
    return 1;
}
static inline int ld_preview_tree_map(struct ld_preview_tree *t,uintptr_t el,uintptr_t map,
                                      uintptr_t stack[LD_PREVIEW_TREE_STACK],unsigned *n) {
    /* Compact linked hash map storage (same live array path as GetX lookup).
     * Only its values with a current verified Element.parent are visited. */
    const struct ld_preview_heap *h=&t->heap;
    uintptr_t data=ld_preview_source_ref(h,map,0xf);
    uint32_t len=0;
    if(ld_preview_source_cid(h,data)!=LD_PREVIEW_1383_ARRAY_CID||!h->read(data+0xb,&len,4)||
       (len&1u)||len>2048u)return 0;
    for(unsigned i=1;i<len/2;i+=2)
        if(!ld_preview_tree_push(t,el,ld_preview_source_ref(h,data,0xf+4*i),stack,n))return 0;
    return 1;
}
static inline int64_t ld_preview_tree_find(struct ld_preview_tree *t,uintptr_t root,
                                          ld_preview_element_match_fn match,void *opaque) {
    uintptr_t stack[LD_PREVIEW_TREE_STACK];unsigned count=0;
    if(root)stack[count++]=root;
    while(count&&t->visited<LD_PREVIEW_TREE_LIMIT){
        uintptr_t e=stack[--count];++t->visited;
        // A match must establish live render layer and verified model identity.
        int64_t owner=match(opaque,e);
        if(owner>0)return owner;
        unsigned kind=ld_preview_element_kind(t,e);
        unsigned off=0;
        switch(kind){
        case LD_PV_CHILD_3B:off=0x3b;break;
        case LD_PV_CHILD_43:off=0x43;break;
        case LD_PV_CHILD_47:off=0x47;break;
        case LD_PV_CHILD_ARRAY_43:
            if(!ld_preview_tree_array(t,e,ld_preview_source_ref(&t->heap,e,0x43),stack,&count))return 0;
            break;
        case LD_PV_CHILD_LIST_3B:
            if(!ld_preview_tree_array(t,e,ld_preview_source_ref(&t->heap,e,0x3b),stack,&count))return 0;
            break;
        case LD_PV_CHILD_TWO_43_47:
            if(!ld_preview_tree_push(t,e,ld_preview_source_ref(&t->heap,e,0x43),stack,&count))return 0;
            off=0x47;break;
        case LD_PV_CHILD_SPLAY_47:
            if(!ld_preview_tree_splay(t,e,ld_preview_source_ref(&t->heap,e,0x47),stack,&count))return 0;
            break;
        case LD_PV_CHILD_MAP_47:
            if(!ld_preview_tree_map(t,e,ld_preview_source_ref(&t->heap,e,0x47),stack,&count))return 0;
            break;
        default:++t->unsupported;break;
        }
        if(off&&!ld_preview_tree_push(t,e,ld_preview_source_ref(&t->heap,e,off),stack,&count))return 0;
    }
    return 0;
}
#endif
