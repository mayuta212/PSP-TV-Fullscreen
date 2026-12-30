#ifndef PSPTV_DRIVER_GE_H
#define PSPTV_DRIVER_GE_H
#include "driver_native.h"
/* Conditional runtime contract for the measured GE renderer. Actual
 * acquisition/alias/buffers/hooks/restore are verified by the journal;
 * issuing this plan does NOT assert ownership or a visible frame. */
enum {PTV_DG_READ=1u,PTV_DG_PROFILE=2u,PTV_DG_RESOURCE=4u,PTV_DG_ABI=8u,
 PTV_DG_WRITES=16u,PTV_DG_HOOK=32u,PTV_DG_POLICY=64u};
#define PTV_DG_OPS (PTV_A_L_GE|PTV_A_M_GE|PTV_A_L_RESTORE|PTV_A_M_RESTORE|PTV_A_M_HOME_REPAIR)
typedef struct {PtvGePlan plan;unsigned ops,missing,experimental;} PtvDriverGe;
static inline int ptv_dg_sdk_group(const PtvAcGroup *g,unsigned family,unsigned roles){
 if(!g||g->family!=family||g->roles!=roles)return 0;
 unsigned first=PTV_API_COUNT;
 for(unsigned i=0;i<PTV_API_COUNT;i++)if(roles&PTV_ROLE_BIT(i)){
  const PtvAcSlot *s=&g->slot[i];
  if(!s->address||!ptv_abi_kernel_address(s->address)||!ptv_ac_documented(i,s->provider))return 0;
  if(first==PTV_API_COUNT)first=i;
  else if(!ptv_ac_same_module(&g->slot[first],s))return 0;
  for(unsigned j=0;j<i;j++)if((roles&PTV_ROLE_BIT(j))&&g->slot[j].address==s->address)return 0;
 }
 return first!=PTV_API_COUNT;
}
/* SDK canonical ABI is documented; a matching alias corroborates but an
 * absent alias does not invalidate an otherwise current canonical SDK
 * role. ptv_ac_build/current still reject conflicts. */
static inline int ptv_dg_resources(const PtvDriverCaps *c){
 return c&&(c->valid&PTV_DC_ALL)==PTV_DC_ALL&&
   (c->alias&PTV_DC_BIT(PTV_DC_PHYSICAL))&&
   c->status[PTV_DC_ADDR]==PTV_DC_OK&&c->status[PTV_DC_ACTIVE]==PTV_DC_OK&&
   c->status[PTV_DC_PHYSICAL]==PTV_DC_OK&&
   c->value[PTV_DC_ADDR]==0x04000000u&&c->value[PTV_DC_PHYSICAL]==PTV_GE_HIGH&&
   c->value[PTV_DC_ACTIVE]==PTV_GE_LOW;
}
/* Pick an aligned word in the current lower framebuffer pitch padding.
 * The corresponding upper word is in our 4MiB mapping. Even on alias,
 * the only transiently affected word is beyond the 480 visible columns.
 * Do not probe a fixed unknown scratch address in the game's memory. */
