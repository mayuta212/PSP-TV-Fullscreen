#include <assert.h>
#include <stdio.h>
#include "../capability_profile.h"
static unsigned checks;
#define CHECK(x) do{assert(x);checks++;}while(0)
/* Masks and values transcribed from the user's actual FIX16 game log:
 * DRIVER_ROLE primary/located=1,1,3,1,3,3,3,3,3,16,16;
 * DRIVER_GET base=04000000, physical=00400000, active=00200000.
 * Addresses/UIDs were not recorded, so no ABI proof is synthesized. */
static PtvDriverCaps replay(unsigned active){
 PtvDriverCaps c={0};
 const unsigned m[]={1,1,3,1,3,3,3,3,3,16,16};
 c.valid=c.canonical=c.alias=7;
 c.value[0]=0x04000000;c.value[1]=active;c.value[2]=PTV_GE_HIGH;
 for(unsigned i=0;i<PTV_API_COUNT;i++)c.role[i].primary=c.role[i].located=m[i];
 return c;
}
static void tick(PtvDriverTrack *s,PtvDriverTrack *f,const PtvDriverCaps *c){
 ptv_cp_track(s,c);ptv_dc_track(f,c);
}
int main(void){
 PtvDriverTrack s={0},f={0};PtvDriverCaps c=replay(PTV_GE_HIGH);
 PtvGeView v={0};v.g.mode=0xd2;v.g.w=720;v.g.h=480;
 tick(&s,&f,&c);PtvCapabilityProfile p=ptv_cp_profile(&s,&f,&v);
 CHECK(!p.stable&&!p.paths&&p.candidate==((1u<<PTV_API_COUNT)-1));
 c.value[1]=PTV_GE_LOW;tick(&s,&f,&c);
 p=ptv_cp_profile(&s,&f,&v);
 CHECK(p.stable&&p.epoch==1&&p.paths==3&&p.native_pair==16);
 CHECK(!p.active_stable&&p.hints==PTV_CP_NATIVE);
 tick(&s,&f,&c);
 v.g.mode=0x2d2;v.g.w=480;v.g.h=272;
 v.fb=0x04000000;v.pending=0x04044000;v.stride=v.pstride=512;v.fmt=v.pfmt=1;
 p=ptv_cp_profile(&s,&f,&v);
 CHECK(p.paths==3&&p.hints==3&&p.source_narrow&&p.active_stable);
 v.pfmt=3;CHECK(ptv_cp_profile(&s,&f,&v).source_narrow);v.pfmt=1;
 c.value[1]=PTV_GE_HIGH;tick(&s,&f,&c);
 p=ptv_cp_profile(&s,&f,&v);CHECK(p.epoch==1&&p.paths==3&&p.hints==1&&!p.active_stable);
 tick(&s,&f,&c);CHECK(ptv_cp_profile(&s,&f,&v).epoch==1);
 v.v1=1;p=ptv_cp_profile(&s,&f,&v);CHECK(!p.signal&&!p.hints&&p.paths==3);v.v1=0;
 c.role[PTV_LCDC_REFRESH].located=0;tick(&s,&f,&c);
 p=ptv_cp_profile(&s,&f,&v);CHECK(!p.paths&&!p.stable);
 tick(&s,&f,&c);p=ptv_cp_profile(&s,&f,&v);
 CHECK(p.epoch==2&&p.paths==PTV_CP_GE&&p.native_missing==PTV_ROLE_BIT(PTV_LCDC_REFRESH));
 c=replay(PTV_GE_LOW);c.role[PTV_LCDC_REFRESH].conflict=16;
 tick(&s,&f,&c);tick(&s,&f,&c);CHECK(ptv_cp_profile(&s,&f,&v).paths==PTV_CP_GE);
 c=replay(PTV_GE_LOW);c.role[PTV_GE_SIZE].located=0;
 tick(&s,&f,&c);tick(&s,&f,&c);CHECK(ptv_cp_profile(&s,&f,&v).paths==PTV_CP_NATIVE);
 c=replay(PTV_GE_LOW);c.value[2]=PTV_GE_LOW;
 tick(&s,&f,&c);tick(&s,&f,&c);CHECK(ptv_cp_profile(&s,&f,&v).paths==PTV_CP_NATIVE);
 c=replay(PTV_GE_LOW);c.role[PTV_LCDC_SELECT].primary=1;c.role[PTV_LCDC_SELECT].located=1;
 tick(&s,&f,&c);tick(&s,&f,&c);CHECK(ptv_cp_profile(&s,&f,&v).paths==PTV_CP_GE);
 c=replay(PTV_GE_LOW);c.valid=0;
 tick(&s,&f,&c);tick(&s,&f,&c);CHECK(ptv_cp_profile(&s,&f,&v).paths==PTV_CP_NATIVE);
 c=replay(PTV_GE_LOW);tick(&s,&f,&c);tick(&s,&f,&c);
 v.pending=0;p=ptv_cp_profile(&s,&f,&v);CHECK(!p.source_narrow&&p.hints==PTV_CP_NATIVE);
 c.role[PTV_LCDC_SELECT].uid[4]=99;tick(&s,&f,&c);
 CHECK(!ptv_cp_profile(&s,&f,&v).paths);
 printf("PASS capability profile checks=%u (route hypotheses only)\\n",checks);
 return 0;
}
