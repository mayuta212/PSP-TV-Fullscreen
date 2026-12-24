#define HOST_TEST 1
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef struct { unsigned data[512]; } PspGeContext;
typedef struct {unsigned size;PspGeContext *context;unsigned numStacks;void *stacks;} PspGeListArgs;
typedef struct {void (*signal_func)(int,void*);void *signal_arg;void (*finish_func)(int,void*);void *finish_arg;} PspGeCallbackData;
#define PSP_GE_LIST_DONE 0
#define PSP_GE_LIST_CANCEL_DONE 4
#define PSP_SMEM_High 1
#define CACHED(x) ((void*)(uintptr_t)(x))
#define UNC(x) access_mem((uintptr_t)(x))
static void *access_mem(uintptr_t);
static uintptr_t lookup(unsigned);
static int sceKernelAllocPartitionMemory(int,const char*,int,unsigned,void*);
static int sceKernelFreePartitionMemory(int);
static void *sceKernelGetBlockHeadAddr(int);
static void sceKernelDcacheWritebackInvalidateRange(void *p,unsigned n);
static int sceKernelCreateSema(const char*,int,int,int,void*);
static int sceKernelWaitSema(int,int,unsigned*);
static int sceKernelSignalSema(int,int);
static int sceKernelDeleteSema(int);
static unsigned pspSdkSetK1(unsigned k){return k;}
static unsigned sceKernelCpuSuspendIntr(void){return 0;}
static void sceKernelCpuResumeIntr(unsigned x){(void)x;}
static int sceDisplayIsVblank(void);
#include "../main.c"
#undef memcpy
static Setter installed;
static Getter graft;
static int live,next,write_count,queue_count,restore_count;
static unsigned width=480,window=1;


