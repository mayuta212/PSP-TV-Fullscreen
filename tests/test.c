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
static int sceKernelAllocPartitionMemory(int,const char*,int,unsigned,void*);
static int sceKernelFreePartitionMemory(int);
static void *sceKernelGetBlockHeadAddr(int);
static void sceKernelDcacheWritebackInvalidateRange(void *p,unsigned n);
static int sceKernelCreateSema(const char*,int,int,int,void*);
static int sceKernelWaitSema(int,int,unsigned*);
static int sceKernelSignalSema(int,int);
static int sceKernelDeleteSema(int);
static unsigned pspSdkSetK1(unsigned k){return k;}
static unsigned sceKernelCpuSuspendIntr(void);
static void sceKernelCpuResumeIntr(unsigned x){(void)x;}
static int sceDisplayIsVblank(void);
#include "../main.c"
#undef memcpy
static Setter installed;
static Getter graft;
static int live,next,write_count,queue_count,restore_count;
static unsigned width=480,window=1;


static uint64_t time_us;
/* Test-only sensitivity sweep. Costs and blank duration are hypotheses,
 * not calibrated PSP measurements. Charge calls near each blank only,
 * without crossing a frame boundary or synthesizing additional game calls. */
static unsigned audit_timing,audit_mmio_us,audit_api_us,audit_clock_us,audit_blank_us=1100;
static unsigned audit_charges,audit_elapsed,audit_full_frame,audit_crossings,audit_outside_submit;
static int audit_stress;
static unsigned stress_opens,stress_closes,stress_gaps,stress_last_kind,stress_visible_mask,stress_first_visible[3];
static void stress_boundary(void);
static void audit_charge(unsigned us){
 if(audit_timing&&us&&hooked&&ge_j.active&&(audit_full_frame||time_us%16667<3000)){
  uint64_t before=time_us;time_us+=us;audit_charges++;audit_elapsed+=us;
  /* Also test costs across the full scan cycle. Model the queued buffer
   * latch, but not an extra game callback when a cost crosses VCount. */
  if(before/16667!=time_us/16667){live=next;audit_crossings++;if(audit_stress)stress_boundary();}
 }
}

static unsigned sz,reads,resize_count,enqueue_count,freed,files,closed,nlog;
static int scenario,mode,app;
static int test_model, test_optin, lcdc_case=-1, native_trial=-1, lcdc05_case=-1;
static unsigned native_selects,native_refreshes;
static int recognized_native_case;
static int recognized_worker_case;
static int observer_case=-1;
static int legacy_worker_case(void){return observer_case>=32&&observer_case<=41;}
static int driver_ge_case(void){return observer_case>=16&&observer_case<=41;}
static unsigned observer_injected;
static int prep_fault,buffer_fault,retry_fault,format_fault,live_sample_fault;
static unsigned pace_period,pace_last,pace_calls;
static int restore_fault;static unsigned restore_injected,restore_pair_start,restore_pair_reads;
static unsigned live_sample_start,live_sample_reads,live_sample_entry,live_sample_confirm;
static unsigned format_draws,format_prime_draws,format_seen;
static unsigned buffer_fmt(void),base_fb(void);
static unsigned retry_allocs,retry_resize_failures;
static unsigned buffer_busy,buffer_format_draws,buffer_bad_samples,shrink_during_skew;
static unsigned prep_busy,prep_fence,prep_no_blank;
static int commit_cost,widen_fault,stall_fault,p0_zero;
static unsigned widen_injected,stall_injected,verify_after_blank;
static unsigned claim_fault,claim_power_reads,claim_injected;
static unsigned commit_delays;
static unsigned sceKernelCpuSuspendIntr(void){
 if((prep_fault==3||prep_fault==4)&&ge_j.active&&ge_j.resize_confirmed&&!ge_j.alias_proven&&
    (prep_fault==4||!prep_fence)){
  prep_fence++;time_us+=16667;
 }
 return 0;
}
static unsigned cap_calls,cap_offline;
static unsigned rec_worker_chip;
static int (*registered_worker)(SceSize,void *);
static int api_case, ge05_case=-1, rearm_case;
static int ge27_case=-1;
static int cleanup_fault;
static int hw_case=-1;static unsigned lcdc_lookups;
static int storage_fault,boot_fault,log_fault,flat_case=-1,ge_log_fault;
static unsigned ram_fd,ram_opens,ram_live_save,ram_slot_mask;
static unsigned flat_opens,flat_creates,flat_collision,flat_ms,flat_ef,flat_fd;
static int startup_case=-1;
static const char *startup_claim;static unsigned startup_claim_offset;
static unsigned log_creates,log_appends,trace_fd,trace_writes;
static unsigned io_delay_us;
static unsigned boot_ef,boot_ms,boot_trunc,boot_append;
static unsigned ef_cfg,ms_cfg,ef_open,ms_open,ef_mkdir;
static int reg_reads,oldboard,matrix,aspect_test,native_calls,preset_calls,failcase;
static const char *setting;
static int fallback_case=-1,segment_case=-1;
static unsigned segment_creates,segment_appends,segment_injected;
int native_run(volatile int *run,unsigned t,unsigned sig){
 (void)t;assert(*run&&!oldboard&&!choice&&(sig==0xd1||sig==0xd2));
 native_calls++;return fallback_case<0?PTV_NATIVE_CONFIRMED:fallback_case<=3?fallback_case:PTV_NATIVE_NO_CALL;
}
int sceLcdc_driver_451FE1A1(int p){
 if(recognized_native_case){
  assert(!native_selects&&p==5);
  if(observer_case!=10&&observer_case!=11&&observer_case!=14&&observer_case!=20&&observer_case!=21&&observer_case!=31)assert(logfd<0&&files==closed&&!ms_open&&!ef_open&&!nlog);
  if(mode==0x6d1)assert(time_us<=PTV_NATIVE_EARLY_US);
  native_selects++;return recognized_native_case==3?-1:0;
 }
 if(native_trial>=0){assert(p==5&&logfd>=0&&bank==0&&time_us>=2250000u);native_selects++;return native_trial==3?-1:0;}
 assert(oldboard&&p==(aspect_test?1:5)&&logfd<0);
 preset_calls++;return failcase==1?-1:0;
}
int sceLcdc_driver_E9DBD35F(int m,int w,int h,int f){
 if(recognized_native_case){assert(mode==0x2d2&&native_selects==1&&!native_refreshes&&m==1&&w==480&&h==272&&f==0);if(observer_case!=10&&observer_case!=11&&observer_case!=14&&observer_case!=20&&observer_case!=21&&observer_case!=31)assert(logfd<0&&files==closed&&!ms_open&&!ef_open&&!nlog);native_refreshes++;return 0;}
 assert(native_trial>=0&&native_selects==1&&m==1&&w==480&&h==272&&f==0&&logfd>=0);native_refreshes++;return native_trial==8?-1:0;}
static uint64_t sim_limit=102000000u;
static int simulated_run(void){return time_us<sim_limit;}
static int ge_aspect(void){
 reg_reads++;if((observer_case==10&&!nr_transactions)||(observer_case==25&&!auto_ge))return -1;
 if(matrix)return aspect_test;
 return scenario==62?-1:(scenario==60||scenario==61||scenario==63||scenario==68||scenario==147||scenario==148);
}
static char logdata[2000000];
static _Alignas(64) unsigned char ram[ALLOC];
static _Alignas(64) unsigned char vram[HIGH];
static int token,has_sema,live_jobs;
static uint64_t ge_ready;
static int sceKernelCreateSema(const char*n,int a,int b,int c,void*p){
 (void)n;(void)a;(void)b;(void)c;(void)p;
 if(scenario==41)return -1;
 has_sema=1;return 11;
}
static int sceKernelDeleteSema(int id){assert(has_sema&&id==11&&!installed&&job<0);if(cleanup_fault==6)return -1;has_sema=0;return 0;}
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
 (void)n;(void)v;assert(p==2&&t==1&&s==ALLOC);
 if(retry_fault==1&&++retry_allocs<=4)return -1;
 return scenario==13&&(!getenv("RECOVER_ALLOC")||time_us<5000000u)?-1:3;
}
static int sceKernelFreePartitionMemory(int id){assert(id==3&&job<0&&sz==LOW);if(cleanup_fault==9)return -1;freed++;return 0;}
static void *sceKernelGetBlockHeadAddr(int id){assert(id==3);return ram;}
unsigned sceKernelGetSystemTimeLow(void){audit_charge(audit_clock_us);return time_us;}
static int miss_title;
static int sceDisplayIsVblank(void){
 if(miss_title&&first_request&&time_us-first_request<200000u)return 0;
 audit_charge(audit_api_us);
 if(prep_fault==1&&ge_j.active&&ge_j.resize_confirmed&&!ge_j.alias_proven){prep_no_blank++;return 0;}
 return !(scenario==48&&restore_count) && !(scenario==37&&!window) && scenario!=33 && time_us%16667<audit_blank_us;}
/* Two bursts of five rapid HOME open/close pairs; one distinct TV
 * mode gap. The clock model advances the external display independently
 * of the plugin, even on an MMIO/API charge crossing a frame boundary. */
static unsigned stress_kind(void){
 if(!audit_stress||!first_request||time_us<first_request)return 0;
 uint64_t dt=time_us-first_request;
 if(dt>=1000000u&&dt<2000000u)return (dt-1000000u)%200000u<100000u?1u:0u;
 if(dt>=11000000u&&dt<12000000u)return (dt-11000000u)%200000u<100000u?1u:0u;
 if(dt>=21000000u&&dt<23000000u)return 2u;
 return 0;
}
static int new_menu(void){
 if(audit_stress)return stress_kind()==1;
 if(observer_case==27&&first_request){
  unsigned dt=time_us-first_request;
  return (dt>=500000u&&dt<1000000u)||(dt>=2500000u&&dt<3000000u);
 }
 return rearm_case&&time_us>=20000000u&&time_us<65000000u&&((time_us-20000000u)%18000000u)<8000000u;}
static int new_mode_gap(void){if(audit_stress)return stress_kind()==2;return rearm_case>=3&&rearm_case<=5&&time_us>=72000000u&&time_us<82000000u;}
static void stress_boundary(void){
 unsigned kind=stress_kind();
 if(kind!=stress_last_kind){
  if(kind==1)stress_opens++;
  if(stress_last_kind==1)stress_closes++;
  if(kind==2)stress_gaps++;
  stress_last_kind=kind;
 }
 if(kind){width=480;window=1;live=next=0;return;}
 if(first_request&&live&&width==720&&!window){
  uint64_t dt=time_us-first_request;
  unsigned i=dt>=23000000u?3u:dt>=12000000u&&dt<21000000u?2u:dt>=2000000u&&dt<11000000u?1u:0u;
  if(i&&!(stress_visible_mask&(1u<<(i-1)))){
   stress_visible_mask|=1u<<(i-1);
   stress_first_visible[i-1]=(unsigned)dt-(i==1?2000000u:i==2?12000000u:23000000u);
  }
 }
}
static int menu_test(void){
 if(scenario>=169)return time_us>=20000000&&time_us<20500000;
 return (scenario>=167&&scenario<=172)&&time_us>=20000000&&time_us<24500000&&
  (time_us-20000000)%1500000<500000;
}
static int setter(void *p,int bw,int fmt,int sync){
 if(output((uintptr_t)p)&&(rearm_case||observer_case==27||audit_stress))assert(!new_menu()&&!new_mode_gap());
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
  assert(!live_sample_start||time_us-live_sample_start>=(live_sample_fault==3?90000u:20000u));
  assert(!uncertain);
  assert(held&&sz==HIGH&&bw==768&&sync==1&&fmt==0);
  if(audit_timing&&width==480&&time_us%16667>=audit_blank_us)audit_outside_submit++;
  assert((uintptr_t)p!=(unsigned)live);
  queue_count++;
  if(live_sample_fault==2&&!live_sample_start&&confirms>=10){
   live_sample_start=time_us;live_sample_entry=entries;live_sample_confirm=confirms;
  }
  if(scenario==26||(scenario==81&&live))return -5;
  if(scenario!=30)next=(uintptr_t)p;
 }else{
  if(audit_timing&&(width!=480||window!=(failcase!=4))){
   fprintf(stderr,"AUDIT_RESTORE_BLOCK stage=%u time=%llu phase=%llu width=%u window=%u held=%u recovering=%u live=%x next=%x\n",geometry_stage,(unsigned long long)time_us,(unsigned long long)(time_us%16667),width,window,held,recovering,live,next);
   const char *path=getenv("GE_AUDIT_TRACE");if(path){FILE *f=fopen(path,"wb");if(f){fwrite(logdata,1,nlog,f);fclose(f);}}
  }
  assert(width==480&&window==(failcase!=4));if(!p)assert(!bw&&(scenario==71||scenario==99));
  if(held){
   restore_count++;
   if(restore_fault==4&&restore_pair_start)assert(time_us-restore_pair_start>=25000u);
   if(restore_fault&&restore_fault!=4&&ge_recovery_show_allowed&&
      (restore_fault==3?restore_injected<3:restore_fault==1?restore_injected<2:!restore_injected)){
    restore_injected++;
    if(restore_fault==2)next=0; /* failure status but detach occurred */
    return -7;
   }
   if(scenario==38||(scenario==31&&restore_count==1))return -7;
  }
  next=0;
 }
 return 0;
}
static void patch_get(Getter a,Getter b){assert((graft?graft:sceDisplayGetFrameBuf)==a);graft=b==sceDisplayGetFrameBuf?NULL:b;}
static void patch(Setter from,Setter to){
 assert((installed?installed:setter)==from);
 installed=to==setter?NULL:to;
}
static void put_reg(unsigned addr,unsigned v){
 if(audit_stress)assert(!new_menu()&&!new_mode_gap());
 if(audit_timing&&(!(live||scenario==78)||!held||sz!=HIGH||
    (time_us%16667>=audit_blank_us&&scenario!=37))){
  fprintf(stderr,"AUDIT_WRITE_BLOCK stage=%u phase_us=%u blank_us=%u addr=%08x value=%u live=%x held=%u size=%x width=%u window=%u\n",
   geometry_stage,(unsigned)(time_us%16667),audit_blank_us,addr,v,live,held,sz,width,window);
  const char *path=getenv("GE_AUDIT_TRACE");if(path){FILE *f=fopen(path,"wb");if(f){fwrite(logdata,1,nlog,f);fclose(f);}}
 }
 assert((live||scenario==78)&&held&&sz==HIGH&&((audit_timing?time_us%16667<audit_blank_us:sceDisplayIsVblank())||scenario==37));
 write_count++;
 if(addr==WIDTH_REG){assert(v==480||v==720);
  if(widen_fault==3&&v==720&&widen_injected<6){widen_injected++;return;}
  width=v;
 }
 else {assert(addr==(oldboard?0xbe140004u:0xbe140104u)&&v<=1);if(scenario!=32&&!(scenario==49&&v==1&&write_count==4))window=v;
  if(widen_fault==2&&!v&&!widen_injected){widen_injected++;time_us+=16667;}
  /* Window was physically written in blank. Expire blank, not VCount,
   * before the read-only verification, in BOTH directions. */
  if(widen_fault==5&&geometry_stage==4){
   widen_injected++;
   time_us=time_us/16667*16667+audit_blank_us;
  }
 }
}
int sceKernelDelayThread(unsigned n){
 unsigned old=time_us/16667;
 time_us+=n;
 if(observer_case==1&&time_us>=12000000u)storage_fault=0;
 if(observer_case==2&&time_us>=6000000u)log_fault=0;
 if(observer_case==6&&time_us>=12000000u)storage_fault=0;
 if(observer_case==7&&time_us>=60000000u)storage_fault=0;
 if((observer_case==9||observer_case==13)&&time_us>=12000000u)storage_fault=0;
 if(observer_case==3&&time_us>=6000000u&&!observer_injected&&logfd>=0){trace_part=TRACE_PARTS-1;trace_bytes=TRACE_SOFT;observer_injected++;}
 if(observer_case==4&&time_us>=6000000u)startup_case=0;
 if(observer_case==11&&time_us>=3000000u)startup_case=0;
 if(observer_case==12&&time_us>=3000000u)startup_case=0;
 if(observer_case==24&&time_us>=3000000u)startup_case=4;
 if(observer_case==5&&time_us>=6000000u&&!observer_injected&&logfd>=0){trace_bytes=TRACE_SOFT;segment_case=2;observer_injected++;}
 if(observer_case==5&&time_us>=12000000u)segment_case=-1;
 if(ge_log_fault==3&&!segment_injected&&ge_first_visible&&!held&&!recovering&&job<0&&time_us>=28000000u){
  trace_part=TRACE_PARTS-1;trace_bytes=TRACE_SOFT;segment_injected++;
 }
 if(ge_log_fault==5&&held&&time_us>=8000000u&&!ram_live_save){
  storage_fault=0;
  assert(writer_id>=0&&progress_save(++writer_generation,writer_epoch));
  ram_live_save++;
 }
 if(scenario==123&&time_us>=36000000u)writer_on=0;
 if(time_us/16667!=old){
  static int sent;
  if(!(scenario==80&&next&&old%2))live=next;
  if(rearm_case==5)mode=new_mode_gap()?0x6d1:0x2d2;
  if(audit_stress)stress_boundary();
  if(segment_case==5&&!segment_injected&&ge_first_visible&&!held&&!recovering&&job<0&&time_us>=28000000u){
   trace_bytes=TRACE_SOFT-512u;segment_injected++;
  }
  if(new_menu()||new_mode_gap()){window=1;width=480;live=next=0;return 0;}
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
   if(miss_title&&first_request&&time_us-first_request<800000u)return 0;
   if(pace_period){
    if(pace_period==~0u||time_us-pace_last<pace_period)return 0;
    pace_last=time_us;pace_calls++;
   }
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
   if(format_fault){installed((void*)(uintptr_t)base_fb(),512,buffer_fmt(),1);return 0;}
   installed((void*)(uintptr_t)(old%2?0x4000000:0x4088000),512,ge27_case>=0?1:scenario==35?0:scenario==74?1:scenario==75?2:3,scenario==77?0:1);
  }
 }
 return 0;
}
int sceKernelGetModel(void){if(recognized_worker_case)return test_model;return test_model?test_model:(oldboard||scenario==2)?2:3;}
int sceSysregGetTachyonVersion(void){if(recognized_worker_case)return rec_worker_chip;if(hw_case==3||hw_case==4)return 0x123456;return test_model==4?0x00720000:oldboard?0x00600000:scenario==3?1:0x810000;}
unsigned sceKernelDevkitVersion(void){return scenario==4?0x06060000:scenario==140?0x06060110:0x06060010;}
int sceKernelInitKeyConfig(void){return app;}
int sceKernelCreateThread(const char*a,int(*b)(SceSize,void*),int c,unsigned d,unsigned e,void*f){
 (void)a;registered_worker=b;(void)c;(void)d;(void)e;(void)f;return 1;}
