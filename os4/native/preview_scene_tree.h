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
/* Shared exact child enumeration for full walks and verified path hints. */
static inline int ld_preview_tree_children(struct ld_preview_tree *t,uintptr_t e,
        uintptr_t stack[LD_PREVIEW_TREE_STACK],unsigned *count) {
    unsigned kind=ld_preview_element_kind(t,e),off=0;
    switch(kind){
    case LD_PV_CHILD_3B:off=0x3b;break;
    case LD_PV_CHILD_43:off=0x43;break;
    case LD_PV_CHILD_47:off=0x47;break;
    case LD_PV_CHILD_ARRAY_43:
        return ld_preview_tree_array(t,e,ld_preview_source_ref(&t->heap,e,0x43),stack,count);
    case LD_PV_CHILD_LIST_3B:
        return ld_preview_tree_array(t,e,ld_preview_source_ref(&t->heap,e,0x3b),stack,count);
    case LD_PV_CHILD_TWO_43_47:
        if(!ld_preview_tree_push(t,e,ld_preview_source_ref(&t->heap,e,0x43),stack,count))return 0;
        off=0x47;break;
    case LD_PV_CHILD_SPLAY_47:
        return ld_preview_tree_splay(t,e,ld_preview_source_ref(&t->heap,e,0x47),stack,count);
    case LD_PV_CHILD_MAP_47:
        return ld_preview_tree_map(t,e,ld_preview_source_ref(&t->heap,e,0x47),stack,count);
    default:++t->unsupported;return 1;
    }
    return !off||ld_preview_tree_push(t,e,ld_preview_source_ref(&t->heap,e,off),stack,count);
}
/* Every nonzero child ordinal leaves at least one pending sibling in the
 * LIFO stack. Hence at most STACK-1 nonzero edges can appear on any route
 * reachable by this bounded walk, regardless of unary-chain depth. Zero
 * edges are implicit; support the entire 6000-node traversal depth. */
#define LD_PREVIEW_PATH_MAX LD_PREVIEW_TREE_LIMIT
#define LD_PREVIEW_PATH_BRANCH_MAX (LD_PREVIEW_TREE_STACK-1u)
_Static_assert(LD_PREVIEW_PATH_MAX<UINT16_MAX,"path depth representation");
struct ld_preview_tree_path {
    uint16_t depth,branches,edge_depth[LD_PREVIEW_PATH_BRANCH_MAX];
    uint8_t ordinal[LD_PREVIEW_PATH_BRANCH_MAX];
};
static inline int ld_preview_tree_path_valid(const struct ld_preview_tree_path *p){
    if(!p||p->depth>=LD_PREVIEW_PATH_MAX||p->branches>LD_PREVIEW_PATH_BRANCH_MAX)return 0;
    unsigned previous=0;
    for(unsigned i=0;i<p->branches;i++){
        if(!p->ordinal[i]||p->edge_depth[i]<=previous||p->edge_depth[i]>p->depth)return 0;
        previous=p->edge_depth[i];
    }
    return 1;
}
typedef int64_t (*ld_preview_path_match_fn)(void*,uintptr_t,const struct ld_preview_tree_path*,int);
/* Index paths during the existing traversal, without climbing every target's
 * ancestry again. Depth overflow disables the hint, never the live walk. */
static inline int64_t ld_preview_tree_walk_indexed(struct ld_preview_tree *t,uintptr_t root,
        ld_preview_path_match_fn match,void *opaque,int finish_index) {
    struct pending {uintptr_t element;unsigned depth;uint8_t ordinal;} stack[LD_PREVIEW_TREE_STACK];
    struct ld_preview_tree_path path={0};
    unsigned count=0,overflow_depth=0;int64_t result=0;
    if(root)stack[count++]=(struct pending){.element=root};
    while(count&&t->visited<LD_PREVIEW_TREE_LIMIT){
        struct pending here=stack[--count];++t->visited;
        /* LIFO processing visits a subtree before its sibling; the ancestor
         * prefix is unchanged and only this edge's ordinal must be written. */
        while(path.branches&&path.edge_depth[path.branches-1u]>=here.depth)--path.branches;
        if(overflow_depth&&here.depth<=overflow_depth)overflow_depth=0;
        path.depth=(uint16_t)here.depth;
        if(here.ordinal&&!overflow_depth){
            if(path.branches>=LD_PREVIEW_PATH_BRANCH_MAX)overflow_depth=here.depth;
            else {unsigned i=path.branches++;path.edge_depth[i]=(uint16_t)here.depth;path.ordinal[i]=here.ordinal;}
        }
        int path_ok=!overflow_depth&&here.depth<LD_PREVIEW_PATH_MAX;
        int64_t owner=match(opaque,here.element,path_ok?&path:NULL,result>0);
        if(owner>0&&!result){result=owner;if(!finish_index)return result;}
        uintptr_t child[LD_PREVIEW_TREE_STACK];unsigned n=0;
        if(!ld_preview_tree_children(t,here.element,child,&n)||n>LD_PREVIEW_TREE_STACK-count)return result;
        for(unsigned i=0;i<n;i++)stack[count++]=(struct pending){child[i],here.depth+1u,(uint8_t)i};
    }
    return result;
}
static inline int64_t ld_preview_tree_find_indexed(struct ld_preview_tree *t,uintptr_t root,
        ld_preview_path_match_fn match,void *opaque) {
    return ld_preview_tree_walk_indexed(t,root,match,opaque,0);
}
struct ld_preview_plain_match {ld_preview_element_match_fn match;void *opaque;};
static inline int64_t ld_preview_plain_match_path(void *opaque,uintptr_t element,const struct ld_preview_tree_path *path,int index_only){
    (void)path;(void)index_only;struct ld_preview_plain_match *m=opaque;return m->match(m->opaque,element);
}
static inline int64_t ld_preview_tree_find(struct ld_preview_tree *t,uintptr_t root,
        ld_preview_element_match_fn match,void *opaque) {
    struct ld_preview_plain_match m={match,opaque};
    return ld_preview_tree_find_indexed(t,root,ld_preview_plain_match_path,&m);
}
/* A hint is never an owner. Traverse from the current root, repeating exact
 * dispatch and backlink checks at each edge. The caller must establish the
 * current layer+recipe+ancestry afresh at the resulting Element. */
static inline uintptr_t ld_preview_tree_replay_path(struct ld_preview_tree *t,uintptr_t root,
        const struct ld_preview_tree_path *path) {
    if(!root||!ld_preview_tree_path_valid(path))return 0;
    uintptr_t element=root;++t->visited;unsigned branch=0;
    for(unsigned i=1;i<=path->depth;i++){
        uintptr_t child[LD_PREVIEW_TREE_STACK];unsigned count=0,ordinal=0;
        if(branch<path->branches&&path->edge_depth[branch]==i)ordinal=path->ordinal[branch++];
        if(!ld_preview_tree_children(t,element,child,&count)||ordinal>=count)return 0;
        element=child[ordinal];++t->visited;
    }
    return element;
}
#endif
