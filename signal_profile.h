#ifndef PSPTV_SIGNAL_PROFILE_H
#define PSPTV_SIGNAL_PROFILE_H
#include <stdint.h>

/* Observations only; no hardware access or model number in this header. */
typedef enum {
 PTV_SIG_UNKNOWN=0, PTV_SIG_LCD, PTV_SIG_I_MENU, PTV_SIG_P_MENU,
 PTV_SIG_I_GAME, PTV_SIG_P_GAME
} PtvSignal;
enum { PTV_BANK_UNKNOWN=0,PTV_BANK_LEGACY=1,PTV_BANK_MODERN=2 };
enum { PTV_READ_BASIC=1,PTV_READ_EXT=2,PTV_READ_SYS=4,PTV_READ_DMA=8 };

static inline PtvSignal ptv_signal(uint32_t mode,uint32_t w,uint32_t h){
 if(w==480&&h==272){
  if(!mode)return PTV_SIG_LCD;
  if(mode==0x6d1u)return PTV_SIG_I_GAME;
  if(mode==0x2d2u)return PTV_SIG_P_GAME;
 }
 if(w==720){
  if(h==503&&(mode==0xd1u||mode==0x1d1u))return PTV_SIG_I_MENU;
  if(h==480&&(mode==0xd2u||mode==0x1d2u))return PTV_SIG_P_MENU;
 }
 return PTV_SIG_UNKNOWN;
}
static inline int ptv_game_signal(PtvSignal s){
 return s==PTV_SIG_I_GAME||s==PTV_SIG_P_GAME;
}
static inline int ptv_tv_signal(PtvSignal s){
 return ptv_game_signal(s)||s==PTV_SIG_I_MENU||s==PTV_SIG_P_MENU;
}
static inline unsigned ptv_active_bank(uint32_t legacy,uint32_t modern){
 if(legacy==3&&modern==0)return PTV_BANK_LEGACY;
 if(legacy==0&&modern==3)return PTV_BANK_MODERN;
 return PTV_BANK_UNKNOWN;
}
static inline unsigned ptv_required_mask(unsigned bank){
 if(bank==PTV_BANK_LEGACY)return PTV_READ_BASIC|PTV_READ_DMA;
 if(bank==PTV_BANK_MODERN)return PTV_READ_BASIC|PTV_READ_EXT|PTV_READ_DMA;
 return 0;
}

typedef struct {
 uint32_t mode,w,h,syncdiff,xres,yres,shiftx,shifty,realx,realy;
 uint32_t enabled,inx,iny;
} PtvGeometry;
typedef enum {
 PTV_GEOM_UNKNOWN=0, PTV_GEOM_P_BASE, PTV_GEOM_I_BASE,
 PTV_GEOM_P_SCALED, PTV_GEOM_I_SCALED
} PtvGeometryKind;
/* The measured modern Native shapes. A shape match is not permission to
 * call a preset or refresh function. Other layouts remain observable. */
static inline PtvGeometryKind ptv_modern_geometry(const PtvGeometry *g){
 PtvSignal s=ptv_signal(g->mode,g->w,g->h);
 if(!ptv_game_signal(s)||g->syncdiff!=1u||g->xres!=720u)return PTV_GEOM_UNKNOWN;
 int inter=s==PTV_SIG_I_GAME;
 if((!inter&&g->yres!=480u)||(inter&&g->yres!=479u&&g->yres!=480u))return PTV_GEOM_UNKNOWN;
 if(g->enabled==0u&&g->realx==480u&&g->realy==272u&&g->shiftx==120u&&
    g->shifty==(inter?103u:104u)&&(!inter||g->yres==479u))
  return inter?PTV_GEOM_I_BASE:PTV_GEOM_P_BASE;
 if(g->enabled==1u&&g->realx==698u&&(g->realy==360u||g->realy==480u)&&
    g->inx==480u&&g->iny==272u)
  return inter?PTV_GEOM_I_SCALED:PTV_GEOM_P_SCALED;
 return PTV_GEOM_UNKNOWN;
}
#endif