static uint64_t time_us;
static unsigned sz,reads,resize_count,enqueue_count,freed,files,closed,nlog;
static int scenario,mode,app;
static int diag_case,diag_root,diag_writes,diag_mmio;
static int reg_reads,oldboard,matrix,aspect_test,native_calls,preset_calls,failcase;
static const char *setting;
int native_run(volatile int *run,unsigned t,unsigned sig,unsigned diagnostics){
 (void)diagnostics;
 (void)t;assert(*run&&!oldboard&&!choice&&(sig==0xd1||sig==0xd2));
 native_calls++;return 0;
}
int sceLcdc_driver_451FE1A1(int p){
 assert(oldboard&&p==(aspect_test?1:5)&&logfd<0);
 preset_calls++;return failcase==1?-1:0;
}
static uint64_t sim_limit=102000000u;
static int simulated_run(void){return time_us<sim_limit;}
static int ge_aspect(void){
 reg_reads++;if(matrix)return aspect_test;
 return scenario==62?-1:(scenario==60||scenario==61||scenario==63||scenario==68||scenario==147||scenario==148);
}
static char logdata[200000];
static _Alignas(64) unsigned char ram[ALLOC];
static _Alignas(64) unsigned char vram[HIGH];
static int token,has_sema,live_jobs;
static uint64_t ge_ready;
static int sceKernelCreateSema(const char*n,int a,int b,int c,void*p){
 (void)n;(void)a;(void)b;(void)c;(void)p;
 if(scenario==41)return -1;
 has_sema=1;return 11;
}
static int sceKernelDeleteSema(int id){assert(has_sema&&id==11&&!installed&&job<0);has_sema=0;return 0;}
static int sceKernelSignalSema(int id,int n){assert(id==11&&n==1&&has_sema);token=1;return 0;}
static int sceKernelWaitSema(int id,int n,unsigned*t){
 assert(id==11&&n==1&&has_sema);
 if((scenario==163||scenario==164)&&time_us>=20000000&&held&&waiting&&!zero_count){
  installed((void*)0x04000000,0,3,1);
  installed((void*)0x04000000,0,3,1);
 }
 if(scenario==47)return -5;
 while(!token&&*t>=100){sceKernelDelayThread(100);*t-=100;}
 if(!token)return (int)0x800201a8u;
 token=0;return 0;
}
static void sceKernelDcacheWritebackInvalidateRange(void *p,unsigned n){
 assert(p==ram&&n==ALLOC-64);
}
static void *access_mem(uintptr_t a){
 if(a>=0x4000000 && a<0x4400000){
  assert(sz==HIGH||a<OUT0);
  if(scenario==10 && a>=OUT0)a-=LOW;
  if(a<OUT0&&(scenario==50||scenario==51||(scenario==52&&time_us<13000000))){
   static unsigned char uniform[512*272*4];
   memset(uniform,scenario==51?0:255,sizeof(uniform));return uniform;
  }
  return vram+(a-0x4000000);
 }
 assert(a>=(uintptr_t)ram && a<(uintptr_t)ram+ALLOC);
 return (void*)a;
}
static int sceKernelAllocPartitionMemory(int p,const char*n,int t,unsigned s,void*v){
 (void)n;(void)v;assert(p==2&&t==1&&s==ALLOC);return scenario==13&&(!getenv("RECOVER_ALLOC")||time_us<5000000u)?-1:3;
}
static int sceKernelFreePartitionMemory(int id){assert(id==3&&job<0&&sz==LOW);freed++;return 0;}
static void *sceKernelGetBlockHeadAddr(int id){assert(id==3);return ram;}
unsigned sceKernelGetSystemTimeLow(void){return time_us;}
static int sceDisplayIsVblank(void){return !(scenario==48&&restore_count) && !(scenario==37&&!window) && scenario!=33 && time_us%16667<1100;}
static int menu_test(void){
 if(scenario>=169)return time_us>=20000000&&time_us<20500000;
 return (scenario>=167&&scenario<=172)&&time_us>=20000000&&time_us<24500000&&
  (time_us-20000000)%1500000<500000;
}
static int setter(void *p,int bw,int fmt,int sync){
 if(failcase==8&&time_us>=20000000&&time_us<20500000)assert(!"display write over foreign menu");
 if((scenario>=167&&scenario<=172)&&shadow&&calls)return (int)0x80000107;

 if(scenario>=158&&scenario<=162&&shadow){
  if(calls)return scenario==159?0:-1;
  assert(time_us>=27100000&&scenario!=160&&scenario!=162);
  assert(p==(void*)0x04088000&&bw==512&&fmt==3&&sync==1);
  if(scenario==161)return -1;
 }
 if(scenario==46&&!held)return -1;
 assert(sync==0||sync==1);
 if(output((uintptr_t)p)){
  assert(!uncertain);
  assert(held&&sz==HIGH&&bw==768&&sync==1&&fmt==0);
  assert((uintptr_t)p!=(unsigned)live);
  queue_count++;
  if(scenario==26||(scenario==81&&live))return -5;
  if(scenario!=30)next=(uintptr_t)p;
 }else{
  assert(width==480&&window==(failcase!=4));if(!p)assert(!bw&&(scenario==71||scenario==99));
  if(held){restore_count++;if(scenario==38||(scenario==31&&restore_count==1))return -7;}
  next=0;
 }
 return 0;
}
static Getter find_getter(void){return scenario==82?NULL:sceDisplayGetFrameBuf;}
static void patch_get(Getter a,Getter b){assert((graft?graft:sceDisplayGetFrameBuf)==a);graft=b==sceDisplayGetFrameBuf?NULL:b;}
static Setter find_setter(void){return scenario==29?NULL:setter;}
static void patch(Setter from,Setter to){
 assert((installed?installed:setter)==from);
 installed=to==setter?NULL:to;
}
static void put_reg(unsigned addr,unsigned v){
 assert((live||scenario==78)&&held&&sz==HIGH&&(sceDisplayIsVblank()||scenario==37));
 write_count++;
 if(addr==WIDTH_REG){assert(v==480||v==720);width=v;}
 else {assert(addr==(oldboard?0xbe140004u:0xbe140104u)&&v<=1);if(scenario!=32&&!(scenario==49&&v==1&&write_count==4))window=v;}
}
int sceKernelDelayThread(unsigned n){
 unsigned old=time_us/16667;
 time_us+=n;
 if(scenario==123&&time_us>=36000000u)writer_on=0;
 if(time_us/16667!=old){
  static int sent;
  if(!(scenario==80&&next&&old%2))live=next;
  if(menu_test()){window=1;width=480;return 0;}
  if((scenario>=167&&scenario<=172)&&shadow&&installed){
   installed((void*)0x04088000,512,3,0);return 0;
  }
  if(scenario==83&&time_us>=20000000){live=next=0;window=1;width=480;return 0;}
  if(scenario>=158&&scenario<=162&&time_us>=20000000&&entries==1){
   if(time_us<27000000){window=1;width=480;assert(!repair_calls);}
   if(shadow&&time_us>=20200000&&(time_us<27000000||scenario!=160)){
    if(scenario==162)installed((void*)0x04088004,512,3,1);
    else installed((void*)0x04088000,512,3,1);
   }
   if(!shadow&&time_us>=27000000&&recovering==0&&window)
    installed((void*)0x04088000,512,3,1);
   return 0;
  }
  if(scenario==157&&time_us>=20000000&&time_us<39500000&&!home_returns){
   window=1;width=480;
   if(time_us>21000000){
    assert(!held&&shadow&&!freed&&recovering&&entries==1);
    void *p=0;int pitch=0,fmt=-1;
    assert(!graft(&p,&pitch,&fmt,old%2)&&pitch==512&&fmt==3&&game_addr((uintptr_t)p,fmt));
    if(time_us>39400000)installed(p,pitch,fmt,1);
   }
   return 0;
  }
  if(scenario>=141&&scenario<=143&&time_us>=20000000&&
     (scenario==141||time_us<(scenario==142?26000000:44000000))){
   if(failcase!=8){window=1;width=480;}
   if(failcase==8 && time_us>20250000)assert(width==480&&window==1);
   if(time_us>=21000000)live=next=0;
   if(time_us>22500000)assert(!held&&!recovering&&home_returns==1&&entries==1);
   return 0;
  }
  if((scenario==112||scenario==114)&&time_us>=20000000&&(scenario==114||time_us<23500000)){window=1;width=480;return 0;}
  if(installed&&scenario!=28){
   static unsigned last_load;
   if((scenario==163||scenario==164)&&time_us>=19980000&&!zero_count)return 0;
   if(scenario==164&&zero_count&&time_us<20700000)return 0;
   if(scenario>=153&&scenario<=156&&time_us>=18000000&&time_us<38000000){
    assert(held&&entries==1);
    unsigned fmt=(time_us/1000000)%4;
    unsigned b=scenario==153?0x04000000:scenario==154?0x08800000:0x48800000;
    assert(!installed((void*)(uintptr_t)(b+(old%2)*0x88000),512,fmt,old%2));
    return 0;
   }
   if(scenario==116&&held&&time_us-last_load>5000000u&&time_us>16000000u){
    last_load=time_us;installed((void*)0x04000000,0,3,1);return 0;
   }
   if(scenario>=146&&scenario<=149&&fast_loads&&time_us<21200000&&proofs){
    assert(!held&&!live&&!next&&entries==1);
    if(scenario==147)installed((void*)0x04000000,0,3,1);
    if(scenario==149)installed((void*)0x04000004,512,3,1);
    return 0;
   }
   if(scenario==134&&!held&&fast_loads&&old%4)return 0;
   if(scenario==135&&held&&fast_ok&&entries==2&&time_us>21000000u){
    installed((void*)0x04000000,0,3,1);return 0;
   }
   if(scenario==106&&held&&lost&&entries==1)return 0;
   if(scenario==107&&held&&lost&&entries==1){installed((void*)0x04000000,0,3,1);return 0;}
   if(scenario==99&&waits==1&&!held&&proofs==1&&time_us<32000000){installed(NULL,0,0,1);return 0;}
   if(scenario==78&&time_us>=20000000&&time_us<20800000){
    live=next=0;
    return 0;
   }
   if(held&&live&&!window){
    void *ptr=0;int bw=0,f=0;
    assert(graft&&graft(&ptr,&bw,&f,0)==0&&bw==512&&!output((uintptr_t)ptr));
    assert(graft(&ptr,&bw,&f,1)==0&&bw==512&&!output((uintptr_t)ptr));
    if(time_us>=20000000&&time_us<20800000){
     if(!sent++){
      if(scenario==165||scenario==166){
       installed((void*)0x04000000,0,3,1);
       installed((void*)0x04000000,0,3,1);
       if(scenario==166)assert(installed((void*)0x04000004,512,3,1)<0);
       return 0;
      }
      if(scenario==69||scenario==70||(scenario>=134&&scenario<=136)||(scenario>=146&&scenario<=149)||scenario==152){installed((void*)0x04000000,0,3,1);return 0;}
      if(scenario==71){installed(NULL,0,0,1);return 0;}
      if(scenario==72){assert(installed((void*)0x4000004,512,3,0)<0);return 0;}
      if(scenario==73){assert(installed((void*)0x04178010,512,3,1)<0);return 0;}
     }
     if(scenario>=69&&scenario<=73)return 0;
    }
    if(scenario==40&&time_us>17000000&&time_us<28000000)return 0;
    if(scenario==76&&time_us>20000000){installed((void*)0x4000000,512,1,1);return 0;}
   }
   if((scenario==47&&held)||(scenario==59&&old%2))return 0;
   installed((void*)(uintptr_t)(old%2?0x4000000:0x4088000),512,scenario==35?0:scenario==74?1:scenario==75?2:3,scenario==77?0:1);
  }
 }
 return 0;
}
int sceKernelGetModel(void){return diag_case? (diag_case==1?8:4) : (oldboard||scenario==2)?2:3;}
int sceSysregGetTachyonVersion(void){return oldboard?0x00600000:scenario==3?1:0x810000;}
unsigned sceKernelDevkitVersion(void){return scenario==4?0x06060000:scenario==140?0x06060110:0x06060010;}
int sceKernelInitKeyConfig(void){return app;}
int sceKernelCreateThread(const char*a,int(*b)(SceSize,void*),int c,unsigned d,unsigned e,void*f){
 (void)a;(void)b;(void)c;(void)d;(void)e;(void)f;return 1;}
