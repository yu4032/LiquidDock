#include <assert.h>
#include <stdio.h>
#include "layout_host_fixture.h"
#define LD_LAYOUT_FILE "/tmp/ld-runtime-batch-fixture.bin"
#define LD_WS_LAYOUT_FILE "/tmp/ld-runtime-ws-apps-fixture.bin"
#define LD_WS_DESK_LAYOUT_FILE "/tmp/ld-runtime-ws-desk-fixture.bin"
static int g_grid_cols=4,g_grid_rows=8;
static volatile int g_ws_is_laptop_mode=0;
static void *g_orig_orientation;
void ld_blog(const char *format,...) { (void)format; }
#include "../native/layout_runtime.h"
#include "../native/layout_load.h"
static uint64_t (*heap)[64];
static uintptr_t object(int i) { heap[i][0]=0x5c<<12; return (uintptr_t)&heap[i][0]+1; }
static void word(uintptr_t p,size_t o,uint32_t n) { memcpy((void *)(p+o),&n,4); }
static void integer(uintptr_t p,size_t o,int64_t n) { memcpy((void *)(p+o),&n,8); }
static void verify_page_fields(void)
{
    /* The fields in this fixture are deliberately shifted from both Launcher builds. */
    const uint32_t process[] = {
        0xb8400043u | (0xefu << 12), 0x8b1c8063u, 0xf80003a3u,
        0xb840b064u, 0x93417c85u,
    };
    uint32_t classifier[] = {
        0xb8400001u | (0xbu << 12), 0x8b1c8021u, 0xf8400020u | (0x57u << 12),
        0xb101a01fu, 0x910082d0u, 0x9100c2d1u, 0x9a910204u,
    };
    const uint32_t quick[] = {
        0xd63f03c0u, 0xb8400001u | (0x23u << 12), 0x8b1c8021u,
        0xb8400020u | (0x43u << 12), 0x8b1c8000u, 0xf9402370u, 0x6b10001fu,
        0x54000080u, 0xaa1d03efu,
    };
    struct ld_page_fields fields = {0};
    assert(ld_decode_page_fields(&fields, process, 5, classifier, 7, quick, 9));
    assert(fields.layout == 0x23 && fields.items == 0xef && fields.model == 0xb &&
           fields.container == 0x57 && fields.quick_call == 0x43);

    classifier[3] = 0;
    fields = (struct ld_page_fields){0};
    assert(!ld_decode_page_fields(&fields, process, 5, classifier, 7, quick, 9));
    assert(!fields.layout);
}

