#ifndef PSPTV_DRIVER_NATIVE_H
#define PSPTV_DRIVER_NATIVE_H
#include "scaler_evidence.h"
#include "native_route.h"
/* Read-only discovery and Native operation contract. A documented LCDC
 * block plus current driver/clock evidence is used for basic observation;
 * unknown extension words still need per-word evidence. */
enum {PTV_DN_MAP=1u,PTV_DN_CLOCK=2u,PTV_DN_BANK=4u,PTV_DN_ABI=8u,
 PTV_DN_SHAPE=16u,PTV_DN_POLICY=32u};
#define PTV_DN_MODES (PTV_MODE_D1|PTV_MODE_D2|PTV_MODE_6D1|PTV_MODE_2D2)
#define PTV_DN_BASIC_ANCHORS ((1u<<0)|(1u<<6)|(1u<<10)|(1u<<11)|(1u<<12)|(1u<<13)|(1u<<14))
#define PTV_DN_EXT_REFS ((1u<<PTV_REC_EXT_COUNT)-1u)
typedef struct {PtvRecPlan plan;unsigned missing;} PtvDriverNativeRead;
static inline unsigned ptv_dn_refs(const PtvScalerEvidence *e,unsigned region){
 return e->loads[region]|e->stores[region];
}
static inline int ptv_dn_identity(const PtvScalerEvidence *e,const PtvAcGroup *g){
 if(!e||e->status!=PTV_SR_COMPLETE||!g||!g->roles||g->family!=PTV_F_LCDC)return 0;
 const PtvAcSlot *s=ptv_sr_slot(g);
 return e->uid==(uint32_t)s->uid&&e->base==s->base&&e->bytes==s->size&&
  e->select_off==ptv_sr_offset(g,PTV_LCDC_SELECT,s->base)&&
  e->refresh_off==ptv_sr_offset(g,PTV_LCDC_REFRESH,s->base);
}
/* The basic LCDC map is documented as a common block with two control
 * words. Individual literal references are diagnostic, not prerequisites
 * for every basic offset. Read only the uniquely active bank, with both
 * clocks checked by ptv_recognize. This is an experimental read contract. */
static inline PtvDriverNativeRead ptv_dn_read(uint32_t fw,const PtvScalerEvidence *e,
 const PtvScalerClocks *clock,const PtvAcGroup *g){
 PtvDriverNativeRead r={0};r.missing=PTV_DN_MAP|PTV_DN_CLOCK|PTV_DN_BANK;
 if(!ptv_dc_fw(fw)||!ptv_dn_identity(e,g))return r;
 unsigned l=ptv_dn_refs(e,PTV_SR_LEGACY),m=ptv_dn_refs(e,PTV_SR_MODERN);
 /* Establish current LCDC block presence without assuming that the
  * bounded literal scanner can see indirect accesses to both banks. */
 unsigned x=ptv_dn_refs(e,PTV_SR_EXT);
 if(!(l|m|x))return r;
 r.missing&=~PTV_DN_MAP;
 if(!clock||(clock->valid&clock->scope&clock->enabled&3u)!=3u||
    !ptv_tv_signal((PtvSignal)clock->signal)||ptv_sr_clock_scope(e)!=3u)return r;
 r.missing&=~PTV_DN_CLOCK;
 unsigned reads=PTV_R_CONTROLS|PTV_R_BASIC_L|PTV_R_BASIC_M|
                PTV_R_CLOCK_ENABLE|PTV_R_DMA_CLOCK;
 if(ptv_dn_refs(e,PTV_SR_DMA)==15u)reads|=PTV_R_SCANOUT;
 if((x&PTV_DN_EXT_REFS)==PTV_DN_EXT_REFS)reads|=PTV_R_EXT;
 if(reads&PTV_R_SCANOUT)r.missing&=~PTV_DN_BANK;
 r.plan.permit=(PtvAccess){reads,0,PTV_PROOF_DRIVER_VERIFIED};
 r.plan.read_modes=r.plan.clock_modes=PTV_DN_MODES;
 r.plan.diag_ext=e->loads[PTV_SR_EXT]&PTV_DN_EXT_REFS;
 r.plan.diag_dma=e->loads[PTV_SR_DMA]&15u;
 return r;
}
/* The exact NID pair and calling convention were used successfully in
 * FIX13. This is a historical ABI contract on that firmware family, NOT
 * an SDK proof for arbitrary LCDC exports or arbitrary modified firmware.
 * Alias absence is allowed because FIX16 actually resolved canonical only.
 * Alias conflicts, address collision, module replacement are not allowed.
 * All dispatches are additionally gated on fresh physical shape. */
static inline unsigned ptv_dn_ops(uint32_t fw,const PtvDriverNativeRead *read,
 const PtvAcGroup *g,const PtvNativeView *v,int policy){
 if(!read||!policy||!ptv_dc_fw(fw)||!g||g->roles!=PTV_ABI_LCDC||
    g->family!=PTV_F_LCDC||read->missing||
    !ptv_access_can_sample_bank(&read->plan.permit,PTV_BANK_MODERN)||
    !ptv_ac_same_module(&g->slot[PTV_LCDC_SELECT],&g->slot[PTV_LCDC_REFRESH])||
    g->slot[PTV_LCDC_SELECT].address==g->slot[PTV_LCDC_REFRESH].address||
    g->slot[PTV_LCDC_SELECT].provider!=PTV_LCDC_LOWIO||
    g->slot[PTV_LCDC_REFRESH].provider!=PTV_LCDC_LOWIO||!v)return 0;
 unsigned s=ptv_nr_shape(v);
 if(s==PTV_NR_EARLY_I)return PTV_A_M_PRESET;
 if(s==PTV_NR_BASE_P)return PTV_A_M_PRESET|PTV_A_M_REFRESH;
 return 0;
}
#endif
