#ifndef PSPTV_ABI_INVENTORY_H
#define PSPTV_ABI_INVENTORY_H
#include "runtime_caps.h"
/* Model-free inventory of exact live export bindings. Does NOT issue
 * PtvAbiPlan or PtvAccess and must not dispatch any of these functions.
 * SDK-shaped contracts and historical/mere identity are separate. */
enum {PTV_AC_DISPLAY=1u,PTV_AC_GE=2u,PTV_AC_LCDC=4u};
#define PTV_AC_GE_ROLES (PTV_ABI_GE|PTV_ABI_CALLBACK)
typedef struct {
 uintptr_t address;
 int uid;uint32_t base,size;
 unsigned provider,alias_seen;
} PtvAcSlot;
typedef struct {unsigned roles,family;PtvAcSlot slot[PTV_API_COUNT];} PtvAcGroup;
typedef struct {
 uint32_t identity_groups,current_groups,sdk_groups;
 uint32_t identity_roles,sdk_roles,alias_missing_roles,historical_roles;
 uint32_t providers[PTV_API_COUNT];
} PtvAbiInventory;
static inline int ptv_ac_slot(const PtvDriverCaps *c,unsigned role,unsigned provider,
 unsigned sdk,PtvAcSlot *out){
 if(!c||role>=PTV_API_COUNT)return 0;
 unsigned count=0;const PtvProvider *p=ptv_providers(ptv_api_desc[role].family,&count);
 if(provider>=count||!p[provider].call_candidate)return 0;
 const PtvExportEvidence *e=&c->role[role];unsigned bit=1u<<provider;
 if(!(e->primary&e->located&~e->conflict&bit))return 0;
 if(sdk&&(!ptv_ac_documented(role,provider)||
    (ptv_ac_native_alias(role,provider)&&!(e->alias&bit))))return 0;
 uintptr_t a=e->address[provider];PtvModuleRange m={0};
 m.uid=e->uid[provider];m.text_base=e->text_base[provider];m.text_size=e->text_size[provider];
 size_t n=strlen(p[provider].module);if(n>=sizeof(m.name))return 0;
 memcpy(m.name,p[provider].module,n+1);
 if(!ptv_abi_range_ok(&m,a,p[provider].module))return 0;
 *out=(PtvAcSlot){a,m.uid,m.text_base,m.text_size,provider,!!(e->alias&bit)};
 return 1;
}
static inline int ptv_ac_same_module(const PtvAcSlot *a,const PtvAcSlot *b){
 return a->uid==b->uid&&a->base==b->base&&a->size==b->size;
}
/* At most 7 GE roles x 2 providers. Backtrack rather than arbitrarily
 * mix separate module identities, or reject a valid alternate provider
 * due to an address collision in the first combination. */
static inline int ptv_ac_choose(const PtvDriverCaps *c,PtvAcGroup *g,
 unsigned cursor,unsigned sdk){
 while(cursor<PTV_API_COUNT&&!(g->roles&PTV_ROLE_BIT(cursor)))cursor++;
 if(cursor==PTV_API_COUNT)return 1;
 unsigned count=0;ptv_providers(g->family,&count);
 for(unsigned p=0;p<count;p++){
  PtvAcSlot s;
  if(!ptv_ac_slot(c,cursor,p,sdk,&s))continue;
  int good=1;
  for(unsigned j=0;j<cursor;j++)if(g->roles&PTV_ROLE_BIT(j)){
   const PtvAcSlot *b=&g->slot[j];
   if(!ptv_ac_same_module(b,&s)||b->address==s.address||
      (g->family==PTV_F_LCDC&&b->provider!=p)){good=0;break;}
  }
  if(good){g->slot[cursor]=s;if(ptv_ac_choose(c,g,cursor+1,sdk))return 1;}
 }
 return 0;
}
static inline int ptv_ac_build(const PtvDriverCaps *c,unsigned family,unsigned roles,
 unsigned sdk,PtvAcGroup *g){
 memset(g,0,sizeof(*g));g->roles=roles;g->family=family;
 if(!roles||(roles&~((1u<<PTV_API_COUNT)-1u)))return 0;
 for(unsigned i=0;i<PTV_API_COUNT;i++)if((roles&PTV_ROLE_BIT(i))&&ptv_api_desc[i].family!=family)return 0;
 return ptv_ac_choose(c,g,0,sdk);
}
/* Re-resolve primary + corroborating alias, exact module identity/range.
 * No function invocation, signature inference from code bytes, or guessing
 * an address. At eventual dispatch the binding must again be current. */
