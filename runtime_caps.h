#ifndef PSPTV_RUNTIME_CAPS_H
#define PSPTV_RUNTIME_CAPS_H
#include "abi_binding.h"
#include "abi_role_contract.h"
#include "ge_route.h"
/* Read-only driver contract. This is deliberately NOT PtvAccess: a
 * documented getter grants neither raw MMIO nor an EDRAM write range.
 * 6.60/6.61 native identifiers are corroboration, never guessed calls.
 * The physical-size role is documented by uOFW, not the SDK; require
 * agreement between canonical and firmware-specific lookup for that role. */
enum { PTV_DC_ADDR,PTV_DC_ACTIVE,PTV_DC_PHYSICAL,PTV_DC_COUNT };
#define PTV_DC_BIT(i) (1u<<(i))
#define PTV_DC_ALL ((1u<<PTV_DC_COUNT)-1u)
enum { PTV_DC_OK,PTV_DC_ABSENT,PTV_DC_NO_CANONICAL,PTV_DC_UNCORROBORATED,
 PTV_DC_CONFLICT,PTV_DC_METADATA,PTV_DC_CHANGED,PTV_DC_VALUE,PTV_DC_CONTEXT };
typedef struct {uint32_t canonical,native;const char *name;} PtvGetterDesc;
static const PtvGetterDesc ptv_getter_desc[PTV_DC_COUNT]={
 {0xe47e40e4u,0x7d662df2u,"GE_BASE"},
 {0x1f6752adu,0x5d28a52bu,"GE_ACTIVE_SIZE"},
 {0xc576e897u,0x547ec5f0u,"GE_PHYSICAL_SIZE"}
};
typedef struct {
 uintptr_t address,alias;
 PtvModuleRange module;
 unsigned status;
} PtvGetterBinding;
typedef struct {
 unsigned primary,alias,located,conflict;
 /* Internal identity, not a callable entry or a new grant. */
 uintptr_t address[5];
 int uid[5];
 uint32_t text_base[5],text_size[5];
} PtvExportEvidence;
typedef struct {
 uint32_t value[PTV_DC_COUNT];
 unsigned status[PTV_DC_COUNT],canonical,alias,valid;
 /* Internal only: a provider replacement changes the capability epoch. */
 uintptr_t binding[PTV_DC_COUNT];
 int uid[PTV_DC_COUNT];
 uint32_t text_base[PTV_DC_COUNT],text_size[PTV_DC_COUNT];
 PtvExportEvidence role[PTV_API_COUNT];
} PtvDriverCaps;
typedef struct {
 void *ctx;
 PtvQuery query;
 PtvLocateModule locate;
 int (*allowed)(void *);
 /* Typed role dispatch (not an arbitrary function caller). No raw reads. */
 int (*get)(void *,unsigned,uintptr_t,uint32_t *);
} PtvDriverIo;
static inline int ptv_dc_fw(uint32_t fw){return fw==0x06060010u||fw==0x06060110u;}
static inline uintptr_t ptv_dc_query(const PtvDriverIo *io,uint32_t nid){
 return io->query(PTV_F_GE,0,nid,"sceGE_Manager","sceGe_driver");
}
static inline PtvGetterBinding ptv_dc_bind(const PtvDriverIo *io,unsigned role){
 PtvGetterBinding b={0};
 b.status=PTV_DC_CONTEXT;
 if(!io->allowed(io->ctx))return b;
 b.address=ptv_dc_query(io,ptv_getter_desc[role].canonical);
 b.alias=ptv_dc_query(io,ptv_getter_desc[role].native);
 if(!b.address){b.status=b.alias?PTV_DC_NO_CANONICAL:PTV_DC_ABSENT;return b;}
 if(b.alias&&b.address!=b.alias){b.status=PTV_DC_CONFLICT;return b;}
 if(role==PTV_DC_PHYSICAL&&!b.alias){b.status=PTV_DC_UNCORROBORATED;return b;}
 if(!ptv_abi_kernel_address(b.address)||!io->locate(b.address,&b.module)||
    !ptv_abi_range_ok(&b.module,b.address,"sceGE_Manager")){
  b.status=PTV_DC_METADATA;return b;
 }
 b.status=PTV_DC_OK;return b;
}
static inline int ptv_dc_same(const PtvGetterBinding *a,const PtvGetterBinding *b){
 return a->status==PTV_DC_OK&&b->status==PTV_DC_OK&&a->address==b->address&&
        a->alias==b->alias&&ptv_abi_module_same(&a->module,&b->module);
}
static inline int ptv_dc_value(unsigned role,uint32_t val){
 return role==PTV_DC_ADDR?val==0x04000000u:val==PTV_GE_LOW||val==PTV_GE_HIGH;
}
/* Reject collisions with already known non-getter roles. This is a
 * consistency check, not proof against arbitrary modified firmware. */
