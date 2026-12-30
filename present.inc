/* 03g/04g. No writes to timing, scale coefficients, DMA address or stride. */
typedef int (*Setter)(void*,int,int,int);
static Setter original;
static Setter find_setter(void){return (Setter)(recognition_enabled?(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED?driver_ge_fn(PTV_DISPLAY_SET):runtime_display(PTV_DISPLAY_SET)):api_find(PTV_DISPLAY_SET,0).address);}
#ifndef HOST_TEST
static void patch(Setter from,Setter to){
 sctrlHENPatchSyscall((void*)from,(void*)to);
 sceKernelDcacheWritebackAll();sceKernelIcacheInvalidateAll();
}
static void put_reg(unsigned addr,unsigned v){
 *(volatile unsigned *)(uintptr_t)addr=v;
 __asm__ volatile("sync" ::: "memory");
}
#else
static void patch(Setter,Setter);
static void put_reg(unsigned,unsigned);
#endif
/* Production has no presentation deadline. The simulator supplies its own
 * stop signal, independently of 32-bit PSP timer rollover. */
#ifdef HOST_TEST
static int simulated_run(void);
#define active_run() (running&&simulated_run())
#else
#define active_run() (running)
#endif
#define WIDTH_REG 0xbc800108u
#define WINDOW_REG (bank==1?0xbe140004u:0xbe140104u)
static volatile unsigned held,calls,hits,flips,latest,latest_fmt,published,waiting,reading,reuse_flag;
static volatile unsigned leave,request_off,gets,adjusted,passes;
static unsigned fast_loads,home_waits,home_returns;
/* The first displayed frame is counted in shown[], not confirms. */
static unsigned without_submit,external_timeouts,first_request,passive;
static void handoff_log(const char *tag,const Row *r){
 uint32_t a[]={now(),held,passes,hits,r->mode,r->fb,r->pending,r->dma[0],
               r->dma[3],r->reg[1],(unsigned)job};
 line(tag,a,N(a));
 if(logfd>=0)ge_trace_flush();
}
static volatile unsigned load_hint,native_errors,hard_errors,native_pass_stamp;
static unsigned load_resets;
static unsigned fast_ok,fast_early,proof_us,rearm_us;
static unsigned rec_outer_fast,rec_outer_since,rec_outer_base_at,rec_clean_transition;
static unsigned rec_ready_at,rec_ready_visible_us;
/* Rendering cadence is not the TV VCount cadence. A verified driver
 * may receive only occasional SetFrameBuf calls (e.g. a 5 fps menu).
 * The frame itself is always acquired from a fresh coherent DMA/API row. */
#define GE_NATIVE_PASS_US 750000u
static unsigned native_pass_min(void){
 return recognition_enabled&&recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED?1u:3u;
}
static int fresh_native_pass(void){
 return !recognition_enabled||(hits>=native_pass_min()&&
  now()-native_pass_stamp<(native_pass_min()==1u?GE_NATIVE_PASS_US:120000u));
}
static int hooked,recovering,modified,wake_id=-1;
static Row initial_row;
static unsigned restores,delayed,last_restore,foreign,restore_errors;
static uint32_t restore_attempts,restore_retried,restore_pair_waits,restore_retry_exhausted;
static unsigned menu_seen,menu_verified;
static int ge_recovery_show_allowed;
#include "cadence.inc"
typedef struct {unsigned addr,fmt;} Frame;
static Frame current,scheduled;
static volatile unsigned ext_stamp,ext_bad_shape,ext_failed,ext_valid;
static volatile unsigned gap_open,gap_start,gap_bridges,active_since;
static volatile unsigned break_kind,break_ptr,break_pitch,break_fmt,break_sync;
static unsigned repair_calls,repair_verified;
/* Preserve the game's view of its framebuffer while the firmware owns
 * scanout. Never replace a real system framebuffer returned by the API. */
static volatile unsigned shadow,shadow_reads,ram_shown,seen_formats;
static volatile unsigned ext_p,ext_bw,ext_fmt,ext_sync,ext_rc,ext_count;
static void ext_log(void){
 unsigned k=sceKernelCpuSuspendIntr();
 uint32_t a[]={now(),ext_count,ext_p,ext_bw,ext_fmt,ext_sync,ext_rc,shadow_reads,hits};
 uint32_t b[]={ext_stamp,ext_bad_shape,ext_failed,ext_valid};
 sceKernelCpuResumeIntr(k);
 line("EXTERNAL_COUNTS lastUs unsupported rcNegative accepted",b,N(b));
 line("EXTERNAL_SET us count addr pitch fmt sync rc shadowReads hits",a,N(a));
}
static unsigned due;
static void advance(unsigned v){
 if(scheduled.addr && (int)(v-due)>=0){current=scheduled;scheduled.addr=0;}
}
static int output(unsigned a){return PHYS(a)==OUT0 || PHYS(a)==OUT1;}
typedef int (*Getter)(void**,int*,int*,int);
static Getter get_original;
static Getter find_getter(void){return (Getter)(recognition_enabled?(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED?driver_ge_fn(PTV_DISPLAY_GET):runtime_display(PTV_DISPLAY_GET)):api_find(PTV_DISPLAY_GET,0).address);}
#ifndef HOST_TEST
static void patch_get(Getter f,Getter t){sctrlHENPatchSyscall((void*)f,(void*)t);sceKernelDcacheWritebackAll();sceKernelIcacheInvalidateAll();}
static int writable(void *p){
 uintptr_t x=(uintptr_t)p;
 return !(x&3u)&& (x==PHYS(x)||x==(PHYS(x)|0x40000000u)) &&
 PHYS(x)>=0x08800000u && PHYS(x)<=0x0bfffffcu;
}
#else
static void patch_get(Getter,Getter);
static int writable(void *p){return p!=NULL;}
#endif
/* Only substitute an owned TV result after the original validates outputs.
 * Kernel monitor calls use the direct display driver, not this syscall. */
