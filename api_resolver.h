#ifndef PSPTV_API_RESOLVER_H
#define PSPTV_API_RESOLVER_H
#include <stdint.h>

typedef enum {
    PTV_DISPLAY_SET, PTV_DISPLAY_GET,
    PTV_GE_SIZE, PTV_GE_RESIZE, PTV_GE_LIST_SYNC, PTV_GE_DRAW_SYNC,
    PTV_GE_ENQUEUE, PTV_GE_CALLBACK_SET, PTV_GE_CALLBACK_UNSET,
    PTV_LCDC_SELECT, PTV_LCDC_REFRESH, PTV_API_COUNT
} PtvRole;
enum { PTV_F_DISPLAY, PTV_F_GE, PTV_F_LCDC };
enum { PTV_LCDC_LOWIO=4 };

typedef struct {
    const char *module,*library;
    unsigned call_candidate;
} PtvProvider;
typedef struct {
    const char *name;
    uint32_t nid, evidence_alias;
    unsigned family;
} PtvApiDesc;
typedef struct {
    uintptr_t address;               /* only a primary, approved candidate */
    uint32_t nid, mask, alias_mask;   /* primary and evidence-only alias hits */
    unsigned provider;
} PtvApiResult;
typedef uintptr_t (*PtvQuery)(unsigned family,unsigned provider,uint32_t nid,
                              const char *module,const char *library);

#define PTV_NO_PROVIDER 0xffffffffu
static const PtvProvider ptv_display_providers[]={
    {"sceDisplay_Service","sceDisplay",1}
};
static const PtvProvider ptv_ge_providers[]={
    {"sceGE_Manager","sceGe_driver",1},{"sceGE_Manager","sceGe_user",1}
};
/* Preserve the FIX12 four candidate bits. lowio is the documented library
 * container; the module name is a candidate until confirmed on hardware.
 * Legacy names and canonical aliases are observation-only for now. */
static const PtvProvider ptv_lcdc_providers[]={
    {"sceLcdc_Driver","sceLcdc_driver",0},
    {"sceLcdc_Service","sceLcdc_driver",0},
    {"sceLcdc_driver","sceLcdc_driver",0},
    {"sceLCDC_Driver","sceLcdc_driver",0},
    {"sceLowIO_Driver","sceLcdc_driver",1}
};
static const PtvApiDesc ptv_api_desc[PTV_API_COUNT]={
    {"DISPLAY_SET",0x289D82FEu,0,PTV_F_DISPLAY},
    {"DISPLAY_GET",0xEEDA2E54u,0,PTV_F_DISPLAY},
    {"GE_SIZE",0x1F6752ADu,0,PTV_F_GE},
    {"GE_RESIZE",0x5BAA5439u,0,PTV_F_GE},
    {"GE_LIST_SYNC",0x03444EB4u,0,PTV_F_GE},
    {"GE_DRAW_SYNC",0xB287BD61u,0,PTV_F_GE},
    {"GE_ENQUEUE",0xAB49E76Au,0,PTV_F_GE},
    {"GE_CALLBACK_SET",0xA4FC06A4u,0,PTV_F_GE},
    {"GE_CALLBACK_UNSET",0x05DB22CEu,0,PTV_F_GE},
    /* psplibdoc lowio.prx / sceLcdc_driver, 6.60--6.61.
     * Alias NIDs are documented relationships, not callable validation. */
    {"LCDC_SELECT",0x451FE1A1u,0x641E6EFDu,PTV_F_LCDC},
    {"LCDC_REFRESH",0xE9DBD35Fu,0x0BC2B5E2u,PTV_F_LCDC}
};
static const PtvProvider *ptv_providers(unsigned family,unsigned *count){
    switch(family){
    case PTV_F_DISPLAY:*count=sizeof(ptv_display_providers)/sizeof(ptv_display_providers[0]);return ptv_display_providers;
    case PTV_F_GE:*count=sizeof(ptv_ge_providers)/sizeof(ptv_ge_providers[0]);return ptv_ge_providers;
    case PTV_F_LCDC:*count=sizeof(ptv_lcdc_providers)/sizeof(ptv_lcdc_providers[0]);return ptv_lcdc_providers;
    default:*count=0;return 0;
    }
}
/* Evidence scan may query all providers; operational lookup is restricted
 * to primary NID and approved provider and preserves established priority.
 * Discovery never calls the returned function or authorizes an operation. */
static inline PtvApiResult ptv_api_find(PtvRole role,PtvQuery query,int evidence){
    PtvApiResult r={0,0,0,0,PTV_NO_PROVIDER};
    const PtvProvider *p;
    const PtvApiDesc *d;
    unsigned n,i;
    if((unsigned)role>=PTV_API_COUNT||!query)return r;
    d=&ptv_api_desc[role];p=ptv_providers(d->family,&n);
    r.nid=d->nid;
    for(i=0;i<n;i++){
        uintptr_t address;
        if(!evidence&&!p[i].call_candidate)continue;
        address=query(d->family,i,d->nid,p[i].module,p[i].library);
        if(address){
            r.mask|=1u<<i;
            if(p[i].call_candidate&&!r.address){
                r.address=address;r.provider=i;
                if(!evidence)break;
            }
        }else if(evidence&&d->evidence_alias&&
                 query(d->family,i,d->evidence_alias,p[i].module,p[i].library)){
            r.alias_mask|=1u<<i;
        }
    }
    return r;
}
static inline int ptv_lcdc_pair(PtvApiResult a,PtvApiResult b){
    return a.address&&b.address&&a.address!=b.address&&
           a.provider==b.provider&&a.provider==PTV_LCDC_LOWIO&&
           a.nid==ptv_api_desc[PTV_LCDC_SELECT].nid&&
           b.nid==ptv_api_desc[PTV_LCDC_REFRESH].nid;
}
static inline int ptv_api_same(PtvApiResult a,PtvApiResult b){
    return a.address&&a.address==b.address&&a.provider==b.provider&&a.nid==b.nid;
}
#endif
