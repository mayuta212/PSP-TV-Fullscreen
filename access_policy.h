#ifndef PSPTV_ACCESS_POLICY_H
#define PSPTV_ACCESS_POLICY_H
#include "signal_profile.h"

/* FIX14 review03: pure authorization boundary, NOT wired to hardware yet.
 * A proven scope is supplied by the evidence collector, not inferred from
 * a matching chip, discovered address, user marker, or signal shape. */
enum {
 PTV_R_CTRL_L=1u<<0, PTV_R_CTRL_M=1u<<1,
 PTV_R_BASIC_L=1u<<2, PTV_R_BASIC_M=1u<<3,
 PTV_R_EXT=1u<<4, PTV_R_CLOCK_ENABLE=1u<<5,
 PTV_R_CLOCK_SELECT=1u<<6, PTV_R_SCANOUT=1u<<7,
 PTV_R_DMA_CLOCK=1u<<8,
 PTV_R_ALL=0x1ffu
};
enum {
 PTV_A_L_PRESET=1u<<0,
 PTV_A_M_PRESET=1u<<1,
 PTV_A_M_REFRESH=1u<<2,
 PTV_A_L_GE=1u<<3,
 PTV_A_M_GE=1u<<4,
 PTV_A_L_RESTORE=1u<<5,
 PTV_A_M_RESTORE=1u<<6,
 PTV_A_M_HOME_REPAIR=1u<<7,
 PTV_A_ALL=0xffu
};
enum {
 PTV_PROOF_NONE=0,
 PTV_PROOF_LOCAL_REPLAY,     /* current device independently validated */
 PTV_PROOF_DRIVER_VERIFIED  /* driver-backed experimental contract */
};
typedef struct {
 uint32_t current_fw,current_chip,proven_fw,proven_chip;
 unsigned proof,device_binding_verified,read_scope,operation_scope;
} PtvAccessEvidence;
typedef struct {
 unsigned reads,ops,proof;
} PtvAccess;

#define PTV_R_CONTROLS (PTV_R_CTRL_L|PTV_R_CTRL_M)
#define PTV_R_LEGACY (PTV_R_CONTROLS|PTV_R_BASIC_L|PTV_R_SCANOUT)
#define PTV_R_MODERN (PTV_R_CONTROLS|PTV_R_BASIC_M|PTV_R_EXT|PTV_R_SCANOUT)

/* Equality is necessary to reuse evidence, never sufficient.
 * In particular, identical chip versions can belong to untested devices.
 * Scope is independently established, not picked by the chip value. */
static inline PtvAccess ptv_access_issue(const PtvAccessEvidence *e){
 PtvAccess a={0,0,0};
 if(!e||!e->device_binding_verified||
    (e->proof!=PTV_PROOF_LOCAL_REPLAY&&e->proof!=PTV_PROOF_DRIVER_VERIFIED)||
    (e->current_fw!=0x06060010u&&e->current_fw!=0x06060110u)||
    !e->current_chip||e->current_chip==UINT32_MAX||
    e->current_fw!=e->proven_fw||e->current_chip!=e->proven_chip||
    (e->read_scope&~PTV_R_ALL)||(e->operation_scope&~PTV_A_ALL))return a;
 a.reads=e->read_scope;a.ops=e->operation_scope;a.proof=e->proof;
 if((a.reads&PTV_R_LEGACY)!=PTV_R_LEGACY)
  a.ops&=~(PTV_A_L_PRESET|PTV_A_L_GE|PTV_A_L_RESTORE);
 if((a.reads&PTV_R_MODERN)!=PTV_R_MODERN)
  a.ops&=~(PTV_A_M_PRESET|PTV_A_M_REFRESH|PTV_A_M_GE|PTV_A_M_RESTORE|PTV_A_M_HOME_REPAIR);
 /* No GE takeover without an independently authorized cleanup path. */
 if(!(a.ops&PTV_A_L_RESTORE))a.ops&=~PTV_A_L_GE;
 if(!(a.ops&PTV_A_M_RESTORE))a.ops&=~PTV_A_M_GE;
 if(!(a.ops&PTV_A_M_RESTORE))a.ops&=~PTV_A_M_HOME_REPAIR;
 return a;
}
static inline unsigned ptv_read_region(uint32_t addr){
 if(addr==0xbe140000u)return PTV_R_CTRL_L;
 if(addr==0xbe140100u)return PTV_R_CTRL_M;
 if(addr==0xbc100058u)return PTV_R_CLOCK_ENABLE;
 if(addr==0xbc100050u)return PTV_R_DMA_CLOCK;
 if(addr==0xbc100060u)return PTV_R_CLOCK_SELECT;
 switch(addr){
 case 0xbc800100u:case 0xbc800104u:case 0xbc800108u:case 0xbc80010cu:
  return PTV_R_SCANOUT;
 case 0xbe140180u:case 0xbe140184u:case 0xbe140188u:case 0xbe14018cu:
 case 0xbe140190u:case 0xbe140194u:case 0xbe140198u:case 0xbe1401a0u:case 0xbe1401b0u:
  return PTV_R_EXT;
 }
 if((addr&0xffffff00u)==0xbe140000u||(addr&0xffffff00u)==0xbe140100u){
  switch(addr&0xffu){
  case 4:case 8:case 0x10:case 0x14:case 0x18:case 0x1c:case 0x20:case 0x24:
  case 0x28:case 0x2c:case 0x40:case 0x44:case 0x48:case 0x4c:case 0x50:
   return (addr&0x100u)?PTV_R_BASIC_M:PTV_R_BASIC_L;
  }
 }
 return 0; /* No whole-block, arbitrary offset or implicit alternate bank. */
}
/* Address permission alone is not a license to read while powered down
 * or in an unverified signal transition. Stage04 adds timing/clock gates. */
