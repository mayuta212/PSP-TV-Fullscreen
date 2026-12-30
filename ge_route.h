#ifndef PSPTV_GE_ROUTE_H
#define PSPTV_GE_ROUTE_H
#include "access_policy.h"
#include "native_policy.h"
#include <string.h>

/* Observed signal classes are not permissions. The collector must establish
 * a current-device contract independently of these observations. */
enum {
 PTV_GP_NONE=0,PTV_GP_P0=1,PTV_GP_I7=2,PTV_GP_I27=4,
 PTV_GP_LEGACY_P=8,PTV_GP_LEGACY_I=16
};
#define PTV_GP_ALL 31u
#define PTV_GE_LOW 0x200000u
#define PTV_GE_HIGH 0x400000u
#define PTV_GE_OUT0 0x04200000u
#define PTV_GE_FRAME (768u*480u*2u)
#define PTV_GE_OUT1 (PTV_GE_OUT0+PTV_GE_FRAME)
#define PTV_GE_ALIAS_OFF 0x1f0000u
enum {
 PTV_GS_UPPER=1,    /* eligibility for conditional 2->4MiB acquisition */
 PTV_GS_ALIAS=2,    /* defined reversible alias-test method; actual result separately required */
 PTV_GS_HOOK=4,     /* known original syscall slots, readback/unpatch protocol */
 PTV_GS_WIDTH=8,    /* DMA width operation from measured protocol + current map */
 PTV_GS_WINDOW=16,  /* LCDC window operation from measured protocol + current map */
 PTV_GS_RESTORE=32  /* journaled reversal / retirement protocol available */
};
#define PTV_GS_REQUIRED 63u
typedef struct {
 uint32_t fw;
 unsigned proof,profiles,scope,physical_bytes;
 unsigned legacy_paired; /* observed verified prior preset, not model */
} PtvGePlan;
typedef struct {
 PtvGeometry g;
 unsigned bank,mask,coherent,dma_agrees,v0,v1;
 uint32_t mr,fr,pr,ctrl,opposite,window,raw;
 uint32_t fb,pending,stride,pstride,fmt,pfmt,dma,dma_raw,dma_width,dma_stride;
 uint32_t ext[9],timing[13];
 unsigned clock_checked;uint32_t clock_enable;
} PtvGeView;
enum {
 PTV_GE_OK=0,PTV_GE_BAD_SAMPLE,PTV_GE_BAD_PROFILE,PTV_GE_BAD_SOURCE,
 PTV_GE_BAD_SCOPE,PTV_GE_BAD_ABI,PTV_GE_BAD_RESOURCE,PTV_GE_BAD_OWNER,
 PTV_GE_BAD_PHASE
};
enum {
 PTV_GPH_RESIZE,PTV_GPH_ALIAS,PTV_GPH_BUFFER,PTV_GPH_HOOK,PTV_GPH_CLAIM,PTV_GPH_WIDEN
};
typedef struct {
 unsigned abi_current,running,idle,job_none,active_bytes;
 unsigned expanded_ours,alias_proven,verified_buffers,hooks_ours,held,vblank;
} PtvGeState;
typedef struct {uint32_t width_addr,width_value,window_addr,window_value;} PtvGeWrites;
static inline uint32_t ptv_ge_phys(uint32_t p){return p&0x1fffffffu;}
static inline int ptv_ge_alias_form(uint32_t p){
 uint32_t phys=ptv_ge_phys(p);
 return p==phys||p==(phys|0x40000000u);
}
static inline int ptv_ge_game_source(uint32_t p,unsigned stride,unsigned fmt){
 if(!ptv_ge_alias_form(p)||stride!=512||fmt>3||(p&15u))return 0;
 uint32_t b=ptv_ge_phys(p),bytes=512u*272u*(fmt==3?4u:2u);
 return b>=0x04000000u&&b<=PTV_GE_OUT0-bytes;
}
static inline int ptv_ge_stream_source(uint32_t p,unsigned stride,unsigned fmt){
 if(ptv_ge_game_source(p,stride,fmt))return 1;
 if(!ptv_ge_alias_form(p)||stride!=512||fmt>3||(p&15u))return 0;
 uint32_t b=ptv_ge_phys(p),bytes=512u*272u*(fmt==3?4u:2u);
 return b>=0x08800000u&&b<=0x0a000000u-bytes;
}
static inline int ptv_ge_destination(uint32_t p){
 return p==PTV_GE_OUT0||p==PTV_GE_OUT1;
}
static inline int ptv_ge_sample(const PtvGeView *v){
 if(!v||!v->coherent||v->v0!=v->v1||v->mr||v->fr||v->pr||
    !ptv_game_signal(ptv_signal(v->g.mode,v->g.w,v->g.h))||
    v->ctrl!=3||v->opposite||
    (v->bank!=PTV_BANK_MODERN&&v->bank!=PTV_BANK_LEGACY))return 0;
 unsigned need=ptv_required_mask(v->bank);
 return (v->mask&need)==need;
}
/* Check the active unscaled geometry, not a model identifier.
 * P0 with the scaler disabled has been observed both with retained
 * coefficients (FIX20) and all six words zero (FIX21). The disabled
 * coefficients no longer determine P0 admission; I7/I27 remain exact.
 * All words are still sampled and compared for session identity/fences. */
