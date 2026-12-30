/* Host simulation of native calls, not a hardware model or compatibility proof. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <sys/mman.h>
#include <string.h>
#include "../native.c"
static volatile int g_running;
static unsigned int now, bankoff;
static int interlace, aspect, selects, refreshes, preset, no_effect, bad_fb, reject, late, switchbank, bad_geom, unknown, lcd, bad_display;
static int lines, ncols, format_flip, format_calls, reg_delay;
static const char *case_name;
#define CHECK(c) do {if(!(c)){fprintf(stderr,"FAIL %s: %s at %d\n",case_name,#c,__LINE__);exit(1);}}while(0)
static void put(unsigned int off,unsigned int val){*(volatile unsigned int*)(unsigned long)(LCDC_BASE+off)=val;}
static void bput(unsigned int off,unsigned int val){put(bankoff+off,val);}
static void base(void){
    bput(0,3);bput(4,1);bput(0x1c,720);bput(0x2c,interlace?479:480);
    bput(0x48,480);bput(0x4c,272);bput(0x44,bad_geom?119:120);bput(0x40,interlace?103:104);
    if(bankoff==0x100)put(0x180,0);
}
static void scaled(void){
    if(no_effect)return;
    bput(0x48,698);bput(0x4c,preset==5?480:360);bput(0x44,11);bput(0x40,preset==5?0:(interlace?59:60));
    if(bankoff==0x100){put(0x180,1);put(0x184,480);put(0x188,272);}
}
int sceDisplayGetMode(int *m,int *w,int *h){
    if(bad_display)return -1;
    if(unknown==2){*m=0x13;*w=512;*h=512;}
    else if(lcd){*m=0;*w=480;*h=272;}
    else if(interlace&&!late&&now<800000){*m=0xD1;*w=720;*h=503;}
    else{*m=interlace?0x6D1:0x2D2;*w=480;*h=272;}
    return 0;
}
int sceDisplayGetFrameBuf(void **f,int *s,int *p,int n){(void)n;*f=bad_fb?0:(void*)0x04000000;*s=512;*p=(format_flip&&g_refreshed&&format_calls++>0)?1:3;return 0;}
int sceRegOpenRegistry(struct RegParam*p,int m,REGHANDLE*h){(void)p;(void)m;*h=1;return 0;}
int sceRegOpenCategory(REGHANDLE h,const char*n,int m,REGHANDLE*c){(void)h;(void)n;(void)m;*c=2;return 0;}
int sceRegGetKeyValueByName(REGHANDLE c,const char*n,void*d,unsigned int l){(void)c;(void)n;(void)l;if(reg_delay)now+=(unsigned int)reg_delay;if(aspect<0)return -1;*(unsigned int*)d=(unsigned int)aspect;return 0;}
int sceRegCloseCategory(REGHANDLE c){(void)c;return 0;}
int sceRegCloseRegistry(REGHANDLE h){(void)h;return 0;}
int sceIoMkdir(const char*n,int m){(void)m;CHECK(strncmp(n,NATIVE_ROOT,strlen(NATIVE_ROOT))==0);return 0;}
SceUID sceIoOpen(const char*n,int f,int m){(void)f;(void)m;CHECK(strncmp(n,NATIVE_ROOT "/native_",strlen(NATIVE_ROOT "/native_"))==0);CHECK(strcmp(n+strlen(n)-10,"/trace.csv")==0);return 1;}
int sceIoWrite(SceUID id,const void*b,SceSize n){
    unsigned int i;int c=1;const char*p=b;(void)id;CHECK(n>0);CHECK(p[n-1]=='\n');
    for(i=0;i<n;i++)if(p[i]==',')c++;
    if(!lines)ncols=c;else CHECK(c==ncols);lines++;return (int)n;
}
int sceIoClose(SceUID id){(void)id;return 0;}
SceUID sceKernelCreateThread(const char*n,int(*p)(SceSize,void*),int a,int b,int c,void*d){(void)n;(void)p;(void)a;(void)b;(void)c;(void)d;return 1;}
int sceKernelStartThread(SceUID i,SceSize a,void*p){(void)i;(void)a;(void)p;return 0;}
int sceKernelDeleteThread(SceUID i){(void)i;return 0;}
int sceKernelWaitThreadEnd(SceUID i,void*p){(void)i;(void)p;return 0;}
unsigned int sceKernelGetSystemTimeLow(void){return now;}
int sceKernelDelayThread(unsigned int u){
    unsigned int prev=now;now+=u;
    if(interlace&&!late&&!unknown&&!bad_display&&prev<800000&&now>=800000){base();if(selects&&!reject)scaled();}
    if(switchbank&&selects&&bankoff==0x100){memset((void*)(unsigned long)LCDC_BASE,0,0x1000);bankoff=0;base();}
    return 0;
}
int sceLcdc_driver_451FE1A1(int p){selects++;preset=p;return reject?-1:0;}
int sceLcdc_driver_E9DBD35F(int m,int w,int h,int f){CHECK(!interlace&&m==1&&w==480&&h==272&&f==0);refreshes++;scaled();return 0;}
static void reset(const char*n,unsigned int bank,int i,int a){
    case_name=n;memset((void*)(unsigned long)LCDC_BASE,0,0x1000);
    now=0;bankoff=bank;interlace=i;aspect=a;selects=refreshes=preset=0;
    no_effect=bad_fb=reject=late=switchbank=bad_geom=unknown=lcd=bad_display=0;
    lines=ncols=format_flip=format_calls=reg_delay=0;g_running=1;g_bank=BANK_UNKNOWN;g_refreshed=0;g_early_interlace=0;g_aspect=-1;g_preset=0;g_select_return=g_refresh_return=g_hw_format=-1;g_row_count=0;
}
static void setup(void){
    if(unknown==1)return;
    base();
    if(interlace&&!late)bput(0x2c,503);
    if(lcd){bput(0x1c,480);bput(0x2c,272);}
    if(unknown==3){put(0,3);put(0x100,3);}
}
static void run(int ns,int nr,int kind){
    setup();int result=native_run(&g_running,0,interlace&&!late?0xd1:0x2d2);if(!bankoff&&!switchbank){ns=nr=0;kind=OTHER;}CHECK(selects==ns);CHECK(refreshes==nr);
    CHECK(g_row_count>0);CHECK(lines==(int)g_row_count+1);CHECK(ncols==41);
    CHECK(g_rows[g_row_count-1].event==FINISHED);
    CHECK(g_rows[g_row_count-1].kind==(unsigned int)kind);
    CHECK(result==(int)ptv_native_result(ns>0,kind==AV_I_SCALED||kind==AV_P_SCALED));
    if(ns)CHECK(preset==(aspect==0?5:1));
    if(bankoff==0 && !unknown && !bad_display)CHECK(g_rows[g_row_count-1].enabled==UNAVAILABLE);
    printf("PASS %s select=%d refresh=%d final_kind=%d rows=%u\n",case_name,selects,refreshes,kind,g_row_count);
}
int main(void){
    unsigned int bank;int i,a;
    void*p=mmap((void*)(unsigned long)LCDC_BASE,0x1000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
    if(p==MAP_FAILED){perror("mmap");return 2;}
    for(bank=0;bank<=0x100;bank+=0x100){
        for(i=0;i<2;i++)for(a=0;a<2;a++){
            char n[80];snprintf(n,sizeof(n),"%s 480%s %s",bank?"modern":"legacy",i?"i":"p",a?"4:3":"16:9");
            reset(n,bank,i,a);run(1,!i,i?AV_I_SCALED:AV_P_SCALED);
        }
        reset("invalid aspect",bank,0,-1);run(0,0,AV_P_BASE);
        reset("late interlace",bank,1,0);late=1;run(0,0,AV_I_BASE);
        reset("invalid framebuffer",bank,0,0);bad_fb=1;run(1,0,AV_P_BASE);
        reset("native selection error",bank,0,0);reject=1;run(1,0,AV_P_BASE);
        reset("native success but no geometry change 480p",bank,0,0);no_effect=1;run(1,1,AV_P_BASE);
        reset("native success but no geometry change 480i",bank,1,0);no_effect=1;run(1,0,AV_I_BASE);
        reset("unknown geometry",bank,0,0);bad_geom=1;run(0,0,OTHER);
        reset("internal LCD",bank,0,0);lcd=1;run(0,0,LCD);
        reset("unknown mode",bank,0,0);unknown=2;run(0,0,OTHER);
    }
    reset("all zero 480p",0,0,0);unknown=1;run(0,0,OTHER);
    reset("all zero early 480i",0,1,0);unknown=1;run(0,0,OTHER);
    reset("both banks active",0,0,0);unknown=3;run(0,0,OTHER);
    reset("both banks active early 480i",0,1,0);unknown=3;run(0,0,OTHER);
    reset("bank changes after select",0x100,0,0);switchbank=1;run(1,0,OTHER);
    reset("display API error",0,0,0);bad_display=1;run(0,0,OTHER);
    reset("format changes before native refresh",0x100,0,0);format_flip=1;run(1,0,AV_P_BASE);
    reset("early interlace deadline crossed by registry",0x100,1,0);reg_delay=650000;run(0,0,OTHER);
    reset("already scaled",0x100,0,0);setup();preset=5;scaled();
    CHECK(native_run(&g_running,0,0x2d2)==PTV_NATIVE_ALREADY_SCALED);
    CHECK(!selects&&!refreshes);
    puts("PASS Native already scaled result (no invocation)");
    /* Leave g_row_count, preset, flags and select/refresh state dirty. */
    reset("prior state reset",0x100,0,0);g_refreshed=g_early_interlace=1;g_row_count=12;g_select_return=77;
    run(1,1,AV_P_SCALED);
    return 0;
}