static int intercept_get(void **p,int *bw,int *fmt,int sync){
 if(recognition_enabled&&ge_j.abi_lost)return -1;
 unsigned k=sceKernelCpuSuspendIntr();calls++;sceKernelCpuResumeIntr(k);
 int rc=get_original(p,bw,fmt,sync);
 k=sceKernelCpuSuspendIntr();gets++;
 if(rc==0&&(held||shadow)&&(sync==0||sync==1)&&writable(p)&&writable(bw)&&writable(fmt)&&
    output((uintptr_t)*p)&&*bw==768&&*fmt==0){
  advance(sceDisplayGetVcount());
  Frame f=sync&&scheduled.addr?scheduled:current;
  if(f.addr){if(!held)shadow_reads++;*p=(void*)(uintptr_t)f.addr;*bw=512;*fmt=f.fmt;adjusted++;}
 }
 calls--;sceKernelCpuResumeIntr(k);return rc;
}
static int intercept(void *p,int bw,int fmt,int sync){
 if(recognition_enabled&&ge_j.abi_lost)return -1;
 unsigned k=sceKernelCpuSuspendIntr();calls++;
 unsigned a=(uintptr_t)p,t=now();
 int valid=bw==512&&(held?stream_addr(a,fmt):game_addr(a,fmt))&&(sync==0||sync==1);
 int zero=a==0x04000000u&&!bw&&fmt==3&&sync==1;
 if(!held){
  sceKernelCpuResumeIntr(k);
  int rc=original(p,bw,fmt,sync);
  k=sceKernelCpuSuspendIntr();passes++;
  if(shadow){
   ext_p=a;ext_bw=bw;ext_fmt=fmt;ext_sync=sync;ext_rc=rc;ext_count++;ext_stamp=t;
   if(!valid)ext_bad_shape++;
   if(rc<0)ext_failed++;
   if(valid&&rc>=0)ext_valid++;
   if(rc>=0&&valid){
    unsigned v=sceDisplayGetVcount();advance(v);
    Frame f={a,fmt};
    if(sync){scheduled=f;due=v+1;}else{current=f;scheduled.addr=0;}
   }
  }
  if(valid&&rc>=0){hits++;native_pass_stamp=t;}else {hits=0;native_errors++;if(!zero||rc<0)hard_errors++;}
  calls--;sceKernelCpuResumeIntr(k);return rc;
 }
 int wake=waiting;waiting=0;
 int blank=!a&&(sync==0||sync==1)&&(bw==0||bw==512);
 if(!leave)request_off=blank;
 if(valid){
  if(gap_open){
   gap_open=0;
   if(t-gap_start<=50000u){gap_bridges++;load_hint=0;}
   else leave=1;
  }
  unsigned v=sceDisplayGetVcount();advance(v);
  Frame f={a,fmt};
  if(sync){scheduled=f;due=v+1;}else{current=f;scheduled.addr=0;}
  if((unsigned)fmt!=latest_fmt)transition(t,5,a,bw,fmt,sync);
  if(measuring)cadence(t);
  if(reading==PHYS(a))reuse_flag=1;
  latest=a;latest_fmt=fmt;published=t;flips++;
 }else{
  if(zero)zero_count++;
  /* Latch the first reason. Repeated markers must not erase it.
   * Only bridge the measured marker during an idle, stable stream. */
  if(!leave&&!gap_open){
   break_kind=zero?2:blank?1:4;break_ptr=a;break_pitch=bw;break_fmt=fmt;break_sync=sync;
   transition(t,break_kind,a,bw,fmt,sync);
   load_hint=zero;
  }
  if(!zero){
   load_hint=0;gap_open=0;leave=1;request_off=blank;
   break_kind=blank?1:4;break_ptr=a;break_pitch=bw;break_fmt=fmt;break_sync=sync;
  }else if(!leave&&!gap_open){
   if(measuring&&wake&&t-active_since>=2000000u){gap_open=1;gap_start=t;}
   else leave=1;
  }
  prev_stamp=0;
 }
 sceKernelCpuResumeIntr(k);
 if(wake){
  unsigned old=pspSdkSetK1(0);
  sceKernelSignalSema(wake_id,1);pspSdkSetK1(old);
 }
 k=sceKernelCpuSuspendIntr();calls--;sceKernelCpuResumeIntr(k);
 return valid||zero||blank?0:-1;
}
/* Read back the actual syscall-slot ownership, not just our boolean.
 * SDK sceKernelQuerySystemCall takes a function pointer and returns its
 * current syscall number. Resolve it from validated InterruptManager text
 * instead of adding a new hard import or guessing a syscall table layout. */
typedef struct {
 uintptr_t query;PtvModuleRange module;
 uintptr_t original[2];int slot[2];unsigned prepared;
} GeHookLedger;
static GeHookLedger ge_hook;
#ifdef HOST_TEST
static int ge_test_syscall(uintptr_t);
#endif
static int ge_hook_query_ready(void){
#ifdef HOST_TEST
 return 1;
#else
 uintptr_t a=ptv_fw_query(PTV_F_DISPLAY,0,0x8b61808bu,"sceInterruptManager","InterruptManagerForKernel");
 uintptr_t b=ptv_fw_query(PTV_F_DISPLAY,0,0xf153b371u,"sceInterruptManager","InterruptManagerForKernel");
 if(a&&b&&a!=b)return 0;
 if(!a)a=b;
 PtvModuleRange m;
 if(!ptv_abi_kernel_address(a)||!ptv_fw_module_range(a,&m)||
    !ptv_abi_range_ok(&m,a,"sceInterruptManager"))return 0;
 if(ge_hook.prepared)
  return ge_hook.query==a&&ptv_abi_module_same(&ge_hook.module,&m);
 ge_hook.query=a;ge_hook.module=m;return 1;
#endif
}
static int ge_hook_slot(uintptr_t a){
#ifdef HOST_TEST
 return ge_test_syscall(a);
#else
 return ge_hook.query?((int(*)(void *))ge_hook.query)((void *)a):-1;
#endif
}
static uintptr_t ge_hook_target(unsigned i){return i?(uintptr_t)intercept_get:(uintptr_t)intercept;}
/* Retired-only setup. A competing hook or unavailable syscall slot is
 * diagnosed; it is never overwritten or inferred from a returned NID. */