int main(void) {
 heap=calloc(70,sizeof *heap); assert(heap); LD_REGISTER_FIXTURE(heap,70*sizeof *heap);
 verify_page_fields();
 const struct ld_layout_item mixed[]={{1,3,3,2,1,1},{2,3,1,1,2,2},{3,4,0,3,1,1}};
 struct ld_layout_item compact[3];
 assert(ld_layout_reflow_allapps(mixed,3,4,4,compact));
 assert(ld_layout_valid(compact,3,4,4));
 assert(compact[1].x==0 && compact[1].y==0 && compact[1].sx==2 && compact[1].sy==2);
 assert(compact[0].x==2 && compact[0].y==0 && compact[2].x==0 && compact[2].y==0);
 g_page_fields = (struct ld_page_fields){.layout=0x1b,.items=0xdb,.model=7,.container=0x47,.rx_value=0xf};
 uintptr_t obj[18]; for(int i=0;i<18;i++) obj[i]=object(i);
 integer(obj[0],7,4); integer(obj[0],15,8);
 word(obj[1],15,(uint32_t)obj[2]); word(obj[2],11,4); word(obj[2],15,(uint32_t)obj[3]);
 for(int i=0;i<2;i++) {
  word(obj[3],15+i*4,(uint32_t)obj[4+i]); word(obj[4+i],0x1b,(uint32_t)obj[6+i]);
  word(obj[6+i],0xdb,(uint32_t)obj[8+i]); word(obj[8+i],11,i?2:4); word(obj[8+i],15,(uint32_t)obj[10+i]);
 }
 word(obj[10],15,(uint32_t)obj[12]); word(obj[10],19,(uint32_t)obj[13]); word(obj[11],15,(uint32_t)obj[14]);
 struct ld_layout_item source[]={{1,2,0,6,2,1},{2,2,2,0,1,1},{3,3,3,7,1,1}};
 struct ld_layout_item target[]={{1,2,1,2,2,1},{2,2,0,2,1,1},{3,3,7,3,1,1}};
 for(int i=0;i<3;i++) {
  word(obj[12+i],7,(uint32_t)obj[15+i]); integer(obj[12+i],11,source[i].x); integer(obj[12+i],19,source[i].y);
  integer(obj[15+i],7,source[i].id); integer(obj[15+i],0x1f,source[i].sx); integer(obj[15+i],0x27,source[i].sy);
  integer(obj[15+i],0x2f,source[i].screen); integer(obj[15+i],0x37,source[i].x); integer(obj[15+i],0x3f,source[i].y); integer(obj[15+i],0x47,-100);
 }
 struct ld_layout_memory m={.columns=4,.rows=8,.active_direction=0,.count={3,3}};
 memcpy(m.items[0],source,sizeof source); memcpy(m.items[1],target,sizeof target); assert(ld_layout_save(LD_LAYOUT_FILE,&m));
 struct ld_dart_context c={0}; c.x[1]=obj[0]; c.x[2]=obj[1]; c.x[3]=8; c.x[5]=4; c.x[28]=obj[0]>>32;
 g_layout_hooks_ready=1; g_process_resume=0x1234; g_orig_process_mid=(void *)0x2222;
 /* A nonempty partial page batch can precede any startup DTO observation.
  * Never replace a known complete snapshot from that subset. */
 struct ld_layout_memory before_partial=m, after_partial;
 word(obj[2],11,2);
 ld_observe_process(&c);
 assert(!g_restore_ready);
 assert(ld_layout_load(LD_LAYOUT_FILE,&after_partial));
 assert(!memcmp(&before_partial,&after_partial,sizeof before_partial));
 word(obj[2],11,4);
 /* A rejected startup DTO may be followed by a valid but incomplete
  * orientation page list. It must not become the new durable layout. */
 uintptr_t dto_list=object(18), dto_array=object(19), dtos[]={object(20),object(21),object(22)};
 heap[18][0]=LD_CID_GROWABLE_LIST<<12; heap[19][0]=LD_CID_ARRAY<<12;
 word(dto_list,0xf,(uint32_t)dto_array); word(dto_list,0xb,4);
 for(int i=0;i<3;i++) {
  heap[20+i][0]=0xf26<<12;
  word(dto_array,0xf+4*i,(uint32_t)dtos[i]);
  word(dtos[i],7,(uint32_t)(source[i].id*2));
  word(dtos[i],0x1f,(uint32_t)(source[i].screen*2));
  word(dtos[i],0x23,(uint32_t)(source[i].x*2));
  word(dtos[i],0x27,(uint32_t)(source[i].y*2));
  word(dtos[i],0x17,(uint32_t)(source[i].sx*2));
  word(dtos[i],0x1b,(uint32_t)(source[i].sy*2));
  word(dtos[i],0x2b,(uint32_t)(-100*2));
 }
 struct ld_dart_context load_ctx=c; load_ctx.x[2]=dto_list;
 g_load_columns=4; g_load_rows=8; g_load_direction=0;
 struct ld_layout_memory before_rejected=m, after_rejected;
 ld_load_items(&load_ctx);
 assert(!g_load_prepared);
 word(obj[2],11,2); /* only one of two runtime pages has arrived */
 ld_observe_process(&c);
 assert(!g_restore_ready);
 assert(ld_layout_load(LD_LAYOUT_FILE,&after_rejected));
 assert(!memcmp(&before_rejected,&after_rejected,sizeof before_rejected));
 ld_process_mid(&c); assert(g_process_mid_next==g_orig_process_mid);

 /* Complete startup evidence clears the guard for this slot. */
 word(dto_list,0xb,6); word(obj[2],11,4);
 ld_load_items(&load_ctx);
 assert(g_load_prepared);
 g_initial_restore=0; g_initial_restore_mask=0; /* startup completed */
 /* Full HOME must not persist a requested target or bypass vendor transform
  * when a changed model is readonly. The surviving cells must remain intact. */
 struct ld_layout_memory before_ro,after_ro;
 assert(ld_layout_load(LD_LAYOUT_FILE,&before_ro));
 g_ld_dart_ro_state=2;g_ld_dart_ro_count=1;
 g_ld_dart_ro_start[0]=obj[15]-1;g_ld_dart_ro_end[0]=obj[15]+0x100;
 ld_observe_process(&c);ld_process_mid(&c);
 assert(!g_restore_ready&&g_process_mid_next==g_orig_process_mid);
 assert(ld_layout_load(LD_LAYOUT_FILE,&after_ro)&&!memcmp(&before_ro,&after_ro,sizeof before_ro));
 for(int i=0;i<3;i++){
  assert(ld_heap_i64(obj[12+i],0xb)==source[i].x&&ld_heap_i64(obj[12+i],0x13)==source[i].y);
  assert(ld_heap_i64(obj[15+i],0x37)==source[i].x&&ld_heap_i64(obj[15+i],0x3f)==source[i].y);
 }
 g_ld_dart_ro_count=0;
 assert(!g_restore_ready); ld_observe_process(&c); assert(g_restore_ready);
 for(int i=0;i<3;i++) {
  assert(ld_heap_i64(obj[12+i],11)==target[i].x && ld_heap_i64(obj[12+i],19)==target[i].y);
  assert(ld_heap_i64(obj[15+i],0x37)==target[i].x && ld_heap_i64(obj[15+i],0x3f)==target[i].y);
  assert(ld_heap_i64(obj[15+i],0x2f)==source[i].screen);
 }
 ld_process_mid(&c); assert(g_process_mid_next==(void *)g_process_resume);
 assert(ld_layout_load(LD_LAYOUT_FILE,&m) && m.active_direction==1 && m.count[1]==3);
 g_layout_hooks_ready=0; ld_observe_process(&c); ld_process_mid(&c); assert(g_process_mid_next==g_orig_process_mid);

 /* Verify Workstation initial_restore bitmask preserves initial=1 across -100 then -104,
  * and never mutates Normal Home LD_LAYOUT_FILE. */
 struct ld_layout_memory normal_before;
 assert(ld_layout_load(LD_LAYOUT_FILE,&normal_before));
 struct ld_layout_memory ws_desk={.columns=4,.rows=8,.active_direction=1,.count={2,2}};
 struct ld_layout_item ws_d_p[]={{201,5,0,6,1,1},{202,5,3,7,1,1}};
 struct ld_layout_item ws_d_l[]={{201,5,6,1,1,1},{202,5,7,2,1,1}};
 memcpy(ws_desk.items[0],ws_d_p,sizeof ws_d_p); memcpy(ws_desk.items[1],ws_d_l,sizeof ws_d_l);
 assert(ld_layout_save(LD_WS_DESK_LAYOUT_FILE,&ws_desk));

 struct ld_layout_memory ws_apps={.columns=4,.rows=8,.active_direction=1,.count={1,1}};
 struct ld_layout_item ws_a_p[]={{301,2,0,7,1,1}};
 struct ld_layout_item ws_a_l[]={{301,2,5,3,1,1}};
 memcpy(ws_apps.items[0],ws_a_p,sizeof ws_a_p); memcpy(ws_apps.items[1],ws_a_l,sizeof ws_a_l);
 assert(ld_layout_save(LD_WS_LAYOUT_FILE,&ws_apps));

 g_ws_is_laptop_mode=1; g_loaded_ws_known=1; g_loaded_is_ws=1;
 g_layout_hooks_ready=1; g_initial_columns=8; g_initial_rows=4; g_initial_direction=1;
 __atomic_store_n(&g_initial_restore_mask,3,__ATOMIC_RELEASE);
 __atomic_store_n(&g_initial_restore,2,__ATOMIC_RELEASE);

 /* 1) Desktop (-100) runs first; source already planned to 8x4, remembers ws_d_l and keeps initial=1 bit 2 */
 integer(obj[15],7,201); integer(obj[15],0x1f,1); integer(obj[15],0x27,1);
 integer(obj[15],0x2f,5); integer(obj[15],0x37,0); integer(obj[15],0x3f,2); integer(obj[15],0x47,-100);
 integer(obj[12],11,0); integer(obj[12],19,2);
 integer(obj[16],7,202); integer(obj[16],0x1f,1); integer(obj[16],0x27,1);
 integer(obj[16],0x2f,5); integer(obj[16],0x37,3); integer(obj[16],0x3f,3); integer(obj[16],0x47,-100);
 integer(obj[13],11,3); integer(obj[13],19,3);
 word(obj[2],11,2); word(obj[8],11,4);
 ld_observe_process(&c);
 assert(g_restore_ready);
 assert(ld_heap_i64(obj[12],11)==ws_d_l[0].x && ld_heap_i64(obj[12],19)==ws_d_l[0].y);
 assert(ld_heap_i64(obj[13],11)==ws_d_l[1].x && ld_heap_i64(obj[13],19)==ws_d_l[1].y);
 /* Bit 1 consumed, bit 2 (-104) MUST remain armed! */
 assert(__atomic_load_n(&g_initial_restore_mask,__ATOMIC_ACQUIRE)==2);
 assert(__atomic_load_n(&g_initial_restore,__ATOMIC_ACQUIRE)==2);

 /* 2) AllApps (-104) runs second with valid 8x4 remembered slot in items[1]; portrait items[0] must stay intact */
 word(obj[2],11,2); word(obj[8],11,2);
 integer(obj[17],7,301); integer(obj[17],0x1f,1); integer(obj[17],0x27,1);
 integer(obj[17],0x2f,2); integer(obj[17],0x37,0); integer(obj[17],0x3f,0); integer(obj[17],0x47,-104);
 word(obj[14],7,(uint32_t)obj[17]); integer(obj[14],11,0); integer(obj[14],19,0);
 word(obj[10],15,(uint32_t)obj[14]);
 ld_observe_process(&c);
 /* The page already fits the live grid, so nothing was rewritten and the
  * Launcher keeps its own placement pass. */
 assert(!g_restore_ready);
 assert(ld_heap_i64(obj[14],11)==0 && ld_heap_i64(obj[14],19)==0); /* AllApps untouched */
 /* Verify initial=1 prevented overwriting items[0] (4x8) of ws_apps */
 struct ld_layout_memory ws_apps_after;
 assert(ld_layout_load(LD_WS_LAYOUT_FILE,&ws_apps_after));
 assert(ws_apps_after.items[0][0].x==ws_a_p[0].x && ws_apps_after.items[0][0].y==ws_a_p[0].y);
 /* Normal Home file untouched */
 struct ld_layout_memory normal_after;
 assert(ld_layout_load(LD_LAYOUT_FILE,&normal_after));
 assert(memcmp(&normal_before,&normal_after,sizeof normal_before)==0);

 /* Live rotation reflows each page using the old reading order. The first
  * page fits both shapes, and the second has an old column outside 4x8. */
 word(obj[2],11,4); word(obj[8],11,4);
 word(obj[10],15,(uint32_t)obj[12]);
 const int landscape_x[]={1,2,7}, landscape_y[]={0,0,1};
 for(int i=0;i<3;i++) {
  integer(obj[15+i],7,401+i); integer(obj[15+i],0x1f,1); integer(obj[15+i],0x27,1);
  integer(obj[15+i],0x2f,i<2?2:3); integer(obj[15+i],0x47,-104);
  integer(obj[12+i],11,landscape_x[i]); integer(obj[12+i],19,landscape_y[i]);
  integer(obj[15+i],0x37,landscape_x[i]); integer(obj[15+i],0x3f,landscape_y[i]);
 }
 uintptr_t grid=obj[6];
 integer(grid,0x1b,8); integer(grid,0x23,4);
 c.x[2]=grid; ld_observe_orientation(&c);
 integer(obj[0],7,8); integer(obj[0],15,4);
 integer(grid,0x1b,4); integer(grid,0x23,8);
 ld_observe_orientation(&c);
 c.x[2]=obj[1]; c.x[3]=4; c.x[5]=8;
 ld_observe_process(&c);
 assert(g_restore_ready);
 for(int i=0;i<3;i++) {
  int x=i==1?1:0;
  assert(ld_heap_i64(obj[12+i],11)==x && ld_heap_i64(obj[12+i],19)==0);
  assert(ld_heap_i64(obj[15+i],0x37)==x && ld_heap_i64(obj[15+i],0x3f)==0);
  assert(ld_heap_i64(obj[15+i],0x2f)==(i<2?2:3));
 }

 /* A sparse Dart list in arbitrary storage order must pack according to
  * the visible reading order while preserving identity and page membership. */
 const int shapes[][3]={{8,4,9},{6,5,7}};   /* cols, rows, coprime stride */
 for(size_t s=0;s<sizeof shapes/sizeof shapes[0];s++) {
  const int sc=shapes[s][0], sr=shapes[s][1], stride=shapes[s][2], n=25;
  const int dc=sr, dr=sc;                    /* the transpose swaps the axes */
  assert(sc*sr>n);
  word(obj[2],11,2); word(obj[8],11,(uint32_t)(n*2));
  integer(obj[0],7,sc); integer(obj[0],15,sr);
  c.x[3]=dc; c.x[5]=dr;
  for(int i=0;i<n;i++) {
   uintptr_t model=object(18+2*i),cell=object(19+2*i);
   int slot=(i*stride)%(sc*sr), x=slot%sc, y=slot/sc;
   word(obj[10],15+i*4,(uint32_t)cell);
   word(cell,7,(uint32_t)model);
   integer(cell,0xb,x); integer(cell,0x13,y);
   integer(model,7,900+i); integer(model,0x1f,1); integer(model,0x27,1);
   integer(model,0x2f,4); integer(model,0x37,x); integer(model,0x3f,y);
   integer(model,0x47,-104);
  }
  ld_observe_process(&c); assert(g_restore_ready);
  for(int i=0;i<n;i++) {
   uintptr_t model=object(18+2*i),cell=object(19+2*i);
   int slot=(i*stride)%(sc*sr), rank=0;
   for(int j=0;j<n;j++) if((j*stride)%(sc*sr)<slot) rank++;
   int x=rank%dc, y=rank/dc;
   assert(x<dc && y<dr);
   assert(ld_heap_pointer(&c,obj[10],0xf+i*4)==cell);
   assert(ld_heap_i64(cell,0xb)==x && ld_heap_i64(cell,0x13)==y);
   assert(ld_heap_i64(model,0x37)==x && ld_heap_i64(model,0x3f)==y);
   assert(ld_heap_i64(model,7)==900+i && ld_heap_i64(model,0x2f)==4);
  }
  /* Once the controller has adopted the target grid, its placement is left alone. */
  integer(obj[0],7,dc); integer(obj[0],15,dr);
  ld_observe_process(&c); assert(!g_restore_ready);
 }

 /* Dense page built for 4 columns, widened to 8x4: it already fits, but must
  * spread in reading order instead of staying in the left columns. */
 {
  const int n=12;
  word(obj[2],11,2); word(obj[8],11,(uint32_t)(n*2));
  integer(obj[0],7,4); integer(obj[0],15,8);
  c.x[3]=8; c.x[5]=4;
  for(int i=0;i<n;i++) {
   uintptr_t model=object(18+2*i),cell=object(19+2*i);
   word(obj[10],15+i*4,(uint32_t)cell);
   word(cell,7,(uint32_t)model);
   integer(cell,0xb,i%4); integer(cell,0x13,i/4);
   integer(model,7,900+i); integer(model,0x1f,1); integer(model,0x27,1);
   integer(model,0x2f,4); integer(model,0x37,i%4); integer(model,0x3f,i/4);
   integer(model,0x47,-104);
  }
  ld_observe_process(&c); assert(g_restore_ready);
  for(int i=0;i<n;i++) {
   uintptr_t cell=object(19+2*i);
   assert(ld_heap_i64(cell,0xb)==i%8 && ld_heap_i64(cell,0x13)==i/8);
  }
 }

 /* Startup can carry positions already valid in the target grid alone. */
 ld_observe_process(&c); assert(g_restore_ready);
 assert(ld_heap_i64(object(19+2*7),0xb)==7);
 integer(object(18+2*7),0x37,0);
 ld_observe_process(&c); assert(!g_restore_ready);

 /* A gap fits live bounds, but cannot be retained. Test startup (stale 4-column
  * source) and steady-state independently, with a mismatched model as a control. */
 for(int steady=0;steady<=1;steady++) {
  integer(obj[0],7,steady?8:4); integer(obj[0],15,steady?4:8);
  for(int i=0;i<12;i++) {
   uintptr_t model=object(18+2*i),cell=object(19+2*i);
   int slot=i+(i>=3);
   integer(cell,0xb,slot%8); integer(cell,0x13,slot/8);
   integer(model,0x37,slot%8); integer(model,0x3f,slot/8);
  }
  ld_observe_process(&c); assert(g_restore_ready);
  for(int i=0;i<12;i++) {
   assert(ld_heap_i64(object(19+2*i),0xb)==i%8 && ld_heap_i64(object(19+2*i),0x13)==i/8);
   assert(ld_heap_i64(object(18+2*i),0x37)==i%8 && ld_heap_i64(object(18+2*i),0x3f)==i/8);
  }
 }
 /* Regression: stale stock 4x6 oldcols with 4x8 source items (y=0..7) moving to 8x4
  * must reflow all items on the same page instead of letting stock process_mid evict y>=4. */
 {
  const int n=24;
  word(obj[2],11,2); word(obj[8],11,(uint32_t)(n*2));
  integer(obj[0],7,4); integer(obj[0],15,6); /* stale stock 4x6 controller */
  c.x[3]=8; c.x[5]=4;
  for(int i=0;i<n;i++) {
   uintptr_t model=object(18+2*i),cell=object(19+2*i);
   word(obj[10],15+i*4,(uint32_t)cell);
   word(cell,7,(uint32_t)model);
   integer(cell,0xb,i%4); integer(cell,0x13,i/4);
   integer(model,7,900+i); integer(model,0x1f,1); integer(model,0x27,1);
   integer(model,0x2f,1); integer(model,0x37,i%4); integer(model,0x3f,i/4);
   integer(model,0x47,-104);
  }
  ld_observe_process(&c); assert(g_restore_ready);
  for(int i=0;i<n;i++) {
   uintptr_t cell=object(19+2*i),model=object(18+2*i);
   assert(ld_heap_i64(cell,0xb)==i%8 && ld_heap_i64(cell,0x13)==i/8);
   assert(ld_heap_i64(model,0x2f)==1);
  }
  /* Same-grid (oldcols==cols==8, oldrows==rows==4) with OOB y>=4 must still reflow! */
  integer(obj[0],7,8); integer(obj[0],15,4);
  for(int i=0;i<n;i++) {
   uintptr_t model=object(18+2*i),cell=object(19+2*i);
   integer(cell,0xb,i%4); integer(cell,0x13,i/4);
   integer(model,0x37,i%4); integer(model,0x3f,i/4);
  }
  ld_observe_process(&c); assert(g_restore_ready);
  for(int i=0;i<n;i++) {
   uintptr_t cell=object(19+2*i);
   assert(ld_heap_i64(cell,0xb)==i%8 && ld_heap_i64(cell,0x13)==i/8);
  }
 }
 /* CI265 rotation had 24 live roots and a known 25th 4x2 widget temporarily
  * absent. A proven subset must not run the stock four-column transform. */
 {
  g_grid_cols=8;g_grid_rows=4;g_ws_is_laptop_mode=0;g_loaded_ws_known=1;g_loaded_is_ws=0;
  g_initial_restore=g_initial_restore_mask=0;g_layout_hooks_ready=1;
  g_runtime_columns=4;g_runtime_rows=8;g_runtime_direction=g_rotation_direction=1;
  g_layout_startup_rejected[LD_SLOT_NORMAL_HOME]=0;
  struct ld_layout_memory full={.columns=8,.rows=4,.active_direction=0,.count={25,25}};
  c.x[3]=4;c.x[5]=8;
  integer(obj[0],7,8);integer(obj[0],15,4);
  word(obj[2],11,2);word(obj[8],11,48);
  for(int i=0;i<25;i++) {
   /* Widget on page 1, with 24 visible 1x1 siblings. */
   struct ld_layout_item a={102+i,1,i%8,i/8,1,1},b={102+i,1,i%4,i/4,1,1};
   if(i>=16 && i<24){a.x=(i-16)%4;a.y=2+(i-16)/4;}
   if(i==24){a=(struct ld_layout_item){126,1,4,2,4,2};b=(struct ld_layout_item){126,1,0,6,4,2};}
   full.items[0][i]=a;full.items[1][i]=b;
   uintptr_t model=object(18+2*i),cell=object(19+2*i);
   word(obj[10],15+i*4,(uint32_t)cell);word(cell,7,(uint32_t)model);
   integer(cell,0xb,a.x);integer(cell,0x13,a.y);integer(model,7,a.id);
   integer(model,0x1f,a.sx);integer(model,0x27,a.sy);
   integer(model,0x2f,1);integer(model,0x37,a.x);integer(model,0x3f,a.y);integer(model,0x47,-100);
  }
  /* Missing widget isn't in the live list. Don't invent it or move pages. */
  assert(ld_layout_memory_valid(&full));assert(ld_layout_save(LD_LAYOUT_FILE,&full));
  ld_observe_process(&c);ld_process_mid(&c);
  assert(g_restore_ready && g_process_mid_next==(void*)g_process_resume);
  struct ld_layout_memory retained;
  assert(ld_layout_load(LD_LAYOUT_FILE,&retained));
  assert(retained.active_direction==1 && retained.count[0]==25 && retained.count[1]==25);
  assert(!memcmp(retained.items,full.items,sizeof full.items));
  for(int i=0;i<24;i++) {
   uintptr_t model=object(18+2*i),cell=object(19+2*i);
   assert(ld_heap_i64(cell,0xb)==full.items[1][i].x && ld_heap_i64(cell,0x13)==full.items[1][i].y);
   assert(ld_heap_i64(model,0x37)==full.items[1][i].x && ld_heap_i64(model,0x3f)==full.items[1][i].y);
   assert(ld_heap_i64(model,0x2f)==1);
  }
  /* Rotate back while the same widget is still detached. Its remembered
   * geometry and every page remain intact rather than shrinking to 24 IDs. */
  integer(obj[0],7,4);integer(obj[0],15,8);c.x[3]=8;c.x[5]=4;
  g_runtime_columns=8;g_runtime_rows=4;g_runtime_direction=g_rotation_direction=0;
  ld_observe_process(&c);ld_process_mid(&c);
  assert(g_restore_ready&&g_process_mid_next==(void*)g_process_resume);
  assert(ld_layout_load(LD_LAYOUT_FILE,&retained)&&retained.active_direction==0);
  assert(retained.count[0]==25&&retained.count[1]==25&&!memcmp(retained.items,full.items,sizeof full.items));
  for(int i=0;i<24;i++){
   uintptr_t model=object(18+2*i),cell=object(19+2*i);
   assert(ld_heap_i64(cell,0xb)==full.items[0][i].x&&ld_heap_i64(cell,0x13)==full.items[0][i].y);
   assert(ld_heap_i64(model,0x37)==full.items[0][i].x&&ld_heap_i64(model,0x3f)==full.items[0][i].y);
  }
  /* A confirmed move can arrive after the last complete snapshot. In the
   * 8x4→4x8 rotation, 24 roots plus the reserved 4x2 rectangle still form a
   * complete valid old-grid layout. Preserve this live edit and the missing
   * root's slot, without allowing the stock 4-column occupancy pass. */
  struct ld_layout_item edited[25];memcpy(edited,full.items[0],sizeof edited);
  edited[2].x=full.items[0][7].x;edited[7].x=full.items[0][2].x;
  assert(ld_layout_valid(edited,25,8,4));
  for(int i=0;i<24;i++) {
   uintptr_t model=object(18+2*i),cell=object(19+2*i);
   integer(cell,0xb,edited[i].x);integer(cell,0x13,edited[i].y);
   integer(model,0x37,edited[i].x);integer(model,0x3f,edited[i].y);
  }
  integer(obj[0],7,8);integer(obj[0],15,4);c.x[3]=4;c.x[5]=8;
  g_runtime_columns=4;g_runtime_rows=8;g_runtime_direction=g_rotation_direction=1;
  ld_observe_process(&c);ld_process_mid(&c);
  assert(g_restore_ready&&g_process_mid_next==(void*)g_process_resume);
  assert(ld_layout_load(LD_LAYOUT_FILE,&retained)&&retained.active_direction==1);
  assert(retained.count[0]==25&&retained.count[1]==25);
  assert(!memcmp(retained.items[0],edited,sizeof edited));
  assert(!memcmp(retained.items[1],full.items[1],25*sizeof(struct ld_layout_item)));
  /* A rotation in the other direction must restore the newly observed edit. */
  integer(obj[0],7,4);integer(obj[0],15,8);c.x[3]=8;c.x[5]=4;
  g_runtime_columns=8;g_runtime_rows=4;g_runtime_direction=g_rotation_direction=0;
  ld_observe_process(&c);ld_process_mid(&c);
  assert(g_restore_ready&&g_process_mid_next==(void*)g_process_resume);
  for(int i=0;i<24;i++) {
   uintptr_t model=object(18+2*i),cell=object(19+2*i);
   assert(ld_heap_i64(cell,0xb)==edited[i].x&&ld_heap_i64(cell,0x13)==edited[i].y);
   assert(ld_heap_i64(model,0x37)==edited[i].x&&ld_heap_i64(model,0x3f)==edited[i].y);
  }
  assert(ld_layout_load(LD_LAYOUT_FILE,&retained)&&retained.active_direction==0);
  /* Identity and page/span membership still must match. A profile must not
   * be reconciled with an unrelated root or a moved/resized detached root. */
  struct ld_layout_memory candidate=retained;
  struct ld_layout_item bad_live[24],bad_target[24];
  memcpy(bad_live,edited,sizeof bad_live);
  for(int bad=0;bad<3;bad++) {
   memcpy(bad_live,edited,sizeof bad_live);candidate=retained;
   if(bad==0) bad_live[0].id=987654;
   if(bad==1) bad_live[0].screen=99;
   if(bad==2) bad_live[0].sx=2;
   assert(!ld_layout_rotation_subset(&candidate,bad_live,24,1,8,4,4,8,bad_target));
   assert(!memcmp(&candidate,&retained,sizeof retained));
  }
  /* Do not turn an overlap with the detached widget into a valid snapshot. */
  integer(obj[0],7,8);integer(obj[0],15,4);c.x[3]=4;c.x[5]=8;
  g_runtime_columns=4;g_runtime_rows=8;g_runtime_direction=g_rotation_direction=1;
  uintptr_t model=object(18),cell=object(19);
  integer(cell,0xb,4);integer(cell,0x13,2);integer(model,0x37,4);integer(model,0x3f,2);
  ld_observe_process(&c);ld_process_mid(&c);
  assert(!g_restore_ready&&g_process_mid_next==g_orig_process_mid);
  assert(ld_layout_load(LD_LAYOUT_FILE,&retained)&&retained.active_direction==0);
  assert(!memcmp(retained.items[0],edited,sizeof edited));
  /* Stale stock oldcols=6,oldrows=4 on 8x4->4x8 rotation must recover oldcols/oldrows
   * from the opposite custom grid instead of falling back to vendor _processScreenList. */
  {
   g_grid_cols=8;g_grid_rows=4;g_ws_is_laptop_mode=0;g_loaded_ws_known=1;g_loaded_is_ws=0;
   g_initial_restore=g_initial_restore_mask=0;g_layout_hooks_ready=1;
   g_runtime_columns=4;g_runtime_rows=8;g_runtime_direction=g_rotation_direction=1;
   g_layout_startup_rejected[LD_SLOT_NORMAL_HOME]=0;
   struct ld_layout_memory stale_m={.columns=8,.rows=4,.active_direction=0,.count={25,25}};
   memcpy(stale_m.items,full.items,sizeof stale_m.items);
   assert(ld_layout_save(LD_LAYOUT_FILE,&stale_m));
   /* Live list has all 25 items in 8x4 (x=0..7), but controller reports stale stock 6x4! */
   word(obj[2],11,2);word(obj[8],11,50);
   for(int i=0;i<25;i++) {
    uintptr_t model=object(18+2*i),cell=object(19+2*i);
    word(obj[10],15+i*4,(uint32_t)cell);word(cell,7,(uint32_t)model);
    struct ld_layout_item a=stale_m.items[0][i];
    integer(cell,0xb,a.x);integer(cell,0x13,a.y);integer(model,7,a.id);
    integer(model,0x1f,a.sx);integer(model,0x27,a.sy);
    integer(model,0x2f,a.screen);integer(model,0x37,a.x);integer(model,0x3f,a.y);integer(model,0x47,-100);
   }
   integer(obj[0],7,6);integer(obj[0],15,4); /* stale stock 6x4 */
   c.x[3]=4;c.x[5]=8;
   ld_observe_process(&c);ld_process_mid(&c);
   assert(g_restore_ready && g_process_mid_next==(void*)g_process_resume);
   /* Missing 1x1 icon during verified 4x8->8x4 rotation must also restore surviving icons. */
   word(obj[8],11,48); /* omit item 24 (make item 24 a 1x1 first in a fresh profile) */
   struct ld_layout_memory m1x1={.columns=8,.rows=4,.active_direction=1,.count={25,25}};
   for(int i=0;i<25;i++) {
    m1x1.items[0][i]=(struct ld_layout_item){200+i,1,i%8,i/8,1,1};
    m1x1.items[1][i]=(struct ld_layout_item){200+i,1,i%4,i/4,1,1};
   }
   assert(ld_layout_save(LD_LAYOUT_FILE,&m1x1));
   for(int i=0;i<24;i++) {
    uintptr_t model=object(18+2*i),cell=object(19+2*i);
    word(obj[10],15+i*4,(uint32_t)cell);word(cell,7,(uint32_t)model);
    struct ld_layout_item b=m1x1.items[1][i];
    integer(cell,0xb,b.x);integer(cell,0x13,b.y);integer(model,7,b.id);
    integer(model,0x1f,1);integer(model,0x27,1);
    integer(model,0x2f,1);integer(model,0x37,b.x);integer(model,0x3f,b.y);integer(model,0x47,-100);
   }
   integer(obj[0],7,4);integer(obj[0],15,8);c.x[3]=8;c.x[5]=4;
   g_runtime_columns=8;g_runtime_rows=4;g_runtime_direction=g_rotation_direction=0;
   ld_observe_process(&c);ld_process_mid(&c);
   assert(g_restore_ready && g_process_mid_next==(void*)g_process_resume);
   for(int i=0;i<24;i++) {
    uintptr_t cell=object(19+2*i);
    assert(ld_heap_i64(cell,0xb)==m1x1.items[0][i].x && ld_heap_i64(cell,0x13)==m1x1.items[0][i].y);
   }
   /* Corrupt/oversized widget (sx=6 > portrait cols=4) in live rotation must be
    * isolated so the 24 healthy 1x1 icons still rotate cleanly without vendor fallback. */
   unlink(LD_LAYOUT_FILE);
   word(obj[8],11,50); /* 25 items: 24 healthy 1x1 + 1 illegal 6x2 widget */
   for(int i=0;i<25;i++) {
    uintptr_t model=object(18+2*i),cell=object(19+2*i);
    word(obj[10],15+i*4,(uint32_t)cell);word(cell,7,(uint32_t)model);
    int sx=(i==24)?6:1, sy=(i==24)?2:1;
    int x=(i==24)?0:(i%8), y=(i==24)?0:(i/8);
    integer(cell,0xb,x);integer(cell,0x13,y);integer(model,7,300+i);
    integer(model,0x1f,sx);integer(model,0x27,sy);
    integer(model,0x2f,1);integer(model,0x37,x);integer(model,0x3f,y);integer(model,0x47,-100);
   }
   integer(obj[0],7,8);integer(obj[0],15,4);c.x[3]=4;c.x[5]=8;
   g_runtime_columns=4;g_runtime_rows=8;g_runtime_direction=g_rotation_direction=1;
   ld_observe_process(&c);ld_process_mid(&c);
   assert(g_restore_ready && g_process_mid_next==(void*)g_process_resume);
   struct ld_layout_memory iso_saved;
   assert(ld_layout_load(LD_LAYOUT_FILE,&iso_saved) && iso_saved.count[1]==24 && ld_layout_memory_valid(&iso_saved));
  }
 }
 unlink(LD_LAYOUT_FILE); unlink(LD_WS_LAYOUT_FILE); unlink(LD_WS_DESK_LAYOUT_FILE);
 (void)g_orig_orientation; (void)g_layout_mid_ready;
 free(heap);
 puts("PASS all pages and model coordinates mapped in one batch before vendor continuation");
}
