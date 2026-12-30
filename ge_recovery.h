#ifndef PSPTV_GE_RECOVERY_H
#define PSPTV_GE_RECOVERY_H
#include "ge_route.h"

/* One session's immutable base and evidence of attempted side effects.
 * A failed API call or failed readback does not erase an attempt. */
typedef struct {
 PtvGeView base;
 unsigned active,resize_attempted,resize_confirmed,alias_proven,buffers,submitted;
 unsigned width_attempted,window_attempted,restore_sent,external_seen,abi_lost;
 unsigned restore_tries,restore_failed;uint32_t restore_last_v;
 unsigned detached_count,last_detached_v,stale_count,last_stale_v,external_count,last_external_v;
 uint32_t stale_start,stale_dest,repair_stamp,repair_seq;
 unsigned repair_sent;
} PtvGeJournal;
enum { PTV_GR_WAIT,PTV_GR_NARROW,PTV_GR_RESTORE,PTV_GR_DETACHED,PTV_GR_REPAIR };
typedef struct {
 unsigned abi_current,idle,job_none,calls_none,held,vblank,running,shadow;
 uint32_t size,request,fmt,seq,stamp,now;
 unsigned request_valid,blank;
} PtvGeRecoveryState;
static inline unsigned ptv_gr_dest_bit(uint32_t d){
 return d==PTV_GE_OUT0?1u:d==PTV_GE_OUT1?2u:0;
}
static inline int ptv_gr_begin(PtvGeJournal *j,const PtvGeView *v){
 if(!j||j->active||!ptv_ge_base(v))return 0;
 memset(j,0,sizeof(*j));j->active=1;j->base=*v;return 1;
}
static inline int ptv_gr_mark_submit(PtvGeJournal *j,uint32_t d){
 unsigned bit=ptv_gr_dest_bit(d);
 if(!j||!j->active||!bit||!(j->buffers&bit)||!j->alias_proven||!j->resize_confirmed||j->abi_lost)return 0;
 j->submitted|=bit;return 1;
}
/* During a queued flip the two independently submitted output slots can
 * differ. This is evidence for WAIT only, never a geometry/API write. */
static inline int ptv_gr_owned_pair(const PtvGeJournal *j,const PtvGeView *v){
 if(!j||!j->active||!j->submitted||!ptv_ge_same_profile(v,&j->base))return 0;
 uint32_t d=ptv_ge_phys(v->dma);
 unsigned bit=ptv_gr_dest_bit(d);
 unsigned pending=ptv_gr_dest_bit(ptv_ge_phys(v->pending));
 return bit&&pending&&(j->submitted&bit)&&(j->submitted&pending)&&v->dma_agrees&&v->fmt==0&&v->pfmt==0&&
  v->raw==1&&v->dma_raw==1&&v->stride==768&&v->pstride==768&&v->dma_stride==768&&
  ptv_ge_alias_form(v->fb)&&ptv_ge_alias_form(v->pending)&&ptv_ge_alias_form(v->dma)&&
  ptv_ge_phys(v->fb)==d&&
  (v->dma_width==480||(v->dma_width==720&&j->width_attempted))&&
  (v->window==j->base.window||(!v->window&&j->window_attempted));
}
static inline int ptv_gr_owned(const PtvGeJournal *j,const PtvGeView *v){
 return ptv_gr_owned_pair(j,v)&&ptv_ge_phys(v->pending)==ptv_ge_phys(v->dma);
}
/* Continue the same submitted buffer after only the width write succeeded.
 * Reuse the original WIDEN gate with its already journaled width normalized
 * in a LOCAL copy. The actual fresh row is still checked by the commit fence. */
static inline int ptv_gr_resume_window(const PtvAccess *a,const PtvGePlan *p,uint32_t fw,
 const PtvGeJournal *j,const PtvGeView *v,const PtvGeState *s,uint32_t dest,PtvGeWrites *w){
 if(!w)return 0;
 memset(w,0,sizeof(*w));
 if(!j||!v||!j->width_attempted||j->abi_lost||j->restore_sent||j->external_seen||
    v->dma_width!=720||!v->window||v->window!=j->base.window||
    !ptv_gr_owned(j,v)||ptv_ge_phys(v->dma)!=dest)return 0;
 PtvGeView narrow=*v;
 narrow.dma_width=480;
 if(!ptv_ge_writes(a,p,fw,&narrow,&j->base,s,dest,w))return 0;
 w->width_addr=w->width_value=0;
 return 1;
}
#define PTV_GR_RESTORE_TRIES 3u
static inline int ptv_gr_retry_restore(const PtvGeJournal *j,const PtvAccess *a){
 return j&&a&&a->proof==PTV_PROOF_DRIVER_VERIFIED&&j->restore_sent&&
  j->restore_failed&&j->restore_tries<PTV_GR_RESTORE_TRIES&&!j->external_seen;
}
static inline int ptv_gr_narrow(const PtvGeJournal *j,const PtvGeView *v){
 return ptv_ge_same_profile(v,&j->base)&&v->dma_width==480&&v->window==j->base.window;
}
/* No dereference or write to external memory. These ranges are used only
 * to prove that the current display no longer refers to our upper EDRAM. */
