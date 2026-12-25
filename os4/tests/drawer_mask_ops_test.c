#define LD_DRAWER_MASK_OPS_HOST_TEST
#include "drawer_mask_ops.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static void putword(void *dst,size_t off,uintptr_t value){memcpy((char*)dst+off,&value,sizeof value);}
static void put32(void *dst,size_t off,uint32_t value){memcpy((char*)dst+off,&value,sizeof value);}
static void storage(void *obj,void *base,size_t used,uintptr_t *offsets,size_t n){
    putword(obj,0x10,(uintptr_t)base);putword(obj,0x18,used);
    putword(obj,0x28,(uintptr_t)offsets);putword(obj,0x30,(uintptr_t)(offsets+n));
}
int main(void){
    unsigned char builder[136]={0},list[136]={0},original[96]={0},relocated[128]={0},receiver[0x200]={0};
    uintptr_t offsets[3]={0,16,56};
    struct ld_drawer_mask_storage before;
    storage(builder,original,16,offsets,1);
    assert(ld_drawer_mask_storage_read(builder,&before));
    put32(original,16,82);storage(builder,original,56,offsets,2);
    assert(!ld_drawer_mask_record_append(builder,&before)); /* not exact opcode */
    put32(original,16,81);storage(builder,original,57,offsets,2);
    assert(!ld_drawer_mask_record_append(builder,&before)); /* size mismatch */
    storage(builder,original,56,offsets,2);
    assert(ld_drawer_mask_record_append(builder,&before));
    assert(ld_drawer_mask_record_append(builder,&before)); /* idempotent */
    assert(g_drawer_mask_pending_count==1&&g_drawer_mask_sealed_count==0);
    assert(!ld_drawer_mask_has_op((uintptr_t)original+16));
    /* Build can reallocate storage and append Restore. Only the sealed
     * offset vector, not the transient builder address, is authoritative. */
    memcpy(relocated,original,56);
    storage(list,relocated,64,offsets,3);put32(list,0x58,71);
    assert(ld_drawer_mask_seal(builder,list)==1);
    assert(g_drawer_mask_pending_count==0&&g_drawer_mask_sealed_count==1);
    assert(!ld_drawer_mask_has_op((uintptr_t)original+16));
    uintptr_t op=(uintptr_t)relocated+16;
    assert(ld_drawer_mask_has_op(op));assert(!ld_drawer_mask_has_op(op+1));
    g_drawer_mask_engine_base=0x10000000;g_drawer_mask_ops_ready=1;
    unsigned char stack[40]={0},delegate[16]={0},primary[0x218]={0};
    putword(stack,24,(uintptr_t)delegate);putword(delegate,8,(uintptr_t)primary);
    putword(delegate,0,g_drawer_mask_engine_base+0x118d870u);
    putword(primary,0,g_drawer_mask_engine_base+0x11704f8u);
    assert(ld_drawer_mask_builder_from_state(stack)==primary);
    putword(delegate,8,(uintptr_t)(primary+0x208u));
    putword(primary,0x208u,g_drawer_mask_engine_base+0x1170bf8u);
    assert(ld_drawer_mask_builder_from_state(stack)==primary);
    putword(delegate,0,g_drawer_mask_engine_base+0x118d878u);
    assert(!ld_drawer_mask_builder_from_state(stack));
    /* First precise state-stack entry can be applied with no drawing
     * delegate, then replayed later after switching to the DL builder. */
    uintptr_t entries[2];unsigned char entry[40]={0},other_entry[40]={0};
    putword(entry,0,g_drawer_mask_engine_base+0x118dab0u);
    putword(other_entry,0,g_drawer_mask_engine_base+0x118dab0u);
    entries[0]=(uintptr_t)entry;entries[1]=(uintptr_t)other_entry;
    putword(stack,0,(uintptr_t)entries);putword(stack,8,(uintptr_t)(entries+2));
    struct ld_drawer_mask_paint_scope outer={.state=stack},nested={.outer=&outer};
    assert(!ld_drawer_mask_paint_entry(&outer,stack,entry,0));
    assert(ld_drawer_mask_paint_entry(&outer,stack,entry,g_drawer_mask_engine_base+0xb38388u));
    assert(ld_drawer_mask_paint_entry(&outer,stack,entry,0));
    assert(ld_drawer_mask_paint_entry(&nested,stack,entry,0));
    assert(!ld_drawer_mask_paint_entry(&nested,stack,other_entry,0));
    assert(!ld_drawer_mask_paint_entry(&outer,stack,other_entry,g_drawer_mask_engine_base+0xb38388u));
    entries[0]=(uintptr_t)other_entry; /* original entry no longer stack-owned */
    assert(!ld_drawer_mask_paint_entry(&outer,stack,entry,0));
    assert(!ld_drawer_mask_paint_entry(NULL,stack,entry,0));
    putword(receiver,0,g_drawer_mask_engine_base+0x1191178);
    void *canvas=receiver+0x1d0;
    uintptr_t lr=g_drawer_mask_engine_base+0x7d1ee8;
    assert(ld_drawer_mask_replay_witness(receiver,op+20,op+8,lr)==canvas);
    assert(!ld_drawer_mask_replay_witness(receiver,op+20,op+12,lr));
    assert(!ld_drawer_mask_replay_witness(receiver,op+20,op+8,lr+4));
    assert(!ld_drawer_mask_replay_witness(receiver,op+21,op+9,lr));
    g_drawer_mask_replay_canvas=canvas;
    assert(ld_drawer_mask_replay_active(canvas,g_drawer_mask_engine_base+0xc50644));
    assert(!ld_drawer_mask_replay_active(receiver,g_drawer_mask_engine_base+0xc50644));
    assert(!ld_drawer_mask_replay_active(canvas,g_drawer_mask_engine_base+0xc50648));
    g_drawer_mask_replay_canvas=NULL;
    putword(receiver,0,g_drawer_mask_engine_base+0x1191170);
    assert(!ld_drawer_mask_replay_witness(receiver,op+20,op+8,lr));
    /* A list-generation mismatch and explicit destruction both fail closed. */
    put32(list,0x58,72);assert(!ld_drawer_mask_has_op(op));
    ld_drawer_mask_forget_list(list);assert(!ld_drawer_mask_has_op(op));
    assert(!g_drawer_mask_sealed_count);
    /* Finish and destruction never retain stale builder records. */
    assert(ld_drawer_mask_record_append(builder,&before));
    ld_drawer_mask_forget_builder(builder);assert(!g_drawer_mask_pending_count);
    assert(ld_drawer_mask_record_append(builder,&before));
    storage(list,relocated,65,offsets,2);
    assert(ld_drawer_mask_seal(builder,list)==0);
    assert(!g_drawer_mask_pending_count&&!g_drawer_mask_sealed_count);
    assert(ld_drawer_mask_seal(NULL,list)==0);
    g_drawer_mask_after_save=NULL;g_drawer_mask_after_restore=NULL;
    puts("PASS drawer_mask_ops_test");
    return 0;
}
