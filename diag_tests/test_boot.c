#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../diag/boot.c"

typedef struct {
    char text[8192];
    unsigned used,opens,truncs,appends,fail_opens,open;
    unsigned fail_write,fail_close,short_write;
} Route;
static Route route[2];
static unsigned tick,create_fail,start_fail,join_fail,deleted;
static unsigned model_calls,app_calls,fw_calls;
static int (*entry)(SceSize,void *);
static void reset(void){
    memset(route,0,sizeof(route));tick=0;
    create_fail=start_fail=join_fail=deleted=0;
    model_calls=app_calls=fw_calls=0;entry=NULL;
    worker_id=-1;active=0;
}
int sceIoOpen(const char *path,int flags,int mode){
    unsigned i=!strcmp(path,PTV_BOOT_EF);
    Route *r=&route[i];
    (void)mode;
    assert(!strcmp(path,i?PTV_BOOT_EF:PTV_BOOT_MS));
    assert(!r->open);
    r->opens++;
    if(r->fail_opens){r->fail_opens--;return -5;}
    assert((flags&(PSP_O_WRONLY|PSP_O_CREAT))==(PSP_O_WRONLY|PSP_O_CREAT));
    if(flags&PSP_O_TRUNC){r->used=0;r->text[0]=0;r->truncs++;}
    else{assert(flags&PSP_O_APPEND);r->appends++;}
    r->open=1;
    return 10+(int)i;
}
int sceIoWrite(int fd,const void *p,unsigned n){
    Route *r=&route[fd-10];
    assert(r->open);
    if(r->fail_write){r->fail_write--;return -7;}
    if(r->short_write&&n>7)n=7;
    assert(r->used+n<sizeof(r->text));
    memcpy(r->text+r->used,p,n);r->used+=n;r->text[r->used]=0;
    return (int)n;
}
int sceIoClose(int fd){
    Route *r=&route[fd-10];
    assert(r->open);r->open=0;
    if(r->fail_close){r->fail_close--;return -9;}
    return 0;
}
unsigned sceKernelGetSystemTimeLow(void){return tick++;}
int sceKernelInitKeyConfig(void){app_calls++;return 0x987;}
int sceKernelGetModel(void){model_calls++;return 99;}
unsigned sceKernelDevkitVersion(void){fw_calls++;return 0xf0123456u;}
int sceKernelDelayThread(unsigned us){tick+=us;return 0;}
int sceKernelCreateThread(const char *name,int(*fn)(SceSize,void*),int priority,unsigned stack,unsigned attr,void *opt){
    (void)name;(void)priority;(void)stack;(void)attr;(void)opt;
    if(create_fail)return -1;
    entry=fn;return 3;
}
int sceKernelStartThread(int id,unsigned size,void*arg){(void)id;(void)size;(void)arg;return start_fail?-1:0;}
int sceKernelDeleteThread(int id){assert(id==3);deleted++;return 0;}
int sceKernelWaitThreadEnd(int id,void*timeout){assert(id==3&&timeout);return join_fail?-1:0;}
static void direct(void) {
    PtvBoot b;
    ptv_boot_init(&b,123);
    assert(ptv_boot_emit(&b,"TEST1",124,7,8,9)==3);
    assert(route[0].truncs==1&&route[1].truncs==1);
    assert(strstr(route[0].text,"M TEST1 0000007B 00000001"));
    assert(strstr(route[1].text,"E TEST1 0000007B 00000001"));
    assert(ptv_boot_emit(&b,"TEST2",125,0,0,0)==3);
    assert(route[0].truncs==1&&route[0].appends==1&&strstr(route[0].text,"TEST1"));
    assert(route[1].truncs==1&&route[1].appends==1&&strstr(route[1].text,"TEST2"));
}
int main(void){
    PtvBoot b;
    reset();direct();puts("PASS independent routes and sequence");
    reset();ptv_boot_init(&b,1);route[0].fail_opens=1;
    assert(ptv_boot_emit(&b,"FIRST",1,0,0,0)==2);
    assert(ptv_boot_emit(&b,"LATE",2,0,0,0)==3);
    assert(strstr(route[1].text,"FFFFFFFB"));
    assert(route[0].truncs==1&&strstr(route[0].text,"LATE"));
    puts("PASS ms0 late mount");
    reset();ptv_boot_init(&b,1);route[1].fail_opens=9;
    assert(ptv_boot_emit(&b,"FIRST",1,0,0,0)==1);
    assert(ptv_boot_emit(&b,"SECOND",2,0,0,0)==1);
    assert(strstr(route[0].text,"FFFFFFFB"));
    puts("PASS ef0 failure does not suppress ms0");
    reset();ptv_boot_init(&b,1);route[0].fail_opens=2;route[1].fail_opens=2;
    assert(!ptv_boot_emit(&b,"EARLY1",1,0,0,0));
    assert(!ptv_boot_emit(&b,"EARLY2",2,0,0,0));
    assert(ptv_boot_emit(&b,"RECOVER",3,0,0,0)==3);
    assert(strstr(route[0].text,"RECOVER")&&strstr(route[1].text,"RECOVER"));
    puts("PASS both routes initially unavailable");
    reset();ptv_boot_init(&b,1);route[0].short_write=1;
    assert(ptv_boot_emit(&b,"SHORT",1,0,0,0)==3);
    assert(strstr(route[0].text,"SHORT")&&route[0].text[route[0].used-1]=='\n');
    puts("PASS short writes");
    reset();ptv_boot_init(&b,1);route[0].fail_write=1;route[1].fail_close=1;
    assert(!ptv_boot_emit(&b,"FAULT",1,0,0,0));
    assert(ptv_boot_emit(&b,"AGAIN",2,0,0,0)==3);
    assert(route[0].truncs==1&&route[1].truncs==1);
    assert(strstr(route[0].text,"FFFFFFF9")&&strstr(route[0].text,"FFFFFFF7"));
    puts("PASS failed write or close preserves prior file and records error");
    reset();assert(!module_start(0,NULL));assert(entry&&!route[0].opens&&!route[1].opens);
    assert(!entry(0,NULL));assert(route[0].opens==9&&route[1].opens==9);
    assert(strstr(route[0].text,"WORKER_ENTRY")&&strstr(route[0].text,"DONE"));
    assert(strstr(route[0].text,"F0123456")&&app_calls==1&&model_calls==1&&fw_calls==1);
    assert(!module_stop(0,NULL)&&deleted==1);
    puts("PASS unrecognized app/model/fw still diagnosed; bounded worker");
    reset();create_fail=1;assert(module_start(0,NULL)==1&&!route[0].opens&&!deleted);
    assert(!module_stop(0,NULL));puts("PASS create failure");
    reset();start_fail=1;assert(module_start(0,NULL)==1&&deleted==1&&!route[0].opens);
    assert(!module_stop(0,NULL));puts("PASS start failure");
    reset();assert(!module_start(0,NULL));join_fail=1;
    assert(module_stop(0,NULL)==1&&!deleted&&worker_id==3);
    join_fail=0;assert(!module_stop(0,NULL)&&deleted==1&&worker_id==-1);
    puts("PASS stop timeout never deletes live thread");
    return 0;
}