static inline unsigned ptv_ge_profile(const PtvGeView *v){
 if(!ptv_ge_sample(v))return PTV_GP_NONE;
 const PtvGeometry *g=&v->g;int inter=g->mode==0x6d1u;
 if(v->bank==PTV_BANK_LEGACY){
  return g->xres==2160&&g->yres==480&&g->realx==698&&g->shiftx==219&&
    ((g->realy==480&&g->shifty==0)||(g->realy==360&&g->shifty==60))?
      (inter?PTV_GP_LEGACY_I:PTV_GP_LEGACY_P):PTV_GP_NONE;
 }
 if(g->xres!=720||g->yres!=(inter?479u:480u)||g->realx!=480||
    g->realy!=272||g->shiftx!=120||g->shifty!=(inter?103u:104u)||
    g->enabled||v->ext[0]||v->ext[8]!=(inter?3u:1u))return PTV_GP_NONE;
 if(!inter)return v->clock_checked&&(v->clock_enable&0x40000u)&&
    v->ext[7]==0?PTV_GP_P0:PTV_GP_NONE;
 static const uint32_t observed[7]={0,480,272,0x580,0x488,0xafc,0x910};
 if(v->ext[7]==7u&&!memcmp(v->ext,observed,sizeof(observed)))return PTV_GP_I7;
 if(v->ext[7]==0x27u&&!(v->ext[0]|v->ext[1]|v->ext[2]|v->ext[3]|
    v->ext[4]|v->ext[5]|v->ext[6]))return PTV_GP_I27;
 return PTV_GP_NONE;
}
static inline int ptv_ge_base(const PtvGeView *v){
 if(!ptv_ge_profile(v)||(v->bank==PTV_BANK_MODERN?v->window!=1:v->window>1))return 0;
 return v->dma_agrees&&v->fmt<=3&&v->pfmt<=3&&
        v->stride==512&&v->pstride==512&&v->dma_stride==512&&v->dma_width==480&&
        v->raw==v->dma_raw&&v->dma_raw==(unsigned)ptv_native_hw_format(v->fmt)&&
        ptv_ge_game_source(v->fb,v->stride,v->fmt)&&
        ptv_ge_game_source(v->pending,v->pstride,v->pfmt)&&
        ptv_ge_game_source(v->dma,v->dma_stride,v->fmt)&&
        ptv_ge_phys(v->fb)==ptv_ge_phys(v->dma);
}
static inline int ptv_ge_contract(const PtvAccess *a,const PtvGePlan *p,uint32_t fw,
                                  const PtvGeView *v){
 unsigned profile=ptv_ge_profile(v);
 if(!a||!p||!profile||p->fw!=fw||(fw!=0x06060010u&&fw!=0x06060110u)||
    p->proof!=a->proof||(a->proof!=PTV_PROOF_LOCAL_REPLAY&&a->proof!=PTV_PROOF_DRIVER_VERIFIED)||
    (p->profiles&~PTV_GP_ALL)||!(p->profiles&profile)||
    p->scope!=PTV_GS_REQUIRED||p->physical_bytes!=PTV_GE_HIGH||
    (a->proof==PTV_PROOF_LOCAL_REPLAY&&v->fmt!=v->pfmt)||
    (v->bank==PTV_BANK_LEGACY&&!p->legacy_paired))return 0;
 unsigned op=v->bank==PTV_BANK_MODERN?PTV_A_M_GE:PTV_A_L_GE;
 unsigned restore=v->bank==PTV_BANK_MODERN?PTV_A_M_RESTORE:PTV_A_L_RESTORE;
 return (a->ops&restore)&&ptv_access_can_sample_bank(a,v->bank)&&(a->ops&op);
}
static inline int ptv_ge_same_profile(const PtvGeView *a,const PtvGeView *b){
 unsigned profile=ptv_ge_profile(a);
 return profile&&profile==ptv_ge_profile(b)&&a->bank==b->bank&&
  a->g.mode==b->g.mode&&a->g.xres==b->g.xres&&a->g.yres==b->g.yres&&
  a->g.shiftx==b->g.shiftx&&a->g.shifty==b->g.shifty&&a->g.realx==b->g.realx&&
  a->g.realy==b->g.realy&&!memcmp(a->ext,b->ext,sizeof(a->ext))&&
  !memcmp(a->timing,b->timing,sizeof(a->timing));
}
static inline int ptv_ge_owned_narrow(const PtvGeView *v,const PtvGeView *base,uint32_t dest){
 return ptv_ge_destination(dest)&&ptv_ge_same_profile(v,base)&&ptv_ge_base(base)&&
        v->window==base->window&&v->dma_agrees&&v->fmt==0&&v->pfmt==0&&
        v->raw==1&&v->dma_raw==1&&v->dma_width==480&&
        v->stride==768&&v->pstride==768&&v->dma_stride==768&&
        ptv_ge_alias_form(v->fb)&&ptv_ge_alias_form(v->pending)&&ptv_ge_alias_form(v->dma)&&
        ptv_ge_phys(v->fb)==dest&&ptv_ge_phys(v->pending)==dest&&ptv_ge_phys(v->dma)==dest;
}
/* Authorization for one phase, with a FRESH snapshot. Availability of the
 * logical size or a successful allocation never substitutes for physical
 * memory, alias scratch, hook, register scope or restoration evidence. */
