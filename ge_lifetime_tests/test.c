#include <assert.h>
#include <stdio.h>
#include "../ge_lifetime.h"
static unsigned checks;
#define CHECK(x) do{assert(x);checks++;}while(0)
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

static void stable(PtvGeLife *s,PtvGeView *v,uint32_t *t){
 for(unsigned j=0;j<16;j++){
  *t+=16667;v->v0++;v->v1=v->v0;
  /* Ordinary DMA/front-buffer flips are NOT material changes. */
  v->fb=v->dma=v->pending=j%2?0x04044000u:0x04000000u;
  ptv_gl_observe(s,v,*t);
 }
 CHECK(s->ready);
}
static PtvAutoInput input(PtvGeLife *s,unsigned now){
 PtvAutoInput i={0};
 i.now=now;i.signal_epoch=s->epoch;i.capability_epoch=1;
 i.running=i.observer_ok=i.game_context=i.inputs_valid=i.retired=i.log_available=i.ge_grant=1;
 i.coherent=i.epoch_valid=s->ready;i.ge_ready=s->ready&&s->kind==PTV_GL_BASE;i.policy=PTV_GE_ONLY;
 return i;
}
int main(void){
 PtvGeLife s={0};PtvGeView v=fixture(PTV_GP_P0),z;uint32_t t=1000000;
 CHECK(ptv_known_ge(3,0x00810000,&v,0,0)==4);
 CHECK(!ptv_known_ge(3,0x00810000,&v,0,1));
 CHECK(!ptv_known_ge(8,0x00820000,&v,0,0));
 PtvGeView old=fixture(PTV_GP_LEGACY_I);
 CHECK(ptv_known_ge(2,0x00600000,&old,1,0)==3);
 CHECK(!ptv_known_ge(2,0x00600000,&old,0,0));
 PtvGeLife known={0};known.dedicated=3;
 for(unsigned k=1;k<=3;k++){
  old.v0=old.v1=k;ptv_gl_observe(&known,&old,k*16667);
  CHECK(!!ptv_gl_fresh(&known,&old,k*16667)==(k==3));
 }
 PtvAutonomy a;ptv_auto_init(&a);
 for(unsigned j=0;j<32;j++){t+=8000;ptv_gl_observe(&s,&v,t);}
 CHECK(!s.ready&&s.count==1&&!s.epoch);
 stable(&s,&v,&t);CHECK(s.epoch==1&&ptv_gl_fresh(&s,&v,t));
 z=v;z.v1++;CHECK(!ptv_gl_fresh(&s,&z,t));
 ptv_gl_observe(&s,&z,t);CHECK(!s.ready&&s.epoch==1);
 stable(&s,&v,&t);CHECK(s.epoch==1);
 CHECK(!ptv_gl_fresh(&s,&v,t+PTV_GL_MAX_GAP_US+1));
 PtvAutoInput i=input(&s,t);i.ge_grant=0;
 CHECK(ptv_auto_next(&a,&i).action==PTV_AUTO_OBSERVE);
 CHECK(!a.ge_attempts);
 i.ge_grant=1;i.log_available=0;
 CHECK(ptv_auto_next(&a,&i).action==PTV_AUTO_GE_TRY&&a.ge_attempts==1);
 i.log_available=1;
 CHECK(!ptv_auto_ge_cancel(&a,0,t));
 CHECK(ptv_auto_ge_cancel(&a,1,t)&&!a.ge_attempts&&!a.ge_cleanup);
 CHECK(ptv_auto_next(&a,&i).action!=PTV_AUTO_GE_TRY);
 for(unsigned j=0;j<3;j++){
  i.now+=4000000;
  CHECK(ptv_auto_next(&a,&i).action==PTV_AUTO_GE_TRY);
  CHECK(ptv_auto_ge_done(&a,1,0,i.now));
 }
 i.now+=a.ge_wait-1;
 CHECK(ptv_auto_next(&a,&i).action!=PTV_AUTO_GE_TRY&&a.ge_attempts==3);
 /* A short split/blank and a same-mode return cannot reset cooldown. */
 z=v;z.coherent=0;ptv_gl_observe(&s,&z,t);stable(&s,&v,&t);
 i.signal_epoch=s.epoch;
 CHECK(ptv_auto_next(&a,&i).action!=PTV_AUTO_GE_TRY&&a.ge_attempts==3);
 i.now++;
 CHECK(ptv_auto_next(&a,&i).action==PTV_AUTO_GE_TRY&&a.ge_attempts==4);
 CHECK(ptv_auto_ge_done(&a,1,0,i.now));
 /* A stable menu then base is genuinely a new signal epoch. */
 z=v;z.g.mode=0xd2;z.g.w=720;z.g.h=480;z.coherent=0;
 for(unsigned j=0;j<3;j++){t+=50000;z.v0++;z.v1=z.v0;ptv_gl_observe(&s,&z,t);}
 CHECK(s.ready&&s.kind==PTV_GL_MENU&&s.epoch==2);
 stable(&s,&v,&t);CHECK(s.epoch==3);
 i.signal_epoch=s.epoch;i.now+=1000000u;
 CHECK(ptv_auto_next(&a,&i).action==PTV_AUTO_GE_TRY);
 CHECK(ptv_auto_ge_done(&a,0,1,i.now)&&a.ge_cleanup);
 i.signal_epoch++;i.capability_epoch++;i.log_available=0;i.retired=0;
 CHECK(ptv_auto_next(&a,&i).action==PTV_AUTO_RETIRE);
 CHECK(!ptv_auto_retired(&a,0,i.now));
 CHECK(ptv_auto_retired(&a,1,i.now));
 i.retired=i.log_available=1;i.now+=4000000;
 CHECK(ptv_auto_next(&a,&i).action==PTV_AUTO_GE_TRY);
 CHECK(ptv_auto_ge_done(&a,1,1,i.now)&&!a.ge_attempts&&a.ge_wait==100000);
 i.now+=99999;CHECK(ptv_auto_next(&a,&i).action!=PTV_AUTO_GE_TRY);
 i.now++;CHECK(ptv_auto_next(&a,&i).action==PTV_AUTO_GE_TRY);
 CHECK(ptv_auto_ge_done(&a,1,0,i.now));
 a.native_latch=1;i.now+=4000000;i.signal_epoch++;
 CHECK(ptv_auto_next(&a,&i).action==PTV_AUTO_MONITOR);
 /* A new stable profile, not a vcount or wall clock, changes epoch. */
 z=fixture(PTV_GP_I7);stable(&s,&z,&t);CHECK(s.epoch==4);
 z.timing[0]++;ptv_gl_observe(&s,&z,t);CHECK(!s.ready&&s.epoch==4);
 stable(&s,&z,&t);CHECK(s.epoch==5);
 t+=PTV_GL_MAX_GAP_US+1;ptv_gl_observe(&s,&z,t);CHECK(!s.ready&&s.count==1&&s.epoch==5);
 stable(&s,&z,&t);
 for(unsigned j=0;j<51;j++){t+=10000;ptv_gl_observe(&s,&z,t);}
 CHECK(!s.ready&&!ptv_gl_fresh(&s,&z,t)&&s.epoch==5);
 PtvGeLife warm={0};v=fixture(PTV_GP_P0);t=1000000;stable(&warm,&v,&t);
 ptv_gl_warm_retired(&warm,0,t,7);CHECK(!warm.warm);
 ptv_gl_warm_retired(&warm,1,t,7);CHECK(warm.warm&&ptv_gl_warm_match(&warm,&v,t));
 ptv_gl_reset(&warm);CHECK(!ptv_gl_fresh(&warm,&v,t));
 for(unsigned j=0;j<8;j++){
  t+=16667;v.v0++;v.v1=v.v0;ptv_gl_observe(&warm,&v,t);
  CHECK(warm.ready==(j==7));
 }
 CHECK(ptv_gl_fresh(&warm,&v,t)&&warm.count==8);
 z=fixture(PTV_GP_I7);CHECK(!ptv_gl_warm_match(&warm,&z,t));
 z=v;z.fmt=z.pfmt=3;z.raw=z.dma_raw=0;CHECK(ptv_gl_warm_match(&warm,&z,t));
 ptv_gl_warm_validate(&warm,t,8);CHECK(!warm.warm&&!ptv_gl_fresh(&warm,&v,t));
 ptv_gl_reset(&warm);stable(&warm,&v,&t);
 ptv_gl_warm_retired(&warm,1,t,8);
 ptv_gl_warm_validate(&warm,t+PTV_GL_WARM_TTL_US,8);CHECK(!warm.warm);
 PtvGeLife mixed={0};v=fixture(PTV_GP_P0);
 for(unsigned j=0;j<32;j++){
  t+=16667;v.v0++;v.v1=v.v0;v.fmt=j%2?1:3;v.pfmt=j%2?3:1;
  v.raw=v.dma_raw=ptv_native_hw_format(v.fmt);ptv_gl_observe(&mixed,&v,t);
 }
 CHECK(mixed.ready&&mixed.epoch==1&&mixed.fmt_mask==10&&mixed.pfmt_mask==10&&ptv_gl_fresh(&mixed,&v,t));
 v.pfmt=4;ptv_gl_observe(&mixed,&v,t);CHECK(!mixed.ready&&mixed.epoch==1);
 printf("PASS GE lifetime checks=%u\n",checks);return 0;
}
