#ifndef PSPTV_RECOGNITION_H
#define PSPTV_RECOGNITION_H
#include <stdint.h>
#include <string.h>
#include "access_policy.h"

/* Capture from verified API callbacks. A successful API call is not a grant
 * to read MMIO. Exact API mode bits avoid promoting one measured menu/game
 * signal to unrelated variants. No wait, write or logging in this module. */
enum {
 PTV_MODE_D1=1u, PTV_MODE_1D1=2u, PTV_MODE_D2=4u, PTV_MODE_1D2=8u,
 PTV_MODE_6D1=16u, PTV_MODE_2D2=32u
};
enum {
 PTV_REC_OK, PTV_REC_API, PTV_REC_MODE, PTV_REC_SCOPE,
 PTV_REC_CLOCK, PTV_REC_BANK, PTV_REC_LOCK,
 PTV_REC_TIMING, PTV_REC_READ, PTV_REC_SPLIT
};
typedef struct {
 uint32_t v0,v1,mr,mode,w,h,fr,fb,stride,fmt,pr,pending,pstride,pfmt;
} PtvRecApi;
typedef struct {
 PtvAccess permit;
 unsigned read_modes;       /* modes independently covered by this proof */
 unsigned clock_modes;      /* only if register AND mode are verified */
 unsigned clock_select_modes;
 unsigned locked_bank;      /* 0: discover; otherwise do not switch */
 unsigned diag_ext,diag_dma; /* individual observed load refs; NEVER operation scope */
} PtvRecPlan;
typedef struct {
 void *ctx;
 void (*api)(void *,PtvRecApi *);
 uint32_t (*vcount)(void *);
 int (*read32)(void *,uint32_t,uint32_t *);
} PtvRecIo;
#define PTV_REC_BASIC_COUNT 16u
#define PTV_REC_EXT_COUNT 9u
static const uint32_t ptv_rec_basic_offsets[PTV_REC_BASIC_COUNT]={
 0,4,8,0x10,0x14,0x18,0x1c,0x20,0x24,0x28,0x2c,0x40,0x44,0x48,0x4c,0x50
};
static const uint32_t ptv_rec_ext_offsets[PTV_REC_EXT_COUNT]={
 0x180,0x184,0x188,0x18c,0x190,0x194,0x198,0x1a0,0x1b0
};
typedef struct {
 PtvRecApi api;
 unsigned reason,mode_bit,candidate_bank,read_bank,active_bank,observed_mask,valid_mask;
 unsigned observed_regions,coherent,clock_checked,dma_agrees;
 uint32_t ctrl_l,ctrl_m,basic[PTV_REC_BASIC_COUNT],ext[PTV_REC_EXT_COUNT],sys[2],dma[4];
 uint32_t basic_words,ext_words,dma_words,bus;
} PtvRecognition;
static inline unsigned ptv_rec_mode(const PtvRecApi *a){
 if(a->mr||!ptv_tv_signal(ptv_signal(a->mode,a->w,a->h)))return 0;
 switch(a->mode){
 case 0xd1:return PTV_MODE_D1;case 0x1d1:return PTV_MODE_1D1;
 case 0xd2:return PTV_MODE_D2;case 0x1d2:return PTV_MODE_1D2;
 case 0x6d1:return PTV_MODE_6D1;case 0x2d2:return PTV_MODE_2D2;
 }
 return 0;
}
static inline int ptv_rec_api_ok(const PtvRecApi *a){
 return !a->mr&&!a->fr&&!a->pr&&a->v0==a->v1;
}
static inline int ptv_rec_api_same(const PtvRecApi *a,const PtvRecApi *b){
 return ptv_rec_api_ok(a)&&ptv_rec_api_ok(b)&&a->v0==b->v0&&
 a->mode==b->mode&&a->w==b->w&&a->h==b->h&&
 a->fb==b->fb&&a->stride==b->stride&&a->fmt==b->fmt&&
 a->pending==b->pending&&a->pstride==b->pstride&&a->pfmt==b->pfmt;
}
static inline int ptv_rec_read(const PtvRecPlan *p,const PtvRecIo *io,
                                uint32_t address,uint32_t *v){
 return ptv_access_can_read(&p->permit,address)&&io->read32(io->ctx,address,v);
}
static inline int ptv_rec_frame(const PtvRecIo *io,const PtvRecognition *r){
 return io->vcount(io->ctx)==r->api.v0;
}
/* Timing is a prerequisite to the DMA observation, not a Native or GE
 * geometry match. In particular the already-scaled state remains readable. */
