#ifndef PSPTV_ABI_BINDING_H
#define PSPTV_ABI_BINDING_H
#include <stdint.h>
#include <string.h>
#include "api_resolver.h"
#include "access_policy.h"

/* A role's provider mask is ABI evidence, not the resolver's discovery mask.
 * A collector must independently establish this scope on the current
 * firmware/backend before selecting it. Aliases are never callable here. */
#define PTV_ROLE_BIT(r) (1u<<(unsigned)(r))
#define PTV_ABI_DISPLAY (PTV_ROLE_BIT(PTV_DISPLAY_SET)|PTV_ROLE_BIT(PTV_DISPLAY_GET))
#define PTV_ABI_GE (PTV_ROLE_BIT(PTV_GE_SIZE)|PTV_ROLE_BIT(PTV_GE_RESIZE)|PTV_ROLE_BIT(PTV_GE_LIST_SYNC)|PTV_ROLE_BIT(PTV_GE_DRAW_SYNC)|PTV_ROLE_BIT(PTV_GE_ENQUEUE))
#define PTV_ABI_CALLBACK (PTV_ROLE_BIT(PTV_GE_CALLBACK_SET)|PTV_ROLE_BIT(PTV_GE_CALLBACK_UNSET))
#define PTV_ABI_LCDC (PTV_ROLE_BIT(PTV_LCDC_SELECT)|PTV_ROLE_BIT(PTV_LCDC_REFRESH))
/* The following canonical NIDs are observational candidates only.
 * They are NOT part of PtvRole, and have no function-pointer cast here. */
typedef struct {const char *name,*module,*library;uint32_t nid;} PtvAbiObservation;
static const PtvAbiObservation ptv_abi_observations[]={
 {"GE_PHYSICAL_SIZE","sceGE_Manager","sceGe_driver",0xC576E897u},
 {"LCDC_GET_MODE","sceLowIO_Driver","sceLcdc_driver",0xF6F413C5u},
 {"DMAC_LCD_BASE","sceLowIO_Driver","sceDmacplus_driver",0x58C380BBu}
};
typedef struct {
    uint32_t fw;
    unsigned proof;
    unsigned provider_mask[PTV_API_COUNT];
    unsigned static_lcdc_scope; /* separately verified existing import ABI */
} PtvAbiPlan;
typedef struct {
    int uid;
    uint32_t text_base,text_size;
    char name[32];
} PtvModuleRange;
typedef int (*PtvLocateModule)(uintptr_t,PtvModuleRange *);
typedef struct {
    uintptr_t address;
    unsigned role,provider;
    uint32_t nid;
    PtvModuleRange module;
} PtvBinding;
typedef struct {
    unsigned roles,family;
    PtvBinding slot[PTV_API_COUNT];
} PtvBoundGroup;
enum { PTV_STATIC_PRESET=1u,PTV_STATIC_REFRESH=2u };

static inline int ptv_abi_scope(const PtvAbiPlan *p,uint32_t fw,unsigned proof){
    return p&&(fw==0x06060010u||fw==0x06060110u)&&p->fw==fw&&p->proof==proof&&
      (proof==PTV_PROOF_LOCAL_REPLAY||proof==PTV_PROOF_DRIVER_VERIFIED);
}
/* Do not dereference/export-scan the address. The documented PSP kernel
 * module-query API supplies the text range. Restrict to aligned addresses
 * within cached kernel RAM; unfamiliar aliases remain observation-only. */
static inline int ptv_abi_kernel_address(uintptr_t address){
    return address>=0x88000000u&&address<=0x8bfffffcu&&!(address&3u);
}
static inline int ptv_abi_range_ok(const PtvModuleRange *m,uintptr_t address,
                                  const char *name){
    if(!m||!name||m->uid<0||!memchr(m->name,0,sizeof(m->name))||
       strcmp(m->name,name)||!ptv_abi_kernel_address(address)||
       !ptv_abi_kernel_address(m->text_base)||m->text_size<4||
       m->text_size>0x8c000000u-m->text_base)return 0;
    return address>=m->text_base&&address-m->text_base<=m->text_size-4u;
}
static inline int ptv_abi_module_same(const PtvModuleRange *a,const PtvModuleRange *b){
    return a->uid==b->uid&&a->text_base==b->text_base&&a->text_size==b->text_size&&
           !strncmp(a->name,b->name,sizeof(a->name));
}
static inline int ptv_bind_one(const PtvAbiPlan *p,PtvRole role,unsigned provider,
                               PtvQuery query,PtvLocateModule locate,PtvBinding *b){
    unsigned count=0;const PtvProvider *providers;
    const PtvApiDesc *d;
    memset(b,0,sizeof(*b));
    if(!p||!query||!locate||(unsigned)role>=PTV_API_COUNT)return 0;
    d=&ptv_api_desc[role];providers=ptv_providers(d->family,&count);
    if(provider>=count||!(p->provider_mask[role]&(1u<<provider)))return 0;
    /* provider_mask is explicit ABI authorization; discovery-only names
     * do not become callable without a new verified contract. */
    const PtvProvider *v=&providers[provider];
    uintptr_t address=query(d->family,provider,d->nid,v->module,v->library);
    if(!ptv_abi_kernel_address(address)||!locate(address,&b->module)||
       !ptv_abi_range_ok(&b->module,address,v->module))return 0;
    b->role=role;b->provider=provider;b->nid=d->nid;b->address=address;
    return 1;
}
/* GE may export functions from both approved libraries of the SAME loaded
 * sceGE_Manager. LCDC requires one exact provider pair. Never mix module
 * IDs, ranges, conflicting role addresses or unapproved fallback NIDs. */
