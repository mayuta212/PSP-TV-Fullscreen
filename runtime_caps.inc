#include "capability_profile.h"
#include "abi_inventory.h"
#include "driver_ge.h"
#include "legacy_route.h"
/* The collector is independent of disk I/O. It executes only typed
 * documented getters, not LCDC/DMAC candidates whose ABI is unresolved. */
typedef struct {
 PtvDriverTrack track,structure;
 PtvCapabilityProfile profile;
 PtvAbiInventory abi_inventory;
 PtvScalerEvidence scaler;
 PtvScalerClocks clocks;
 PtvDriverNativeRead dn;
 PtvAcGroup dn_group;
 unsigned dn_missing,dn_last_ops,dn_input_seen,dn_input_ok,input_preference_known;
 PtvDriverGe dg;
 PtvLegacyPrep legacy;
 PtvAcSlot legacy_slot;
 Row legacy_row;
 uint32_t legacy_bootstrap_at;
 unsigned legacy_bootstrap_seen,legacy_pair;
 PtvAcGroup dg_ge,dg_display;
 uint32_t profile_us,scan_signal;
 uint32_t last_poll,signal_us;
 unsigned scans,pending,profile_pending;
 PtvCapRoutes routes;
} RecDriverCaps;
static RecDriverCaps rec_driver;
#ifdef HOST_TEST
/* Host integration supplies explicit synthetic metadata and return values.
 * Never cast a host address to a PSP function. */
static uintptr_t cap_test_query(unsigned,unsigned,uint32_t,const char *,const char *);
static int cap_test_locate(uintptr_t,PtvModuleRange *);
static int cap_test_get(void *,unsigned,uintptr_t,uint32_t *);
static int cap_test_word(uint32_t,uint32_t *);
static int cap_test_clock(uint32_t,uint32_t *);
static uintptr_t ge_test_fn(unsigned);
#define rec_cap_query cap_test_query
#define rec_cap_locate cap_test_locate
#define rec_cap_get cap_test_get
#else
#define rec_cap_query ptv_fw_query
#define rec_cap_locate ptv_fw_module_range
static int rec_cap_get(void *ctx,unsigned role,uintptr_t address,uint32_t *v){
 (void)ctx;
 if(role==PTV_DC_ADDR)*v=(uint32_t)(uintptr_t)((void *(*)(void))address)();
 else if(role==PTV_DC_ACTIVE)*v=((unsigned int(*)(void))address)();
 else if(role==PTV_DC_PHYSICAL){
  int n=((int(*)(void))address)();
  if(n<0)return 0;
  *v=(uint32_t)n;
 }else return 0;
 return 1;
}
#endif
static int rec_cap_allowed(void *ctx){
 (void)ctx;return active_run()&&probe_retired();
}
/* Firmware text access is distinct from MMIO sampling. The pure scanner
 * has already checked the resident LowIO range. Host tests never touch
 * synthetic addresses in real memory. */
static int rec_scaler_word(void *ctx,uint32_t a,uint32_t *v){
 (void)ctx;
#ifdef HOST_TEST
 return cap_test_word(a,v);
#else
 *v=*(volatile const uint32_t *)(uintptr_t)a;
#endif
 return 1;
}
static int rec_scaler_clock(void *ctx,uint32_t a,uint32_t *v){
 (void)ctx;
 if(!rec_cap_allowed(NULL)||(a!=0xbc100050u&&a!=0xbc100058u))return 0;
#ifdef HOST_TEST
 return cap_test_clock(a,v);
#else
 *v=MM(a);return 1;
#endif
}
static int rec_read_allowed(void *ctx){
 (void)ctx;return rec_cap_allowed(NULL)||ge_j.active;
}
static int driver_read_current(void){
 const PtvDriverIo io={NULL,rec_cap_query,rec_cap_locate,rec_read_allowed,rec_cap_get};
 return rec_driver.dn.plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&
   ptv_sr_anchor(&rec_driver.dn_group,&io);
}
static int driver_native_address(unsigned role,uintptr_t address){
 return (role==PTV_LCDC_SELECT||role==PTV_LCDC_REFRESH)&&address&&
   rec_driver.dn_group.roles==PTV_ABI_LCDC&&
   rec_driver.dn_group.slot[role].address==address&&driver_read_current();
}
static uintptr_t driver_native_binding(unsigned role){
 if(role!=PTV_LCDC_SELECT&&role!=PTV_LCDC_REFRESH)return 0;
 uintptr_t a=rec_driver.dn_group.slot[role].address;
 return driver_native_address(role,a)?a:0;
}
/* No model/individual declaration; read scope can survive a config that
 * requests GE or trace-only. Operations remain separately gated. */
