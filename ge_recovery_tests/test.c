#include <assert.h>
#include <stdio.h>
#include "../ge_recovery.h"
static unsigned checks;
#define CHECK(x) do{assert(x);checks++;}while(0)
static const uint32_t FW=0x06060010u;
static PtvGeView fixture(unsigned profile){
 PtvGeView v={0};int inter=profile==PTV_GP_I7||profile==PTV_GP_I27||profile==PTV_GP_LEGACY_I;
 int legacy=profile==PTV_GP_LEGACY_P||profile==PTV_GP_LEGACY_I;
 v.g=(PtvGeometry){inter?0x6d1:0x2d2,480,272,1,720,inter?479:480,
  120,inter?103:104,480,272,0,480,272};
 v.bank=legacy?PTV_BANK_LEGACY:PTV_BANK_MODERN;
 v.mask=ptv_required_mask(v.bank);v.coherent=v.dma_agrees=1;v.v0=v.v1=10;
 v.ctrl=3;v.window=1;v.raw=v.dma_raw=2;v.fb=v.pending=v.dma=0x04044000;
 v.stride=v.pstride=v.dma_stride=512;v.fmt=v.pfmt=1;v.dma_width=480;
 const uint32_t ext[]={0,480,272,0x580,0x488,0xafc,0x910,inter?7u:0u,inter?3u:1u};
 memcpy(v.ext,ext,sizeof(ext));
 if(!inter){v.mask|=PTV_READ_SYS;v.clock_checked=1;v.clock_enable=0x07ad3601;}
 if(profile==PTV_GP_I27){memset(v.ext,0,7*sizeof(uint32_t));v.ext[7]=0x27;v.g.inx=v.g.iny=0;}
 if(legacy){
  v.g.xres=2160;v.g.yres=480;v.g.shiftx=219;v.g.shifty=0;
  v.g.realx=698;v.g.realy=480;memset(v.ext,0,sizeof(v.ext));
 }
 return v;
}
static PtvGeView owned(PtvGeView v,uint32_t dest){
 v.fb=v.pending=v.dma=dest;v.stride=v.pstride=v.dma_stride=768;
 v.fmt=v.pfmt=0;v.raw=v.dma_raw=1;return v;
}
static PtvGeJournal journal(PtvGeView v){
 PtvGeJournal j={0};
 CHECK(ptv_gr_begin(&j,&v));
 CHECK(!ptv_gr_begin(&j,&v));
 CHECK(!ptv_gr_mark_submit(&j,PTV_GE_OUT0));
 j.resize_attempted=j.resize_confirmed=j.alias_proven=1;j.buffers=3;
 CHECK(ptv_gr_mark_submit(&j,PTV_GE_OUT0));
 CHECK(!ptv_gr_mark_submit(&j,PTV_GE_OUT0+16));
 return j;
}
static PtvGeView foreign(PtvGeView v){
 /* Not the former 04g-only address. No dereference of this pointer. */
 v.fb=v.pending=v.dma=0x0bb90000u;return v;
}
int main(void){
 PtvAccessEvidence e={FW,0x00810000,FW,0x00810000,PTV_PROOF_LOCAL_REPLAY,1,
  PTV_R_ALL,PTV_A_L_GE|PTV_A_L_RESTORE|PTV_A_M_GE|PTV_A_M_RESTORE|PTV_A_M_HOME_REPAIR};
 PtvAccess a=ptv_access_issue(&e);
 PtvGePlan p={FW,PTV_PROOF_LOCAL_REPLAY,PTV_GP_ALL,PTV_GS_REQUIRED,PTV_GE_HIGH,1};
 PtvGeView base=fixture(PTV_GP_I7),v=owned(base,PTV_GE_OUT0);
 PtvGeJournal j=journal(base);
 PtvGeRecoveryState s={.abi_current=1,.idle=1,.job_none=1,.calls_none=1,.held=1,
  .vblank=1,.running=1,.size=PTV_GE_HIGH,.request=base.fb,.fmt=base.fmt,.request_valid=1};
 PtvGeWrites w;
 {
  PtvAccess da=a;PtvGePlan dp=p;da.proof=dp.proof=PTV_PROOF_DRIVER_VERIFIED;
  PtvGeRecoveryState late=s;late.vblank=0;
  PtvGeView title=owned(base,PTV_GE_OUT0);
  #define QUEUE26() ptv_gr_queue_return(&da,&dp,FW,&j,&title,&late)
  CHECK(QUEUE26());late.held=0;CHECK(!QUEUE26());late.held=1;
  title.dma=0x0bbbc000;CHECK(!QUEUE26());title.dma=title.fb;
  j.window_attempted=1;CHECK(!QUEUE26());j.window_attempted=0;
  j.external_seen=1;CHECK(!QUEUE26());j.external_seen=0;
  j.restore_sent=1;CHECK(!QUEUE26());j.restore_sent=0;
  late.calls_none=0;CHECK(!QUEUE26());
  #undef QUEUE26
 }
 #define ACTION() ptv_gr_action(&a,&p,FW,&j,&v,&s)
 #define WRITES() ptv_gr_restore_writes(&a,&p,FW,&j,&v,&s,&w)
 CHECK(ptv_gr_owned(&j,&v));CHECK(ptv_gr_narrow(&j,&v));CHECK(ACTION()==PTV_GR_RESTORE);
 CHECK(!WRITES());CHECK(!w.width_addr&&!w.window_addr);
 j.restore_sent=1;CHECK(ACTION()==PTV_GR_WAIT);j.restore_sent=0;
 s.request_valid=0;CHECK(ACTION()==PTV_GR_WAIT);s.blank=1;CHECK(ACTION()==PTV_GR_RESTORE);
 s.blank=0;s.request_valid=1;
 v.dma_width=720;CHECK(!ptv_gr_owned(&j,&v));CHECK(!WRITES());

 PtvGeState gs={.abi_current=1,.running=1,.job_none=1,.active_bytes=PTV_GE_HIGH,
   .expanded_ours=1,.alias_proven=1,.verified_buffers=3,.hooks_ours=1,.held=1,.vblank=1};
 #define RESUME() ptv_gr_resume_window(&a,&p,FW,&j,&v,&gs,PTV_GE_OUT0,&w)
 CHECK(!RESUME()); /* no recorded width write */
 j.width_attempted=1;CHECK(ptv_gr_owned(&j,&v));CHECK(ACTION()==PTV_GR_NARROW);
 CHECK(RESUME()&&!w.width_addr&&w.window_addr==0xbe140104u&&!w.window_value);
 gs.vblank=0;CHECK(!RESUME());gs.vblank=1;
 gs.held=0;CHECK(!RESUME());gs.held=1;
 gs.job_none=0;CHECK(!RESUME());gs.job_none=1;
 gs.hooks_ours=0;CHECK(!RESUME());gs.hooks_ours=1;
 j.restore_sent=1;CHECK(!RESUME());j.restore_sent=0;
 j.external_seen=1;CHECK(!RESUME());j.external_seen=0;
 v.pending=PTV_GE_OUT1;CHECK(!RESUME());v.pending=PTV_GE_OUT0;
 v.timing[0]++;CHECK(!RESUME());v.timing[0]--;
 v.dma_width=480;CHECK(!RESUME());v.dma_width=720;

 CHECK(WRITES());CHECK(w.width_addr==0xbc800108u&&w.width_value==480&&!w.window_addr);
 v.window=0;CHECK(!ptv_gr_owned(&j,&v));j.window_attempted=1;CHECK(ptv_gr_owned(&j,&v));
 CHECK(WRITES());CHECK(w.window_addr==0xbe140104u&&w.window_value==1&&w.width_addr);
 v.dma_width=480;CHECK(WRITES());CHECK(!w.width_addr&&w.window_addr);
 v.window=1;CHECK(!WRITES());
 #define BAD(field,value) do{PtvGeView saved=v;v.field=(value);CHECK(!ptv_gr_owned(&j,&v));CHECK(!WRITES());v=saved;}while(0)
 BAD(coherent,0);BAD(v1,11);BAD(bank,1);BAD(g.mode,0x2d2);BAD(ext[7],0x27);
 BAD(timing[2],3);BAD(raw,2);BAD(dma_raw,2);BAD(pstride,512);BAD(pending,PTV_GE_OUT1);
 BAD(dma,PTV_GE_OUT1);BAD(fb,0x84000000u);BAD(dma_agrees,0);BAD(dma_width,640);
 v=owned(base,PTV_GE_OUT1);CHECK(!ptv_gr_owned(&j,&v));
 CHECK(ptv_gr_mark_submit(&j,PTV_GE_OUT1));CHECK(ptv_gr_owned(&j,&v));
 v=owned(base,PTV_GE_OUT0);v.dma_width=720;v.window=0;
 s.job_none=0;CHECK(!WRITES());CHECK(ACTION()==PTV_GR_WAIT);s.job_none=1;
 s.calls_none=0;CHECK(!WRITES());s.calls_none=1;
 s.vblank=0;CHECK(!WRITES());s.vblank=1;
 s.size=PTV_GE_LOW;CHECK(!WRITES());s.size=PTV_GE_HIGH;
 PtvAccess saved=a;a.ops&=~PTV_A_M_RESTORE;CHECK(!WRITES());a=saved;
 s.running=0;CHECK(WRITES());s.running=1; /* cleanup during module_stop */
 v=foreign(base);CHECK(ptv_gr_external_current(&j,&v));CHECK(ptv_gr_detached(&j,&v));
 CHECK(!WRITES());CHECK(ACTION()==PTV_GR_WAIT);
 CHECK(!j.external_seen);CHECK(ACTION()==PTV_GR_WAIT);CHECK(!j.external_seen);
 v.v0=v.v1=11;CHECK(ACTION()==PTV_GR_DETACHED);CHECK(j.external_seen);
 CHECK(!ptv_gr_rearm(&j,&v,3)); /* system RAM surface not initial game source */
 v=base;CHECK(!ptv_gr_rearm(&j,&v,2));CHECK(ptv_gr_rearm(&j,&v,3));
 CHECK(!j.submitted&&!j.width_attempted&&!j.external_seen&&j.buffers==3);
 CHECK(!ptv_gr_owned(&j,&(PtvGeView){0}));
 j=journal(base);v=foreign(base);
 v.pending=PTV_GE_OUT0;v.pstride=768;v.pfmt=0;
 CHECK(ptv_gr_external_current(&j,&v));CHECK(!ptv_gr_detached(&j,&v));
 CHECK(ACTION()==PTV_GR_WAIT);v.v0=v.v1=11;CHECK(ACTION()==PTV_GR_WAIT);CHECK(j.external_seen);
 v=owned(base,PTV_GE_OUT0);v.v0=v.v1=12;
 s.held=0;s.shadow=1;s.seq=5;s.stamp=s.now=100000;
 for(unsigned i=0;i<8;i++){
  v.v0=v.v1=12+i;s.now=100000u+i*16667u;s.stamp=s.now;
  CHECK(ACTION()==(i==7?PTV_GR_REPAIR:PTV_GR_WAIT));
 }
 j.repair_sent=1;j.repair_seq=s.seq;j.repair_stamp=s.now;
 CHECK(ACTION()==PTV_GR_WAIT);
 s.seq++;s.now+=100000u;s.stamp=s.now;CHECK(ACTION()==PTV_GR_WAIT);
 s.now+=500000u;s.stamp=s.now-120000u;CHECK(ACTION()==PTV_GR_WAIT);
 s.stamp=s.now;s.request=PTV_GE_OUT0;CHECK(ACTION()==PTV_GR_WAIT);s.request=base.fb;
 a.ops&=~PTV_A_M_HOME_REPAIR;CHECK(ACTION()==PTV_GR_WAIT);a=saved;
 j.external_seen=0;j.external_count=0;CHECK(ACTION()==PTV_GR_WAIT);
 j=journal(base);v=base;s.shadow=0;s.held=1;
 v.v0=v.v1=50;CHECK(ACTION()==PTV_GR_WAIT);
 CHECK(ACTION()==PTV_GR_WAIT);
 v.coherent=0;CHECK(ACTION()==PTV_GR_WAIT);CHECK(!j.detached_count);
 v.coherent=1;v.v0=v.v1=51;CHECK(ACTION()==PTV_GR_WAIT);
 v.v0=v.v1=52;CHECK(ACTION()==PTV_GR_DETACHED);
 v=base;v.g.mode=0;CHECK(!ptv_gr_detached(&j,&v)); /* API-only LCD */
 v=base;v.g.mode=0xd1;v.g.w=720;v.g.h=503;v.stride=v.pstride=v.dma_stride=768;
 v.dma_width=720;v.fb=v.pending=v.dma=0x04000000;CHECK(ptv_gr_detached(&j,&v));CHECK(!WRITES());
 v=base;v.pending=PTV_GE_OUT0;CHECK(!ptv_gr_detached(&j,&v));
 v=base;v.dma=0x08000000;CHECK(!ptv_gr_detached(&j,&v));
 v=base;v.fmt=3;v.raw=v.dma_raw=0;v.fb=v.pending=v.dma=0x041ff000;CHECK(!ptv_gr_detached(&j,&v));
 v=owned(base,PTV_GE_OUT0);s.abi_current=0;CHECK(ACTION()==PTV_GR_WAIT);CHECK(j.abi_lost);
 s.abi_current=1;CHECK(ACTION()==PTV_GR_WAIT);CHECK(!WRITES());CHECK(!ptv_gr_mark_submit(&j,PTV_GE_OUT1));
 /* Unclaimed retirement cannot grant a draw or bypass upper references. */
 base=fixture(PTV_GP_P0);j=(PtvGeJournal){0};CHECK(ptv_gr_begin(&j,&base));
 j.resize_attempted=j.resize_confirmed=1;
 v=base;v.stride=v.pstride=256;v.dma_agrees=0;
 CHECK(!ptv_ge_base(&v));CHECK(!ptv_gr_detached(&j,&v));CHECK(ptv_gr_unclaimed_detached(&j,&v));
 v.pending=PTV_GE_OUT0;CHECK(!ptv_gr_unclaimed_detached(&j,&v));v.pending=base.pending;
 v.pending=PTV_GE_OUT0-16;CHECK(!ptv_gr_unclaimed_detached(&j,&v));v.pending=base.pending;
 v.dma=PTV_GE_OUT0;CHECK(!ptv_gr_unclaimed_detached(&j,&v));v.dma=base.dma;
 v.dma_stride=256;CHECK(!ptv_gr_unclaimed_detached(&j,&v));v.dma_stride=512;
 v.pstride=0;CHECK(!ptv_gr_unclaimed_detached(&j,&v));v.pstride=256;
 v.clock_checked=0;CHECK(!ptv_gr_unclaimed_detached(&j,&v));v.clock_checked=1;
 v.v1++;CHECK(!ptv_gr_unclaimed_detached(&j,&v));v.v1=v.v0;
 j.submitted=1;CHECK(!ptv_gr_unclaimed_detached(&j,&v));j.submitted=0;
 j.width_attempted=1;CHECK(!ptv_gr_unclaimed_detached(&j,&v));j.width_attempted=0;
 v.window=0;CHECK(!ptv_gr_unclaimed_detached(&j,&v));
 base=fixture(PTV_GP_LEGACY_I);j=journal(base);v=owned(base,PTV_GE_OUT0);
 j.width_attempted=j.window_attempted=1;v.window=0;v.dma_width=720;
 CHECK(WRITES());CHECK(w.window_addr==0xbe140004u&&w.window_value==1);
 /* Driver cleanup: a rejected setter may be retried only on a new,
  * complete owned sample, without clearing the attempt journal. */
 a.proof=p.proof=PTV_PROOF_DRIVER_VERIFIED;
 base=fixture(PTV_GP_P0);j=journal(base);v=owned(base,PTV_GE_OUT0);
 s=(PtvGeRecoveryState){.abi_current=1,.idle=1,.job_none=1,.calls_none=1,.held=1,
  .vblank=1,.running=1,.size=PTV_GE_HIGH,.request=base.fb,.fmt=base.fmt,.request_valid=1};
 CHECK(ACTION()==PTV_GR_RESTORE);
 j.restore_sent=j.restore_failed=j.restore_tries=1;j.restore_last_v=v.v1;
 CHECK(ACTION()==PTV_GR_WAIT);v.v0++;v.v1++;
 CHECK(ACTION()==PTV_GR_RESTORE);
 j.restore_failed=0;CHECK(ACTION()==PTV_GR_WAIT);j.restore_failed=1;
 j.restore_tries=3;CHECK(ACTION()==PTV_GR_WAIT);j.restore_tries=2;
 j.external_seen=1;CHECK(ACTION()==PTV_GR_WAIT);j.external_seen=0;
 v.pending=PTV_GE_OUT1;
 CHECK(!ptv_gr_owned_pair(&j,&v));CHECK(ptv_gr_mark_submit(&j,PTV_GE_OUT1));
 CHECK(ptv_gr_owned_pair(&j,&v)&&!ptv_gr_owned(&j,&v));
 CHECK(ACTION()==PTV_GR_WAIT&&!WRITES());v.pending=base.pending;CHECK(!ptv_gr_owned_pair(&j,&v));
 printf("PASS %u GE recovery journal / ownership / rearm checks\n",checks);
}
