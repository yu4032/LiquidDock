#include <assert.h>
#include <stdarg.h>
#include "../native/layout_memory.h"
#include "layout_host_fixture.h"
#define LD_LAYOUT_FILE "/tmp/ld-load-fixture.bin"
#define LD_WS_LAYOUT_FILE "/tmp/ld-load-ws-apps-fixture.bin"
#define LD_WS_DESK_LAYOUT_FILE "/tmp/ld-load-ws-desk-fixture.bin"
static int g_grid_cols=4,g_grid_rows=8,g_layout_hooks_ready=1;
static volatile int g_ws_is_laptop_mode=0;
int g_runtime_columns,g_runtime_rows,g_runtime_direction;
static int g_initial_restore,g_initial_columns,g_initial_rows,g_initial_direction;
void ld_blog(const char *fmt,...) { (void)fmt; }
#include "../native/layout_load.h"
#include "../native/layout_save.h"
static uint64_t (*fixture)[40];
static uintptr_t obj(int i,unsigned cid) { fixture[i][0]=cid<<12; return (uintptr_t)&fixture[i][0]+1; }
static void word(uintptr_t p,int offset,int32_t value) { memcpy((void *)(p+offset),&value,4); }
static void number(uintptr_t p,int offset,int value) { word(p,offset,value*2); }
int main(void) {
 fixture=calloc(12,sizeof *fixture); assert(fixture); LD_REGISTER_FIXTURE(fixture,12*sizeof *fixture);
 uintptr_t list=obj(0,0x5c),array=obj(1,0x59),a=obj(2,0xf26),b=obj(3,0xf26),dock=obj(4,0xf26),grid=obj(5,0x500);
 number(list,0xb,3); word(list,0xf,(uint32_t)array);
 word(array,0xf,(uint32_t)a); word(array,0x13,(uint32_t)b); word(array,0x17,(uint32_t)dock);
 uintptr_t items[]={a,b,dock};
 for(int i=0;i<3;i++) { number(items[i],7,i+1); number(items[i],0x1f,2); number(items[i],0x2b,i==2?-101:-100); number(items[i],0x17,i==0?2:1); number(items[i],0x1b,1); }
 number(a,0x23,1); number(a,0x27,10); number(b,0x23,7); number(b,0x27,10);
 int64_t cols=4,rows=8; memcpy((void *)(grid+0x1b),&cols,8); memcpy((void *)(grid+0x23),&rows,8);
 struct ld_dart_context c={0}; c.x[28]=list>>32; c.x[0]=grid; c.x[2]=list;
 ld_filter_grid(&c);
 struct ld_layout_memory memory={.columns=4,.rows=8,.active_direction=1,.count={2,2},.items={{{1,2,1,3,2,1},{2,2,0,7,1,1}},{{1,2,1,1,2,1},{2,2,7,3,1,1}}}};
 assert(ld_layout_save(LD_LAYOUT_FILE,&memory));
 g_load_columns=8; g_load_rows=4; g_runtime_columns=4; g_runtime_rows=8; g_runtime_direction=0;
 /* Empty, non-HOME and truncated HOME batches are not full snapshots. */
 struct ld_layout_memory check;
 for(int v=0;v<3;v++) {
  number(list,0xb,v?1:0); word(array,0xf,(uint32_t)(v==1?dock:a));
  ld_load_items(&c);
  assert(!g_load_prepared && !g_initial_restore && !g_initial_restore_mask);
  assert(ld_layout_load(LD_LAYOUT_FILE,&check) && !memcmp(&check,&memory,sizeof check));
 }
 number(list,0xb,3); word(array,0xf,(uint32_t)a);
 /* A failed heap read is not an integer zero. A changed readonly DTO
  * cannot authorize durable startup completion. */
 assert(ld_dto_number(&c,1,7)==INT64_MIN);
 g_ld_dart_ro_state=2;g_ld_dart_ro_count=1;
 g_ld_dart_ro_start[0]=b-1;g_ld_dart_ro_end[0]=b+0x80;
 ld_load_items(&c);
 assert(!g_load_prepared&&!g_initial_restore&&!g_initial_restore_mask);
 assert(ld_layout_load(LD_LAYOUT_FILE,&check)&&!memcmp(&check,&memory,sizeof check));
 assert(ld_dto_number(&c,a,0x23)==1&&ld_dto_number(&c,a,0x27)==10);
 assert(ld_dto_number(&c,b,0x23)==7&&ld_dto_number(&c,b,0x27)==10);
 g_ld_dart_ro_count=0;
 ld_load_items(&c);
 assert(g_load_prepared && g_initial_restore==1 && g_initial_columns==4 && g_initial_rows==8);
 assert(ld_dto_number(&c,a,0x23)==1 && ld_dto_number(&c,a,0x27)==3);
 assert(ld_dto_number(&c,b,0x23)==0 && ld_dto_number(&c,b,0x27)==7);
 assert(ld_dto_number(&c,dock,0x23)==0 && ld_dto_number(&c,dock,0x2b)==-101);
 assert(ld_layout_load(LD_LAYOUT_FILE,&memory) && memory.items[1][1].x==7 && memory.active_direction==0);
 struct ld_layout_item deletion={.id=1,.screen=-1};
 g_load_prepared=0; ld_capture_saved_items(&deletion,1);
 assert(ld_layout_load(LD_LAYOUT_FILE,&memory) && memory.count[0]==2);
 g_load_prepared=1; g_layout_hooks_ready=0; ld_capture_saved_items(&deletion,1);
 assert(ld_layout_load(LD_LAYOUT_FILE,&memory) && memory.count[0]==2);
 g_layout_hooks_ready=1;
 uintptr_t mint=obj(6,0x3d),null=obj(7,0x170); int64_t big=INT64_C(2147483648);
 memcpy((void *)(mint+7),&big,8); word(a,7,(uint32_t)mint);
 assert(ld_dto_number(&c,a,7)==big);
 c.x[22]=(uint32_t)null; word(a,0x17,(uint32_t)null);
 struct ld_layout_item malformed; assert(!ld_read_dto_item(&c,a,&malformed));
 number(a,7,1); number(a,0x17,2);
 uintptr_t variables=obj(8,0x501),orientation=obj(9,0x502);
 word(grid,0x8f,(uint32_t)variables); word(variables,0x23,(uint32_t)orientation);
 int64_t index=1; memcpy((void *)(orientation+7),&index,8);
 assert(ld_grid_direction(&c,grid)==1);
 index=0; memcpy((void *)(orientation+7),&index,8);
 assert(ld_grid_direction(&c,grid)==0);
 g_runtime_columns=g_runtime_rows=0;
 g_grid_cols=6; g_grid_rows=6; cols=rows=6;
 memcpy((void *)(grid+0x1b),&cols,8); memcpy((void *)(grid+0x23),&rows,8);
 memory=(struct ld_layout_memory){.columns=6,.rows=6,.active_direction=0,.count={2,2},.items={{{1,2,1,3,2,1},{2,2,0,5,1,1}},{{1,2,3,1,2,1},{2,2,5,0,1,1}}}};
 assert(ld_layout_save(LD_LAYOUT_FILE,&memory));
 g_load_prepared=0; ld_filter_grid(&c); ld_load_items(&c);
 assert(g_load_prepared && g_initial_direction==1);
 assert(ld_dto_number(&c,a,0x23)==3 && ld_dto_number(&c,a,0x27)==1);
 number(list,0xb,0); g_load_prepared=0; ld_load_items(&c);
 assert(!g_load_prepared && ld_layout_load(LD_LAYOUT_FILE,&memory) && memory.count[1]==2);
 /* A global prepared flag belonging to another slot cannot authorize
  * deletion of the rejected slot. A complete startup clears its guard. */
 g_load_prepared=1;
 const struct ld_layout_item remove_all[]={{.id=1,.screen=-1},{.id=2,.screen=-1}};
 ld_capture_saved_items(remove_all,2);
 assert(ld_layout_load(LD_LAYOUT_FILE,&memory) && memory.count[1]==2);
 g_load_prepared=0; number(list,0xb,3);
 ld_load_items(&c); assert(g_load_prepared);
 /* Legitimate deletion after complete startup is still captured. */
 ld_capture_saved_items(remove_all,2);
 number(list,0xb,0);
 assert(ld_layout_load(LD_LAYOUT_FILE,&memory) && !memory.count[0] && !memory.count[1]);
 g_load_prepared=0; ld_load_items(&c);
 assert(g_load_prepared && ld_layout_load(LD_LAYOUT_FILE,&memory) && memory.count[1]==0);

 /* Verify ld_load_items NEVER overwrites SQLite screen IDs from stale .bin memory */
 g_grid_cols=4; g_grid_rows=8; cols=4; rows=8;
 memcpy((void *)(grid+0x1b),&cols,8); memcpy((void *)(grid+0x23),&rows,8);
 g_runtime_columns=4; g_runtime_rows=8; g_runtime_direction=0;
 struct ld_layout_memory normal_mem={.columns=4,.rows=8,.active_direction=1,.count={2,2},
     .items={{{1,99,0,1,2,1},{2,99,2,1,1,1}},{{1,99,1,0,2,1},{2,99,0,2,1,1}}}};
 assert(ld_layout_save(LD_LAYOUT_FILE,&normal_mem));
 number(list,0xb,2); word(array,0xf,(uint32_t)a); word(array,0x13,(uint32_t)b);
 number(a,7,1); number(a,0x2b,-100); number(a,0x17,2); number(a,0x1b,1); number(a,0x1f,2); number(a,0x23,1); number(a,0x27,3);
 number(b,7,2); number(b,0x2b,-100); number(b,0x17,1); number(b,0x1b,1); number(b,0x1f,2); number(b,0x23,0); number(b,0x27,7);
 word(a,0x17,(uint32_t)(2*2)); word(a,0x1b,(uint32_t)(1*2));
 g_load_prepared=0; ld_load_items(&c);
 assert(ld_dto_number(&c,a,0x1f)==2 && ld_dto_number(&c,b,0x1f)==2);
 assert(ld_layout_load(LD_LAYOUT_FILE,&normal_mem) && normal_mem.items[0][0].screen==2);

 /* Verify Workstation ld_save_batch / ld_save_single / ld_delete_item isolate from LD_LAYOUT_FILE */
 struct ld_layout_memory normal_baseline=normal_mem;
 struct ld_layout_memory ws_desk={.columns=4,.rows=8,.active_direction=0,.count={2,2},
     .items={{{200,5,0,0,1,1},{201,5,1,0,1,1}},{{200,5,0,0,1,1},{201,5,1,0,1,1}}}};
 struct ld_layout_memory ws_apps={.columns=4,.rows=8,.active_direction=0,.count={1,1},
     .items={{{300,1,0,0,1,1}},{{300,1,0,0,1,1}}}};
 assert(ld_layout_save(LD_WS_DESK_LAYOUT_FILE,&ws_desk));
 assert(ld_layout_save(LD_WS_LAYOUT_FILE,&ws_apps));
 g_ws_is_laptop_mode=1; g_loaded_ws_known=1; g_loaded_is_ws=1;

 uintptr_t ws_d_dto=obj(10,0xf25), ws_a_dto=obj(11,0xf25), ws_dock_dto=dock;
 number(ws_d_dto,7,200); number(ws_d_dto,0x2b,-100); number(ws_d_dto,0x17,1); number(ws_d_dto,0x1b,1);
 number(ws_d_dto,0x1f,5); number(ws_d_dto,0x23,2); number(ws_d_dto,0x27,4);
 number(ws_a_dto,7,300); number(ws_a_dto,0x2b,-104); number(ws_a_dto,0x17,1); number(ws_a_dto,0x1b,1);
 number(ws_a_dto,0x1f,1); number(ws_a_dto,0x23,3); number(ws_a_dto,0x27,6);
 number(ws_dock_dto,7,201); number(ws_dock_dto,0x2b,-101);
 number(list,0xb,3);
 word(array,0xf,(uint32_t)ws_d_dto); word(array,0x13,(uint32_t)ws_a_dto); word(array,0x17,(uint32_t)ws_dock_dto);
 c.x[2]=list; ld_save_batch(&c);

 assert(ld_layout_load(LD_WS_DESK_LAYOUT_FILE,&ws_desk) && ws_desk.count[0]==1 &&
        ws_desk.items[0][0].id==200 && ws_desk.items[0][0].x==2 && ws_desk.items[0][0].y==4);
 (void)ws_apps;
 struct ld_layout_memory normal_check;
 assert(ld_layout_load(LD_LAYOUT_FILE,&normal_check) && !memcmp(&normal_baseline,&normal_check,sizeof normal_baseline));

 number(ws_a_dto,0x23,1); number(ws_a_dto,0x27,5);
 c.x[1]=ws_a_dto; c.x[2]=0; ld_save_single(&c);
 assert(ld_layout_load(LD_LAYOUT_FILE,&normal_check) && !memcmp(&normal_baseline,&normal_check,sizeof normal_baseline));

 c.x[2]=200*2; ld_delete_item(&c);
 assert(ld_layout_load(LD_WS_DESK_LAYOUT_FILE,&ws_desk) && ws_desk.count[0]==0);
 assert(ld_layout_load(LD_LAYOUT_FILE,&normal_check) && !memcmp(&normal_baseline,&normal_check,sizeof normal_baseline));

 /* Real startup partial coverage must not freeze edits forever once the
  * vendor's complete, independently queried NORMAL HOME membership agrees. */
 g_ws_is_laptop_mode=0;g_loaded_ws_known=1;g_loaded_is_ws=0;
 g_grid_cols=8;g_grid_rows=4;g_load_prepared=0;
 g_runtime_columns=8;g_runtime_rows=4;g_runtime_direction=0;
 struct ld_layout_memory ghost={.columns=8,.rows=4,.active_direction=0,.count={3,3},
    .items={{{1,1,5,0,1,1},{2,1,6,0,1,1},{126,1,1,0,4,2}},
            {{1,1,0,2,1,1},{2,1,1,2,1,1},{126,1,0,0,4,2}}}};
 assert(ld_layout_save(LD_LAYOUT_FILE,&ghost));
 const int64_t live_ids[]={1,2},still_present[]={1,2,126},duplicates[]={1,1};
 ld_layout_membership_begin(1); /* verified normal FRB start */
 assert(!ld_layout_startup_covers_locked(LD_SLOT_NORMAL_HOME,&ghost,1,8,4,live_ids,2));
 struct ld_layout_membership_job job={0};
 assert(ld_layout_membership_job_locked(&job,8,4,live_ids,2));
 ld_layout_membership_note_mutation_locked(LD_SLOT_NORMAL_HOME);
 assert(!ld_layout_membership_apply_locked(&job,live_ids,2)); /* stale async query */
 assert(ld_layout_membership_job_locked(&job,8,4,live_ids,2));
 assert(!ld_layout_membership_apply_locked(&job,still_present,3));
 assert(!ld_layout_membership_apply_locked(&job,duplicates,2));
 struct ld_layout_memory witnessed;
 assert(ld_layout_load(LD_LAYOUT_FILE,&witnessed)&&!memcmp(&witnessed,&ghost,sizeof ghost));
 assert(ld_layout_membership_apply_locked(&job,live_ids,2));
 assert(!g_load_prepared && ld_layout_membership_ready_locked(LD_SLOT_NORMAL_HOME));
 assert(!ld_layout_startup_rejected_locked(LD_SLOT_NORMAL_HOME));
 assert(ld_layout_load(LD_LAYOUT_FILE,&witnessed)&&witnessed.count[0]==2&&witnessed.count[1]==2);
 struct ld_layout_item moved={1,1,1,0,1,1}; /* old ghost rectangle */
 ld_capture_saved_items_slot(LD_SLOT_NORMAL_HOME,&moved,1,0);
 assert(ld_layout_load(LD_LAYOUT_FILE,&witnessed)&&witnessed.items[0][0].x==1);
 ld_layout_membership_begin(0); /* workspace transition invalidates previous proof */
 assert(!ld_layout_membership_ready_locked(LD_SLOT_NORMAL_HOME));
 assert(!ld_layout_membership_apply_locked(&job,live_ids,2));
 unlink(LD_LAYOUT_FILE); unlink(LD_WS_LAYOUT_FILE); unlink(LD_WS_DESK_LAYOUT_FILE);
 free(fixture);
 puts("PASS full DTO batch restore, unboxed/Smi separation, dock isolation and native-save request");
}
