#include <assert.h>
#include <stdio.h>
#include "../scaler_evidence.h"
static unsigned checks;
#define CHECK(x) do{assert(x);checks++;}while(0)
static uint32_t image[32];
static unsigned text_calls,mmio_calls,allowed=1,changed,split,read_fail,clock_flip;
static uintptr_t query(unsigned f,unsigned p,uint32_t nid,const char *m,const char *l){
 assert(f==PTV_F_LCDC&&p==4&&!strcmp(m,"sceLowIO_Driver")&&!strcmp(l,"sceLcdc_driver"));
 if(nid==ptv_api_desc[PTV_LCDC_SELECT].nid)return 0x88100000u;
 if(nid==ptv_api_desc[PTV_LCDC_REFRESH].nid)return 0x88100010u;
 return 0;
}
static int locate(uintptr_t a,PtvModuleRange *m){
 assert(a==0x88100000u||a==0x88100010u);
 memset(m,0,sizeof(*m));m->uid=changed?2:1;m->text_base=0x88100000u;m->text_size=sizeof(image);
 strcpy(m->name,"sceLowIO_Driver");return 1;
}
static int ok(void *ctx){(void)ctx;return allowed;}
static const PtvDriverIo driver={0,query,locate,ok,0};
static PtvAcGroup group(void){
 PtvAcGroup g={0};g.family=PTV_F_LCDC;g.roles=PTV_ABI_LCDC;
 g.slot[PTV_LCDC_SELECT]=(PtvAcSlot){0x88100000u,1,0x88100000u,sizeof(image),4,0};
 g.slot[PTV_LCDC_REFRESH]=(PtvAcSlot){0x88100010u,1,0x88100000u,sizeof(image),4,0};
 return g;
}
static int word(void *ctx,uint32_t a,uint32_t *v){
 (void)ctx;assert(a>=0x88100000u&&a<0x88100000u+sizeof(image));
 text_calls++;
 if(read_fail==1)return 0;
 if(read_fail==2)changed=1;
 *v=image[(a-0x88100000u)/4u];return 1;
}
static void api(void *ctx,PtvRecApi *a){
 (void)ctx;memset(a,0,sizeof(*a));a->v0=a->v1=5+(split&&mmio_calls);a->mode=0x2d2;a->w=480;a->h=272;
}
static int mmio(void *ctx,uint32_t a,uint32_t *v){
 (void)ctx;assert(a==0xbc100050u||a==0xbc100058u);
 mmio_calls++;*v=a==0xbc100050u?16u:1u<<18;
 if(clock_flip&&mmio_calls>=3)*v=0;
 return 1;
}
static const PtvRecIo sampler={0,api,0,mmio};
int main(void){
 /* LUI t0,BE14; LW t1,0(t0); SW t1,0x180(t0); LUI t0,... */
 uint32_t ins[]={0x3c08be14,0x8d090000,0xad090180,0x8d090100,
   0x35080100,0x8d090014,0x8d090184, /* now address = BE140284: not known */
   0x3c08bc10,0x8d090050,0x8d090058,0xad090060,
   0x3c08bc80,0x8d090100,0x8d090104,
   0x3c08be14,0x10000001,0x8d090008, /* branch invalidates */
   0x3c08be14,0x8d080104,0x8d090108, /* load overwrites base */
   0x3c08be15,0x2508ff00,0x8d090000, /* negative add, unlisted */
   0x3c08be14,0x25080180,0x8d090004}; /* ext offset */
 memcpy(image,ins,sizeof(ins));
 PtvAcGroup g=group();
 PtvScalerEvidence e=ptv_sr_scan(&g,&driver,word);
 CHECK(e.status==PTV_SR_COMPLETE&&e.bytes==sizeof(image)&&text_calls==32);
 CHECK(e.loads[PTV_SR_LEGACY]==1u);
 CHECK(e.loads[PTV_SR_MODERN]==(1u|2u|(1u<<4)));
 CHECK(e.loads[PTV_SR_EXT]==2u&&e.stores[PTV_SR_EXT]==1u);
 CHECK(e.loads[PTV_SR_DMA]==3u);
 CHECK(e.loads[PTV_SR_SYS]==3u&&e.stores[PTV_SR_SYS]==4u);
 CHECK(!mmio_calls&&ptv_sr_clock_scope(&e)==3);
 PtvScalerClocks c=ptv_sr_clock_observe(&e,&g,&driver,&sampler);
 CHECK(mmio_calls==4&&c.valid==3&&c.enabled==3&&c.signal==PTV_SIG_P_GAME);
 clock_flip=1;mmio_calls=0;c=ptv_sr_clock_observe(&e,&g,&driver,&sampler);
 CHECK(mmio_calls==4&&!c.valid&&!c.enabled);clock_flip=0;
 split=1;mmio_calls=0;c=ptv_sr_clock_observe(&e,&g,&driver,&sampler);
 CHECK(mmio_calls==4&&!c.valid);split=0;
 changed=1;mmio_calls=0;c=ptv_sr_clock_observe(&e,&g,&driver,&sampler);CHECK(!mmio_calls&&!c.valid);
 CHECK(ptv_sr_scan(&g,&driver,word).status==PTV_SR_NO_IDENTITY);changed=0;
 allowed=0;CHECK(ptv_sr_scan(&g,&driver,word).status==PTV_SR_NO_IDENTITY);
 allowed=1;read_fail=1;CHECK(ptv_sr_scan(&g,&driver,word).status==PTV_SR_CHANGED);
 read_fail=2;PtvScalerEvidence stale=ptv_sr_scan(&g,&driver,word);
 CHECK(stale.status==PTV_SR_CHANGED&&!stale.loads[PTV_SR_LEGACY]&&!stale.bytes);
 read_fail=0;changed=0;
 e.loads[PTV_SR_SYS]=4;mmio_calls=0;c=ptv_sr_clock_observe(&e,&g,&driver,&sampler);
 CHECK(!c.scope&&!c.valid&&!mmio_calls);
 e.loads[PTV_SR_SYS]=1;e.uid=2;c=ptv_sr_clock_observe(&e,&g,&driver,&sampler);
 CHECK(!c.valid&&!mmio_calls);
 g.roles=PTV_ROLE_BIT(PTV_LCDC_REFRESH);e=ptv_sr_scan(&g,&driver,word);
 CHECK(e.status==PTV_SR_COMPLETE&&e.select_off==UINT32_MAX&&e.refresh_off==16);
 printf("PASS scaler driver references and clock-only diagnostic: %u checks\n",checks);
 return 0;
}
