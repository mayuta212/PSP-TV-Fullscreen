/* Native route based solely on the approved read plan and actual signal.
 * The old native.c worker remains isolated until worker migration. */
#include "native_route.h"
#include "native_lifetime.h"
#include "local_replay.h"
typedef struct {
 int backend; /* 1 local static; 2 local dynamic; 3 current driver pair */
 uintptr_t select_addr,refresh_addr;
 Row last;
} NativeRuntime;
#define NR_LOG_MAX 40u
typedef struct {Row r;unsigned event;int val,rc;} NativeRecord;
static NativeRecord nr_log[PTV_NR_LIFE_LIMIT][NR_LOG_MAX];
static PtvNativeLife nr_life;
static unsigned nr_transactions,nr_reported,nr_policy_ok,nr_policy_recovered,nr_trace_seen;
typedef struct {PtvNativeResult result;unsigned backend,count,dropped;} NrTransaction;
static NrTransaction nr_tx[PTV_NR_LIFE_LIMIT];
static unsigned nr_count,nr_dropped,nr_last_t,nr_last_shape,nr_last_reason,nr_last_mode;
static uint32_t nr_elapsed(void *ctx){(void)ctx;return now();}
static int nr_running(void *ctx){(void)ctx;return active_run();}
static void nr_capture(void *ctx,PtvNativeView *v){
 NativeRuntime *n=ctx;Row *r=&n->last;
 sample_recognized(r);
 *v=(PtvNativeView){geometry_from_row(r),r->bank,r->mask,r->rec_coherent,
    r->rec_dma_agrees,r->v0,r->scaler[7],r->scaler[8],r->reg[2],r->dma[1],r->dma[2],
    r->fb,r->pending,r->stride,r->pstride,r->fmt,r->pfmt};
}
static int nr_aspect(void *ctx){(void)ctx;return ge_aspect();}
static int nr_prepare(void *ctx,unsigned ops){
 NativeRuntime *n=ctx;unsigned proof=recognition_plan.permit.proof;
 if((recognition_plan.permit.ops&ops)!=ops||
    (proof==PTV_PROOF_DRIVER_VERIFIED&&!driver_read_current()))return 0;
 if(proof==PTV_PROOF_DRIVER_VERIFIED){
  n->backend=3;n->select_addr=n->refresh_addr=0;
  if(ops&PTV_A_M_PRESET)n->select_addr=driver_native_binding(PTV_LCDC_SELECT);
  if(ops&PTV_A_M_REFRESH)n->refresh_addr=driver_native_binding(PTV_LCDC_REFRESH);
  return (!(ops&PTV_A_M_PRESET)||n->select_addr)&&(!(ops&PTV_A_M_REFRESH)||n->refresh_addr);
 }
 if(!n->backend){
  if(ptv_abi_static_lcdc(&runtime_abi,fw,proof,PTV_STATIC_PRESET)&&
     (!(ops&PTV_A_M_REFRESH)||ptv_abi_static_lcdc(&runtime_abi,fw,proof,PTV_STATIC_REFRESH)))
   n->backend=1;
  else n->backend=2;
 }
 n->select_addr=n->refresh_addr=0;
 if(n->backend==1)
  return (!(ops&PTV_A_M_PRESET)||ptv_abi_static_lcdc(&runtime_abi,fw,proof,PTV_STATIC_PRESET))&&
         (!(ops&PTV_A_M_REFRESH)||ptv_abi_static_lcdc(&runtime_abi,fw,proof,PTV_STATIC_REFRESH));
 if(ops&PTV_A_M_PRESET)n->select_addr=runtime_lcdc(PTV_LCDC_SELECT);
 if(ops&PTV_A_M_REFRESH)n->refresh_addr=runtime_lcdc(PTV_LCDC_REFRESH);
 return (!(ops&PTV_A_M_PRESET)||n->select_addr)&&(!(ops&PTV_A_M_REFRESH)||n->refresh_addr);
}
static int nr_select(void *ctx,int preset){
 NativeRuntime *n=ctx;
 if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED){
  if(!driver_native_address(PTV_LCDC_SELECT,n->select_addr)||now()>=PTV_NATIVE_STARTUP_US||
     (n->last.mode==0xd1&&now()>PTV_NATIVE_EARLY_US))return -1;
#ifdef HOST_TEST
  return sceLcdc_driver_451FE1A1(preset); /* synthetic adapter, never native pointer */
#endif
 }
 if(n->backend==1)return sceLcdc_driver_451FE1A1(preset);
 return n->select_addr?((int(*)(int))n->select_addr)(preset):-1;
}
static int nr_refresh(void *ctx,int format){
 NativeRuntime *n=ctx;
 if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED){
  if(!driver_native_address(PTV_LCDC_REFRESH,n->refresh_addr)||now()>=PTV_NATIVE_STARTUP_US)return -1;
#ifdef HOST_TEST
  return sceLcdc_driver_E9DBD35F(1,480,272,format);
#endif
 }
 if(n->backend==1)return sceLcdc_driver_E9DBD35F(1,480,272,format);
 return n->refresh_addr?((int(*)(int,int,int,int))n->refresh_addr)(1,480,272,format):-1;
}
static void nr_delay(void *ctx,unsigned us){(void)ctx;sceKernelDelayThread(us);}
static void nr_event(void *ctx,unsigned event,const PtvNativeView *v,int val,int rc){
 NativeRuntime *n=ctx;Row *r=&n->last;(void)v;
 if(event==PTV_NR_SAMPLE){
  if(nr_count&&nr_last_mode==r->mode&&nr_last_reason==r->rec_reason&&nr_last_shape==(unsigned)val&&r->t-nr_last_t<1000000u)return;
  if(nr_count>=NR_LOG_MAX-6){nr_dropped++;return;}
  nr_last_t=r->t;nr_last_mode=r->mode;nr_last_reason=r->rec_reason;nr_last_shape=(unsigned)val;
 }
 if(nr_count>=NR_LOG_MAX){nr_dropped++;return;}
 nr_log[nr_transactions][nr_count++]=(NativeRecord){*r,event,val,rc};
}
/* Keep the early route transaction and its evidence separate from disk I/O.
 * The worker hands all outcomes to the common lifetime observer. */
