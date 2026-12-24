/* 03g/04g. No writes to timing, scale coefficients, DMA address or stride. */
typedef int (*Setter)(void*,int,int,int);
static Setter original;
#ifndef HOST_TEST
static Setter find_setter(void){
 return (Setter)sctrlHENFindFunction("sceDisplay_Service","sceDisplay",0x289D82FEu);
}
static void patch(Setter from,Setter to){
 sctrlHENPatchSyscall((void*)from,(void*)to);
 sceKernelDcacheWritebackAll();sceKernelIcacheInvalidateAll();
}
static void put_reg(unsigned addr,unsigned v){
 *(volatile unsigned *)(uintptr_t)addr=v;
 __asm__ volatile("sync" ::: "memory");
}
#else
static Setter find_setter(void);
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
static unsigned without_submit,external_timeouts,first_request,passive;
static void handoff_log(const char *tag,const Row *r){
 uint32_t a[]={now(),held,passes,hits,r->mode,r->fb,r->pending,r->dma[0],
               r->dma[3],r->reg[1],(unsigned)job};
 line(tag,a,N(a));
 if(logfd>=0)checkpoint();
}
static volatile unsigned load_hint,native_errors,hard_errors;
static unsigned load_resets;
static unsigned fast_ok,fast_early,proof_us,rearm_us;
static int hooked,recovering,modified,wake_id=-1;
static Row initial_row;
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
#ifndef HOST_TEST
static Getter find_getter(void){
 return (Getter)sctrlHENFindFunction("sceDisplay_Service","sceDisplay",0xEEDA2E54u);
}
static void patch_get(Getter f,Getter t){sctrlHENPatchSyscall((void*)f,(void*)t);sceKernelDcacheWritebackAll();sceKernelIcacheInvalidateAll();}
static int writable(void *p){
 uintptr_t x=(uintptr_t)p;
 return !(x&3u)&& (x==PHYS(x)||x==(PHYS(x)|0x40000000u)) &&
 PHYS(x)>=0x08800000u && PHYS(x)<=0x0bfffffcu;
}
#else
static Getter find_getter(void);
static void patch_get(Getter,Getter);
static int writable(void *p){return p!=NULL;}
#endif
/* Only substitute an owned TV result after the original validates outputs.
 * Kernel monitor calls use the direct display driver, not this syscall. */