static int ge_hook_preflight(uintptr_t set,uintptr_t get){
 if(!set||!get||set==get||hooked)return 0;
 memset(&ge_hook,0,sizeof(ge_hook));
 if(!ge_hook_query_ready())return 0;
 ge_hook.original[0]=set;ge_hook.original[1]=get;
 for(unsigned i=0;i<2;i++){
  ge_hook.slot[i]=ge_hook_slot(ge_hook.original[i]);
  if(ge_hook.slot[i]<0||ge_hook_slot(ge_hook_target(i))>=0)return 0;
 }
 if(ge_hook.slot[0]==ge_hook.slot[1])return 0;
 ge_hook.prepared=1;return 1;
}
static int ge_hook_slot_state(unsigned i){
 int old=ge_hook_slot(ge_hook.original[i]),ours=ge_hook_slot(ge_hook_target(i));
 if(old==ge_hook.slot[i]&&ours<0)return 1; /* original */
 if(old<0&&ours==ge_hook.slot[i])return 2; /* ours */
 return 0; /* foreign/ambiguous */
}
static int ge_hook_owns_pair(void){
 if(recognition_plan.permit.proof!=PTV_PROOF_DRIVER_VERIFIED)return hooked;
 return hooked&&ge_hook.prepared&&ge_hook_query_ready()&&
  ge_hook_slot_state(0)==2&&ge_hook_slot_state(1)==2;
}
static int ge_hook_install(void){
 if(!ge_hook.prepared||ge_hook.original[0]!=(uintptr_t)original||
    ge_hook.original[1]!=(uintptr_t)get_original||!ge_hook_query_ready()||
    ge_hook_slot_state(0)!=1||ge_hook_slot_state(1)!=1)return 0;
 /* Mark before mutation: even a partial installation must retire. */
 hooked=1;
 patch_get(get_original,intercept_get);
 if(ge_hook_slot_state(1)!=2||ge_hook_slot_state(0)!=1)return 0;
 patch(original,intercept);
 return ge_hook_owns_pair();
}
static int ge_hook_remove(void){
 if(!ge_hook.prepared||!ge_hook_query_ready())return 0;
 for(unsigned i=0;i<2;i++){
  int state=ge_hook_slot_state(i);
  if(!state)continue;
  if(state==2){
   if(i)patch_get(intercept_get,get_original);else patch(intercept,original);
   if(ge_hook_slot_state(i)!=1)return 0;
  }
 }
 return ge_hook_slot_state(0)==1&&ge_hook_slot_state(1)==1;
}
static void detach(void){
 shadow=0;held=0;
 if(hooked){
  if(recognition_enabled&&(!ge_rec_abi()||calls))return;
  if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED){
   if(!ge_hook_remove())return;
  }else{patch(intercept,original);patch_get(intercept_get,get_original);}
  hooked=0;
 }
}
static int show(unsigned addr,int stride,unsigned fmt){
 if(recognition_enabled){
  if(ge_j.abi_lost||job>=0)return -1;
  if(output(addr)){
   if(!held||leave||!running||stride!=768||fmt||!ptv_gr_mark_submit(&ge_j,addr))return -1;
  }else if(!ge_recovery_show_allowed)return -1;
 }
 unsigned k=pspSdkSetK1(0);
 int rc=original((void*)(uintptr_t)addr,stride,fmt,1);
 pspSdkSetK1(k);return rc;
}
static int edge(void){
 unsigned v=sceDisplayGetVcount(),t=now();
 do{
  sceKernelDelayThread(150);
  if((unsigned)sceDisplayGetVcount()!=v&&sceDisplayIsVblank()==1)return 1;
 }while(now()-t<55000);
 return 0;
}
#include "ge_session.inc"
static int same_timing(const Row *r){
 if(recognition_enabled){PtvGeView v=ge_view(r);return ptv_ge_same_profile(&v,&ge_j.base);}
 return r->v0==r->v1 && r->bank==initial_row.bank && r->mask==initial_row.mask && r->mode==initial_row.mode &&
 !r->mr && !r->legacy && r->reg[0]==3 &&
 !memcmp(r->reg+3,initial_row.reg+3,sizeof(r->reg)-3*sizeof(r->reg[0])) &&
 !memcmp(r->scaler,initial_row.scaler,sizeof(r->scaler)) &&
 !memcmp(r->sys,initial_row.sys,sizeof(r->sys));
}
static int same_tv(const Row *r){
 if(recognition_enabled&&recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED){
  return same_timing(r)&&r->fmt<=3&&r->pfmt<=3&&
    r->reg[2]==r->dma[1]&&r->dma[1]==(uint32_t)ptv_native_hw_format(r->fmt);
 }
 return same_timing(r)&&r->reg[2]==initial_row.reg[2];
}
/* 04g: native raw format can differ from our RGB565 output.
 * Accept the transition only for the complete owned output tuple.
 * Keep the legacy exception unchanged on other banks. */
