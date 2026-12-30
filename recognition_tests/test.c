#include <stdio.h>
#include <assert.h>
#include "../recognition.h"
static unsigned checks;
#define CHECK(x) do{assert(x);checks++;}while(0)
typedef struct {
 PtvRecApi api;
 uint32_t basic[16],ext[9],sys[2],dma[4],ctrl_l,ctrl_m;
 unsigned reads,api_calls,ctrl_l_reads,ctrl_m_reads,dma_reads,legacy_body,modern_body;
 unsigned clock_reads,clock_select_reads,ext_reads,fail_at,vcount_change_at;
 unsigned bus_reads,bus_off_at;
 unsigned end_mode_change,end_fb_change,ctrl_change,clock_change;
 uint32_t first_addr;
} Fixture;
static Fixture fixture(int inter){
 Fixture f={0};
 /* User's FIX13 physical 04g trace:
    run_0028BD64 ROW 00265B05 (interlace)
    run_002890C1 ROW 0021308E (progressive). */
 const uint32_t b[]={3,1,2,0x3d,0x3d,0x10,720,6,0x1e,9,480,104,120,480,272,1};
 const uint32_t e[]={0,480,272,0x580,0x488,0xafc,0x910,0,1};
 memcpy(f.basic,b,sizeof(b));memcpy(f.ext,e,sizeof(e));
 f.api=(PtvRecApi){0x102,0x102,0,0x2d2,480,272,0,0x04000000,512,1,0,0x04000000,512,1};
 f.ctrl_m=3;f.sys[0]=0x07ad3601;f.sys[1]=0x01330476;
 f.dma[0]=0x04000000;f.dma[1]=2;f.dma[2]=480;f.dma[3]=512;
 if(inter){f.api.v0=f.api.v1=0x94;f.api.mode=0x6d1;f.basic[9]=10;f.basic[10]=479;f.basic[11]=103;f.ext[7]=7;f.ext[8]=3;}
 return f;
}
static void get_api(void *ctx,PtvRecApi *a){
 Fixture *f=ctx;*a=f->api;
 if(++f->api_calls>1){
  if(f->end_mode_change)a->mode=0x6d1;
  if(f->end_fb_change)a->fb^=0x44000;
 }
}
static uint32_t get_vcount(void *ctx){
 Fixture *f=ctx;
 return f->api.v0+(f->vcount_change_at&&f->reads>=f->vcount_change_at);
}
static int read32(void *ctx,uint32_t addr,uint32_t *out){
 Fixture *f=ctx;if(!f->reads)f->first_addr=addr;f->reads++;
 if(f->fail_at&&f->reads==f->fail_at)return 0;
 switch(addr){
 case 0xbe140000u:*out=f->ctrl_l+(++f->ctrl_l_reads>1&&f->ctrl_change);return 1;
 case 0xbe140100u:*out=f->ctrl_m;f->ctrl_m_reads++;return 1;
 case 0xbc100050u:*out=(++f->bus_reads>=f->bus_off_at&&f->bus_off_at)?0:16;return 1;
 case 0xbc100058u:*out=f->sys[0];if(++f->clock_reads>1&&f->clock_change)*out&=~0x40000u;return 1;
 case 0xbc100060u:*out=f->sys[1];f->clock_select_reads++;return 1;
 }
 for(unsigned i=1;i<16;i++){
  if(addr==0xbe140100u+ptv_rec_basic_offsets[i]){f->modern_body++;*out=f->basic[i];return 1;}
  if(addr==0xbe140000u+ptv_rec_basic_offsets[i]){f->legacy_body++;*out=f->basic[i];return 1;}
 }
 for(unsigned i=0;i<9;i++)if(addr==0xbe140000u+ptv_rec_ext_offsets[i]){
  f->ext_reads++;*out=f->ext[i];return 1;
 }
 for(unsigned i=0;i<4;i++)if(addr==0xbc800100u+4*i){f->dma_reads++;*out=f->dma[i];return 1;}
 assert(!"unexpected MMIO address");return 0;
}
static PtvRecognition capture(Fixture *f,const PtvRecPlan *p){
 PtvRecognition r;PtvRecIo io={f,get_api,get_vcount,read32};
 ptv_recognize(p,&io,&r);return r;
}
int main(void){
 PtvAccessEvidence e={0x06060010,0x00810000,0x06060010,0x00810000,
  PTV_PROOF_LOCAL_REPLAY,1,PTV_R_MODERN|PTV_R_CLOCK_ENABLE|PTV_R_CLOCK_SELECT,0};
 PtvRecPlan p={ptv_access_issue(&e),PTV_MODE_D1|PTV_MODE_D2|PTV_MODE_6D1|PTV_MODE_2D2,
  PTV_MODE_2D2,PTV_MODE_2D2,0,0,0};
 Fixture f=fixture(0);PtvRecognition r=capture(&f,&p);
 CHECK(r.reason==PTV_REC_OK&&r.coherent&&r.valid_mask==15&&r.active_bank==2);
 CHECK(r.dma_agrees&&r.clock_checked&&r.sys[0]==0x07ad3601);
 CHECK(f.first_addr==0xbc100058u&&f.clock_reads==2&&f.clock_select_reads==1);
 CHECK(!f.legacy_body&&f.modern_body==15&&f.ext_reads==9&&f.dma_reads==4);
 CHECK(f.ctrl_l_reads==2&&f.ctrl_m_reads==2&&f.api_calls==2);
 f=fixture(1);r=capture(&f,&p);
 CHECK(r.reason==PTV_REC_OK&&r.valid_mask==11&&r.dma_agrees&&r.basic[10]==479);
 CHECK(!f.clock_reads&&!f.clock_select_reads&&f.first_addr==0xbe140000u);
 CHECK(r.ext[7]==7);
 /* 09g observed I27 is recognized as a signal, not new GE permission. */
 f=fixture(1);f.ext[7]=0x27;r=capture(&f,&p);
 CHECK(r.reason==PTV_REC_OK&&r.ext[7]==0x27&&!p.permit.ops);
 f=fixture(0);PtvRecPlan q=p;q.permit=(PtvAccess){0};r=capture(&f,&q);
 CHECK(r.reason==PTV_REC_SCOPE&&!f.reads&&!r.valid_mask);
 f=fixture(0);f.api.mr=1;r=capture(&f,&p);CHECK(r.reason==PTV_REC_API&&!f.reads);
 f=fixture(0);f.api.fr=1;r=capture(&f,&p);CHECK(r.reason==PTV_REC_API&&!f.reads);
 f=fixture(0);f.api.pr=1;r=capture(&f,&p);CHECK(r.reason==PTV_REC_API&&!f.reads);
 f=fixture(0);f.api.v1++;r=capture(&f,&p);CHECK(r.reason==PTV_REC_API&&!f.reads);
 f=fixture(0);f.api.mode=0;r=capture(&f,&p);CHECK(r.reason==PTV_REC_MODE&&!f.reads);
 f=fixture(0);f.api.w=720;r=capture(&f,&p);CHECK(r.reason==PTV_REC_MODE&&!f.reads);
 f=fixture(1);q=p;q.read_modes=PTV_MODE_2D2;r=capture(&f,&q);CHECK(r.reason==PTV_REC_SCOPE&&!f.reads);
 f=fixture(0);q=p;q.permit.reads&=~PTV_R_CLOCK_ENABLE;r=capture(&f,&q);CHECK(r.reason==PTV_REC_SCOPE&&!f.reads);
 f=fixture(0);q=p;q.permit.reads&=~PTV_R_CLOCK_SELECT;r=capture(&f,&q);CHECK(r.reason==PTV_REC_SCOPE&&!f.reads);
 f=fixture(0);q=p;q.permit.proof=PTV_PROOF_NONE;r=capture(&f,&q);CHECK(r.reason==PTV_REC_SCOPE&&!f.reads);
 f=fixture(0);q=p;q.clock_modes=0;r=capture(&f,&q);CHECK(r.reason==PTV_REC_SCOPE&&!f.reads);
 f=fixture(0);f.sys[0]&=~0x40000u;r=capture(&f,&p);CHECK(r.reason==PTV_REC_CLOCK&&f.reads==1&&!f.ctrl_m_reads);
 f=fixture(0);f.ctrl_l=3;r=capture(&f,&p);CHECK(r.reason==PTV_REC_BANK&&!f.modern_body&&!f.dma_reads);
 f=fixture(0);f.ctrl_m=0;r=capture(&f,&p);CHECK(r.reason==PTV_REC_BANK&&!f.dma_reads);
 f=fixture(0);f.ctrl_l=3;f.ctrl_m=0;r=capture(&f,&p);CHECK(r.reason==PTV_REC_SCOPE&&r.candidate_bank==1&&!r.read_bank&&!f.legacy_body);
 f=fixture(0);q=p;q.locked_bank=1;r=capture(&f,&q);CHECK(r.reason==PTV_REC_LOCK&&r.candidate_bank==2&&!r.read_bank&&!f.modern_body);
 f=fixture(1);q=p;q.permit.reads=PTV_R_CONTROLS;r=capture(&f,&q);CHECK(r.reason==PTV_REC_SCOPE&&f.reads==2&&!f.modern_body);
 f=fixture(0);f.basic[6]=640;r=capture(&f,&p);CHECK(r.reason==PTV_REC_TIMING&&!f.dma_reads&&!r.valid_mask);
 f=fixture(0);f.fail_at=8;r=capture(&f,&p);CHECK(r.reason==PTV_REC_READ&&!r.valid_mask&&!f.dma_reads);
 f=fixture(0);f.vcount_change_at=6;r=capture(&f,&p);CHECK(r.reason==PTV_REC_SPLIT&&!r.valid_mask&&!f.dma_reads);
 f=fixture(0);f.ctrl_change=1;r=capture(&f,&p);CHECK(r.reason==PTV_REC_SPLIT&&!r.active_bank&&r.observed_mask==15&&!r.valid_mask);
 f=fixture(0);f.clock_change=1;r=capture(&f,&p);CHECK(r.reason==PTV_REC_CLOCK&&!r.valid_mask);
 f=fixture(0);f.end_mode_change=1;r=capture(&f,&p);CHECK(r.reason==PTV_REC_SPLIT&&!r.valid_mask);
 f=fixture(0);f.end_fb_change=1;r=capture(&f,&p);CHECK(r.reason==PTV_REC_SPLIT&&!r.valid_mask);
 f=fixture(0);f.dma[1]=1;r=capture(&f,&p);CHECK(r.coherent&&!r.dma_agrees);
 f=fixture(0);f.dma[0]^=0x44000;r=capture(&f,&p);CHECK(r.coherent&&!r.dma_agrees);
 f=fixture(0);f.dma[3]=768;r=capture(&f,&p);CHECK(r.coherent&&!r.dma_agrees);
 /* Legacy body only with legacy-specific permissions. */
 f=fixture(1);q=p;q.permit.reads=PTV_R_LEGACY;f.ctrl_l=3;f.ctrl_m=0;f.basic[6]=2160;f.basic[10]=480;
 r=capture(&f,&q);CHECK(r.reason==PTV_REC_OK&&r.active_bank==1&&r.valid_mask==9);
 CHECK(f.legacy_body==15&&!f.modern_body&&!f.ext_reads);
 /* Independent driver plan: bus and LCDC clock both live, neither
  * opposite body nor generic clock-select touched. */
 q=p;q.permit=(PtvAccess){PTV_R_MODERN|PTV_R_CLOCK_ENABLE|PTV_R_DMA_CLOCK,0,PTV_PROOF_DRIVER_VERIFIED};
 q.clock_modes=q.read_modes;q.clock_select_modes=0;
 f=fixture(0);r=capture(&f,&q);CHECK(r.coherent&&r.dma_agrees&&f.bus_reads==3&&!f.clock_select_reads&&!f.legacy_body);
 f=fixture(0);f.bus_off_at=1;r=capture(&f,&q);CHECK(r.reason==PTV_REC_CLOCK&&!f.ctrl_l_reads);
 f=fixture(0);f.bus_off_at=2;r=capture(&f,&q);CHECK(r.reason==PTV_REC_CLOCK&&!f.dma_reads);
 f=fixture(0);f.bus_off_at=3;r=capture(&f,&q);CHECK(r.reason==PTV_REC_CLOCK&&!r.valid_mask);
 f=fixture(0);q.permit.reads&=~PTV_R_EXT;r=capture(&f,&q);CHECK(r.reason==PTV_REC_SCOPE&&r.candidate_bank==2&&f.modern_body==15&&!f.ext_reads&&!f.dma_reads&&r.observed_mask==PTV_READ_BASIC&&!r.valid_mask&&!r.coherent);
 f=fixture(0);q.permit.reads|=PTV_R_EXT;q.permit.reads&=~PTV_R_SCANOUT;r=capture(&f,&q);
 CHECK(r.reason==PTV_REC_SCOPE&&f.modern_body==15&&f.ext_reads==9&&!f.dma_reads&&r.observed_mask==(PTV_READ_BASIC|PTV_READ_EXT)&&!r.valid_mask&&!r.coherent);
 f=fixture(0);q.permit.reads|=PTV_R_LEGACY;r=capture(&f,&q);
 CHECK(r.coherent&&r.active_bank==PTV_BANK_MODERN&&f.modern_body==15&&!f.legacy_body);
 f=fixture(0);f.ctrl_l=3;f.ctrl_m=0;f.basic[6]=2160;r=capture(&f,&q);
 CHECK(r.coherent&&r.active_bank==PTV_BANK_LEGACY&&f.legacy_body==15&&!f.modern_body&&!f.ext_reads);
 /* FIX11 05g real API row (no MMIO recorded); use as a recognition
  * replay. A partial driver map is a new synthetic observation scenario,
  * not a claim that these internal values were measured on 05g. */
 f=fixture(0);f.api=(PtvRecApi){0x208,0x208,0,0x2d2,480,272,0,0x04044000,512,1,0,0x04044000,512,1};
 f.dma[0]=f.api.fb;
 r=capture(&f,NULL);CHECK(r.reason==PTV_REC_SCOPE&&!f.reads&&!r.valid_mask);
 q.permit.reads=PTV_R_CONTROLS|PTV_R_BASIC_M|PTV_R_CLOCK_ENABLE|PTV_R_DMA_CLOCK;
 q.diag_ext=0x101;q.diag_dma=5;
 r=capture(&f,&q);CHECK(r.reason==PTV_REC_SCOPE&&!r.valid_mask&&!r.coherent&&
   r.basic_words==0xffff&&r.ext_words==0x101&&r.dma_words==5&&f.ext_reads==2&&f.dma_reads==2);
 CHECK(r.ext[8]==1&&r.dma[0]==f.api.fb&&r.dma[2]==480&&!r.dma[3]&&r.bus==16);
 f=fixture(0);f.bus_off_at=2;r=capture(&f,&q);CHECK(r.reason==PTV_REC_CLOCK&&r.ext_words==0x101&&!r.dma_words&&!r.coherent);
 f=fixture(0);f.ctrl_l=3;f.ctrl_m=3;r=capture(&f,&q);CHECK(r.reason==PTV_REC_BANK&&!r.basic_words&&!r.ext_words&&!r.dma_words);
 printf("PASS %u recognition checks (including FIX13 measured signal replay)\n",checks);
 return 0;
}
