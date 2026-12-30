#include <assert.h>
#include <stdio.h>
#include "../ge_route.h"
static unsigned checks;
#define CHECK(x) do{assert(x);checks++;}while(0)
static const uint32_t FW=0x06060010u;
static PtvGeView fixture(unsigned profile){
 PtvGeView v={0};int inter=profile==PTV_GP_I7||profile==PTV_GP_I27||profile==PTV_GP_LEGACY_I;
 int legacy=profile==PTV_GP_LEGACY_P||profile==PTV_GP_LEGACY_I;
 v.g=(PtvGeometry){inter?0x6d1:0x2d2,480,272,1,720,inter?479:480,
  120,inter?103:104,480,272,0,480,272};
 v.bank=legacy?PTV_BANK_LEGACY:PTV_BANK_MODERN;
 v.mask=ptv_required_mask(v.bank);v.coherent=v.dma_agrees=1;v.v0=v.v1=10;
 v.ctrl=3;v.window=1;v.raw=v.dma_raw=2;v.fb=v.pending=v.dma=0x04044000;
 v.stride=v.pstride=v.dma_stride=512;v.fmt=v.pfmt=1;v.dma_width=480;
 const uint32_t ext[]={0,480,272,0x580,0x488,0xafc,0x910,inter?7u:0u,inter?3u:1u};
 memcpy(v.ext,ext,sizeof(ext));
 if(!inter){v.mask|=PTV_READ_SYS;v.clock_checked=1;v.clock_enable=0x07ad3601;}
 if(profile==PTV_GP_I27){memset(v.ext,0,7*sizeof(uint32_t));v.ext[7]=0x27;v.g.inx=v.g.iny=0;}
 if(legacy){
  v.g.xres=2160;v.g.yres=480;v.g.shiftx=219;v.g.shifty=0;
  v.g.realx=698;v.g.realy=480;memset(v.ext,0,sizeof(v.ext));
 }
 return v;
}
static PtvGeView owned(PtvGeView v,uint32_t dest){
 v.fb=v.pending=v.dma=dest;v.stride=v.pstride=v.dma_stride=768;
 v.fmt=v.pfmt=0;v.raw=v.dma_raw=1;return v;
}
int main(void){
 PtvAccessEvidence e={FW,0x00810000,FW,0x00810000,PTV_PROOF_LOCAL_REPLAY,1,
  PTV_R_ALL,PTV_A_L_GE|PTV_A_L_RESTORE|PTV_A_M_GE|PTV_A_M_RESTORE};
 PtvAccess a=ptv_access_issue(&e);
 PtvGePlan p={FW,PTV_PROOF_LOCAL_REPLAY,PTV_GP_ALL,PTV_GS_REQUIRED,PTV_GE_HIGH,1};
 PtvGeState s={1,1,1,1,PTV_GE_LOW,0,0,0,0,0,0};
 PtvGeView v=fixture(PTV_GP_I7),z=v;
 CHECK(2*PTV_GE_FRAME<=PTV_GE_ALIAS_OFF);
 CHECK(PTV_GE_ALIAS_OFF+4<=PTV_GE_LOW);
 CHECK(PTV_GE_OUT1+PTV_GE_FRAME<=PTV_GE_OUT0+PTV_GE_LOW);
 for(unsigned profile=1;profile<=16;profile<<=1){
  z=fixture(profile);
  CHECK(ptv_ge_profile(&z)==profile);
  CHECK(ptv_ge_base(&z));
  CHECK(ptv_ge_contract(&a,&p,FW,&z));
  CHECK(ptv_ge_gate(&a,&p,FW,&z,0,&s,PTV_GPH_RESIZE,0)==PTV_GE_OK);
 }
 #define REJECT(field,value) do{z=v;z.field=(value);CHECK(!ptv_ge_base(&z));}while(0)
 REJECT(coherent,0);REJECT(v1,11);REJECT(mr,1);REJECT(fr,1);REJECT(pr,1);
 REJECT(bank,0);REJECT(mask,3);REJECT(ctrl,2);REJECT(opposite,3);
 REJECT(g.mode,0xd1);REJECT(g.w,720);REJECT(g.h,503);
 REJECT(g.xres,698);REJECT(g.yres,480);REJECT(g.realx,698);REJECT(g.realy,480);
 REJECT(g.shiftx,119);REJECT(g.shifty,104);REJECT(g.enabled,1);REJECT(window,0);
 REJECT(ext[7],0x47);REJECT(ext[8],9);REJECT(ext[2],0);
 REJECT(dma_agrees,0);REJECT(fmt,4);REJECT(pfmt,4);REJECT(raw,0);REJECT(dma_raw,1);
 REJECT(stride,768);REJECT(pstride,768);REJECT(dma_stride,768);REJECT(dma_width,720);
 REJECT(fb,0);REJECT(fb,PTV_GE_OUT0);REJECT(pending,0x84000000u);
 REJECT(pending,0x04000004u);REJECT(dma,0x04000000u);
 z=v;z.pfmt=3;CHECK(ptv_ge_base(&z)&&!ptv_ge_contract(&a,&p,FW,&z));
 z.pending=PTV_GE_OUT0-512u*272u*2u;CHECK(!ptv_ge_base(&z));
 z=fixture(PTV_GP_P0);z.clock_checked=0;CHECK(!ptv_ge_base(&z));
 z=fixture(PTV_GP_P0);z.clock_enable=0;CHECK(!ptv_ge_base(&z));
 z=fixture(PTV_GP_P0);z.mask&=~PTV_READ_SYS;CHECK(ptv_ge_base(&z));z.clock_checked=0;CHECK(!ptv_ge_base(&z));
 /* FIX21 04g capture: complete progressive P0 registers, inactive
  * scaler with all six coefficient/input words zero, real DMA source. */
 PtvGeView p0=fixture(PTV_GP_P0),p0zero=p0;
 memset(p0zero.ext+1,0,6*sizeof(uint32_t));p0zero.g.inx=p0zero.g.iny=0;
 p0zero.clock_enable=0x07ad2601u;
 CHECK(ptv_ge_profile(&p0zero)==PTV_GP_P0&&ptv_ge_base(&p0zero));
 CHECK(ptv_ge_contract(&a,&p,FW,&p0zero));
 CHECK(ptv_ge_gate(&a,&p,FW,&p0zero,0,&s,PTV_GPH_RESIZE,0)==PTV_GE_OK);
 CHECK(ptv_ge_same_profile(&p0zero,&p0zero)&&!ptv_ge_same_profile(&p0,&p0zero));
 z=p0zero;z.ext[4]=0x488;CHECK(ptv_ge_base(&z)); /* inactive cached coefficients */
 z=p0zero;z.ext[0]=1;CHECK(!ptv_ge_base(&z));
 z=p0zero;z.g.enabled=1;CHECK(!ptv_ge_base(&z));
 z=p0zero;z.ext[7]=7;CHECK(!ptv_ge_base(&z));
 z=p0zero;z.ext[8]=3;CHECK(!ptv_ge_base(&z));
 z=p0zero;z.mask&=~PTV_READ_EXT;CHECK(!ptv_ge_base(&z));
 z=p0zero;z.clock_checked=0;CHECK(!ptv_ge_base(&z));
 z=p0zero;z.dma_agrees=0;CHECK(!ptv_ge_base(&z));
 z=p0zero;z.dma=0x0bbbc000;CHECK(!ptv_ge_base(&z));
 z=p0zero;z.pending=PTV_GE_OUT0;CHECK(!ptv_ge_base(&z));
 z=fixture(PTV_GP_I7);memset(z.ext+1,0,6*sizeof(uint32_t));CHECK(!ptv_ge_base(&z));
 z=fixture(PTV_GP_I27);z.ext[4]=1;CHECK(!ptv_ge_base(&z));
 z=fixture(PTV_GP_I27);z.ext[7]=0x67;CHECK(!ptv_ge_base(&z));
 for(unsigned fmt=0;fmt<4;fmt++){
  uint32_t limit=PTV_GE_OUT0-512u*272u*(fmt==3?4u:2u);
  CHECK(ptv_ge_game_source(limit,512,fmt));
  CHECK(ptv_ge_game_source(limit|0x40000000u,512,fmt));
  CHECK(!ptv_ge_game_source(limit+16,512,fmt));
  CHECK(!ptv_ge_game_source(limit|0x80000000u,512,fmt));
  CHECK(!ptv_ge_game_source(0x08800000,512,fmt));
  CHECK(ptv_ge_stream_source(0x08800000,512,fmt));
  CHECK(!ptv_ge_stream_source(0x0a000000,512,fmt));
  z=v;z.fmt=z.pfmt=fmt;z.raw=z.dma_raw=ptv_native_hw_format(fmt);
  CHECK(ptv_ge_base(&z));z.dma_raw^=1;CHECK(!ptv_ge_base(&z));
 }
 for(unsigned bit=1;bit<=PTV_GS_RESTORE;bit<<=1){
  PtvGePlan q=p;q.scope&=~bit;CHECK(!ptv_ge_contract(&a,&q,FW,&v));
 }
 PtvGePlan q=p;q.physical_bytes=PTV_GE_LOW;CHECK(!ptv_ge_contract(&a,&q,FW,&v));
 q=p;q.profiles=PTV_GP_I27;CHECK(!ptv_ge_contract(&a,&q,FW,&v));
 q=p;q.profiles|=32;CHECK(!ptv_ge_contract(&a,&q,FW,&v));
 q=p;q.proof=PTV_PROOF_DRIVER_VERIFIED;CHECK(!ptv_ge_contract(&a,&q,FW,&v));
 q=p;q.fw=0x06060110;CHECK(!ptv_ge_contract(&a,&q,FW,&v));
 q=p;q.legacy_paired=0;z=fixture(PTV_GP_LEGACY_I);CHECK(!ptv_ge_contract(&a,&q,FW,&z));
 PtvAccess bad=a;bad.ops&=~PTV_A_M_RESTORE;CHECK(!ptv_ge_contract(&bad,&p,FW,&v));
 bad=a;bad.ops&=~PTV_A_M_GE;CHECK(!ptv_ge_contract(&bad,&p,FW,&v));
 bad=a;bad.reads&=~PTV_R_SCANOUT;CHECK(!ptv_ge_contract(&bad,&p,FW,&v));
 bad=a;bad.proof=0;CHECK(!ptv_ge_contract(&bad,&p,FW,&v));
 #define G(phase,dest) ptv_ge_gate(&a,&p,FW,&v,&v,&s,phase,dest)
 CHECK(G(PTV_GPH_RESIZE,0)==PTV_GE_OK);
 CHECK(G(PTV_GPH_ALIAS,0)!=PTV_GE_OK);
 CHECK(G(PTV_GPH_BUFFER,PTV_GE_OUT0)!=PTV_GE_OK);
 CHECK(G(PTV_GPH_HOOK,0)!=PTV_GE_OK);
 CHECK(G(PTV_GPH_CLAIM,PTV_GE_OUT0)!=PTV_GE_OK);
 s.abi_current=0;CHECK(G(PTV_GPH_RESIZE,0)==PTV_GE_BAD_ABI);s.abi_current=1;
 s.idle=0;CHECK(G(PTV_GPH_RESIZE,0)!=PTV_GE_OK);s.idle=1;
 s.job_none=0;CHECK(G(PTV_GPH_RESIZE,0)!=PTV_GE_OK);s.job_none=1;
 s.running=0;CHECK(G(PTV_GPH_RESIZE,0)!=PTV_GE_OK);s.running=1;
 s.active_bytes=PTV_GE_HIGH;CHECK(G(PTV_GPH_ALIAS,0)!=PTV_GE_OK);
 s.expanded_ours=1;CHECK(G(PTV_GPH_ALIAS,0)==PTV_GE_OK);
 CHECK(G(PTV_GPH_BUFFER,PTV_GE_OUT0)!=PTV_GE_OK);
 s.alias_proven=1;CHECK(G(PTV_GPH_ALIAS,0)!=PTV_GE_OK);
 CHECK(G(PTV_GPH_BUFFER,PTV_GE_OUT0)==PTV_GE_OK);
 CHECK(G(PTV_GPH_BUFFER,PTV_GE_OUT1)==PTV_GE_OK);
 CHECK(G(PTV_GPH_BUFFER,PTV_GE_OUT0+16)!=PTV_GE_OK);
 s.verified_buffers=1;CHECK(G(PTV_GPH_HOOK,0)!=PTV_GE_OK);
 s.verified_buffers=3;CHECK(G(PTV_GPH_HOOK,0)==PTV_GE_OK);
 CHECK(G(PTV_GPH_CLAIM,PTV_GE_OUT0)!=PTV_GE_OK);
 s.hooks_ours=1;CHECK(G(PTV_GPH_HOOK,0)!=PTV_GE_OK);
 CHECK(G(PTV_GPH_CLAIM,PTV_GE_OUT0)!=PTV_GE_OK);
 s.vblank=1;CHECK(G(PTV_GPH_CLAIM,PTV_GE_OUT0)==PTV_GE_OK);
 s.held=1;CHECK(G(PTV_GPH_CLAIM,PTV_GE_OUT0)!=PTV_GE_OK);
 PtvGeWrites w;
 z=owned(v,PTV_GE_OUT0);
 #define W() ptv_ge_writes(&a,&p,FW,&z,&v,&s,PTV_GE_OUT0,&w)
 CHECK(W());CHECK(w.width_addr==0xbc800108u&&w.width_value==720);
 CHECK(w.window_addr==0xbe140104u&&w.window_value==0);
 z.pending=PTV_GE_OUT1;CHECK(!W());CHECK(!w.width_addr&&!w.window_addr);
 z=owned(v,PTV_GE_OUT0);z.dma_raw=2;CHECK(!W());
 z=owned(v,PTV_GE_OUT0);z.timing[3]=1;CHECK(!W());
 z=owned(v,PTV_GE_OUT0);z.ext[7]=0x27;CHECK(!W());
 z=owned(v,PTV_GE_OUT0);z.window=0;CHECK(!W());
 z=owned(v,PTV_GE_OUT0);z.dma_width=720;CHECK(!W());
 z=owned(v,PTV_GE_OUT0);s.vblank=0;CHECK(!W());s.vblank=1;
 s.held=0;CHECK(!W());s.held=1;
 s.abi_current=0;CHECK(!W());s.abi_current=1;
 s.expanded_ours=0;CHECK(!W());s.expanded_ours=1;
 v=p0zero;z=owned(v,PTV_GE_OUT0);
 CHECK(W());CHECK(w.width_addr==0xbc800108u&&w.window_addr==0xbe140104u);
 z.ext[4]=0x488;CHECK(!W()); /* the actual session tuple still matters */
 v=fixture(PTV_GP_LEGACY_I);z=owned(v,PTV_GE_OUT0);
 CHECK(W());CHECK(w.window_addr==0xbe140004u);
 /* Verified-driver software claim is legal away from VBlank; the
  * unchanged resource/profile and geometry-write fences remain mandatory. */
 PtvAccess da=a;da.proof=PTV_PROOF_DRIVER_VERIFIED;
 PtvGePlan dp=p;dp.proof=PTV_PROOF_DRIVER_VERIFIED;
 v=fixture(PTV_GP_P0);s.held=0;s.vblank=0;
 CHECK(ptv_ge_gate(&da,&dp,FW,&v,&v,&s,PTV_GPH_CLAIM,PTV_GE_OUT0)==PTV_GE_OK);
 s.hooks_ours=0;CHECK(ptv_ge_gate(&da,&dp,FW,&v,&v,&s,PTV_GPH_CLAIM,PTV_GE_OUT0)!=PTV_GE_OK);s.hooks_ours=1;
 s.job_none=0;CHECK(ptv_ge_gate(&da,&dp,FW,&v,&v,&s,PTV_GPH_CLAIM,PTV_GE_OUT0)!=PTV_GE_OK);s.job_none=1;
 z=v;z.v1++;CHECK(ptv_ge_gate(&da,&dp,FW,&z,&v,&s,PTV_GPH_CLAIM,PTV_GE_OUT0)!=PTV_GE_OK);
 z=owned(v,PTV_GE_OUT0);s.held=1;
 CHECK(!ptv_ge_writes(&da,&dp,FW,&z,&v,&s,PTV_GE_OUT0,&w));s.vblank=1;
 CHECK(ptv_ge_writes(&da,&dp,FW,&z,&v,&s,PTV_GE_OUT0,&w));
 printf("PASS %u recognized GE route checks (host only)\n",checks);
}
