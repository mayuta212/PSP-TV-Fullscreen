#ifndef PSPTV_LEGACY_ROUTE_H
#define PSPTV_LEGACY_ROUTE_H
#include "driver_ge.h"
#include "guard.h"

/* EXP08's successful early selector was a preparation for GE, not the
 * modern Native scaler transaction. Do not infer it from a model number
 * or from the already-changed 2040-unit game timing. */
#define PTV_LEGACY_EARLY_US 2000000u
static inline int ptv_legacy_early(const PtvGeView *v){
 return v&&v->coherent&&v->bank==PTV_BANK_LEGACY&&
  (v->mask&ptv_required_mask(PTV_BANK_LEGACY))==ptv_required_mask(PTV_BANK_LEGACY)&&
  v->v0==v->v1&&!v->mr&&!v->fr&&!v->pr&&v->ctrl==3&&!v->opposite&&
  v->clock_checked&&(v->clock_enable&0x40000u)&&
  v->g.syncdiff==0&&v->window==0&&
  pre_ge(v->g.mode,v->g.w,v->g.h,v->ctrl,v->g.xres,v->g.yres)&&
  v->fb&&v->pending&&v->fmt<=3&&v->pfmt==v->fmt&&
  v->stride==768&&v->pstride==768&&v->dma_stride==768&&v->dma_width==720&&
  v->dma_agrees&&v->raw==v->dma_raw&&v->dma_raw==(unsigned)ptv_native_hw_format(v->fmt)&&
  ptv_ge_phys(v->dma)==ptv_ge_phys(v->fb);
}
static inline int ptv_legacy_preset_allowed(const PtvAccess *a,const PtvGeView *v){
 if(!a||!ptv_legacy_early(v)||a->proof!=PTV_PROOF_DRIVER_VERIFIED||
    (a->reads&(PTV_R_CLOCK_ENABLE|PTV_R_DMA_CLOCK))!=(PTV_R_CLOCK_ENABLE|PTV_R_DMA_CLOCK))return 0;
 PtvAccessState s={v->bank,v->coherent,ptv_signal(v->g.mode,v->g.w,v->g.h),v->g.mode,1,1,0,0,0};
 return ptv_access_can_operate(a,PTV_A_L_PRESET,&s);
}
typedef struct {
 unsigned called;
 uint32_t mode;
 int aspect,rc;
} PtvLegacyPrep;
typedef struct {
 void *ctx;
 uint32_t (*elapsed)(void *);
 int (*running)(void *);
 void (*capture)(void *,PtvGeView *);
 int (*aspect)(void *);
 /* Resolve/revalidate the exact historical selector ABI, without calling it. */
 int (*current)(void *);
 int (*select)(void *,int);
} PtvLegacyIo;
/* One invocation per game session, including error returns. No sleeps,
 * probing different arguments or calls to the modern refresh entry. A
 * caller must supply current driver-backed access and a valid user policy. */
static inline int ptv_legacy_prepare(PtvLegacyPrep *p,const PtvAccess *a,const PtvLegacyIo *io,
                                      const PtvGeView *first){
 if(!p||p->called||!io||!io->elapsed||!io->running||!io->capture||!io->aspect||
    !io->current||!io->select||!ptv_legacy_preset_allowed(a,first))return 0;
 if(!io->running(io->ctx)||io->elapsed(io->ctx)>=PTV_LEGACY_EARLY_US)return 0;
 int aspect=io->aspect(io->ctx),preset=ptv_native_preset(aspect);
 if(!preset||!io->current(io->ctx))return 0;
 PtvGeView fresh={0};
 io->capture(io->ctx,&fresh);
 if(!ptv_legacy_preset_allowed(a,&fresh)||fresh.g.mode!=first->g.mode||
    !io->current(io->ctx)||!io->running(io->ctx)||io->elapsed(io->ctx)>=PTV_LEGACY_EARLY_US)return 0;
 p->called=1;p->mode=fresh.g.mode;p->aspect=aspect;
 p->rc=io->select(io->ctx,preset);
 return 1;
}
static inline int ptv_legacy_prepared(const PtvLegacyPrep *p,const PtvGeView *v){
 return p&&p->called&&!p->rc&&v&&v->bank==PTV_BANK_LEGACY&&
  paired(p->mode,v->g.mode)&&ptv_ge_base(v)&&
  v->g.realy==(p->aspect?360u:480u);
}
#endif
