#include <assert.h>
#include <stdio.h>
#include "../abi_binding.h"
static unsigned checks,queries,alias_queries,locates;
#define CHECK(x) do{assert(x);checks++;}while(0)
/* Synthetic firmware addresses; never execute any candidate. */
static uintptr_t addr[PTV_API_COUNT][5];
static int bad_uid,bad_range,bad_name,missing_meta,change_uid,alt_lcdc;
static uintptr_t query(unsigned family,unsigned provider,uint32_t nid,const char *module,const char *library){
 unsigned count;
 const PtvProvider *p=ptv_providers(family,&count);
 assert(provider<count&&!strcmp(module,p[provider].module)&&!strcmp(library,p[provider].library));
 queries++;
 for(unsigned i=0;i<PTV_API_COUNT;i++)if(ptv_api_desc[i].family==family){
  if(nid==ptv_api_desc[i].nid)return addr[i][provider];
  if(nid==ptv_api_desc[i].evidence_alias){alias_queries++;return 0x88010000;}
 }
 return 0;
}
static int locate(uintptr_t address,PtvModuleRange *m){
 locates++;if(missing_meta)return 0;
 memset(m,0,sizeof(*m));
 unsigned group=(address>=0x88120000u)?2u:(address>=0x88110000u)?1u:0u;
 m->uid=(int)group+1+change_uid;
 m->text_base=0x88100000u+group*0x10000u;m->text_size=0x1000;
 if(bad_uid&&address==addr[PTV_LCDC_REFRESH][4])m->uid++;
 if(bad_range)m->text_size=4;
 strcpy(m->name,group==2?(alt_lcdc?"sceLcdc_Service":"sceLowIO_Driver"):group==1?"sceGE_Manager":"sceDisplay_Service");
 if(bad_name)strcpy(m->name,"wrong-module");
 return 1;
}
static PtvAbiPlan plan(void){
 PtvAbiPlan p={0};p.fw=0x06060110;p.proof=PTV_PROOF_LOCAL_REPLAY;
 for(unsigned i=0;i<PTV_API_COUNT;i++){
  unsigned f=ptv_api_desc[i].family;
  p.provider_mask[i]=f==PTV_F_GE?3u:f==PTV_F_DISPLAY?1u:16u;
 }
 p.static_lcdc_scope=PTV_STATIC_PRESET|PTV_STATIC_REFRESH;
 return p;
}
static int bind(PtvAbiPlan *p,unsigned family,unsigned roles,PtvBoundGroup *g){
 return ptv_bind_group(p,0x06060110,PTV_PROOF_LOCAL_REPLAY,family,roles,query,locate,g);
}
static int current(PtvAbiPlan *p,PtvBoundGroup *g,unsigned roles){
 return ptv_group_current(p,0x06060110,PTV_PROOF_LOCAL_REPLAY,g,roles,query,locate);
}
int main(void){
 for(unsigned i=0;i<PTV_API_COUNT;i++){
  unsigned f=ptv_api_desc[i].family;
  if(f==PTV_F_DISPLAY)addr[i][0]=0x88100020u+i*8;
  else if(f==PTV_F_GE)addr[i][0]=addr[i][1]=0x88110020u+i*8;
  else addr[i][4]=0x88120020u+i*8;
 }
 PtvAbiPlan p=plan();PtvBoundGroup g;
 PtvApiResult old_a=ptv_api_find(PTV_LCDC_SELECT,query,0);
 PtvApiResult old_b=ptv_api_find(PTV_LCDC_REFRESH,query,0);
 CHECK(ptv_lcdc_pair(old_a,old_b)&&ptv_api_same(old_a,old_a));
 CHECK(bind(&p,PTV_F_LCDC,PTV_ABI_LCDC,&g));
 CHECK(g.roles==PTV_ABI_LCDC&&g.slot[PTV_LCDC_SELECT].provider==4);
 CHECK(current(&p,&g,PTV_ABI_LCDC));
 CHECK(!alias_queries);
 uintptr_t old=addr[PTV_LCDC_REFRESH][4];addr[PTV_LCDC_REFRESH][4]+=4;
 CHECK(!current(&p,&g,PTV_ABI_LCDC));
 addr[PTV_LCDC_REFRESH][4]=old;change_uid=4;CHECK(!current(&p,&g,PTV_ABI_LCDC));change_uid=0;
 p.provider_mask[PTV_LCDC_REFRESH]=0;CHECK(!current(&p,&g,PTV_ABI_LCDC));
 CHECK(!bind(&p,PTV_F_LCDC,PTV_ABI_LCDC,&g)&&!g.roles);
 p=plan();bad_uid=1;CHECK(!bind(&p,PTV_F_LCDC,PTV_ABI_LCDC,&g));bad_uid=0;
 bad_name=1;CHECK(!bind(&p,PTV_F_LCDC,PTV_ABI_LCDC,&g));bad_name=0;
 bad_range=1;CHECK(!bind(&p,PTV_F_LCDC,PTV_ABI_LCDC,&g));bad_range=0;
 missing_meta=1;CHECK(!bind(&p,PTV_F_LCDC,PTV_ABI_LCDC,&g));missing_meta=0;
 addr[PTV_LCDC_REFRESH][4]=addr[PTV_LCDC_SELECT][4];CHECK(!bind(&p,PTV_F_LCDC,PTV_ABI_LCDC,&g));
 addr[PTV_LCDC_REFRESH][4]=0x88120003u;CHECK(!bind(&p,PTV_F_LCDC,PTV_ABI_LCDC,&g));
 addr[PTV_LCDC_REFRESH][4]=0xbc100058u;CHECK(!bind(&p,PTV_F_LCDC,PTV_ABI_LCDC,&g));
 addr[PTV_LCDC_REFRESH][4]=0x08800000u;CHECK(!bind(&p,PTV_F_LCDC,PTV_ABI_LCDC,&g));
 addr[PTV_LCDC_REFRESH][4]=0;CHECK(!bind(&p,PTV_F_LCDC,PTV_ABI_LCDC,&g)&&!alias_queries);
 addr[PTV_LCDC_REFRESH][4]=old;
 /* Alternate module names remain evidence-only until explicit ABI proof.
  * Even if both names resolve, do not mix providers within a pair. */
 addr[PTV_LCDC_SELECT][1]=addr[PTV_LCDC_SELECT][4];
 addr[PTV_LCDC_REFRESH][1]=addr[PTV_LCDC_REFRESH][4];
 alt_lcdc=1;
 p.provider_mask[PTV_LCDC_REFRESH]=2;
 CHECK(!bind(&p,PTV_F_LCDC,PTV_ABI_LCDC,&g));
 p.provider_mask[PTV_LCDC_SELECT]=2;
 CHECK(bind(&p,PTV_F_LCDC,PTV_ABI_LCDC,&g)&&g.slot[PTV_LCDC_SELECT].provider==1);
 CHECK(current(&p,&g,PTV_ABI_LCDC));
 alt_lcdc=0;p=plan();
 /* All GE roles may be within the same module with library fallback. */
 addr[PTV_GE_SIZE][0]=0;
 CHECK(bind(&p,PTV_F_GE,PTV_ABI_GE,&g));
 CHECK(g.slot[PTV_GE_SIZE].provider==1&&g.slot[PTV_GE_ENQUEUE].provider==0);
 CHECK(current(&p,&g,PTV_ABI_GE));
 p.provider_mask[PTV_GE_SIZE]=1;
 CHECK(!bind(&p,PTV_F_GE,PTV_ABI_GE,&g));
 p=plan();CHECK(bind(&p,PTV_F_GE,PTV_ABI_CALLBACK,&g));
 addr[PTV_GE_CALLBACK_UNSET][0]=addr[PTV_GE_CALLBACK_UNSET][1]=0;
 CHECK(!bind(&p,PTV_F_GE,PTV_ABI_CALLBACK,&g));
 CHECK(bind(&p,PTV_F_DISPLAY,PTV_ABI_DISPLAY,&g));
 CHECK(!current(&p,&g,PTV_ABI_LCDC));
 CHECK(!bind(&p,PTV_F_DISPLAY,PTV_ABI_GE,&g));
 unsigned q=queries;
 p.proof=PTV_PROOF_NONE;CHECK(!bind(&p,PTV_F_DISPLAY,PTV_ABI_DISPLAY,&g)&&queries==q);
 p=plan();p.fw=0x06060010;CHECK(!bind(&p,PTV_F_DISPLAY,PTV_ABI_DISPLAY,&g)&&queries==q);
 p=plan();p.provider_mask[PTV_DISPLAY_SET]=0;CHECK(!bind(&p,PTV_F_DISPLAY,PTV_ABI_DISPLAY,&g)&&queries==q);
 CHECK(ptv_abi_static_lcdc(&p,0x06060110,PTV_PROOF_LOCAL_REPLAY,PTV_STATIC_PRESET));
 CHECK(!ptv_abi_static_lcdc(&p,0x06060110,PTV_PROOF_LOCAL_REPLAY,PTV_STATIC_PRESET|PTV_STATIC_REFRESH));
 p.proof=PTV_PROOF_DRIVER_VERIFIED;CHECK(!ptv_abi_static_lcdc(&p,0x06060110,PTV_PROOF_DRIVER_VERIFIED,PTV_STATIC_PRESET));
 PtvModuleRange m={1,0x88120000u,0x1000,"sceLowIO_Driver"};
 CHECK(ptv_abi_range_ok(&m,0x88120ffcu,"sceLowIO_Driver"));
 CHECK(!ptv_abi_range_ok(&m,0x88121000u,"sceLowIO_Driver"));
 m.text_size=0xffffffffu;CHECK(!ptv_abi_range_ok(&m,0x88120000u,"sceLowIO_Driver"));
 m.text_size=0x1000;memset(m.name,'a',sizeof(m.name));CHECK(!ptv_abi_range_ok(&m,0x88120000u,"sceLowIO_Driver"));
 CHECK(sizeof(ptv_abi_observations)/sizeof(ptv_abi_observations[0])==3);
 for(unsigned i=0;i<PTV_API_COUNT;i++)for(unsigned j=0;j<3;j++)CHECK(ptv_api_desc[i].nid!=ptv_abi_observations[j].nid);
 CHECK(!alias_queries&&locates);
 printf("PASS %u ABI binding checks\n",checks);
 return 0;
}
