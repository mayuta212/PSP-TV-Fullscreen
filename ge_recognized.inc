/* Recognized Row bridge. No hardware grant is issued here. */
#include "ge_recovery.h"
#include "driver_ge.h"
static PtvGeJournal ge_j;
static PtvGePlan ge_rec_plan;
static int driver_ge_resources_current(unsigned);
static int driver_ge_abi_current(void);
static uintptr_t driver_ge_fn(unsigned);
static PtvGeView ge_view(const Row *r){
 PtvGeView v={0};
 v.g=geometry_from_row(r);
 v.bank=r->bank;v.mask=r->mask;v.coherent=r->rec_coherent;
 v.dma_agrees=r->rec_dma_agrees;v.v0=r->v0;v.v1=r->v1;
 v.mr=r->mr;v.fr=r->fr;v.pr=r->pr;
 v.ctrl=r->reg[0];v.opposite=r->legacy;v.window=r->reg[1];v.raw=r->reg[2];
 v.fb=r->fb;v.pending=r->pending;v.stride=r->stride;v.pstride=r->pstride;
 v.fmt=r->fmt;v.pfmt=r->pfmt;v.dma=r->dma[0];v.dma_raw=r->dma[1];
 v.dma_width=r->dma[2];v.dma_stride=r->dma[3];
 memcpy(v.ext,r->scaler,sizeof(v.ext));memcpy(v.timing,r->reg+3,sizeof(v.timing));
 v.clock_checked=r->rec_clock;v.clock_enable=r->sys[0];
 /* The active bank and both controls must come from the coherent
  * recognition, not a synthetic Row filled by the legacy parser. */
 if(r->rec_reason!=PTV_REC_OK||r->rec_read_bank!=r->bank||
    ptv_active_bank(r->rec_ctrl_l,r->rec_ctrl_m)!=r->bank||
    (r->bank==PTV_BANK_MODERN?r->rec_ctrl_m:r->rec_ctrl_l)!=v.ctrl)
  v.coherent=0;
 return v;
}
static int ge_rec_candidate(const Row *r){
 PtvGeView v=ge_view(r);
 return ptv_ge_base(&v)&&ptv_ge_contract(&recognition_plan.permit,&ge_rec_plan,fw,&v);
}
/* This is admission only. Bindings, allocation, every operation gate and
 * the recovery journal must still be checked by probe/present. */
static int ge_rec_admit(const Row *before){
 PtvGeView v=ge_view(before);
 uint32_t a[]={ptv_ge_profile(&v),ptv_ge_base(&v),
  ptv_ge_contract(&recognition_plan.permit,&ge_rec_plan,fw,&v),
  ge_rec_plan.scope,ge_rec_plan.physical_bytes};
 line("GE_RECOGNIZED profile base contract scope physical_bytes",a,N(a));
 if(!a[0]||!a[1]||!a[2]||ge_j.active||
    (recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&!driver_ge_abi_current())){out("GE_RECOGNIZED_NO_SCOPE_OR_SIGNAL\n");return 0;}
 return 1;
}