static int intercept_get(void **p,int *bw,int *fmt,int sync){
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
  if(valid&&rc>=0)hits++;else {hits=0;native_errors++;if(!zero||rc<0)hard_errors++;}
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
static void detach(void){
 shadow=0;held=0;
 if(hooked){patch(intercept,original);patch_get(intercept_get,get_original);hooked=0;}
}
static int show(unsigned addr,int stride,unsigned fmt){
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
static int same_timing(const Row *r){
 return r->v0==r->v1 && r->mask==initial_row.mask && r->mode==initial_row.mode &&
 !r->mr && !r->legacy && r->reg[0]==3 &&
 !memcmp(r->reg+3,initial_row.reg+3,sizeof(r->reg)-3*sizeof(r->reg[0])) &&
 !memcmp(r->scaler,initial_row.scaler,sizeof(r->scaler)) &&
 !memcmp(r->sys,initial_row.sys,sizeof(r->sys));
}
static int same_tv(const Row *r){
 return same_timing(r)&&r->reg[2]==initial_row.reg[2];
}
/* 04g: native raw format can differ from our RGB565 output.
 * Accept the transition only for the complete owned output tuple.
 * Keep the legacy exception unchanged on other banks. */
static int output_timing(const Row *r,unsigned dest){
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
static int narrow(void){return MM(WIDTH_REG)==480&&MM(WINDOW_REG)==game_window;}
static int owned(const Row *r,unsigned b){
 return output(b)&&output_timing(r,b)&&!r->fr&&!r->pr&&PHYS(r->fb)==b&&PHYS(r->pending)==b&&
 r->stride==768&&r->pstride==768&&!r->fmt&&!r->pfmt&&PHYS(r->dma[0])==b&&r->dma[3]==768;
}
/* No DMA address, stride, raw format or scaler writes. */
static int geometry(int wide,unsigned b){
 unsigned k=sceKernelCpuSuspendIntr();
 int ok=0;
 if((sceDisplayIsVblank()==1||(!wide&&output(b)&&MM(dmac[3])==768))&&((bank==1 && MM(0xbe140000)==3 && !MM(0xbe140100) &&
       (!wide||(MM(0xbe14001c)==2160&&MM(0xbe14002c)==480))) ||
     (bank==2 && MM(0xbe140100)==3&&(!wide||!MM(0xbe140180))&&!(MM(0xbe140000)&3u)))&&PHYS(MM(dmac[0]))==b&&
    (wide?(running&&held&&!leave&&output(b)&&MM(dmac[3])==768&&narrow()):
     ((MM(WIDTH_REG)==720||MM(WIDTH_REG)==480)&&MM(WINDOW_REG)<=1))){
  modified=1;
  put_reg(WIDTH_REG,wide?720:480);
  if(MM(WIDTH_REG)==(wide?720u:480u))put_reg(WINDOW_REG,wide?0:game_window);
  ok=wide?(MM(WIDTH_REG)==720&&!MM(WINDOW_REG)):narrow();
  if(!wide&&ok)modified=0;
 }
 sceKernelCpuResumeIntr(k);return ok;
}
static unsigned restores,delayed,last_restore,foreign,restore_errors;
static unsigned menu_seen,menu_verified;
static int menu_scan(const Row *r){
 if(bank!=2)return 0; /* Foreign DMA uses the conservative external wait. */
 return !r->mr&&r->mode==initial_row.mode&&r->w==480&&r->h==272&&
  r->v0==r->v1&&(r->mask&11)==11&&!r->legacy&&!r->scaler[0]&&
  r->reg[0]==3&&r->reg[2]==2&&r->dma[0]==0x0bbbc000u&&
  r->dma[1]==2&&r->dma[3]==512;
}
/* Return ownership before shrinking EDRAM. Never overwrite an external
 * HOME buffer with a stale game pointer just because game flips stopped. */
static int restore_display(void){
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
    if((!vb&&i<2)||(!output(b)&&(!b||upper(b)||r.dma[3]!=512))||!geometry(0,b)){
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
 unsigned stamp=now();
 hits=0;
 while(active_run()&&now()-stamp<2000000u){
  sceKernelDelayThread(passive&&!hits&&now()-stamp>500000u?50000u:5000u);sample(r);
  if(size_ge()!=HIGH||(!r->mr&&r->mode!=initial_row.mode))return 0;
  if(!eligible(r)||!same_tv(r)||hits<3){count=0;v=~0u;continue;}
  if(v!=r->v1){count++;v=r->v1;}
  if(count>=3)return 1;
 }
 out("READY_REPROBE\n");
 return 0;
}
/* Keep firmware presentation active until a new prime completes. Never
 * consume an ambiguous output, even if all the GE lists are idle. */
static unsigned waits,prime_retries,backoff,proofs;
static int wait_native(void){
 if(!running||job>=0||held||recovering||size_ge()!=HIGH)return 0;
 unsigned delay=250000u<<backoff;

 waits++;
 if(backoff<3)backoff++;
 uint32_t v[]={now(),waits,delay,lost,streak,prime_retries};
 line("NATIVE_WAIT us try delay dropped run primeRetries",v,N(v));
 if(logfd>=0)checkpoint();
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
  hard_errors==hard&&native_errors==errors&&hits>=3&&facts(r)==0xafu&&same_tv(r)&&
  r->w==480&&r->h==272&&r->fmt==r->pfmt&&r->fmt==initial_row.fmt&&
  r->dma[1]==initial_row.dma[1]&&r->stride==512&&r->pstride==512&&r->dma[3]==512&&
  game_addr(r->fb,r->fmt)&&game_addr(r->pending,r->pfmt)&&game_addr(r->dma[0],r->fmt);
}
/* Require three independently confirmed offscreen draws on fresh native
 * activity. A failed attempt never changes TV output or starts a session. */
static int prove_native(Row *r,int recovery,int fast,unsigned errors,unsigned hard){
 unsigned count=recovery?3:1;
 for(unsigned i=0;i<count;i++){
  if(i){
   unsigned stamp=now(),last=passes,prev_v=r->v1,edges=0;
   do{
    if(!active_run())return 0;
    sceKernelDelayThread(10000);sample(r);
    if(!eligible(r)||!same_tv(r)||size_ge()!=HIGH){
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
    if(!hits||native_errors!=errors)
      return proof_gap(r,fast,hard,2,passes-last);
    if(prev_v!=r->v1){prev_v=r->v1;edges++;}
    /* Shorten only a clean load. Keep the original time budget on irregular input. */
    if(fast&&native_errors==errors&&now()-stamp>=60000u&&edges>=3&&
       passes-last>=3&&hits>=3)break;
   }while(now()-stamp<250000u);
   if(passes-last<3||hits<3)return proof_gap(r,fast,hard,3,passes-last);
  }
  if(!active_run()||held||job>=0)return 0;
  if(native_errors!=errors||!hits)return proof_gap(r,fast,hard,2,0);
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
 checkpoint();if(!running)return;
 patch_get(get_original,intercept_get);patch(original,intercept);hooked=1;
 start_writer();
 const char *reason="NO_STABLE_SOURCE";
 unsigned handoff_at=0,hard=0;
 int fast_next=0;
 while(active_run()){
  if(!ready(&r)){if(waits)out("NATIVE_WAIT_NO_STABLE_SOURCE\n");break;}
  leave=0;request_off=0;load_hint=0;reuse_flag=0;gap_open=0;break_kind=0;
  unsigned base=flips;
  int fast=fast_next&&hard_errors==hard;
  unsigned errors=native_errors;
  fast_next=0;
  unsigned proof_start=now();
  int ok=prove_native(&r,entries||waits,fast,errors,hard);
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
  if(!edge()){reason="NO_VBLANK";if(wait_native())continue;break;}
  sample(&r);
  if(!eligible(&r)||!same_tv(&r)||size_ge()!=HIGH||!running)continue;
  if(native_errors!=errors){fast_next=fast&&hard_errors==hard;continue;}
  unsigned key=sceKernelCpuSuspendIntr();
  if(!calls&&native_errors==errors&&hits>=3&&(unsigned)sceDisplayGetVcount()==r.v1){
   latest=r.pending;latest_fmt=r.pfmt;held=1;recovering=1;
   current=(Frame){r.fb,r.fmt};scheduled=(Frame){r.pending,r.pfmt};due=r.v1+1;
  }
  sceKernelCpuResumeIntr(key);
  if(!held){fast_next=fast;continue;}
  entries++;passive=0;observe(&r,1);
  unsigned t=now();
  if(entries==1)first_request=t;
  int rc=show(OUT0,768,0);
  int active=rc>=0&&confirm(&r,OUT0,t,1);
  if(active&&fast){
   fast_ok++;proof_us=t-proof_start;rearm_us=now()-handoff_at;
  }
  if(!active)snapshot("RGB565_FAILED t mode fb next fmt pfmt base raw width stride window",&r);
  if(active){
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
   if(logfd>=0)checkpoint();
  }
  /* Wait only for the old output buffers to retire. Firmware can own
   * the screen indefinitely. No new game submission is needed to prove
   * detachment. Fresh submissions are required separately by ready(). */
  if(!restored&&running&&!held&&r.mode==initial_row.mode&&
     ((r.dma[3]==512&&!output(r.dma[0]))||(menu_seen&&shadow))&&narrow()){
   home_waits++;
   restored=external_wait(&r);
  }
  if(external||!direct_restore){
   passive=1;load_hint=0;
   if(direct_restore)handoff_log("DISPLAY_RELEASED",&r);
  }
  if(!restored){out("RESTORE_DEFERRED\n");break;}
  out("RESTORE_VERIFIED\n");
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
  if((load_hint||break_kind==1)&&!external&&!strcmp(reason,"HANDOFF")&&stop-t>=2000000u){
   fast_next=direct_restore&&active;
   hard=hard_errors;handoff_at=stop;
   fast_loads++;out("LOAD_RECHECK\n");
   if(logfd>=0)checkpoint();
   continue;
  }
  if(!strcmp(reason,"GE_UNCONFIRMED_LIMIT")||!strcmp(reason,"HANDOFF")){
   if(wait_native())continue;
   out("NATIVE_RETRY_STOP\n");break;
  }
  if(strcmp(reason,"DISPLAY_CHANGE")&&strcmp(reason,"HANDOFF")&&strcmp(reason,"SOURCE_REUSED")&&strcmp(reason,"FLIP_UNCONFIRMED"))break;
  snapshot("CHANGE t mode fb next fmt pfmt base raw width stride window",&r);
  if(logfd>=0)checkpoint();
  if(menu_seen&&external&&active&&restored&&!held&&!recovering&&job<0&&
     (!strcmp(reason,"DISPLAY_CHANGE")||!strcmp(reason,"FLIP_UNCONFIRMED"))){
   /* Verified system handoff, even on rapid reopening. Re-run ready()
    * and all three offscreen proofs before acquiring the display. */
   backoff=0;fast_next=1;hard=hard_errors;handoff_at=stop;menu_verified++;
   uint32_t info[]={now(),menu_verified,stop-t};
   line("MENU_NATIVE_RECHECK us count activeUs",info,N(info));
   continue;
  }
  if(external&&restored&&active&&stop-t>=2000000u){
   /* Verified restore: retain all proofs, permit their clean fast path. */
   fast_next=1;hard=hard_errors;handoff_at=stop;
   continue;
  }
  if(stop-t<2000000u){if(!wait_native())break;}else sceKernelDelayThread(150000);
 }
 if(!held)detach();
 stop_writer();
 trace_final=1;
 uint32_t writer[]={writer_errors,writer_id<0};line("WRITER errors joined",writer,2);
 stats.requests=flips;
 uint32_t a[]={shown[0],shown[1],submitted_count,confirms,mean_us(elapsed_sum,confirms),elapsed_max,missed,raw565};
 line("DISPLAY A B submits confirms requestToObservedMeanUs maxUs missed raw565",a,N(a));
 uint32_t b[]={entries,restores,delayed,restore_errors,last_restore,passes,gets,adjusted,foreign};
 line("CONTROL entries restores deferred errors lastRC native gets corrected changed",b,N(b));
 uint32_t recoveries[]={waits,proofs,prime_retries,resumes};
 line("RECOVERY waits provenDraws unknownPrimes resumes",recoveries,4);
 uint32_t paced[]={show_n,mean_us(show_sum,show_n),show_max,show38,show55};
 line("SHOW_GAPS n meanUs maxUs ge38 ge55",paced,5);
 uint32_t src_stats[]={seen_formats,ram_shown,shadow_reads,ext_count};
 line("SOURCES fmtMask ramShown shadowReads externalCalls",src_stats,N(src_stats));
 report_cadence();report_stream();
 out("FINAL ");out(reason);out("\n");
}