static inline int ptv_dc_collision(const PtvDriverIo *io,uintptr_t a){
 for(unsigned i=0;i<PTV_API_COUNT;i++){
  if(ptv_api_desc[i].family!=PTV_F_GE||i==PTV_GE_SIZE)continue;
  for(unsigned p=0;p<2;p++){
   const char *lib=p?"sceGe_user":"sceGe_driver";
   uint32_t alias=ptv_ac_native_alias(i,p);
   if(io->query(PTV_F_GE,p,ptv_api_desc[i].nid,"sceGE_Manager",lib)==a||
      (alias&&io->query(PTV_F_GE,p,alias,"sceGE_Manager",lib)==a))return 1;
  }
 }
 return 0;
}
/* Periodic metadata-only scan across every known route role/provider.
 * Alias availability is independent of primary availability. No execution,
 * no dereference, and no promotion to the authorized PtvAbiPlan. */
static inline void ptv_dc_exports(const PtvDriverIo *io,PtvDriverCaps *c){
 for(unsigned i=0;i<PTV_API_COUNT;i++){
  PtvExportEvidence *e=&c->role[i];unsigned count=0;
  const PtvApiDesc *d=&ptv_api_desc[i];
  const PtvProvider *p=ptv_providers(d->family,&count);
  for(unsigned j=0;j<count&&j<5;j++){
   if(!io->allowed(io->ctx))return;
   uintptr_t a=io->query(d->family,j,d->nid,p[j].module,p[j].library);
   uint32_t native=ptv_ac_native_alias(i,j);
   uintptr_t b=native?io->query(d->family,j,native,p[j].module,p[j].library):0;
   unsigned bit=1u<<j;
   if(a)e->primary|=bit;
   if(b)e->alias|=bit;
   if(a&&b&&a!=b){e->conflict|=bit;continue;}
   PtvModuleRange m;
   if(a&&ptv_abi_kernel_address(a)&&io->locate(a,&m)&&ptv_abi_range_ok(&m,a,p[j].module)){
    e->located|=bit;e->address[j]=a;e->uid[j]=m.uid;
    e->text_base[j]=m.text_base;e->text_size[j]=m.text_size;
   }
  }
 }
}
static inline void ptv_dc_collect(uint32_t fw,const PtvDriverIo *io,PtvDriverCaps *c){
 memset(c,0,sizeof(*c));
 for(unsigned i=0;i<PTV_DC_COUNT;i++)c->status[i]=PTV_DC_CONTEXT;
 if(!ptv_dc_fw(fw)||!io||!io->query||!io->locate||!io->get||!io->allowed||
    !io->allowed(io->ctx))return;
 PtvGetterBinding b[PTV_DC_COUNT];
 for(unsigned i=0;i<PTV_DC_COUNT;i++){
  b[i]=ptv_dc_bind(io,i);
  if(b[i].address)c->canonical|=PTV_DC_BIT(i);
  if(b[i].alias)c->alias|=PTV_DC_BIT(i);
  c->status[i]=b[i].status;
 }
 for(unsigned i=0;i<PTV_DC_COUNT;i++){
  if(c->status[i]!=PTV_DC_OK)continue;
  for(unsigned j=0;j<PTV_DC_COUNT;j++)if(i!=j){
   if(b[i].address&&(b[i].address==b[j].address||b[i].address==b[j].alias))
    c->status[i]=PTV_DC_CONFLICT;
   if(b[j].status==PTV_DC_OK&&!ptv_abi_module_same(&b[i].module,&b[j].module))
    c->status[i]=PTV_DC_CONFLICT;
  }
  if(c->status[i]==PTV_DC_OK&&ptv_dc_collision(io,b[i].address))c->status[i]=PTV_DC_CONFLICT;
 }
 for(unsigned i=0;i<PTV_DC_COUNT;i++){
  if(c->status[i]!=PTV_DC_OK)continue;
  uint32_t first=0,second=0;
  PtvGetterBinding check=ptv_dc_bind(io,i);
  if(!ptv_dc_same(&b[i],&check)||!io->allowed(io->ctx)){
   c->status[i]=PTV_DC_CHANGED;continue;
  }
  if(!io->get(io->ctx,i,b[i].address,&first)){c->status[i]=PTV_DC_VALUE;continue;}
  check=ptv_dc_bind(io,i);
  if(!ptv_dc_same(&b[i],&check)||!io->allowed(io->ctx)){
   c->status[i]=PTV_DC_CHANGED;continue;
  }
  if(!io->get(io->ctx,i,b[i].address,&second)||!ptv_dc_value(i,first)||!ptv_dc_value(i,second)){
   c->status[i]=PTV_DC_VALUE;continue;
  }
  check=ptv_dc_bind(io,i);
  if(!ptv_dc_same(&b[i],&check)||first!=second||!io->allowed(io->ctx)){
   c->status[i]=PTV_DC_CHANGED;continue;
  }
  c->value[i]=first;c->valid|=PTV_DC_BIT(i);
  c->binding[i]=b[i].address;c->uid[i]=b[i].module.uid;
  c->text_base[i]=b[i].module.text_base;c->text_size[i]=b[i].module.text_size;
 }
 if(io->allowed(io->ctx))ptv_dc_exports(io,c);
 /* All successful roles must still refer to the same live providers after
  * the complete collection. No stale mixed snapshot survives replacement. */
 for(unsigned i=0;i<PTV_DC_COUNT;i++)if(c->valid&PTV_DC_BIT(i)){
  PtvGetterBinding check=ptv_dc_bind(io,i);
  if(!ptv_dc_same(&b[i],&check)||!io->allowed(io->ctx)){
   for(unsigned j=0;j<PTV_DC_COUNT;j++)if(c->valid&PTV_DC_BIT(j)){
    c->status[j]=PTV_DC_CHANGED;c->value[j]=0;
   }
   c->valid=0;break;
  }
 }
 if((c->valid&(PTV_DC_BIT(PTV_DC_ACTIVE)|PTV_DC_BIT(PTV_DC_PHYSICAL)))==
    (PTV_DC_BIT(PTV_DC_ACTIVE)|PTV_DC_BIT(PTV_DC_PHYSICAL))&&
    c->value[PTV_DC_ACTIVE]>c->value[PTV_DC_PHYSICAL]){
  c->valid&=~(PTV_DC_BIT(PTV_DC_ACTIVE)|PTV_DC_BIT(PTV_DC_PHYSICAL));
  c->status[PTV_DC_ACTIVE]=c->status[PTV_DC_PHYSICAL]=PTV_DC_VALUE;
  c->value[PTV_DC_ACTIVE]=c->value[PTV_DC_PHYSICAL]=0;
 }
 for(unsigned i=0;i<PTV_DC_COUNT;i++)if(!(c->valid&PTV_DC_BIT(i))){
  c->binding[i]=0;c->uid[i]=0;c->text_base[i]=c->text_size[i]=0;
 }
}
/* Availability diagnostics: never mint permissions. Explicitly show
 * which independent prerequisites are missing. A logical size is not
 * physical size, and physical size is not exclusive reservation. */
