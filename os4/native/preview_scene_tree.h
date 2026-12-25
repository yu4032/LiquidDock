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
/* The full walk and the bounded same-callback continuation share the
 * identical LIFO traversal and sparse path construction. */
struct ld_preview_tree_pending {uintptr_t element;unsigned depth;uint8_t ordinal;};
struct ld_preview_tree_frontier {
    struct ld_preview_tree_pending stack[LD_PREVIEW_TREE_STACK];
    uintptr_t element; /* validated replay endpoint; live only in this callback */
    unsigned count;
};
static inline int64_t ld_preview_tree_walk_pending(struct ld_preview_tree *t,
        struct ld_preview_tree_pending stack[LD_PREVIEW_TREE_STACK],unsigned count,
        struct ld_preview_tree_path path,unsigned limit,
        ld_preview_path_match_fn match,void *opaque,int finish_index) {
    unsigned overflow_depth=0;int64_t result=0;
    while(count&&t->visited<limit){
        struct ld_preview_tree_pending here=stack[--count];++t->visited;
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
        for(unsigned i=0;i<n;i++)stack[count++]=(struct ld_preview_tree_pending){child[i],here.depth+1u,(uint8_t)i};
    }
    return result;
}
static inline int64_t ld_preview_tree_walk_indexed(struct ld_preview_tree *t,uintptr_t root,
        ld_preview_path_match_fn match,void *opaque,int finish_index) {
    struct ld_preview_tree_pending stack[LD_PREVIEW_TREE_STACK];
    unsigned count=0;
    if(root)stack[count++]=(struct ld_preview_tree_pending){.element=root};
    return ld_preview_tree_walk_pending(t,stack,count,(struct ld_preview_tree_path){0},
        LD_PREVIEW_TREE_LIMIT,match,opaque,finish_index);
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
static inline uintptr_t ld_preview_tree_replay_frontier(struct ld_preview_tree *t,uintptr_t root,
        const struct ld_preview_tree_path *path,struct ld_preview_tree_frontier *frontier) {
    if(frontier){frontier->count=0;frontier->element=0;}
    if(!root||!ld_preview_tree_path_valid(path))return 0;
    uintptr_t element=root;++t->visited;unsigned branch=0;
    int frontier_ok=frontier!=NULL;
    for(unsigned i=1;i<=path->depth;i++){
        uintptr_t child[LD_PREVIEW_TREE_STACK];unsigned count=0,ordinal=0;
        if(branch<path->branches&&path->edge_depth[branch]==i)ordinal=path->ordinal[branch++];
        if(!ld_preview_tree_children(t,element,child,&count)||ordinal>=count)return 0;
        /* Higher ordinals precede this element in the original LIFO order;
         * only lower ordinals remain pending. All references came from the
         * current callback's checked child enumeration, not the old hint. */
        if(frontier_ok){
            if(count>LD_PREVIEW_TREE_STACK-frontier->count)frontier_ok=0;
            else for(unsigned j=0;j<ordinal;j++)frontier->stack[frontier->count++]=
                (struct ld_preview_tree_pending){child[j],i,(uint8_t)j};
        }
        element=child[ordinal];++t->visited;
    }
    if(frontier_ok)frontier->element=element;
    return element;
}
static inline uintptr_t ld_preview_tree_replay_path(struct ld_preview_tree *t,uintptr_t root,
        const struct ld_preview_tree_path *path) {
    return ld_preview_tree_replay_frontier(t,root,path,NULL);
}
#define LD_PREVIEW_TREE_CONTINUE_LIMIT 384u
/* Speculatively resume DFS after a replayed, nonmatching recent endpoint.
 * It is never a negative owner decision: the caller resets visited and
 * unsupported and performs the original full-budget walk on every miss.
 * The frontier must never outlive the synchronous replay callback. */
static inline int64_t ld_preview_tree_continue_indexed(struct ld_preview_tree *t,uintptr_t element,
        const struct ld_preview_tree_path *path,struct ld_preview_tree_frontier *frontier,
        ld_preview_path_match_fn match,void *opaque){
    if(!frontier||!element||frontier->element!=element||!ld_preview_tree_path_valid(path))return 0;
    /* One-shot even when the search fails or overflows. */
    frontier->element=0;
    uintptr_t child[LD_PREVIEW_TREE_STACK];unsigned n=0,count=frontier->count;
    if(t->visited>=LD_PREVIEW_TREE_LIMIT||count>LD_PREVIEW_TREE_STACK||!ld_preview_tree_children(t,element,child,&n)||
       n>LD_PREVIEW_TREE_STACK-count)return 0;
    for(unsigned i=0;i<n;i++)frontier->stack[count++]=
        (struct ld_preview_tree_pending){child[i],path->depth+1u,(uint8_t)i};
    unsigned limit=t->visited+LD_PREVIEW_TREE_CONTINUE_LIMIT;
    if(limit>LD_PREVIEW_TREE_LIMIT)limit=LD_PREVIEW_TREE_LIMIT;
    return ld_preview_tree_walk_pending(t,frontier->stack,count,*path,limit,match,opaque,0);
}
#endif