static inline int ptv_bind_group(const PtvAbiPlan *p,uint32_t fw,unsigned proof,
                                 unsigned family,unsigned roles,PtvQuery query,
                                 PtvLocateModule locate,PtvBoundGroup *out){
    unsigned count=0,anchor,i,j,k;const PtvProvider *providers;
    memset(out,0,sizeof(*out));
    if(!ptv_abi_scope(p,fw,proof)||!roles||(roles&~((1u<<PTV_API_COUNT)-1u)))return 0;
    providers=ptv_providers(family,&count);
    for(i=0;i<PTV_API_COUNT;i++)if((roles&(1u<<i))&&ptv_api_desc[i].family!=family)return 0;
    for(anchor=0;anchor<count;anchor++){
        PtvBoundGroup g={0};
        unsigned first=PTV_API_COUNT;
        for(i=0;i<PTV_API_COUNT;i++){
            if(!(roles&(1u<<i)))continue;
            for(j=0;j<count;j++){
                if(family==PTV_F_LCDC?j!=anchor:strcmp(providers[anchor].module,providers[j].module)!=0)continue;
                if(!ptv_bind_one(p,(PtvRole)i,j,query,locate,&g.slot[i]))continue;
                if(first<PTV_API_COUNT&&!ptv_abi_module_same(&g.slot[first].module,&g.slot[i].module))continue;
                for(k=0;k<i;k++)if((g.roles&(1u<<k))&&g.slot[k].address==g.slot[i].address)break;
                if(k<i)continue;
                break;
            }
            if(j==count)break;
            if(first==PTV_API_COUNT)first=i;
            g.roles|=1u<<i;
        }
        if(g.roles==roles){g.family=family;*out=g;return 1;}
    }
    return 0;
}
static inline int ptv_binding_current(const PtvAbiPlan *p,const PtvBinding *b,
                                      PtvQuery query,PtvLocateModule locate){
    PtvBinding n;
    return b&&b->address&&ptv_bind_one(p,(PtvRole)b->role,b->provider,query,locate,&n)&&
        b->address==n.address&&b->nid==n.nid&&ptv_abi_module_same(&b->module,&n.module);
}
static inline int ptv_group_current(const PtvAbiPlan *p,uint32_t fw,unsigned proof,
                                    const PtvBoundGroup *g,unsigned roles,
                                    PtvQuery query,PtvLocateModule locate){
    if(!ptv_abi_scope(p,fw,proof)||!g||!roles||(roles&~((1u<<PTV_API_COUNT)-1u))||g->roles!=roles)return 0;
    unsigned first=PTV_API_COUNT;
    for(unsigned i=0;i<PTV_API_COUNT;i++)if(roles&(1u<<i)){
      const PtvBinding *b=&g->slot[i];
      if(b->role!=i||ptv_api_desc[i].family!=g->family||
         !ptv_binding_current(p,b,query,locate))return 0;
      if(first==PTV_API_COUNT)first=i;
      else if(!ptv_abi_module_same(&b->module,&g->slot[first].module)||
              (g->family==PTV_F_LCDC&&b->provider!=g->slot[first].provider))return 0;
      for(unsigned j=0;j<i;j++)if((roles&(1u<<j))&&b->address==g->slot[j].address)return 0;
    }
    return 1;
}
static inline int ptv_abi_static_lcdc(const PtvAbiPlan *p,uint32_t fw,unsigned proof,unsigned role){
    /* A known static import proven on this device may be retained even
     * when the CFW cannot resolve its dynamic equivalent. */
    return ptv_abi_scope(p,fw,proof)&&proof==PTV_PROOF_LOCAL_REPLAY&&
      (role==PTV_STATIC_PRESET||role==PTV_STATIC_REFRESH)&&(p->static_lcdc_scope&role)!=0;
}
#endif
