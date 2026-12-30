#ifndef PSPTV_LOCAL_REPLAY_H
#define PSPTV_LOCAL_REPLAY_H
#include "recognition.h"
#include "abi_binding.h"
/* Private calibration: known current physical device, not transferable
 * discovery. This declaration must be explicitly supplied ON the same PSP
 * tested with FIX13. It is not proof of identity on another device.
 * Exact firmware/chip values come from the user's FIX13 physical trace. */
#define PTV_LOCAL_REPLAY_MS "ms0:/PSPTVFullscreen_LOCAL_REPLAY.txt"
#define PTV_LOCAL_REPLAY_EF "ef0:/PSPTVFullscreen_LOCAL_REPLAY.txt"
#define PTV_LOCAL_REPLAY_TEXT "FIX13_LOCAL_VERIFIED_SAME_DEVICE\nFW=06060010\nTACHYON=00810000\n"
static inline int ptv_local_replay(const unsigned char *claim,unsigned n,
      uint32_t fw,uint32_t chip,PtvRecPlan *r,PtvAbiPlan *abi){
 memset(r,0,sizeof(*r));memset(abi,0,sizeof(*abi));
 if(!claim||n!=sizeof(PTV_LOCAL_REPLAY_TEXT)-1||
    memcmp(claim,PTV_LOCAL_REPLAY_TEXT,n)||fw!=0x06060010u||chip!=0x00810000u)return 0;
 /* Only the independently known device attestation justifies reuse.
  * No automatic permission for any unit sharing this silicon. */
 PtvAccessEvidence e={fw,chip,0x06060010u,0x00810000u,
   PTV_PROOF_LOCAL_REPLAY,1,PTV_R_MODERN|PTV_R_CLOCK_ENABLE|PTV_R_CLOCK_SELECT,
   PTV_A_M_PRESET|PTV_A_M_REFRESH};
 r->permit=ptv_access_issue(&e);
 r->read_modes=PTV_MODE_D1|PTV_MODE_D2|PTV_MODE_6D1|PTV_MODE_2D2;
 r->clock_modes=r->clock_select_modes=PTV_MODE_2D2;
 abi->fw=fw;abi->proof=PTV_PROOF_LOCAL_REPLAY;
 abi->static_lcdc_scope=PTV_STATIC_PRESET|PTV_STATIC_REFRESH;
 return !!r->permit.ops;
}
#endif