static void rec_dn_install(const PtvScalerEvidence *e,const PtvScalerClocks *k,
 const PtvAcGroup *g,const PtvDriverIo *io){
 unsigned local=recognition_plan.permit.proof==PTV_PROOF_LOCAL_REPLAY;
 /* A legacy local Native declaration is not a GE reservation. When GE
  * is requested, independently discover the same driver contract rather
  * than letting that legacy file block the new route. */
 if(local&&!rec_ge_requested(0))return;
 PtvDriverNativeRead q={0};
 if(g&&ptv_sr_anchor(g,io))q=ptv_dn_read(fw,e,k,g);
 else q.missing=PTV_DN_MAP|PTV_DN_CLOCK|PTV_DN_BANK;
 if(local&&q.missing)return;
 if(!q.plan.permit.reads&&q.missing==(PTV_DN_CLOCK|PTV_DN_BANK)&&g&&
    recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&
    !memcmp(e,&rec_driver.scaler,sizeof(*e))&&driver_read_current()){
  /* Clock loss is a live sample failure, not permanent loss of the
   * unchanged map. Every recognition read rechecks both clocks. */
  recognition_plan.permit.ops=0;
  return;
 }
 if(memcmp(&rec_driver.dn,&q,sizeof(q)))rec_driver.pending=1;
 rec_driver.dn=q;rec_driver.dn_missing=q.missing;
 if(!q.plan.permit.reads){
  memset(&rec_driver.dn_group,0,sizeof(rec_driver.dn_group));
  if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED){
   memset(&recognition_plan,0,sizeof(recognition_plan));memset(&runtime_abi,0,sizeof(runtime_abi));
  }
  return;
 }
 rec_driver.dn_group=*g;
 recognition_plan=q.plan;
 /* Use the same resident, currently resolved role pair as the read map.
  * Historical LCDC signatures apply only to this measured operation;
  * the public GE SDK inventory is not promoted here. */
 memset(&runtime_abi,0,sizeof(runtime_abi));memset(&bound_lcdc,0,sizeof(bound_lcdc));
 if(g->roles==PTV_ABI_LCDC){
  runtime_abi.fw=fw;runtime_abi.proof=PTV_PROOF_DRIVER_VERIFIED;
  runtime_abi.provider_mask[PTV_LCDC_SELECT]=1u<<g->slot[PTV_LCDC_SELECT].provider;
  runtime_abi.provider_mask[PTV_LCDC_REFRESH]=1u<<g->slot[PTV_LCDC_REFRESH].provider;
 }
}
/* Called on fresh samples, outside an invocation. Once called/latched,
 * never create a second Native grant because the picture changed. */
