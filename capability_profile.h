#ifndef PSPTV_CAPABILITY_PROFILE_H
#define PSPTV_CAPABILITY_PROFILE_H
#include "runtime_caps.h"
/* Inventory and route hypotheses only. No proof, ABI plan, scope, bank,
 * callable pointer or operation authorization is created here. */
enum {PTV_CP_NATIVE=1u,PTV_CP_GE=2u};
enum {PTV_CP_BASE=1u,PTV_CP_PHYSICAL=2u,PTV_CP_ACTIVE=4u};
#define PTV_CP_GE_ROLES (PTV_ABI_DISPLAY|PTV_ABI_GE|PTV_ABI_CALLBACK)
typedef struct {
 uint32_t epoch,stable,present,located,candidate,native_missing,ge_missing;
 uint32_t native_pair,resources,physical,active,active_stable,paths;
 uint32_t signal,source_narrow,hints;
} PtvCapabilityProfile;
/* The logical EDRAM size changes between XMB and game. It is not a
 * replacement of the hardware/driver. Keep identity and status but track
 * the value separately in the existing full runtime snapshot. */
static inline void ptv_cp_track(PtvDriverTrack *structure,const PtvDriverCaps *c){
 PtvDriverCaps normalized=*c;
 normalized.value[PTV_DC_ACTIVE]=0;
 ptv_dc_track(structure,&normalized);
}
static inline unsigned ptv_cp_role_candidates(const PtvDriverCaps *c,unsigned role){
 if(!c||role>=PTV_API_COUNT)return 0;
 unsigned count=0,approved=0;
 const PtvProvider *p=ptv_providers(ptv_api_desc[role].family,&count);
 for(unsigned i=0;i<count;i++)if(p[i].call_candidate)approved|=1u<<i;
 const PtvExportEvidence *e=&c->role[role];
 return e->primary&e->located&~e->conflict&approved;
}
static inline unsigned ptv_cp_read(const PtvDriverCaps *c,unsigned role){
 return c&&(c->valid&PTV_DC_BIT(role))&&c->status[role]==PTV_DC_OK&&
   ptv_dc_value(role,c->value[role]);
}
static inline unsigned ptv_cp_api_signal(const PtvGeView *v){
 return v&&!v->mr&&v->v0==v->v1?ptv_signal(v->g.mode,v->g.w,v->g.h):PTV_SIG_UNKNOWN;
}
static inline PtvCapabilityProfile ptv_cp_profile(const PtvDriverTrack *structure,
 const PtvDriverTrack *current,const PtvGeView *v){
 PtvCapabilityProfile p={0};
 const PtvDriverCaps *c=structure&&structure->seen?&structure->latest:0;
 const PtvDriverCaps *live=current&&current->seen?&current->latest:0;
 if(c){
  p.epoch=structure->epoch;p.stable=structure->stable;
  for(unsigned i=0;i<PTV_API_COUNT;i++){
   const PtvExportEvidence *e=&c->role[i];unsigned bit=PTV_ROLE_BIT(i);
   if(e->primary)p.present|=bit;
   if(e->primary&e->located&~e->conflict)p.located|=bit;
   if(ptv_cp_role_candidates(c,i))p.candidate|=bit;
  }
  p.native_pair=ptv_cp_role_candidates(c,PTV_LCDC_SELECT)&ptv_cp_role_candidates(c,PTV_LCDC_REFRESH);
  if(ptv_cp_read(c,PTV_DC_ADDR))p.resources|=PTV_CP_BASE;
  if(ptv_cp_read(c,PTV_DC_PHYSICAL)){p.resources|=PTV_CP_PHYSICAL;p.physical=c->value[PTV_DC_PHYSICAL];}
 }
 p.native_missing=PTV_ABI_LCDC&~p.candidate;
 p.ge_missing=PTV_CP_GE_ROLES&~p.candidate;
 if(ptv_cp_read(live,PTV_DC_ACTIVE)){
  p.resources|=PTV_CP_ACTIVE;p.active=live->value[PTV_DC_ACTIVE];p.active_stable=current->stable;
 }
 if(p.stable){
  if(!p.native_missing&&p.native_pair)p.paths|=PTV_CP_NATIVE;
  if(!p.ge_missing&&(p.resources&3u)==3u&&p.physical==PTV_GE_HIGH)p.paths|=PTV_CP_GE;
 }
 p.signal=ptv_cp_api_signal(v);
 if(p.signal){
  if(ptv_game_signal((PtvSignal)p.signal)&&!v->fr&&!v->pr&&
    ptv_ge_game_source(v->fb,v->stride,v->fmt)&&ptv_ge_game_source(v->pending,v->pstride,v->pfmt))
   p.source_narrow=1;
 }
 if((p.paths&PTV_CP_NATIVE)&&ptv_tv_signal((PtvSignal)p.signal))p.hints|=PTV_CP_NATIVE;
 if((p.paths&PTV_CP_GE)&&p.active_stable&&p.active==PTV_GE_LOW&&p.source_narrow)p.hints|=PTV_CP_GE;
 return p;
}
#endif