static int output_timing(const Row *r,unsigned dest){
 if(recognition_enabled){PtvGeView v=ge_view(r);return ptv_ge_phys(v.dma)==dest&&ptv_gr_owned(&ge_j,&v);}
 if(!same_timing(r))return 0;
 if(r->reg[2]==initial_row.reg[2])return 1;
 return held&&recovering&&output(dest)&&
        ((bank==2&&initial_row.fmt<=3&&initial_row.pfmt==initial_row.fmt&&
          initial_row.reg[2]==initial_row.dma[1]&&initial_row.dma[1]<=3)||
         (initial_row.fmt==3&&initial_row.pfmt==3&&!initial_row.reg[2]&&!initial_row.dma[1]))&&
        r->reg[2]==1&&r->dma[1]==1&&
        r->w==480&&r->h==272&&!r->fr&&!r->pr&&!r->fmt&&!r->pfmt&&
        PHYS(r->fb)==dest&&PHYS(r->pending)==dest&&PHYS(r->dma[0])==dest&&
        r->stride==768&&r->pstride==768&&r->dma[3]==768&&
        ((r->dma[2]==480&&r->reg[1]==game_window)||(r->dma[2]==720&&!r->reg[1]));
}
static int narrow(void){
 if(recognition_enabled){Row r;sample_recognized(&r);PtvGeView v=ge_view(&r);return ptv_gr_narrow(&ge_j,&v);}
 return MM(WIDTH_REG)==480&&MM(WINDOW_REG)==game_window;
}
static int owned(const Row *r,unsigned b){
 return output(b)&&output_timing(r,b)&&!r->fr&&!r->pr&&PHYS(r->fb)==b&&PHYS(r->pending)==b&&
 r->stride==768&&r->pstride==768&&!r->fmt&&!r->pfmt&&PHYS(r->dma[0])==b&&r->dma[3]==768;
}
/* No DMA address, stride, raw format or scaler writes. */
static int geometry(int wide,unsigned b,const Row *candidate){
 if(recognition_enabled)return ge_rec_geometry(wide,b,candidate);
 unsigned k=sceKernelCpuSuspendIntr();
 int ok=0;
 if((sceDisplayIsVblank()==1||(!wide&&output(b)&&MM(dmac[3])==768))&&((bank==1 && MM(0xbe140000)==3 && !MM(0xbe140100) &&
       (!wide||(MM(0xbe14001c)==2160&&MM(0xbe14002c)==480))) ||
     (bank==2 && MM(0xbe140100)==3&&(!wide||!MM(0xbe140180))&&!(MM(0xbe140000)&3u)))&&PHYS(MM(dmac[0]))==b&&
    (wide?(running&&held&&!leave&&output(b)&&MM(dmac[3])==768&&narrow()):
     ((MM(WIDTH_REG)==720||MM(WIDTH_REG)==480)&&MM(WINDOW_REG)<=1))){
  if(wide&&initial_row.bank==PTV_BANK_MODERN&&modern_ge_profile(&initial_row)==GE_PROFILE_I27&&
     (!ge_profile_optin||MM(0xbe140000u)!=0||MM(0xbe1401a0u)!=0x27u||MM(0xbe1401b0u)!=3)){
   sceKernelCpuResumeIntr(k);return 0;
  }
  modified=1;
  put_reg(WIDTH_REG,wide?720:480);
  if(MM(WIDTH_REG)==(wide?720u:480u))put_reg(WINDOW_REG,wide?0:game_window);
  ok=wide?(MM(WIDTH_REG)==720&&!MM(WINDOW_REG)):narrow();
  if(!wide&&ok)modified=0;
 }
 sceKernelCpuResumeIntr(k);return ok;
}

static int menu_scan(const Row *r){
 if(recognition_enabled){PtvGeView v=ge_view(r);return ptv_gr_external_current(&ge_j,&v);}
 if(model!=3||bank!=2)return 0; /* Foreign DMA uses the conservative external wait. */
 return !r->mr&&r->mode==initial_row.mode&&r->w==480&&r->h==272&&
  r->v0==r->v1&&(r->mask&11)==11&&!r->legacy&&!r->scaler[0]&&
  r->reg[0]==3&&r->reg[2]==2&&r->dma[0]==0x0bbbc000u&&
  r->dma[1]==2&&r->dma[3]==512;
}
/* Return ownership before shrinking EDRAM. Never overwrite an external
 * HOME buffer with a stale game pointer just because game flips stopped. */
static int restore_display(void){
 if(recognition_enabled)return ge_rec_restore_display();
 if(!recovering)return 1;
 unsigned stable=0;
 for(int i=0;i<9;i++){
  int vb=edge();
  Row r;sample(&r);
  if(r.v0!=r.v1||r.fr||r.pr||r.mr){stable=0;continue;}
  if(menu_scan(&r))menu_seen=1;
  unsigned b=PHYS(r.dma[0]);
  if(r.mode==initial_row.mode&&(!(r.mask&8)||r.legacy||r.reg[0]!=3)){stable=0;continue;}
  if(r.mode!=initial_row.mode){
   held=0;modified=0;
   if(!screen_clear(&r)){stable=0;continue;}
  }else{
   /* When another surface already owns a narrow scanout, pass through
    * immediately. Never queue a saved game address over that surface. */
   if(modified&&narrow())modified=0;
   if(modified){
    if((!vb&&i<2)||(!output(b)&&(!b||upper(b)||r.dma[3]!=512))||!geometry(0,b,NULL)){
     stable=0;continue;
    }
   }
   if(!output(b)&&b&&!upper(b)&&r.dma[3]==512&&narrow()){
    if(running&&r.w==480&&r.h==272&&(output(r.fb)||output(r.pending)))shadow=1;
    held=0;
   }
   if(!screen_clear(&r)){
    stable=0;
    if(!narrow()||(!vb&&i<2))continue;
    if((upper(r.fb)&&!output(r.fb))||(upper(r.pending)&&!output(r.pending))||
       (upper(b)&&!output(b)))continue;
    if(output(r.pending)&&held){
     unsigned k=sceKernelCpuSuspendIntr();
     unsigned a=latest,f=latest_fmt,off=request_off;
     sceKernelCpuResumeIntr(k);
     if(!output(b)){
      if(!source_ok(b,r.stride,r.fmt)||PHYS(r.fb)!=b){held=0;continue;}
      a=r.fb;f=r.fmt;off=0;
     }
     Row check;sample(&check);
     if(check.v0!=check.v1||check.fr||check.pr||check.mr||
        check.mode!=r.mode||PHYS(check.dma[0])!=b||
        PHYS(check.pending)!=PHYS(r.pending)||!held||!narrow()||
        latest!=a||latest_fmt!=f||request_off!=off)continue;
     last_restore=off?show(0,0,0):show(a,512,f);
     if((int)last_restore<0){restore_errors++;if(i>=2)held=0;continue;}
    }
    if(!output(r.pending)||(int)last_restore>=0)held=0;
    continue;
   }
   held=0;
  }
  if(vb&&++stable>=2){shadow=0;recovering=0;restores++;return 1;}
 }
 /* Never leave a dead supervisor intercepting new game calls.
    Leave the allocation pinned until the display is verified detached. */
 held=0;delayed++;return 0;
}
#include "live.inc"
#include "external.inc"
/* Observe native requests while waiting. Require three distinct, stable
 * VCounts plus fresh game submissions before (re)claiming TV output. */