static unsigned rec_route_inputs(void){
 return rec_driver.dn_input_seen?rec_driver.dn_input_ok:
    startup.prepared&&startup.trace.status==PTV_IO_MISSING&&
    (startup.cfg_explicit||startup.cfg.status==PTV_IO_MISSING);
}
static void rec_dn_authorize(const Row *r,int vsh){
 if(recognition_plan.permit.proof!=PTV_PROOF_DRIVER_VERIFIED)return;
 unsigned inputs=rec_route_inputs();
 unsigned policy=!vsh&&!nr_trace_seen&&inputs&&!choice&&
   !nr_life.latch&&!nr_life.inflight&&!nr_life.expired&&
   nr_life.attempts<PTV_NR_LIFE_LIMIT&&now()<PTV_NATIVE_STARTUP_US;
 unsigned missing=rec_driver.dn.missing,ops=0;
 PtvNativeView v=nr_view(r);
 if(!policy)missing|=PTV_DN_POLICY;
 if(rec_driver.dn_group.roles!=PTV_ABI_LCDC||!driver_read_current())missing|=PTV_DN_ABI;
 unsigned shape=ptv_nr_shape(&v);
 if(shape!=PTV_NR_EARLY_I&&shape!=PTV_NR_BASE_P)missing|=PTV_DN_SHAPE;
 if(!missing){
  if(!ptv_nr_family(nr_life.first_mode))nr_life.first_mode=r->mode;
  if(ptv_nr_family(nr_life.first_mode)==ptv_nr_family(r->mode)&&
     ((shape==PTV_NR_EARLY_I&&now()<=PTV_NATIVE_EARLY_US)||
      (shape==PTV_NR_BASE_P&&now()<PTV_NATIVE_STARTUP_US-PTV_NR_RETRY_ROOM)))
   ops=ptv_dn_ops(fw,&rec_driver.dn,&rec_driver.dn_group,&v,policy);
  else missing|=PTV_DN_POLICY;
 }
 recognition_plan.permit.ops=(recognition_plan.permit.ops&PTV_DG_OPS)|ops;
 if(ops)nr_policy_ok=1;
 if(rec_driver.dn_missing!=missing||rec_driver.dn_last_ops!=ops){
  rec_driver.dn_missing=missing;rec_driver.dn_last_ops=ops;rec_driver.pending=1;
 }
}
static void rec_scaler_poll(const PtvDriverCaps *c,const PtvDriverIo *io){
 RecDriverCaps *d=&rec_driver;PtvAcGroup g;PtvScalerEvidence e={0};PtvScalerClocks k={0};
 /* Either resolved LCDC role is enough for text inventory. No requirement
  * to have a known model, pair of callable functions, or local replay. */
 if(d->structure.stable&&
    (ptv_ac_build(c,PTV_F_LCDC,PTV_ABI_LCDC,0,&g)||
     ptv_ac_build(c,PTV_F_LCDC,PTV_ROLE_BIT(PTV_LCDC_SELECT),0,&g)||
     ptv_ac_build(c,PTV_F_LCDC,PTV_ROLE_BIT(PTV_LCDC_REFRESH),0,&g))){
  e=ptv_sr_scan(&g,io,rec_scaler_word);
  const PtvRecIo sample={NULL,read_api_observation,recognition_vcount,rec_scaler_clock};
  k=ptv_sr_clock_observe(&e,&g,io,&sample);
  rec_dn_install(&e,&k,&g,io);
 }else{
  /* A first unstable capability scan is not a replacement. The fast
   * bootstrap group remains valid until current identity or clocks fail. */
  if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&driver_read_current())return;
  rec_dn_install(&e,&k,NULL,io);
 }
 if(memcmp(&d->scaler,&e,sizeof(e))||memcmp(&d->clocks,&k,sizeof(k))){
  d->scaler=e;d->clocks=k;d->pending=1;
 }
}
/* Fast bootstrap for the 600ms interlaced deadline. No GE getters
 * or storage here. Current export/range checks bracket the text scan;
 * subsequent periodic collection revalidates and refreshes the contract. */