static inline unsigned ptv_ge_gate(const PtvAccess *a,const PtvGePlan *p,uint32_t fw,
 const PtvGeView *v,const PtvGeView *base,const PtvGeState *s,unsigned phase,uint32_t dest){
 if(!ptv_ge_sample(v))return PTV_GE_BAD_SAMPLE;
 if(!ptv_ge_profile(v)||(base&&(!ptv_ge_base(base)||!ptv_ge_same_profile(v,base))))return PTV_GE_BAD_PROFILE;
 if(!ptv_ge_contract(a,p,fw,v))return PTV_GE_BAD_SCOPE;
 if(!s||!s->abi_current)return PTV_GE_BAD_ABI;
 if(!s->running||!s->job_none)return PTV_GE_BAD_RESOURCE;
 if(phase>PTV_GPH_WIDEN||(phase!=PTV_GPH_RESIZE&&!base)||(s->verified_buffers&~3u))return PTV_GE_BAD_PHASE;
 if(phase!=PTV_GPH_WIDEN&&!ptv_ge_base(v))return PTV_GE_BAD_SOURCE;
 unsigned op=v->bank==PTV_BANK_MODERN?PTV_A_M_GE:PTV_A_L_GE;
 PtvAccessState as={v->bank,v->coherent,ptv_signal(v->g.mode,v->g.w,v->g.h),
   v->g.mode,1,s->abi_current,1,0,0}; /* reserved target scope above */
 if(!ptv_access_can_operate(a,op,&as))return PTV_GE_BAD_SCOPE;
 if(phase==PTV_GPH_RESIZE)
  return s->active_bytes==PTV_GE_LOW&&s->idle&&!s->expanded_ours&&!s->alias_proven&&
    !s->verified_buffers&&!s->hooks_ours&&!s->held?PTV_GE_OK:PTV_GE_BAD_PHASE;
 if(s->active_bytes!=PTV_GE_HIGH||!s->expanded_ours)return PTV_GE_BAD_RESOURCE;
 if(phase==PTV_GPH_ALIAS)
  return s->idle&&!s->alias_proven&&!s->verified_buffers&&!s->hooks_ours&&!s->held?
    PTV_GE_OK:PTV_GE_BAD_PHASE;
 if(!s->alias_proven)return PTV_GE_BAD_RESOURCE;
 if(phase==PTV_GPH_BUFFER)
  return ptv_ge_destination(dest)&&s->idle&&!s->hooks_ours&&!s->held?
    PTV_GE_OK:PTV_GE_BAD_PHASE;
 if(s->verified_buffers!=3)return PTV_GE_BAD_RESOURCE;
 if(phase==PTV_GPH_HOOK)
  return !s->hooks_ours&&!s->held?PTV_GE_OK:PTV_GE_BAD_PHASE;
 if(!s->hooks_ours)return PTV_GE_BAD_OWNER;
 /* A verified driver claim changes only software ownership; SetFrameBuf
  * queues sync=1 for the next frame. Actual geometry writes below still
  * require VBlank. Keep the old replay contract unchanged. */
 if(phase==PTV_GPH_CLAIM)
  return !s->held&&(s->vblank||a->proof==PTV_PROOF_DRIVER_VERIFIED)&&
    ptv_ge_destination(dest)?PTV_GE_OK:PTV_GE_BAD_OWNER;
 return s->held&&s->vblank&&base&&ptv_ge_owned_narrow(v,base,dest)?
   PTV_GE_OK:PTV_GE_BAD_OWNER;
}
/* Only these two specific register writes can be emitted by the expansion
 * policy. Execute under a fresh final interrupt/VBlank fence; immediately
 * read back and handle partial writes through an authorized recovery path.
 * This function itself does not access registers. */
static inline unsigned ptv_ge_prepare_writes(const PtvAccess *a,const PtvGePlan *p,uint32_t fw,
 const PtvGeView *v,const PtvGeView *base,const PtvGeState *s,uint32_t dest,PtvGeWrites *w){
 if(!w)return PTV_GE_BAD_SCOPE;
 memset(w,0,sizeof(*w));
 unsigned why=ptv_ge_gate(a,p,fw,v,base,s,PTV_GPH_WIDEN,dest);
 if(why!=PTV_GE_OK)return why;
 w->width_addr=0xbc800108u;w->width_value=720;
 w->window_addr=v->bank==PTV_BANK_MODERN?0xbe140104u:0xbe140004u;
 w->window_value=0;return PTV_GE_OK;
}
static inline int ptv_ge_writes(const PtvAccess *a,const PtvGePlan *p,uint32_t fw,
 const PtvGeView *v,const PtvGeView *base,const PtvGeState *s,uint32_t dest,PtvGeWrites *w){
 return ptv_ge_prepare_writes(a,p,fw,v,base,s,dest,w)==PTV_GE_OK;
}
#endif