static inline int ptv_dg_alias_pair(const PtvGeView *v,uint32_t *lo,uint32_t *hi){
 if(!v||!lo||!hi||!ptv_ge_base(v)||!ptv_ge_game_source(v->fb,512,v->fmt))return 0;
 unsigned bytes=v->fmt==3?4u:2u;
 uint32_t p=ptv_ge_phys(v->pending);
 unsigned pb=v->pfmt==3?4u:2u,pitch=512u*pb,span=pitch*272u;
 /* A pending buffer may overlap the current one with a different pitch.
  * Never use a word that is visible in either buffer. */
 for(unsigned y=0;y<272u;y++){
  for(unsigned x=512u*bytes-4u;x>=480u*bytes;x-=4u){
   uint32_t a=ptv_ge_phys(v->fb)+y*512u*bytes+x;
   if((a&3u)||a>PTV_GE_OUT0-4u)continue;
   if(a+4u>p&&a<p+span){
    if(a<p||a+4u>p+span)continue;
    unsigned off=(a-p)%pitch;
    if(off<480u*pb||off>pitch-4u)continue;
   }
   *lo=a;*hi=a+PTV_GE_LOW;return *hi>=PTV_GE_OUT0&&*hi<=0x04400000u-4u;
  }
 }
 return 0;
}
static inline PtvDriverGe ptv_dg_contract(uint32_t fw,const PtvAccess *a,
 const PtvScalerEvidence *e,const PtvGeView *v,const PtvDriverCaps *c,
 const PtvAcGroup *ge,const PtvAcGroup *display,unsigned hook,unsigned policy,
 unsigned legacy_preset_confirmed){
 PtvDriverGe r={0};
 unsigned profile=ptv_ge_profile(v);
 if(!ptv_dc_fw(fw)||!a||a->proof!=PTV_PROOF_DRIVER_VERIFIED||!v||
    !ptv_access_can_sample_bank(a,v->bank)||
    (a->reads&(PTV_R_CLOCK_ENABLE|PTV_R_DMA_CLOCK))!=(PTV_R_CLOCK_ENABLE|PTV_R_DMA_CLOCK)||
    !v->clock_checked||!(v->clock_enable&0x40000u))r.missing|=PTV_DG_READ;
 /* Legacy needs the already paired width/preset picture; do not infer a
  * preset from model. I27 was observed but not confirmed visible on 09g,
  * so it remains an experimental profile, subject to all live proofs. */
 if(!profile||!ptv_ge_base(v))r.missing|=PTV_DG_PROFILE;
 if(!ptv_dg_resources(c))r.missing|=PTV_DG_RESOURCE;
 if(!ptv_dg_sdk_group(ge,PTV_F_GE,PTV_AC_GE_ROLES)||
    !ptv_dg_sdk_group(display,PTV_F_DISPLAY,PTV_ABI_DISPLAY))r.missing|=PTV_DG_ABI;
 /* FIX13 Modern and EXP08 Legacy used the same measured width/window
  * operation (at their respective active LCDC bank). Firmware literal
  * store discovery cannot prove whether that operation is possible.
  * For Legacy, waive this extra heuristic only after a successful
  * current-session preset and matching observed output. Keep the old
  * store-evidence path for independently prepared Legacy geometry.
  * The read map, clocks, resource/ABI/alias/ownership/VBlank fences,
  * immediate readback and journaled restoration are unchanged. */
 uint32_t window=v&&v->bank==PTV_BANK_MODERN?0xbe140104u:0xbe140004u;
 if(!v||!e||e->status!=PTV_SR_COMPLETE||
    !ptv_access_can_read(a,0xbc800108u)||!ptv_access_can_read(a,window)||
    (v->bank==PTV_BANK_LEGACY&&!legacy_preset_confirmed&&
     (!(e->stores[PTV_SR_DMA]&(1u<<2))||!(e->stores[PTV_SR_LEGACY]&(1u<<1)))))
  r.missing|=PTV_DG_WRITES;
 uint32_t lo=0,hi=0;
 if(!ptv_dg_alias_pair(v,&lo,&hi))r.missing|=PTV_DG_RESOURCE;
 if(!hook)r.missing|=PTV_DG_HOOK;
 if(!policy)r.missing|=PTV_DG_POLICY;
 if(r.missing)return r;
 int legacy=v->bank==PTV_BANK_LEGACY;
 r.plan=(PtvGePlan){fw,a->proof,profile,PTV_GS_REQUIRED,PTV_GE_HIGH,(unsigned)legacy};
 r.ops=legacy?(PTV_A_L_GE|PTV_A_L_RESTORE):(PTV_A_M_GE|PTV_A_M_RESTORE|PTV_A_M_HOME_REPAIR);
 r.experimental=profile==PTV_GP_I27||legacy;
 return r;
}
#endif