static void rec_dn_bootstrap(void){
 if(recognition_plan.permit.proof||!rec_cap_allowed(NULL)||!ptv_dc_fw(fw)||
    (now()>=startup.deadline&&now()>=PTV_LEGACY_EARLY_US))return;
 rec_driver.legacy_bootstrap_seen=1;rec_driver.legacy_bootstrap_at=now();
 PtvDriverCaps c={0};
 const PtvDriverIo io={NULL,rec_cap_query,rec_cap_locate,rec_cap_allowed,rec_cap_get};
 for(unsigned i=PTV_LCDC_SELECT;i<=PTV_LCDC_REFRESH;i++){
  const PtvProvider *p=&ptv_lcdc_providers[PTV_LCDC_LOWIO];
  PtvExportEvidence *e=&c.role[i];unsigned j=PTV_LCDC_LOWIO,bit=1u<<j;
  uintptr_t a=io.query(PTV_F_LCDC,j,ptv_api_desc[i].nid,p->module,p->library);
  uintptr_t b=io.query(PTV_F_LCDC,j,ptv_ac_native_alias(i,j),p->module,p->library);
  if(a)e->primary=bit;
  if(b)e->alias=bit;
  if(a&&b&&a!=b){e->conflict=bit;continue;}
  PtvModuleRange m;
  if(a&&ptv_abi_kernel_address(a)&&io.locate(a,&m)&&ptv_abi_range_ok(&m,a,p->module)){
   e->located=bit;e->address[j]=a;e->uid[j]=m.uid;e->text_base[j]=m.text_base;e->text_size[j]=m.text_size;
  }
 }
 PtvAcGroup g;
 if(!ptv_ac_build(&c,PTV_F_LCDC,PTV_ABI_LCDC,0,&g)&&
    !ptv_ac_build(&c,PTV_F_LCDC,PTV_ROLE_BIT(PTV_LCDC_SELECT),0,&g)&&
    !ptv_ac_build(&c,PTV_F_LCDC,PTV_ROLE_BIT(PTV_LCDC_REFRESH),0,&g))return;
 PtvScalerEvidence e=ptv_sr_scan(&g,&io,rec_scaler_word);
 const PtvRecIo sample={NULL,read_api_observation,recognition_vcount,rec_scaler_clock};
 PtvScalerClocks k=ptv_sr_clock_observe(&e,&g,&io,&sample);
 rec_driver.scaler=e;rec_driver.clocks=k;rec_driver.pending=1;
 rec_dn_install(&e,&k,&g,&io);
}
/* The historical Legacy selector needs only its own current canonical
 * binding; refresh is neither required nor invoked. A coherent current
 * clocked Legacy menu and startup/user policy are additional prerequisites. */
typedef struct {uintptr_t address;Row row;} LegacyRuntime;
static uint32_t rec_legacy_time(void *ctx){(void)ctx;return now();}
static int rec_legacy_running(void *ctx){(void)ctx;return active_run()&&probe_retired();}
static int rec_legacy_aspect(void *ctx){(void)ctx;return ge_aspect();}
static int rec_legacy_current(void *ctx){
 LegacyRuntime *n=ctx;const PtvAcGroup *g=&rec_driver.dn_group;
 return rec_legacy_running(ctx)&&recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&
   !rec_driver.dn.missing&&ptv_dn_identity(&rec_driver.scaler,g)&&
   g->family==PTV_F_LCDC&&(g->roles&PTV_ROLE_BIT(PTV_LCDC_SELECT))&&
   g->slot[PTV_LCDC_SELECT].provider==PTV_LCDC_LOWIO&&
   n->address&&n->address==g->slot[PTV_LCDC_SELECT].address&&driver_read_current();
}
static void rec_legacy_capture(void *ctx,PtvGeView *v){
 LegacyRuntime *n=ctx;sample_recognized(&n->row);*v=ge_view(&n->row);
}
static int rec_legacy_select(void *ctx,int preset){
 LegacyRuntime *n=ctx;
 if(!rec_legacy_current(n)||now()>=PTV_LEGACY_EARLY_US)return -1;
#ifdef HOST_TEST
 return sceLcdc_driver_451FE1A1(preset);
#else
 return ((int(*)(int))n->address)(preset);
#endif
}
static int rec_legacy_poll(const Row *r,int vsh){
 if(vsh||nr_trace_seen||!rec_route_inputs()||choice>3||nr_life.attempts||
    nr_life.latch||nr_life.inflight||nr_life.expired||rec_driver.legacy.called||
    now()>=PTV_LEGACY_EARLY_US||!rec_legacy_running(NULL))return 0;
 PtvGeView v=ge_view(r);
 LegacyRuntime n={0};n.address=rec_driver.dn_group.slot[PTV_LCDC_SELECT].address;
 if(!ptv_legacy_early(&v)||!rec_legacy_current(&n))return 0;
 const PtvLegacyIo io={&n,rec_legacy_time,rec_legacy_running,rec_legacy_capture,
   rec_legacy_aspect,rec_legacy_current,rec_legacy_select};
 recognition_plan.permit.ops|=PTV_A_L_PRESET;
 int called=ptv_legacy_prepare(&rec_driver.legacy,&recognition_plan.permit,&io,&v);
 recognition_plan.permit.ops&=~PTV_A_L_PRESET;
 if(called){
  rec_driver.legacy_row=n.row;rec_driver.legacy_slot=rec_driver.dn_group.slot[PTV_LCDC_SELECT];
  rec_driver.pending=1;
  /* Success prepares GE rather than running modern Native. A failed
   * invocation is ambiguous: existing stable-base handoff applies. */
  nr_life.expired=1;
  if(rec_driver.legacy.rc){
   nr_life.latch=1;nr_life.result=PTV_NATIVE_UNCONFIRMED;nr_life.last_done=now();
  }
  nr_state_pending=1;
 }
 return called;
}
static int driver_ge_abi_current(void){
 const PtvDriverIo io={NULL,rec_cap_query,rec_cap_locate,rec_read_allowed,rec_cap_get};
 return driver_read_current()&&
   ptv_dg_sdk_group(&rec_driver.dg_ge,PTV_F_GE,PTV_AC_GE_ROLES)&&
   ptv_dg_sdk_group(&rec_driver.dg_display,PTV_F_DISPLAY,PTV_ABI_DISPLAY)&&
   ptv_ac_current(&rec_driver.dg_ge,&io)&&ptv_ac_current(&rec_driver.dg_display,&io);
}
static uintptr_t driver_ge_fn(unsigned role){
 if(role>=PTV_API_COUNT||!driver_ge_abi_current())return 0;
 const PtvAcGroup *g=ptv_api_desc[role].family==PTV_F_DISPLAY?&rec_driver.dg_display:&rec_driver.dg_ge;
 if(!(g->roles&PTV_ROLE_BIT(role)))return 0;
#ifdef HOST_TEST
 return ge_test_fn(role);
#else
 return g->slot[role].address;
#endif
}
/* Refresh actual capacity on the ownership boundary, before global EDRAM
 * resize and again before the upper mapping is touched. Do not re-call
 * unknown exports, or confuse cached logical/physical getter values. */