static inline int ptv_ac_current(const PtvAcGroup *g,const PtvDriverIo *io){
 if(!g||!io||!io->query||!io->locate||!io->allowed||!io->allowed(io->ctx))return 0;
 unsigned count=0;const PtvProvider *p=ptv_providers(g->family,&count);
 for(unsigned i=0;i<PTV_API_COUNT;i++)if(g->roles&PTV_ROLE_BIT(i)){
  const PtvAcSlot *s=&g->slot[i];unsigned j=s->provider;PtvModuleRange m;
  if(j>=count||!p[j].call_candidate||!io->allowed(io->ctx)||ptv_api_desc[i].family!=g->family)return 0;
  uintptr_t a=io->query(g->family,j,ptv_api_desc[i].nid,p[j].module,p[j].library);
  uint32_t alias=ptv_ac_native_alias(i,j);
  uintptr_t b=alias?io->query(g->family,j,alias,p[j].module,p[j].library):0;
  if(!ptv_abi_kernel_address(a)||a!=s->address||(!!b)!=s->alias_seen||(b&&b!=a)||
     !io->locate(a,&m)||!ptv_abi_range_ok(&m,a,p[j].module)||
     m.uid!=s->uid||m.text_base!=s->base||m.text_size!=s->size||
     !io->allowed(io->ctx))return 0;
 }
 return !!g->roles;
}
static inline PtvAbiInventory ptv_ac_inventory(uint32_t fw,const PtvDriverCaps *c,
 const PtvDriverIo *io){
 PtvAbiInventory r={0};
 if(!ptv_dc_fw(fw)||!c||!io||!io->allowed||!io->allowed(io->ctx))return r;
 for(unsigned i=0;i<PTV_API_COUNT;i++){
  unsigned n=0;ptv_providers(ptv_api_desc[i].family,&n);
  for(unsigned p=0;p<n;p++){
   PtvAcSlot s;
   if(!ptv_ac_slot(c,i,p,0,&s))continue;
   r.identity_roles|=PTV_ROLE_BIT(i);
   if(!ptv_ac_documented(i,p)){r.historical_roles|=PTV_ROLE_BIT(i);continue;}
   if(ptv_ac_native_alias(i,p)&&!s.alias_seen){r.alias_missing_roles|=PTV_ROLE_BIT(i);continue;}
   r.sdk_roles|=PTV_ROLE_BIT(i);
  }
 }
 static const unsigned groups[]={PTV_ABI_DISPLAY,PTV_AC_GE_ROLES,PTV_ABI_LCDC};
 for(unsigned f=0;f<3;f++){
  PtvAcGroup g;unsigned bit=1u<<f;
  if(!ptv_ac_build(c,f,groups[f],0,&g))continue;
  r.identity_groups|=bit;
  if(ptv_ac_current(&g,io))r.current_groups|=bit;
  /* A stricter alternate provider combination can be chosen, subject
   * to the same live identity check. LCDC has no SDK ABI contract. */
  if(f!=PTV_F_LCDC&&ptv_ac_build(c,f,groups[f],1,&g)&&ptv_ac_current(&g,io)){
   r.current_groups|=bit;r.sdk_groups|=bit;
   for(unsigned i=0;i<PTV_API_COUNT;i++)if(groups[f]&PTV_ROLE_BIT(i))r.providers[i]=1u<<g.slot[i].provider;
  }
 }
 return r;
}
#endif
