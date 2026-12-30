#ifndef PSPTV_NATIVE_ROUTE_H
#define PSPTV_NATIVE_ROUTE_H
#include "native_policy.h"
#include "access_policy.h"

#define PTV_NR_POLL_US 100000u
#define PTV_NR_REFRESH_US 400000u
#define PTV_NR_AFTER_REFRESH_US 1800000u
enum { PTV_NR_UNKNOWN, PTV_NR_EARLY_I, PTV_NR_MENU_P, PTV_NR_BASE_I,
       PTV_NR_BASE_P, PTV_NR_SCALED_I, PTV_NR_SCALED_P };
enum { PTV_NR_SAMPLE, PTV_NR_SELECT, PTV_NR_REFRESH, PTV_NR_DENIED, PTV_NR_DONE };
typedef struct {
 PtvGeometry g;
 unsigned bank,mask,coherent,dma_match,vcount;
 uint32_t display_flags,clock_flags,raw,dma_raw,dma_width;
 uint32_t fb,pending,stride,pstride,fmt,pfmt;
} PtvNativeView;
typedef struct {
 void *ctx;
 uint32_t (*elapsed)(void *);
 int (*running)(void *);
 void (*capture)(void *,PtvNativeView *);
 int (*aspect)(void *);
 /* Prepare one already authorized backend; no calls to selector/refresh. */
 int (*prepare)(void *,unsigned operations);
 int (*select)(void *,int preset);
 int (*refresh)(void *,int hw_format);
 void (*delay)(void *,unsigned);
 void (*event)(void *,unsigned event,const PtvNativeView *,int value,int rc);
} PtvNativeIo;
static inline int ptv_nr_core(const PtvNativeView *v){
 return v->coherent&&v->bank==PTV_BANK_MODERN&&
        (v->mask&ptv_required_mask(PTV_BANK_MODERN))==ptv_required_mask(PTV_BANK_MODERN);
}
static inline int ptv_nr_scanout(const PtvNativeView *v,unsigned stride,unsigned width){
 return v->dma_match&&v->fb&&v->pending&&v->stride==stride&&v->pstride==stride&&
        v->fmt<=3&&v->pfmt<=3&&v->raw==v->dma_raw&&
        v->dma_raw==(uint32_t)ptv_native_hw_format(v->fmt)&&v->dma_width==width;
}
static inline unsigned ptv_nr_shape(const PtvNativeView *v){
 const PtvGeometry *g=&v->g;
 if(!ptv_nr_core(v))return PTV_NR_UNKNOWN;
 if(ptv_native_early_shape(g->mode,g->w,g->h,g->xres,g->yres)&&
    g->syncdiff==0&&g->enabled==0&&g->shiftx==0&&g->shifty==0&&
    ((g->realx==698&&g->realy==480)||(g->realx==480&&g->realy==272))&&
    v->display_flags==0&&v->clock_flags==3&&ptv_nr_scanout(v,768,720))
  return PTV_NR_EARLY_I;
 if(g->mode==0xd2&&g->w==720&&g->h==480&&g->xres==720&&g->yres==480)return PTV_NR_MENU_P;
 PtvGeometryKind kind=ptv_modern_geometry(g);
 int inter=g->mode==0x6d1;
 if(v->display_flags!=(inter?7u:0u)||v->clock_flags!=(inter?3u:1u))return PTV_NR_UNKNOWN;
 if((kind==PTV_GEOM_P_BASE||kind==PTV_GEOM_I_BASE)&&ptv_nr_scanout(v,512,480))
  return inter?PTV_NR_BASE_I:PTV_NR_BASE_P;
 /* Confirm the real 698-pixel scaler output, not just enable=1. The
  * measured 16:9 offsets and existing 4:3 centering policy are retained. */
 if((kind==PTV_GEOM_P_SCALED||kind==PTV_GEOM_I_SCALED)&&g->shiftx==11&&
    ((g->realy==480&&g->shifty==0)||
     (g->realy==360&&(g->shifty==60||(inter&&g->shifty==59))))&&
    ptv_nr_scanout(v,512,480))return inter?PTV_NR_SCALED_I:PTV_NR_SCALED_P;
 return PTV_NR_UNKNOWN;
}
/* The extra 0x20 bit was observed on two 09g units. Only accept
 * scaled 480i after a successful select. The original view always
 * drives access, handoff and diagnostics. */