static inline int ptv_gr_external_addr(uint32_t p,unsigned stride,unsigned fmt,unsigned h){
 if(!ptv_ge_alias_form(p)||fmt>3||(p&15)||!stride||!h||stride>768||h>503)return 0;
 uint32_t b=ptv_ge_phys(p),bytes=stride*h*(fmt==3?4u:2u);
 return (b>=0x04000000u&&bytes<=PTV_GE_LOW&&b<=PTV_GE_OUT0-bytes)||
        (b>=0x08800000u&&b<=0x0c000000u-bytes);
}
static inline int ptv_gr_detached(const PtvGeJournal *j,const PtvGeView *v){
 if(!j||!j->active||!v||!v->coherent||v->v0!=v->v1||v->mr||v->fr||v->pr||
    v->ctrl!=3||v->opposite||!ptv_required_mask(v->bank)||
    (v->mask&ptv_required_mask(v->bank))!=ptv_required_mask(v->bank)||
    !v->dma_agrees||v->fmt>3||v->pfmt>3||v->raw!=v->dma_raw||
    v->dma_raw!=(unsigned)ptv_native_hw_format(v->fmt)||ptv_ge_phys(v->fb)!=ptv_ge_phys(v->dma)||
    v->stride!=v->dma_stride)return 0;
 PtvSignal sig=ptv_signal(v->g.mode,v->g.w,v->g.h);
 if(!ptv_tv_signal(sig))return 0; /* API-only LCD is NOT proof of DMA retirement */
 if(ptv_game_signal(sig)){
  if(v->stride!=512||v->pstride!=512||v->dma_width!=480)return 0;
  if(v->g.mode==j->base.g.mode&&v->bank==j->base.bank){
   if(!ptv_gr_narrow(j,v))return 0;
  }else if(!ptv_ge_profile(v)||(v->bank==PTV_BANK_MODERN?v->window!=1:v->window>1))return 0;
 }else{
  /* A different fully observed TV menu; never infer that old geometry
   * should be restored into it. Only use it for release, never rearm. */
  if(v->g.mode==j->base.g.mode||v->stride!=768||v->pstride!=768||v->dma_width!=720)return 0;
 }
 return ptv_gr_external_addr(v->fb,v->stride,v->fmt,v->g.h)&&
        ptv_gr_external_addr(v->pending,v->pstride,v->pfmt,v->g.h)&&
        ptv_gr_external_addr(v->dma,v->dma_stride,v->fmt,v->g.h);
}
/* Before any display submission or geometry mutation, shrinking does
 * not require the API and DMA to describe the very same render surface.
 * Require the native timing and prove every reported surface is outside
 * upper EDRAM, independently, using a conservative 32-bit envelope.
 * This is retirement-only evidence; never admit, draw or claim from it. */
static inline int ptv_gr_unclaimed_detached(const PtvGeJournal *j,const PtvGeView *v){
 if(!j||!j->active||j->abi_lost||!j->resize_attempted||j->submitted||
    j->width_attempted||j->window_attempted||j->restore_sent||
    !v||!ptv_gr_narrow(j,v)||!v->clock_checked||!(v->clock_enable&0x40000u)||
    v->fmt>3||v->pfmt>3||v->raw>3||v->raw!=v->dma_raw||
    !v->stride||v->stride>768||!v->pstride||v->pstride>768||
    v->dma_stride<v->dma_width||v->dma_stride>768)return 0;
 /* Use at least the observed DMA pitch for both API surfaces, even when
  * their reported stride is temporarily smaller than the visible width. */
 unsigned pitch=v->dma_stride;
 if(pitch<v->stride)pitch=v->stride;
 if(pitch<v->pstride)pitch=v->pstride;
 return ptv_gr_external_addr(v->fb,pitch,3,v->g.h)&&
        ptv_gr_external_addr(v->pending,pitch,3,v->g.h)&&
        ptv_gr_external_addr(v->dma,pitch,3,v->g.h);
}
/* During handoff the getter may still list our pending buffer. The
 * current coherent external DMA alone can justify ceasing interception,
 * but NOT shrinking EDRAM or modifying that foreign display. */
