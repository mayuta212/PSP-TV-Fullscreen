#ifndef PSPTV_AUTONOMY_H
#define PSPTV_AUTONOMY_H
#include <stdint.h>
#include <string.h>
#include "native_policy.h"

/* Stage01: pure scheduler, NOT a hardware permission issuer.
 * Integrate only after capability evidence and ownership adapters are tested.
 * All capabilities are externally verified; their scopes, actual timing,
 * coherence and ABI must be rechecked at the operation boundary.
 * Disk log availability is not an observation/worker kill switch.
 * Never derive a hardware grant or baseline reset from a signal epoch. */
enum { PTV_AUTO, PTV_NATIVE_ONLY, PTV_GE_ONLY, PTV_OBSERVE_ONLY };
enum {
 PTV_AUTO_WAIT, PTV_AUTO_OBSERVE, PTV_AUTO_RECHECK_INPUTS,
 PTV_AUTO_DISCOVER, PTV_AUTO_NATIVE_TRY, PTV_AUTO_GE_TRY,
 PTV_AUTO_MONITOR, PTV_AUTO_RETIRE, PTV_AUTO_STOP
};
enum {
 PTV_AD_NO_CONTEXT, PTV_AD_INPUTS, PTV_AD_TRACE, PTV_AD_UNSTABLE,
 PTV_AD_DISCOVERY, PTV_AD_NATIVE_LATCH, PTV_AD_SCALED, PTV_AD_WAIT_RESULT,
 PTV_AD_OWNED, PTV_AD_CLEANUP, PTV_AD_STOP, PTV_AD_NATIVE_READY,
 PTV_AD_GE_READY, PTV_AD_COOLDOWN, PTV_AD_NO_ROUTE, PTV_AD_GE_EVIDENCE
};
enum { PTV_AF_NONE, PTV_AF_NATIVE, PTV_AF_GE };
#define PTV_AUTO_NATIVE_LIMIT 2u
#define PTV_AUTO_GE_MAX_WAIT_US 8000000u
enum {PTV_GE_BLOCK_NONE,PTV_GE_BLOCK_ALIAS,PTV_GE_BLOCK_RESTORE};
#define PTV_AUTO_NATIVE_RETRY_US 1000000u
#define PTV_AUTO_INPUT_RETRY_US 1000000u
#define PTV_AUTO_DISCOVERY_US 2000000u
#define PTV_AUTO_LOG_RETRY_US 5000000u
typedef struct {
 uint32_t now,signal_epoch,capability_epoch;
 unsigned running,observer_ok,discover_ok,game_context;
 unsigned inputs_valid,trace_only,policy;
 /* Epoch changes must represent confirmed stable signal / material evidence,
  * not frame flips, clock time or model ID. */
 unsigned coherent,epoch_valid,scaled;
 unsigned native_grant,native_ready,ge_grant,ge_ready;
 /* Explicit existing resource journal / current profile validity. */
 unsigned retired,live_owner,owner_valid;
 unsigned log_available;
} PtvAutoInput;
typedef struct {
 uint32_t signal_epoch,capability_epoch;
 uint32_t last_native,last_ge,last_inputs,last_discovery,last_log,ge_wait;
 unsigned epoch_known,native_attempts,ge_attempts;
 unsigned native_timed,ge_timed,inputs_timed,discovery_timed,log_timed;
 /* Latch installed before dispatch; no-call can clear it, invocation or
  * already-scaled observation cannot. No timeout clears a native latch. */
 unsigned native_latch,native_no_call,ge_cleanup,ge_block;
 uint32_t ge_block_cap;
 unsigned inflight;
} PtvAutonomy;
typedef struct {unsigned action,reason,log_retry;uint32_t pause_us;} PtvAutoDecision;
static inline void ptv_auto_init(PtvAutonomy *s){memset(s,0,sizeof(*s));}
static inline int ptv_auto_due(unsigned valid,uint32_t last,uint32_t now,uint32_t period){
 return !valid||(uint32_t)(now-last)>=period;
}
static inline PtvAutoDecision ptv_auto_dec(unsigned action,unsigned reason,uint32_t pause){
 PtvAutoDecision d={action,reason,0,pause};return d;
}
/* Completion is a separate acknowledgement; dispatch alone cannot prove
 * one successful operation, one safe restore, or one active framebuffer. */