static int ready(Row *r){
 unsigned count=0,v=~0u;
 unsigned stamp=now(),pass_start=passes;
 hits=0;rec_ready_at=0;
 while(active_run()&&now()-stamp<2000000u){
  sceKernelDelayThread(passive&&!hits&&now()-stamp>500000u?50000u:5000u);sample(r);
  if(size_ge()!=HIGH||(!r->mr&&r->mode!=initial_row.mode))return 0;
  if(!eligible(r)||!same_tv(r)||hits<native_pass_min()||!fresh_native_pass()){count=0;v=~0u;rec_ready_at=0;continue;}
  if(v!=r->v1){if(!count)rec_ready_at=now();count++;v=r->v1;}
  if(count>=3){
   if(native_pass_min()==1u){
    uint32_t pace[]={0,count,hits,now()-native_pass_stamp,now()-stamp};
    line("GE_NATIVE_PACE stage vcounts passes age_us waited_us",pace,N(pace));
   }
   return 1;
  }
 }
 out("READY_REPROBE\n");
 if(native_pass_min()==1u){
  uint32_t detail[]={now()-stamp,passes-pass_start,hits,r->rec_reason,r->mode,
   r->fb,r->pending,r->dma[0],r->fmt,r->pfmt,r->stride,r->pstride};
  line("GE_NATIVE_READY_TIMEOUT waited_us passes valid reason mode fb pending dma fmt pfmt stride pstride",detail,N(detail));
 }
 return 0;
}
/* Keep firmware presentation active until a new prime completes. Never
 * consume an ambiguous output, even if all the GE lists are idle. */
static unsigned waits,prime_retries,backoff,proofs,proof_transient_waits;
static int wait_native(void){
 if(!running||job>=0||held||recovering||size_ge()!=HIGH)return 0;
 unsigned delay=250000u<<backoff;

 waits++;
 if(backoff<3)backoff++;
 uint32_t v[]={now(),waits,delay,lost,streak,prime_retries};
 line("NATIVE_WAIT us try delay dropped run primeRetries",v,N(v));
 if(logfd>=0)ge_trace_flush();
 unsigned t=now();
 while(active_run()&&now()-t<delay){
  sceKernelDelayThread(50000);
  int m,w,h;
  if(sceDisplayGetMode(&m,&w,&h)<0||(unsigned)m!=initial_row.mode||size_ge()!=HIGH)return 0;
 }
 return active_run();
}
/* Retry a loading gap only with verified native scanout and no GE work.
 * -2 always discards the whole proof and returns through ready(). */
static int proof_gap(Row *r,int fast,unsigned hard,unsigned why,unsigned delta){
 int retry=fast&&running&&!held&&!recovering&&job<0&&(!passive||menu_seen)&&
   hard_errors==hard&&size_ge()==HIGH&&same_tv(r)&&eligible(r);
 if(retry)load_resets++;
 if(!retry||load_resets<=8||(load_resets&(load_resets-1))==0){
  uint32_t a[]={now(),why,retry,load_resets,delta,hits,native_errors,hard_errors,facts(r)};
  line("PROOF_GAP us reason short resets passes hits errors hard flags",a,N(a));
 }
 return retry?-2:-1;
}
/* After a verified menu return, the getter and DMA may name different
 * lower-VRAM game frames for several samples. Observe, never draw in
 * this state. A match only permits restarting the FULL proof sequence. */
static int menu_flip_skew(const Row *r,unsigned hard,unsigned errors){
 return menu_seen&&passive&&running&&!held&&!recovering&&job<0&&size_ge()==HIGH&&
  hard_errors==hard&&native_errors==errors&&hits>=native_pass_min()&&facts(r)==0xafu&&same_tv(r)&&
  r->w==480&&r->h==272&&
  ((recognition_enabled&&recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED)||
   (r->fmt==r->pfmt&&r->fmt==initial_row.fmt&&r->dma[1]==initial_row.dma[1]))&&r->stride==512&&r->pstride==512&&r->dma[3]==512&&
  game_addr(r->fb,r->fmt)&&game_addr(r->pending,r->pfmt)&&game_addr(r->dma[0],r->fmt);
}
/* Require three independently confirmed offscreen draws on fresh native
 * activity. A failed attempt never changes TV output or starts a session. */
