#include <assert.h>
#include <stdio.h>
#include "../abi_inventory.h"
static unsigned checks;
#define CHECK(x) do{assert(x);checks++;}while(0)
static PtvDriverCaps c;
static int stale_role=-1,stale_uid,allowed=1;
static unsigned writes;
/* Synthetic identities. Actual FIX16 captures masks but not addresses.
 * Native aliases for GE driver are documentation-derived hypotheses tested
 * here for agreeing live lookup, never actual PSP function invocations. */
static void reset(void){
 memset(&c,0,sizeof(c));stale_role=-1;stale_uid=0;allowed=1;
 const unsigned m[]={1,1,3,1,3,3,3,3,3,16,16};
 for(unsigned i=0;i<PTV_API_COUNT;i++){
  PtvExportEvidence *e=&c.role[i];e->primary=e->located=m[i];
  unsigned f=ptv_api_desc[i].family;
  if(f==PTV_F_GE)e->alias=1;
  for(unsigned j=0;j<5;j++)if(m[i]&(1u<<j)){
   e->text_base[j]=0x88100000u+f*0x10000u;e->text_size[j]=0x1000;
   e->address[j]=e->text_base[j]+0x100+0x20*i;e->uid[j]=42+f;
  }
 }
}
static uintptr_t query(unsigned f,unsigned p,uint32_t nid,const char *module,const char *lib){
 unsigned n=0;const PtvProvider *providers=ptv_providers(f,&n);
 assert(p<n&&!strcmp(module,providers[p].module)&&!strcmp(lib,providers[p].library));
 for(unsigned i=0;i<PTV_API_COUNT;i++)if(ptv_api_desc[i].family==f){
  const PtvExportEvidence *e=&c.role[i];unsigned bit=1u<<p;
  if(nid==ptv_api_desc[i].nid&&(e->primary&bit))
   return e->address[p]+((int)i==stale_role?4:0);
  if(nid==ptv_ac_native_alias(i,p)&&(e->alias&bit))return e->address[p];
 }
 return 0;
}
static int locate(uintptr_t a,PtvModuleRange *m){
 for(unsigned i=0;i<PTV_API_COUNT;i++){
  unsigned n=0;const PtvProvider *p=ptv_providers(ptv_api_desc[i].family,&n);
  const PtvExportEvidence *e=&c.role[i];
  for(unsigned j=0;j<n;j++)if(e->address[j]==a){
   memset(m,0,sizeof(*m));m->uid=e->uid[j]+stale_uid;m->text_base=e->text_base[j];m->text_size=e->text_size[j];
   strcpy(m->name,p[j].module);return 1;
  }
 }
 return 0;
}
static int ok(void *ctx){(void)ctx;return allowed;}
static int get(void *ctx,unsigned role,uintptr_t a,uint32_t *v){(void)ctx;(void)role;(void)a;(void)v;writes++;return 0;}
static const PtvDriverIo io={0,query,locate,ok,get};
static PtvAbiInventory report(void){return ptv_ac_inventory(0x06060010,&c,&io);}
int main(void){
 reset();PtvAbiInventory r=report();
 CHECK(r.identity_groups==7&&r.current_groups==7&&r.sdk_groups==3);
 CHECK(r.historical_roles==PTV_ABI_LCDC&&!(r.sdk_roles&PTV_ABI_LCDC));
 CHECK(r.providers[PTV_GE_RESIZE]==1&&!r.providers[PTV_LCDC_SELECT]);
 CHECK(!r.alias_missing_roles);
 c.role[PTV_GE_RESIZE].alias=0;r=report();
 CHECK(r.identity_groups==7&&r.current_groups==7&&r.sdk_groups==PTV_AC_DISPLAY);
 CHECK(r.alias_missing_roles&PTV_ROLE_BIT(PTV_GE_RESIZE));
 reset();c.role[PTV_GE_DRAW_SYNC].alias=0;r=report();
 CHECK(r.sdk_groups==3&&r.providers[PTV_GE_DRAW_SYNC]==2); /* alternate user provider */
 reset();c.role[PTV_GE_RESIZE].conflict=1;r=report();CHECK(!(r.identity_groups&PTV_AC_GE));
 reset();c.role[PTV_GE_RESIZE].primary=0;r=report();CHECK(!(r.sdk_groups&PTV_AC_GE)); /* alias only */
 reset();c.role[PTV_LCDC_REFRESH].uid[4]++;r=report();CHECK(!(r.identity_groups&PTV_AC_LCDC));
 reset();c.role[PTV_GE_RESIZE].uid[0]++;r=report();CHECK(!(r.identity_groups&PTV_AC_GE));
 reset();c.role[PTV_GE_LIST_SYNC].address[0]=c.role[PTV_GE_SIZE].address[0];r=report();
 CHECK(r.sdk_groups==3&&r.providers[PTV_GE_LIST_SYNC]==2); /* backtrack around duplicate */
 reset();stale_role=PTV_GE_RESIZE;r=report();CHECK((r.identity_groups&PTV_AC_GE)&&!(r.current_groups&PTV_AC_GE)&&!(r.sdk_groups&PTV_AC_GE));
 reset();stale_uid=1;r=report();CHECK(r.identity_groups==7&&!r.current_groups&&!r.sdk_groups);
 reset();allowed=0;r=report();CHECK(!r.identity_roles&&!r.sdk_groups);
 reset();r=ptv_ac_inventory(0x06050010,&c,&io);CHECK(!r.identity_roles);
 reset();c.role[PTV_LCDC_SELECT].address[4]=0;r=report();CHECK(!(r.identity_groups&PTV_AC_LCDC));
 CHECK(!writes); /* no API execution */
 printf("PASS ABI inventory checks=%u (no operation grants)\n",checks);
 return 0;
}
