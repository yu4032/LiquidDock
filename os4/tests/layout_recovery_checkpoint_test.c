#include <assert.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "../native/layout_recovery_checkpoint.h"

static struct ld_layout_memory old, existing, disk;
static struct ld_layout_item seen[32];
int main(void) {
    old.columns=8; old.rows=4; old.active_direction=0; old.count[0]=32;
    for (int i=0;i<32;++i) {
        int x=i%8, y=i/8;
        old.items[0][i]=(struct ld_layout_item){100+i,10,x,y,1,1};
        seen[31-i]=old.items[0][i];
        if (x>=6) {
            int k=y*2+x-6;
            seen[31-i].screen=20; seen[31-i].x=k%6; seen[31-i].y=k/6;
        }
    }
    assert(ld_layout_suspect_stock_repage(&old,seen,32,0,8,4));
    assert(!ld_layout_suspect_stock_repage(&old,seen,31,0,8,4));
    assert(!ld_layout_suspect_stock_repage(&old,seen,32,1,8,4));
    assert(!ld_layout_suspect_stock_repage(&old,seen,32,0,6,4));
    seen[0].id=4000; assert(!ld_layout_suspect_stock_repage(&old,seen,32,0,8,4)); seen[0].id=131;
    seen[0].sx=2; assert(!ld_layout_suspect_stock_repage(&old,seen,32,0,8,4)); seen[0].sx=1;
    seen[0].x=7; assert(!ld_layout_suspect_stock_repage(&old,seen,32,0,8,4)); seen[0].x=1;
    seen[0].id=seen[1].id; assert(!ld_layout_suspect_stock_repage(&old,seen,32,0,8,4)); seen[0].id=131;
    existing=old; existing.count[0]=2;
    struct ld_layout_item small[2]={{100,10,1,0,1,1},{101,10,0,0,1,1}};
    assert(!ld_layout_suspect_stock_repage(&existing,small,2,0,8,4));
    existing.items[0][0].x=7;
    assert(!ld_layout_suspect_stock_repage(&existing,small,2,0,8,4)); /* outer icon, same-page edit */
    small[0].screen=30; assert(ld_layout_suspect_stock_repage(&existing,small,2,0,8,4)); /* ambiguous: stash only */
    existing.active_direction=1; existing.count[1]=2; existing.items[1][0]=(struct ld_layout_item){100,10,0,7,1,1};
    existing.items[1][1]=(struct ld_layout_item){101,10,0,0,1,1};
    assert(ld_layout_suspect_stock_repage(&existing,small,2,1,8,4));
    char dir[]="/tmp/ld-checkpoint-XXXXXX"; assert(mkdtemp(dir));
    char live[256], ck[256], linkpath[256], linkck[256];
    snprintf(live,sizeof live,"%s/home.bin",dir); snprintf(ck,sizeof ck,"%s/home.bin%s",dir,LD_RECOVERY_CHECKPOINT_SUFFIX);
    snprintf(linkpath,sizeof linkpath,"%s/other.bin",dir); snprintf(linkck,sizeof linkck,"%s/other.bin%s",dir,LD_RECOVERY_CHECKPOINT_SUFFIX);
    assert(ld_layout_save(live,&existing));    /* active path deliberately differs from guard */
    assert(ld_layout_preserve_recovery_checkpoint(live,&old)==1);
    assert(ld_layout_load(ck,&disk)&&!memcmp(&disk,&old,sizeof old));
    assert(ld_layout_load(live,&disk)&&!memcmp(&disk,&existing,sizeof existing));
    assert(ld_layout_preserve_recovery_checkpoint(live,&existing)==0);
    assert(ld_layout_load(ck,&disk)&&!memcmp(&disk,&old,sizeof old));
    assert(symlink(live,linkck)==0); assert(ld_layout_preserve_recovery_checkpoint(linkpath,&old)==-1);
    assert(ld_layout_load(live,&disk)&&!memcmp(&disk,&existing,sizeof existing));
    unlink(linkck);  /* concurrent creators must expose exactly one complete file */
    pid_t children[8];
    for (size_t i=0;i<8;++i) {
        children[i]=fork();assert(children[i]>=0);
        if (children[i]==0) {
            int result=ld_layout_preserve_recovery_checkpoint(linkpath,i%2?&existing:&old);
            _exit(result==1?1:result==0?0:2);
        }
    }
    int created=0;
    for (size_t i=0;i<8;++i) {
        int st=0;assert(waitpid(children[i],&st,0)==children[i] && WIFEXITED(st) && WEXITSTATUS(st)<=1);
        created+=WEXITSTATUS(st);
    }
    assert(created==1 && ld_layout_load(linkck,&disk));
    assert(!memcmp(&disk,&old,sizeof disk) || !memcmp(&disk,&existing,sizeof disk));
    unlink(linkck);
    FILE *bad=fopen(linkck,"wb"); assert(bad);
    assert(fwrite("not-a-checkpoint",1,16,bad)==16 && fclose(bad)==0);
    assert(ld_layout_preserve_recovery_checkpoint(linkpath,&old)==-1);
    assert(!ld_layout_load(linkck,&disk));
    unlink(linkck); old.count[0]=2000; assert(ld_layout_preserve_recovery_checkpoint(linkpath,&old)==-1);
    assert(access(linkck,F_OK)!=0);
    unlink(ck);unlink(live);assert(rmdir(dir)==0);
    puts("PASS stock-repage candidate, guarded membership/geometry and atomic immutable checkpoint");
}