static inline int ptv_auto_native_done(PtvAutonomy *s,PtvNativeResult r,uint32_t now){
 if(s->inflight!=PTV_AF_NATIVE)return 0;
 s->inflight=PTV_AF_NONE;s->last_native=now;s->native_timed=1;
 s->native_no_call=r==PTV_NATIVE_NO_CALL;
 s->native_latch=r!=PTV_NATIVE_NO_CALL;
 return 1;
}
static inline int ptv_auto_ge_done(PtvAutonomy *s,unsigned retired,unsigned quick,uint32_t now){
 if(s->inflight!=PTV_AF_GE)return 0;
 s->inflight=PTV_AF_NONE;s->ge_cleanup=!retired;s->last_ge=now;s->ge_timed=1;
 /* quick is an independently confirmed visible session with full restore
  * and retired resources. Never reduce in-session proof sequence. */
 if(retired&&quick){s->ge_wait=100000u;s->ge_attempts=0;}
 else {
  uint32_t prior=s->ge_wait;
  s->ge_wait=prior>=PTV_AUTO_GE_MAX_WAIT_US/2?PTV_AUTO_GE_MAX_WAIT_US:prior>=250000u?prior*2u:250000u;
 }
 return 1;
}
/* A measured physical alias is negative capability evidence, not a
 * retry timeout. A failed marker restoration cannot be retried in this
 * worker lifetime. Ordinary acquisition, queue and allocation failures
 * do not call this function. */
static inline void ptv_auto_ge_block(PtvAutonomy *s,unsigned reason,uint32_t cap){
 if(s->inflight!=PTV_AF_GE||!reason||s->ge_block==PTV_GE_BLOCK_RESTORE)return;
 s->ge_block=reason;s->ge_block_cap=cap;
}
/* Reservation aborted BEFORE probe/any hardware operation. Audit or a
 * stale sample must not consume an actual attempt or enable another route. */
static inline int ptv_auto_ge_cancel(PtvAutonomy *s,unsigned retired,uint32_t now){
 if(s->inflight!=PTV_AF_GE||!retired||!s->ge_attempts)return 0;
 s->inflight=PTV_AF_NONE;s->ge_cleanup=0;s->ge_attempts--;
 s->last_ge=now;s->ge_timed=1;
 if(s->ge_wait<250000u)s->ge_wait=250000u;
 return 1;
}
static inline int ptv_auto_retired(PtvAutonomy *s,unsigned retired,uint32_t now){
 if(s->inflight||!retired)return 0;
 s->ge_cleanup=0;s->last_ge=now;s->ge_timed=1;
 if(s->ge_wait<250000u)s->ge_wait=250000u;
 return 1;
}
/* Reserved for a future independently validated reset contract.
 * A mode change, narrow geometry, time elapsed, or a model match is NOT
 * sufficient. No real producer for this event is being added in STEP01. */
