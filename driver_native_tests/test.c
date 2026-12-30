#include <assert.h>
#include <stdio.h>
#include "../driver_native.h"
static unsigned checks;
#define CHECK(x) do{assert(x);checks++;}while(0)
static PtvAcGroup group(void){
 PtvAcGroup g={0};g.roles=PTV_ABI_LCDC;g.family=PTV_F_LCDC;
 g.slot[PTV_LCDC_SELECT]=(PtvAcSlot){0x88100100u,3,0x88100000u,4096,4,0};
 g.slot[PTV_LCDC_REFRESH]=(PtvAcSlot){0x88100180u,3,0x88100000u,4096,4,0};
 return g;
}
static PtvScalerEvidence evidence(void){
 PtvScalerEvidence e={0};e.status=PTV_SR_COMPLETE;e.base=0x88100000u;e.bytes=4096;
 e.uid=3;e.select_off=0x100;e.refresh_off=0x180;
 e.loads[PTV_SR_SYS]=3;e.stores[PTV_SR_LEGACY]=1;
 e.stores[PTV_SR_MODERN]=PTV_DN_BASIC_ANCHORS;e.stores[PTV_SR_EXT]=PTV_DN_EXT_REFS;
 e.loads[PTV_SR_DMA]=15;return e;
}
static PtvNativeView view(void){
 PtvNativeView v={0};v.g=(PtvGeometry){0x2d2,480,272,1,720,480,120,104,480,272,0,480,272};
 v.bank=2;v.mask=11;v.coherent=v.dma_match=1;v.vcount=20;
 v.clock_flags=1;v.raw=v.dma_raw=2;v.dma_width=480;
 v.fb=v.pending=0x04000000;v.stride=v.pstride=512;v.fmt=v.pfmt=1;return v;
}
int main(void){
 PtvScalerEvidence e=evidence();PtvAcGroup g=group();PtvScalerClocks k={3,3,16,1u<<18,3,PTV_SIG_P_GAME};
 PtvDriverNativeRead r=ptv_dn_read(0x06060010,&e,&k,&g);
 CHECK(!r.missing&&r.plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&!r.plan.permit.ops);
 CHECK(r.plan.permit.reads==(PTV_R_MODERN|PTV_R_LEGACY|PTV_R_CLOCK_ENABLE|PTV_R_DMA_CLOCK));
 CHECK(ptv_access_can_read(&r.plan.permit,0xbe14001cu)&&!ptv_access_can_read(&r.plan.permit,0xbc100060u));
 CHECK(ptv_access_can_read(&r.plan.permit,0xbc100050u));
 PtvNativeView v=view();
 unsigned ops=ptv_dn_ops(0x06060010,&r,&g,&v,1);
 CHECK(ops==(PTV_A_M_PRESET|PTV_A_M_REFRESH));
 CHECK(!ptv_dn_ops(0x06060010,&r,&g,&v,0));
 CHECK(ptv_dn_ops(0x06060110,&r,&g,&v,1)==ops);
 CHECK(!ptv_dn_ops(0x06050010,&r,&g,&v,1));
 v.dma_match=0;CHECK(!ptv_dn_ops(0x06060010,&r,&g,&v,1));v=view();
 v.bank=1;CHECK(!ptv_dn_ops(0x06060010,&r,&g,&v,1));v=view();
 v.g.mode=0x6d1;v.g.yres=479;v.g.shifty=103;v.display_flags=7;v.clock_flags=3;
 CHECK(!ptv_dn_ops(0x06060010,&r,&g,&v,1)); /* no late interlaced operation */
 v.g.mode=0xd1;v.g.w=720;v.g.h=503;v.g.yres=503;v.g.syncdiff=0;
 v.g.shiftx=v.g.shifty=0;v.g.realx=698;v.g.realy=480;v.display_flags=0;
 v.stride=v.pstride=768;v.dma_width=720;
 CHECK(ptv_dn_ops(0x06060010,&r,&g,&v,1)==PTV_A_M_PRESET);
 v=view();g.roles=PTV_ROLE_BIT(PTV_LCDC_SELECT);e.refresh_off=UINT32_MAX;
 r=ptv_dn_read(0x06060010,&e,&k,&g);CHECK(!r.missing&&!ptv_dn_ops(0x06060010,&r,&g,&v,1));
 g=group();e=evidence();e.stores[PTV_SR_EXT]&=~(1u<<8);
 r=ptv_dn_read(0x06060010,&e,&k,&g);
 CHECK(!r.missing&&r.plan.permit.reads==(PTV_R_LEGACY|PTV_R_BASIC_M|PTV_R_CLOCK_ENABLE|PTV_R_DMA_CLOCK));
 CHECK(!ptv_dn_ops(0x06060010,&r,&g,&v,1));
 /* Exact reference masks from FIX17 real trace, identity substituted. */
 e=evidence();e.loads[PTV_SR_LEGACY]=0;e.stores[PTV_SR_LEGACY]=1;
 e.loads[PTV_SR_MODERN]=e.stores[PTV_SR_MODERN]=0;
 e.loads[PTV_SR_EXT]=0x1ff;e.stores[PTV_SR_EXT]=0xff;
 e.loads[PTV_SR_DMA]=e.stores[PTV_SR_DMA]=15;e.loads[PTV_SR_SYS]=7;e.stores[PTV_SR_SYS]=4;
 r=ptv_dn_read(0x06060010,&e,&k,&g);
 CHECK(!r.missing&&ptv_access_can_sample_bank(&r.plan.permit,PTV_BANK_MODERN)&&!r.plan.permit.ops);
 e.loads[PTV_SR_DMA]=e.stores[PTV_SR_DMA]=0;
 r=ptv_dn_read(0x06060010,&e,&k,&g);
 CHECK(r.missing==PTV_DN_BANK&&(r.plan.permit.reads&PTV_R_BASIC_M)&&!(r.plan.permit.reads&PTV_R_SCANOUT)&&!r.plan.permit.ops);
 e.loads[PTV_SR_EXT]=e.stores[PTV_SR_EXT]=e.stores[PTV_SR_LEGACY]=0;
 r=ptv_dn_read(0x06060010,&e,&k,&g);CHECK(!r.plan.permit.reads);
 e=evidence();k.enabled=2;r=ptv_dn_read(0x06060010,&e,&k,&g);CHECK(!r.plan.permit.reads&&(r.missing&PTV_DN_CLOCK));
 k.enabled=3;e.uid++;r=ptv_dn_read(0x06060010,&e,&k,&g);CHECK(!r.plan.permit.reads);
 e=evidence();e.stores[PTV_SR_LEGACY]=PTV_DN_BASIC_ANCHORS;r=ptv_dn_read(0x06060010,&e,&k,&g);
 CHECK(!r.missing&&(r.plan.permit.reads&PTV_R_LEGACY)==PTV_R_LEGACY);
 g.slot[PTV_LCDC_REFRESH].address=g.slot[PTV_LCDC_SELECT].address;
 CHECK(!ptv_dn_ops(0x06060010,&r,&g,&v,1));
 printf("PASS driver-native contract %u checks (no device ID, synthetic evidence)\n",checks);
 return 0;
}
