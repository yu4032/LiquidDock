#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include "../native/layout_memory.h"
#include "layout_host_fixture.h"
static char home_path[256], ws_apps_path[256], ws_desk_path[256];
#define LD_LAYOUT_FILE home_path
#define LD_WS_LAYOUT_FILE ws_apps_path
#define LD_WS_DESK_LAYOUT_FILE ws_desk_path
static int g_grid_cols=8,g_grid_rows=4,g_layout_hooks_ready=1;
static volatile int g_ws_is_laptop_mode=0;
int g_runtime_columns=8,g_runtime_rows=4,g_runtime_direction=0;
static int g_initial_restore,g_initial_columns,g_initial_rows,g_initial_direction;
void ld_blog(const char *fmt,...) { (void)fmt; }
#include "../native/layout_load.h"
#include "../native/layout_save.h"
#include "../native/layout_recovery_checkpoint.h"
static uint64_t (*heap)[64];
static uintptr_t obj(int i,unsigned cid){heap[i][0]=cid<<12;return (uintptr_t)&heap[i][0]+1;}
static void u32(uintptr_t p,int o,uint32_t n){memcpy((void *)(p+o),&n,4);}
static void smi(uintptr_t p,int o,int n){u32(p,o,(uint32_t)n*2);}
static struct ld_dart_context ctx;
static struct ld_layout_memory base,check;
static struct ld_layout_item stock[32],raw;
static uintptr_t list,array,dtos[32];
static void populate(const struct ld_layout_item *s,int n){
 smi(list,0xb,n);
 for(int i=0;i<n;i++){
   uintptr_t p=dtos[i];u32(array,0xf+4*i,(uint32_t)p);smi(p,7,s[i].id);smi(p,0x2b,-100);smi(p,0x2f,0);smi(p,0x17,s[i].sx);smi(p,0x1b,s[i].sy);smi(p,0x1f,s[i].screen);smi(p,0x23,s[i].x);smi(p,0x27,s[i].y);
 }
}
static void cold_load(void){g_load_prepared=g_initial_restore=g_initial_restore_mask=0;ld_load_items(&ctx);assert(ld_layout_load(LD_LAYOUT_FILE,&check));}
int main(void){
 char dir[]="/tmp/ld-cold-reflow-XXXXXX"; assert(mkdtemp(dir));
 char guard[300];
 snprintf(home_path,sizeof home_path,"%s/home.bin",dir);
 snprintf(ws_apps_path,sizeof ws_apps_path,"%s/apps.bin",dir);
 snprintf(ws_desk_path,sizeof ws_desk_path,"%s/desk.bin",dir);
 snprintf(guard,sizeof guard,"%s%s",home_path,LD_RECOVERY_CHECKPOINT_SUFFIX);
 heap=calloc(40,sizeof *heap); assert(heap);
 LD_REGISTER_FIXTURE(heap,40*sizeof *heap);
 list=obj(0,0x5c);array=obj(1,0x59);
 u32(list,0xf,(uint32_t)array);ctx.x[28]=list>>32;ctx.x[2]=list;
 base.columns=8;base.rows=4;base.active_direction=0;base.count[0]=32;
 int64_t ids[32];
 for(int i=0;i<32;i++){
   dtos[i]=obj(i+2,0xf26);int x=i%8,y=i/8;
   base.items[0][i]=(struct ld_layout_item){101+i,10,x,y,1,1};ids[i]=101+i;
   stock[i]=base.items[0][i];
   if(x>=6){int k=y*2+x-6;stock[i].screen=20;stock[i].x=k%6;stock[i].y=k/6;}
 }
 assert(ld_layout_save(LD_LAYOUT_FILE,&base));populate(stock,31);cold_load();
 printf("partial: prepared=%d old_snapshot_unchanged=%d missing_id_coverage=%d\n",g_load_prepared,!memcmp(&check,&base,sizeof base),ld_layout_batch_covers(&base,ids,31));
 assert(!g_load_prepared&&!memcmp(&check,&base,sizeof base));
 struct ld_layout_item edit[2]={base.items[0][0],base.items[0][1]};edit[0].x=1;edit[1].x=0;
 struct ld_layout_memory edited=base;
 assert(ld_layout_record_changes(&edited,edit,2));assert(ld_layout_save(LD_LAYOUT_FILE,&edited));
 populate(edited.items[0],32);cold_load();assert(ld_read_dto_item(&ctx,dtos[0],&raw));
 printf("legitimate same-page swap recorded before restart: restored_x=%d expected_x=1 pass=%d\n",raw.x,raw.x==1);assert(raw.x==1);
 assert(ld_layout_save(LD_LAYOUT_FILE,&base));populate(stock,32);cold_load();assert(g_load_prepared);
 int exact=0,old_overflow=0,moved_in_snapshot=0;
 for(int i=0;i<32;i++){assert(ld_read_dto_item(&ctx,dtos[i],&raw)); exact+=!memcmp(&raw,&base.items[0][i],sizeof raw);old_overflow+=raw.screen==20;moved_in_snapshot+=check.items[0][i].screen==20;}
 printf("stock 6x4 -> custom 8x4: all_ids=%d prepared=%d exact_restored=%d/32 still_on_second_page=%d durable_second_page=%d\n",ld_layout_batch_covers(&base,ids,32),g_load_prepared,exact,old_overflow,moved_in_snapshot);
 populate(stock,32);cold_load();int persisted=0;for(int i=0;i<32;i++)persisted+=check.items[0][i].screen==20;
 printf("next cold boot: durable_second_page=%d, checkpoint must preserve all original IDs and pages\n",persisted);
 /* When stock 6x4 overflowed an 8x4 page (screen 10 -> 20) and screen 10 is
    still live in the DB batch, authoritative recovery restores all 32 items
    (screen + x/y) from LiquidDock's snapshot while preserving the checkpoint. */
 assert(exact==32 && old_overflow==0 && persisted==0);
 assert(ld_layout_load(guard,&check) && !memcmp(&check,&base,sizeof base));
 /* If a remembered screen ID no longer exists in source[], recovery must fail
    closed and never assign an orphan screen ID. */
 struct ld_layout_item all_moved[32];
 for(int i=0;i<32;i++){all_moved[i]=stock[i];all_moved[i].screen=(i<24)?30:40;}
 struct ld_layout_item rec_out[32];
 assert(!ld_layout_recover_stock_repage(&base,all_moved,32,0,8,4,rec_out));
 /* A corrupt prior checkpoint must not be treated as successful preservation. */
 unlink(guard);
 FILE *bad=fopen(guard,"wb"); assert(bad);
 assert(fputs("invalid",bad)>=0 && fclose(bad)==0);
 assert(ld_layout_save(home_path,&base));
 populate(stock,32); cold_load();
 assert(!g_load_prepared && !memcmp(&check,&base,sizeof base));
 assert(ld_layout_startup_rejected_locked(LD_SLOT_NORMAL_HOME));
 unlink(guard); populate(stock,32); cold_load();
 assert(g_load_prepared && !ld_layout_startup_rejected_locked(LD_SLOT_NORMAL_HOME));
 assert(ld_layout_load(guard,&check) && !memcmp(&check,&base,sizeof base));
 /* Legacy -v3.bin (LDLAY02) with deleted stale IDs must auto-prune on startup,
    upgrade to canonical LDLAY03, and remove the obsolete -v3.bin file. */
 {
  char legacy_path[300];
  snprintf(legacy_path, sizeof legacy_path, "%s/home-v3.bin", dir);
  unlink(home_path); unlink(guard);
  struct legacy_v2 { int32_t columns,rows; uint32_t count[2]; struct ld_layout_item items[2][LD_LAYOUT_MAX_ITEMS]; };
  struct legacy_v2 *old = calloc(1, sizeof *old); assert(old);
  old->columns = 8; old->rows = 4; old->count[0] = 32; old->count[1] = 32;
  for (int i = 0; i < 32; i++) {
   old->items[0][i] = base.items[0][i];
   old->items[1][i] = (struct ld_layout_item){101+i, 10, i%4, i/4, 1, 1};
  }
  FILE *lf = fopen(legacy_path, "wb"); assert(lf);
  uint32_t lh = ld_layout_checksum(old, sizeof *old);
  assert(fwrite("LDLAY02", 1, 8, lf) == 8 && fwrite(&lh, 4, 1, lf) == 1 && fwrite(old, sizeof *old, 1, lf) == 1);
  fclose(lf); free(old);
  /* Live DB has 30 of the 32 items (2 uninstalled); startup must auto-prune & upgrade. */
  populate(base.items[0], 30);
  g_load_prepared = g_initial_restore = g_initial_restore_mask = 0;
  ld_load_items(&ctx);
  assert(g_load_prepared);
  assert(ld_layout_load(home_path, &check) && check.count[0] == 30 && check.count[1] == 30);
  assert(access(legacy_path, F_OK) != 0); /* legacy -v3.bin cleaned up */
 }
 unlink(guard); unlink(home_path); assert(rmdir(dir)==0);
 puts("PASS suspected stock re-page preserves the original full checkpoint across cold starts");
 return 0;
}