int sceKernelStartThread(int a,unsigned b,void*c){(void)a;(void)b;(void)c;return 0;}
int sceKernelWaitThreadEnd(int a,void*b){(void)a;(void)b;return 0;}
int sceKernelDeleteThread(int a){(void)a;return 0;}
int sceDisplayGetVcount(void){
 static int frozen;
 if(scenario==42&&enqueue_count>=3){
  if(!frozen)frozen=time_us/16667;
  return frozen;
 }
 return time_us/16667;
}
static int wide_mode(void){return app==0x100||time_us<(scenario==137?5300000:scenario==138?5580000:scenario==139?21200000:scenario==145?123000000:1800000);}
int sceDisplayGetMode(int*m,int*w,int*h){
 *m=(scenario==5||(scenario==83&&time_us>=20000000))?0:wide_mode()?(mode==0x6d1?0xd1:0xd2):mode;
 *w=wide_mode()?720:480;*h=wide_mode()?(mode==0x6d1?503:480):272;return 0;
}
static unsigned base_fb(void){if(scenario==39||scenario==41)return 0x4000000;return 0x4000000u+((sceDisplayGetVcount()&1)?0x88000:0);}
int sceDisplayGetFrameBuf(void **p,int*s,int*f,int sync){
 *p=(void*)(uintptr_t)((sync&&scenario==8)?OUT0:base_fb());
 *s=wide_mode()?768:512;*f=scenario==35?0:scenario==74?1:scenario==75?2:3;
 if(sync?next:live){*p=(void*)(uintptr_t)(sync?next:live);*s=768;*f=0;}
 return 0;
}
uint32_t mock_mmio(uint32_t a){
 if(diag_case){diag_mmio++;assert(0); }
 static int injected;
 if(oldboard){
  if(a==0xbe140100)return failcase==3?3:0;
  assert(a<0xbe140100||a>=0xbe141000);
  assert(a!=0xbc100058&&a!=0xbc100060);
  if(a==0xbe14001c)return failcase==2&&!wide_mode()?2040:2160;
  if(a==0xbe14002c)return wide_mode()&&mode==0x6d1?503:480;
  if(a==0xbe140048)return wide_mode()||failcase==6?1440:698;
  if(a==0xbe14004c)return wide_mode()||failcase==6?272:aspect_test?360:480;
  if(a==0xbe140040)return wide_mode()?0:aspect_test?60:0;
  if(a==0xbe140044)return wide_mode()||failcase==7?0:219;
  if(failcase==8&&time_us>=20000000&&time_us<20500000&&
     (a==0xbe140008||a==0xbc800104))return 1;
  if(a==0xbe140008)return live||(!wide_mode()&&scenario==35)?1:0;
  if(a==0xbc800104&&!wide_mode()&&scenario==35)return 1;
  if(a>=0xbe140000&&a<0xbe140100)a+=0x100;
 }
 if(scenario>=169&&a==0xbc800100&&menu_verified==1&&proofs==2&&!held&&!waits){
  if(scenario==172)return 0x0bbbc000;
  if(scenario==171||injected++<8)return base_fb()^0x88000u;
 }
 if(scenario==152&&a==0xbc800100&&proofs==1&&!held&&!injected++){
  return base_fb()^0x88000u;
 }
 if(menu_test()){switch(a){case 0xbe140108:case 0xbc800104:return 2;case 0xbc800100:return oldboard?0x0ba00000:0x0bbbc000;case 0xbc80010c:return 512;}}
 if((scenario==157||(scenario>=158&&scenario<=162))&&time_us>=20000000&&time_us<(scenario==157?39400000:27000000)){
  switch(a){case 0xbe140108:case 0xbc800104:return 2;case 0xbc800100:return oldboard?0x0ba00000:0x0bbbc000;case 0xbc80010c:return 512;}
 }
 if((scenario==112||scenario==114||(scenario>=141&&scenario<=143))&&time_us>=20000000&&time_us<20500000){
  switch(a){case 0xbe140108:case 0xbc800104:return 2;case 0xbc800100:return oldboard?0x0ba00000:0x0bbbc000;case 0xbc80010c:return 512;}
 }
 reads++;assert(scenario!=2&&scenario!=3&&scenario!=4&&scenario!=5);
 int w=wide_mode();
 switch(a){
 case 0xbe140108:
  if(!live)return 0;
  if(scenario==88)return 2;
  if(scenario==69||scenario==70||scenario==78||scenario==60||scenario==61||scenario>=87)return 1;
  return 0;
 case 0xbe140150:return live && (scenario==84||(scenario==85&&queue_count==1&&time_us%16667<1100&&live_jobs==0&&missed<2));
 case 0xbe1401a4:return 0;
 case 0xbe140100:return 3;
 case 0xbe140104:return w?0:window;
 case 0xbe14011c:return 720;
 case 0xbe14012c:return w?480:(mode==0x6d1?479:480);
 case 0xbe140140:return w?0:mode==0x6d1?103:104;
 case 0xbe140144:return w?0:120;
 case 0xbe140148:return w?698:480;
 case 0xbe14014c:return w?480:272;
 case 0xbe140180:return (scenario==144&&time_us>1960000&&time_us<2200000)||scenario==6||(scenario==44&&live_jobs>1&&live);
 case 0xbe1401a0:return mode==0x6d1?7:0;
 case 0xbe1401b0:if(live&&(scenario==86||scenario==90))return 9;return mode==0x6d1?3:1;
 case 0xbc800100:return live?(unsigned)live:scenario==20?0:base_fb();
 case 0xbc800104:if(scenario==89&&live)return 2;return live?(scenario==79?99:1):0;
 case 0xbc800108:return w?720:scenario==7?0:width;
 case 0xbc80010c:return live?(scenario==27?512:768):w?768:512;
 default:return 0;
 }
}
static const char *cfg_text;
static unsigned cfg_offset;
int sceIoRead(int fd,void*buf,unsigned n){
 assert(fd==777);
 if(scenario==128)return -1;
 if(scenario==129){memset(buf,' ',n);return n;}
 unsigned len=strlen(cfg_text)-cfg_offset;
 if(len>n)len=n;
 if(len>3)len=3;
 memcpy(buf,cfg_text+cfg_offset,len);cfg_offset+=len;return len;
}
int sceIoOpen(const char*p,int f,int m){
 if(strstr(p,"PSPTVFullscreen_DIAG.txt")){
  if(diag_case && diag_case!=3 && !strncmp(p,diag_root?"ef0:":"ms0:",4))return ++files;
  return -2;
 }
 if(diag_case){assert(strstr(p,"PSPTVFullscreen_DIAG/")&&strstr(p,"trace.txt")&&!strncmp(p,diag_root?"ef0:":"ms0:",4));return ++files;}
 if(!strcmp(p,CONFIG_PATH)){
  assert(f==PSP_O_RDONLY);
  if(matrix){if(failcase==5)time_us+=2100000u;cfg_text=setting;files++;return 777;}
  if(scenario==124)return -2;
  cfg_text=scenario==125?"filter=bilinear\n":scenario==126?"FILTER = NEAREST\r\n":scenario==127?"filter=invalid":"filter=hsharp";
  if(scenario==0||scenario==1||scenario==121)cfg_text="filter=3";
  if(scenario>=146)cfg_text=(scenario==147||scenario==155)?"filter=2":scenario==156?"filter=1":"filter=3";
  if(scenario>=130&&scenario<=132){
   static char cfg[4096];FILE *fp=fopen("../PSPTVFullscreen.cfg","rb");assert(fp);
   size_t n=fread(cfg,1,sizeof(cfg),fp);assert(n<sizeof(cfg)&&feof(fp));fclose(fp);
   assert(!memcmp(cfg,"filter=0",8));char *lp=strstr(cfg,"log=0");if(lp)lp[4]='1';cfg[7]=scenario==130?'3':'0'+scenario-130;cfg_text=cfg;
  }
  if(scenario==136)cfg_text="filter=2";
  if(scenario==133)cfg_text="filter=4 # invalid";
  files++;return 777;
 }
 (void)f;(void)m;if(strstr(p,"TRACE_ONLY")){if(scenario==9)return ++files;return scenario==19?-5:-2;}
 if((scenario==122||scenario==123)&&strstr(p,"status")){
  assert(strstr(p,files==1?"status01.txt":files==2?"status19.txt":"status00.txt"));return ++files;
 }
 assert(strstr(p,"PSPTVFullscreen_LOG")&&strstr(p,"trace.txt"));return ++files;
}
int sceIoClose(int a){closed++;return a==777&&scenario==136?-1:0;}
int sceIoMkdir(const char*p,int m){(void)p;(void)m;return 0;}
int sceIoWrite(int fd,const void*p,unsigned n){
 assert(!held);(void)fd;if(diag_case==4&&++diag_writes>10)return -1;if(scenario==11)return -1;if(n>23)n=23;
 assert(nlog+n<sizeof(logdata));memcpy(logdata+nlog,p,n);nlog+=n;logdata[nlog]=0;return n;
}
static unsigned get_size(void){return sz;}
static int set_size(int s){
 assert(!live&&!next&&!held&&job<0);resize_count++;
 if(scenario==12&&s==HIGH)return -5;
 sz=s;return 0;
}
static unsigned unsets,last_tag;
static PspGeCallbackData *cbptr;
static int register_cb(PspGeCallbackData *c){
 assert(!cbptr&&c->finish_func&&!c->signal_func);
 if(scenario==103)return -4;
 cbptr=c;return 5;
}
static int unregister_cb(int id){
 assert(id==5&&job<0&&!held&&!installed&&cbptr);
 if(++unsets==1&&scenario==104)return -1;
 cbptr=NULL;return 0;
}
static int idle(int a){assert(a==1);
 if(scenario==105&&live_jobs==10&&time_us<ge_ready+5000)return 1;
 return scenario==14?1:0;}
