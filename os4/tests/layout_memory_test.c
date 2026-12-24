#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "../native/layout_memory.h"
#include "../native/layout_profiles.h"

/* Reproduces a feasible, completely full 8x4 page where nearest-first
 * packing fragments the remaining 2x2 rectangle. Sampled from device geometry
 * with hypothetical page moves; not a claim about the device's raw batch. */
static void verify_dense_home_fallback(void) {
    const struct ld_layout_item input[] = {
        {1,1,2,2,2,2},{5,1,5,1,2,2},{7,1,0,0,2,2},
        {9,1,3,6,1,1},{11,1,2,6,1,1},{13,1,3,7,1,1},
        {18,1,0,6,1,1},{20,1,1,6,1,1},{26,1,2,7,1,1},
        {30,1,1,7,1,1},{97,1,0,7,1,1},{117,1,2,4,2,2},
        {126,1,0,0,4,2}
    };
    const struct ld_layout_item remembered[] = {
        {18,1,0,2,1,1},{97,1,1,2,1,1},{20,1,3,2,1,1},
        {30,1,0,3,1,1},{11,1,2,2,1,1},{26,1,3,3,1,1},
        {9,1,2,3,1,1},{13,1,1,3,1,1},{126,1,0,0,4,2},
        {117,1,6,0,2,2},{1,1,4,0,2,2}
    };
    enum { n=sizeof input/sizeof input[0] };
    struct ld_layout_item src[n+1], target[n+1], again[n+1], before[n+1];
    assert(ld_layout_valid(remembered,sizeof remembered/sizeof remembered[0],8,4));
    assert(ld_layout_plan(input,n,8,4,remembered,sizeof remembered/sizeof remembered[0],target));
    assert(ld_layout_valid(target,n,8,4));
    assert(ld_layout_plan(input,n,8,4,NULL,0,again));
    assert(!memcmp(target,again,n*sizeof *target));
    for(size_t i=0;i<n;i++) {
        assert(input[i].id==target[i].id && input[i].screen==target[i].screen);
        assert(input[i].sx==target[i].sx && input[i].sy==target[i].sy);
    }
    memcpy(src,input,n*sizeof *input);
    src[n]=(struct ld_layout_item){119,1,0,0,1,1};
    memset(before,0x55,sizeof before); memcpy(target,before,sizeof target);
    assert(!ld_layout_plan(src,n+1,8,4,remembered,sizeof remembered/sizeof remembered[0],target));
    assert(!memcmp(target,before,sizeof before)); /* real overflow cannot move across pages */
    src[n].screen=2; /* moving that extra icon is the caller's choice, not the planner's */
    assert(ld_layout_plan(src,n+1,8,4,remembered,sizeof remembered/sizeof remembered[0],target));
    assert(target[n].screen==2 && target[n].id==119 && target[n].x==0 && target[n].y==0);
    /* Unrelated page retains its remembered position; only failing pages pack. */
    struct ld_layout_item multi[sizeof remembered/sizeof remembered[0]+1];
    memcpy(multi,remembered,sizeof remembered);
    multi[sizeof remembered/sizeof remembered[0]]=(struct ld_layout_item){119,2,5,3,1,1};
    assert(ld_layout_plan(src,n+1,8,4,multi,sizeof multi/sizeof multi[0],target));
    assert(target[n].screen==2 && target[n].x==5 && target[n].y==3);
    memcpy(target,before,sizeof target);
    assert(!ld_layout_plan(src,n+1,8,4,NULL,1,target));
    assert(!memcmp(target,before,sizeof before));
    src[n].id=src[0].id; /* duplicate ID across otherwise valid pages */
    assert(!ld_layout_plan(src,n+1,8,4,multi,sizeof multi/sizeof multi[0],target));
    assert(!memcmp(target,before,sizeof before));
}

int main(void) {
    verify_dense_home_fallback();
    struct ld_layout_item source[] = {{17,2,7,3,1,1},{18,2,0,0,2,2}};
    struct ld_layout_item remembered[] = {{17,2,0,7,1,1},{18,2,2,2,2,2}};
    struct ld_layout_item out[4];
    assert(ld_layout_plan(source,2,4,8,remembered,2,out));
    assert(out[0].x==0 && out[0].y==7 && out[0].screen==2);
    assert(out[1].x==2 && out[1].y==2);
    struct ld_layout_item roundtrip[2];
    assert(ld_layout_plan(out,2,8,4,source,2,roundtrip));
    assert(roundtrip[0].x==7 && roundtrip[0].y==3);
    source[0].screen=3;
    assert(ld_layout_plan(source,1,4,8,remembered,2,out));
    assert(out[0].screen==3); /* no deleted id 18 resurrected */
    struct ld_layout_item impossible[]={{1,1,0,0,5,1}};
    memset(out,0x55,sizeof out);
    struct ld_layout_item before[4]; memcpy(before,out,sizeof out);
    assert(!ld_layout_plan(impossible,1,4,8,NULL,0,out));
    assert(!memcmp(before,out,sizeof out));
    struct ld_layout_memory memory={0}, loaded={0};
    memory.columns=4; memory.rows=8;
    memory.count[0]=2; memcpy(memory.items[0],remembered,sizeof remembered);
    memory.count[1]=2; memcpy(memory.items[1],roundtrip,sizeof roundtrip);
    /* A moved-out ID still accounts for the prior record; the inactive
     * orientation must not block forever on an ID deleted long ago. */
    const int64_t ids[]={17,18,19};
    memory.items[1][1].id=99;
    assert(ld_layout_batch_covers(&memory,ids,3));
    assert(!ld_layout_batch_covers(&memory,ids+1,2));
    memory.active_direction=-1; /* legacy: no authoritative slot */
    assert(!ld_layout_batch_covers(&memory,ids,3));
    memory.active_direction=0;
    const char *path="/tmp/ld-layout-memory-test.bin";
    assert(ld_layout_save(path,&memory));
    assert(ld_layout_load(path,&loaded));
    assert(loaded.items[0][0].x==0 && loaded.items[1][0].x==7);
    assert(ld_layout_select_profile(path,6,6));
    struct ld_layout_memory square={.columns=6,.rows=6};
    assert(ld_layout_save(path,&square));
    assert(ld_layout_select_profile(path,4,8));
    assert(ld_layout_load(path,&loaded) && loaded.columns==4 && loaded.rows==8 && loaded.items[1][0].x==7);
    unlink("/tmp/ld-layout-memory-test.bin.4x8"); unlink("/tmp/ld-layout-memory-test.bin.6x6");
    FILE *f=fopen(path,"r+b"); assert(f); fputc('x',f); fclose(f);
    assert(!ld_layout_load(path,&loaded));
    unlink(path);
    puts("PASS independent layouts, page identity, atomic failure and persistent corruption rejection");
}
