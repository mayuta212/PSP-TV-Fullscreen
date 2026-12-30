#ifndef PSPTV_SCALER_EVIDENCE_H
#define PSPTV_SCALER_EVIDENCE_H
#include "abi_inventory.h"
#include "recognition.h"
/* Static evidence, never an instruction interpreter/call or a bank grant.
 * LowIO can include implementations for both banks. Only known aligned
 * addresses are classified; no dereferencing an instruction-derived pointer. */
enum {PTV_SR_LEGACY,PTV_SR_MODERN,PTV_SR_EXT,PTV_SR_DMA,PTV_SR_SYS,PTV_SR_COUNT};
enum {PTV_SR_NONE,PTV_SR_NO_IDENTITY,PTV_SR_RANGE,PTV_SR_CHANGED,PTV_SR_COMPLETE};
enum {PTV_SR_BUS=1u,PTV_SR_LCD_CLOCK=2u,PTV_SR_SELECT=4u};
#define PTV_SR_MAX_TEXT (512u*1024u)
typedef struct {
 uint32_t loads[PTV_SR_COUNT],stores[PTV_SR_COUNT];
 uint32_t bytes,status,uid,base,select_off,refresh_off;
} PtvScalerEvidence;
typedef struct {uint32_t value[32],known;} PtvSrDecoder;
typedef int (*PtvSrRead)(void *,uint32_t,uint32_t *);
static inline void ptv_sr_record(PtvScalerEvidence *e,uint32_t address,int store){
 unsigned region=0,bit=0;
 if(address==0xbc100050u){region=PTV_SR_SYS;bit=PTV_SR_BUS;}
 else if(address==0xbc100058u){region=PTV_SR_SYS;bit=PTV_SR_LCD_CLOCK;}
 else if(address==0xbc100060u){region=PTV_SR_SYS;bit=PTV_SR_SELECT;}
 else if(address>=0xbc800100u&&address<=0xbc80010cu&&!(address&3u)){
  region=PTV_SR_DMA;bit=1u<<((address-0xbc800100u)/4u);
 }else{
  for(unsigned i=0;i<PTV_REC_BASIC_COUNT;i++){
   if(address==0xbe140000u+ptv_rec_basic_offsets[i]){region=PTV_SR_LEGACY;bit=1u<<i;break;}
   if(address==0xbe140100u+ptv_rec_basic_offsets[i]){region=PTV_SR_MODERN;bit=1u<<i;break;}
  }
  if(!bit)for(unsigned i=0;i<PTV_REC_EXT_COUNT;i++){
   if(address==0xbe140000u+ptv_rec_ext_offsets[i]){region=PTV_SR_EXT;bit=1u<<i;break;}
  }
 }
 if(bit){if(store)e->stores[region]|=bit;else e->loads[region]|=bit;}
}
/* Conservative straight-line literal tracing. Drop all value facts on
 * branches, jumps, calls, other arithmetic, unknown instruction or chunk
 * boundary. No following branches, indirect addresses, or guessed ABI. */
static inline void ptv_sr_word(PtvSrDecoder *d,PtvScalerEvidence *e,uint32_t w){
 unsigned op=w>>26,rs=(w>>21)&31u,rt=(w>>16)&31u;
 uint32_t imm=w&0xffffu,sign=imm|((imm&0x8000u)?0xffff0000u:0u);
 uint32_t bit=1u<<rt;
 if(op==15u&&!rs&&rt){d->value[rt]=imm<<16;d->known|=bit;return;}
 if((op==13u||op==9u)&&rt){
  if(d->known&(1u<<rs)){
   d->value[rt]=op==13u?d->value[rs]|imm:d->value[rs]+sign;d->known|=bit;
  }else d->known&=~bit;
  return;
 }
 if(op==35u||op==43u){
  if(rs&&(d->known&(1u<<rs)))ptv_sr_record(e,d->value[rs]+sign,op==43u);
  if(op==35u)d->known&=~bit;
  return;
 }
 /* Preserve unrelated address registers across ordinary data ALU work.
  * Invalidate the destination, or propagate only exact register moves.
  * Branches/JR/JALR, conditional moves, special/unknown instructions
  * still clear the full state. */
 if(op==0u){
  unsigned fn=w&63u,rd=(w>>11)&31u;
  if(w==0)return;
  if(fn==0u||fn==2u||fn==3u||fn==4u||fn==6u||fn==7u||
     (fn>=0x20u&&fn<=0x27u)||fn==0x2au||fn==0x2bu){
   unsigned from=rs?rs:rt,db=1u<<rd;
   if(rd&&(fn==0x21u||fn==0x25u)&&(!rs||!rt)&&(d->known&(1u<<from))){
    d->value[rd]=d->value[from];d->known|=db;
   }else d->known&=~db;
   return;
  }
 }
 if(op>=8u&&op<=14u){d->known&=~bit;return;}
 d->known=0;
}
static inline int ptv_sr_anchor(const PtvAcGroup *g,const PtvDriverIo *io){
 return g&&g->family==PTV_F_LCDC&&g->roles&&!(g->roles&~PTV_ABI_LCDC)&&
  (g->roles!=PTV_ABI_LCDC||ptv_ac_same_module(&g->slot[PTV_LCDC_SELECT],&g->slot[PTV_LCDC_REFRESH]))&&
  ptv_ac_current(g,io);
}
static inline const PtvAcSlot *ptv_sr_slot(const PtvAcGroup *g){
 return &g->slot[(g->roles&PTV_ROLE_BIT(PTV_LCDC_SELECT))?PTV_LCDC_SELECT:PTV_LCDC_REFRESH];
}
static inline uint32_t ptv_sr_offset(const PtvAcGroup *g,unsigned role,uint32_t base){
 return (g->roles&PTV_ROLE_BIT(role))?(uint32_t)(g->slot[role].address-base):UINT32_MAX;
}
/* Scan only current resident LowIO text, never a guessed physical block.
 * Revalidate at each 16 KiB boundary and discard all partial evidence on
 * changed identity, cancellation, invalid range or incomplete read. */