static int prove_native(Row *r,int recovery,int fast,unsigned errors,unsigned hard){
 unsigned count=recovery?3:1,driver=native_pass_min()==1u;
 for(unsigned i=0;i<count;i++){
  if(i){
   unsigned stamp=now(),last=passes,prev_v=r->v1,edges=0,transient_at=0;
   do{
    if(!active_run())return 0;
    sceKernelDelayThread(10000);sample(r);
    if(!eligible(r)||!same_tv(r)||size_ge()!=HIGH){
     /* An incomplete observation is not a signal change. Wait for a new
      * coherent native row, without counting it or drawing from it.
      * Real foreign modes, errors, timeouts still discard the proof. */
     if(driver&&live_obs_transient(r)&&native_errors==errors&&hard_errors==hard&&
        job<0&&!held&&size_ge()==HIGH){
      if(!transient_at)transient_at=now();
      if(now()-transient_at<LIVE_OBS_WAIT_US){proof_transient_waits++;continue;}
     }
     /* A sample may straddle a flip. Recheck on native scanout only.
      * Even a clean second sample cannot rescue this partial proof. */
     if(fast&&!r->mr&&r->mode==initial_row.mode&&size_ge()==HIGH&&
        !r->fr&&!r->pr&&game_addr(r->fb,r->fmt)&&game_addr(r->pending,r->pfmt)&&
        r->stride==512&&r->pstride==512&&r->dma[3]==512&&!upper(r->dma[0])&&
        (r->v0!=r->v1||PHYS(r->fb)!=PHYS(r->dma[0]))){
      sceKernelDelayThread(10000);
      if(!active_run())return 0;
      sample(r);
      if(menu_flip_skew(r,hard,errors)){
       unsigned since=now(),tries=0;
       do{
        if(!active_run())return 0;
        sceKernelDelayThread(5000);sample(r);tries++;
       }while(now()-since<100000u&&menu_flip_skew(r,hard,errors));
       uint32_t detail[]={since,now()-since,tries,facts(r),r->fb,r->dma[0]};
       line("MENU_SKEW us duration reads flags fb dma",detail,N(detail));
      }
      return proof_gap(r,fast,hard,4,passes-last);
     }
     return proof_gap(r,0,hard,1,passes-last);
    }
    transient_at=0;
    if(!hits||native_errors!=errors)
      return proof_gap(r,fast,hard,2,passes-last);
    if(prev_v!=r->v1){prev_v=r->v1;edges++;}
    /* Separate fresh offscreen proofs by distinct observations and at
     * least one successful new submission, not an assumed game FPS.
     * Preserve the original replay path's historical call count. */
    if((driver||fast)&&native_errors==errors&&now()-stamp>=60000u&&edges>=3&&
       passes-last>=native_pass_min()&&fresh_native_pass())break;
   }while(now()-stamp<(driver?GE_NATIVE_PASS_US:250000u));
   if((driver&&transient_at)||passes-last<native_pass_min()||hits<native_pass_min()||
      (recognition_enabled&&edges<3)||!fresh_native_pass())return proof_gap(r,fast,hard,3,passes-last);
   if(driver){
    uint32_t pace[]={i,edges,passes-last,now()-native_pass_stamp,now()-stamp};
    line("GE_NATIVE_PACE stage vcounts passes age_us waited_us",pace,N(pace));
   }
  }
  if(!active_run()||held||job>=0)return 0;
  if(native_errors!=errors||!hits||!fresh_native_pass())return proof_gap(r,fast,hard,2,0);
  if(!draw_direct(r->fb,flips,now(),1,r->fmt,OUT0)){
   if(prime_unknown){prime_retries++;return -1;}
   return 0;
  }
  if(recovery)proofs++;
 }
 return 1;
}
static int drain_native(void){
 if(held||recovering)return 0;
   unsigned wait_start=now();
   while(active_run()&&now()-wait_start<500000u&&!settle_job())sceKernelDelayThread(16000);
   uint32_t state[]={wait_start,now(),job<0};
   line("GE_DRAIN start end settled",state,3);
   if(job>=0||!active_run())return 0;
   reading=0;
   if(state4_pending){state4_pending--;state4_recovered++;}
   return 1;
}
#include "progress.inc"
static void present(const Row *before){
 Row r=*before;
 initial_row=*before;
 original=find_setter();get_original=find_getter();
 if(!original||!get_original){out("NO_DISPLAY_EXPORT\n");return;}
 if(!ge_trace_flush()&&ge_audit_required())return;
 if(!running)return;
 if(recognition_enabled&&!ge_rec_phase(PTV_GPH_HOOK,0,0)){out("GE_ABI_CHANGED_BEFORE_HOOK\n");return;}
 if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED){
  if(!ge_hook_install()){out("GE_HOOK_VERIFY_FAILED\n");return;}
 }else{patch_get(get_original,intercept_get);patch(original,intercept);hooked=1;}
 start_writer();
 const char *reason="NO_STABLE_SOURCE";
 unsigned handoff_at=recognition_enabled&&rec_outer_fast?rec_outer_since:0,
   hard=recognition_enabled&&rec_outer_fast?hard_errors:0,initial_tries=0;
 int fast_next=recognition_enabled&&rec_outer_fast;
 int outer_first=fast_next;
 rec_clean_transition=0;
 while(active_run()){
  if(ge_initial_limit(initial_tries)){out(auto_ge?"AUTO_GE_PRESENT_INITIAL_LIMIT\n":"GE09_PRESENT_INITIAL_LIMIT\n");break;}
  if(recognition_enabled&&!ge_rec_abi()){reason="GE_ABI_LOST";break;}
  if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&!ge_hook_owns_pair()){reason="GE_HOOK_LOST";break;}
  if(!ready(&r)){if(waits)out("NATIVE_WAIT_NO_STABLE_SOURCE\n");break;}
  leave=0;request_off=0;load_hint=0;reuse_flag=0;gap_open=0;break_kind=0;
  unsigned base=flips;
  int fast=fast_next&&hard_errors==hard;
  unsigned errors=native_errors;
  fast_next=0;
  if(ge_audit_required()){
   if(!ge_trace_room(!held&&!recovering&&job<0&&!calls)){reason="REARM_LOG_LIMIT";break;}
   out("GE_REARM_PRE_PROOF\n");
   if(!ge_trace_flush()||!running){reason="REARM_LOG_FAILED";break;}
   sample(&r);
   if(!eligible(&r)||!same_tv(&r)||size_ge()!=HIGH||!fresh_native_pass()){fast_next=fast&&hard_errors==hard;continue;}
  }
  unsigned proof_start=now(),proof_before=proofs;
  initial_tries++;
  int ok=prove_native(&r,entries||waits||fast,fast,errors,hard);
  if(ok==-2){
   /* At least 100 ms quiet and at most four attempts/s. No new display
    * requests until ready() and ALL three fresh proofs have succeeded. */
   unsigned pause=now(),elapsed=pause-proof_start;
   unsigned delay=elapsed<150000u?250000u-elapsed:100000u;
   while(active_run()&&now()-pause<delay)sceKernelDelayThread(10000);
   fast_next=1;continue;
  }
  if(ok<=0){
   if(job>=0&&drain_native()&&wait_native())continue;
   if(ok<0&&wait_native())continue;
   reason=ok<0?"NATIVE_WINDOW_END":"PRIME_FAILED";break;
  }
  if(ge_audit_required()){
   if(!ge_trace_room(!held&&!recovering&&job<0&&!calls)){reason="REARM_LOG_LIMIT";break;}
   out("GE_REARM_PRE_CLAIM\n");
   if(!ge_trace_flush()||!running){reason="REARM_LOG_FAILED";break;}
  }
  if(!recognition_enabled){
   if(!edge()){reason="NO_VBLANK";if(wait_native())continue;break;}
   sample(&r);
   if(!eligible(&r)||!same_tv(&r)||size_ge()!=HIGH||!running){fast_next=fast&&hard_errors==hard;continue;}
  }
  int claim_abort=0;
  unsigned claim_limit=native_pass_min()==1u?3u:1u,claim_try=0;
  /* Keep the completed offscreen proof for a missed final blank only.
   * Every retry acquires a new authorized native sample. No extra draw,
   * display write, or filesystem flush between these short attempts. */
  for(;claim_try<claim_limit;claim_try++){
   if(claim_try)claim_retries++;
   if(recognition_enabled){
    PtvGeState claim;
    if(!ge_rec_acquire_phase(PTV_GPH_CLAIM,OUT0,&r,&claim)){claim_miss[0]++;break;}
    if(ge_j.submitted||ge_j.detached_count){
     PtvGeView v=ge_view(&r);
     if(!ptv_gr_rearm(&ge_j,&v,proofs-proof_before)){claim_miss[1]++;claim_abort=1;break;}
    }
   }
   if(native_errors!=errors||!fresh_native_pass()){claim_miss[2]++;break;}
   unsigned key=sceKernelCpuSuspendIntr();
   unsigned blocked=calls?1u:native_errors!=errors?2u:
      (hits<native_pass_min()||!fresh_native_pass())?3u:
      (unsigned)sceDisplayGetVcount()!=r.v1?4u:
      (recognition_enabled&&!ge_rec_fence_impl(&r,r.dma[2],r.reg[1],
        recognition_plan.permit.proof!=PTV_PROOF_DRIVER_VERIFIED))?5u:0u;
   if(!blocked){
    latest=r.pending;latest_fmt=r.pfmt;held=1;recovering=1;
    /* A previous session's successful pass-through is not a fresh recovery request. */
    if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED)ext_rc=-1;
    current=(Frame){r.fb,r.fmt};scheduled=(Frame){r.pending,r.pfmt};due=r.v1+1;
   }
   sceKernelCpuResumeIntr(key);
   if(held){if(claim_try)claim_recovered++;break;}
   claim_miss[3]++;claim_last_reason=blocked;
   if(!running||leave||native_errors!=errors||!fresh_native_pass())break;
  }
  if(claim_abort)break;
  if(!held){
   if(recognition_enabled){
    unsigned n=claim_miss[0]+claim_miss[1]+claim_miss[2]+claim_miss[3];
    if(n<=8||(n&(n-1))==0){
     uint32_t d[]={claim_miss[0],claim_miss[1],claim_miss[2],claim_miss[3],
       claim_last_reason,blank_last_gate,fence_last_reason,fence_last_addr};
     line("GE_CLAIM_MISS phase journal freshness final claimReason gate fence addr",d,N(d));
    }
   }
   fast_next=fast&&hard_errors==hard;continue;
  }
  entries++;rec_clean_transition=0;passive=0;observe(&r,1);
  unsigned t=now();
  if(entries==1)first_request=t;
  int rc=show(OUT0,768,0);
  int active=rc>=0&&confirm(&r,OUT0,t,1);
  if(active&&fast){
   fast_ok++;proof_us=t-proof_start;rearm_us=now()-handoff_at;
   if(recognition_enabled){
    rec_ready_visible_us=now()-rec_ready_at;
    uint32_t v[]={outer_first,rec_ready_visible_us,outer_first?now()-rec_outer_base_at:0,
      proof_us,rearm_us,proofs-proof_before};
    line("GE_REARM_VISIBLE outer ready_to_visible_us base_to_visible_us proof_us gap_us draws",v,N(v));
   }
  }
  if(active)outer_first=0;
  if(!active)snapshot("RGB565_FAILED t mode fb next fmt pfmt base raw width stride window",&r);
  unsigned visible_before=confirms;
  if(active){
   ge_first_visible=1;
   if(entries>1)resumes++;
   active_since=t;burst=0;streak=0;measuring=1;prev_stamp=0;
   reason=stream(&r,base);
  }else reason=rc<0?"DISPLAY_REJECTED":leave?"HANDOFF":"RGB565_UNCONFIRMED";
  menu_seen=active&&menu_scan(&r);
  sample(&r);observe(&r,4);
  if(active&&menu_scan(&r))menu_seen=1;
  measuring=0;waiting=0;gap_open=0;recovery_active=0;
  unsigned stop=now();
  if(active&&fast&&stop-t<2000000u&&running)fast_early++;
  int external=!strcmp(reason,"DISPLAY_CHANGE")||!strcmp(reason,"FLIP_UNCONFIRMED")||
     (!output(r.dma[0])&&r.dma[3]==512&&r.mode==initial_row.mode);
  int restored=restore_display();
  int direct_restore=restored;
  route_event(3,r.mode,entries,active,restored,confirms);
  dump_checks();
  uint32_t q[]={entries,t,stop,now(),rc,active,restored,flips};
  if(fast){
   uint32_t times[]={active,fast_ok,fast_early,active?proof_us:0,active?rearm_us:0};
   line("REARM active fastOk early proofUs rearmUs",times,N(times));
  }
  line("SESSION index request stop checked setRC active restored flips",q,N(q));
  out("REASON ");out(reason);out("\n");
  if(break_kind){
   uint32_t ev[]={break_kind,break_ptr,break_pitch,break_fmt,break_sync,zero_count,gap_bridges,load_hint};
   line("BREAK kind addr pitch fmt sync markers bridged load",ev,N(ev));
   if(logfd>=0)ge_trace_flush();
  }
  /* Wait only for the old output buffers to retire. Firmware can own
   * the screen indefinitely. No new game submission is needed to prove
   * detachment. Fresh submissions are required separately by ready(). */
  if(!restored&&running&&!held&&r.mode==initial_row.mode&&
     ((r.dma[3]==512&&!output(r.dma[0]))||(menu_seen&&shadow)||(recognition_enabled&&ge_j.external_seen&&shadow))&&narrow()){
   home_waits++;
   restored=recognition_enabled?ge_rec_external_wait(&r):external_wait(&r);
  }
  if(external||!direct_restore){
   passive=1;load_hint=0;
   if(direct_restore)handoff_log("DISPLAY_RELEASED",&r);
  }
  if(!restored){out("RESTORE_DEFERRED\n");break;}
  out("RESTORE_VERIFIED\n");
  /* A short but genuinely visible, restored handoff is eligible for
   * faster scheduling. Mere timeout/overload/queue failure is not. */
  unsigned clean_handoff=recognition_enabled&&active&&confirms-visible_before>=3&&
    (!strcmp(reason,"DISPLAY_CHANGE")||!strcmp(reason,"FLIP_UNCONFIRMED")||
     (!strcmp(reason,"HANDOFF")&&(load_hint||break_kind==1)));
  rec_clean_transition=clean_handoff;
  if(!active_run()||r.mode!=initial_row.mode||r.scaler[0])break;
  if(stop-t>=10000000u)backoff=0;
  /* All work here is on native scanout. Never poke a paused list,
   * resubmit into its memory or reset a game-owned queue. */
  if(job>=0){
   if(!drain_native())break;
   if(wait_native())continue;
   break;
  }
  if(!strcmp(reason,"OVERLOAD")||!strcmp(reason,"GE_FAILED")){
   if(wait_native())continue;
   break;
  }
  if((load_hint||break_kind==1)&&!external&&!strcmp(reason,"HANDOFF")&&(stop-t>=2000000u||clean_handoff)){
   fast_next=direct_restore&&active;
   hard=hard_errors;handoff_at=stop;
   fast_loads++;out("LOAD_RECHECK\n");
   if(logfd>=0)ge_trace_flush();
   continue;
  }
  if(native_pass_min()==1u&&!active&&direct_restore&&!external&&
     !strcmp(reason,"RGB565_UNCONFIRMED")&&!held&&!recovering&&job<0&&size_ge()==HIGH){
   /* Native scanout is verified. Keep the allocation and hooks; acquire
    * fresh source/proofs through ready() rather than repeating preflight. */
   if(ge_path){ge_generic_only=1;out("GE_FALLBACK_AFTER_RESTORE\n");break;}
   out("GE_WIDEN_NATIVE_RETRY\n");
   sceKernelDelayThread(100000);
   continue;
  }
  if(!strcmp(reason,"GE_UNCONFIRMED_LIMIT")||!strcmp(reason,"OBSERVATION_TIMEOUT")||!strcmp(reason,"HANDOFF")){
   if(wait_native())continue;
   out("NATIVE_RETRY_STOP\n");break;
  }
  if(strcmp(reason,"DISPLAY_CHANGE")&&strcmp(reason,"HANDOFF")&&strcmp(reason,"SOURCE_REUSED")&&strcmp(reason,"FLIP_UNCONFIRMED"))break;
  snapshot("CHANGE t mode fb next fmt pfmt base raw width stride window",&r);
  if(logfd>=0)ge_trace_flush();
  if(menu_seen&&external&&active&&restored&&!held&&!recovering&&job<0&&
     (!strcmp(reason,"DISPLAY_CHANGE")||!strcmp(reason,"FLIP_UNCONFIRMED"))){
   /* Verified system handoff, even on rapid reopening. Re-run ready()
    * and all three offscreen proofs before acquiring the display. */
   backoff=0;fast_next=1;hard=hard_errors;handoff_at=stop;menu_verified++;
   uint32_t info[]={now(),menu_verified,stop-t};
   line("MENU_NATIVE_RECHECK us count activeUs",info,N(info));
   continue;
  }
  if(external&&restored&&active&&(stop-t>=2000000u||clean_handoff)){
   /* Verified restore: retain all proofs, permit their clean fast path. */
   fast_next=1;hard=hard_errors;handoff_at=stop;
   continue;
  }
  if(stop-t<2000000u){if(!wait_native())break;}else sceKernelDelayThread(150000);
 }
 if(!held&&(!recognition_enabled||!recovering))detach();
 stop_writer();
 trace_final=1;
 uint32_t writer[]={writer_errors,writer_id<0};line("WRITER errors joined",writer,2);
 stats.requests=flips;
 uint32_t a[]={shown[0],shown[1],submitted_count,confirms,mean_us(elapsed_sum,confirms),elapsed_max,missed,raw565};
 line("DISPLAY A B submits confirms requestToObservedMeanUs maxUs missed raw565",a,N(a));
 uint32_t b[]={entries,restores,delayed,restore_errors,last_restore,passes,gets,adjusted,foreign};
 line("CONTROL entries restores deferred errors lastRC native gets corrected changed",b,N(b));
 uint32_t recoveries[]={waits,proofs,prime_retries,resumes};
 if(recognition_enabled){uint32_t transient[]={proof_transient_waits};line("GE_PROOF_TRANSIENT_WAITS",transient,N(transient));}
 line("RECOVERY waits provenDraws unknownPrimes resumes",recoveries,4);
 uint32_t paced[]={show_n,mean_us(show_sum,show_n),show_max,show38,show55};
 line("SHOW_GAPS n meanUs maxUs ge38 ge55",paced,5);
 uint32_t src_stats[]={seen_formats,ram_shown,shadow_reads,ext_count};
 line("SOURCES fmtMask ramShown shadowReads externalCalls",src_stats,N(src_stats));
 report_cadence();report_stream();
 out("FINAL ");out(reason);out("\n");
}