enum { PTV_CR_READ=1u,PTV_CR_OPERATION=2u,PTV_CR_ABI=4u,PTV_CR_SIGNAL=8u,
 PTV_CR_PHYSICAL=16u,PTV_CR_RESOURCE=32u,PTV_CR_POLICY=64u,PTV_CR_EDRAM=128u };
typedef struct {unsigned native_missing,ge_missing;} PtvCapRoutes;
static inline PtvCapRoutes ptv_dc_routes(const PtvDriverCaps *c,const PtvAccess *a,
 unsigned native_abi,unsigned ge_abi,unsigned native_signal,unsigned ge_signal,
 unsigned bank,unsigned native_ops,
 const PtvGePlan *g,unsigned policy_native,unsigned policy_ge){
 PtvCapRoutes r={0,0};
 if(!a||(a->proof!=PTV_PROOF_LOCAL_REPLAY&&a->proof!=PTV_PROOF_DRIVER_VERIFIED)||!ptv_access_can_sample_bank(a,bank))r.native_missing|=PTV_CR_READ,r.ge_missing|=PTV_CR_READ;
 /* Current recognized Native transaction implements modern only. */
 if(!a||bank!=PTV_BANK_MODERN||!native_ops||(a->ops&native_ops)!=native_ops)r.native_missing|=PTV_CR_OPERATION;
 unsigned ge_ops=bank==PTV_BANK_MODERN?(PTV_A_M_GE|PTV_A_M_RESTORE):
                 bank==PTV_BANK_LEGACY?(PTV_A_L_GE|PTV_A_L_RESTORE):0;
 if(!a||!ge_ops||(a->ops&ge_ops)!=ge_ops)r.ge_missing|=PTV_CR_OPERATION;
 if(!native_abi)r.native_missing|=PTV_CR_ABI;
 if(!ge_abi)r.ge_missing|=PTV_CR_ABI;
 if(!native_signal)r.native_missing|=PTV_CR_SIGNAL;
 if(!ge_signal)r.ge_missing|=PTV_CR_SIGNAL;
 if(!c||!(c->valid&PTV_DC_BIT(PTV_DC_PHYSICAL))||c->value[PTV_DC_PHYSICAL]!=PTV_GE_HIGH)
  r.ge_missing|=PTV_CR_PHYSICAL;
 if(!c||(c->valid&(PTV_DC_BIT(PTV_DC_ADDR)|PTV_DC_BIT(PTV_DC_ACTIVE)))!=
  (PTV_DC_BIT(PTV_DC_ADDR)|PTV_DC_BIT(PTV_DC_ACTIVE))||
  c->value[PTV_DC_ADDR]!=0x04000000u||c->value[PTV_DC_ACTIVE]!=PTV_GE_LOW)
  r.ge_missing|=PTV_CR_EDRAM;
 if(!a||!g||g->proof!=a->proof||g->scope!=PTV_GS_REQUIRED||g->physical_bytes!=PTV_GE_HIGH)
  r.ge_missing|=PTV_CR_RESOURCE;
 if(!policy_native)r.native_missing|=PTV_CR_POLICY;
 if(!policy_ge)r.ge_missing|=PTV_CR_POLICY;
 return r;
}
/* Two matching scans establish the material capability epoch. Invalid or
 * changed observations revoke stability immediately; repeated missing
 * results are stable evidence of absence, never readiness. */
typedef struct {PtvDriverCaps latest,committed;unsigned seen,stable,committed_valid,epoch;} PtvDriverTrack;
static inline void ptv_dc_track(PtvDriverTrack *t,const PtvDriverCaps *c){
 if(!t->seen||memcmp(&t->latest,c,sizeof(*c))){
  t->latest=*c;t->seen=1;t->stable=0;return;
 }
 if(!t->stable){
  t->stable=1;
  if(!t->committed_valid||memcmp(&t->committed,c,sizeof(*c))){
   t->committed=*c;t->committed_valid=1;t->epoch++;
  }
 }
}
#endif