static inline int ptv_auto_baseline_verified(PtvAutonomy *s,unsigned retired,unsigned independent_proof){
 if(!retired||!independent_proof||s->inflight||s->ge_cleanup)return 0;
 s->native_latch=s->native_no_call=s->native_attempts=0;
 return 1;
}
static inline PtvAutoDecision ptv_auto_next(PtvAutonomy *s,const PtvAutoInput *i){
 PtvAutoDecision d;
 if(s->inflight)return ptv_auto_dec(PTV_AUTO_WAIT,PTV_AD_WAIT_RESULT,50000u);
 if(s->ge_cleanup||!i->retired||i->live_owner){
  /* A live, still-valid owner may continue its existing session. Any
   * invalidation asks for proven retirement, not a forced overwrite/free. */
  if(!s->ge_cleanup&&!i->retired&&i->live_owner&&i->owner_valid&&i->running&&
     i->observer_ok&&i->game_context&&i->inputs_valid&&!i->trace_only&&
     (i->policy==PTV_AUTO||i->policy==PTV_GE_ONLY)&&i->ge_grant)
   return ptv_auto_dec(PTV_AUTO_MONITOR,PTV_AD_OWNED,16000u);
  s->ge_cleanup=1;
  return ptv_auto_dec(PTV_AUTO_RETIRE,PTV_AD_CLEANUP,50000u);
 }
 if(!i->running)return ptv_auto_dec(PTV_AUTO_STOP,PTV_AD_STOP,0);
 if(!i->observer_ok)return ptv_auto_dec(PTV_AUTO_WAIT,PTV_AD_NO_CONTEXT,500000u);
 /* Logging recovery is independent and only attempted when retired.
  * The caller may buffer/drop diagnostics with a bounded ring. */
 unsigned retry_log=!i->log_available&&ptv_auto_due(s->log_timed,s->last_log,i->now,PTV_AUTO_LOG_RETRY_US);
 if(i->coherent&&i->epoch_valid&&(!s->epoch_known||
    s->signal_epoch!=i->signal_epoch||s->capability_epoch!=i->capability_epoch)){
  s->epoch_known=1;s->signal_epoch=i->signal_epoch;s->capability_epoch=i->capability_epoch;
  s->native_attempts=s->ge_attempts=s->native_no_call=0;
  if(s->ge_block==PTV_GE_BLOCK_ALIAS&&i->capability_epoch!=s->ge_block_cap)s->ge_block=PTV_GE_BLOCK_NONE;
  /* Material change warrants a prompt fresh attempt, not a fresh grant.
   * Preserve the last dispatch time and Native latch. */
  if(s->ge_wait>1000000u)s->ge_wait=1000000u;
 }
 if(i->scaled&&i->coherent&&i->epoch_valid)s->native_latch=1;
 if(!i->game_context)d=ptv_auto_dec(PTV_AUTO_OBSERVE,PTV_AD_NO_CONTEXT,250000u);
 else if(i->trace_only||i->policy==PTV_OBSERVE_ONLY)d=ptv_auto_dec(PTV_AUTO_OBSERVE,PTV_AD_TRACE,250000u);
 else if(!i->inputs_valid||i->policy>PTV_OBSERVE_ONLY){
  if(ptv_auto_due(s->inputs_timed,s->last_inputs,i->now,PTV_AUTO_INPUT_RETRY_US)){
   s->inputs_timed=1;s->last_inputs=i->now;d=ptv_auto_dec(PTV_AUTO_RECHECK_INPUTS,PTV_AD_INPUTS,250000u);
  }else d=ptv_auto_dec(PTV_AUTO_OBSERVE,PTV_AD_INPUTS,250000u);
 }else if(s->native_latch)d=ptv_auto_dec(PTV_AUTO_MONITOR,i->scaled?PTV_AD_SCALED:PTV_AD_NATIVE_LATCH,100000u);
 else if(!i->coherent||!i->epoch_valid){
  /* Candidate export lookup may be independent of a coherent TV snapshot.
   * It is still separately allowed and is NEVER a hardware read or grant. */
  unsigned missing=(i->policy!=PTV_GE_ONLY&&!i->native_grant)||
                   (i->policy!=PTV_NATIVE_ONLY&&!i->ge_grant);
  if(missing&&i->discover_ok&&ptv_auto_due(s->discovery_timed,s->last_discovery,i->now,PTV_AUTO_DISCOVERY_US)){
   s->discovery_timed=1;s->last_discovery=i->now;d=ptv_auto_dec(PTV_AUTO_DISCOVER,PTV_AD_DISCOVERY,250000u);
  }else d=ptv_auto_dec(PTV_AUTO_OBSERVE,PTV_AD_UNSTABLE,50000u);
 }
 else{
  unsigned n_allowed=i->policy==PTV_AUTO||i->policy==PTV_NATIVE_ONLY;
  unsigned g_allowed=i->policy==PTV_AUTO||i->policy==PTV_GE_ONLY;
  unsigned n=n_allowed&&i->native_grant&&i->native_ready&&s->native_attempts<PTV_AUTO_NATIVE_LIMIT&&
    ptv_auto_due(s->native_timed,s->last_native,i->now,PTV_AUTO_NATIVE_RETRY_US);
  unsigned g=g_allowed&&i->ge_grant&&i->ge_ready&&!s->ge_block&&
    ptv_auto_due(s->ge_timed,s->last_ge,i->now,s->ge_wait);
  if(n&&(!g||!s->native_no_call)){
   s->native_attempts++;s->inflight=PTV_AF_NATIVE;s->native_latch=1;
   d=ptv_auto_dec(PTV_AUTO_NATIVE_TRY,PTV_AD_NATIVE_READY,0);
  }else if(g){
   if(s->ge_attempts<0xffffffffu)s->ge_attempts++;
   s->inflight=PTV_AF_GE;s->ge_cleanup=1;
   d=ptv_auto_dec(PTV_AUTO_GE_TRY,PTV_AD_GE_READY,0);
  }else if(i->discover_ok&&((n_allowed&&!i->native_grant)||(g_allowed&&!i->ge_grant))&&
     ptv_auto_due(s->discovery_timed,s->last_discovery,i->now,PTV_AUTO_DISCOVERY_US)){
   s->discovery_timed=1;s->last_discovery=i->now;
   d=ptv_auto_dec(PTV_AUTO_DISCOVER,PTV_AD_DISCOVERY,250000u);
  }else d=ptv_auto_dec(PTV_AUTO_OBSERVE,
    g_allowed&&s->ge_block?PTV_AD_GE_EVIDENCE:
    (n_allowed&&i->native_grant&&i->native_ready)||(g_allowed&&i->ge_grant&&i->ge_ready)?
    PTV_AD_COOLDOWN:PTV_AD_NO_ROUTE,100000u);
 }
 /* Never add blocking storage to an operation dispatch (especially early I). */
 if(d.action!=PTV_AUTO_NATIVE_TRY&&d.action!=PTV_AUTO_GE_TRY&&retry_log){
  d.log_retry=1;s->log_timed=1;s->last_log=i->now;
 }
 return d;
}
#endif