static inline int ptv_gr_external_current(const PtvGeJournal *j,const PtvGeView *v){
 return j&&j->active&&ptv_gr_narrow(j,v)&&v->dma_agrees&&
  v->fmt<=3&&v->raw==v->dma_raw&&v->dma_raw==(unsigned)ptv_native_hw_format(v->fmt)&&
  v->stride==512&&v->dma_stride==512&&ptv_ge_phys(v->fb)==ptv_ge_phys(v->dma)&&
  ptv_gr_external_addr(v->dma,512,v->fmt,272)&&
  !ptv_ge_game_source(v->dma,512,v->fmt);
}
static inline void ptv_gr_external_sample(PtvGeJournal *j,const PtvGeView *v){
 if(j->external_seen)return;
 int external=ptv_gr_external_current(j,v)||
  (ptv_gr_detached(j,v)&&(!ptv_ge_game_source(v->dma,v->dma_stride,v->fmt)||
   v->g.mode!=j->base.g.mode||v->bank!=j->base.bank));
 if(!external){j->external_count=0;return;}
 if(!j->external_count||j->last_external_v!=v->v1){
  j->last_external_v=v->v1;
  if(++j->external_count>=2)j->external_seen=1;
 }
}
static inline unsigned ptv_gr_detach_sample(PtvGeJournal *j,const PtvGeView *v,int vb){
 if(!vb||!ptv_gr_detached(j,v)){j->detached_count=0;return 0;}
 if(!j->detached_count||j->last_detached_v!=v->v1){
  if(j->detached_count<2)j->detached_count++;
  j->last_detached_v=v->v1;
 }
 /* A non-game surface or different mode establishes a real handoff.
  * This is not tied to any single physical address. */
 ptv_gr_external_sample(j,v);
 return j->detached_count>=2;
}
static inline int ptv_gr_scope(const PtvAccess *a,const PtvGePlan *p,uint32_t fw,
 const PtvGeJournal *j,const PtvGeView *v,const PtvGeRecoveryState *s,unsigned op){
 if(!j||!j->active||j->abi_lost||!s||!s->abi_current||!s->job_none||!s->calls_none||
    !s->vblank||s->size!=PTV_GE_HIGH||!j->resize_attempted||
    !ptv_ge_contract(a,p,fw,&j->base)||!ptv_gr_owned(j,v))return 0;
 PtvAccessState as={v->bank,v->coherent,ptv_signal(v->g.mode,v->g.w,v->g.h),
  v->g.mode,1,1,1,1,op==PTV_A_M_HOME_REPAIR};
 return ptv_access_can_operate(a,op,&as);
}
/* Queue a sync=1 return only. No register write and no EDRAM retirement.
 * A missed blank after the first SetFrameBuf must not strand the title.
 * Do not accept a menu, a mixed DMA/API sample or an unsent foreign frame. */