static int poll_ge(int id,int t){
 static int count;
 assert(id==7&&t==1);
 if(scenario==117&&live_jobs==869&&!count++)return 4;
 if(scenario==119&&live_jobs==869&&time_us<ge_ready+400000u&&state4_recovered==0)return 4;
 if(scenario==120&&live_jobs==869)return 4;
 if(scenario>=100&&time_us>=ge_ready){
  if(cbptr&&scenario!=102)cbptr->finish_func(last_tag-(scenario==101),NULL);
  if(held&&live_jobs>=697&&live_jobs<=699&&scenario<=103)return (int)0x80000100;
  if(held&&live_jobs==10&&scenario==105)return (int)0x80000100;
  if(held&&live_jobs==10&&(scenario==106||scenario==107)){ack=0;return (int)0x80000100;}
  if(held&&live_jobs==10&&scenario==108)return 4;
 }
 if(live_jobs&&scenario==54&&time_us<13000000)return 1;
 if(scenario>=94&&scenario<=96&&live_jobs>=697&&live_jobs<=708&&
    ((held&&entries==1)||(scenario==95&&waits==1)||scenario==96))return (int)0x80000100;
 if((scenario==91&&live_jobs==930)||(scenario==92&&live_jobs>=10)||
    (scenario==93&&live_jobs&&live_jobs%6==0))return (int)0x80000100;
 if(scenario==97&&time_us>22000000&&time_us<53000000)return (int)0x80000100;
 if(scenario==98&&live_jobs>=300&&held&&entries<=5)return (int)0x80000100;
 if(scenario==99&&live_jobs>=700&&held&&entries==1)return (int)0x80000100;
 if(live_jobs&&scenario==55)return 4;
 if(live_jobs&&scenario==56)running=0;
 if(scenario==43){int phase=count++%5;return phase<2?1:phase<4?2:0;}
 if(scenario==45)return (int)0x80000100;
 return scenario==16?1:scenario==17?4:time_us<ge_ready?2:0;}