static inline PtvScalerEvidence ptv_sr_scan(const PtvAcGroup *g,const PtvDriverIo *io,PtvSrRead word){
 PtvScalerEvidence e={0};e.status=PTV_SR_NO_IDENTITY;
 if(!word||!ptv_sr_anchor(g,io))return e;
 const PtvAcSlot *s=ptv_sr_slot(g);
 uint32_t base=s->base,size=s->size;
 if(size>PTV_SR_MAX_TEXT||size<4u||(size&3u)){e.status=PTV_SR_RANGE;return e;}
 for(uint32_t n=0;n<size;){
  PtvSrDecoder d={0};uint32_t count=size-n;if(count>16384u)count=16384u;
  if(!ptv_sr_anchor(g,io))goto changed;
  for(uint32_t i=0;i<count;i+=4u){
   uint32_t w;
   if(!word(io->ctx,base+n+i,&w))goto changed;
   ptv_sr_word(&d,&e,w);
  }
  n+=count;
 }
 if(!ptv_sr_anchor(g,io))goto changed;
 e.status=PTV_SR_COMPLETE;e.bytes=size;e.uid=(uint32_t)s->uid;e.base=base;
 e.select_off=ptv_sr_offset(g,PTV_LCDC_SELECT,base);
 e.refresh_off=ptv_sr_offset(g,PTV_LCDC_REFRESH,base);
 return e;
changed:
 memset(&e,0,sizeof(e));e.status=PTV_SR_CHANGED;return e;
}
/* Per-register coverage is not a proof that the hardware has the region,
 * or that the referenced path is the one running. No scaler or DMA reads
 * follow from it. The only new diagnostic scope is the two documented
 * always-addressable system-controller clock status words. Never use the
 * generic clock select register as a LCDC clock selector. */
static inline unsigned ptv_sr_clock_scope(const PtvScalerEvidence *e){
 return e&&e->status==PTV_SR_COMPLETE?e->loads[PTV_SR_SYS]&(PTV_SR_BUS|PTV_SR_LCD_CLOCK):0;
}
typedef struct {uint32_t scope,valid,bus,clock,enabled,signal;} PtvScalerClocks;
static inline PtvScalerClocks ptv_sr_clock_observe(const PtvScalerEvidence *e,const PtvAcGroup *g,
 const PtvDriverIo *driver,const PtvRecIo *io){
 PtvScalerClocks r={0};r.scope=ptv_sr_clock_scope(e);
 if(!r.scope||!io||!io->api||!io->read32||!ptv_sr_anchor(g,driver))return r;
 const PtvAcSlot *s=ptv_sr_slot(g);
 if(e->uid!=(uint32_t)s->uid||e->base!=s->base||e->bytes!=s->size||
    e->select_off!=ptv_sr_offset(g,PTV_LCDC_SELECT,s->base)||
    e->refresh_off!=ptv_sr_offset(g,PTV_LCDC_REFRESH,s->base))return r;
 PtvRecApi a={0},b={0};uint32_t v[2]={0},again[2]={0};
 static const uint32_t addr[]={0xbc100050u,0xbc100058u};
 io->api(io->ctx,&a);
 if(!ptv_rec_api_ok(&a)||!ptv_rec_mode(&a))return r;
 r.signal=ptv_signal(a.mode,a.w,a.h);
 for(unsigned k=0;k<2;k++)for(unsigned i=0;i<2;i++)if(r.scope&(1u<<i)){
  if(!driver->allowed(driver->ctx)||!io->read32(io->ctx,addr[i],k?&again[i]:&v[i]))return r;
 }
 io->api(io->ctx,&b);
 if(!ptv_rec_api_same(&a,&b)||!ptv_sr_anchor(g,driver))return r;
 for(unsigned i=0;i<2;i++)if((r.scope&(1u<<i))&&v[i]==again[i]){
  r.valid|=1u<<i;
  if(!i){r.bus=v[i];if(v[i]&(1u<<4))r.enabled|=PTV_SR_BUS;}
  else {r.clock=v[i];if(v[i]&(1u<<18))r.enabled|=PTV_SR_LCD_CLOCK;}
 }
 return r;
}
#endif