static inline int ptv_rec_timing(const PtvRecognition *r){
 const uint32_t x=r->basic[6],y=r->basic[10];
 if(r->read_bank==PTV_BANK_MODERN){if(x!=720)return 0;}
 else if(r->read_bank==PTV_BANK_LEGACY){if(x!=2160&&x!=2040)return 0;}
 else return 0;
 switch(r->mode_bit){
 case PTV_MODE_D1:case PTV_MODE_1D1:return y==503;
 case PTV_MODE_D2:case PTV_MODE_1D2:case PTV_MODE_2D2:return y==480;
 case PTV_MODE_6D1:return y==479||y==480;
 }
 return 0;
}
static inline uint32_t ptv_rec_phys(uint32_t p){return p&0x1fffffffu;}
/* A snapshot is usable only if all fences remained stable. No failed/split
 * group can create a full Row mask. Device access safety is a precondition,
 * not a consequence of this temporal consistency check. */
static inline void ptv_recognize(const PtvRecPlan *p,const PtvRecIo *io,PtvRecognition *r){
 uint32_t base,l2,m2,clock2,bus=0;
 unsigned i;
 PtvRecApi end={0};
 memset(r,0,sizeof(*r));r->reason=PTV_REC_API;
 if(!io||!io->api)return;
 io->api(io->ctx,&r->api);
 if(!ptv_rec_api_ok(&r->api))return;
 r->mode_bit=ptv_rec_mode(&r->api);
 if(!r->mode_bit){r->reason=PTV_REC_MODE;return;}
 if(!p||!io->read32||!io->vcount||
    (p->permit.proof!=PTV_PROOF_LOCAL_REPLAY&&p->permit.proof!=PTV_PROOF_DRIVER_VERIFIED)||
    (p->clock_select_modes&~p->clock_modes)||(p->clock_modes&~p->read_modes)||
    !(p->read_modes&r->mode_bit)||
    (p->permit.reads&PTV_R_CONTROLS)!=PTV_R_CONTROLS){
  r->reason=PTV_REC_SCOPE;return;
 }
#define REC_FENCE() do{if(!ptv_rec_frame(io,r)){r->reason=PTV_REC_SPLIT;return;}}while(0)
#define REC_READ(addr,ptr) do{if(!ptv_rec_read(p,io,(addr),(ptr))){r->reason=PTV_REC_READ;return;}}while(0)
 REC_FENCE();
 if(p->clock_modes&r->mode_bit){
  if(!ptv_access_can_read(&p->permit,0xbc100058u)||
     ((p->clock_select_modes&r->mode_bit)&&!ptv_access_can_read(&p->permit,0xbc100060u))){
   r->reason=PTV_REC_SCOPE;return;
  }
  REC_READ(0xbc100058u,&r->sys[0]);r->clock_checked=1;
  r->observed_regions|=PTV_R_CLOCK_ENABLE;
  if(!(r->sys[0]&0x00040000u)){r->reason=PTV_REC_CLOCK;return;}
  if(p->clock_select_modes&r->mode_bit){
   REC_READ(0xbc100060u,&r->sys[1]);r->observed_regions|=PTV_R_CLOCK_SELECT;
   r->observed_mask|=PTV_READ_SYS;
  }
 }
 /* Driver-backed observations must independently check both clocks
  * before reading the powered LCDC and DMA blocks. */
 if(p->permit.proof==PTV_PROOF_DRIVER_VERIFIED){
  if(!(p->clock_modes&r->mode_bit)||!ptv_access_can_read(&p->permit,0xbc100050u)){
   r->reason=PTV_REC_SCOPE;return;
  }
  REC_READ(0xbc100050u,&bus);r->bus=bus;
  if(!(bus&(1u<<4))){r->reason=PTV_REC_CLOCK;return;}
  r->observed_regions|=PTV_R_DMA_CLOCK;
 }
 /* No speculative alternate body reads. Only the individually permitted
  * controls, then the one active and permitted bank. */
 REC_FENCE();
 REC_READ(0xbe140000u,&r->ctrl_l);REC_READ(0xbe140100u,&r->ctrl_m);
 r->observed_regions|=PTV_R_CONTROLS;
 r->candidate_bank=ptv_active_bank(r->ctrl_l,r->ctrl_m);
 if(!r->candidate_bank){r->reason=PTV_REC_BANK;return;}
 if(p->locked_bank&&p->locked_bank!=r->candidate_bank){r->reason=PTV_REC_LOCK;return;}
 unsigned basic_scope=r->candidate_bank==PTV_BANK_MODERN?PTV_R_BASIC_M:PTV_R_BASIC_L;
 /* Driver discovery may observe a basic bank even before the entire
  * operation snapshot is available. Never promote partial observations. */
 if((p->permit.proof==PTV_PROOF_DRIVER_VERIFIED)?
    !(p->permit.reads&basic_scope):!ptv_access_can_sample_bank(&p->permit,r->candidate_bank)){
  r->reason=PTV_REC_SCOPE;return;
 }
 r->read_bank=r->candidate_bank;
 base=0xbe140000u+(r->read_bank==PTV_BANK_MODERN?0x100u:0u);
 r->basic[0]=r->read_bank==PTV_BANK_MODERN?r->ctrl_m:r->ctrl_l;
 REC_FENCE();
 r->basic_words=1;
 for(i=1;i<PTV_REC_BASIC_COUNT;i++){REC_READ(base+ptv_rec_basic_offsets[i],&r->basic[i]);r->basic_words|=1u<<i;}
 r->observed_mask|=PTV_READ_BASIC;
 r->observed_regions|=r->read_bank==PTV_BANK_MODERN?PTV_R_BASIC_M:PTV_R_BASIC_L;
 if(r->read_bank==PTV_BANK_MODERN&&(p->permit.reads&PTV_R_EXT)){
  REC_FENCE();
  for(i=0;i<PTV_REC_EXT_COUNT;i++){REC_READ(0xbe140000u+ptv_rec_ext_offsets[i],&r->ext[i]);r->ext_words|=1u<<i;}
  r->observed_mask|=PTV_READ_EXT;r->observed_regions|=PTV_R_EXT;
 }else if(r->read_bank==PTV_BANK_MODERN&&p->permit.proof==PTV_PROOF_DRIVER_VERIFIED&&p->diag_ext){
  /* Current driver load references only. Partial words do not grant the
   * extension block or a coherent frame. */
  REC_FENCE();
  for(i=0;i<PTV_REC_EXT_COUNT;i++)if(p->diag_ext&(1u<<i)){
   if(!io->read32(io->ctx,0xbe140000u+ptv_rec_ext_offsets[i],&r->ext[i])){r->reason=PTV_REC_READ;return;}
   r->ext_words|=1u<<i;
  }
 }
 if(!ptv_rec_timing(r)){r->reason=PTV_REC_TIMING;return;}
 if(!ptv_access_can_sample_bank(&p->permit,r->candidate_bank)){
  /* Incomplete read map: collect only individually evidenced DMA loads
   * with the current active bank, exact timing and both clocks. The
   * returned observation is still incomplete and may never dispatch. */
  if(p->permit.proof==PTV_PROOF_DRIVER_VERIFIED&&p->diag_dma){
   REC_FENCE();REC_READ(0xbc100050u,&bus);r->bus=bus;
   if(!(bus&(1u<<4))){r->reason=PTV_REC_CLOCK;return;}
   for(i=0;i<4;i++)if(p->diag_dma&(1u<<i)){
    if(!io->read32(io->ctx,0xbc800100u+i*4u,&r->dma[i])){r->reason=PTV_REC_READ;return;}
    r->dma_words|=1u<<i;
   }
   REC_FENCE();
  }
  r->reason=PTV_REC_SCOPE;return;
 }
 REC_FENCE();
 if(p->permit.proof==PTV_PROOF_DRIVER_VERIFIED){
  REC_READ(0xbc100050u,&bus);r->bus=bus;
  if(!(bus&(1u<<4))){r->reason=PTV_REC_CLOCK;return;}
 }
 for(i=0;i<4;i++){REC_READ(0xbc800100u+i*4u,&r->dma[i]);r->dma_words|=1u<<i;}
 r->observed_mask|=PTV_READ_DMA;r->observed_regions|=PTV_R_SCANOUT;
 REC_FENCE();
 REC_READ(0xbe140000u,&l2);REC_READ(0xbe140100u,&m2);
 if(l2!=r->ctrl_l||m2!=r->ctrl_m){r->reason=PTV_REC_SPLIT;return;}
 if(r->clock_checked){
  REC_READ(0xbc100058u,&clock2);
  if(!(clock2&0x00040000u)){r->reason=PTV_REC_CLOCK;return;}
 }
 if(p->permit.proof==PTV_PROOF_DRIVER_VERIFIED){
  REC_READ(0xbc100050u,&bus);r->bus=bus;
  if(!(bus&(1u<<4))){r->reason=PTV_REC_CLOCK;return;}
 }
 io->api(io->ctx,&end);
 if(!ptv_rec_api_same(&r->api,&end)){r->reason=PTV_REC_SPLIT;return;}
 r->active_bank=r->read_bank;r->coherent=1;r->valid_mask=r->observed_mask;
 r->dma_agrees=r->api.fb&&ptv_rec_phys(r->api.fb)==ptv_rec_phys(r->dma[0])&&
  r->api.stride==r->dma[3]&&r->api.fmt<=3&&r->dma[1]==((0x39u>>(r->api.fmt*2u))&3u);
 r->reason=PTV_REC_OK;
#undef REC_FENCE
#undef REC_READ
}
#endif