int sceKernelStartThread(int a,unsigned b,void*c){(void)a;(void)b;(void)c;return 0;}
int sceKernelWaitThreadEnd(int a,void*b){(void)a;(void)b;return cleanup_fault==1?-1:0;}
int sceKernelDeleteThread(int a){(void)a;return 0;}
int sceDisplayGetVcount(void){
 audit_charge(audit_api_us);
 static int frozen;
 if(scenario==42&&enqueue_count>=3){
  if(!frozen)frozen=time_us/16667;
  return frozen;
 }
 return time_us/16667;
}
static int wide_mode(void){return app==0x100||time_us<(scenario==137?5300000:scenario==138?5580000:scenario==139?21200000:scenario==145?123000000:1800000);}
int sceDisplayGetMode(int*m,int*w,int*h){
 audit_charge(audit_api_us);
 if(new_mode_gap()&&rearm_case!=5){*m=0xd2;*w=720;*h=480;return 0;}
 *m=(scenario==5||(scenario==83&&time_us>=20000000))?0:wide_mode()?(mode==0x6d1?0xd1:0xd2):mode;
 *w=wide_mode()?720:480;*h=wide_mode()?(mode==0x6d1?503:480):272;if(api_case==1&&time_us>=20000000u&&time_us<20100000u){*m=0xd2;*w=720;*h=480;}
 if(api_case==3&&time_us>=2000000u&&time_us<100000000u)*m=(time_us/50000u)&1?0x2d2:0x6d1;
 if(api_case==4&&time_us>=20000000u&&time_us<20100000u)return -7;
 return 0;
}
static unsigned buffer_fmt(void){
 if(format_fault==1)return sceDisplayGetVcount()&1?1:3;
 if(format_fault==2)return 1;
 return buffer_fault==1&&ge_j.active&&!hooked&&ge_j.alias_proven&&ge_j.buffers!=3&&(enqueue_count&1u)?1:3;
}
static unsigned base_fb(void){if(scenario==39||scenario==41)return 0x4000000;return 0x4000000u+((sceDisplayGetVcount()&1)?(buffer_fmt()==1?0x44000:0x88000):0);}
int sceDisplayGetFrameBuf(void **p,int*s,int*f,int sync){
 audit_charge(audit_api_us);
 if(restore_fault==4&&held&&!measuring&&!calls&&sync&&ge_j.submitted==3&&confirms>10&&live){
  if(!restore_pair_start)restore_pair_start=time_us;
  if(time_us-restore_pair_start<25000u){
   restore_pair_reads++;*p=(void*)(uintptr_t)(live==OUT0?OUT1:OUT0);*s=768;*f=0;return 0;
  }
 }
 if(live_sample_fault&&held&&!calls&&confirms>=10){
  if(live_sample_fault!=2&&!live_sample_start&&live==next&&(live_sample_fault!=4||reading)){
   live_sample_start=time_us;live_sample_entry=entries;live_sample_confirm=confirms;
  }
  if(live_sample_start&&time_us-live_sample_start<(live_sample_fault==3?90000u:20000u)){
   if(live_sample_fault==5){
    if(sync){live_sample_reads++;*p=(void*)(uintptr_t)((live_sample_reads&1u)?OUT0:OUT1);*s=768;*f=0;return 0;}
   }else{live_sample_reads++;*p=0;*s=0;*f=-1;return -7;}
  }
 }
 if((observer_case==26||observer_case==27||legacy_worker_case()||audit_stress)&&new_menu()){
  *p=(void*)0x0bbbc000;*s=512;*f=1;return 0;
 }
 *p=(void*)(uintptr_t)((sync&&scenario==8)?OUT0:base_fb());
 *s=wide_mode()?768:512;*f=ge27_case>=0?1:scenario==35?0:scenario==74?1:scenario==75?2:3;
 if(buffer_fault==1||format_fault)*f=buffer_fmt();
 if(format_fault==2&&sync)*f=3;
 if(buffer_fault==2&&ge_j.active&&ge_j.alias_proven&&enqueue_count>0&&buffer_bad_samples<6){buffer_bad_samples++;*s=256;}
 if(buffer_fault==4&&enqueue_count>0&&time_us<8000000u)*s=256;
 if(buffer_fault>=5&&enqueue_count>0&&(buffer_fault==6||time_us<8000000u)&&sync)*p=(void*)OUT0;
 if(api_case==2&&time_us>=20000000u&&time_us<20100000u)*p=(void*)0x04044000;
 if(api_case==5&&time_us>=2000000u&&time_us<4000000u)*p=(void*)(uintptr_t)(0x04000000u+((unsigned)time_us/50000u)*0x1000u);
 if(sync?next:live){*p=(void*)(uintptr_t)(sync?next:live);*s=768;*f=0;}
 return 0;
}
static int n09test;
uint32_t mock_mmio(uint32_t a){
 if(n09test){
  switch(a){
   case 0xbe140000:return 0;
   case 0xbe140100:return 3;
   case 0xbe14011c:return 720;
   case 0xbe14012c:return n09test==2?479:503;
   default:assert(0);
  }
 }
 audit_charge(audit_mmio_us);
 if(widen_fault==5&&geometry_stage==5&&time_us%16667>=audit_blank_us)verify_after_blank++;
 static int injected;
 if(widen_fault==7&&a==0xbe140144u&&held&&live&&geometry_stage==1&&!widen_injected){
  /* The prior candidate is no longer current: full timing comparison must reject it. */
  widen_injected++;return 119;
 }
 if(widen_fault==6&&a==0xbc100050u&&held&&live&&geometry_stage==1&&!widen_injected){
  /* Expire blank but keep VCount: final time gate must still deny a write. */
  widen_injected++;time_us=time_us/16667*16667+audit_blank_us;
 }
 if(claim_fault&&!claim_injected&&!held&&hooked&&a==0xbc100050u&&
    strstr(logdata,"GE_REARM_PRE_CLAIM")&&++claim_power_reads==4){
  /* Force the VCount to change just before/during final adoption. */
  claim_injected++;time_us+=16667;
 }
 if((widen_fault==1||widen_fault==4)&&a==0xbc100050u&&held&&live&&
    geometry_stage==(widen_fault==4?3u:1u)&&!widen_injected){
  /* End VBlank before the first write or between the two writes. */
  widen_injected++;time_us+=16667;
 }
 if((observer_case==26||observer_case==27||legacy_worker_case()||audit_stress)&&new_menu()){
  switch(a){case 0xbe140008:case 0xbe140108:case 0xbc800104:reads++;return 2;
   case 0xbc800100:reads++;return 0x0bbbc000;}
 }
 if(driver_ge_case()&&(!recognized_native_case||nr_life.ge_handoff)){
  if(p0_zero&&mode!=0x6d1&&a>=0xbe140184u&&a<=0xbe140198u&&(a&3u)==0){
   reads++;return 0;
  }
  switch(a){
  case 0xbc100050:reads++;return 16;
  case 0xbc100058:reads++;return 0x07ad3601;
  case 0xbe140108:reads++;return live?1:buffer_fmt()==1?2:0;
  case 0xbc800104:reads++;return live?1:buffer_fmt()==1?2:0;
  case 0xbe140184:reads++;return 480;
  case 0xbe140188:reads++;return 272;
  case 0xbe14018c:reads++;return 0x580;
  case 0xbe140190:reads++;return 0x488;
  case 0xbe140194:reads++;return 0xafc;
  case 0xbe140198:reads++;return 0x910;
  }
 }
 if(recognized_native_case&&!(driver_ge_case()&&nr_life.ge_handoff)){
  int menu=wide_mode(),inter=mode==0x6d1;
  int scaled=!menu&&((inter&&native_selects)||(!inter&&native_refreshes))&&
    !(observer_case==31&&time_us>=9000000u);
  switch(a){
  case 0xbc100050:assert(observer_case==14||observer_case==15||observer_case==20||observer_case==21||observer_case==31);reads++;return 16;
  case 0xbc100058:reads++;return 0x07ad3601;
  case 0xbc100060:reads++;return 0x01330476;
  case 0xbe14012c:reads++;return inter?(menu?503:479):480;
  case 0xbe140140:reads++;return menu||scaled?0:inter?103:104;
  case 0xbe140144:reads++;return menu?0:scaled?11:120;
  case 0xbe140148:reads++;return (menu&&inter)||scaled?698:480;
  case 0xbe14014c:reads++;return (menu&&inter)||scaled?480:272;
  case 0xbe140180:reads++;return scaled;
  case 0xbe140184:reads++;return 480;
  case 0xbe140188:reads++;return 272;
  case 0xbe14018c:reads++;return driver_ge_case()?0x580:0;
  case 0xbe140190:reads++;return driver_ge_case()?0x488:0;
  case 0xbe140194:reads++;return driver_ge_case()?0xafc:0;
  case 0xbe140198:reads++;return driver_ge_case()?0x910:0;
  case 0xbe1401a0:reads++;return inter&&!menu?7:0;
  }
 }

 if(ge05_case==2&&a==0xbe140100u){reads++;return 0;}
 if(ge05_case==8&&a==0xbe140144u){reads++;return 119;}
 if(lcdc05_case>=0){
  assert(a>=0xbe140000u&&a<=0xbe1401b0u);
  assert(strstr(logdata,"LCDC05_PRE stage mode addr"));
  if(a==0xbe140100u&&(lcdc05_case==1||lcdc05_case==2)){reads++;return 0;}
  if(a==0xbe140000u&&lcdc05_case==1){reads++;return 3;}
  if(a==0xbe140000u&&lcdc05_case==3){reads++;return 3;}
 }
 if(native_trial>=0){
  assert(a>=0xbe140000u&&a<=0xbe1401b0u);
  int scaled=native_trial==15||(native_trial==1&&native_selects)||(native_trial==0&&native_refreshes);
  if(a==0xbe140180u){reads++;return scaled;}
  if(a==0xbe140184u){reads++;return scaled?480:0;}
  if(a==0xbe140188u){reads++;return scaled?272:0;}
  if(a==0xbe140148u&&scaled){reads++;return 698;}
  if(a==0xbe14014cu&&scaled){reads++;return 480;}
  if(a==0xbe140144u&&native_trial==4){reads++;return 119;}
  if(a==0xbe140100u&&native_trial==9){reads++;return 0;}
 }
 if(lcdc_case>=0){
  assert(a>=0xbe140000u&&a<=0xbe1401b0u);
  assert(strstr(logdata,"LCDC09_PRE stage mode base"));
  if(a==0xbe140100u&&lcdc_case==2){reads++;return 0;}
  if(a==0xbe140000u&&lcdc_case==3){reads++;return 3;}
  if(a==0xbe140100u&&lcdc_case==7&&reads>=2+N(basic)-1+N(ext)){reads++;return 0;}
 }
 if(oldboard){
  if(a==0xbe140100)return failcase==3?3:0;
  assert(a<0xbe140100||a>=0xbe141000);
  assert(a!=0xbc100058&&a!=0xbc100060);
  if(a==0xbe14001c)return failcase==2&&!wide_mode()?2040:2160;
  if(a==0xbe14002c)return wide_mode()&&mode==0x6d1?503:480;
  if(a==0xbe140048)return wide_mode()||failcase==6||(legacy_worker_case()&&(!preset_calls||failcase==1))?1440:698;
  if(a==0xbe14004c)return wide_mode()||failcase==6||(legacy_worker_case()&&(!preset_calls||failcase==1))?272:aspect_test?360:480;
  if(a==0xbe140040)return wide_mode()?0:aspect_test?60:0;
  if(a==0xbe140044)return wide_mode()||failcase==7||(legacy_worker_case()&&(!preset_calls||failcase==1))?0:219;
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
 if(fallback_case==8&&a==0xbe140180u)return 1;
 if(new_menu()){switch(a){case 0xbe140108:case 0xbc800104:return 2;case 0xbc800100:return 0x0bbbc000;case 0xbc80010c:return 512;}}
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
  if(ge27_case>=0)return live?1:2;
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
 case 0xbe1401a0:
  if(mode==0x6d1&&ge27_case>=0)return (ge27_case==2||(ge27_case==6&&live))?0x47u:wide_mode()?0:0x27u;
  return mode==0x6d1?7:0;
 case 0xbe1401b0:if(ge27_case==3)return 9;if(live&&(scenario==86||scenario==90))return 9;return mode==0x6d1?3:1;
 case 0xbc800100:return live?(unsigned)live:scenario==20?0:base_fb();
 case 0xbc800104:if(ge27_case>=0)return live?1:2;if(scenario==89&&live)return 2;return live?(scenario==79?99:1):0;
 case 0xbc800108:return w?720:scenario==7?0:width;
 case 0xbc80010c:return live?(scenario==27?512:768):w?768:512;
 default:return 0;
 }
}
static const char *cfg_text;
static unsigned cfg_offset;
int sceIoRead(int fd,void*buf,unsigned n){
 if(startup_case>=0&&fd==778){
  unsigned len=(unsigned)strlen(startup_claim)-startup_claim_offset;
  if(len>n)len=n;
  if(len>3)len=3;
  memcpy(buf,startup_claim+startup_claim_offset,len);startup_claim_offset+=len;return len;
 }
 assert(fd==777);
 if(scenario==128)return -1;
 if(scenario==129){memset(buf,' ',n);return n;}
 unsigned len=strlen(cfg_text)-cfg_offset;
 if(len>n)len=n;
 if(len>3)len=3;
 memcpy(buf,cfg_text+cfg_offset,len);cfg_offset+=len;return len;
}
int sceIoOpen(const char*p,int f,int m){
 if(startup_case>=0&&(!strcmp(p,TRACE_ONLY_MS)||!strcmp(p,TRACE_ONLY_EF))){
  if(startup_case==8){time_us+=550000u;return -2;}
  if(startup_case==6)return ++files;
  if(startup_case==15)return -5;
  if(startup_case>=17&&startup_case<=19)
   return !strcmp(p,TRACE_ONLY_EF)?(int)0x80020321u:(int)0x80010002u;
  if(startup_case==20)return !strcmp(p,TRACE_ONLY_MS)?(int)0x80020321u:-2;
  if(startup_case==21)return !strcmp(p,TRACE_ONLY_EF)?(int)++files:-2;
  if(startup_case==22)return !strcmp(p,TRACE_ONLY_EF)?-5:-2;
  return -2;
 }
 if(startup_case>=0&&(!strcmp(p,PTV_LOCAL_REPLAY_MS)||!strcmp(p,PTV_LOCAL_REPLAY_EF))){
  if(startup_case==18)return !strcmp(p,PTV_LOCAL_REPLAY_EF)?(int)0x80020321u:-2;
  if(startup_case==20&&!strcmp(p,PTV_LOCAL_REPLAY_MS))return (int)0x80020321u;
  if(startup_case==4||startup_case==23||startup_case==24||(startup_case==2&&!strcmp(p,PTV_LOCAL_REPLAY_MS)))return -2;
  if(startup_case==5)return -5;
  startup_claim=startup_case==3?"INVALID":PTV_LOCAL_REPLAY_TEXT;
  startup_claim_offset=0;files++;return 778;
 }
 if(startup_case>=0&&(!strcmp(p,CONFIG_MS)||!strcmp(p,CONFIG_EF))){
  if(startup_case==10||startup_case==24||(startup_case==2&&!strcmp(p,CONFIG_MS)))return -2;
  if(startup_case==16)return -5;
  if(startup_case==20&&!strcmp(p,CONFIG_MS))return (int)0x80020321u;
  cfg_text=startup_case==7?"invalid":(startup_case==9||startup_case==19||startup_case==23)?"filter=3":"filter=0";
  if(compact_log&&getenv("NO_LOG")&&startup_case==23)cfg_text="filter=3\nlog=0";
  if(compact_log&&!getenv("NO_LOG"))cfg_text=startup_case==23?"filter=3\nlog=1":"filter=0\nlog=1";
  cfg_offset=0;files++;return 777;
 }

 if(!strcmp(p,BOOT_EF)||!strcmp(p,BOOT_MS)){
  int ef=!strcmp(p,BOOT_EF);if(ef)boot_ef++;else boot_ms++;
  if(boot_fault==2||(ef&&boot_fault==1))return -5;
  if(f&PSP_O_TRUNC)boot_trunc++;else {assert(f&PSP_O_APPEND);boot_append++;}
  return ++files;
 }
 if(!strcmp(p,LCDC05_EF)||!strcmp(p,LCDC05_MS)){
  if(lcdc05_case<0||lcdc05_case==4)return -2;
  assert(!strcmp(p,lcdc05_case==5?LCDC05_MS:LCDC05_EF));return ++files;
 }
 if(!strcmp(p,GE05_EF)||!strcmp(p,GE05_MS)){
  if(ge05_case<0||ge05_case==3)return -2;
  assert(!strcmp(p,ge05_case==1?GE05_MS:GE05_EF));return ++files;
 }
 if(!strcmp(p,NATIVE09_MARKER))return native_trial>=0?(int)++files:-2;
 if(!strcmp(p,LCDC09_MARKER))return lcdc_case>=0?(int)++files:-2;
 if(!strcmp(p,"ms0:/PSPTVFullscreen_09G_EXPERIMENT.txt"))return test_optin?(int)++files:-2;
 if(!strcmp(p,CONFIG_MS)||!strcmp(p,CONFIG_EF)){
  if(!strcmp(p,CONFIG_EF)){ef_cfg++;if(storage_fault==3||storage_fault==8)return -2;if(storage_fault==4)return -5;}
  else {ms_cfg++;if(storage_fault==7||storage_fault==8)return -2;}
  assert(f==PSP_O_RDONLY);
  if(fallback_case==4)return -2;
  if(fallback_case>=0){cfg_text="filter=0";files++;return 777;}
  if(matrix){if(failcase==5)time_us+=2100000u;cfg_text=setting;files++;return 777;}
  if(scenario==124)return -2;
  cfg_text=scenario==125?"filter=bilinear\n":scenario==126?"FILTER = NEAREST\r\n":scenario==127?"filter=invalid":"filter=hsharp";
  if(scenario==0||scenario==1||scenario==121)cfg_text="filter=3";
  if(scenario>=146)cfg_text=(scenario==147||scenario==155)?"filter=2":scenario==156?"filter=1":"filter=3";
  if(scenario>=130&&scenario<=132){
   static char cfg[4096];FILE *fp=fopen("../PSPTVFullscreen.cfg","rb");assert(fp);
   size_t n=fread(cfg,1,sizeof(cfg),fp);assert(n<sizeof(cfg)&&feof(fp));fclose(fp);
   assert(!memcmp(cfg,"filter=0",8));cfg[7]=scenario==130?'3':'0'+scenario-130;cfg_text=cfg;
  }
  if(scenario==136)cfg_text="filter=2";
  if(scenario==133)cfg_text="filter=4 # invalid";
  files++;return 777;
 }
 (void)f;(void)m;if(strstr(p,"TRACE_ONLY")){if(scenario==9)return ++files;return scenario==19?-5:-2;}
 if((scenario==122||scenario==123)&&strstr(p,"status")){
  if(scenario==123){const char *n[]={"status00.txt","status01.txt","status02.txt","status03.txt"};assert(files<4&&strstr(p,n[files]));}
  else assert(strstr(p,files==1?"status01.txt":files==2?"status19.txt":"status00.txt"));
  return ++files;
 }
 assert(strstr(p,LOG_FOLDER)||strstr(p,REC_LOG_FOLDER));
 if(strstr(p,REC_LOG_FOLDER "_ram")){
  assert((f&PSP_O_TRUNC)&&(f&PSP_O_CREAT));ram_opens++;
  ram_slot_mask|=strstr(p,"_ram1.txt")?2u:1u;
  if(ge_log_fault==4||(ge_log_fault==5&&time_us<8000000u)||
     (!ge_log_fault&&storage_fault==5))return -5;
  return ram_fd=++files;
 }
 if(ge_log_fault==2&&resize_count&&(f&PSP_O_APPEND))return -5;
 if(strstr(p,REC_LOG_FOLDER "_")){
  int ef=!strncmp(p,"ef0:",4);
  flat_opens++;
  if(ef)flat_ef++;else flat_ms++;
  if(f&PSP_O_CREAT){assert((f&PSP_O_EXCL)&&!(f&PSP_O_TRUNC));flat_creates++;}
  else assert(f&PSP_O_APPEND);
  if(storage_fault==5||(storage_fault==9&&!ef)||flat_case==5)return -5;
  if(flat_case==1&&!ef)return -5;
  if(flat_case==2&&time_us<12000000)return -5;
  if(flat_case==3&&!flat_collision++&&(f&PSP_O_CREAT))return -17;
  flat_fd=trace_fd=++files;return trace_fd;
 }
 if(!strstr(p,"trace.txt")){
  assert(strstr(p,"trace01.txt")||strstr(p,"trace02.txt")||strstr(p,"trace03.txt"));
  if(f&PSP_O_EXCL){assert(f&PSP_O_CREAT);segment_creates++;if(segment_case==2)return -5;}
  else {assert(f&PSP_O_APPEND);segment_appends++;}
 }
 if(log_fault){
  if(f&PSP_O_TRUNC){log_creates++;if(log_fault==1&&log_creates==1)return -5;}
  if(f&PSP_O_APPEND){log_appends++;if((log_fault==2&&log_appends==1)||log_fault==3||(log_fault==6&&log_appends>=2))return -5;}
 }
 if(!strncmp(p,"ef0:",4)){ef_open++;if(storage_fault==2)return -5;}
 else {ms_open++;if(storage_fault==5||storage_fault==9)return -5;}
 trace_fd=++files;return trace_fd;
}
int sceIoClose(int a){time_us+=io_delay_us;closed++;if(log_fault==4&&a==(int)trace_fd)return -5;return a==777&&scenario==136?-1:0;}
int sceIoMkdir(const char*p,int m){(void)m;
 if(flat_case>=0)return -5;
 if((observer_case==1||observer_case==6||observer_case==7||observer_case==9)&&storage_fault==5)return -5;
 if(!strncmp(p,"ef0:",4)){
  ef_mkdir++;
  if(storage_fault==1||storage_fault==5||storage_fault==7)return -5;
  if(storage_fault==6&&ef_mkdir<=2)return (int)0x80010011u;
 }
 return 0;
}
int sceIoWrite(int fd,const void*p,unsigned n){
 assert(!held||fd==(int)ram_fd);if(flat_case==4&&fd==(int)flat_fd&&!flat_ef)return -5;if(startup_case==13&&ms_open&&!ef_open)return -5;if(scenario==11)return -1;if(log_fault==5&&fd==(int)trace_fd&&++trace_writes==2)return -5;if(n>23)n=23;
 assert(nlog+n<sizeof(logdata));memcpy(logdata+nlog,p,n);nlog+=n;logdata[nlog]=0;return n;
}
static unsigned get_size(void){audit_charge(audit_api_us);if(cleanup_fault==10)next=OUT0;return sz;}
static int set_size(int s){
 assert(!live&&!next&&!held&&job<0);resize_count++;
 if(s==LOW&&buffer_fault>=4&&enqueue_count>0&&(buffer_fault==6||time_us<8000000u)){
  assert(buffer_fault==4);shrink_during_skew++;
 }
 if(retry_fault==2&&s==HIGH&&retry_resize_failures<4){retry_resize_failures++;return -5;}
 if((scenario==12&&s==HIGH)||(cleanup_fault==8&&s==LOW))return -5;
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
 if((++unsets==1&&scenario==104)||cleanup_fault==5)return -1;
 cbptr=NULL;return 0;
}
static int idle(int a){assert(a==1);
 if(prep_fault==2&&sz==LOW&&!resize_count&&prep_busy<3&&strstr(logdata,"GE09_PRE_RESIZE\n")){
  prep_busy++;return 1;
 }
 if(buffer_fault==3&&ge_j.active&&ge_j.alias_proven&&!enqueue_count&&buffer_busy<3&&strstr(logdata,"GE09_PRE_BUFFER0\n")){buffer_busy++;return 1;}
 if(scenario==105&&live_jobs==10&&time_us<ge_ready+5000)return 1;
 return scenario==14?1:0;}
