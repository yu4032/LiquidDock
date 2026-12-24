#ifndef LD_LAYOUT_MEMBERSHIP_PROVIDER_H
#define LD_LAYOUT_MEMBERSHIP_PROVIDER_H
/* Read only the vendor's existing ContentProvider projection on a worker.
 * native_entry includes sync_trigger.h before layout_load.h. Host fixtures
 * exercise the same membership transaction without needing Android JNI. */
#ifdef __ANDROID__
#include <jni.h>
#include <stdatomic.h>
static atomic_int g_layout_membership_worker_busy;
static int ld_layout_provider_exception(JNIEnv *env) {
    if(!(*env)->ExceptionCheck(env))return 0;
    (*env)->ExceptionClear(env);return 1;
}
static int ld_layout_provider_roots(int64_t *roots,size_t *out_n) {
    JavaVM *vm=(JavaVM*)atomic_load_explicit(&g_ld_jvm_ptr,memory_order_acquire);
    if(!vm)vm=ld_find_vm_from_maps();
    if(!vm)return 0;
    JNIEnv *env=NULL;int attach=0,ok=0,frame=0;
    jint rc=(*vm)->GetEnv(vm,(void**)&env,JNI_VERSION_1_6);
    if(rc==JNI_EDETACHED){if((*vm)->AttachCurrentThread(vm,&env,NULL)!=JNI_OK)return 0;attach=1;}
    else if(rc!=JNI_OK||!env)return 0;
    jobject cursor=NULL;jmethodID close_mid=NULL;
    if((*env)->PushLocalFrame(env,32)!=JNI_OK)goto done;
    frame=1;
    jclass at=(*env)->FindClass(env,"android/app/ActivityThread");
    if(!at||ld_layout_provider_exception(env))goto done;
    jmethodID current=(*env)->GetStaticMethodID(env,at,"currentApplication","()Landroid/app/Application;");
    if(!current||ld_layout_provider_exception(env))goto done;
    jobject app=(*env)->CallStaticObjectMethod(env,at,current);
    if(!app||ld_layout_provider_exception(env))goto done;
    jclass context=(*env)->FindClass(env,"android/content/Context");
    if(!context||ld_layout_provider_exception(env))goto done;
    jmethodID resolver_mid=(*env)->GetMethodID(env,context,"getContentResolver","()Landroid/content/ContentResolver;");
    if(!resolver_mid||ld_layout_provider_exception(env))goto done;
    jobject resolver=(*env)->CallObjectMethod(env,app,resolver_mid);
    if(!resolver||ld_layout_provider_exception(env))goto done;
    jclass uri_cls=(*env)->FindClass(env,"android/net/Uri");
    if(!uri_cls||ld_layout_provider_exception(env))goto done;
    jmethodID parse=(*env)->GetStaticMethodID(env,uri_cls,"parse","(Ljava/lang/String;)Landroid/net/Uri;");
    if(!parse||ld_layout_provider_exception(env))goto done;
    jstring uri_str=(*env)->NewStringUTF(env,"content://com.miui.home.launcher.settings/favorites");
    if(!uri_str||ld_layout_provider_exception(env))goto done;
    jobject uri=(*env)->CallStaticObjectMethod(env,uri_cls,parse,uri_str);
    if(!uri||ld_layout_provider_exception(env))goto done;
    jclass string_cls=(*env)->FindClass(env,"java/lang/String");
    if(!string_cls||ld_layout_provider_exception(env))goto done;
    jobjectArray projection=(*env)->NewObjectArray(env,3,string_cls,NULL);
    if(!projection||ld_layout_provider_exception(env))goto done;
    const char *names[]={"_id","container","extendContainer"};
    jstring columns[3];
    for(int i=0;i<3;i++){
        columns[i]=(*env)->NewStringUTF(env,names[i]);
        if(!columns[i]||ld_layout_provider_exception(env))goto done;
        (*env)->SetObjectArrayElement(env,projection,i,columns[i]);
        if(ld_layout_provider_exception(env))goto done;
    }
    jclass resolver_cls=(*env)->FindClass(env,"android/content/ContentResolver");
    if(!resolver_cls||ld_layout_provider_exception(env))goto done;
    jmethodID query=(*env)->GetMethodID(env,resolver_cls,"query","(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;");
    if(!query||ld_layout_provider_exception(env))goto done;
    jclass cursor_cls=(*env)->FindClass(env,"android/database/Cursor");
    if(!cursor_cls||ld_layout_provider_exception(env))goto done;
    close_mid=(*env)->GetMethodID(env,cursor_cls,"close","()V");
    if(!close_mid||ld_layout_provider_exception(env))goto done;
    jmethodID count_mid=(*env)->GetMethodID(env,cursor_cls,"getCount","()I");
    if(!count_mid||ld_layout_provider_exception(env))goto done;
    jmethodID index_mid=(*env)->GetMethodID(env,cursor_cls,"getColumnIndex","(Ljava/lang/String;)I");
    if(!index_mid||ld_layout_provider_exception(env))goto done;
    jmethodID next_mid=(*env)->GetMethodID(env,cursor_cls,"moveToNext","()Z");
    if(!next_mid||ld_layout_provider_exception(env))goto done;
    jmethodID type_mid=(*env)->GetMethodID(env,cursor_cls,"getType","(I)I");
    if(!type_mid||ld_layout_provider_exception(env))goto done;
    jmethodID long_mid=(*env)->GetMethodID(env,cursor_cls,"getLong","(I)J");
    if(!long_mid||ld_layout_provider_exception(env))goto done;
    cursor=(*env)->CallObjectMethod(env,resolver,query,uri,projection,NULL,NULL,NULL);
    if(!cursor||ld_layout_provider_exception(env))goto done;
    jint indexes[3];
    for(int i=0;i<3;i++){
        indexes[i]=(*env)->CallIntMethod(env,cursor,index_mid,columns[i]);
        if(indexes[i]<0||ld_layout_provider_exception(env))goto done;
    }
    jint count=(*env)->CallIntMethod(env,cursor,count_mid);
    if(count<=0||count>4096||ld_layout_provider_exception(env))goto done;
    size_t n=0;
    for(int i=0;i<count;i++){
        jboolean next=(*env)->CallBooleanMethod(env,cursor,next_mid);
        if(!next||ld_layout_provider_exception(env))goto done;
        jint id_type=(*env)->CallIntMethod(env,cursor,type_mid,indexes[0]);
        if(id_type!=1||ld_layout_provider_exception(env))goto done;
        jint container_type=(*env)->CallIntMethod(env,cursor,type_mid,indexes[1]);
        if(container_type!=1||ld_layout_provider_exception(env))goto done;
        jlong id=(*env)->CallLongMethod(env,cursor,long_mid,indexes[0]);
        if(id<0||ld_layout_provider_exception(env))goto done;
        jlong cont=(*env)->CallLongMethod(env,cursor,long_mid,indexes[1]);
        if(ld_layout_provider_exception(env))goto done;
        if(cont!=-100)continue;
        jint ext_type=(*env)->CallIntMethod(env,cursor,type_mid,indexes[2]);
        if((ext_type!=0&&ext_type!=1)||ld_layout_provider_exception(env))goto done;
        jlong ext=0;
        if(ext_type==1){ext=(*env)->CallLongMethod(env,cursor,long_mid,indexes[2]);if(ld_layout_provider_exception(env))goto done;}
        if(ext>0)continue;
        if(n==LD_LAYOUT_MAX_ITEMS||ld_layout_membership_has(roots,n,id))goto done;
        roots[n++]=id;
    }
    jboolean extra=(*env)->CallBooleanMethod(env,cursor,next_mid);
    if(extra||ld_layout_provider_exception(env)||!n)goto done;
    *out_n=n;ok=1;
done:
    (void)ld_layout_provider_exception(env);
    if(cursor&&close_mid){(*env)->CallVoidMethod(env,cursor,close_mid);if(ld_layout_provider_exception(env))ok=0;}
    if(frame)(void)(*env)->PopLocalFrame(env,NULL);
    if(attach)(*vm)->DetachCurrentThread(vm);
    return ok;
}
static void *ld_layout_membership_worker(void *arg) {
    struct ld_layout_membership_job *job=arg;
    int64_t *roots=calloc(LD_LAYOUT_MAX_ITEMS,sizeof *roots);size_t n=0;
    int read=roots&&ld_layout_provider_roots(roots,&n),applied=0;
    pthread_mutex_lock(&g_layout_io_lock);
    if(read)applied=ld_layout_membership_apply_locked(job,roots,n);
    pthread_mutex_unlock(&g_layout_io_lock);
    if(!applied)ld_blog("layout membership retained: provider_valid=%d provider_roots=%zu dto_roots=%zu",read,n,job->count);
    free(roots);free(job);
    atomic_store(&g_layout_membership_worker_busy,0);
    return NULL;
}
#endif
/* Called with layout lock after a successful DTO parse but failed coverage.
 * No Dart heap pointers survive the callback. A single worker avoids waiting
 * on provider initialization on the UI thread. */
static inline void ld_layout_membership_request_locked(int cols,int rows,
        const struct ld_layout_item *source,size_t n) {
#ifdef __ANDROID__
    if(!g_layout_membership_normal||!n||n>LD_LAYOUT_MAX_ITEMS||
       atomic_exchange(&g_layout_membership_worker_busy,1))return;
    struct ld_layout_membership_job *job=calloc(1,sizeof *job);
    int64_t *ids=malloc(n*sizeof *ids);
    if(job&&ids){
        for(size_t i=0;i<n;i++)ids[i]=source[i].id;
        if(ld_layout_membership_job_locked(job,cols,rows,ids,n)){
            pthread_t tid;
            if(!pthread_create(&tid,NULL,ld_layout_membership_worker,job)){
                pthread_detach(tid);free(ids);return;
            }
        }
    }
    free(ids);free(job);atomic_store(&g_layout_membership_worker_busy,0);
#else
    (void)cols;(void)rows;(void)source;(void)n;
#endif
}
#endif