static inline int ptv_gr_queue_return(const PtvAccess *a,const PtvGePlan *p,uint32_t fw,
 const PtvGeJournal *j,const PtvGeView *v,const PtvGeRecoveryState *s){
 if(!a||!p||!j||!v||!s||a->proof!=PTV_PROOF_DRIVER_VERIFIED||
    !s->held||!s->job_none||!s->calls_none||!s->abi_current||!s->running||
    s->blank||!s->request_valid||!ptv_ge_game_source(s->request,512,s->fmt)||
    !j->active||j->abi_lost||j->external_seen||j->external_count||j->restore_sent||
    j->width_attempted||j->window_attempted||!j->resize_confirmed||!j->alias_proven||
    s->size!=PTV_GE_HIGH||!ptv_gr_owned(j,v)||!ptv_gr_narrow(j,v)||
    !ptv_ge_contract(a,p,fw,&j->base))return 0;
 unsigned op=v->bank==PTV_BANK_MODERN?PTV_A_M_RESTORE:PTV_A_L_RESTORE;
 PtvAccessState as={v->bank,v->coherent,ptv_signal(v->g.mode,v->g.w,v->g.h),
  v->g.mode,1,1,1,1,0};
 return ptv_access_can_operate(a,op,&as);
}
static inline unsigned ptv_gr_action(const PtvAccess *a,const PtvGePlan *p,uint32_t fw,
 PtvGeJournal *j,const PtvGeView *v,const PtvGeRecoveryState *s){
 if(!j||!j->active||!s||!v)return PTV_GR_WAIT;
 if(!s->abi_current){j->abi_lost=1;return PTV_GR_WAIT;}
 if(j->abi_lost||!s->job_none||!s->calls_none)return PTV_GR_WAIT;
 ptv_gr_external_sample(j,v);
 if(ptv_gr_detach_sample(j,v,s->vblank))return PTV_GR_DETACHED;
 unsigned op=j->base.bank==PTV_BANK_MODERN?PTV_A_M_RESTORE:PTV_A_L_RESTORE;
 if(!ptv_gr_scope(a,p,fw,j,v,s,op)){j->stale_count=0;return PTV_GR_WAIT;}
 if(!ptv_gr_narrow(j,v)){
  j->stale_count=0;return PTV_GR_NARROW;
 }
 if(s->held&&!j->external_seen&&
    (!j->restore_sent||(ptv_gr_retry_restore(j,a)&&v->v1!=j->restore_last_v))&&
    (s->blank||(s->request_valid&&ptv_ge_stream_source(s->request,512,s->fmt))))
  return PTV_GR_RESTORE;
 /* A stale output can only be repaired after separately observed external
  * ownership, an exact narrow submitted buffer, and fresh successful game
  * pass-through. Do not infer from silence, a title ID, or a timer alone. */
 if(!s->running||s->held||!s->shadow||!j->external_seen||!s->request_valid||
    !s->seq||s->blank||!ptv_ge_game_source(s->request,512,s->fmt)||
    s->now-s->stamp>=120000u||
    (j->repair_sent&&(s->seq==j->repair_seq||s->now-j->repair_stamp<500000u))||
    !ptv_gr_scope(a,p,fw,j,v,s,PTV_A_M_HOME_REPAIR)){
  j->stale_count=0;return PTV_GR_WAIT;
 }
 uint32_t d=ptv_ge_phys(v->dma);
 if(!j->stale_count||j->stale_dest!=d){
  j->stale_count=1;j->stale_start=s->now;j->last_stale_v=v->v1;j->stale_dest=d;
 }else if(j->last_stale_v!=v->v1){
  if(j->stale_count<8)j->stale_count++;
  j->last_stale_v=v->v1;
 }
 return j->stale_count>=8&&s->now-j->stale_start>=110000u?PTV_GR_REPAIR:PTV_GR_WAIT;
}
static inline int ptv_gr_restore_writes(const PtvAccess *a,const PtvGePlan *p,uint32_t fw,
 const PtvGeJournal *j,const PtvGeView *v,const PtvGeRecoveryState *s,PtvGeWrites *w){
 if(!w)return 0;
 memset(w,0,sizeof(*w));
 if(!j||!ptv_gr_scope(a,p,fw,j,v,s,j->base.bank==PTV_BANK_MODERN?PTV_A_M_RESTORE:PTV_A_L_RESTORE)||
    ptv_gr_narrow(j,v))return 0;
 /* Only restore a field our journal proves was attempted. Never write
  * to a foreign scanout or restore a register that is already native. */
 if(v->dma_width!=480&&j->width_attempted){w->width_addr=0xbc800108u;w->width_value=480;}
 if(v->window!=j->base.window&&j->window_attempted){
  w->window_addr=j->base.bank==PTV_BANK_MODERN?0xbe140104u:0xbe140004u;
  w->window_value=j->base.window;
 }
 return !!(w->width_addr||w->window_addr);
}
/* A verified release may retain allocation/hooks for a clean rearm.
 * It may not reuse a previous submission/partial write or HOME proof. */
static inline int ptv_gr_rearm(PtvGeJournal *j,const PtvGeView *v,unsigned fresh_proofs){
 if(!j||!j->active||j->abi_lost||j->detached_count<2||fresh_proofs<3||!ptv_ge_base(v)||
    !ptv_ge_same_profile(v,&j->base))return 0;
 j->submitted=j->width_attempted=j->window_attempted=j->restore_sent=j->external_seen=0;
 j->detached_count=j->stale_count=j->repair_sent=j->external_count=0;
 j->restore_tries=j->restore_failed=j->restore_last_v=0;
 return 1;
}
#endif