static int poll_ge(int id,int t){
 static int count;
 assert(id==7&&t==1);
 if(cleanup_fault==3)return 4;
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
 assert(!live_sample_start||time_us-live_sample_start>=(live_sample_fault==3?90000u:20000u));
 assert(sz==HIGH&&p==ram+(sharp?SH_LIST:0)&&!s&&cb==(cbptr?5:-1)&&a->context==(void*)(ram+4096));
 if(cbptr){assert(!ack);last_tag=last_tag==65535?1:last_tag+1;}
 assert((sharp?sl[finish_at]:g_list[g_finish_idx])==CMD(15,cbptr?last_tag:0));
 if(sharp)verify_sharp_commands();
 unsigned expected_fmt=0,expected_fb=0;
 if(buffer_fault==1||format_fault){expected_fmt=buffer_fmt();expected_fb=base_fb();}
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
 if(buffer_fault==1&&!pattern&&!hooked&&ge_j.active){
  assert(expected_fmt==1&&addr==expected_fb&&(g_list[g_list_tex_idx+2]&255u)==expected_fmt);buffer_format_draws++;
 }
 if(format_fault&&!pattern&&!held&&ge_j.active){
  assert(addr==expected_fb&&(g_list[g_list_tex_idx+2]&255u)==expected_fmt);
  format_draws++;format_seen|=1u<<expected_fmt;if(hooked)format_prime_draws++;
 }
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
   if(stall_fault&&live_jobs==10){stall_injected++;ge_ready=time_us+180000u;}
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
static uintptr_t mock_ge_lookup(unsigned n){
 if(scenario==21||hw_case==2)return 0;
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
static unsigned alias_lookups,primary_lowio_queries;
static uintptr_t ptv_fw_query(unsigned family,unsigned c,uint32_t n,
                              const char *module,const char *library){
 if(recognized_worker_case){
  assert(strstr(logdata,"API_SCAN_BEGIN"));
  assert(strstr(logdata,"NATIVE_OUTCOME")||strstr(logdata,"ROW"));
 }
 if(family==PTV_F_DISPLAY){
  assert(!c&&!strcmp(module,"sceDisplay_Service")&&!strcmp(library,"sceDisplay"));
  if(n==0x289D82FEu)return scenario==29?0:(uintptr_t)setter;
  assert(n==0xEEDA2E54u);
  return scenario==82?0:(uintptr_t)sceDisplayGetFrameBuf;
 }
 if(family==PTV_F_GE){
  assert(c<2&&!strcmp(module,"sceGE_Manager"));
  assert(!strcmp(library,c?"sceGe_user":"sceGe_driver"));
  if(hw_case==8&&c==0)return 0;
  return mock_ge_lookup(n);
 }
 assert(family==PTV_F_LCDC&&c<5&&!strcmp(library,"sceLcdc_driver"));
 if(c==4)assert(!strcmp(module,"sceLowIO_Driver"));
 if(n==0x641E6EFDu||n==0x0BC2B5E2u){
  alias_lookups++;
  return (hw_case==7||native_trial==13)&&c==4?1:0;
 }
 lcdc_lookups++;
 assert(n==0x451FE1A1u||n==0xE9DBD35Fu);
 if(c==4)primary_lowio_queries++;
 if(native_trial>=0&&native_trial!=2&&native_trial!=13&&c==4){
  if((native_trial==11&&primary_lowio_queries>2)||(native_trial==12&&primary_lowio_queries>4))return 0;
  if(native_trial==14)return (uintptr_t)sceLcdc_driver_451FE1A1; /* conflicting roles */
  return n==0x451FE1A1u?(uintptr_t)sceLcdc_driver_451FE1A1:(uintptr_t)sceLcdc_driver_E9DBD35F;
 }
 if(hw_case==1)return c==1?1:0; /* legacy evidence only */
 if(hw_case==2)return n==0x451FE1A1u&&c==0?1:0;
 if(hw_case==5&&c==4)return n==0x451FE1A1u?(uintptr_t)sceLcdc_driver_451FE1A1:(uintptr_t)sceLcdc_driver_E9DBD35F;
 if(hw_case==6)return (n==0x451FE1A1u&&c==4)||(n==0xE9DBD35Fu&&c==1)?1:0;
 return 0;
}
/* Explicit synthetic module metadata for the new typed read-only collector.
 * Legacy mock lookup and hardware control are untouched. */
static uintptr_t cap_test_query(unsigned f,unsigned p,uint32_t nid,const char *m,const char *l){
 unsigned n;const PtvProvider *providers=ptv_providers(f,&n);
 assert(p<n&&!strcmp(m,providers[p].module)&&!strcmp(l,providers[p].library));
 if(observer_case!=8&&observer_case!=9&&observer_case!=13&&observer_case!=14&&observer_case!=15&&!driver_ge_case())return 0;
 if(f==PTV_F_GE){
  for(unsigned i=0;i<PTV_DC_COUNT;i++)if(nid==ptv_getter_desc[i].canonical||nid==ptv_getter_desc[i].native){
   if(i==PTV_DC_PHYSICAL&&observer_case==8&&time_us<3000000u)return 0;
   return 0x88100020u+8*i;
  }
 }
 if(observer_case==13||observer_case==14||observer_case==15||driver_ge_case()){
  const unsigned masks[]={1,1,3,1,3,3,3,3,3,16,16};
  for(unsigned i=0;i<PTV_API_COUNT;i++)if(ptv_api_desc[i].family==f&&(masks[i]&(1u<<p))){
   if((observer_case==18||observer_case==19||observer_case==24||observer_case==30||observer_case==38)&&i==PTV_LCDC_REFRESH)continue;
   if(observer_case==37&&i==PTV_LCDC_SELECT)continue;
   if(nid==ptv_api_desc[i].nid||(observer_case!=28&&f==PTV_F_GE&&nid==ptv_ac_native_alias(i,p)&&nid)){
    unsigned base=f==PTV_F_DISPLAY?0x88110000u:f==PTV_F_GE?0x88100000u:0x88120000u;
    return base+0x100u+8*i;
   }
  }
 }
 return 0;
}
static int cap_test_locate(uintptr_t addr,PtvModuleRange *m){
 /* Any binding lookup begun in the narrow VBlank overruns it. The
  * verified snapshot/commit must not do module discovery in that span. */
 if(commit_cost&&ge_j.active&&ge_j.alias_proven&&hooked&&time_us%16667<1100){
  commit_delays++;time_us+=1200;
 }
 unsigned base=addr&0xffff0000u;
 assert((base==0x88100000u||((observer_case==13||observer_case==14||observer_case==15||driver_ge_case())&&(base==0x88110000u||base==0x88120000u)))&&addr-base<0x1000);
 memset(m,0,sizeof(*m));m->uid=42+(int)((base-0x88100000u)>>16);m->text_base=base;m->text_size=0x1000;
 strcpy(m->name,base==0x88100000u?"sceGE_Manager":base==0x88110000u?"sceDisplay_Service":"sceLowIO_Driver");return 1;
}
static int cap_test_word(uint32_t addr,uint32_t *v){
 assert((observer_case==13||observer_case==14||observer_case==15||driver_ge_case())&&probe_retired()&&!held&&addr>=0x88120000u&&addr<0x88121000u);
 if(observer_case==14||observer_case==15||observer_case==29||observer_case==30){
  /* Construct the exact FIX17 reference masks without requiring any
   * modern basic literal: legacy=0/1, modern=0/0, ext=1ff/ff,
   * DMA=f/f, sys=7/4. These are references, not real firmware code. */
  struct Ref {uint32_t a;int wr;};
  struct Ref refs[30];unsigned n=0;
  refs[n++]=(struct Ref){0xbe140000u,1};
  for(unsigned i=0;i<9;i++)refs[n++]=(struct Ref){0xbe140000u+ptv_rec_ext_offsets[i],0};
  for(unsigned i=0;i<8;i++)refs[n++]=(struct Ref){0xbe140000u+ptv_rec_ext_offsets[i],1};
  for(unsigned i=0;i<4;i++)refs[n++]=(struct Ref){0xbc800100u+4*i,0};
  for(unsigned i=0;i<4;i++)refs[n++]=(struct Ref){0xbc800100u+4*i,1};
  refs[n++]=(struct Ref){0xbc100050u,0};refs[n++]=(struct Ref){0xbc100058u,0};
  refs[n++]=(struct Ref){0xbc100060u,0};refs[n++]=(struct Ref){0xbc100060u,1};
  unsigned i=(addr-0x88120000u)/4u;
  *v=i/2u<n?(i%2u?(refs[i/2u].wr?0xad090000u:0x8d090000u)|(refs[i/2u].a&0xffffu):0x3c080000u|(refs[i/2u].a>>16)):0;
  return 1;
 }
 if(driver_ge_case()){
  static const uint32_t refs[]={0xbe140000,0xbe140004,0xbe140100,0xbe140104,0xbe14011c,0xbe14012c,
   0xbe140140,0xbe140144,0xbe140148,0xbe14014c,
   0xbe140180,0xbe140184,0xbe140188,0xbe14018c,0xbe140190,0xbe140194,0xbe140198,0xbe1401a0,0xbe1401b0,
   0xbc800100,0xbc800104,0xbc800108,0xbc80010c,0xbc100050,0xbc100058};
  unsigned i=(addr-0x88120000u)/4u;
  unsigned wr=i/2u<N(refs)&&(!legacy_worker_case())&&(refs[i/2u]==0xbe140104u||refs[i/2u]==0xbc800108u);
  *v=i/2u<N(refs)?(i%2u?(wr?0xad090000u:0x8d090000u)|(refs[i/2u]&0xffffu):0x3c080000u|(refs[i/2u]>>16)):0;
  return 1;
 }
 /* Synthetic instructions: both bank paths, modern scaler, DMA, and
  * system clock reads. This intentionally cannot prove a live bank. */
 static const uint32_t words[]={0x3c08be14,0x8d090000,0x8d090100,0xad090180,
    0x3c08bc80,0x8d090100,0x3c08bc10,0x8d090050,0x8d090058};
 unsigned i=(addr-0x88120000u)/4u;
 *v=i<N(words)?words[i]:0;return 1;
}
static int ge_test_syscall(uintptr_t addr){
 if(!driver_ge_case())return -1;
 if(addr==(uintptr_t)(installed?installed:setter))return 0x100;
 if(addr==(uintptr_t)(graft?graft:sceDisplayGetFrameBuf))return 0x101;
 return -1;
}
static uintptr_t ge_test_fn(unsigned role){
 if(!driver_ge_case())return 0;
 switch(role){
 case PTV_DISPLAY_SET:return (uintptr_t)setter;
 case PTV_DISPLAY_GET:return (uintptr_t)sceDisplayGetFrameBuf;
 case PTV_GE_SIZE:return (uintptr_t)get_size;
 case PTV_GE_RESIZE:return (uintptr_t)set_size;
 case PTV_GE_LIST_SYNC:return (uintptr_t)poll_ge;
 case PTV_GE_DRAW_SYNC:return (uintptr_t)idle;
 case PTV_GE_ENQUEUE:return (uintptr_t)enqueue;
 case PTV_GE_CALLBACK_SET:return (uintptr_t)register_cb;
 case PTV_GE_CALLBACK_UNSET:return (uintptr_t)unregister_cb;
 default:return 0;
 }
}
static int cap_test_clock(uint32_t addr,uint32_t *v){
 if(observer_case!=14&&observer_case!=15&&!driver_ge_case())return 0;
 *v=mock_mmio(addr);return 1;
}
static int cap_test_get(void *ctx,unsigned role,uintptr_t addr,uint32_t *v){
 (void)ctx;assert((observer_case==8||observer_case==9||observer_case==13||observer_case==14||observer_case==15||driver_ge_case())&&(probe_retired()||(driver_ge_case()&&ge_j.active))&&!held);
 assert(addr==0x88100020u+8*role&&role<PTV_DC_COUNT);
 cap_calls++;if(logfd<0)cap_offline++;
 *v=role==PTV_DC_ADDR?0x04000000u:role==PTV_DC_ACTIVE?(observer_case==28&&time_us<1800000u?PTV_GE_HIGH:driver_ge_case()?sz:PTV_GE_LOW):PTV_GE_HIGH;
 return 1;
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
}
#include "exp08.h"
#include "fix12_09g_480i.h"
#include "fix13_04g_ge.h"
#include "fix18_04g_native.h"
/* Inject synthetic evidence around real, previously recorded Row data.
 * Not a simulation of the PSP module query or an automatic grant. */
static void ge_rec_test_row(Row *r){
 r->rec_reason=PTV_REC_OK;r->rec_read_bank=r->rec_candidate=r->bank;
 r->rec_coherent=1;r->rec_dma_agrees=PHYS(r->fb)==PHYS(r->dma[0])&&
  r->stride==r->dma[3]&&r->fmt<=3&&r->dma[1]==(unsigned)ptv_native_hw_format(r->fmt);
 r->rec_ctrl_l=r->legacy;r->rec_ctrl_m=r->reg[0];r->rec_clock=!!(r->mask&PTV_READ_SYS);
}
#include "../legacy_route.h"
typedef struct {PtvGeView fresh;unsigned t,calls,alive,current;int aspect,rc,preset;} LegacySim;
static uint32_t ls_time(void *c){return ((LegacySim*)c)->t;}
static int ls_run(void *c){return ((LegacySim*)c)->alive;}
static void ls_capture(void *c,PtvGeView *v){*v=((LegacySim*)c)->fresh;}
static int ls_aspect(void *c){return ((LegacySim*)c)->aspect;}
static int ls_current(void *c){return ((LegacySim*)c)->current;}
static int ls_select(void *c,int preset){LegacySim *s=c;s->calls++;s->preset=preset;return s->rc;}
static int replay_legacy_prepare(void){
 PtvAccess permit={PTV_R_LEGACY|PTV_R_CLOCK_ENABLE|PTV_R_DMA_CLOCK,PTV_A_L_PRESET,PTV_PROOF_DRIVER_VERIFIED};
 for(unsigned i=0;i<N(exp08);i++){
  Row early=replay_row(&exp08[i][0]),game=replay_row(&exp08[i][1]);
  ge_rec_test_row(&early);ge_rec_test_row(&game);
  early.rec_ctrl_l=game.rec_ctrl_l=3;early.rec_ctrl_m=game.rec_ctrl_m=0;
  /* EXP08 did not capture these clocks or pending getter; simulate
   * their independent current confirmation rather than claim measurement. */
  early.rec_clock=game.rec_clock=1;early.sys[0]=game.sys[0]=0x40000;
  PtvGeView a=ge_view(&early),b=ge_view(&game);
  assert(ptv_legacy_early(&a)&&ptv_legacy_preset_allowed(&permit,&a));
  for(unsigned fault=0;fault<13;fault++){
   LegacySim s={a,500000,0,1,1,0,0,0};
   PtvLegacyPrep p={0};
   PtvLegacyIo io={&s,ls_time,ls_run,ls_capture,ls_aspect,ls_current,ls_select};
   PtvAccess access=permit;
   if(fault==1)s.t=PTV_LEGACY_EARLY_US;
   if(fault==2)s.current=0;
   if(fault==3)s.fresh.coherent=0;
   if(fault==4)s.fresh.clock_checked=0;
   if(fault==5)s.fresh.opposite=3;
   if(fault==6)s.aspect=-1;
   if(fault==7)access.ops=0;
   if(fault==8)s.fresh.dma_width=480;
   if(fault==9)s.fresh=b;
   if(fault==10)s.alive=0;
   if(fault==11)s.rc=-1;
   if(fault==12)access.proof=PTV_PROOF_LOCAL_REPLAY;
   int called=ptv_legacy_prepare(&p,&access,&io,&a);
   assert(called==(fault==0||fault==11)&&s.calls==(unsigned)called);
   assert(ptv_legacy_prepared(&p,&b)==(fault==0));
   if(called){
    assert(s.preset==5);
    assert(!ptv_legacy_prepare(&p,&access,&io,&a)&&s.calls==1);
    PtvGeView bad=b;bad.g.mode=b.g.mode==0x6d1?0x2d2:0x6d1;
    assert(!ptv_legacy_prepared(&p,&bad));
   }
  }
  LegacySim s={a,500000,0,1,1,1,0,0};
  PtvLegacyPrep p={0};PtvLegacyIo io={&s,ls_time,ls_run,ls_capture,ls_aspect,ls_current,ls_select};
  assert(ptv_legacy_prepare(&p,&permit,&io,&a)&&s.preset==1);
  assert(!ptv_legacy_prepared(&p,&b));b.g.realy=360;b.g.shifty=60;
  assert(ptv_legacy_prepared(&p,&b));
 }
 puts("PASS legacy EXP08 early preset replay 70 cases (clock and ABI simulated)");
 return 0;
}
int main(int argc,char**argv){
 compact_log=getenv("FIX27_COMPACT")!=NULL;
 if(argc==2&&!strcmp(argv[1],"package_cfg")){
  for(int i=0;i<=3;i++){
   FILE *fp=fopen("../PSPTVFullscreen.cfg","rb");assert(fp);
   Config c={.mode=-1};int ch;
   while((ch=fgetc(fp))!=EOF)cfg_byte(&c,c.bytes==7?'0'+i:ch);
   fclose(fp);cfg_finish(&c);assert(c.bytes<PTV_CFG_MAX&&!c.err&&c.mode==i);
  }
  const char *cfg_cases[]={"filter=3","log=1\nfilter=3","filter=3\r\nLOG = 1 # test","filter=3\nlog=0","filter=3\nlog=1\nlog=1","filter=3\nlog=x"};
  for(unsigned i=0;i<N(cfg_cases);i++){
   Config c={.mode=-1};
   for(const char *q=cfg_cases[i];*q;q++)cfg_byte(&c,*q);
   cfg_finish(&c);assert(!c.err&&c.mode==3&&((c.logging==2)==(i==1||i==2)));
  }
  puts("PASS bilingual CFG 0-3 and logging");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"early09")){
  running=1;model=8;tachyon=0x00820000;fw=0x06060110;mode=0x6d1;
  startup.trace.status=startup.cfg.status=PTV_IO_MISSING;
  startup.first_mode=0xd1;startup.first_w=720;startup.first_h=503;
  recognized_native_case=1;matrix=1;n09test=2;
  early09();assert(startup.early09[0]==4&&!native_selects);
  n09test=1;choice=3;early09();assert(!native_selects);choice=0;
  startup.trace.status=PTV_IO_OK;early09();assert(!native_selects);startup.trace.status=PTV_IO_MISSING;
  aspect_test=1;early09();assert(!native_selects);aspect_test=0;
  mode=0x2d2;early09();assert(!native_selects);mode=0x6d1;
  time_us=600001;early09();assert(!native_selects);time_us=9000;
  early09();assert(startup.early09[0]==5&&nr_life.latch&&native_selects==1);
  early09();assert(native_selects==1);
  puts("PASS 09g D1 early selector, exclusions and single dispatch");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"status24")){
  scenario=122;recognition_enabled=1;logfd=99;
  strcpy(dir,REC_ROOT_MS "/run_00000001");time_us=123456;
  confirms=17;live_obs_samples=6;live_obs_resumed=2;live_obs_timeout=1;
  live_obs_draw=3;live_obs_last[2]=PTV_REC_SPLIT;
  ge_time_note(GE_TIME_WIDEN,400,0);ge_time_note(GE_TIME_WIDEN,230,1);
  ge_time_note(GE_TIME_VERIFY,120,1);ge_phase_last[4]=0x2d2;
  assert(progress_save(1,2)&&files==closed&&files==1);
  fputs(logdata,stdout);return 0;
 }
 if(argc==2&&!strcmp(argv[1],"timing_ram")){
  recognition_enabled=1;logfd=-1;ram_trace_reset();
  ge_time_note(GE_TIME_WIDEN,987,0);ge_time_note(GE_TIME_RESTORE,654,1);
  ge_time_note(GE_TIME_VERIFY,321,1);
  assert(progress_save(1,0)&&ram_saved==1&&strstr(logdata,"widenN widenFail")&&
         strstr(logdata,"RAM_TRACE_END"));
  char *p=strstr(logdata,"EXP21_FIX27 HEX ");assert(p);
  char *end=strstr(p,"\nRAM_TRACE_END");assert(end);*end=0;
  fputs(p,stdout);return 0;
 }
 if(argc==2&&!strcmp(argv[1],"legacy_prepare"))return replay_legacy_prepare();
 if(argc==3&&!strcmp(argv[1],"flat_storage")){
  flat_case=atoi(argv[2]);recognized_worker_case=1;test_model=4;rec_worker_chip=0x00720000;
  startup_case=4;app=PSP_INIT_KEYCONFIG_GAME;mode=0x2d2;time_us=20000;
  sim_limit=flat_case==5?52000000:24000000;sz=LOW;
  assert(module_start(0,0)==0&&registered_worker(0,0)==0);
  if(flat_case==5){
   assert(!rec_obs.opened&&rec_obs.boot_snaps==8&&rec_obs.polls>100);
   assert(strstr(logdata,"SCREEN_API")&&strstr(logdata,"SCREEN_FB")&&strstr(logdata,"READ_STATE"));
  }else{
   assert(rec_obs.opened==1&&trace_flat&&strstr(logdata,"STORAGE_FLAT selected")&&strstr(logdata,"OBS_SEQ"));
   assert(storage_ef==(flat_case==1||flat_case==4));
   if(flat_case==2)assert(rec_obs.boot_snaps>=2);
   if(flat_case==3)assert(flat_creates==2&&flat_collision>=2&&rec_session_dirs==1);
   if(flat_case==4)assert(flat_ms&&flat_ef&&rec_session_dirs==2);
   /* Same trace_path is used by rotating and appending, never by mkdir. */
   char path[128];assert(trace_path(path,sizeof(path),1)&&strstr(path,"_trace01.txt"));
   assert(!strstr(path,REC_LOG_FOLDER "/"));
  }
  assert(!write_count&&!resize_count&&!enqueue_count&&files==closed);
  printf("PASS flat storage case=%d flat_opens=%u roots=%u boot_snapshots=%u rows=%u\n",flat_case,flat_opens,rec_session_dirs,rec_obs.boot_snaps,rows);
  return 0;
 }
 if(argc==3&&!strcmp(argv[1],"legacy_worker")){
  observer_case=32+atoi(argv[2]);oldboard=1;recognized_worker_case=1;
  test_model=observer_case==32?8:observer_case==33?10:2;rec_worker_chip=0x00810000u;
  app=PSP_INIT_KEYCONFIG_GAME;mode=observer_case==33||observer_case==38||observer_case==41?0x6d1:0x2d2;
  startup_case=observer_case==32||observer_case==38?4:23;
  if(observer_case==34)startup_case=6; /* trace */
  if(observer_case==35)startup_case=7; /* malformed cfg */
  if(observer_case==36)failcase=1; /* preset returns failure */
  if(observer_case==39)failcase=3; /* ambiguous bank */
  time_us=20000;sim_limit=24000000u;sz=LOW;
  if(observer_case>=40){rearm_case=observer_case==40?2:4;sim_limit=102000000u;}
  if(compact_log){test_model=2;rec_worker_chip=0x00600000;}
  memset(vram,0x35,sizeof(vram));
  assert(module_start(0,0)==0&&registered_worker(0,0)==0);
  unsigned success=observer_case==32||observer_case==33||observer_case==38||observer_case>=40;
  unsigned called=success||observer_case==36;
  if((unsigned)preset_calls!=called||(success&&!confirms))fprintf(stderr,
   "legacy %d calls=%d confirmed=%u proof=%u read=%x ops=%x dg=%x rec=%u shape=%u request=%u boot=%u\n",
   observer_case,preset_calls,confirms,recognition_plan.permit.proof,recognition_plan.permit.reads,
   recognition_plan.permit.ops,rec_driver.dg.missing,rec_obs.first.rec_reason,rec_driver.legacy.called,
   rec_auto_diag[0],rec_driver.legacy_bootstrap_seen);
  assert((unsigned)preset_calls==called&&rec_driver.legacy.called==called&&!native_selects&&!native_refreshes);
  assert((confirms>0)==success&&probe_retired()&&sz==LOW&&files==closed);
  if(compact_log){
   assert(ge_path==3&&confirms&&(getenv("NO_LOG")?(!ram_saved&&!ram_opens):ram_saved)&&files==closed&&!rec_session_dirs);
   printf("PASS compact 03g path=%u frames=%u restores=%u\n",ge_path,confirms,restores);return 0;
  }
  assert(strstr(logdata,"LEGACY_PREP called mode aspect rc us"));
  if(called)assert(strstr(logdata,"LEGACY_PREP_SAMPLE"));
  assert(!rec_driver.scaler.stores[PTV_SR_LEGACY]&&!rec_driver.scaler.stores[PTV_SR_DMA]);
  if(!success)assert(!write_count&&!resize_count);
  if(observer_case>=40){
   fprintf(stderr,"legacy rearm case=%d entries=%u restores=%u resumes=%u warm=%u confirms=%u\n",observer_case,entries,restores,resumes,outer_quick_rearms,confirms);
   assert(entries>=4&&restores==entries&&resumes==entries-1&&confirms>100&&width==480&&window==1);
  }
  if(success){
   running=1;sim_limit=time_us+1000000;
   Row rr;sample_recognized(&rr);PtvGeView vv=ge_view(&rr);
   assert(rec_legacy_pair(&vv));rec_driver.legacy_slot.uid++;
   assert(!rec_legacy_pair(&vv));rec_driver.legacy_slot.uid--;
   vv.g.realy=360;vv.g.shifty=60;assert(!rec_legacy_pair(&vv));
  }
  printf("PASS production Legacy case=%d model=%d preset_calls=%d confirms=%u rollback=%u\n",
    observer_case,test_model,preset_calls,confirms,restores);return 0;
 }
 if(argc==2&&!strcmp(argv[1],"success_baseline")){
  /* Real FIX18 captures, decoded with current production classification. */
  PtvScalerEvidence e={0};e.status=PTV_SR_COMPLETE;e.uid=0x00c9c65b;e.base=0x88089100;e.bytes=0xc600;
  e.select_off=0x8914;e.refresh_off=0x7fd8;
  e.loads[PTV_SR_EXT]=0x1ff;e.loads[PTV_SR_DMA]=15;e.loads[PTV_SR_SYS]=7;
  e.stores[PTV_SR_LEGACY]=1;e.stores[PTV_SR_EXT]=0xff;e.stores[PTV_SR_DMA]=15;e.stores[PTV_SR_SYS]=4;
  PtvAcGroup g={0};g.family=PTV_F_LCDC;g.roles=PTV_ABI_LCDC;
  g.slot[PTV_LCDC_SELECT]=(PtvAcSlot){e.base+e.select_off,(int)e.uid,e.base,e.bytes,PTV_LCDC_LOWIO,0};
  g.slot[PTV_LCDC_REFRESH]=(PtvAcSlot){e.base+e.refresh_off,(int)e.uid,e.base,e.bytes,PTV_LCDC_LOWIO,0};
  PtvScalerClocks k={3,3,0xde3d,0x07ad2601,3,PTV_SIG_P_GAME};
  PtvDriverNativeRead rd=ptv_dn_read(0x06060010,&e,&k,&g);
  assert(!rd.missing&&rd.plan.permit.reads==0x1bf);
  for(unsigned i=0;i<N(fix18_native);i++){
   PtvNativeView v=nr_view(&fix18_native[i].r);
   unsigned shape=ptv_nr_shape(&v);
   if(i<3){
    assert(shape==PTV_NR_BASE_P&&ptv_dn_ops(0x06060010,&rd,&g,&v,1)==(PTV_A_M_PRESET|PTV_A_M_REFRESH));
   }else{
    assert(shape==PTV_NR_SCALED_P&&v.g.realx==698&&v.g.realy==480&&!ptv_dn_ops(0x06060010,&rd,&g,&v,1));
   }
  }
  assert(fix18_native[1].event==PTV_NR_SELECT&&fix18_native[1].value==5&&!fix18_native[1].rc);
  assert(fix18_native[2].event==PTV_NR_REFRESH&&fix18_native[2].value==2&&!fix18_native[2].rc);
  assert(fix18_native[4].event==PTV_NR_DONE&&fix18_native[4].value==PTV_NATIVE_CONFIRMED);
  /* EXP08 03g prepared geometries: existing fixture explicitly assumes
   * pending FB and inactive opposite control. No real current grant. */
  for(unsigned i=0;i<N(exp08);i++){
   Row early=replay_row(&exp08[i][0]),base=replay_row(&exp08[i][1]);
   assert(early03(&early));
   ge_rec_test_row(&base);
   base.rec_ctrl_l=base.reg[0];base.rec_ctrl_m=base.legacy;
   PtvGeView v=ge_view(&base);
   assert(ptv_ge_profile(&v)==(v.g.mode==0x6d1?PTV_GP_LEGACY_I:PTV_GP_LEGACY_P)&&ptv_ge_base(&v));
  }
  /* Preserve both measured modern GE profiles from FIX13. */
  for(int inter=0;inter<2;inter++){
   Row r=replay04_ge_row(inter);ge_rec_test_row(&r);PtvGeView v=ge_view(&r);
   assert(ptv_ge_base(&v)&&ptv_ge_profile(&v)==(inter?PTV_GP_I7:PTV_GP_P0));
  }
  printf("PASS real-success baseline FIX18 Native P=%zu, EXP08 legacy GE=%zu, FIX13 modern GE=2 (shape replay; no hardware writes)\n",N(fix18_native),N(exp08));
  return 0;
 }

 if(argc==2&&!strcmp(argv[1],"ram_journal")){
  recognition_enabled=1;ram_trace_reset();logfd=-1;
  out("RAM_OLD_SENTINEL\n");
  for(unsigned i=0;i<4096;i++)out("0123456789abcdef\n");
  out("RAM_NEW_SENTINEL\n");
  assert(ram_trace_count==RAM_TRACE_CAP&&ram_trace_seq>RAM_TRACE_CAP&&ram_trace_gap==ram_trace_seq);
  assert(ram_trace_save(0,0)&&ram_saved==1&&ram_saved_gap==ram_trace_gap);
  assert(!strstr(logdata,"RAM_OLD_SENTINEL")&&strstr(logdata,"RAM_NEW_SENTINEL")&&strstr(logdata,"RAM_TRACE_END"));
  out("RAM_NEXT_SENTINEL\n");
  assert(ram_trace_save(0,0)&&ram_saved==2&&ram_slot_mask==3&&files==closed);
  assert(strstr(logdata,"RAM_NEXT_SENTINEL"));
  puts("PASS bounded RAM tail wrap, end marker and two-slot snapshots");return 0;
 }
 if(argc==2&&!strcmp(argv[1],"ge-lifetime-window")){
  recognition_enabled=1;ge_first_visible=0;start=0;time_us=181000000u;
  ge_rec_start=time_us;auto_ge=0;
  assert(!ge_initial_limit(0)&&ge_initial_limit(3));
  time_us+=GE09_INITIAL_WINDOW_US;assert(ge_initial_limit(0));
  ge_rec_start=time_us;auto_ge=1;
  assert(!ge_initial_limit(0));time_us+=AUTO_GE_INITIAL_WINDOW_US;
  assert(ge_initial_limit(0));
  ge_first_visible=1;assert(!ge_initial_limit(3));
  puts("PASS recognized GE per-dispatch timer beyond boot window");return 0;
 }
 if(argc==3&&!strcmp(argv[1],"observer")){
  observer_case=atoi(argv[2]);recognized_worker_case=1;
  if(getenv("GE_AUDIT_TIMING")){
   audit_timing=1;audit_full_frame=getenv("GE_AUDIT_FULL_FRAME")!=NULL;
   audit_stress=getenv("GE_AUDIT_STRESS")!=NULL;
   if(getenv("GE_AUDIT_MMIO_US"))audit_mmio_us=atoi(getenv("GE_AUDIT_MMIO_US"));
   if(getenv("GE_AUDIT_API_US"))audit_api_us=atoi(getenv("GE_AUDIT_API_US"));
   if(getenv("GE_AUDIT_CLOCK_US"))audit_clock_us=atoi(getenv("GE_AUDIT_CLOCK_US"));
   if(getenv("GE_AUDIT_BLANK_US"))audit_blank_us=atoi(getenv("GE_AUDIT_BLANK_US"));
   assert(audit_mmio_us<=50&&audit_api_us<=50&&audit_clock_us<=50&&audit_blank_us>=100&&audit_blank_us<=2500);
  }
  if(getenv("GE_RESTORE_FAULT"))restore_fault=atoi(getenv("GE_RESTORE_FAULT"));
  if(getenv("GE_NATIVE_PACE"))pace_period=(unsigned)strtoul(getenv("GE_NATIVE_PACE"),0,10);
  if(getenv("GE_LOG_FAULT"))ge_log_fault=atoi(getenv("GE_LOG_FAULT"));
  if(getenv("GE_RETRY_FAULT"))retry_fault=atoi(getenv("GE_RETRY_FAULT"));
  if(getenv("GE_PREP_FAULT"))prep_fault=atoi(getenv("GE_PREP_FAULT"));
  if(getenv("GE_LIVE_SAMPLE_FAULT"))live_sample_fault=atoi(getenv("GE_LIVE_SAMPLE_FAULT"));
  if(getenv("GE_FORMAT_FAULT"))format_fault=atoi(getenv("GE_FORMAT_FAULT"));
  if(getenv("GE_BUFFER_FAULT"))buffer_fault=atoi(getenv("GE_BUFFER_FAULT"));
  if(getenv("GE_COMMIT_COST"))commit_cost=atoi(getenv("GE_COMMIT_COST"));
  if(getenv("GE_WIDEN_FAULT"))widen_fault=atoi(getenv("GE_WIDEN_FAULT"));
  if(getenv("GE_CLAIM_FAULT"))claim_fault=atoi(getenv("GE_CLAIM_FAULT"));
  if(getenv("GE_STALL_FAULT"))stall_fault=atoi(getenv("GE_STALL_FAULT"));
  if(getenv("GE_P0_ZERO"))p0_zero=atoi(getenv("GE_P0_ZERO"));
  test_model=3;rec_worker_chip=0x00810000u;
  app=PSP_INIT_KEYCONFIG_GAME;mode=0x6d1;startup_case=4;
  time_us=20000u;sim_limit=observer_case==0?800000000u:22000000u;
  if(observer_case==1||observer_case==7)storage_fault=5;
  if(observer_case==7)sim_limit=72000000u;
  if(observer_case==8)sim_limit=40000000u;
  if(observer_case==9)storage_fault=5;
  if(observer_case==14||observer_case==15){mode=observer_case==14?0x2d2:0x6d1;recognized_native_case=observer_case==14?2:1;test_model=8;rec_worker_chip=0x00720000u;sim_limit=22000000u;}
  if(driver_ge_case()){
   mode=0x2d2;startup_case=23;sz=LOW;if(observer_case==17)scenario=10;
   test_model=8;rec_worker_chip=0x00720000u;sim_limit=24000000u;
   if(observer_case>=18)startup_case=observer_case==19?24:observer_case==22?6:observer_case==23?7:observer_case==24?16:4;
   if(observer_case==20||observer_case==21||observer_case==31)recognized_native_case=observer_case==20?3:2;
   if(observer_case==26){startup_case=23;rearm_case=5;sim_limit=102000000u;}
   if(observer_case==27){startup_case=23;sim_limit=18000000u;}
   if(observer_case==28||observer_case==29)startup_case=23;
   if(ge_log_fault==1||ge_log_fault==4||ge_log_fault==5)storage_fault=5;
   if(ge_log_fault==4)boot_fault=2;
  }
  if(compact_log){test_model=3;rec_worker_chip=0x00810000;miss_title=getenv("MISS_TITLE")!=NULL;}
  if(audit_stress){assert(observer_case==29);sim_limit=65000000u;}
  if(observer_case==13){startup_case=23;storage_fault=5;api_case=3;sim_limit=40000000u;}
  if(observer_case==10||observer_case==11||observer_case==12){mode=0x2d2;recognized_native_case=2;startup_case=observer_case==10?0:observer_case==11?16:6;}
  if(observer_case==2)log_fault=6;
  if(observer_case==4)startup_case=16;
  if(observer_case==6){startup_case=0;recognized_native_case=1;storage_fault=5;sim_limit=22000000u;}
  assert(module_start(0,0)==0&&registered_worker(0,0)==0);
  if(compact_log){
   printf("compact path=%u fallback=%u entries=%u restores=%u sync=%u missed=%u frames=%u retired=%d saved=%u errors=%u\n",ge_path,ge_generic_only,entries,restores,ge_sync_returns,ge_edge_misses,confirms,probe_retired(),ram_saved,ram_save_errors);
   assert(files==closed&&logfd<0&&!rec_session_dirs&&probe_retired()&&sz==LOW&&!held&&!hooked);
   assert(confirms&&restores==entries);
   if(getenv("NO_LOG")){assert(!ram_saved&&!ram_opens&&!log_enabled&&ge_path==4);return 0;}
   if(ge_log_fault==4){
    assert(ram_save_errors&&ram_save_errors<=3&&!ram_saved);
    for(int q=0;q<5;q++)assert(!ram_trace_save(NULL,0));
    assert(ram_save_errors==3&&ram_opens==6&&!ram_saved);
   }
   else assert(ram_slot_mask==3&&strstr(logdata,"GE27 HEX")&&strstr(logdata,"RAM_TRACE_END"));
   if(miss_title)assert(ge_sync_returns&&ge_generic_only&&ge_path==0&&ge_edge_misses>=2);
   else assert(ge_path==4);
   if(audit_stress)assert(stress_opens==10&&stress_closes==10&&stress_visible_mask==7);
   if(ge_log_fault!=4)assert(strstr(logdata,"PREFIX_END")&&strstr(logdata,"FIRST_SAMPLE")&&strstr(logdata,"EVENTS HEX")&&strstr(logdata,"TAIL_BEGIN"));
   puts("PASS FIX27 compact worker");return 0;
  }
  if(audit_timing){
   const char *path=getenv("GE_AUDIT_TRACE");
   if(path){FILE *f=fopen(path,"wb");assert(f);fwrite(logdata,1,nlog,f);assert(!fclose(f));}
   printf("AUDIT mmio_us=%u api_us=%u blank_us=%u charges=%u charged_us=%u entries=%u restores=%u confirms=%u width=%u window=%u fence_blank=%u claim_recovered=%u cleanup=%u logs_closed=%u full_frame=%u crossings=%u outside_submit=%u\n",
    audit_mmio_us,audit_api_us,audit_blank_us,audit_charges,audit_elapsed,entries,restores,confirms,width,window,fence_miss[2],claim_recovered,probe_retired()&&sz==LOW&&!installed&&!graft&&!held&&!recovering,files==closed&&logfd<0,audit_full_frame,audit_crossings,audit_outside_submit);
   if(audit_stress)printf("STRESS opens=%u closes=%u gaps=%u visible_mask=%u return1_us=%u return2_us=%u return3_us=%u pace_calls=%u\n",stress_opens,stress_closes,stress_gaps,stress_visible_mask,stress_first_visible[0],stress_first_visible[1],stress_first_visible[2],pace_calls);
   if(audit_stress){
    assert(stress_opens==10&&stress_closes==10&&stress_gaps==1&&stress_visible_mask==7&&
      stress_first_visible[0]<3000000u&&stress_first_visible[1]<3000000u&&stress_first_visible[2]<3000000u&&
      pace_calls&&confirms>0&&entries>=4&&entries==restores&&width==480&&window==1&&
      sz==LOW&&probe_retired()&&!installed&&!graft&&!held&&!recovering&&files==closed&&logfd<0&&
      strstr(logdata,"GE_PROOF_TRANSIENT_WAITS")&&ge_phase_time[GE_TIME_WIDEN].n&&
      ge_phase_time[GE_TIME_VERIFY].n&&strstr(logdata,"GE_TIME_VERIFY"));
    if(audit_mmio_us>=6)assert(proof_transient_waits>0);
   }
   return 0; /* Report, not a product pass/fail. Original checks still run without audit mode. */
  }
  if(!(time_us>=sim_limit&&(rec_obs.polls>50||(driver_ge_case()&&confirms>0&&rec_obs.polls>10))&&files==closed&&logfd<0))fprintf(stderr,"observer=%d time=%llu limit=%llu polls=%u files=%d closed=%d logfd=%d confirmed=%u\n",observer_case,(unsigned long long)time_us,(unsigned long long)sim_limit,rec_obs.polls,files,closed,logfd,confirms);
  assert(time_us>=sim_limit&&(rec_obs.polls>50||(driver_ge_case()&&confirms>0&&rec_obs.polls>10))&&files==closed&&logfd<0);
  if(!driver_ge_case())assert(!write_count&&!resize_count&&!enqueue_count&&!native_calls&&!preset_calls);
  if(observer_case==6||observer_case==15){assert(native_selects==1&&!native_refreshes&&nr_pending&&nr_count>0);}
  else if(observer_case==10||observer_case==11||observer_case==14)assert(native_selects==1&&native_refreshes==1&&nr_life.latch&&nr_result==PTV_NATIVE_CONFIRMED);
  else if(!driver_ge_case())assert(!native_selects&&!native_refreshes&&!reads&&!reg_reads);
  switch(observer_case){
   case 0:assert(rec_obs.polls>3000&&rows>256&&!rec_obs.exhausted&&strstr(logdata,"OBS_STATS"));break;
   case 1:assert(rec_obs.open_rounds>=3&&rec_obs.opened==1&&strstr(logdata,"OBS_SEQ")&&rec_obs.seq_next>12);break;
   case 2:assert(rec_obs.open_rounds>=2&&rec_obs.opened>=1&&strstr(logdata,"API_SCAN_DONE")&&rec_obs.seq_next>12);break;
   case 3:assert(rec_obs.exhausted&&rec_obs.opened==1&&ram_saved&&!rec_obs.count&&!rec_obs.lost&&strstr(logdata,"TRACE_LIMIT_RAM_CONTINUATION"));break;
   case 4:assert(rec_obs.input_checks>=2&&rec_obs.cfg_valid&&rec_obs.claim.status==PTV_IO_OK&&
                !recognition_plan.permit.ops&&strstr(logdata,"INPUT_RECHECK observation_only"));break;
   case 5:assert(observer_injected&&rec_obs.opened>=2&&strstr(logdata,"OBS_SEQ")&&rec_obs.seq_next>12);break;
   case 6:assert(rec_obs.open_rounds>=2&&rec_obs.opened==1&&strstr(logdata,"NATIVE_OUTCOME"));break;
   case 7:assert(rec_obs.open_rounds>8&&rec_obs.opened==1&&rec_obs.lost>0&&rec_obs.seq_next>60);break;
   case 8:assert(rec_driver.track.stable&&rec_driver.track.epoch>=2&&rec_driver.track.latest.valid==7&&
           cap_calls>0&&!recognition_plan.permit.ops&&!recognition_plan.permit.reads&&
           strstr(logdata,"DRIVER_CAPS_READ_ONLY_NO_MMIO_GRANT")&&strstr(logdata,"ROUTE_REQUIREMENTS"));break;
   case 9:assert(cap_offline>0&&rec_obs.opened==1&&rec_driver.track.stable&&
                rec_driver.track.latest.valid==7&&strstr(logdata,"DRIVER_GET GE_PHYSICAL_SIZE")&&
                !recognition_plan.permit.ops&&!recognition_plan.permit.reads);break;
   case 10:assert(nr_transactions==2&&nr_tx[0].result==PTV_NATIVE_NO_CALL&&nr_tx[1].result==PTV_NATIVE_CONFIRMED&&nr_reported==2);break;
   case 11:assert(nr_policy_recovered&&nr_transactions==1&&nr_reported==1&&startup.decision==PTV_START_CFG_ERROR);break;
   case 12:assert(!nr_transactions&&!nr_policy_ok&&!nr_policy_recovered&&!rec_obs.input_checks);break;
   case 13:assert(startup.decision==PTV_START_NO_PROOF&&rec_obs.opened&&cap_offline&&
     rec_driver.track.stable&&rec_driver.track.latest.valid==7&&rec_auto_diag[0]==1&&
     !rec_auto_diag[1]&&!rec_auto_diag[5]&&!recognition_plan.permit.ops&&!ge_rec_plan.scope&&
     strstr(logdata,"GE_AUTONOMY")&&strstr(logdata,"DRIVER_GET GE_PHYSICAL_SIZE")&&
     strstr(logdata,"CAP_PROFILE")&&rec_driver.structure.stable&&
     rec_driver.profile.resources==7&&rec_driver.profile.paths==3&&
     rec_driver.abi_inventory.sdk_groups==3&&rec_driver.abi_inventory.current_groups==7&&
     strstr(logdata,"ABI_INVENTORY")&&rec_driver.scaler.status==PTV_SR_COMPLETE&&
     rec_driver.scaler.loads[PTV_SR_LEGACY]==1&&rec_driver.scaler.loads[PTV_SR_MODERN]==1&&
     rec_driver.scaler.stores[PTV_SR_EXT]==1&&rec_driver.clocks.scope==3&&
     !rec_driver.clocks.valid&&strstr(logdata,"SCALER_LOAD_REFS")&&
     strstr(logdata,"SCALER_REFS_NO_BANK_OR_OPERATION_GRANT"));break;
   case 16:case 28:case 29:
    if(pace_period==~0u){
     assert(!pace_calls&&!entries&&!confirms&&probe_retired()&&sz==LOW&&
       strstr(logdata,"GE_NATIVE_READY_TIMEOUT"));
     break;
    }
    if(pace_period)assert(pace_calls&&strstr(logdata,"GE_NATIVE_PACE"));
    if(ge_log_fault){
     assert(confirms>0&&ram_trace_gap&&ram_opens&&probe_retired()&&sz==LOW&&entries==restores);
     if(ge_log_fault==4){assert(!ram_saved&&ram_save_errors&&ram_trace_count);break;}
     assert(ram_saved&&strstr(logdata,"RAM_TRACE_TAIL")&&strstr(logdata,"RAM_TRACE_END")&&strstr(logdata,"GE_RECOGNIZED_RESULT"));
     if(ge_log_fault==5)assert(ram_live_save&&strstr(logdata,"held sharp entries restores confirms")&&strstr(logdata,"widenN widenFail"));
     assert(strstr(logdata,"GE_TIME_WIDEN")&&strstr(logdata,"GE_TIME_VERIFY"));
    }
    if(restore_fault){
     assert(entries==restores&&entries>=2&&confirms>live_sample_confirm&&
       strstr(logdata,"GE_RESTORE_RETRY"));
     if(restore_fault==1)assert(restore_injected==2&&restore_retried==2&&!restore_retry_exhausted);
     if(restore_fault==2)assert(restore_injected==1&&!restore_retried);
     if(restore_fault==3)assert(restore_injected==3&&restore_retried==2&&restore_retry_exhausted==1);
     if(restore_fault==4)assert(restore_pair_reads&&restore_pair_waits);
    }
    if(live_sample_fault){
     assert(live_sample_reads&&live_obs_samples&&confirms>live_sample_confirm&&
       entries==restores&&strstr(logdata,"GE_LIVE_OBS_LAST"));
     if(live_sample_fault==3)assert(live_obs_timeout&&entries>live_sample_entry);
     else assert(!live_obs_timeout&&entries==live_sample_entry&&(live_obs_resumed||live_obs_draw));
     if(live_sample_fault==4)assert(live_obs_draw);
     if(live_sample_fault==5)assert(live_obs_last[2]==PTV_REC_SPLIT);
     if(live_sample_fault==3)assert(strstr(logdata,"REASON OBSERVATION_TIMEOUT"));
    }
    if(format_fault){
     assert(format_draws>=3&&format_prime_draws&&confirms&&entries==restores&&
       strstr(logdata,"GE_SOURCE_FORMATS")&&strstr(logdata,"PRIME_SOURCE"));
     if(format_fault==1)assert(format_seen==10);
     else assert(format_seen==2);
    }
    if(retry_fault==1)assert(retry_allocs>=5&&confirms&&strstr(logdata,"GE_RETRY_SCHEDULE"));
    if(retry_fault==2)assert(retry_resize_failures==4&&confirms&&strstr(logdata,"GE_RETRY_SCHEDULE"));
    if(buffer_fault==6){
     assert(!confirms&&!write_count&&enqueue_count==1&&sz==HIGH&&!probe_retired()&&
      rec_obs.cleanup_saved>=2&&!rec_obs.lost&&!rec_obs.count&&strstr(logdata,"GE_CLEANUP_OBS")&&logfd<0);
     break;
    }
    if(buffer_fault==4)assert(shrink_during_skew&&strstr(logdata,"GE_UNCLAIMED_RETIRED"));
    if(buffer_fault==5)assert(!shrink_during_skew&&rec_obs.cleanup_saved>=2&&strstr(logdata,"GE_CLEANUP_OBS"));
    if(buffer_fault==2)assert(buffer_bad_samples==6&&strstr(logdata,"GE_PHASE_READY"));
    if(buffer_fault==1)assert(buffer_format_draws>=2&&strstr(logdata,"GE_PREBUFFER_SOURCE"));
    if(buffer_fault==3)assert(buffer_busy==3&&strstr(logdata,"GE_PHASE_READY"));
    if(prep_fault==4){
     assert(prep_fence&&strstr(logdata,"GE_ALIAS_RESULT")&&!confirms&&!enqueue_count&&!write_count&&sz==LOW&&probe_retired());
     break;
    }
    if(commit_cost)assert(commit_delays&&entries&&restores==entries&&width==480&&window==1);
    if(widen_fault==3){
     assert(widen_injected==6&&entries==2&&restores==2&&resize_count==2&&confirms>100&&
        strstr(logdata,"GE_WIDEN_NATIVE_RETRY"));
    }else if(widen_fault==7){
     assert(widen_injected==1&&fence_miss[5]&&entries==1&&restores==1&&
       confirms>100&&write_count==4&&width==480&&window==1);
     assert(strstr(logdata,"GE_WIDEN_RESULT ok tries stage lastFailure gate us width window 00000001 00000002 00000000 00000001"));
    }else if(widen_fault==6){
     assert(widen_injected==1&&fence_miss[2]&&entries==1&&restores==1&&
       confirms>100&&write_count==4&&width==480&&window==1);
     assert(strstr(logdata,"GE_WIDEN_RESULT ok tries stage lastFailure gate us width window 00000001 00000002 00000000 00000001"));
    }else if(widen_fault==5){
     assert(widen_injected==2&&verify_after_blank>0&&entries==1&&restores==1&&
        resize_count==2&&confirms>100&&write_count==4&&width==480&&window==1);
     assert(strstr(logdata,"GE_WIDEN_RESULT ok tries stage lastFailure gate us width window 00000001 00000001 00000000 00000000"));
    }else if(widen_fault==4){
     assert(widen_injected==1&&entries==1&&restores==1&&resize_count==2&&confirms>100&&
        strstr(logdata,"GE_WIDEN_RESUME_WINDOW ok tries stage 00000001 00000002 00000000"));
     assert(write_count==4); /* one width + one window, then restore each */
    }else if(widen_fault){
     assert(widen_injected==1&&entries==1&&restores==1&&resize_count==2&&confirms>100);
     assert(strstr(logdata,widen_fault==1?
       "GE_WIDEN_RESULT ok tries stage lastFailure gate us width window 00000001 00000002 00000000 00000001":
       "GE_WIDEN_RESULT ok tries stage lastFailure gate us width window 00000001 00000002 00000000 00000005"));
    }
    if(claim_fault)assert(claim_injected==1&&claim_miss[3]&&claim_retries&&claim_recovered&&
       (claim_last_reason==4||claim_last_reason==5)&&entries==1&&restores==1&&resize_count==2&&confirms>100&&
       strstr(logdata,"GE_CLAIM phase journal freshness final retries recovered")&&
       strstr(logdata,"GE_FENCE_MISSES sample vcount blank calls power reg scope"));
    if(stall_fault)assert(stall_injected==1&&entries==1&&restores==1&&confirms>100&&
       !strstr(logdata,"REASON GE_UNCONFIRMED_LIMIT"));
    if(p0_zero)assert(confirms>100&&entries==restores&&resize_count>=2&&
      strstr(logdata,"EXT 00000000 00000000 00000000 00000000 00000000 00000000 00000000 00000000 00000001")&&
      strstr(logdata,"GE_RECOGNIZED profile base contract scope physical_bytes 00000001 00000001 00000001 0000003F 00400000"));
    if(prep_fault==1)assert(prep_no_blank&&strstr(logdata,"GE_ALIAS_RESULT"));
    if(prep_fault==2)assert(prep_busy==3&&strstr(logdata,"GE_PHASE_READY"));
    if(prep_fault==3)assert(prep_fence==1&&strstr(logdata,"GE_ALIAS_RESULT attempts result elapsed_us 00000002 00000000"));
    if(!confirms)fprintf(stderr,"DGE missing=%x, scope=%x, ops=%x, read=%x, cap=%x, profile=%x, resize=%u, queue=%u, rows=%u, action=%u, reason=%u\n",
      rec_driver.dg.missing,ge_rec_plan.scope,recognition_plan.permit.ops,recognition_plan.permit.reads,rec_driver.track.latest.valid,rec_driver.profile.signal,resize_count,enqueue_count,rows,rec_auto_diag[7],rec_auto_diag[8]);
    assert(!native_selects&&!native_refreshes&&confirms>0&&resize_count>=2&&sz==LOW&&probe_retired()&&width==480&&window==1&&!installed&&!graft&&!cbptr&&
      strstr(logdata,"DRIVER_GE_CONTRACT"));
    if(observer_case==28)assert(rec_driver.track.latest.role[PTV_GE_RESIZE].alias==0&&rec_driver.track.latest.valid==7);
    break;
   case 18:case 19:case 24:case 25:case 30:
    if(!confirms)fprintf(stderr,"Auto case=%d request=%u scope=%x missing=%x native_attempts=%u GE_attempts=%u input=%u rows=%u\n",observer_case,rec_auto_diag[0],ge_rec_plan.scope,rec_driver.dg.missing,nr_life.attempts,rec_auto_diag[5],rec_driver.dn_input_ok,rows);
    assert(!native_selects&&!native_refreshes&&(observer_case==25?nr_transactions==2&&nr_tx[0].result==PTV_NATIVE_NO_CALL&&nr_tx[1].result==PTV_NATIVE_NO_CALL:!nr_transactions)&&confirms>0&&resize_count>=2&&sz==LOW&&probe_retired()&&width==480&&window==1&&!installed&&!graft&&!cbptr);
    assert(auto_ge&&rec_auto_diag[0]==2&&strstr(logdata,"DRIVER_GE_CONTRACT"));
    if(observer_case==19)assert(startup.cfg.status==PTV_IO_MISSING);
    if(observer_case==24)assert(rec_obs.input_checks&&rec_driver.dn_input_ok);
    break;
   case 20:case 31:
    assert(native_selects==1&&native_refreshes==(observer_case==31)&&nr_life.latch&&nr_life.ge_handoff&&
      nr_result==(observer_case==20?PTV_NATIVE_UNCONFIRMED:PTV_NATIVE_CONFIRMED)&&
      confirms>0&&resize_count>=2&&sz==LOW&&probe_retired()&&width==480&&window==1&&!installed&&!graft&&!cbptr&&auto_ge);
    break;
   case 21:
    assert(native_selects==1&&native_refreshes==1&&nr_life.latch&&!nr_life.ge_handoff&&
      nr_result==PTV_NATIVE_CONFIRMED&&!resize_count&&!enqueue_count&&!write_count&&!confirms&&!rec_auto_diag[0]);break;
   case 22:case 23:
    assert(!native_selects&&!native_refreshes&&!nr_transactions&&!resize_count&&!enqueue_count&&!write_count&&!confirms&&!rec_auto_diag[0]&&rec_obs.polls>50);break;
   case 26:case 27:
    fprintf(stderr,"rearm case=%d entries=%u restores=%u confirms=%u fast=%u warm=%u proofs=%u resize=%u rearm=%u proof=%u readyVisible=%u retired=%d\n",
     observer_case,entries,restores,confirms,fast_ok,outer_quick_rearms,proofs,resize_count,rearm_us,proof_us,rec_ready_visible_us,probe_retired());
    assert(!native_selects&&!native_refreshes&&entries>=3&&entries==restores&&confirms>(pace_period?40u:100u)&&
      proofs>=3*(entries-1)&&fast_ok>0&&rec_ready_visible_us<(pace_period?1600000u:500000u)&&strstr(logdata,"GE_REARM_VISIBLE")&&sz==LOW&&probe_retired()&&width==480&&window==1&&!installed&&!graft&&!cbptr);
    if(pace_period)assert(pace_calls&&strstr(logdata,"GE_NATIVE_PACE"));
    if(format_fault){
     assert(format_draws>=3&&format_prime_draws>=3*(entries-1)&&
      strstr(logdata,"GE_SOURCE_FORMATS")&&strstr(logdata,"PRIME_SOURCE"));
     assert(format_seen==(format_fault==1?10u:2u));
    }
    if(commit_cost)assert(commit_delays);
    if(ge_log_fault==3){
     assert(segment_injected&&ram_saved&&strstr(logdata,"RAM_TRACE_TAIL"));
     if(format_fault==1&&pace_period)assert(rec_obs.format_changes&&rec_obs.source_only_events&&
       rec_obs.source_fmt_mask==10&&rec_obs.pending_fmt_mask==10&&
       !rec_obs.lost&&strstr(logdata,"OBS_SOURCE_STATS"));
    }
    if(observer_case==26)assert(resize_count>=4&&outer_quick_rearms>0&&strstr(logdata,"GE_REARM_SCHEDULE warm us vcounts elapsed_us 00000001"));
    if(observer_case==27)assert(fast_early>0||menu_verified>0);
    break;
   case 17:assert(!native_selects&&!native_refreshes&&!confirms&&!enqueue_count&&!write_count&&
      resize_count==2&&sz==LOW&&probe_retired()&&strstr(logdata,"SKIP_ALIAS_OR_CHANGED")&&
      strstr(logdata,"GE_ALIAS_RESULT attempts result elapsed_us 00000001 00000003"));break;
   case 14:case 15:assert(startup.decision==PTV_START_NO_PROOF&&nr_transactions==1&&nr_life.latch&&
     nr_result==PTV_NATIVE_CONFIRMED&&nr_tx[0].backend==3&&
     recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&
     !recognition_plan.permit.ops&&strstr(logdata,"DRIVER_NATIVE_CONTRACT"));break;
   default:assert(0);
  }
  if(buffer_fault==6){
   assert(module_stop(0,0)!=0&&sz==HIGH&&!probe_retired());
   buffer_fault=0; /* foreign pending reference has now cleared */
  }
  assert(module_stop(0,0)==0);
  assert(probe_retired());
  printf("PASS lifetime observer case=%d polls=%u rows=%u sessions=%u queued=%u lost=%u rechecks=%u\n",
    observer_case,rec_obs.polls,rows,rec_obs.opened,rec_obs.count,rec_obs.lost,rec_obs.input_checks);
  return 0;
 }
 if(argc==4&&!strcmp(argv[1],"recworker")){
  /* Same synthetic physical device / same signal, varied reported model.
   * Drive the registered production entry, not an isolated helper. */
  recognized_worker_case=1;test_model=atoi(argv[2]);
  int c=atoi(argv[3]);startup_case=0;rec_worker_chip=0x00810000u;
  app=PSP_INIT_KEYCONFIG_GAME;mode=c==1?0x2d2:0x6d1;
  recognized_native_case=mode==0x6d1?1:2;scenario=0;
  time_us=20000u;sim_limit=6500000u;io_delay_us=1000u;
  if(c==2)startup_case=4; /* no declaration */
  if(c==3)startup_case=3; /* invalid declaration */
  if(c==4)startup_case=9; /* GE requested: no independent scope */
  if(c==5)startup_case=6; /* trace marker */
  if(c==6)rec_worker_chip=0x00720000u;
  if(c==7)startup_case=8; /* deadline elapsed */
  if(c==8)app=PSP_INIT_KEYCONFIG_VSH;
  if(c==9)scenario=4; /* unrecognized FW */
  if(c==10)startup_case=7; /* malformed config */
  if(c==11)startup_case=10; /* missing CFG, explicit same-device proof */
  if(c==12){mode=0x2d2;recognized_native_case=3;} /* select failed */
  if(c==13)startup_case=13; /* log write fails ms0, succeeds ef0 */
  if(c==14){startup_case=4;storage_fault=5;} /* both logs fail */
  if(c==15){app=0x300;} /* unsupported application */
  if(c==16){mode=0x6d1;time_us=2000000u;recognized_native_case=1;} /* no early shape */
  if(c>=17&&c<=22){startup_case=c;mode=0x2d2;recognized_native_case=2;}
  if(c==20)storage_fault=9;
  assert(module_start(0,0)==0&&registered_worker==worker);
  assert(registered_worker(0,0)==0&&recognition_enabled);
  assert(model==(unsigned)test_model&&files==closed&&logfd<0);
  assert(!native_calls&&!preset_calls&&!write_count&&!resize_count&&!enqueue_count&&!ge_rec_plan.scope);
  assert(!ms_cfg&&!ef_cfg); /* old configuration reader not entered */
  if(c!=9&&c!=14&&c!=15){
   assert(strstr(logdata,"ROLE_CANDIDATE DISPLAY_SET")&&strstr(logdata,"ROLE_CANDIDATE LCDC_REFRESH"));
   assert(strstr(logdata,"GETTER_CANDIDATE GE_PHYSICAL_SIZE"));
  }
  if(c==0||c==1||c==11||c==12||c==13||c==17||c==20){
   assert(native_selects==1&&native_refreshes==(c==1||c==17||c==20));
   assert(strstr(logdata,"ROUTE NATIVE_RECOGNIZED")&&strstr(logdata,"NATIVE_FINISHED"));
   assert(strstr(logdata,c==12?"NATIVE_OUTCOME result backend rows omitted 00000002":"NATIVE_OUTCOME result backend rows omitted 00000003"));
   assert(reads>0);
   if(c==13||c==20)assert(storage_ef);
  }else{
   assert(!native_selects&&!native_refreshes);
   if(c==4||c==16||c==19){assert(reads>0&&strstr(logdata,"GE_DENIED_NO_VERIFIED_SCOPE"));}
   else assert(!reads&&!reg_reads);
   if(c==2||c==3||c==6||c==18)assert(strstr(logdata,"START_DECISION NO_PROOF"));
   if(c==5||c==21||c==22)assert(strstr(logdata,"START_DECISION TRACE_ONLY"));
   if(c==7)assert(strstr(logdata,"START_DECISION DEADLINE"));
   if(c==8)assert(strstr(logdata,"XMB_RECOGNIZED_API_ONLY")&&!startup.prepared);
   if(c==9)assert(strstr(logdata,"FW_REJECT"));
   if(c==10)assert(strstr(logdata,"START_DECISION CONFIG_ERROR"));
   if(c==14)assert(strstr(logdata,"LOG_OPEN_FAIL"));
   if(c==15)assert(strstr(logdata,"APP_REJECT"));
  }
  if(c>=17&&c<=19){
   assert(startup.trace.status==PTV_IO_MISSING&&startup.trace.attempted==3&&
          (uint32_t)startup.trace.first_rc==0x80010002u&&
          (uint32_t)startup.trace.open_rc==0x80020321u);
   assert(strstr(logdata,"80010002 80020321"));
  }
  if(c==20)assert(startup.cfg.volume==PTV_IO_EF&&startup.claim.volume==PTV_IO_EF);
  if(c==21||c==22)assert(!startup.claim.attempted&&!startup.proof);
  assert(module_stop(0,0)==0&&probe_retired());
  printf("PASS registered worker model=%d case=%d reads=%u select=%u refresh=%u GE=%u\n",
    test_model,c,reads,native_selects,native_refreshes,resize_count);return 0;
 }

 if(argc==2&&!strncmp(argv[1],"startnative",11)){
  int slow=atoi(argv[1]+11);
  startup_case=0;recognized_native_case=1;app=0x200;mode=0x6d1;model=3;
  fw=0x06060010u;tachyon=0x00810000u;time_us=380000u;start=0;sim_limit=6500000u;
  io_delay_us=slow?80000u:10000u;
  unsigned result=startup_prepare();
  assert(!native_selects&&!native_refreshes&&!reads&&!ms_open&&!ef_open&&files==closed);
  if(slow){assert(result==PTV_START_DEADLINE&&!recognition_plan.permit.ops);}
  else{
   assert(result==PTV_START_NATIVE&&startup.elapsed<PTV_STARTUP_EARLY_IO_US);
   assert(native_recognized_run(startup.first_mode)==PTV_NATIVE_CONFIRMED);
   assert(logfd<0&&!ms_open&&!ef_open);
   assert(open_new_log(0));report_startup();native_recognized_report();drain();sceIoClose(logfd);logfd=-1;
   assert(native_selects==1&&!native_refreshes&&strstr(logdata,"START_DECISION NATIVE")&&files==closed);
  }
  printf("PASS startup to early Native slow=%d decision=%u calls=%u\n",slow,result,native_selects);
  return 0;
 }
 if(argc==2&&!strncmp(argv[1],"startup",7)){
  startup_case=atoi(argv[1]+7);
  app=0x200;mode=0x6d1;start=0;time_us=20000;fw=0x06060010u;
  tachyon=startup_case==11?0x00720000u:0x00810000u;
  model=startup_case==12?4:startup_case==13?8:3;
  unsigned result=startup_prepare();
  unsigned expect=startup_case==3||startup_case==4||startup_case==5||startup_case==11?PTV_START_NO_PROOF:
    startup_case==6||startup_case==15?PTV_START_TRACE:
    startup_case==7||startup_case==16?PTV_START_CFG_ERROR:
    startup_case==8?PTV_START_DEADLINE:startup_case==9?PTV_START_GE_REQUEST:PTV_START_NATIVE;
  assert(result==expect&&startup.first_mode==0xd1&&startup.deadline==PTV_STARTUP_EARLY_IO_US);
  assert(files==closed&&!reads&&!write_count&&!resize_count&&!native_calls&&!ms_open&&!ef_open);
  assert(!ge_rec_plan.scope&&!(recognition_plan.permit.ops&PTV_A_M_GE));
  assert(!!recognition_plan.permit.ops==(result==PTV_START_NATIVE||result==PTV_START_GE_REQUEST));
  if(startup_case==2)assert(startup.cfg.volume==PTV_IO_EF&&startup.claim.volume==PTV_IO_EF);
  if(startup_case==8)assert(!startup.cfg.attempted&&!startup.claim.attempted);
  if(startup_case==10)assert(startup.cfg.status==PTV_IO_MISSING&&!startup.cfg_explicit);
  if(startup_case==12)storage_fault=9;
  if(startup_case==14)storage_fault=5;
  int opened=open_new_log(0);
  if(startup_case==14){assert(!opened&&!ef_open&&ms_open==2);}
  else{
   assert(opened&&strstr(dir,REC_LOG_FOLDER));
   assert(storage_ef==(startup_case==12||startup_case==13));
   assert(storage_tried_ms&&ms_open&&strstr(logdata,"EXP21_FIX27 RECOGNIZED LOG_OPEN"));
   report_startup();drain();
   assert(strstr(logdata,"STARTUP first_mode")&&strstr(logdata,"START_SCOPE"));
   sceIoClose(logfd);logfd=-1;
  }
  assert(files==closed);
  printf("PASS startup recognized case=%d decision=%u log=%d volume=%u\n",startup_case,result,opened,storage_ef);
  return 0;
 }

 if(argc==2&&!strcmp(argv[1],"ge_recognized")){
  recognition_enabled=1;fw=0x06060010u;logfd=1;files=1;
  PtvAccessEvidence e={fw,0x00810000,fw,0x00810000,PTV_PROOF_LOCAL_REPLAY,1,
    PTV_R_ALL,PTV_A_M_GE|PTV_A_M_RESTORE};
  recognition_plan.permit=ptv_access_issue(&e);
  ge_rec_plan=(PtvGePlan){fw,PTV_PROOF_LOCAL_REPLAY,PTV_GP_I7|PTV_GP_P0,PTV_GS_REQUIRED,PTV_GE_HIGH,0};
  for(int inter=0;inter<=1;inter++){
   Row r=replay04_ge_row(inter);
   assert(!eligible(&r));ge_rec_test_row(&r);
   PtvGeView v=ge_view(&r);
   assert(ptv_ge_profile(&v)==(inter?PTV_GP_I7:PTV_GP_P0));
   for(unsigned m=0;m<=10;m++){model=m;bank=0;assert(eligible(&r));}
   assert(ge_rec_admit(&r));drain();
   assert(strstr(logdata,"GE_RECOGNIZED profile base contract"));
   r.rec_ctrl_l=3;assert(!eligible(&r));
  }
  unsigned good=0,bad=0;
  for(unsigned i=0;i<N(replay09);i++){
   Row r=replay09_row(&replay09[i]);ge_rec_test_row(&r);
   assert(ptv_ge_profile(&(PtvGeView){0})==PTV_GP_NONE);
   assert(!eligible(&r)); /* FIX13 P/I7 contract does not include I27 */
   ge_rec_plan.profiles|=PTV_GP_I27;
   if(eligible(&r)){assert(replay09[i].flags==0xbf);good+=replay09[i].count;}
   else{assert(replay09[i].flags!=0xbf);bad+=replay09[i].count;}
   ge_rec_plan.profiles&=~PTV_GP_I27;
  }
  assert(good==127&&bad==49);
  assert(!resolve());
  sceIoClose(logfd);logfd=-1;assert(files==closed);
  assert(!reads&&!resize_count&&!enqueue_count&&!write_count&&!native_calls);
  printf("PASS recognized GE Row replay: 04g P/I7; I27 %u accepted shapes %u rejected; no hardware mutation\n",good,bad);return 0;
 }

 if(argc==2&&!strncmp(argv[1],"native_rec",10)){
  recognized_native_case=atoi(argv[1]+10);
  assert(recognized_native_case>=1&&recognized_native_case<=4);
  app=0x200;mode=recognized_native_case==1?0x6d1:0x2d2;
  model=recognized_native_case==4?8:3;fw=0x06060010;tachyon=0x00810000;
  time_us=380000;sim_limit=6500000;recognition_enabled=1;
  static const unsigned char claim[]=PTV_LOCAL_REPLAY_TEXT;
  assert(ptv_local_replay(claim,sizeof(claim)-1,fw,tachyon,&recognition_plan,&runtime_abi));
  PtvNativeResult result=native_recognized_run(mode==0x6d1?0xd1:0xd2);
  assert(logfd<0&&!ms_open&&!ef_open);
  assert(open_new_log(0));native_recognized_report();drain();sceIoClose(logfd);logfd=-1;
  assert(native_selects==1&&native_refreshes==(mode==0x2d2&&recognized_native_case!=3));
  assert(result==(recognized_native_case==3?PTV_NATIVE_UNCONFIRMED:PTV_NATIVE_CONFIRMED));
  assert(!native_calls&&!write_count&&!resize_count&&!enqueue_count&&files==closed);
  assert(strstr(logdata,"ROUTE NATIVE_RECOGNIZED")&&strstr(logdata,"NATIVE_OUTCOME")&&strstr(logdata,"NATIVE_FINISHED"));
  printf("PASS recognized Native runtime case=%d result=%d select=%u refresh=%u\n",recognized_native_case,result,native_selects,native_refreshes);return 0;
 }

 if(argc==2&&!strcmp(argv[1],"abi_scope")){
  recognition_enabled=1;fw=0x06060110;
  recognition_plan.permit.proof=PTV_PROOF_LOCAL_REPLAY;
  assert(!resolve()&&!find_setter()&&!find_getter()&&!runtime_lcdc(PTV_LCDC_SELECT));
  assert(native09_attempt()==PTV_NATIVE_NO_CALL&&!reads&&!resize_count&&!native_calls);
  runtime_abi.fw=fw;runtime_abi.proof=PTV_PROOF_LOCAL_REPLAY;
  for(unsigned i=0;i<PTV_API_COUNT;i++)runtime_abi.provider_mask[i]=ptv_api_desc[i].family==PTV_F_LCDC?16u:1u;
  /* Host addresses are deliberately not PSP kernel module text. */
  assert(!resolve()&&!find_setter()&&!find_getter()&&!runtime_lcdc(PTV_LCDC_SELECT));
  Row r={0};r.bank=bank=PTV_BANK_MODERN;r.rec_coherent=1;
  probe(&r);
  assert(!reads&&!resize_count&&!enqueue_count&&!write_count&&!native_calls);
  puts("PASS recognized ABI scope fail-closed integration");return 0;
 }

 if(argc==2&&!strcmp(argv[1],"recognition")){
  app=0x200;mode=0x6d1;time_us=3000060u;bank=0;
  recognition_enabled=1;
  Row r;
  recognition_plan.read_modes=PTV_MODE_6D1;
  sample(&r);assert(r.rec_reason==PTV_REC_SCOPE&&!reads&&!r.mask&&!r.bank);
  PtvAccessEvidence e={0x06060010,0x00810000,0x06060010,0x00810000,
   PTV_PROOF_LOCAL_REPLAY,1,PTV_R_MODERN,0};
  recognition_plan.permit=ptv_access_issue(&e);
  sample(&r);assert(r.bank==PTV_BANK_MODERN&&r.mask==11&&r.rec_coherent&&r.rec_dma_agrees);
  assert(reads&&complete_sample(&r)&&!bank);
  unsigned prev_reads=reads;
  recognition_plan.locked_bank=PTV_BANK_LEGACY;
  sample(&r);assert(r.rec_reason==PTV_REC_LOCK&&!r.bank&&!r.mask&&reads==prev_reads+2);
  scenario=5;prev_reads=reads;
  sample(&r);assert(r.rec_reason==PTV_REC_MODE&&!r.mask&&reads==prev_reads);
  puts("PASS recognition Row integration, model-independent read plan");return 0;
 }

 if(argc==2&&!strcmp(argv[1],"replay09")){
  unsigned good=0,bad=0,off=0;
  for(unsigned i=0;i<N(replay09);i++){
   const Replay09 *v=&replay09[i];
   for(unsigned j=0;j<v->count;j++){
    Row r=replay09_row(v);
    ge_profile_optin=0;
    assert(facts(&r)==v->flags&&modern_ge_profile(&r)==GE_PROFILE_I27);
    assert(!eligible(&r));off++;
    ge_profile_optin=1;
    if(v->flags==0xbf){assert(eligible(&r));good++;}
    else{assert(!eligible(&r));bad++;}
   }
  }
  assert(good==127&&bad==49&&off==176);
  printf("PASS FIX12 actual 09g replay good=%u rejected=%u optout=%u\n",good,bad,off);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"profile27",9)){
  int id=atoi(argv[1]+9);Row r=replay09_row(&replay09[2]);ge_profile_optin=1;
  if(id==1)r.scaler[7]=0x47;
  if(id==2)r.scaler[7]=0x67;
  if(id==3)r.scaler[8]=9;
  if(id==4)r.scaler[3]=1;
  if(id==5)r.dma[1]=1;
  if(id==6)r.reg[2]=1;
  if(id==7)r.mask&=~PTV_READ_EXT;
  if(id==8)r.mode=0x2d2;
  if(id==9)ge_profile_optin=0;
  if(id==10){r.fmt=r.pfmt=3;r.reg[2]=r.dma[1]=0;}
  if(id==11){r.scaler[7]=7;ge_profile_optin=0;}
  if(id==12){r.reg[10]=480;}
  if(id==13){r.v1++;}
  assert(eligible(&r)==(id==0||id==10||id==11));
  printf("PASS GE signal profile case=%d\n",id);return 0;
 }
 if(argc==2&&!strcmp(argv[1],"ge27atomic")){
  ge27_case=2;ge_profile_optin=1;model=8;bank=2;mode=0x6d1;app=0x200;
  initial_row=replay09_row(&replay09[2]);time_us=3000060u;
  live=next=OUT0;held=1;sz=HIGH;
  assert(!geometry(1,OUT0,NULL)&&!write_count&&width==480&&window==1);
  ge27_case=0;
  assert(geometry(1,OUT0,NULL)&&write_count==2&&width==720&&!window);
  ge27_case=2; /* changed flags do not prevent restoring our own geometry */
  assert(geometry(0,OUT0,NULL)&&write_count==4&&width==480&&window==1);
  puts("PASS 09g profile atomic guard and safe narrow restoration");return 0;
 }
 if(argc==2&&!strncmp(argv[1],"ge27",4)){
  ge27_case=atoi(argv[1]+4);test_model=8;test_optin=ge27_case!=1;app=ge27_case==7?0x100:0x200;
  mode=0x6d1;scenario=ge27_case==4?116:ge27_case==8?9:0;
  if(ge27_case==5)rearm_case=4;
  sz=LOW;memset(vram,0x35,sizeof(vram));worker_legacy(0,0);
  assert(files==closed&&!native_calls&&sz==LOW&&!held&&!installed);
  if(ge27_case==0||ge27_case==4||ge27_case==5){
   assert(entries&&confirms>100&&restores&&requested==BILINEAR);
   assert(strstr(logdata,"GE_PROFILE trial flags clock optin 00000003 00000027 00000003 00000001"));
   if(ge27_case==4||ge27_case==5)assert(entries>3&&resumes>2);
  }else if(ge27_case==6){
   assert(!confirms&&!write_count&&resize_count&&strstr(logdata,"RGB565_UNCONFIRMED"));
  }else{
   assert(!entries&&!resize_count&&!write_count&&!enqueue_count);
   if(ge27_case==2||ge27_case==3)assert(strstr(logdata,"EXT_FLAGS"));
   if(ge27_case==1||ge27_case==7)assert(!reads);
  }
  printf("PASS 09g GE measured profile case=%d confirmed=%u entries=%u restores=%u\n",ge27_case,confirms,entries,restores);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"caps",4)){
  int id=atoi(argv[1]+4);
  Row r={0};r.mode=0x2d2;r.w=480;r.h=272;r.bank=2;r.mask=15;
  r.v0=r.v1=42;r.reg[0]=3;r.reg[1]=1;r.reg[2]=2;r.reg[6]=720;r.reg[10]=480;
  r.reg[11]=104;r.reg[12]=120;r.reg[13]=480;r.reg[14]=272;
  r.fb=r.pending=r.dma[0]=0x04000000;r.stride=r.pstride=r.dma[3]=512;
  r.fmt=r.pfmt=1;r.dma[1]=2;r.dma[2]=480;
  r.scaler[1]=480;r.scaler[2]=272;r.scaler[3]=0x580;r.scaler[4]=0x488;
  r.scaler[5]=0xafc;r.scaler[6]=0x910;r.scaler[8]=1;
  if(id==1){ /* Real 09g 480i unscaled geometry (FIX12 GE trace). */
   r.mode=0x6d1;r.mask=11;r.reg[10]=479;r.reg[11]=103;
   memset(r.scaler,0,sizeof(r.scaler));r.scaler[7]=0x27;r.scaler[8]=3;
  }
  if(id==2){r.mask=0;r.bank=0;} /* stale nonzero fields must be ignored */
  if(id==3)r.legacy=3;
  if(id==4)r.dma[0]=0x0bbbc000u;
  if(id==5){r.mask=1|2;r.dma[2]=720;}
  if(id==6)r.w=720;
  if(id==7){r.scaler[0]=1;r.reg[13]=698;r.reg[14]=480;}
  if(id==8){r.bank=1;r.mask=9;r.reg[6]=2160;r.reg[13]=698;r.reg[12]=219;r.reg[14]=480;r.reg[11]=0;}
  if(id==9)r.v1++;
  PtvCaps c=observe_caps(&r,id==5);
  if(id==0){assert(eligible(&r)&&c.signal==PTV_SIG_P_GAME&&c.geometry==PTV_GEOM_P_BASE&&c.coeff==PTV_COEF_PRESENT&&c.active_bank==2);}
  if(id==1){assert(!eligible(&r)&&facts(&r)==0xbfu&&c.geometry==PTV_GEOM_I_BASE&&c.coeff==PTV_COEF_ZERO&&c.inputx==0&&c.display_flags==0x27&&c.mask==11);}
  if(id==2){assert(!eligible(&r)&&!complete_sample(&r)&&!c.active_bank&&!c.scaler&&!c.coeff&&!c.dma_width&&!c.display_flags);}
  if(id==3){assert(!eligible(&r)&&!c.active_bank&&!c.geometry);}
  if(id==4){assert(!eligible(&r)&&facts(&r)==0xafu&&!(c.flags&PTV_OBS_DMA_FB));}
  if(id==5){assert(!eligible(&r)&&!(c.flags&(PTV_OBS_COHERENT|PTV_OBS_DMA_FB|PTV_OBS_COMPLETE))&&!c.dma_width&&c.active_bank==2);}
  if(id==6){assert(!eligible(&r)&&c.signal==PTV_SIG_UNKNOWN);}
  if(id==7){assert(!eligible(&r)&&c.geometry==PTV_GEOM_P_SCALED&&c.scaler==PTV_SCALER_ENABLED);}
  if(id==8){assert(c.active_bank==1&&c.coeff==PTV_COEF_UNKNOWN&&c.geometry==PTV_GEOM_UNKNOWN);}
  if(id==9){assert(!eligible(&r)&&!(c.flags&PTV_OBS_COHERENT));}
  printf("PASS capability observation case=%d\n",id);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"cleanup",7)){
  int f=atoi(argv[1]+7);assert(f>=1&&f<=10);
  test_model=model=8;bank=2;mode=0x2d2;app=0x200;time_us=3000000;sz=HIGH;
  assert(resolve());expanded=1;block=3;job=7;
  cbid=register_cb(&cbdata);unset_cb=unregister_cb;assert(cbid>=0);wake_id=sceKernelCreateSema("test",0,0,1,0);
  writer_id=1;writer_on=1;
  if(f==2){recovering=1;initial_row.mode=mode;next=OUT0;}
  if(f==4)calls=1;
  if(f==7)next=OUT0;
  cleanup_fault=f;
  assert(!release_probe());
  assert(cleanup_stage==(unsigned)(f==10?7:f));
  assert(!freed&&block==3);
  if(f!=9)assert(sz==HIGH&&expanded);else assert(sz==LOW&&!expanded);
  if(f==1)assert(writer_id>=0&&job>=0&&cbid>=0&&wake_id>=0);
  if(f==3)assert(job>=0&&cbid>=0&&wake_id>=0);
  if(f==5)assert(cbid>=0&&wake_id>=0);
  if(f==6)assert(wake_id>=0);
  cleanup_fault=0;calls=0;next=0;
  assert(release_probe());
  assert(!cleanup_stage&&block<0&&job<0&&cbid<0&&wake_id<0&&writer_id<0&&!expanded&&sz==LOW&&freed==1);
  assert(release_probe()&&freed==1);
  printf("PASS experimental cleanup fault=%d recovery and idempotence\n",f);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"nativetry",9)){
  native_trial=atoi(argv[1]+9);test_model=8;app=0x200;sz=LOW;
  mode=native_trial==5?0x6d1:0x2d2;scenario=native_trial==6?9:0;
  if(native_trial==7)log_fault=6;
  if(native_trial==10)lcdc_case=0;
  worker_legacy(0,0);
  assert(files==closed&&!write_count&&!resize_count&&!enqueue_count&&!native_calls&&bank==0);
  assert(native_selects==(unsigned)(native_trial==0||native_trial==1||native_trial==3||native_trial==8||native_trial==16));
  assert(native_refreshes==(unsigned)(native_trial==0||native_trial==8||native_trial==16));
  if(native_trial==0)assert(strstr(logdata,"NATIVE09_SCALED_AFTER_REFRESH"));
  if(native_trial==0||native_trial==1)assert(strstr(logdata,"NATIVE_RESULT 00000003"));
  if(native_trial==3||native_trial==8||native_trial==16)assert(strstr(logdata,"NATIVE_RESULT 00000002"));
  if(native_trial==15)assert(strstr(logdata,"NATIVE_RESULT 00000001"));
  if(native_trial==16)assert(strstr(logdata,"NATIVE09_SCALE_NOT_CONFIRMED"));
  if(native_trial==2||native_trial==11||native_trial==12||native_trial==13||native_trial==14)assert(strstr(logdata,"NATIVE_RESULT 00000000"));
  if(native_trial==1)assert(strstr(logdata,"NATIVE09_SCALED_AFTER_SELECT"));
  if(native_trial==2||native_trial==11||native_trial==13||native_trial==14)assert(strstr(logdata,"NATIVE09_SKIP_EXPORTS"));
  if(native_trial==12)assert(strstr(logdata,"NATIVE09_EXPORT_CHANGED"));
  if(native_trial==5)assert(strstr(logdata,"NATIVE09_NO_EARLY_PROGRESSIVE_TRIAL"));
  if(native_trial==6||native_trial==10)assert(!strstr(logdata,"NATIVE09 OPT_IN"));
  printf("PASS 09g native trial case=%d select=%u refresh=%u\n",native_trial,native_selects,native_refreshes);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"segment",7)){
  segment_case=atoi(argv[1]+7);assert(segment_case>=0&&segment_case<=5);
  if(segment_case==5){
   test_model=8;test_optin=1;app=0x200;mode=0x2d2;sz=LOW;rearm_case=4;
   memset(vram,0x35,sizeof(vram));worker_legacy(0,0);
   assert(segment_injected&&segment_creates==1&&segment_appends&&trace_part==1&&
          entries>=5&&entries==restores&&files==closed&&probe_retired());
   assert(strstr(logdata,"EXP21_FIX13 TRACE_CONTINUATION")&&strstr(logdata,"GE_REARM_PRE_CLAIM"));
  }else{
   model=8;start=0;logfd=1;files=1;
   strcpy(dir,"ms0:/" LOG_FOLDER "/run_00000000");
   trace_bytes=TRACE_SOFT-512u;
   if(segment_case==4){trace_part=TRACE_PARTS-1;assert(!trace_prepare(1));assert(!segment_creates&&trace_limit_reported);}
   else if(segment_case==3){held=1;assert(!trace_prepare(0));assert(!segment_creates&&trace_limit_reported);held=0;}
   else if(segment_case==2){assert(!trace_prepare(1));assert(!trace_part&&logfd<0&&io_errors==1&&segment_creates==1);}
   else if(segment_case==1){trace_bytes=0;assert(trace_prepare(1)&&!segment_creates&&!segment_appends);}
   else{
    assert(trace_prepare(1)&&trace_part==1&&segment_creates==1&&segment_appends==1);
    assert(strstr(logdata,"TRACE_NEXT")&&strstr(logdata,"TRACE_CONTINUATION"));
    assert(checkpoint()&&segment_appends==2);
   }
   if(logfd>=0){drain();sceIoClose(logfd);logfd=-1;}
   assert(files==closed);
  }
  printf("PASS trace segment case=%d part=%u create=%u append=%u entries=%u restored=%u\n",segment_case,trace_part,segment_creates,segment_appends,entries,restores);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"fallback",8)){
  fallback_case=atoi(argv[1]+8);assert(fallback_case>=0&&fallback_case<=10);
  app=0x200;mode=fallback_case==9?0x6d1:0x2d2;sz=LOW;
  scenario=fallback_case==6?26:fallback_case==7?29:fallback_case==10?9:0;
  if(fallback_case==5)log_fault=3;
  if(fallback_case==9)rearm_case=4;
  memset(vram,0x35,sizeof(vram));worker_legacy(0,0);
  assert(files==closed&&sz==LOW&&!held&&!installed&&job<0);
  assert(native_calls==(fallback_case==10?0:1));
  if(fallback_case==0||fallback_case==9){
   assert(auto_ge&&entries&&confirms>100&&restores==entries&&probe_retired());
   assert(strstr(logdata,"NATIVE_TO_GE no_call explicit_auto"));
   if(fallback_case==9)assert(entries>=5&&outer_quick_rearms>0);
  }else{
   assert(!confirms&&!write_count);
   if(fallback_case==1||fallback_case==2||fallback_case==3||fallback_case==4||fallback_case==10)
    assert(!auto_ge&&!resize_count&&!enqueue_count);
   if(fallback_case==6||fallback_case==7||fallback_case==8)
    assert(strstr(logdata,"AUTO_GE_INITIAL_LIMIT_NO_CONFIRMED_FRAME"));
   if(fallback_case==7||fallback_case==8||fallback_case==5)assert(!resize_count);
  }
  printf("PASS Native-to-GE case=%d entries=%u confirms=%u restores=%u quick=%u\n",fallback_case,entries,confirms,restores,outer_quick_rearms);return 0;
 }
 if(argc==2&&!strcmp(argv[1],"nativepolicy")){
  assert(ptv_native_preset(0)==5&&ptv_native_preset(1)==1&&!ptv_native_preset(-1)&&!ptv_native_preset(2));
  const int fmt[]={1,2,3,0};
  for(unsigned i=0;i<4;i++)assert(ptv_native_hw_format(i)==fmt[i]);
  assert(ptv_native_hw_format(4)==-1&&ptv_native_hw_format(0xffffffffu)==-1);
  assert(ptv_native_early(0xd1,720,503,720,503,600000));
  assert(!ptv_native_early(0xd1,720,503,720,503,600001));
  assert(!ptv_native_early(0x1d1,720,503,720,503,0));
  assert(!ptv_native_early(0xd1,720,503,720,479,0));
  for(unsigned v=0;v<3;v++)for(unsigned b=0;b<3;b++)
   for(unsigned f=0;f<4;f++)for(int vs=0;vs<2;vs++)for(int t=0;t<2;t++)
    assert(ptv_native_static_auto(v,b,f,vs,t)==(v==2&&b==2&&!f&&!vs&&!t));
  for(int c=0;c<2;c++)for(int sc=0;sc<2;sc++)assert((int)ptv_native_result(c,sc)==c*2+sc);
  for(int result=0;result<5;result++)for(int explicit=0;explicit<2;explicit++)
   assert(ptv_native_can_fallback((PtvNativeResult)result,explicit)==(!result&&explicit));
  puts("PASS Native model independent policy 144 admission combinations");return 0;
 }
 if(argc==2&&!strncmp(argv[1],"native09",8)){
  int c=atoi(argv[1]+8);Row r={0};uint32_t b[N(basic)-1]={0},e[N(ext)]={0};
  r.mode=c==1||c==3?0x6d1:c==4||c==5?0xd1:0x2d2;r.w=480;r.h=272;
  b[0]=1;b[5]=720;b[9]=r.mode==0x6d1?479:480;b[10]=r.mode==0x6d1?103:104;b[11]=120;b[12]=480;b[13]=272;
  if(c==2||c==3){e[0]=1;e[1]=480;e[2]=272;b[12]=698;b[13]=360;}
  if(c==4||c==5){r.w=720;r.h=503;b[9]=503;}
  if(c==6)b[11]=119;
  unsigned want[]={N09_P_BASE,N09_I_BASE,N09_P_SCALED,N09_I_SCALED,N09_I_EARLY,N09_I_LATE,N09_UNKNOWN};
  assert(c>=0&&c<7&&native09_geometry(&r,b,e,c==5?600001:600000)==want[c]);
  printf("PASS 09g native geometry case=%d\n",c);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"cost",4)){
  int c=atoi(argv[1]+4);model=c==2?3:c==1?4:8;start=0;logfd=1;
  if(c<2){
   held=1;used=sizeof(buffer)-1;trace_bytes=used;
   unsigned u=used,bytes=trace_bytes;
   for(unsigned i=0;i<10000;i++)note_late_flip();
   assert(used==u&&trace_bytes==bytes&&late_flip_verified==10000&&!nlog);
   held=0;used=0;trace_bytes=0;
  }else {note_late_flip();assert(used&&late_flip_verified==0);}
  strcpy(dir,"ms0:/" LOG_FOLDER "/run_00000000");
  io_delay_us=20000;assert(checkpoint());
  if(c<2){assert(checkpoint_count==1&&checkpoint_total_max==20000&&checkpoint_over16==1);report_checkpoint_cost();drain();assert(strstr(logdata,"CHECKPOINT_COST"));}
  else assert(!checkpoint_count&&!checkpoint_total_max&&!checkpoint_over16);
  sceIoClose(logfd);logfd=-1;
  printf("PASS I/O cost case=%d late=%u checkpoints=%u max=%u\n",c,late_flip_verified,checkpoint_count,checkpoint_total_max);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"rearm",5)){
  rearm_case=atoi(argv[1]+5);assert(rearm_case>=1&&rearm_case<=5);
  test_model=rearm_case%2?4:8;test_optin=1;ge05_case=test_model==4?0:-1;
  app=0x200;mode=test_model==8&&rearm_case==4?0x6d1:0x2d2;scenario=0;sz=LOW;
  memset(vram,0x35,sizeof(vram));worker_legacy(0,0);
  assert(files==closed&&sz==LOW&&!held&&!installed&&ge_first_visible);
  assert(entries>=(rearm_case>=3?5u:4u)&&restores==entries&&resumes==entries-1&&confirms>100);
  assert(strstr(logdata,"GE_REARM_PRE_CLAIM"));
  printf("PASS rearm HOME/mode case=%d entries=%u resumes=%u restores=%u\n",rearm_case,entries,resumes,restores);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"ge05",4)){
  ge05_case=atoi(argv[1]+4);test_model=4;app=0x200;mode=ge05_case==4?0x6d1:0x2d2;
  scenario=ge05_case==5?116:ge05_case==6?9:0;sz=LOW;
  if(ge05_case==1)storage_fault=1;
  if(ge05_case==7)log_fault=6;
  memset(vram,0x35,sizeof(vram));worker_legacy(0,0);
  assert(files==closed&&!native_calls&&sz==LOW&&!held&&!installed);
  if(ge05_case==0||ge05_case==1||ge05_case==5){
   assert(entries&&confirms>100&&restores&&requested==BILINEAR&&strstr(logdata,"GE05_MODERN_GUARD_MATCH"));
   if(ge05_case==5)assert(entries>3&&resumes>2&&restores==entries);
  }else{assert(!entries&&!resize_count&&!write_count&&bank==0);if(ge05_case==3||ge05_case==4||ge05_case==6||ge05_case==7)assert(!reads);}
  printf("PASS 05g GE case=%d confirmed=%u entries=%u restores=%u\n",ge05_case,confirms,entries,restores);return 0;
 }
 if(argc==2&&!strcmp(argv[1],"ge09rearm")){
  test_model=8;test_optin=1;app=0x200;mode=0x2d2;scenario=116;sz=LOW;
  memset(vram,0x35,sizeof(vram));worker_legacy(0,0);
  assert(files==closed&&sz==LOW&&!held&&!installed&&entries>3&&resumes>2&&restores==entries);
  printf("PASS 09g repeated GE rearm entries=%u resumes=%u restores=%u\n",entries,resumes,restores);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"gefull",6)){
  int c=atoi(argv[1]+6);test_model=8;test_optin=1;app=0x200;
  mode=c==1||c==3?0x6d1:0x2d2;scenario=c==4?26:c==5?29:c==6?9:0;
  matrix=1;setting=c==2?"filter=1":c==3?"filter=2":"filter=0";sz=LOW;
  memset(vram,0x35,sizeof(vram));worker_legacy(0,0);
  assert(files==closed&&!native_calls&&sz==LOW&&!held&&!installed);
  if(c<4){assert(entries&&confirms>100&&restores&&requested==BILINEAR&&!sharp);assert(strstr(logdata,"GE09_ATTEMPT_RESULT"));}
  else if(c==4){assert(!confirms&&strstr(logdata,"GE09_INITIAL_LIMIT_NO_CONFIRMED_FRAME"));}
  else if(c==5){assert(!entries&&!resize_count&&!write_count&&strstr(logdata,"GE09_INITIAL_LIMIT_NO_CONFIRMED_FRAME"));}
  else assert(!entries&&!resize_count&&!write_count&&!strstr(logdata,"GE09_FILTER_FORCED_BILINEAR"));
  printf("PASS 09g fullscreen case=%d confirmed=%u restores=%u\n",c,confirms,restores);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"gecheck",7)){
  int c=atoi(argv[1]+7);test_model=8;test_optin=1;app=0x200;
  mode=c==1?0x6d1:0x2d2;scenario=c==2?29:c==3?82:c==5?14:c==6?21:0;
  sz=c==4?HIGH:LOW;memset(vram,0x35,sizeof(vram));
  worker_legacy(0,0);
  assert(files==closed&&!native_calls);
  if(c<2){assert(entries&&strstr(logdata,"GE09_PRE_QUERY_SIZE_IDLE")&&strstr(logdata,"GE09_PRE_RESIZE")&&strstr(logdata,"GE09_PRE_ALIAS_TEST")&&strstr(logdata,"GE09_PRE_PRESENT"));}
  else {assert(!entries&&!resize_count&&!enqueue_count&&!write_count);
   assert(strstr(logdata,c==2||c==3?"GE09_SKIP_DISPLAY_EXPORT":c==4?"GE09_SKIP_EDRAM_SIZE":c==5?"GE09_SKIP_GE_BUSY":"GE_EXPORT_MISSING"));}
  printf("PASS 09g GE preflight case=%d\n",c);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"lcdc05",6)){
  lcdc05_case=atoi(argv[1]+6);test_model=4;scenario=0;app=lcdc05_case==7?0x100:0x200;mode=0x2d2;sz=LOW;
  if(lcdc05_case==5)storage_fault=1;
  if(lcdc05_case==6)log_fault=6;
  worker_legacy(0,0);
  assert(!write_count&&!enqueue_count&&!resize_count&&!native_calls&&files==closed&&bank==0);
  if(lcdc05_case==4||lcdc05_case==7)assert(!reads&&!strstr(logdata,"LCDC05 OPT_IN"));
  else if(lcdc05_case==6)assert(!reads&&strstr(logdata,"LCDC05_PRE")&&!strstr(logdata,"LCDC05_VALUE"));
  else if(lcdc05_case==2||lcdc05_case==3)assert(reads==4&&strstr(logdata,"LCDC05_STOP_UNKNOWN_BANK"));
  else {assert(reads==2*(4+N(basic)-1+(lcdc05_case==1?0:N(ext))));assert(strstr(logdata,"LCDC05_SCAN_COMPLETE"));assert(strstr(logdata,lcdc05_case==1?"LCDC05_LEGACY_GEOMETRY":"LCDC05_MODERN_GEOMETRY_CANDIDATE"));}
  printf("PASS 05g LCDC read-only case=%d reads=%u\n",lcdc05_case,reads);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"lcdc09",6)){
  lcdc_case=atoi(argv[1]+6);test_model=lcdc_case==5?4:8;scenario=0;app=0x200;
  mode=lcdc_case==1?0x6d1:0x2d2;sz=LOW;test_optin=lcdc_case==6;
  if(lcdc_case==4)log_fault=6;
  worker_legacy(0,0);
  assert(!write_count&&!enqueue_count&&!resize_count&&!native_calls&&files==closed&&bank==0);
  if(lcdc_case==4||lcdc_case==5)assert(!reads);
  else if(lcdc_case==2)assert(reads==2&&strstr(logdata,"LCDC09_STOP_MODERN_CTRL"));
  else if(lcdc_case==3)assert(reads==4&&strstr(logdata,"LCDC09_STOP_OPPOSITE_CTRL"));
  else if(lcdc_case==7){assert(strstr(logdata,"LCDC09_BANK_CHANGED")&&!strstr(logdata,"NATIVE09_EVIDENCE"));}
  else {assert(reads==2*(4+N(basic)-1+N(ext))&&strstr(logdata,"LCDC09_SCAN_COMPLETE"));assert(strstr(logdata,"NATIVE09_EVIDENCE")&&strstr(logdata,"CAPS_SPLIT")&&reg_reads==2); }
  assert(!strstr(logdata,"ROUTE GE"));
  printf("PASS 09g LCDC read-only case=%d reads=%u\n",lcdc_case,reads);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"apitrace",8)){
  api_case=atoi(argv[1]+8);test_model=8;scenario=0;app=0x200;mode=0x2d2;sz=LOW;
  worker_legacy(0,0);
  assert(!reads&&!write_count&&!enqueue_count&&!resize_count&&!native_calls&&files==closed&&bank==0);
  assert(rows>=230&&rows<=521&&time_us>=180000000u&&ms_cfg==1);
  assert(strstr(logdata,"API_POLICY poll_us heartbeat_us event_limit address_limit 0000C350"));
  char *d=strstr(logdata,"API_DETAIL polls events suppressed transitions vcount_changed api_errors max_gap_us address_overflow_hits ");
  unsigned p,e,s,t,v,a,g,o;
  assert(d&&sscanf(strchr(d,' ')," polls events suppressed transitions vcount_changed api_errors max_gap_us address_overflow_hits %x %x %x %x %x %x %x %x",&p,&e,&s,&t,&v,&a,&g,&o)==8);
  assert(p==3600&&g==50000&&e<=API_EVENT_LIMIT&&trace_bytes<TRACE_CAP-16384u);
  if(api_case==0)assert(e<8&&!s&&!a&&!o);
  if(api_case==1)assert(t>=3&&!s&&strstr(logdata,"API_EVENT t flags 01312D00 00000001"));
  if(api_case==2)assert(strstr(logdata,"04044000")&&e>=2&&!s);
  if(api_case==3)assert(e==API_EVENT_LIMIT&&s>0&&t>1000&&caps_logged<=PTV_CAPS_LOG_LIMIT&&caps_omitted&&strstr(logdata,"CAPS_SUMMARY"));
  if(api_case==4)assert(a==2&&t>=3);
  if(api_case==5)assert(o>0&&strstr(logdata,"API_ACTIVE_ADDRESSES"));
  printf("PASS api trace case=%d rows=%u events=%u suppressed=%u\n",api_case,rows,e,s);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"resolver",8)){
  int c=atoi(argv[1]+8);
  hw_case=c==0?8:-1;
  PtvApiResult r=api_find(PTV_GE_SIZE,0),e=api_find(PTV_GE_SIZE,1);
  assert(r.address==(uintptr_t)get_size&&e.address==r.address);
  assert(r.provider==(c==0?1u:0u)&&r.mask==(c==0?2u:1u));
  assert(e.mask==(c==0?2u:3u)&&ptv_api_same(r,e));
  PtvApiResult invalid=api_find(PTV_API_COUNT,1);
  assert(!invalid.address&&!invalid.mask&&invalid.provider==PTV_NO_PROVIDER);
  printf("PASS resolver GE provider case=%d\n",c);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"hw",2)){
  hw_case=atoi(argv[1]+2);test_model=hw_case==3?4:8;test_optin=hw_case==4;
  scenario=0;app=0x200;mode=0x2d2;sz=LOW;
  worker_legacy(0,0);
  assert(!reads&&!write_count&&!enqueue_count&&!resize_count&&!native_calls&&files==closed&&lcdc_lookups==10&&bank==0);
  assert(strstr(logdata,"EXPORT_DISPLAY setfb getfb 00000001 00000001"));
  assert(strstr(logdata,hw_case==2?"EXPORT_GE nid found 1F6752AD 00000000":"EXPORT_GE nid found 1F6752AD 00000001"));
  assert(strstr(logdata,hw_case==1?"EXPORT_LCDC nid candidate_mask 451FE1A1 00000002":hw_case==2?"EXPORT_LCDC nid candidate_mask 451FE1A1 00000001":hw_case==5||hw_case==6?"EXPORT_LCDC nid candidate_mask 451FE1A1 00000010":"EXPORT_LCDC nid candidate_mask 451FE1A1 00000000"));
  assert(strstr(logdata,hw_case==1||hw_case==6?"EXPORT_LCDC nid candidate_mask E9DBD35F 00000002":hw_case==5?"EXPORT_LCDC nid candidate_mask E9DBD35F 00000010":"EXPORT_LCDC nid candidate_mask E9DBD35F 00000000"));
  assert(strstr(logdata,"FINISHED API_ONLY"));
  assert(ptv_lcdc_pair(lcdc_api[0],lcdc_api[1])==(hw_case==5));
  if(hw_case==7)assert(lcdc_api[0].alias_mask==16&&lcdc_api[1].alias_mask==16&&alias_lookups);
  printf("PASS hardware export evidence case=%d\n",hw_case);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"logio",5)){
  log_fault=atoi(argv[1]+5);test_model=log_fault>=7?8:4;test_optin=log_fault==7;scenario=0;app=0x200;mode=0x2d2;sz=LOW;
  if(log_fault==7)log_fault=3;
  worker_legacy(0,0);
  assert(!reads&&!write_count&&!enqueue_count&&!resize_count&&!native_calls&&files==closed);
  if(log_fault==1){assert(log_creates==2&&rows>=200&&strstr(logdata,"FINISHED API_ONLY"));}
  if(log_fault==2){assert(log_appends>2&&rows>=200&&io_errors==1&&strstr(logdata,"API_IO_ERROR"));}
  if(log_fault==3){assert(log_appends==2&&!rows&&io_errors==2);if(test_model==4)assert(strstr(logdata,"CHECKPOINT_FAIL"));}
  if(log_fault==4||log_fault==5){assert(!rows&&io_errors==1&&strstr(logdata,"CHECKPOINT_FAIL"));}
  if(log_fault==6){assert(rows>0&&rows<20&&io_errors==2&&strstr(logdata,"API_IO_ERROR"));}
  printf("PASS log I/O case=%s\n",argv[1]);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"boot",4)&&strncmp(argv[1],"bootcommon",10)){
  int id=atoi(argv[1]+4);test_model=4;scenario=id==4?4:0;app=id==3?0:0x200;mode=0x2d2;sz=LOW;
  boot_fault=id==1?1:id==2?2:0;storage_fault=id==5?5:0;
  worker_legacy(0,0);
  assert(!reads&&!write_count&&!enqueue_count&&!resize_count&&!native_calls&&files==closed);
  unsigned stages=(id==3||id==4)?2u:id==5?3u:7u;
  assert(boot_ms==stages&&boot_ef==stages);
  if(id==2){assert(!boot_trunc&&!boot_append&&strstr(logdata,"FINISHED API_ONLY"));}
  else if(id==3||id==4){assert(!rows&&boot_trunc==2&&boot_append==2&&strstr(logdata,id==3?"APP_REJECT":"FW_REJECT"));}
  else if(id==5){assert(!rows&&boot_trunc==2&&boot_append==4&&strstr(logdata,"LOG_OPEN_FAIL"));}
  else {assert(rows>=200&&strstr(logdata,"WORKER_ENTRY")&&strstr(logdata,"BOARD_OK")&&strstr(logdata,"API_READY"));
   assert(boot_trunc==(id==1?1u:2u)&&boot_append==(id==1?stages-1u:2u*(stages-1u)));}
  printf("PASS boot 05g case=%d\n",id);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"bootcommon",10)){
  int id=atoi(argv[1]+10);
  test_model=id==0?8:id==1?7:id==2?7:id==3?7:3;
  scenario=id==2?4:id==4?3:0;app=id==3?0:0x200;mode=0x2d2;sz=LOW;
  if(id==5)storage_fault=5;
  if(id==5)test_model=7;
  if(id==6){test_model=7;storage_fault=9;}
  worker_legacy(0,0);
  assert(!reads&&!write_count&&!enqueue_count&&!resize_count&&!native_calls&&files==closed);
  assert(boot_active&&boot_ms&&boot_ef&&strstr(logdata,"WORKER_ENTRY"));
  if(id==2||id==3){
   assert(!rows&&strstr(logdata,id==2?"FW_REJECT":"APP_REJECT"));
  }else if(id==5){
   /* Both data-folder paths fail, but the separate boot routes still work. */
   assert(!rows&&strstr(logdata,"LOG_OPEN_FAIL"));
  }else{
   assert(rows>=200&&bank==0&&strstr(logdata,"API_READY"));
   assert(strstr(logdata,"BEFORE_CFG")&&strstr(logdata,"BEFORE_EXPORTS"));
   if(id!=0)assert(strstr(logdata,"BOARD_UNVERIFIED"));
   if(id==6)assert(storage_ef&&ms_open==1&&ef_open>=1&&ef_cfg==1&&strstr(logdata,"LOG_OPEN_EF"));
  }
  printf("PASS common boot case=%d\n",id);return 0;
 }
 if(argc==2&&!strncmp(argv[1],"storage",7)){
  storage_fault=atoi(argv[1]+7);test_model=4;scenario=0;app=0x200;mode=0x2d2;sz=LOW;
  worker_legacy(0,0);
  assert(!reads&&!write_count&&!enqueue_count&&!resize_count&&!native_calls&&files==closed);
  if(storage_fault==5){assert(!rows&&ms_open==2&&!ef_open&&!ms_cfg&&!ef_cfg);}
  else {
   assert(strstr(logdata,"FINISHED API_ONLY")&&rows>=200);
   if(storage_fault==1||storage_fault==2||storage_fault==7){assert(!storage_ef&&ms_open>=2&&ms_cfg==1&&ef_cfg==(storage_fault==7));}
   else {assert(storage_ef&&ef_open>=2&&!ms_open&&ef_cfg==1);assert(ms_cfg==(storage_fault==3||storage_fault==8));}
   if(storage_fault==6)assert(ef_mkdir==3&&strstr(dir,"run_00000001"));
   if(storage_fault==4||storage_fault==8)assert(cfg_err&&!strcmp(cfg_err,"OPEN"));else assert(!cfg_err);
  }
  printf("PASS storage 05g fault=%d\n",storage_fault);return 0;
 }
 if(argc==2&&(!strcmp(argv[1],"api05")||!strcmp(argv[1],"api09")||!strcmp(argv[1],"ge09"))){
  test_model=!strcmp(argv[1],"api05")?4:8;
  test_optin=!strcmp(argv[1],"ge09");
  scenario=0;app=0x200;mode=0x2d2;sz=LOW;
  memset(vram,0x35,sizeof(vram));
  worker_legacy(0,0);
  assert(!native_calls&&files==closed);
  if(!test_optin){assert(!reads&&!write_count&&!enqueue_count&&!resize_count&&strstr(logdata,"FINISHED API_ONLY"));assert(rows>=  200u&&rows<=720u);}
  else assert(entries&&reads&&strstr(logdata,"PRE_MMIO")&&strstr(logdata,"ROUTE GE"));
  printf("PASS %s\n",argv[1]);return 0;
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
  assert(files==2&&files==closed&&!writer_errors&&writer_generation==2);
  /* A new progress writer after retirement must continue the generation
   * even when the observed 32-bit timer wrapped during the gap. */
  time_us=0;writer_on=1;progress_thread(0,NULL);
  assert(files==4&&files==closed&&!writer_errors&&writer_generation==4&&writer_epoch==1);
  puts("PASS 123 periodic writer schedule and restart generation");return 0;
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
 worker_legacy(0,0);
 if((model==2||model==3)&&bank&&(app==0x100||app==0x200)&&(fw==0x06060010u||fw==0x06060110u))assert(!boot_active&&!boot_ms&&!boot_ef);
 if(getenv("DELAY_ONCE"))assert(ge_pending==1&&bridged>=1&&entries==1&&confirms>100&&freed);
 if(scenario==132)config_tests();
 if(matrix){
  if(getenv("TRACE"))puts(logdata);
  if(scenario==142||scenario==143)assert(entries==2&&home_returns==1&&!repair_calls&&!menu_verified);
  if(scenario==69||scenario==70)assert(entries==2&&resumes==1);
  int cfg=atoi(setting+7);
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