static inline unsigned ptv_nr_observed_shape(const PtvNativeView *v,int after_select_i){
 if(after_select_i&&v->g.mode==0x6d1&&v->display_flags==0x27u&&v->g.enabled==1){
  PtvNativeView post=*v;
  post.display_flags=7;
  if(ptv_nr_shape(&post)==PTV_NR_SCALED_I)return PTV_NR_SCALED_I;
 }
 return ptv_nr_shape(v);
}
static inline int ptv_nr_family(uint32_t mode){
 return mode==0xd1||mode==0x6d1?1:mode==0xd2||mode==0x2d2?2:0;
}
static inline int ptv_nr_op(const PtvAccess *permit,const PtvNativeView *v,unsigned op){
 PtvAccessState s={v->bank,v->coherent,ptv_signal(v->g.mode,v->g.w,v->g.h),
  v->g.mode,ptv_nr_shape(v)!=PTV_NR_UNKNOWN,1,0,0,0};
 /* ABI is separately prepared and revalidated by the caller. */
 return ptv_access_can_operate(permit,op,&s);
}
static inline int ptv_nr_scaled(unsigned shape,const PtvNativeView *v,int aspect){
 return (shape==PTV_NR_SCALED_I||shape==PTV_NR_SCALED_P)&&
        (aspect<0||v->g.realy==(aspect?360u:480u));
}
static inline void ptv_nr_event(const PtvNativeIo *io,unsigned event,const PtvNativeView *v,int val,int rc){
 if(io->event)io->event(io->ctx,event,v,val,rc);
}
/* Pure control flow with injected hardware adapters. No selector retry,
 * no interlaced refresh, no inferred rollback, no delay before early I
 * selection. Every call follows authorization and a fresh observation. */
