/* Model-independent observations from already-collected Row. No MMIO.
 * The read mask is the source of truth: zero data without a mask is unknown. */
enum {
 PTV_OBS_COHERENT=1, PTV_OBS_DMA_FB=2, PTV_OBS_PENDING=4,
 PTV_OBS_COMPLETE=8, PTV_OBS_GAME=16, PTV_OBS_ACTIVE_BANK=32
};
enum { PTV_SCALER_UNKNOWN,PTV_SCALER_DISABLED,PTV_SCALER_ENABLED,PTV_SCALER_OTHER };
enum { PTV_COEF_UNKNOWN,PTV_COEF_ZERO,PTV_COEF_PRESENT };
typedef struct {
 uint32_t signal,read_bank,active_bank,mask,flags,geometry,scaler,coeff;
 uint32_t xres,yres,shiftx,shifty,realx,realy,inputx,inputy,display_flags,clock_flags;
 uint32_t dma_width,dma_stride,dma_raw;
} PtvCaps;

static PtvGeometry geometry_from_row(const Row *r){
 PtvGeometry g={r->mode,r->w,r->h,r->reg[1],r->reg[6],r->reg[10],
  r->reg[12],r->reg[11],r->reg[13],r->reg[14],r->scaler[0],r->scaler[1],r->scaler[2]};
 return g;
}
static PtvCaps observe_caps(const Row *r,int split){
 PtvCaps c={0};
 c.signal=r->mr?PTV_SIG_UNKNOWN:ptv_signal(r->mode,r->w,r->h);
 c.read_bank=r->bank;c.mask=r->mask;
 /* A split snapshot may classify a shape, but never a coherent frame. */
 if(!split&&(!recognition_enabled||r->rec_coherent)&&!r->mr&&!r->fr&&!r->pr&&r->v0==r->v1)c.flags|=PTV_OBS_COHERENT;
 if(!r->pr&&r->pending&&r->pstride&&r->pfmt<=3)c.flags|=PTV_OBS_PENDING;
 if(ptv_game_signal((PtvSignal)c.signal))c.flags|=PTV_OBS_GAME;
 if(r->mask&PTV_READ_BASIC){
  if(r->bank==PTV_BANK_LEGACY)c.active_bank=ptv_active_bank(r->reg[0],r->legacy);
  else if(r->bank==PTV_BANK_MODERN)c.active_bank=ptv_active_bank(r->legacy,r->reg[0]);
  /* A contradictory opposite controller is not an alternative safe bank. */
  if(c.active_bank!=c.read_bank)c.active_bank=PTV_BANK_UNKNOWN;
  if(c.active_bank)c.flags|=PTV_OBS_ACTIVE_BANK;
  c.xres=r->reg[6];c.yres=r->reg[10];c.shiftx=r->reg[12];c.shifty=r->reg[11];
  c.realx=r->reg[13];c.realy=r->reg[14];
 }
 if(r->mask&PTV_READ_EXT){
  c.scaler=r->scaler[0]==0?PTV_SCALER_DISABLED:r->scaler[0]==1?PTV_SCALER_ENABLED:PTV_SCALER_OTHER;
  c.inputx=r->scaler[1];c.inputy=r->scaler[2];
  c.coeff=(r->scaler[3]|r->scaler[4]|r->scaler[5]|r->scaler[6])?PTV_COEF_PRESENT:PTV_COEF_ZERO;
  c.display_flags=r->scaler[7];c.clock_flags=r->scaler[8];
  if(c.active_bank==PTV_BANK_MODERN){
   PtvGeometry g=geometry_from_row(r);c.geometry=ptv_modern_geometry(&g);
  }
 }
 if(r->mask&PTV_READ_DMA){
  c.dma_width=r->dma[2];c.dma_stride=r->dma[3];c.dma_raw=r->dma[1];
  if(!split&&!r->fr&&r->fb&&PHYS(r->fb)==PHYS(r->dma[0])&&r->stride==r->dma[3])c.flags|=PTV_OBS_DMA_FB;
 }
 if(!split&&complete_sample(r))c.flags|=PTV_OBS_COMPLETE;
 return c;
}
static PtvCaps previous_caps;
static int have_previous_caps;
#define PTV_CAPS_LOG_LIMIT 12u
static unsigned caps_logged,caps_omitted,caps_last_t;
static void caps_line(const char *tag,const PtvCaps *c){
 uint32_t a[]={c->signal,c->read_bank,c->active_bank,c->mask,c->flags,c->geometry,c->scaler,c->coeff,
  c->xres,c->yres,c->shiftx,c->shifty,c->realx,c->realy,c->inputx,c->inputy,c->display_flags,c->clock_flags,
  c->dma_width,c->dma_stride,c->dma_raw};
 line(tag,a,N(a));
}
static void log_caps(const Row *r){
 if(!recognition_enabled&&!boot_active)return; /* No new hot-path logging on validated routes. */
 PtvCaps c=observe_caps(r,0);
 if(!have_previous_caps||memcmp(&c,&previous_caps,sizeof(c))){
  /* The raw ROW/EXT/DMA records remain authoritative. Bound this extra
   * summary even if the game changes shape/API flags rapidly. */
  if(caps_logged>=PTV_CAPS_LOG_LIMIT||(caps_logged>=4&&r->t-caps_last_t<1000000u)){caps_omitted++;return;}
  caps_logged++;caps_last_t=r->t;
  caps_line(" CAPS signal readBank activeBank mask flags geometry scaler coeff xres yres shiftx shifty realx realy inputx inputy display clock dmaWidth dmaStride dmaRaw",&c);
  previous_caps=c;have_previous_caps=1;
 }
}
static void report_caps_cost(void){
 if(recognition_enabled||boot_active){uint32_t a[]={caps_logged,caps_omitted};line("CAPS_SUMMARY logged omitted",a,N(a));}
}
/* Explicit read-only snapshot: basic excludes ctrl; ext may be absent.
 * Never set DMA or complete-sample bits on a staged snapshot. */
#ifdef HOST_TEST
static void log_split_caps(const Row *r,unsigned observed_bank,const uint32_t *b,const uint32_t *e){
 Row copy=*r;
 copy.bank=observed_bank;copy.mask=PTV_READ_BASIC;copy.reg[0]=3;copy.legacy=0;
 memcpy(copy.reg+1,b,sizeof(copy.reg)-sizeof(copy.reg[0]));
 if(e){copy.mask|=PTV_READ_EXT;memcpy(copy.scaler,e,sizeof(copy.scaler));}
 PtvCaps c=observe_caps(&copy,1);
 caps_line(" CAPS_SPLIT signal readBank activeBank mask flags geometry scaler coeff xres yres shiftx shifty realx realy inputx inputy display clock dmaWidth dmaStride dmaRaw",&c);
}

#endif