static int driver_ge_resources_current(unsigned active){
 const PtvDriverIo io={NULL,rec_cap_query,rec_cap_locate,rec_read_allowed,rec_cap_get};
 const PtvDriverCaps *c=&rec_driver.track.latest;
 if(!driver_ge_abi_current()||!ptv_dg_resources(c))return 0;
 for(unsigned i=0;i<PTV_DC_COUNT;i++){
  PtvGetterBinding b=ptv_dc_bind(&io,i);uint32_t a=0,z=0;
  if(b.status!=PTV_DC_OK||b.address!=c->binding[i]||b.module.uid!=c->uid[i]||
     b.module.text_base!=c->text_base[i]||b.module.text_size!=c->text_size[i]||
     !io.get(io.ctx,i,b.address,&a)||!io.get(io.ctx,i,b.address,&z)||a!=z)return 0;
  PtvGetterBinding end=ptv_dc_bind(&io,i);
  if(!ptv_dc_same(&b,&end)||a!=(i==PTV_DC_ACTIVE?active:c->value[i]))return 0;
 }
 return 1;
}
/* A return code alone is not a pairing proof. Recheck the actual
 * driver identity and prepared scanout at the moment of GE admission. */
static int rec_legacy_pair(const PtvGeView *v){
 const PtvAcGroup *g=&rec_driver.dn_group;
 const PtvAcSlot *a=&rec_driver.legacy_slot,*b=&g->slot[PTV_LCDC_SELECT];
 return ptv_legacy_prepared(&rec_driver.legacy,v)&&
   (g->roles&PTV_ROLE_BIT(PTV_LCDC_SELECT))&&g->family==PTV_F_LCDC&&
   ptv_ac_same_module(a,b)&&a->address==b->address&&a->provider==b->provider&&
   a->alias_seen==b->alias_seen&&driver_read_current();
}
/* No individual permission file is a prerequisite for GE. Plan issuance
 * is a preflight contract; actual ownership is acquired and journaled by
 * probe() only after the current GE and display API/resource checks. */
