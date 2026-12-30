#ifndef PSPTV_ABI_ROLE_CONTRACT_H
#define PSPTV_ABI_ROLE_CONTRACT_H
#include "api_resolver.h"
/* Public PSPSDK signatures, not a permission to invoke an operation.
 * The two LCDC functions retain historical call shapes only. */
enum {PTV_AS_UNKNOWN,PTV_AS_DISPLAY_SET,PTV_AS_DISPLAY_GET,PTV_AS_U32_VOID,
 PTV_AS_INT_INT,PTV_AS_INT_INTINT,PTV_AS_ENQUEUE,PTV_AS_CALLBACK,
 PTV_AS_HISTORIC_PRESET,PTV_AS_HISTORIC_REFRESH};
static const unsigned ptv_ac_signatures[PTV_API_COUNT]={
 PTV_AS_DISPLAY_SET,PTV_AS_DISPLAY_GET,PTV_AS_U32_VOID,PTV_AS_INT_INT,
 PTV_AS_INT_INTINT,PTV_AS_INT_INT,PTV_AS_ENQUEUE,PTV_AS_CALLBACK,
 PTV_AS_INT_INT,PTV_AS_HISTORIC_PRESET,PTV_AS_HISTORIC_REFRESH
};
/* psplibdoc 6.60/6.61 NIDs. GE driver only; user library uses public
 * canonical names. LCDC's old aliases remain hypotheses, never new calls. */
static inline uint32_t ptv_ac_native_alias(unsigned role,unsigned provider){
 if(role>=PTV_API_COUNT)return 0;
 if(ptv_api_desc[role].family==PTV_F_GE&&provider==0){
  static const uint32_t native[PTV_API_COUNT]={
   [PTV_GE_SIZE]=0x5d28a52bu,[PTV_GE_RESIZE]=0xd8633888u,
   [PTV_GE_LIST_SYNC]=0x4b9554ebu,[PTV_GE_DRAW_SYNC]=0x1f6b3c34u,
   [PTV_GE_ENQUEUE]=0xafe6c9efu,[PTV_GE_CALLBACK_SET]=0x6a600875u,
   [PTV_GE_CALLBACK_UNSET]=0x0b986a8du};
  return native[role];
 }
 return ptv_api_desc[role].evidence_alias;
}
static inline int ptv_ac_documented(unsigned role,unsigned provider){
 if(role>=PTV_API_COUNT||ptv_ac_signatures[role]==PTV_AS_UNKNOWN||
    ptv_ac_signatures[role]>=PTV_AS_HISTORIC_PRESET)return 0;
 /* Do not infer that an undocumented second library exports resize. */
 return role!=PTV_GE_RESIZE||provider==0;
}
#endif