static inline PtvNativeResult ptv_native_route(const PtvAccess *permit,
                                  const PtvNativeIo *io,uint32_t first_mode){
 PtvNativeView v={0},last={0};
 unsigned called=0,refreshed=0,selected=0,scaled=0,seen_scaled=0,stable=0,stable_at=0,
          last_shape=PTV_NR_UNKNOWN,last_vcount=0,selected_at=0,refresh_at=0;
 int family=ptv_nr_family(first_mode),aspect=-1,preset=0;
 if(!family||!permit||!io||!io->elapsed||!io->running||!io->capture||
    !io->aspect||!io->prepare||!io->select||!io->refresh||!io->delay)return PTV_NATIVE_NO_CALL;
 while(io->running(io->ctx)){
  uint32_t t=io->elapsed(io->ctx);
  if(t>=PTV_NATIVE_STARTUP_US)break;
  io->capture(io->ctx,&v);t=io->elapsed(io->ctx);
  unsigned shape=ptv_nr_observed_shape(&v,selected&&family==1);
  ptv_nr_event(io,PTV_NR_SAMPLE,&v,(int)shape,0);
  if(t>=PTV_NATIVE_STARTUP_US||!io->running(io->ctx))break;
  if(v.coherent&&v.bank!=PTV_BANK_MODERN)break;
  /* Do not resume Native after leaving the expected signal family. */
  if(ptv_nr_family(v.g.mode)!=family)break;
  if(!v.coherent||shape==PTV_NR_UNKNOWN){stable=0;last_shape=PTV_NR_UNKNOWN;}
  else if(!stable||shape!=last_shape){stable=1;stable_at=t;last_vcount=v.vcount;last_shape=shape;}
  else if(v.vcount!=last_vcount){stable++;last_vcount=v.vcount;}
  if(ptv_nr_scaled(shape,&v,aspect))seen_scaled=1;
  if(ptv_nr_scaled(shape,&v,aspect)&&stable>=2&&
     (shape!=PTV_NR_SCALED_I||t-stable_at>=300000u)){
   scaled=1;break;
  }
  if(!selected){
   int early=family==1&&shape==PTV_NR_EARLY_I&&t<=PTV_NATIVE_EARLY_US;
   int progressive=family==2&&shape==PTV_NR_BASE_P&&stable>=2&&t-stable_at>=PTV_NATIVE_STABLE_US;
   if(family==1&&shape==PTV_NR_BASE_I&&stable>=2&&t-stable_at>=PTV_NATIVE_STABLE_US)break;
   if(early||progressive){
    unsigned ops=PTV_A_M_PRESET|(progressive?PTV_A_M_REFRESH:0u);
    if(!ptv_nr_op(permit,&v,PTV_A_M_PRESET)||
       (progressive&&!ptv_nr_op(permit,&v,PTV_A_M_REFRESH))){
     ptv_nr_event(io,PTV_NR_DENIED,&v,(int)ops,-1);break;
    }
    aspect=io->aspect(io->ctx);preset=ptv_native_preset(aspect);
    if(!preset||!io->prepare(io->ctx,ops)){
     ptv_nr_event(io,PTV_NR_DENIED,&v,(int)ops,-2);break;
    }
    last=v;io->capture(io->ctx,&v);t=io->elapsed(io->ctx);
    if(!io->running(io->ctx)||t>=PTV_NATIVE_STARTUP_US||
       (early&&t>PTV_NATIVE_EARLY_US)||ptv_nr_shape(&v)!=shape||
       (progressive&&v.fmt!=last.fmt)||
       !ptv_nr_op(permit,&v,PTV_A_M_PRESET)||
       (progressive&&!ptv_nr_op(permit,&v,PTV_A_M_REFRESH))){
     ptv_nr_event(io,PTV_NR_DENIED,&v,(int)ops,-3);break;
    }
    called=selected=1;
    int rc=io->select(io->ctx,preset);
    selected_at=io->elapsed(io->ctx);
    ptv_nr_event(io,PTV_NR_SELECT,&v,preset,rc);
    if(rc!=0)break;
   }
  }else if(family==2&&!refreshed&&shape==PTV_NR_BASE_P&&stable>=2&&
           t-selected_at>=PTV_NR_REFRESH_US&&t-stable_at>=PTV_NATIVE_STABLE_US){
   /* A selector can leave hidden state, even if refresh cannot be called. */
   refreshed=1;refresh_at=t;
   int hw=ptv_native_hw_format(v.fmt);
   if(hw<0||!ptv_nr_op(permit,&v,PTV_A_M_REFRESH)||!io->prepare(io->ctx,PTV_A_M_REFRESH)){
    ptv_nr_event(io,PTV_NR_DENIED,&v,PTV_A_M_REFRESH,-4);break;
   }
   last=v;io->capture(io->ctx,&v);t=io->elapsed(io->ctx);
   if(!io->running(io->ctx)||t>=PTV_NATIVE_STARTUP_US||ptv_nr_shape(&v)!=PTV_NR_BASE_P||
      v.fmt!=last.fmt||!ptv_nr_op(permit,&v,PTV_A_M_REFRESH)){
    ptv_nr_event(io,PTV_NR_DENIED,&v,PTV_A_M_REFRESH,-5);break;
   }
   int rc=io->refresh(io->ctx,hw);
   ptv_nr_event(io,PTV_NR_REFRESH,&v,hw,rc);
   if(rc!=0)break;
   refresh_at=t=io->elapsed(io->ctx);
  }
  if(refreshed&&t-refresh_at>=PTV_NR_AFTER_REFRESH_US)break;
  if(selected&&family==1&&shape==PTV_NR_BASE_I&&stable>=2&&t-stable_at>=3000000u)break;
  io->delay(io->ctx,PTV_NR_POLL_US);
 }
 /* A credible already-scaled sample, even if later interrupted,
  * must not be mistaken for permission to take over with GE. */
 PtvNativeResult result=ptv_native_result(called,scaled||(!called&&seen_scaled));
 ptv_nr_event(io,PTV_NR_DONE,&v,(int)result,aspect);
 return result;
}
#endif