#include "sharp_checks.h"
#include "grid.h"
static int enqueue(const void*p,void*s,int cb,PspGeListArgs*a){
 assert(sz==HIGH&&p==ram+(sharp?SH_LIST:0)&&!s&&cb==(cbptr?5:-1)&&a->context==(void*)(ram+4096));
 if(cbptr){assert(!ack);last_tag=last_tag==65535?1:last_tag+1;}
 assert((sharp?sl[finish_at]:g_list[g_finish_idx])==CMD(15,cbptr?last_tag:0));
 if(sharp)verify_sharp_commands();
 enqueue_count++;
 if(scenario==15)return -1;
 unsigned dest=0x04000000u+((sharp?sl[g_list_fb_idx]:g_list[g_list_fb_idx])&0xffffffu);
 assert(output(dest)&&dest!=(unsigned)live&&dest!=(unsigned)next);
 int pattern=!sharp&&g_list[g_list_tex_idx+3]==CMD(0xb8,0x404);
 assert(g_list[g_list_tex_idx+6]==CMD(0xc6,requested==NEAREST&&!pattern?0:0x101));
 assert(job<0);
 assert(sizeof(Vtx)==16&&ALLOC==15936&&reg_reads>=(oldboard?2:1));
 assert(g_list[g_list_tex_idx+7]==CMD(0xc7,0x101));
 assert(g_list[g_list_tex_idx+10]==CMD(0x12,VT_TEX));
 assert(g_list[g_list_tex_idx+13]==CMD(4,(6u<<16)|(pattern?2:requested==NEAREST?30:102)));
 assert((unsigned)(g_finish_idx+2)*4<=VTXOFF);
 if(!pattern){
  assert(out_w==720&&left_x==0&&out_h+2*top_y==480);
  if(enqueue_count==2||enqueue_count==4)verify_grid();
 }
 assert(g_list[g_list_fb_idx+2]==CMD(0xd2,0));
 uint16_t *dst=(void*)(vram+dest-0x04000000u);
 unsigned addr=(g_list[g_list_tex_idx]&0xffffffu)|((g_list[g_list_tex_idx+1]&0xf0000u)<<8);
 if(sharp){
  unsigned t=g_list_tex_idx;addr=(sl[t]&0xffffffu)|((sl[t+1]&0xf0000u)<<8);
  assert(stream_addr(addr,sl[t+2]&255));
 }
 if(pattern){
  assert(addr==PHYS(ram+TEXOFF)&&g_list[g_list_tex_idx+3]==CMD(0xb8,0x404));
  unsigned *texture=(void*)(ram+TEXOFF);
  for(unsigned y=0;y<32;y++)for(unsigned x=0;x<32;x++){
   unsigned u=15*(2*x+1),i=u/64,f=u%64;
   unsigned c=((texture[i]&255)*(64-f)+(texture[i+1]&255)*f)/64;
   dst[(y+top_y)*768+left_x+x]=scenario==18?0:scenario==36?(x<16?0:0xffff):((c>>3)|((c>>2)<<5)|((c>>3)<<11));
  }
 }else{
  if(!sharp)assert(stream_addr(addr,g_list[g_list_tex_idx+2]&255)&&g_list[g_list_tex_idx+3]==CMD(0xb8,0x909));
  if(held){
   assert(live&&width==720&&!window);
   live_jobs++;
   if(scenario==57||(scenario==0&&getenv("REJECT_ONCE")&&live_jobs==10))return -2;
   ge_ready=time_us+(scenario==58||scenario==111||(scenario==110&&sharp)||
     (scenario==109&&live_jobs==10)?39000:scenario==113?20000:scenario==115&&sharp?32000:7000);
   if(scenario==0&&getenv("DELAY_ONCE")&&live_jobs==10)ge_ready=time_us+105000;
   return 7;
  }
  ge_ready=time_us+7000;
  for(unsigned y=0;y<out_h;y++)for(unsigned x=0;x<out_w;x++)
   dst[(y+top_y)*768+left_x+x]=0x1234;
  if(scenario==150)dst[top_y*768+767]=1;
  if(scenario==151)dst[top_y*768+left_x+out_w]=1;
  if(scenario==68)dst[(top_y-1)*768+42]=1;
 }
 return 7;
}
static uintptr_t lookup(unsigned n){
 if(scenario==21)return 0;
 switch(n){
 case 0x1F6752AD:return (uintptr_t)get_size;
 case 0x5BAA5439:return (uintptr_t)set_size;
 case 0x03444EB4:return (uintptr_t)poll_ge;
 case 0xB287BD61:return (uintptr_t)idle;
 case 0xA4FC06A4:return scenario>=100?(uintptr_t)register_cb:0;
 case 0x05DB22CE:return scenario>=100?(uintptr_t)unregister_cb:0;
 case 0xAB49E76A:return (uintptr_t)enqueue;
 default:abort();
 }
}
static int parse_filter(const char *buf,unsigned n){
 Config s={.mode=-1};
 for(unsigned i=0;i<n&&!s.err;i++)cfg_byte(&s,(unsigned char)buf[i]);
 cfg_finish(&s);return s.err?-1:s.mode;
}
static void config_tests(void){
 const char *a="# comment\r\nFiLtEr = 2 # ok\n";
 for(int b=0;b<2;b++){
  Config s={.mode=-1};
  cfg_byte(&s,b?254:255);cfg_byte(&s,b?255:254);
  for(unsigned i=0;a[i];i++){cfg_byte(&s,b?0:a[i]);cfg_byte(&s,b?a[i]:0);}
  cfg_finish(&s);assert(!s.err&&s.mode==2);
 }
 assert(parse_filter("filter=\n2",9)<0);
 assert(parse_filter("\xff\xfe\x32",3)<0);
 assert(parse_filter("filter=2\r\n",10)==2);
 assert(parse_filter("# comment",9)<0);
 assert(parse_filter("filter=2\0",9)<0);
 assert(parse_filter("filter=2\nlog=0",14)==2);
 assert(parse_filter("log=1\nfilter=3",14)==3);
 assert(parse_filter("filter=2\nlog=2",14)<0);
}
#include "exp08.h"
int main(int argc,char**argv){
 if(argc==3&&!strcmp(argv[1],"diag")){
  diag_case=atoi(argv[2]);diag_root=diag_case==2;app=diag_root?0x100:0x200;mode=0x2d2;sz=LOW;
  worker(0,0);assert(!bank&&!diag_mmio&&!native_calls&&!preset_calls&&!enqueue_count&&!write_count&&!resize_count&&files==closed);
  assert(module_stop(0,0)==0);
  if(diag_case==3)assert(!files&&!nlog&&!time_us);
  else if(diag_case==4)assert(time_us<180000000u&&io_errors);
  else {unsigned count=0;for(char *p=logdata;(p=strstr(p,"\nROW "));p+=5)count++;assert(count==721&&time_us==179750000u&&strstr(logdata,"FINISHED"));}
  puts("PASS unsupported API-only diagnostic");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"replay"))return replay03();
 if(argc==2&&!strcmp(argv[1],"format04")){
  bank=2;held=recovering=1;game_window=1;
  for(unsigned fmt=0;fmt<4;fmt++){
   memset(&initial_row,0,sizeof(initial_row));
   initial_row.mode=0x2d2;initial_row.mask=15;initial_row.reg[0]=3;
   initial_row.fmt=initial_row.pfmt=fmt;
   initial_row.reg[2]=initial_row.dma[1]=(fmt+1)%4;
   Row r=initial_row;r.w=480;r.h=272;r.fmt=r.pfmt=0;
   r.fb=r.pending=r.dma[0]=OUT0;r.stride=r.pstride=r.dma[3]=768;
   r.reg[2]=r.dma[1]=1;r.reg[1]=1;r.dma[2]=480;
   assert(owned(&r,OUT0));
   r.reg[1]=0;r.dma[2]=720;assert(owned(&r,OUT0));
   r.dma[0]=0x0bbbc000;assert(!owned(&r,OUT0));r.dma[0]=OUT0;
   r.dma[3]=512;assert(!owned(&r,OUT0));r.dma[3]=768;
   r.reg[3]^=1;assert(!owned(&r,OUT0));r.reg[3]^=1;
   if(initial_row.reg[2]!=1){r.dma[1]=2;assert(!owned(&r,OUT0));r.dma[1]=1;
    held=0;assert(!owned(&r,OUT0));held=1;}
  }
  puts("PASS 04g format transition matrix");return 0;
 }

 assert(argc==2||argc==6);scenario=atoi(argv[1]);
 if(argc==6){
  matrix=1;oldboard=atoi(argv[2]);setting=argv[3];aspect_test=atoi(argv[4]);failcase=atoi(argv[5]);
  if(failcase==4)window=0;
 }
 mode=scenario==169||scenario==167||scenario==158||scenario==154||scenario==157||scenario==146||scenario==147||scenario==152||scenario==112||scenario==137||scenario==141||scenario==143?0x2d2:scenario>=94||scenario==91||scenario==87||scenario==69||scenario==75||scenario==61||scenario==63||scenario==59||scenario==1||scenario==39||scenario==25?0x6d1:0x2d2;
 app=scenario==22||scenario==25?0x100:scenario==24?0x300:0x200;
 sz=scenario==23?HIGH:LOW;
 memset(vram,0x35,sizeof(vram));
 for(unsigned j=0;j<LOW;j++)vram[j]=(j&128)?0xa8:0x35;
 if(scenario==121)sim_limit=4800000000ULL;
 if(scenario==145)sim_limit=160000000u;
 if(scenario==118)sim_limit=1200000000u;
 if(scenario==116)sim_limit=160000000u;
 if(scenario==123){
  writer_on=1;progress_thread(0,NULL);
  assert(files==2&&files==closed&&!writer_errors);
  puts("PASS 123 periodic writer schedule");return 0;
 }
 if(scenario==122){
  assert(progress_save(1,0)&&progress_save(2,1)&&files==closed&&files==2);
  assert(progress_save(20,0)&&progress_save(21,0)&&files==closed);
  assert(strstr(logdata,"00000002 00000001")&&strstr(logdata,"req38 req55")&&strstr(logdata,"show38 show55"));
  logfd=1;
  for(unsigned i=0;i<200000;i++)out("A");
  assert(trace_bytes==TRACE_CAP-16384u);
  trace_final=1;out("FINAL");drain();assert(strstr(logdata,"FINAL"));
  puts("PASS 122 periodic slots and log cap");return 0;
 }
 worker(0,0);
 if(getenv("DELAY_ONCE"))assert(ge_pending==1&&bridged>=1&&entries==1&&confirms>100&&freed);
 if(scenario==132)config_tests();
 if(matrix){
  if(getenv("TRACE"))puts(logdata);
  if(scenario==142||scenario==143)assert(entries==2&&home_returns==1&&!repair_calls&&!menu_verified);
  if(scenario==69||scenario==70)assert(entries==2&&resumes==1);
  int cfg=atoi(setting+7);
  if(strstr(setting,"log=0"))assert(!diagnostics&&!nlog&&files==1&&writer_id<0);
  assert(choice==(unsigned)cfg&&files==closed);
  if(!oldboard&&!cfg)assert(native_calls==1&&!enqueue_count&&!write_count&&!reg_reads&&sz==LOW);
  else if((failcase>=1&&failcase<=3)||failcase==5||failcase==6||failcase==7){
   assert(!native_calls&&!write_count&&!enqueue_count&&sz==LOW&&preset_calls==(failcase<=2||failcase>=6));
  }else{
   assert(!native_calls&&preset_calls==oldboard&&requested==(unsigned)(cfg==3?0:cfg));
   assert(entries&&confirms>100&&freed&&width==480&&window==(failcase!=4)&&sz==LOW&&!held&&!installed);
  }
  printf("PASS %s %s %s aspect=%d case=%d native=%d sessions=%u restores=%u\n",oldboard?"03g":"04g",mode==0x6d1?"480i":"480p",setting,aspect_test,failcase,native_calls,entries,restores);return 0;
 }
 if(scenario==124||scenario==127||scenario==128||scenario==129||scenario==133||scenario==136){
  const char *err=scenario==124?"OPEN":scenario==128?"READ":scenario==129?"TOO_LARGE":scenario==136?"CLOSE":"INVALID";
  assert(cfg_err&&!strcmp(err,cfg_err)&&native_calls==1&&!enqueue_count&&!write_count&&files==closed);
  if(getenv("REJECT_ONCE"))assert(ge_rejected==1&&bridged>=1&&entries==1&&confirms>10);
 printf("PASS %d CFG %s -> Auto\n",scenario,err);return 0;
 }
 assert(queued_us<=stats.sum&&stats.queued<=stats.timed);
 if(requested==HSHARP)assert(!filters[0].visible);
 assert(mean_us(5000000000ULL,100000)==50000);
 assert(files==closed);
 if(getenv("TRACE"))puts(logdata);
 if((scenario>=160&&scenario<=162)||scenario==16||scenario==17||scenario==55||scenario==83||scenario==114||scenario==120){
  assert(sz==HIGH&&!freed&&!held&&!installed&&!graft);
  assert(strstr(logdata,"CLEANUP_DEFERRED"));
 }else{
  assert(!installed&&!graft&&!held&&!live&&!next&&!recovering&&width==480&&window==1);
  if(scenario!=23)assert(sz==LOW);
 }
 if(scenario>=169){
  assert(menu_verified==1&&entries==2&&resumes==1&&freed&&proofs==5);
  assert((strstr(logdata,"MENU_SKEW us")!=NULL)==(scenario!=172));
  if(scenario<=170)assert(!waits&&fast_ok==1&&load_resets==1);
  else assert(waits==1&&!fast_ok);
 }else if(scenario>=167&&scenario<=168){
  printf("visits=%u repairs=%u entries=%u waits=%u fast=%u ",menu_verified,repair_calls,entries,waits,fast_ok);
  assert(menu_verified==3&&entries==4&&repair_verified==3&&fast_ok==3&&!waits&&freed);
 }else if(scenario==165||scenario==166){
  assert(zero_count==2&&entries==2&&freed&&resumes==1);
  if(scenario==165)assert(fast_ok==1&&!waits);
  else assert(!fast_ok&&waits==1);
 }else if(scenario==163||scenario==164){
  assert(zero_count==2&&!waits&&freed);
  if(scenario==163)assert(gap_bridges==1&&entries==1);
  else assert(fast_loads==1&&fast_ok==1&&entries==2&&strstr(logdata,"BREAK kind"));
 }else if(scenario>=158&&scenario<=162){
  assert(ext_count&&strstr(logdata,"EXTERNAL_COUNTS")&&strstr(logdata,"STALE_BEGIN"));
  if(scenario<=159){
   assert(freed&&resumes==1&&entries==2&&repair_calls==1&&repair_verified==1);
   assert(strstr(logdata,"NATIVE_REPAIR")&&strstr(logdata,"EXTERNAL_RELEASED"));
   assert(scenario==159?!ext_failed:ext_failed>0);
  }else assert(((scenario==161)?repair_calls>1:repair_calls==0)&&!repair_verified&&!resumes&&!freed);
 }else if(scenario==157){
  assert(shadow_reads&&ext_count&&external_timeouts==1&&home_waits==1&&home_returns==1);
  assert(!shadow&&freed&&entries==2&&resumes==1&&strstr(logdata,"EXTERNAL_STILL_WAITING"));
 }else if(scenario>=153&&scenario<=156){
  assert(!stream_addr(0x0bbbc000,2)&&!stream_addr(OUT0,0)&&!stream_addr(0x88800000,0));
  assert(!stream_addr(0x09fffff0,3)&&!stream_addr(0x08800004,0)&&!stream_addr(0x08800000,4));
  assert(seen_formats==15&&entries==1&&restores==1&&!resumes&&!waits&&freed);
  assert(scenario==153?ram_shown==0:ram_shown>500);
 }else if(scenario==152){
  assert(load_resets==1&&proofs==4&&fast_ok==1&&!waits&&rearm_us<900000&&freed);
 }else if(scenario>=150){
  assert(!first_request&&freed&&strstr(logdata,"BUFFER_CHECK addr edgeErrors"));
 }else if(scenario>=146){
  printf("resets=%u waits=%u rearmUs=%u proofs=%u ",load_resets,waits,rearm_us,proofs);
  assert(freed&&entries==2&&entries==restores&&strstr(logdata,"PROOF_GAP"));
  if(scenario==149)assert(!load_resets&&waits==1&&!fast_ok);
  else{
   assert(fast_ok==1&&!waits&&load_resets&&load_resets<=5&&proofs==load_resets+3);
   assert(rearm_us>1150000&&rearm_us<1750000);
   if(scenario==147)assert(out_w==720&&out_h==360);
   else assert(out_w==720&&out_h==(scenario==148?360:480));
  }
 }else if(scenario>=137){
  printf("first_us=%u releases=%u noSubmit=%u resumes=%u ",first_request,home_returns,without_submit,resumes);
  if(scenario==145)assert(first_request>122000000u&&freed&&entries==restores);
  else assert(first_request&&freed&&entries==restores);
  if(scenario==137)assert(first_request>=5550000&&first_request<6000000);
  if(scenario==138)assert(first_request>=5830000&&first_request<6300000);
  if(scenario==139)assert(first_request>=21450000&&first_request<22000000);
  if(scenario==140)assert(fw==0x06060110&&entries==1&&confirms>1000);
  if(scenario>=141&&scenario<=143){
   assert(home_waits==1&&home_returns==1&&without_submit==1&&!external_timeouts);
   assert(strstr(logdata,"EXTERNAL_BEGIN")&&strstr(logdata,"EXTERNAL_RELEASED"));
   if(scenario==141)assert(!resumes&&entries==1);
   else assert(resumes==1&&entries==2);
  }
  if(scenario==144)assert(first_request>2450000);
 }else if(scenario==136){assert(!requested&&strstr(logdata,"CFG_RESULT CLOSE"));}
 else if(scenario>=130&&scenario<=133){
  unsigned want=scenario==133?0:scenario-130;
  assert(requested==want&&sharp==(want==HSHARP)&&filters[sharp].visible>700&&freed);
  assert(strstr(logdata,scenario==133?"CONFIG filter valid 00000000 00000000":scenario==130?"CONFIG filter valid 00000000 00000001":scenario==131?"CONFIG filter valid 00000001 00000001":"CONFIG filter valid 00000002 00000001"));
  const char bom[]="\xef\xbb\xbf# note\r\n 2 # nearest";
  assert(parse_filter(bom,sizeof(bom)-1)==2&&parse_filter("1",1)==1&&parse_filter("0",1)==0);
  assert(parse_filter("filter=1\nfilter=2",17)<0);
 }else if(scenario>=134){
  assert(fast_ok==1&&freed&&resumes>=1);
  if(scenario==134)assert(proof_us>=300000u&&proof_us<500000u);
  if(scenario==135)assert(fast_early==1&&waits>=1);
 }else if(scenario>=124){
  assert(requested==(scenario==126?NEAREST:BILINEAR)&&!sharp&&filters[1].visible==0);
  assert(confirms>1000&&filters[0].visible==confirms&&entries==1&&freed);
  assert(show_n==confirms-1&&gap_n>1000&&show_sum&&gap_sum);
  assert(strstr(logdata,scenario==126?"NEAREST scratchBytes":"BILINEAR scratchBytes"));
  assert(strstr(logdata,scenario==126?"CONFIG filter valid 00000002 00000001":scenario==125?"CONFIG filter valid 00000000 00000001":"CONFIG filter valid 00000000 00000000"));
 }else if(scenario>=116){
  if(scenario==120){assert(state4_pending&&job>=0&&cbptr&&restores==1&&!freed);}
  else {
   assert(freed&&entries==restores&&!cbptr&&!recovering);
   if(scenario==121)assert(entries==1&&time_us>=4800000000ULL&&wraps==4&&serial==matches&&confirms>280000&&elapsed_sum>0xffffffffULL);
   if(scenario==116)assert(entries>20&&fast_loads>=20);
   if(scenario==117)assert(state4_jobs==1&&state4_recovered==1&&entries==1&&confirms>1000);
   if(scenario==118)assert(wraps==1&&matches==serial&&serial>70000&&confirms>70000);
   if(scenario==119)assert(state4_jobs==1&&state4_recovered==1&&entries==2&&confirms>1000);
  }
 }else if(scenario==114){
  assert(home_waits==1&&!home_returns&&!resumes&&entries==1&&recovering&&!freed&&external_timeouts==1&&strstr(logdata,"EXTERNAL_DEFERRED"));
 }else if(scenario>=100){
  assert(!cbptr&&cbid<0&&freed&&entries==restores&&ngeo&&strstr(logdata,"FINISH tagged"));
  assert(unsets==(scenario==103?0u:scenario==104?2u:1u));
  if(scenario==109)assert(drop_reused==1&&bridged==1&&sharp&&entries==1&&confirms>700);
  if(scenario==110)assert(drop_reused>=2&&sharp&&over_reuse&&filters[0].visible==0&&entries>=2);
  if(scenario==111)assert(drop_reused>=4&&sharp&&!filters[0].visible&&entries>=2&&over_reuse);
  if(scenario==112)assert(home_waits==1&&home_returns==1&&resumes==1&&entries==2&&confirms>700);
  if(scenario==115)assert(sharp&&over_slow&&filters[0].visible==0&&entries>=2);
  if(scenario==113)assert(sharp&&filters[1].visible>2000&&stats.skipped>2000);
  if(scenario==100)assert(salvaged==3&&!lost&&matches==serial&&entries==1&&confirms>700);
  if(scenario>=101&&scenario<=103)assert(!salvaged&&!matches&&lost==3&&bridged==1&&entries==1&&confirms>700);
  if(scenario==104)assert(matches==serial&&serial>700);
  if(scenario==105)assert(salvaged==1&&stats.max>=12000&&entries==1);
  if(scenario==106)assert(expired==1&&lost==1&&entries==2);
  if(scenario==107)assert(!expired&&lost==1&&entries==2&&zero_count);
  if(scenario==108)assert(!salvaged&&confirms>9&&state4_recovered==1);
 }else if(scenario>=97){
  assert(confirms>(scenario==98?300u:700u)&&entries==restores&&freed&&strstr(logdata,"FINAL MODULE_STOP"));
  if(scenario==97)assert(entries==2&&waits>=3&&proofs==3&&resumes==1);
  if(scenario==98)assert(lost>=35&&entries==6&&resumes==5&&proofs==15&&burst==0);
  if(scenario==99)assert(entries==2&&proofs>=4&&waits>=2);
 }else if(scenario>=94){
  assert(lost>=7&&peak_streak==lost&&expired==1&&stats.submitted==stats.complete+lost&&restores==entries);
  assert(strstr(logdata,"NATIVE_WAIT us"));
  if(scenario==96)assert(entries==1&&waits>=4&&prime_retries+1==waits&&strstr(logdata,"FINAL NATIVE_WINDOW_END"));
  else assert(entries==2&&resumes==1&&waits==(scenario==95?2u:1u)&&confirms>700&&strstr(logdata,"FINAL MODULE_STOP"));
 }else if(scenario>=91){
  assert(shown[0]+shown[1]==stats.complete+1&&restores==1);
  assert(stats.submitted==stats.complete+lost);
  if(scenario==91)assert(lost==1&&peak_streak==1&&confirms>930&&strstr(logdata,"FINAL MODULE_STOP"));
  if(scenario==92)assert(lost>=7&&peak_streak==lost&&expired==1&&waits>=4&&strstr(logdata,"FINAL NATIVE_WINDOW_END"));
  if(scenario==93)assert(lost==12&&peak_streak==1&&strstr(logdata,"FINAL NATIVE_WINDOW_END"));
 }else if(scenario==87){
  assert(shown[0]>100&&shown[1]>100&&entries==1&&restores==1&&raw565==1);
  assert(strstr(logdata,"basicDiff extDiff sysDiff 00000000 00000000 00000000 00000004 00000000 00000000"));
  assert(strstr(logdata,"FINAL MODULE_STOP"));
 }else if(scenario==85){assert(missed==2&&shown[1]>100&&strstr(logdata,"BEFORE_SWITCH"));}
 else if(scenario==83){assert(entries==1&&delayed&&strstr(logdata,"RESTORE_DEFERRED"));}
 else if(scenario<2||scenario==31||scenario==35||scenario==40||scenario==59||scenario==60||scenario==61||
    (scenario>=69&&scenario<=78)||scenario==80){
  assert(shown[0]>100&&shown[1]>100&&adjusted>100&&restores==entries);
  assert(strstr(logdata,"FINAL MODULE_STOP"));
  assert(stats.complete&&confirms&&freed);
  if(scenario==31)assert(restore_errors==1);
  if(scenario==40)assert(entries==1&&gap_max>5000000);
  if(scenario==0||scenario==1||scenario==69||scenario==70)assert(top_y==0&&out_h==480);
  if(scenario==60||scenario==61)assert(top_y==60&&out_h==360);
  if(scenario==69||scenario==70)assert(zero_count==1&&fast_loads==1&&!waits&&fast_ok==1&&proof_us>=120000&&proof_us<250000&&rearm_us>proof_us);
  if((scenario>=69&&scenario<=73)||scenario==78)assert(entries==2&&resumes==1);
  if(scenario==78)assert(foreign==1);
  if(scenario==76)assert(latest_fmt==1);
  if(top_y){
   for(unsigned b=0;b<2;b++){
    uint16_t *a=(void*)(vram+LOW+b*OUT_BYTES);
    for(unsigned j=0;j<top_y*768;j++)assert(a[j]==0&&a[j+(480-top_y)*768]==0);
   }
  }
 }else if(scenario==11||(scenario==13&&getenv("RECOVER_ALLOC"))){assert(entries&&confirms>100&&freed);
  if(scenario==13)assert(first_request>=5000000u);
 }else if(scenario!=38&&scenario!=44&&scenario!=47&&scenario!=55&&scenario!=56&&scenario!=57&&scenario!=81){
  assert(!shown[0]);
 }
 if(scenario>=88&&scenario<=90)assert(!write_count&&restores>=1&&strstr(logdata,"RGB565_UNCONFIRMED"));
 if(scenario==84||scenario==86)assert(!write_count&&restores>=1&&missed>=2&&strstr(logdata,"CHECK index")&&strstr(logdata,"RGB565_UNCONFIRMED"));
 if(scenario==47)assert(strstr(logdata,"WAKE_ERROR"));
 if(scenario==81)assert(strstr(logdata,"FLIP_REJECTED"));
 if(scenario==38)assert(restore_errors>=3&&restores==1);
 if(scenario==80)assert(missed>0);
 if(scenario==79)assert(strstr(logdata,"RGB565_UNCONFIRMED"));
 if(scenario==68)assert(strstr(logdata,"BUFFER_CHECK addr edgeErrors 04200000 00000001"));
 for(unsigned i=LOW+2*OUT_BYTES;i<HIGH;i++)assert(vram[i]==0x35);
 if(getenv("REJECT_ONCE"))assert(ge_rejected==1&&bridged>=1&&entries==1&&confirms>10);
 printf("PASS %d A=%u B=%u sessions=%u restores=%u\n",scenario,shown[0],shown[1],entries,restores);
 return 0;
}
