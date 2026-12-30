#include <assert.h>
#include <stdio.h>
#include "../runtime_caps.h"
static unsigned checks,queries,calls[3],allowed=1,metafail,wrongname,split,change,
 fail_role,stop_after,collision,change_value,export_case;
static uintptr_t canonical[3],alias[3];
static uint32_t value[3];
#define CHECK(x) do{assert(x);checks++;}while(0)
static uintptr_t query(unsigned family,unsigned provider,uint32_t nid,const char *m,const char *l){
 unsigned n;const PtvProvider *p=ptv_providers(family,&n);
 assert(provider<n&&!strcmp(m,p[provider].module)&&!strcmp(l,p[provider].library));queries++;
 if(family!=PTV_F_GE){
  if(family==PTV_F_LCDC&&provider==4&&export_case){
   if(nid==0x451fe1a1u)return export_case==3?0:0x88120020u;
   if(nid==0x641e6efdu)return export_case==2?0x88120024u:0x88120020u;
  }
  return 0;
 }
 for(unsigned i=0;i<3;i++){
  if(nid==ptv_getter_desc[i].canonical)return canonical[i];
  if(nid==ptv_getter_desc[i].native)return alias[i];
 }
 if(collision&&nid==0x5baa5439u)return canonical[0];
 return 0;
}
static int locate(uintptr_t a,PtvModuleRange *m){
 if(metafail)return 0;
 memset(m,0,sizeof(*m));m->uid=1+(split&&a==canonical[2]);
 m->text_base=a>=0x88120000u?0x88120000u:0x88100000u;m->text_size=0x1000;
 strcpy(m->name,wrongname?"NotGE":a>=0x88120000u?"sceLowIO_Driver":"sceGE_Manager");return 1;
}
static int ok(void *ctx){(void)ctx;return allowed;}
static int get(void *ctx,unsigned role,uintptr_t a,uint32_t *out){
 (void)ctx;assert(role<3&&a==canonical[role]);calls[role]++;
 if(fail_role==role+1)return 0;
 *out=value[role];
 if(change_value==role+1&&calls[role]==2)*out=PTV_GE_LOW;
 if(change==role+1&&calls[role]==1)canonical[role]+=4,alias[role]+=4;
 if(stop_after==role+1)allowed=0;
 return 1;
}
static const PtvDriverIo io={NULL,query,locate,ok,get};
static void reset(void){
 allowed=1;queries=metafail=wrongname=split=change=fail_role=stop_after=collision=change_value=export_case=0;
 memset(calls,0,sizeof(calls));
 for(unsigned i=0;i<3;i++)canonical[i]=alias[i]=0x88100020u+8*i;
 value[0]=0x04000000u;value[1]=PTV_GE_LOW;value[2]=PTV_GE_HIGH;
}
static PtvDriverCaps collect(void){PtvDriverCaps c;ptv_dc_collect(0x06060110u,&io,&c);return c;}
int main(void){
 PtvDriverCaps c;reset();c=collect();CHECK(c.valid==PTV_DC_ALL&&c.canonical==7&&c.alias==7);
 CHECK(c.value[0]==0x04000000u&&c.value[1]==PTV_GE_LOW&&c.value[2]==PTV_GE_HIGH);
 CHECK(calls[0]==2&&calls[1]==2&&calls[2]==2);
 PtvDriverTrack t={0};ptv_dc_track(&t,&c);CHECK(t.seen&&!t.stable&&!t.epoch);
 ptv_dc_track(&t,&c);CHECK(t.stable&&t.epoch==1);
 ptv_dc_track(&t,&c);CHECK(t.epoch==1);
 reset();value[2]=PTV_GE_LOW;c=collect();CHECK(c.valid==7&&c.value[2]==PTV_GE_LOW);
 ptv_dc_track(&t,&c);CHECK(!t.stable&&t.epoch==1);
 ptv_dc_track(&t,&c);CHECK(t.stable&&t.epoch==2);
 PtvDriverCaps stable=c,transient=c;transient.valid=0;
 ptv_dc_track(&t,&transient);CHECK(!t.stable&&t.epoch==2);
 ptv_dc_track(&t,&stable);ptv_dc_track(&t,&stable);CHECK(t.stable&&t.epoch==2);
 reset();canonical[0]=alias[0]=0x88100090u;c=collect();
 ptv_dc_track(&t,&c);CHECK(!t.stable);ptv_dc_track(&t,&c);CHECK(t.epoch==3);
 reset();allowed=0;c=collect();CHECK(!c.valid&&!queries);
 reset();ptv_dc_collect(0x06050010u,&io,&c);CHECK(!c.valid&&!queries);
 reset();memset(canonical,0,sizeof(canonical));c=collect();
 CHECK(!c.valid&&!calls[0]&&!calls[1]&&!calls[2]&&c.status[0]==PTV_DC_NO_CANONICAL);
 reset();memset(alias,0,sizeof(alias));c=collect();CHECK(c.valid==3&&c.status[2]==PTV_DC_UNCORROBORATED&&!calls[2]);
 reset();alias[1]+=4;c=collect();CHECK(c.valid==5&&c.status[1]==PTV_DC_CONFLICT&&!calls[1]);
 reset();canonical[1]=alias[1]=canonical[0];c=collect();CHECK(c.valid==4&&!calls[0]&&!calls[1]);
 reset();collision=1;c=collect();CHECK(c.valid==6&&!calls[0]&&c.status[0]==PTV_DC_CONFLICT);
 reset();metafail=1;c=collect();CHECK(!c.valid&&!calls[0]&&c.status[1]==PTV_DC_METADATA);
 reset();wrongname=1;c=collect();CHECK(!c.valid&&!calls[2]);
 reset();split=1;c=collect();CHECK(!c.valid&&!calls[0]&&!calls[1]&&!calls[2]);
 reset();canonical[0]=alias[0]=0xbc100058u;c=collect();CHECK(c.valid==6&&!calls[0]);
 reset();change=2;c=collect();CHECK(!(c.valid&2)&&calls[1]==1&&c.status[1]==PTV_DC_CHANGED);
 reset();change_value=3;c=collect();CHECK(c.valid==3&&c.status[2]==PTV_DC_CHANGED);
 reset();value[0]=0x44000000u;c=collect();CHECK(c.valid==6&&c.status[0]==PTV_DC_VALUE);
 reset();value[1]=PTV_GE_HIGH;value[2]=PTV_GE_LOW;c=collect();CHECK(c.valid==1&&!c.value[1]&&!c.value[2]);
 reset();fail_role=3;c=collect();CHECK(c.valid==3&&calls[2]==1);
 reset();stop_after=1;c=collect();CHECK(!c.valid&&calls[0]==1&&!calls[1]&&!calls[2]);
 reset();c=collect();
 PtvAccess empty={0};
 PtvGePlan gp={0};
 PtvCapRoutes r=ptv_dc_routes(&c,&empty,0,0,0,0,PTV_BANK_UNKNOWN,PTV_A_M_PRESET,&gp,1,1);
 CHECK(r.native_missing==(PTV_CR_READ|PTV_CR_OPERATION|PTV_CR_ABI|PTV_CR_SIGNAL));
 CHECK(r.ge_missing==(PTV_CR_READ|PTV_CR_OPERATION|PTV_CR_ABI|PTV_CR_SIGNAL|PTV_CR_RESOURCE));
 CHECK(!empty.reads&&!empty.ops&&!gp.scope);
 PtvAccess full={PTV_R_MODERN,PTV_A_M_PRESET|PTV_A_M_REFRESH|PTV_A_M_GE|PTV_A_M_RESTORE,PTV_PROOF_LOCAL_REPLAY};
 gp=(PtvGePlan){0x06060110u,PTV_PROOF_LOCAL_REPLAY,PTV_GP_P0,PTV_GS_REQUIRED,PTV_GE_HIGH,0};
 r=ptv_dc_routes(&c,&full,1,1,1,1,PTV_BANK_MODERN,PTV_A_M_PRESET|PTV_A_M_REFRESH,&gp,1,1);CHECK(!r.native_missing&&!r.ge_missing);
 r=ptv_dc_routes(&c,&full,1,1,1,1,PTV_BANK_LEGACY,PTV_A_M_PRESET,&gp,1,1);CHECK(r.native_missing&&r.ge_missing);
 r=ptv_dc_routes(&c,&full,1,1,1,1,PTV_BANK_MODERN,PTV_A_M_PRESET|PTV_A_M_REFRESH,&gp,0,0);CHECK(r.native_missing==PTV_CR_POLICY&&r.ge_missing==PTV_CR_POLICY);
 c.valid&=~PTV_DC_BIT(PTV_DC_PHYSICAL);
 r=ptv_dc_routes(&c,&full,1,1,1,1,PTV_BANK_MODERN,PTV_A_M_PRESET|PTV_A_M_REFRESH,&gp,1,1);CHECK(r.ge_missing==PTV_CR_PHYSICAL);
 gp.scope=0;
 r=ptv_dc_routes(&c,&full,1,1,1,1,PTV_BANK_MODERN,PTV_A_M_PRESET|PTV_A_M_REFRESH,&gp,1,1);CHECK(r.ge_missing==(PTV_CR_PHYSICAL|PTV_CR_RESOURCE));
 c.valid=7;c.value[PTV_DC_ACTIVE]=PTV_GE_HIGH;gp.scope=PTV_GS_REQUIRED;
 r=ptv_dc_routes(&c,&full,1,1,1,1,PTV_BANK_MODERN,PTV_A_M_PRESET|PTV_A_M_REFRESH,&gp,1,1);
 CHECK(r.ge_missing==PTV_CR_EDRAM);
 full.ops&=~PTV_A_M_REFRESH;
 r=ptv_dc_routes(&c,&full,1,1,1,1,PTV_BANK_MODERN,PTV_A_M_PRESET|PTV_A_M_REFRESH,&gp,1,1);
 CHECK(r.native_missing==PTV_CR_OPERATION);
 reset();export_case=1;c=collect();CHECK(c.role[PTV_LCDC_SELECT].primary==16&&c.role[PTV_LCDC_SELECT].alias==16&&c.role[PTV_LCDC_SELECT].located==16);
 export_case=2;c=collect();CHECK(c.role[PTV_LCDC_SELECT].conflict==16&&!c.role[PTV_LCDC_SELECT].located);
 export_case=3;c=collect();CHECK(!c.role[PTV_LCDC_SELECT].primary&&c.role[PTV_LCDC_SELECT].alias==16&&!c.role[PTV_LCDC_SELECT].located);
 puts("PASS read-only getter ABI, evidence and capability epoch cases");
 printf("PASS %u driver capability checks\n",checks);
 return 0;
}
