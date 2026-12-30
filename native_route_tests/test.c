#include <assert.h>
#include <stdio.h>
#include "../native_route.h"
#include "../local_replay.h"
static unsigned tests;
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1;}tests++;}while(0)
enum { F_NONE,F_BAD_FLAGS,F_LATE_REGISTRY,F_BIND_FAIL,F_SELECT_ERROR,F_REFRESH_ERROR,
 F_NO_EFFECT,F_WRONG_ASPECT,F_REFRESH_BIND_FAIL,F_FORMAT_CHANGE,F_SWITCH_LCD,
 F_BAD_RAW,F_FROZEN,F_SPLIT,F_CLOCK,F_EXPIRED_BIND,F_STOP,F_WRONG_SHIFT,F_LOST_SCALED };
typedef struct {
 unsigned t,game_at,select_count,refresh_count,selected_at,refresh_at,duration;
 int post27;
 int inter,aspect,fault,initial_scaled,select_scales,preset,format,done;
 unsigned prepared,events,denied;
} Sim;
static Sim sim(int inter,int aspect,int fault){
 Sim s={0};s.t=380000;s.game_at=1900000;s.inter=inter;s.aspect=aspect;s.fault=fault;s.format=1;return s;
}
static uint32_t elapsed(void *x){return ((Sim*)x)->t;}
static int running(void *x){Sim*s=x;return !(s->fault==F_STOP&&s->t>2000000u);}
static void capture(void *x,PtvNativeView *v){
 Sim*s=x;memset(v,0,sizeof(*v));
 int menu=s->t<s->game_at;
 v->bank=2;v->mask=11;v->coherent=v->dma_match=1;v->vcount=s->fault==F_FROZEN?5:s->t/16667;
 v->g.mode=menu?(s->inter?0xd1:0xd2):(s->inter?0x6d1:0x2d2);
 v->g.w=menu?720:480;v->g.h=menu?(s->inter?503:480):272;
 v->g.xres=720;v->g.yres=s->inter?(menu?503:479):480;
 v->g.syncdiff=menu?0:1;v->g.shiftx=menu?0:120;v->g.shifty=menu?0:(s->inter?103:104);
 v->g.realx=menu&&s->inter?698:480;v->g.realy=menu&&s->inter?480:272;
 v->g.enabled=0;v->g.inx=480;v->g.iny=272;
 v->display_flags=s->inter&&!menu?7:0;v->clock_flags=s->inter?3:1;
 v->stride=v->pstride=menu?768:512;v->dma_width=menu?720:480;
 v->fb=v->pending=0x04000000;v->fmt=v->pfmt=menu?3:s->format;
 if(s->fault==F_FORMAT_CHANGE&&s->refresh_at&&!s->refresh_count)v->fmt=v->pfmt=3;
 v->raw=v->dma_raw=(uint32_t)ptv_native_hw_format(v->fmt);
 int scaled=s->initial_scaled||(s->inter&&s->select_count&&!menu)||
   (!s->inter&&((s->select_count&&s->select_scales)||s->refresh_count));
 if(scaled&&!menu&&s->fault!=F_NO_EFFECT){
  unsigned h=(s->initial_scaled?s->aspect==1:s->preset==1)?360:480;
  if(s->fault==F_WRONG_ASPECT)h=h==480?360:480;
  v->g.enabled=1;v->g.realx=698;v->g.realy=h;
  v->g.shiftx=s->fault==F_WRONG_SHIFT?12:11;v->g.shifty=h==360?(s->inter?59:60):0;
 }
 if(s->post27&&!menu)v->display_flags=0x27;
 if(s->fault==F_BAD_FLAGS)v->display_flags=0x27;
 if(s->fault==F_BAD_RAW)v->raw^=1;
 if(s->fault==F_SPLIT)v->coherent=0;
 if(s->fault==F_CLOCK)v->clock_flags=9;
 if(s->fault==F_SWITCH_LCD&&s->select_count){v->g.mode=0;v->coherent=0;}
 if(s->fault==F_LOST_SCALED&&s->t>=s->game_at+100000u){v->g.mode=0;v->coherent=0;}
}
static int aspect(void*x){Sim*s=x;if(s->fault==F_LATE_REGISTRY)s->t+=300000u;return s->aspect;}
static int prepare(void*x,unsigned op){
 Sim*s=x;s->prepared++;
 if(s->fault==F_BIND_FAIL)return 0;
 if(s->fault==F_EXPIRED_BIND)s->t+=PTV_NATIVE_STARTUP_US;
 if(op==PTV_A_M_REFRESH){
  if(s->fault==F_REFRESH_BIND_FAIL)return 0;
  s->refresh_at=s->t;
 }
 return 1;
}
static int select_fn(void*x,int p){
 Sim*s=x;assert(!s->select_count);s->select_count++;s->preset=p;
 if(s->inter)assert(s->t<=PTV_NATIVE_EARLY_US&&s->t<s->game_at);
 s->t+=s->duration;s->selected_at=s->t;
 return s->fault==F_SELECT_ERROR?-1:0;
}
static int refresh(void*x,int fmt){
 Sim*s=x;assert(!s->inter&&s->select_count==1&&!s->refresh_count);
 assert(s->t-s->selected_at>=PTV_NR_REFRESH_US&&fmt==ptv_native_hw_format(s->format));
 s->refresh_count++;s->t+=s->duration;
 return s->fault==F_REFRESH_ERROR?-1:0;
}
static void delay(void*x,unsigned us){((Sim*)x)->t+=us;}
static void event(void*x,unsigned ev,const PtvNativeView*v,int value,int rc){
 Sim*s=x;(void)v;(void)value;(void)rc;s->events++;
 if(ev==PTV_NR_DENIED)s->denied++;
 if(ev==PTV_NR_DONE)s->done++;
}
static PtvNativeResult run(Sim*s,unsigned ops){
 PtvAccess p={PTV_R_MODERN,ops,PTV_PROOF_LOCAL_REPLAY};
 PtvNativeIo io={s,elapsed,running,capture,aspect,prepare,select_fn,refresh,delay,event};
 return ptv_native_route(&p,&io,s->t<s->game_at?(s->inter?0xd1:0xd2):(s->inter?0x6d1:0x2d2));
}
int main(void){
 /* FIX27 issue #1 measured 09g views. No access grant from these flags. */
 PtvNativeView samples[]={
  {{0x6d1,480,272,1,720,479,11,59,698,360,1,480,272},2,11,1,1,752,0x27,3,0,0,480,0x04378000,0x04088000,512,512,3,3},
  {{0x6d1,480,272,1,720,479,11,0,698,480,1,480,272},2,11,1,1,696,0x27,3,2,2,480,0x04000000,0x04000000,512,512,1,1}
 };
 for(unsigned j=0;j<2;j++){
  PtvNativeView v=samples[j];
  CHECK(ptv_nr_observed_shape(&v,0)==PTV_NR_UNKNOWN);
  CHECK(ptv_nr_observed_shape(&v,1)==PTV_NR_SCALED_I);
  CHECK(v.display_flags==0x27&&ptv_nr_shape(&v)==PTV_NR_UNKNOWN);
  v.dma_match=0;CHECK(ptv_nr_observed_shape(&v,1)==PTV_NR_UNKNOWN);
  v=samples[j];v.display_flags=0x67;CHECK(ptv_nr_observed_shape(&v,1)==PTV_NR_UNKNOWN);
 }
 const unsigned both=PTV_A_M_PRESET|PTV_A_M_REFRESH;
 Sim s;
 for(int a=0;a<2;a++){
  s=sim(1,a,F_NONE);s.post27=1;
  CHECK(run(&s,both)==PTV_NATIVE_CONFIRMED&&s.select_count==1&&!s.refresh_count);
  s=sim(1,a,F_WRONG_SHIFT);s.post27=1;
  CHECK(run(&s,both)==PTV_NATIVE_UNCONFIRMED);
  s=sim(1,a,F_WRONG_ASPECT);s.post27=1;
  CHECK(run(&s,both)==PTV_NATIVE_UNCONFIRMED);
  s=sim(1,a,F_NONE);s.post27=1;s.t=s.game_at;s.initial_scaled=1;
  CHECK(run(&s,both)==PTV_NATIVE_NO_CALL&&!s.select_count);
 }
 for(int i=0;i<2;i++)for(int a=0;a<2;a++){
  s=sim(i,a,F_NONE);CHECK(run(&s,both)==PTV_NATIVE_CONFIRMED);
  CHECK(s.select_count==1&&s.refresh_count==(unsigned)!i&&s.preset==(a?1:5)&&s.done);
 }
 s=sim(0,0,F_NONE);s.duration=35000;CHECK(run(&s,both)==PTV_NATIVE_CONFIRMED&&s.refresh_count==1);
 s=sim(0,0,F_NONE);s.select_scales=1;CHECK(run(&s,both)==PTV_NATIVE_CONFIRMED&&!s.refresh_count);
 s=sim(1,0,F_NONE);s.t=700000;CHECK(run(&s,both)==PTV_NATIVE_NO_CALL&&!s.select_count&&!s.refresh_count);
 s=sim(1,0,F_LATE_REGISTRY);CHECK(run(&s,both)==PTV_NATIVE_NO_CALL&&!s.select_count&&s.denied);
 s=sim(1,0,F_NONE);CHECK(run(&s,0)==PTV_NATIVE_NO_CALL&&!s.select_count&&s.denied);
 s=sim(0,0,F_NONE);CHECK(run(&s,PTV_A_M_PRESET)==PTV_NATIVE_NO_CALL&&!s.select_count);
 s=sim(1,-1,F_NONE);CHECK(run(&s,both)==PTV_NATIVE_NO_CALL&&!s.select_count);
 s=sim(0,0,F_BIND_FAIL);CHECK(run(&s,both)==PTV_NATIVE_NO_CALL&&!s.select_count);
 s=sim(0,0,F_EXPIRED_BIND);CHECK(run(&s,both)==PTV_NATIVE_NO_CALL&&!s.select_count);
 s=sim(0,0,F_STOP);CHECK(run(&s,both)==PTV_NATIVE_NO_CALL&&!s.select_count);
 for(int i=0;i<2;i++){
  s=sim(i,0,F_SELECT_ERROR);CHECK(run(&s,both)==PTV_NATIVE_UNCONFIRMED&&s.select_count==1&&!s.refresh_count);
  s=sim(i,0,F_NO_EFFECT);CHECK(run(&s,both)==PTV_NATIVE_UNCONFIRMED&&s.select_count==1&&s.refresh_count==(unsigned)!i);
  s=sim(i,0,F_WRONG_ASPECT);CHECK(run(&s,both)==PTV_NATIVE_UNCONFIRMED&&s.select_count==1);
  s=sim(i,0,F_WRONG_SHIFT);CHECK(run(&s,both)==PTV_NATIVE_UNCONFIRMED&&s.select_count==1);
  s=sim(i,0,F_SWITCH_LCD);CHECK(run(&s,both)==PTV_NATIVE_UNCONFIRMED&&s.select_count==1&&!s.refresh_count);
  s=sim(i,0,F_BAD_FLAGS);CHECK(run(&s,both)==PTV_NATIVE_NO_CALL&&!s.select_count);
  s=sim(i,0,F_BAD_RAW);CHECK(run(&s,both)==PTV_NATIVE_NO_CALL&&!s.select_count);
  s=sim(i,0,F_SPLIT);CHECK(run(&s,both)==PTV_NATIVE_NO_CALL&&!s.select_count);
  s=sim(i,0,F_CLOCK);CHECK(run(&s,both)==PTV_NATIVE_NO_CALL&&!s.select_count);
 }
 s=sim(0,0,F_REFRESH_ERROR);CHECK(run(&s,both)==PTV_NATIVE_UNCONFIRMED&&s.refresh_count==1);
 s=sim(0,0,F_REFRESH_BIND_FAIL);CHECK(run(&s,both)==PTV_NATIVE_UNCONFIRMED&&s.select_count==1&&!s.refresh_count);
 s=sim(0,0,F_FORMAT_CHANGE);CHECK(run(&s,both)==PTV_NATIVE_UNCONFIRMED&&s.select_count==1&&!s.refresh_count);
 s=sim(0,0,F_FROZEN);CHECK(run(&s,both)==PTV_NATIVE_NO_CALL&&!s.select_count);
 s=sim(0,0,F_NONE);s.t=s.game_at;s.initial_scaled=1;CHECK(run(&s,both)==PTV_NATIVE_ALREADY_SCALED&&!s.select_count);
 s=sim(0,0,F_LOST_SCALED);s.t=s.game_at;s.initial_scaled=1;CHECK(run(&s,both)==PTV_NATIVE_ALREADY_SCALED&&!s.select_count);
 CHECK(!ptv_native_can_fallback(PTV_NATIVE_ALREADY_SCALED,1));
 CHECK(!ptv_native_can_fallback(PTV_NATIVE_UNCONFIRMED,1));
 CHECK(!ptv_native_can_fallback(PTV_NATIVE_CONFIRMED,1));
 CHECK(ptv_native_can_fallback(PTV_NATIVE_NO_CALL,1)&&!ptv_native_can_fallback(PTV_NATIVE_NO_CALL,0));
 /* The declaration is a manual, non-transferable attestation. Similar
  * silicon by itself does not yield an access or ABI scope. */
 const unsigned char claim[]=PTV_LOCAL_REPLAY_TEXT;
 PtvRecPlan plan;PtvAbiPlan abi;
 CHECK(!ptv_local_replay(0,0,0x06060010,0x00810000,&plan,&abi)&&!plan.permit.ops);
 CHECK(!ptv_local_replay(claim,sizeof(claim)-2,0x06060010,0x00810000,&plan,&abi));
 CHECK(!ptv_local_replay(claim,sizeof(claim)-1,0x06060110,0x00810000,&plan,&abi));
 CHECK(!ptv_local_replay(claim,sizeof(claim)-1,0x06060010,0x00720000,&plan,&abi));
 CHECK(ptv_local_replay(claim,sizeof(claim)-1,0x06060010,0x00810000,&plan,&abi));
 CHECK(plan.permit.ops==both&&plan.permit.proof==PTV_PROOF_LOCAL_REPLAY);
 CHECK(plan.read_modes==(PTV_MODE_D1|PTV_MODE_D2|PTV_MODE_6D1|PTV_MODE_2D2));
 CHECK(plan.clock_modes==PTV_MODE_2D2&&plan.locked_bank==0);
 CHECK(ptv_abi_static_lcdc(&abi,abi.fw,plan.permit.proof,PTV_STATIC_PRESET));
 CHECK(ptv_abi_static_lcdc(&abi,abi.fw,plan.permit.proof,PTV_STATIC_REFRESH));
 printf("PASS %u recognized Native route / local replay checks\n",tests);
 return 0;
}
