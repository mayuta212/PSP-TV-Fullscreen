#include <assert.h>
#include <stdio.h>
#include "../driver_ge.h"
static unsigned checks;
#define CHECK(x) do{assert(x);checks++;}while(0)
static PtvAcGroup group(unsigned f,unsigned roles){
 PtvAcGroup g={0};g.family=f;g.roles=roles;
 for(unsigned i=0;i<PTV_API_COUNT;i++)if(roles&PTV_ROLE_BIT(i)){
  uint32_t b=0x88100000u+f*0x10000u;
  g.slot[i]=(PtvAcSlot){b+4*i,(int)(10+f),b,4096,0,0};
 }
 return g;
}
static PtvGeView view(int inter){
 PtvGeView v={0};v.g=(PtvGeometry){inter?0x6d1u:0x2d2u,480,272,1,720,inter?479u:480u,120,inter?103u:104u,480,272,0,480,272};
 v.bank=2;v.mask=11;v.coherent=v.dma_agrees=1;v.v0=v.v1=10;v.ctrl=3;v.window=1;
 v.fb=v.pending=v.dma=0x04088000u;v.stride=v.pstride=v.dma_stride=512;v.fmt=v.pfmt=1;v.raw=v.dma_raw=2;v.dma_width=480;
 uint32_t ext[]={0,480,272,0x580,0x488,0xafc,0x910,inter?7u:0u,inter?3u:1u};
 memcpy(v.ext,ext,sizeof(ext));v.clock_checked=1;v.clock_enable=0x40000u;return v;
}
int main(void){
 PtvAccess a={PTV_R_MODERN|PTV_R_CLOCK_ENABLE|PTV_R_DMA_CLOCK,0,PTV_PROOF_DRIVER_VERIFIED};
 PtvScalerEvidence e={0};e.status=PTV_SR_COMPLETE;e.stores[PTV_SR_DMA]=4;e.stores[PTV_SR_MODERN]=2;
 PtvDriverCaps c={0};c.valid=c.alias=7;c.value[PTV_DC_ADDR]=0x04000000u;c.value[PTV_DC_ACTIVE]=PTV_GE_LOW;c.value[PTV_DC_PHYSICAL]=PTV_GE_HIGH;
 PtvAcGroup ge=group(PTV_F_GE,PTV_AC_GE_ROLES),display=group(PTV_F_DISPLAY,PTV_ABI_DISPLAY);
 PtvGeView v=view(0);uint32_t lo=0,hi=0;
 CHECK(ptv_dg_alias_pair(&v,&lo,&hi)&&lo==v.fb+1020&&hi==lo+PTV_GE_LOW);
 PtvDriverGe r=ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,0);
 CHECK(!r.missing&&r.plan.scope==PTV_GS_REQUIRED&&r.ops==(PTV_A_M_GE|PTV_A_M_RESTORE|PTV_A_M_HOME_REPAIR)&&!r.experimental);
 PtvGeView zero=v;
 memset(zero.ext+1,0,6*sizeof(uint32_t));zero.g.inx=zero.g.iny=0;
 zero.clock_enable=0x07ad2601u;
 PtvDriverGe zr=ptv_dg_contract(0x06060010,&a,&e,&zero,&c,&ge,&display,1,1,0);
 CHECK(zr.missing==0&&zr.plan.profiles==PTV_GP_P0&&zr.ops==r.ops);
 CHECK(ptv_dg_alias_pair(&zero,&lo,&hi)&&lo==zero.fb+1020&&hi==lo+PTV_GE_LOW);
 CHECK(ptv_dg_contract(0x06060010,&a,&e,&zero,&c,&ge,&display,0,1,0).missing==PTV_DG_HOOK);
 CHECK(!a.ops);a.ops=r.ops;CHECK(ptv_ge_contract(&a,&r.plan,0x06060010,&v));a.ops=0;
 CHECK(ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,0,1,0).missing==PTV_DG_HOOK);
 CHECK(ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,0,0).missing==PTV_DG_POLICY);
 c.value[PTV_DC_ACTIVE]=PTV_GE_HIGH;CHECK(ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,0).missing==PTV_DG_RESOURCE);c.value[PTV_DC_ACTIVE]=PTV_GE_LOW;
 c.alias=3;CHECK(ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,0).missing==PTV_DG_RESOURCE);c.alias=7;
 c.value[PTV_DC_PHYSICAL]=PTV_GE_LOW;CHECK(!ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,0).ops);c.value[PTV_DC_PHYSICAL]=PTV_GE_HIGH;
 /* Sparse literal references of FIX17, same FIX13 measured modern profile. */
 e.stores[PTV_SR_DMA]=15;e.stores[PTV_SR_MODERN]=0;e.stores[PTV_SR_LEGACY]=1;
 e.loads[PTV_SR_EXT]=0x1ff;e.stores[PTV_SR_EXT]=0xff;
 CHECK(ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,0).ops);
 e.stores[PTV_SR_DMA]=0;
 CHECK(ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,0).ops);
 a.reads&=~PTV_R_SCANOUT;
 CHECK(ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,0).missing&PTV_DG_WRITES);
 a.reads|=PTV_R_SCANOUT;e.stores[PTV_SR_DMA]=4;
 ge.slot[PTV_GE_RESIZE].provider=1;CHECK(ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,0).missing==PTV_DG_ABI);ge.slot[PTV_GE_RESIZE].provider=0;
 a.reads&=~PTV_R_DMA_CLOCK;CHECK(ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,0).missing==PTV_DG_READ);a.reads|=PTV_R_DMA_CLOCK;
 v.clock_checked=0;CHECK(!ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,0).ops);
 v=view(1);r=ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,0);
 CHECK(!r.missing&&r.plan.profiles==PTV_GP_I7&&!r.experimental);
 memset(v.ext,0,7*sizeof(v.ext[0]));v.ext[7]=0x27;
 r=ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,0);
 CHECK(!r.missing&&r.plan.profiles==PTV_GP_I27&&r.experimental);
 v.ext[7]=0x47;CHECK(!ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,0).ops);
 v=view(0);v.pending=PTV_GE_OUT0;CHECK(!ptv_dg_alias_pair(&v,&lo,&hi));
 v=view(0);v.pfmt=3;CHECK(ptv_ge_base(&v)&&ptv_dg_alias_pair(&v,&lo,&hi)&&lo==v.fb+2044u&&hi==lo+PTV_GE_LOW);
 v=view(0);v.fmt=v.pfmt=3;v.raw=v.dma_raw=0;CHECK(ptv_dg_alias_pair(&v,&lo,&hi)&&lo==v.fb+2044u);
 v=view(0);v.bank=1;v.mask=9;v.g.xres=2160;v.g.realx=698;v.g.realy=480;v.g.shiftx=219;v.g.shifty=0;
 a.reads=PTV_R_LEGACY|PTV_R_CLOCK_ENABLE|PTV_R_DMA_CLOCK;e.stores[PTV_SR_LEGACY]=2;
 r=ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,0);
 CHECK(!r.missing&&r.experimental&&r.plan.legacy_paired&&r.ops==(PTV_A_L_GE|PTV_A_L_RESTORE));
 e.stores[PTV_SR_LEGACY]=1;CHECK(ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,0).missing==PTV_DG_WRITES);
 /* No literal store evidence is needed after live paired EXP08
  * preparation, but this must not substitute for any other proof. */
 e.stores[PTV_SR_DMA]=0;e.stores[PTV_SR_LEGACY]=0;
 CHECK(ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,0).missing==PTV_DG_WRITES);
 CHECK(ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,1).ops==(PTV_A_L_GE|PTV_A_L_RESTORE));
 a.reads&=~PTV_R_SCANOUT;CHECK(!ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,1).ops);a.reads|=PTV_R_SCANOUT;
 v.clock_checked=0;CHECK(!ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,1).ops);v.clock_checked=1;
 v.g.xres=2040;CHECK(!ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,1).ops);v.g.xres=2160;
 c.value[PTV_DC_PHYSICAL]=PTV_GE_LOW;CHECK(!ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,1,1).ops);c.value[PTV_DC_PHYSICAL]=PTV_GE_HIGH;
 CHECK(!ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,0,1,1).ops);
 CHECK(!ptv_dg_contract(0x06060010,&a,&e,&v,&c,&ge,&display,1,0,1).ops);
 printf("PASS %u driver GE scope/alias checks (synthetic, no device ID)\n",checks);
 return 0;
}
