#ifndef PSPTV_NATIVE_LIFETIME_H
#define PSPTV_NATIVE_LIFETIME_H
#include "native_route.h"
#include <string.h>
/* Startup age never rebased. No retry after a possible invocation, including
 * a successful result, error, or already-scaled observation. */
#define PTV_NR_LIFE_LIMIT 2u
#define PTV_NR_RETRY_GAP 1000000u
#define PTV_NR_RETRY_ROOM 3000000u
enum { PTV_NL_WAIT,PTV_NL_READY,PTV_NL_LATCHED,PTV_NL_EXPIRED,PTV_NL_DENIED };
typedef struct {
 uint32_t first_mode,last_done,stable_at,last_vcount,fmt;
 unsigned attempts,inflight,latch,expired,stable,shape,ge_handoff;
 PtvNativeResult result;
} PtvNativeLife;
static inline void ptv_nl_init(PtvNativeLife *s,uint32_t mode){
 memset(s,0,sizeof(*s));s->first_mode=mode;
}
static inline void ptv_nl_age(PtvNativeLife *s,uint32_t age){
 if(age>=PTV_NATIVE_STARTUP_US)s->expired=1;
}
/* Route preference only: 0 wait/observe, 1 explicit GE, 2 Auto fallback.
 * No-call includes a Native opportunity that expired before any dispatch.
 * An invoked route never retries Native. GE may independently acquire
 * a freshly verified unscaled baseline, not an uncertain altered state. */
static inline int ptv_nl_handoff(PtvNativeLife *s,uint32_t age,unsigned stable_ge_base){
 if(!s->latch||s->inflight||!stable_ge_base||age-s->last_done<1000000u)return 0;
 s->ge_handoff=1;
 return 1;
}
static inline unsigned ptv_nl_ge_request(const PtvNativeLife *s,uint32_t age,
 unsigned inputs,unsigned filter,unsigned trace,unsigned game){
 if(!inputs||trace||!game||filter>3||s->inflight)return 0;
 if(s->latch)return s->ge_handoff?(filter?1u:2u):0u;
 if(s->attempts&&s->result!=PTV_NATIVE_NO_CALL)return 0;
 if(filter)return 1;
 if(s->expired||s->attempts>=PTV_NR_LIFE_LIMIT)return 2;
 if(ptv_nr_family(s->first_mode)==1)
  return s->attempts||age>PTV_NATIVE_EARLY_US?2:0;
 return age>=PTV_NATIVE_STARTUP_US-PTV_NR_RETRY_ROOM?2:0;
}
static inline int ptv_nl_begin(PtvNativeLife *s,uint32_t age){
 ptv_nl_age(s,age);
 if(s->expired||s->latch||s->inflight||s->attempts>=PTV_NR_LIFE_LIMIT)return 0;
 s->attempts++;s->inflight=1;s->stable=0;return 1;
}
static inline void ptv_nl_done(PtvNativeLife *s,PtvNativeResult r,uint32_t age){
 if(!s->inflight)return;
 s->result=r;s->last_done=age;s->inflight=0;
 if(r!=PTV_NATIVE_NO_CALL)s->latch=1;
 ptv_nl_age(s,age);
}
static inline unsigned ptv_nl_observe(PtvNativeLife *s,const PtvNativeView *v,uint32_t age,unsigned allowed){
 ptv_nl_age(s,age);
 unsigned shape=ptv_nr_shape(v);
 if(shape==PTV_NR_SCALED_I||shape==PTV_NR_SCALED_P)s->latch=1;
 if(s->latch||s->inflight)return PTV_NL_LATCHED;
 if(s->expired||age>=PTV_NATIVE_STARTUP_US-PTV_NR_RETRY_ROOM)return PTV_NL_EXPIRED;
 if(!allowed||ptv_nr_family(s->first_mode)!=2||s->attempts>=PTV_NR_LIFE_LIMIT){
  s->stable=0;return PTV_NL_DENIED;
 }
 /* Only startup progressive can be reconsidered. A frame flip is not
  * new permission. Require separated, coherent base observations. */
 if(shape!=PTV_NR_BASE_P){s->stable=0;return PTV_NL_WAIT;}
 if(!s->stable||s->shape!=shape||s->fmt!=v->fmt){
  s->stable=1;s->stable_at=age;s->last_vcount=v->vcount;s->fmt=v->fmt;s->shape=shape;
 }else if(s->last_vcount!=v->vcount){
  if(s->stable<2)s->stable++;
  s->last_vcount=v->vcount;
 }
 return s->stable>=2&&age-s->stable_at>=PTV_NATIVE_STABLE_US&&
        (!s->attempts||age-s->last_done>=PTV_NR_RETRY_GAP)?PTV_NL_READY:PTV_NL_WAIT;
}
#endif
