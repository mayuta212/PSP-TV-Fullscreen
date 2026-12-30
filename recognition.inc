/* Stage04 bridge. The worker's new evidence collector will activate this
 * path, after establishing a proof-specific read plan. Until then the
 * baseline worker remains isolated for existing regression tests. */
#include "recognition.h"
static PtvRecPlan recognition_plan;
static int driver_read_current(void);
static int driver_native_address(unsigned,uintptr_t);
static uintptr_t driver_native_binding(unsigned);
static void read_api_observation(void *ctx,PtvRecApi *a){
 int m=-1,w=0,h=0,s=0,f=-1;void *fb=0;(void)ctx;
 a->v0=sceDisplayGetVcount();
 a->mr=sceDisplayGetMode(&m,&w,&h);a->mode=m;a->w=w;a->h=h;
 a->fr=sceDisplayGetFrameBuf(&fb,&s,&f,0);a->fb=(uint32_t)(uintptr_t)fb;a->stride=s;a->fmt=f;
 fb=0;s=0;f=-1;
 a->pr=sceDisplayGetFrameBuf(&fb,&s,&f,1);a->pending=(uint32_t)(uintptr_t)fb;a->pstride=s;a->pfmt=f;
 a->v1=sceDisplayGetVcount();
}
static uint32_t recognition_vcount(void *ctx){(void)ctx;return sceDisplayGetVcount();}
static int recognition_mmio(void *ctx,uint32_t a,uint32_t *v){
 (void)ctx;
 /* No exception recovery on PSP. This callback must only receive addresses
  * that the previously established proof permits in the current signal. */
 *v=MM(a);return 1;
}
/* The short VBlank operation path has already validated the resident
 * driver immediately before waiting for an edge. The ordinary observer
 * continues to check identity on both sides of every observation. */
static void sample_recognized_impl(Row *r,unsigned anchored){
 PtvRecognition o;
 const PtvRecIo io={0,read_api_observation,recognition_vcount,recognition_mmio};
 memset(r,0,sizeof(*r));r->t=now();
 int driver=recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED;
 ptv_recognize(driver&&!anchored&&!driver_read_current()?NULL:&recognition_plan,&io,&o);
 if(driver&&!anchored&&o.coherent&&!driver_read_current())ptv_recognize(NULL,&io,&o);
 r->v0=o.api.v0;r->v1=o.api.v1;
 r->mr=o.api.mr;r->mode=o.api.mode;r->w=o.api.w;r->h=o.api.h;
 r->fr=o.api.fr;r->fb=o.api.fb;r->stride=o.api.stride;r->fmt=o.api.fmt;
 r->pr=o.api.pr;r->pending=o.api.pending;r->pstride=o.api.pstride;r->pfmt=o.api.pfmt;
 r->bank=o.active_bank;r->mask=o.valid_mask;
 r->legacy=o.read_bank==PTV_BANK_LEGACY?o.ctrl_m:o.ctrl_l;
 memcpy(r->reg,o.basic,sizeof(r->reg));memcpy(r->scaler,o.ext,sizeof(r->scaler));
 memcpy(r->sys,o.sys,sizeof(r->sys));memcpy(r->dma,o.dma,sizeof(r->dma));
 r->rec_reason=o.reason;r->rec_candidate=o.candidate_bank;r->rec_read_bank=o.read_bank;r->rec_observed=o.observed_mask;
 r->rec_regions=o.observed_regions;r->rec_ctrl_l=o.ctrl_l;r->rec_ctrl_m=o.ctrl_m;
 r->rec_coherent=o.coherent;r->rec_clock=o.clock_checked;r->rec_dma_agrees=o.dma_agrees;
 r->rec_basic_words=o.basic_words;r->rec_ext_words=o.ext_words;r->rec_dma_words=o.dma_words;r->rec_bus=o.bus;
}
static void sample_recognized(Row *r){sample_recognized_impl(r,0);}