static PtvNativeResult nr_result;
static unsigned nr_backend,nr_pending;
static PtvNativeResult native_recognized_run(uint32_t first_mode){
 if(nr_transactions>=PTV_NR_LIFE_LIMIT)return PTV_NATIVE_NO_CALL;
 NativeRuntime n={0};
 const PtvNativeIo io={&n,nr_elapsed,nr_running,nr_capture,nr_aspect,nr_prepare,
   nr_select,nr_refresh,nr_delay,nr_event};
 nr_count=nr_dropped=nr_last_t=nr_last_shape=nr_last_reason=nr_last_mode=0;
 nr_result=ptv_native_route(&recognition_plan.permit,&io,first_mode);
 nr_backend=(unsigned)n.backend;nr_pending=1;
 nr_tx[nr_transactions++]=(NrTransaction){nr_result,nr_backend,nr_count,nr_dropped};
 return nr_result;
}
/* Called only after the physical transaction, with no GE ownership.
 * If a checkpoint fails, retain and replay the initial evidence. */
static void native_recognized_report_from(unsigned first){
 for(unsigned j=first;j<nr_transactions;j++){
  const NrTransaction *t=&nr_tx[j];
  out("ROUTE NATIVE_RECOGNIZED\n");
  uint32_t a[]={t->result,t->backend,t->count,t->dropped};
  line("NATIVE_OUTCOME result backend rows omitted",a,N(a));
  uint32_t seq=j+1;line("NATIVE_TRANSACTION",&seq,1);
  for(unsigned i=0;i<t->count;i++){
   NativeRecord *e=&nr_log[j][i];uint32_t d[]={e->event,(uint32_t)e->val,(uint32_t)e->rc};
   line("NATIVE_EVENT code value rc",d,N(d));log_row(&e->r);
  }
  if(t->result==PTV_NATIVE_NO_CALL&&!(recognition_plan.permit.ops&(PTV_A_L_GE|PTV_A_M_GE)))
   out("GE_DENIED_NO_VERIFIED_SCOPE\n");
  out("NATIVE_FINISHED\n");
 }
}
static void native_recognized_report(void){native_recognized_report_from(0);}
static PtvNativeView nr_view(const Row *r){
 return (PtvNativeView){geometry_from_row(r),r->bank,r->mask,r->rec_coherent,
    r->rec_dma_agrees,r->v0,r->scaler[7],r->scaler[8],r->reg[2],r->dma[1],r->dma[2],
    r->fb,r->pending,r->stride,r->pstride,r->fmt,r->pfmt};
}
static unsigned nr_state,nr_state_pending;
static unsigned rec_route_inputs(void);
static int nr_poll(const Row *r){
 PtvNativeView v=nr_view(r);
 unsigned d=ptv_nl_observe(&nr_life,&v,now(),rec_route_inputs()&&!choice&&!nr_trace_seen&&nr_policy_ok&&
  (recognition_plan.permit.ops&(PTV_A_M_PRESET|PTV_A_M_REFRESH))==(PTV_A_M_PRESET|PTV_A_M_REFRESH));
 if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&rec_route_inputs()&&!choice&&!nr_trace_seen&&nr_policy_ok&&
    !nr_life.attempts&&!nr_life.latch&&!nr_life.inflight&&!nr_life.expired&&
    ptv_nr_family(nr_life.first_mode)==1&&now()<=PTV_NATIVE_EARLY_US&&
    (recognition_plan.permit.ops&PTV_A_M_PRESET)&&ptv_nr_shape(&v)==PTV_NR_EARLY_I)
  d=PTV_NL_READY;
 if(d!=nr_state){nr_state=d;nr_state_pending=1;}
 if(d!=PTV_NL_READY||!active_run()||!probe_retired()||!ptv_nl_begin(&nr_life,now()))return 0;
 PtvNativeResult result=native_recognized_run(nr_life.first_mode);
 ptv_nl_done(&nr_life,result,now());
 nr_state=nr_life.latch?PTV_NL_LATCHED:nr_life.expired?PTV_NL_EXPIRED:PTV_NL_WAIT;
 nr_state_pending=1;return 1;
}
static void nr_report_state(void){
 uint32_t a[]={nr_state,nr_life.attempts,nr_life.latch,nr_life.expired,nr_policy_recovered,nr_life.result};
 line("NATIVE_LIFE state attempts latch expired recovered_input result",a,N(a));
 uint32_t handoff=nr_life.ge_handoff;line("NATIVE_GE_HANDOFF",&handoff,1);
}
