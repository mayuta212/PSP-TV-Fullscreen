#ifndef PSPTV_NATIVE_POLICY_H
#define PSPTV_NATIVE_POLICY_H
#include "signal_profile.h"

/* All policies describe observed signals, not a model number. A caller must
 * independently establish safe read access and its permitted call backend. */
#define PTV_NATIVE_EARLY_US 600000u
#define PTV_NATIVE_STABLE_US 450000u
#define PTV_NATIVE_STARTUP_US 12000000u

typedef enum {
 PTV_NATIVE_NO_CALL=0,        /* no selector/refresh invocation */
 PTV_NATIVE_ALREADY_SCALED=1, /* observed scaler, without an invocation */
 PTV_NATIVE_UNCONFIRMED=2,    /* invoked: side effects may remain */
 PTV_NATIVE_CONFIRMED=3       /* invoked: scaled geometry observed at end */
} PtvNativeResult;
static inline PtvNativeResult ptv_native_result(int called,int scaled){
 return called?(scaled?PTV_NATIVE_CONFIRMED:PTV_NATIVE_UNCONFIRMED):
               (scaled?PTV_NATIVE_ALREADY_SCALED:PTV_NATIVE_NO_CALL);
}
static inline int ptv_native_preset(int aspect){
 return aspect==0?5:aspect==1?1:0;
}
static inline int ptv_native_hw_format(uint32_t format){
 return format<=3?(int)((0x39u>>(format*2u))&3u):-1;
}
static inline int ptv_native_early_shape(uint32_t mode,uint32_t w,uint32_t h,
                                        uint32_t xres,uint32_t yres){
 /* Only the measured 0xd1 transition, not every interlaced menu. */
 return ptv_signal(mode,w,h)==PTV_SIG_I_MENU&&mode==0xd1u&&xres==720&&yres==503;
}
static inline int ptv_native_early(uint32_t mode,uint32_t w,uint32_t h,
                                  uint32_t xres,uint32_t yres,uint32_t elapsed){
 return elapsed<=PTV_NATIVE_EARLY_US&&ptv_native_early_shape(mode,w,h,xres,yres);
}
/* The established static backend is not granted by an MMIO observation:
 * both the pre-experiment permission and configured read bank must agree.
 * The worker independently verifies the actual active controller. */
static inline int ptv_native_static_auto(unsigned verified_bank,unsigned read_bank,
                                          unsigned filter,int vsh,int trace){
 return verified_bank==PTV_BANK_MODERN&&read_bank==PTV_BANK_MODERN&&
        !filter&&!vsh&&!trace;
}
/* A failed or absent configuration does not opt in to a new operation.
 * After ANY Native invocation, even an error, hidden preset state could
 * remain. Never infer safe rollback from a base-shaped LCDC snapshot. */
static inline int ptv_native_can_fallback(PtvNativeResult result,int explicit_auto){
 return explicit_auto&&result==PTV_NATIVE_NO_CALL;
}
#endif