static inline int ptv_access_can_read(const PtvAccess *a,uint32_t addr){
 unsigned region=ptv_read_region(addr);
 return a&&region&&(a->reads&region)!=0;
}
static inline int ptv_access_can_sample_bank(const PtvAccess *a,unsigned bank){
 unsigned need=bank==PTV_BANK_LEGACY?PTV_R_LEGACY:
               bank==PTV_BANK_MODERN?PTV_R_MODERN:0;
 return a&&need&&(a->reads&need)==need;
}
typedef struct {
 unsigned active_bank,coherent,signal,mode;
 unsigned profile_confirmed,abi_confirmed,owned_target;
 unsigned cleanup_target_confirmed,repair_target_confirmed;
} PtvAccessState;
/* Necessary authorization gate only. The operation-specific checks for
 * exact timing, source, shape, vblank, queue, ownership and deadlines still
 * apply immediately before the operation. Never use a split snapshot here.
 * Cleanup is allowed only when current ownership/geometry proof survives,
 * including an explicitly authorized HOME repair; never merely on mode. */
static inline int ptv_access_can_operate(const PtvAccess *a,unsigned op,
                                         const PtvAccessState *s){
 if(!a||!s||!op||(op&(op-1u))||!(a->ops&op)||
    !s->coherent||!s->profile_confirmed||
    !ptv_access_can_sample_bank(a,s->active_bank))return 0;
 int game=(s->signal==PTV_SIG_I_GAME&&s->mode==0x6d1u)||
          (s->signal==PTV_SIG_P_GAME&&s->mode==0x2d2u);
 switch(op){
 case PTV_A_L_PRESET:
  return s->active_bank==PTV_BANK_LEGACY&&s->abi_confirmed&&
    ((s->signal==PTV_SIG_I_MENU&&s->mode==0xd1u)||
     (s->signal==PTV_SIG_P_MENU&&s->mode==0xd2u));
 case PTV_A_M_PRESET:
  return s->active_bank==PTV_BANK_MODERN&&s->abi_confirmed&&
    ((s->signal==PTV_SIG_I_MENU&&s->mode==0xd1u)||
     (s->signal==PTV_SIG_P_GAME&&s->mode==0x2d2u));
 case PTV_A_M_REFRESH:
  return s->active_bank==PTV_BANK_MODERN&&s->abi_confirmed&&
         s->signal==PTV_SIG_P_GAME&&s->mode==0x2d2u;
 case PTV_A_L_GE:case PTV_A_M_GE:
  return s->active_bank==(op==PTV_A_L_GE?PTV_BANK_LEGACY:PTV_BANK_MODERN)&&
         s->abi_confirmed&&s->owned_target&&game;
 case PTV_A_L_RESTORE:case PTV_A_M_RESTORE:
  return s->active_bank==(op==PTV_A_L_RESTORE?PTV_BANK_LEGACY:PTV_BANK_MODERN)&&
         s->cleanup_target_confirmed&&game;
 case PTV_A_M_HOME_REPAIR:
  /* HOME may retain GAME API mode; require the exact stale owned
   * output after independently verified external handoff, not menu mode. */
  return s->active_bank==PTV_BANK_MODERN&&s->abi_confirmed&&s->owned_target&&
         s->repair_target_confirmed&&game;
 }
 return 0;
}
#endif