static void rec_dg_authorize(const Row *r,int vsh){
 if(ge_j.active||!probe_retired())return;
 /* Keep any pre-existing independent local GE scope; FIX17 issues a new
  * contract only through the driver-backed observation. */
 if(recognition_plan.permit.proof==PTV_PROOF_LOCAL_REPLAY)return;
 PtvGeView v=ge_view(r);
 unsigned policy=!vsh&&rec_ge_requested(vsh)&&!nr_life.inflight;
 if(policy&&ge_rec_plan.scope&&ptv_ge_contract(&recognition_plan.permit,&ge_rec_plan,fw,&v)&&
    ptv_ge_base(&v))return;
 recognition_plan.permit.ops&=~PTV_DG_OPS;memset(&ge_rec_plan,0,sizeof(ge_rec_plan));
 PtvDriverGe result={0};result.missing=PTV_DG_READ|PTV_DG_PROFILE|PTV_DG_RESOURCE|PTV_DG_ABI|PTV_DG_WRITES|PTV_DG_HOOK;
 if(!policy)result.missing|=PTV_DG_POLICY;
 if(policy&&recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&rec_driver.track.stable&&driver_read_current()){
  const PtvDriverCaps *c=&rec_driver.track.latest;
  const PtvDriverIo io={NULL,rec_cap_query,rec_cap_locate,rec_cap_allowed,rec_cap_get};
  PtvAcGroup ge={0},display={0};
  unsigned ge_ok=(ptv_ac_build(c,PTV_F_GE,PTV_AC_GE_ROLES,1,&ge)||
    ptv_ac_build(c,PTV_F_GE,PTV_AC_GE_ROLES,0,&ge))&&ptv_ac_current(&ge,&io);
  unsigned display_ok=ptv_ac_build(c,PTV_F_DISPLAY,PTV_ABI_DISPLAY,1,&display)&&ptv_ac_current(&display,&io);
  uintptr_t set=display.slot[PTV_DISPLAY_SET].address,get=display.slot[PTV_DISPLAY_GET].address;
#ifdef HOST_TEST
  set=ge_test_fn(PTV_DISPLAY_SET);get=ge_test_fn(PTV_DISPLAY_GET);
#endif
  unsigned hook=policy&&display_ok&&ptv_ge_base(&v)&&ptv_dg_resources(c)&&ge_hook_preflight(set,get);
  unsigned pair=rec_legacy_pair(&v);
  if(rec_driver.legacy_pair!=pair){rec_driver.legacy_pair=pair;rec_driver.pending=1;}
  result=ptv_dg_contract(fw,&recognition_plan.permit,&rec_driver.scaler,&v,c,
    ge_ok?&ge:NULL,display_ok?&display:NULL,hook,policy,pair);
  if(result.ops){
   rec_driver.dg_ge=ge;rec_driver.dg_display=display;
   for(unsigned i=0;i<PTV_API_COUNT;i++){
    if(ge.roles&PTV_ROLE_BIT(i))runtime_abi.provider_mask[i]=1u<<ge.slot[i].provider;
    if(display.roles&PTV_ROLE_BIT(i))runtime_abi.provider_mask[i]=1u<<display.slot[i].provider;
   }
   runtime_abi.fw=fw;runtime_abi.proof=recognition_plan.permit.proof;
   ge_rec_plan=result.plan;recognition_plan.permit.ops|=result.ops;
  }
 }
 if(memcmp(&rec_driver.dg,&result,sizeof(result))){rec_driver.dg=result;rec_driver.pending=1;}
}
static unsigned rec_cap_native_abi(void){
 unsigned proof=recognition_plan.permit.proof;
 if(ptv_abi_static_lcdc(&runtime_abi,fw,proof,PTV_STATIC_PRESET)&&
    ptv_abi_static_lcdc(&runtime_abi,fw,proof,PTV_STATIC_REFRESH))return 1;
 PtvBoundGroup g;
 return bind_runtime(PTV_F_LCDC,PTV_ABI_LCDC,&g)&&current_runtime(&g,PTV_ABI_LCDC);
}
static unsigned rec_cap_ge_abi(void){
 PtvBoundGroup g;
 if(!bind_runtime(PTV_F_GE,PTV_ABI_GE,&g)||!current_runtime(&g,PTV_ABI_GE))return 0;
 return bind_runtime(PTV_F_DISPLAY,PTV_ABI_DISPLAY,&g)&&current_runtime(&g,PTV_ABI_DISPLAY);
}
static PtvCapRoutes rec_cap_routes(const Row *r){
 const PtvAccess *a=&recognition_plan.permit;
 PtvNativeView nv={geometry_from_row(r),r->bank,r->mask,r->rec_coherent,
    r->rec_dma_agrees,r->v0,r->scaler[7],r->scaler[8],r->reg[2],r->dma[1],r->dma[2],
    r->fb,r->pending,r->stride,r->pstride,r->fmt,r->pfmt};
 unsigned shape=ptv_nr_shape(&nv);
 PtvGeView gv=ge_view(r);
 unsigned native_signal=shape==PTV_NR_EARLY_I||shape==PTV_NR_BASE_P||
                        shape==PTV_NR_SCALED_I||shape==PTV_NR_SCALED_P;
 unsigned native_policy=nr_policy_ok;
 unsigned ge_policy=startup.prepared&&rec_ge_requested(0);
 return ptv_dc_routes(rec_driver.track.stable?&rec_driver.track.latest:NULL,a,
   !!(a->ops&PTV_A_M_PRESET)&&rec_cap_native_abi(),
   !!(a->ops&(PTV_A_L_GE|PTV_A_M_GE))&&rec_cap_ge_abi(),
   native_signal,ptv_ge_base(&gv),r->bank,
   PTV_A_M_PRESET|((shape==PTV_NR_BASE_P||shape==PTV_NR_SCALED_P)?PTV_A_M_REFRESH:0),&ge_rec_plan,native_policy,ge_policy);
}
static void rec_cap_profile(const Row *r){
 RecDriverCaps *d=&rec_driver;PtvGeView view=ge_view(r);
 PtvCapabilityProfile next=ptv_cp_profile(&d->structure,&d->track,&view);
 /* Do not present a previous menu/game scan as current EDRAM readiness. */
 if(next.signal!=d->scan_signal||!next.signal){
  next.active_stable=0;next.hints&=~PTV_CP_GE;
 }
 if(memcmp(&d->profile,&next,sizeof(next))){d->profile=next;d->profile_us=r->t;d->profile_pending=1;}
}
static void rec_cap_poll(const Row *r){
 RecDriverCaps *d=&rec_driver;
 if(!rec_cap_allowed(NULL))return;
 /* Two scans first; slow periodic reconsideration afterwards. Only during
  * retired idle observation, never in the early Native or GE hot paths. */
 PtvGeView view=ge_view(r);unsigned signal=ptv_cp_api_signal(&view);
 unsigned period=d->track.stable&&signal==d->scan_signal&&
   (!ptv_tv_signal((PtvSignal)signal)||d->dn.plan.permit.reads||
    (recognition_plan.permit.proof==PTV_PROOF_LOCAL_REPLAY&&!rec_ge_requested(0)))?30000000u:2000000u;
 if(d->scans&&now()-d->last_poll<period){rec_cap_profile(r);return;}
 PtvDriverCaps c;
 const PtvDriverIo io={NULL,rec_cap_query,rec_cap_locate,rec_cap_allowed,rec_cap_get};
 ptv_dc_collect(fw,&io,&c);
 if(!rec_cap_allowed(NULL))return;
 unsigned changed=!d->track.seen||memcmp(&d->track.latest,&c,sizeof(c));
 unsigned stable=d->track.stable,epoch=d->track.epoch;
 PtvAbiInventory inv=ptv_ac_inventory(fw,&c,&io);
 if(memcmp(&d->abi_inventory,&inv,sizeof(inv))){d->abi_inventory=inv;d->pending=1;}
 ptv_dc_track(&d->track,&c);ptv_cp_track(&d->structure,&c);
 rec_scaler_poll(&c,&io);
 d->scans++;d->last_poll=now();d->scan_signal=signal;
 PtvCapRoutes routes=rec_cap_routes(r);
 if(changed||stable!=d->track.stable||epoch!=d->track.epoch||memcmp(&routes,&d->routes,sizeof(routes)))d->pending=1;
 d->routes=routes;d->signal_us=r->t;rec_cap_profile(r);
}
static void rec_cap_report(void){
 RecDriverCaps *d=&rec_driver;
 const PtvDriverCaps *c=&d->track.latest;
 uint32_t s[]={d->last_poll,d->scans,d->track.stable,d->track.epoch,c->canonical,c->alias,c->valid};
 line("DRIVER_CAPS us scans stable epoch canonical native_alias valid",s,N(s));
 for(unsigned i=0;i<PTV_DC_COUNT;i++){
  uint32_t a[]={c->status[i],c->value[i]};
  out(" DRIVER_GET ");line(ptv_getter_desc[i].name,a,N(a));
 }
 for(unsigned i=0;i<PTV_API_COUNT;i++){
  const PtvExportEvidence *e=&c->role[i];
  uint32_t a[]={e->primary,e->alias,e->located,e->conflict};
  out(" DRIVER_ROLE ");line(ptv_api_desc[i].name,a,N(a));
 }
 uint32_t a[]={d->routes.native_missing,d->routes.ge_missing,d->signal_us};
 line("ROUTE_REQUIREMENTS native_missing ge_missing signal_us",a,N(a));
 out("DRIVER_CAPS_READ_ONLY_NO_MMIO_GRANT\n");
 const PtvAbiInventory *q=&d->abi_inventory;
 uint32_t b[]={q->identity_groups,q->current_groups,q->sdk_groups,q->identity_roles,
   q->sdk_roles,q->alias_missing_roles,q->historical_roles};
 line("ABI_INVENTORY identity_groups current_groups sdk_groups identity_roles sdk_roles alias_missing historical",b,N(b));
 line("ABI_SDK_PROVIDER_MASKS",q->providers,N(q->providers));
 const PtvScalerEvidence *e=&d->scaler;const PtvScalerClocks *k=&d->clocks;
 uint32_t map[]={e->status,e->uid,e->base,e->bytes,e->select_off,e->refresh_off};
 line("SCALER_TEXT status uid base bytes select_off refresh_off",map,N(map));
 line("SCALER_LOAD_REFS legacy modern ext dma sys",e->loads,N(e->loads));
 line("SCALER_STORE_REFS legacy modern ext dma sys",e->stores,N(e->stores));
 uint32_t clock[]={k->scope,k->valid,k->bus,k->clock,k->enabled,k->signal};
 line("SCALER_CLOCK scope valid bus clock enabled signal",clock,N(clock));
 out("SCALER_REFS_NO_BANK_OR_OPERATION_GRANT\n");
 uint32_t dn[]={d->dn_missing,d->dn.plan.permit.reads,d->dn_last_ops,
    recognition_plan.permit.proof,recognition_plan.permit.ops};
 line("DRIVER_NATIVE_CONTRACT missing read_scope authorized_ops proof current_ops",dn,N(dn));
 uint32_t lg[]={d->legacy.called,d->legacy.mode,(uint32_t)d->legacy.aspect,
     (uint32_t)d->legacy.rc,d->legacy_row.t};
 line("LEGACY_PREP called mode aspect rc us",lg,N(lg));
 if(d->legacy.called){out("LEGACY_PREP_SAMPLE\n");log_row(&d->legacy_row);}
 uint32_t pair=d->legacy_pair;line("LEGACY_GE_PAIR last_preflight", &pair,1);
 const PtvDriverGe *g=&d->dg;
 uint32_t gg[]={g->missing,g->plan.scope,g->plan.profiles,g->plan.physical_bytes,g->ops,g->experimental};
 line("DRIVER_GE_CONTRACT missing preflight_scope profiles physical_bytes ops experimental",gg,N(gg));

}
static void rec_cap_profile_report(void){
 RecDriverCaps *d=&rec_driver;
 const PtvCapabilityProfile *p=&d->profile;
 uint32_t h[]={d->profile_us,d->last_poll,d->scan_signal,p->epoch,p->stable,p->present,p->located,p->candidate,
   p->native_missing,p->ge_missing,p->native_pair,p->resources,p->physical,p->active,
   p->active_stable,p->paths,p->signal,p->source_narrow,p->hints};
 line("CAP_PROFILE us driver_scan_us scan_signal epoch stable present located candidate native_missing_roles ge_missing_roles native_pair resources physical active active_stable paths signal source_narrow hints",h,N(h));

}
