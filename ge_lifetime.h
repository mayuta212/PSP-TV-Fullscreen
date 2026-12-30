#ifndef PSPTV_GE_LIFETIME_H
#define PSPTV_GE_LIFETIME_H
#include "autonomy.h"
#include "ge_route.h"
/* Signal lifetime, never a grant. Keep the committed epoch across invalid
 * samples, audit loss, retirement and ordinary framebuffer flips. */
#define PTV_GL_FRAMES 16u
#define PTV_GL_STABLE_US 200000u
#define PTV_GL_WARM_FRAMES 8u
#define PTV_GL_WARM_US 100000u
#define PTV_GL_WARM_TTL_US 10000000u
#define PTV_GL_MENU_US 100000u
#define PTV_GL_MAX_GAP_US 500000u
enum {PTV_GL_INVALID,PTV_GL_BASE,PTV_GL_MENU};
typedef struct {
 PtvGeView pending,committed,warm_base;
 uint32_t since,last,last_vcount,last_step,epoch,warm_at,warm_cap;
 unsigned dedicated;
 unsigned kind,committed_kind,count,ready,warm,fmt_mask,pfmt_mask;
} PtvGeLife;
/* Historical 03g/04g acquisition profiles, never an MMIO grant.
 * 03g needs a paired preset. 04g uses the original unscaled window. */
static inline unsigned ptv_known_ge(unsigned model,unsigned chip,const PtvGeView *v,unsigned pair,unsigned fallback){
 if(fallback||!ptv_ge_base(v))return 0;
 unsigned p=ptv_ge_profile(v);
 if(model==2&&chip==0x00600000u&&pair&&(p==PTV_GP_LEGACY_I||p==PTV_GP_LEGACY_P))return 3;
 if(model==3&&chip==0x00810000u&&(p==PTV_GP_I7||p==PTV_GP_P0))return 4;
 return 0;
}
static inline void ptv_gl_reset(PtvGeLife *s){s->count=s->kind=s->ready=s->fmt_mask=s->pfmt_mask=0;}
static inline unsigned ptv_gl_kind(const PtvGeView *v){
 if(ptv_ge_base(v))return PTV_GL_BASE;
 PtvSignal sig=ptv_signal(v->g.mode,v->g.w,v->g.h);
 if(!v->mr&&!v->fr&&!v->pr&&v->v0==v->v1&&v->fb&&v->pending&&
    v->fmt<=3&&v->pfmt<=3&&v->stride&&v->pstride&&
    (sig==PTV_SIG_LCD||sig==PTV_SIG_P_MENU||sig==PTV_SIG_I_MENU))return PTV_GL_MENU;
 return PTV_GL_INVALID;
}
static inline int ptv_gl_same(const PtvGeView *a,const PtvGeView *b,unsigned kind){
 if(kind==PTV_GL_BASE)return ptv_ge_same_profile(a,b)&&a->window==b->window;
 if(kind==PTV_GL_MENU)return a->g.mode==b->g.mode&&a->g.w==b->g.w&&a->g.h==b->g.h;
 return 0;
}
/* Warm scheduling is not an operation grant. The caller may mark it only
 * after a visibly confirmed session and complete physical retirement.
 * Keep exact signal profile; every new framebuffer is validated independently. */
static inline void ptv_gl_warm_retired(PtvGeLife *s,unsigned verified,
 uint32_t now,uint32_t cap){
 s->warm=verified&&s->committed_kind==PTV_GL_BASE&&ptv_ge_base(&s->committed);
 if(s->warm){s->warm_base=s->committed;s->warm_at=now;s->warm_cap=cap;}
}
static inline void ptv_gl_warm_validate(PtvGeLife *s,uint32_t now,uint32_t cap){
 if(s->warm&&(now-s->warm_at>=PTV_GL_WARM_TTL_US||cap!=s->warm_cap))s->warm=0;
}
static inline int ptv_gl_warm_match(const PtvGeLife *s,const PtvGeView *v,uint32_t now){
 return s->warm&&now-s->warm_at<PTV_GL_WARM_TTL_US&&ptv_ge_base(v)&&
   ptv_gl_same(&s->warm_base,v,PTV_GL_BASE);
}
static inline void ptv_gl_observe(PtvGeLife *s,const PtvGeView *v,uint32_t now){
 unsigned kind=ptv_gl_kind(v);
 if(!kind){ptv_gl_reset(s);return;}
 if(!s->count||kind!=s->kind||now-s->last>PTV_GL_MAX_GAP_US||
    !ptv_gl_same(&s->pending,v,kind)||
    (v->v0==s->last_vcount&&now-s->last_step>=PTV_GL_MAX_GAP_US)){
  s->kind=kind;s->pending=*v;s->since=now;s->last_vcount=v->v0;s->last_step=now;s->count=1;s->ready=0;s->fmt_mask=s->pfmt_mask=0;
 }else if(v->v0!=s->last_vcount){
  if(s->count<PTV_GL_FRAMES)s->count++;
  s->last_vcount=v->v0;s->last_step=now;
 }
 if(kind==PTV_GL_BASE){s->fmt_mask|=1u<<v->fmt;s->pfmt_mask|=1u<<v->pfmt;}
 s->last=now;
 unsigned warm=kind==PTV_GL_BASE&&ptv_gl_warm_match(s,v,now);
 if(s->count<(kind==PTV_GL_BASE?(s->dedicated?3u:warm?PTV_GL_WARM_FRAMES:PTV_GL_FRAMES):3u)||
    now-s->since<(kind==PTV_GL_BASE?(s->dedicated?32000u:warm?PTV_GL_WARM_US:PTV_GL_STABLE_US):PTV_GL_MENU_US)){
  s->ready=0;return;
 }
 s->ready=1;
 if(s->committed_kind!=kind||!ptv_gl_same(&s->committed,v,kind)){
  s->committed_kind=kind;s->committed=*v;s->epoch++;
 }
}
static inline int ptv_gl_fresh(const PtvGeLife *s,const PtvGeView *v,uint32_t now){
 unsigned warm=ptv_gl_warm_match(s,v,now);
 return s->ready&&s->kind==PTV_GL_BASE&&
        s->count>=(s->dedicated?3u:warm?PTV_GL_WARM_FRAMES:PTV_GL_FRAMES)&&
        s->last-s->since>=(s->dedicated?32000u:warm?PTV_GL_WARM_US:PTV_GL_STABLE_US)&&now-s->last<=PTV_GL_MAX_GAP_US&&now-s->last_step<PTV_GL_MAX_GAP_US&&
        ptv_ge_base(v)&&ptv_gl_same(&s->pending,v,PTV_GL_BASE);
}
#endif
