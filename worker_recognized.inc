/* Production entry. No model-derived route, region, or operation grant.
 * A complete verified GE grant is required even to enter the GE loop.
 * The current driver contract supplies the independent GE preflight. */
static int rec_ge_scope(void){
 return ge_rec_plan.scope==PTV_GS_REQUIRED&&ge_rec_plan.physical_bytes==PTV_GE_HIGH&&
        (recognition_plan.permit.ops&(PTV_A_L_GE|PTV_A_M_GE));
}
static void rec_record(const Row *r){
 log_row(r);
 PtvGeView v=ge_view(r);
 uint32_t a[]={ptv_ge_profile(&v),ptv_ge_base(&v),ge_rec_candidate(r),
               ge_rec_plan.scope,recognition_plan.permit.ops};
 line(" GE_OBS profile base admitted scope ops",a,N(a));
}
static int rec_ge_requested(int vsh);
#include "runtime_caps.inc"
#include "observer.inc"
static void rec_finish(void){
 trace_final=1;
 report_caps_cost();report_checkpoint_cost();
 uint32_t a[]={rows,io_errors,running};line("FINISHED rows io_errors running",a,N(a));
 drain();if(logfd>=0){sceIoClose(logfd);logfd=-1;}
}
#include "ge_lifetime.h"
/* The startup Native window is bounded even when no Native ABI is
 * available. Auto can proceed with independent GE proof after NO_CALL
 * or a never-dispatched expired opportunity; never after an invocation. */
static int rec_ge_requested(int vsh){
 return ptv_nl_ge_request(&nr_life,now(),rec_route_inputs(),choice,nr_trace_seen,!vsh);
}
static int rec_ge_cap_consistent(void){
 const PtvDriverCaps *c=&rec_driver.track.latest;
 /* Negative measured physical/base evidence can veto, never grant. The
  * live logical size is independently rechecked at the probe boundary. */
 if((c->valid&PTV_DC_BIT(PTV_DC_PHYSICAL))&&c->value[PTV_DC_PHYSICAL]!=PTV_GE_HIGH)return 0;
 if((c->valid&PTV_DC_BIT(PTV_DC_ADDR))&&c->value[PTV_DC_ADDR]!=0x04000000u)return 0;
 return 1;
}
static void rec_ge_attempt(PtvAutonomy *a,PtvGeLife *life,Row *r,int vsh){
 /* The diagnostic stream is mirrored in RAM. A storage failure cannot
  * veto an independently proven GE route. Reacquire after any I/O. */
 if(!running||!probe_retired())goto cancel;
 if(!trace_limit_reported)trace_final=0;
 if(logfd>=0)rec_log_room();
 line("START_STABLE us",&r->t,1);out("PRE_PROBE_RECOGNIZED\n");rec_record(r);
 uint32_t route[]={rec_ge_requested(vsh),choice,nr_life.attempts,nr_life.result,
                 nr_life.latch,nr_life.expired,now(),ge_rec_plan.scope};
 line("GE_ROUTE_CHOICE request filter native_attempts result latch expired us scope",route,N(route));
 if(logfd>=0&&!checkpoint())rec_log_failed();
 sample_recognized(r);bank=r->bank;rec_note(r);
 PtvGeView view=ge_view(r);
 if(!active_run()||!rec_ge_requested(vsh)||!rec_ge_scope()||!rec_ge_cap_consistent()||
    !ge_rec_candidate(r)||!ptv_gl_fresh(life,&view,now()))goto cancel;
 leave=request_off=load_hint=reuse_flag=gap_open=break_kind=0;
 held=waiting=reading=shadow=modified=measuring=0;
 hits=passive=menu_seen=slow_run=streak=burst=0;
 current=(Frame){0,0};scheduled=(Frame){0,0};due=0;
 latest=latest_fmt=published=prev_stamp=0;backoff=0;sharp=0;
 if(rec_ge_requested(vsh)==2){auto_ge=1;auto_ge_start=now();requested=BILINEAR;}
 unsigned t=now(),before_confirms=confirms,before_entries=entries,before_restores=restores;
 unsigned before_restore_errors=restore_errors,before_ge_pending=ge_pending,before_ge_rejected=ge_rejected;
 rec_outer_fast=ptv_gl_warm_match(life,&view,t);rec_outer_since=life->warm_at;rec_outer_base_at=life->since;
 rec_clean_transition=0;
 uint32_t warm[]={rec_outer_fast,t,life->count,t-life->since};
 line("GE_REARM_SCHEDULE warm us vcounts elapsed_us",warm,N(warm));
 uint32_t formats[]={life->fmt_mask,life->pfmt_mask,view.fmt,view.pfmt};
 line("GE_SOURCE_FORMATS current_mask pending_mask current pending",formats,N(formats));
 ge_rec_start=t;ge_first_visible=0; /* per dispatched session, not boot age */
 nr_life.expired=1; /* never retry Native after a GE dispatch */
 ge_alias_verdict=GE_ALIAS_VERDICT_NONE;
 ge_path=life->dedicated;
 route_event(2,r->mode,ge_path,choice,ptv_ge_profile(&view),ge_generic_only);
 compact_prefix();
 line("GE_PATH 0=generic 3=legacy 4=modern",&ge_path,1);
 probe(r);
 if(ge_path&&confirms==before_confirms)ge_generic_only=1; /* next dispatch only after retirement */
 if(ge_alias_verdict==GE_ALIAS_VERDICT_MIRROR)ptv_auto_ge_block(a,PTV_GE_BLOCK_ALIAS,rec_driver.track.epoch);
 if(ge_alias_verdict==GE_ALIAS_VERDICT_RESTORE)ptv_auto_ge_block(a,PTV_GE_BLOCK_RESTORE,rec_driver.track.epoch);
 unsigned retired=probe_retired(),attempt=a->ge_attempts;
 route_event(4,view.g.mode,retired,confirms-before_confirms,restores-before_restores,cleanup_stage);
 unsigned quick=retired&&rec_clean_transition&&confirms-before_confirms>=3&&entries>before_entries&&
    entries-before_entries==restores-before_restores&&restore_errors==before_restore_errors&&
    ge_pending==before_ge_pending&&ge_rejected==before_ge_rejected;
 rec_outer_fast=0;
 ptv_gl_warm_retired(life,quick,now(),rec_driver.track.epoch);
 ptv_auto_ge_done(a,retired,quick,now());
 uint32_t retry[]={attempt,a->ge_wait,a->ge_block,a->ge_block_cap,ge_alias_verdict};
 line("GE_RETRY_SCHEDULE attempt wait_us block cap_epoch alias_verdict",retry,N(retry));
 ptv_gl_reset(life);
 if(quick)outer_quick_rearms++;
 if(retired){
  if(!trace_limit_reported)trace_final=0;
  uint32_t warm_out[]={quick,now()-t,outer_quick_rearms,rec_clean_transition};
  line("GE_REARM_RETIRED quick duration_us count clean",warm_out,N(warm_out));
  uint32_t v[]={attempt,confirms-before_confirms,retired,a->ge_wait,life->epoch};
  line("GE_RECOGNIZED_RESULT attempt visible_delta retired wait epoch",v,N(v));
  if(logfd>=0&&!checkpoint())rec_log_failed();
 }else{
  uint32_t v[]={attempt,confirms-before_confirms,cleanup_stage,now()-t};
  line("GE_RECOGNIZED_DEFERRED attempt visible_delta cleanup_stage duration_us",v,N(v));
  rec_cleanup_observe(0);
 }
 return;
cancel:
 if(!ptv_auto_ge_cancel(a,probe_retired(),now()))ptv_auto_ge_done(a,0,0,now());
 ptv_gl_reset(life);
}
/* A single persistent observer/controller. Recovery, observation and audit
 * remain independent; only a complete current GE contract permits dispatch. */
static void rec_watch(int vsh){
 Row r;PtvAutonomy a;PtvGeLife life={0};ptv_auto_init(&a);
 while(active_run()){
  if(!probe_retired()||a.ge_cleanup){
   ptv_gl_reset(&life);
   if(!probe_retired()&&!release_probe()){rec_cleanup_observe(0);sceKernelDelayThread(50000u);continue;}
   if(!probe_retired()){sceKernelDelayThread(50000u);continue;}
   ptv_auto_retired(&a,1,now());
  }
  sample_recognized(&r);bank=r.bank;rec_note(&r);
  /* Try the bounded old menu preparation before periodic storage. If
   * the initial map was unavailable, give current discovery another
   * bounded chance within the original two-second window. */
  if(!vsh&&!nr_trace_seen&&rec_route_inputs()&&!recognition_plan.permit.proof&&
     now()<PTV_LEGACY_EARLY_US&&
     (r.mode==0xd1u||r.mode==0xd2u)&&
     (!rec_driver.legacy_bootstrap_seen||now()-rec_driver.legacy_bootstrap_at>=250000u)){
   rec_dn_bootstrap();
   sample_recognized(&r);bank=r.bank;rec_note(&r);
  }
  if(rec_legacy_poll(&r,vsh)){
   sample_recognized(&r);bank=r.bank;rec_note(&r);
  }
  rec_dn_authorize(&r,vsh);
  if(!vsh&&nr_poll(&r)){
   ptv_gl_reset(&life);
   sample_recognized(&r);bank=r.bank;rec_note(&r);
  }
  rec_cap_poll(&r);
  if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&!r.rec_coherent){
   sample_recognized(&r);bank=r.bank;rec_note(&r);
  }
  rec_dg_authorize(&r,vsh);
  /* A newly established read plan needs a new physical sample, never the
   * API-only row that preceded it. The next loop preserves boot age. */
  unsigned requested_ge=rec_ge_requested(vsh),scope=rec_ge_scope();
  if(!compact_log||!vsh)rec_ram_poll(vsh,requested_ge&&scope,0);
  rec_service(vsh,requested_ge&&scope);
  /* Storage/resolver may have stalled or updated inputs. Refresh sample
   * before ticking the material epoch or reserving a hardware attempt. */
  if(requested_ge&&scope){sample_recognized(&r);bank=r.bank;rec_note(&r);}
  PtvGeView view=ge_view(&r);
  ptv_gl_warm_validate(&life,now(),rec_driver.track.epoch);
  life.dedicated=requested_ge&&scope?ptv_known_ge(model,tachyon,&view,rec_driver.legacy_pair,ge_generic_only):0;
  ptv_gl_observe(&life,&view,r.t);
  /* Native is never called again, but a known, genuinely unscaled
   * scanout can be handed to the independent GE path. No geometry,
   * clock or ownership requirement is weakened by this signal. */
  if(!vsh&&recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&
     !nr_life.ge_handoff&&ptv_nl_handoff(&nr_life,now(),ptv_gl_fresh(&life,&view,now()))){
   nr_state_pending=1;
  }
  requested_ge=rec_ge_requested(vsh);scope=rec_ge_scope();
  PtvAutoInput i={0};
  i.now=now();i.running=active_run();i.observer_ok=1;i.retired=probe_retired();
  i.game_context=!vsh&&ptv_game_signal(ptv_signal(r.mode,r.w,r.h));
  i.inputs_valid=requested_ge;i.policy=PTV_GE_ONLY;i.trace_only=nr_trace_seen;
  i.coherent=i.epoch_valid=life.ready;i.signal_epoch=life.epoch;
  i.capability_epoch=rec_driver.track.epoch;
  i.ge_grant=scope&&rec_ge_cap_consistent();i.ge_ready=i.now>=1000000u&&
     ge_rec_candidate(&r)&&ptv_gl_fresh(&life,&view,i.now);
  i.log_available=logfd>=0&&!trace_limit_reported;
  a.native_latch=nr_life.latch&&!nr_life.ge_handoff;
  PtvAutoDecision d=ptv_auto_next(&a,&i);
  uint32_t state[]={requested_ge,i.ge_grant,i.ge_ready,life.epoch,i.capability_epoch,
     a.ge_attempts,a.ge_cleanup,d.action,d.reason,a.ge_wait};
  memcpy(rec_auto_diag,state,sizeof(state));
  if(d.action==PTV_AUTO_GE_TRY)rec_ge_attempt(&a,&life,&r,vsh);
  if(d.action==PTV_AUTO_STOP)break;
  unsigned pause=250000u,retry_age=now()-a.last_ge;
  if(requested_ge&&scope&&life.kind==PTV_GL_BASE&&
    (!life.ready||(!a.ge_block&&
      (!a.ge_timed||retry_age>=a.ge_wait||a.ge_wait-retry_age<250000u))))pause=8000u;
  else if(nr_life.latch&&!nr_life.ge_handoff&&life.kind==PTV_GL_BASE)pause=8000u;
  else if(requested_ge&&life.warm&&now()-life.warm_at<2000000u)pause=25000u;
  sceKernelDelayThread(pause);
 }
}
/* Issue #2. Only the measured 6.61 09g 480i preset, no refresh or
 * register writes. Respect explicit filters and trace-only. Record in RAM
 * before any diagnostic I/O. An API return is not proof of fullscreen. */
static void early09(void){
 if(model!=8||tachyon!=0x00820000u||fw!=0x06060110u)return;
 uint32_t *a=startup.early09;
 a[0]=1;a[1]=now();
 if(!running||choice||startup.trace.status!=PTV_IO_MISSING||
    !(startup.cfg.status==PTV_IO_MISSING||(startup.cfg.status==PTV_IO_OK&&startup.cfg_explicit))||
    startup.first_mode!=0xd1||startup.first_w!=720||startup.first_h!=503||
    now()>PTV_NATIVE_EARLY_US||nr_life.attempts)return;
 a[0]=2;
 if(ge_aspect()!=0)return;
 int m=-1,w=0,h=0;
 a[0]=3;
 if(sceDisplayGetMode(&m,&w,&h)<0||m!=0xd1||w!=720||h!=503||!running||now()>PTV_NATIVE_EARLY_US)return;
 a[0]=4;
 if(MM(0xbe140000u)!=0||MM(0xbe140100u)!=3)return;
 a[4]=MM(0xbe14011cu);a[5]=MM(0xbe14012cu);
 if(a[4]!=720||a[5]!=503||sceDisplayGetMode(&m,&w,&h)<0||m!=0xd1||w!=720||h!=503)return;
 a[1]=now();
 if(!running||a[1]>PTV_NATIVE_EARLY_US||!ptv_nl_begin(&nr_life,a[1]))return;
 a[0]=5;a[2]=5;
 a[3]=(uint32_t)sceLcdc_driver_451FE1A1(5);
 ptv_nl_done(&nr_life,PTV_NATIVE_UNCONFIRMED,now());
 nr_state=PTV_NL_LATCHED;nr_state_pending=1;
}
static int worker(SceSize args,void *argp){
 (void)args;(void)argp;
#ifdef HOST_TEST
 recognition_enabled=1;
#endif
 start=sceKernelGetSystemTimeLow();
 int app=sceKernelInitKeyConfig(),vsh=app==PSP_INIT_KEYCONFIG_VSH;
 model=sceKernelGetModel(); /* also scopes the measured 09g exception */
 fw=sceKernelDevkitVersion();tachyon=0;
 /* A second entry must not erase any unresolved hardware ownership. */
 if(!probe_retired())return 0;
 ge_path=ge_generic_only=ge_sync_returns=ge_edge_misses=early_stage=early_rc=0;
 bank=0;boot_active=0;rows=io_errors=0;
 used=trace_bytes=trace_final=trace_part=trace_limit_reported=0;ram_trace_reset();
 outer_quick_rearms=ge_first_visible=auto_ge=auto_ge_start=ge_rec_start=0;
 rec_outer_fast=rec_outer_since=rec_outer_base_at=rec_clean_transition=native_pass_stamp=rec_ready_at=rec_ready_visible_us=0;
 have_previous_caps=0;caps_logged=caps_omitted=caps_last_t=0;
 checkpoint_count=checkpoint_total_max=checkpoint_over16=0;
 writer_generation=writer_epoch=writer_tick=writer_tick_valid=writer_errors=0;
 ge_profile_optin=0;nr_pending=nr_transactions=nr_reported=nr_policy_ok=nr_policy_recovered=nr_trace_seen=0;
 nr_state=PTV_NL_WAIT;nr_state_pending=0;ptv_nl_init(&nr_life,0);rec_session_dirs=0;
 memset(&rec_obs,0,sizeof(rec_obs));rec_obs.started=now();
 memset(rec_auto_diag,0,sizeof(rec_auto_diag));
 memset(&rec_driver,0,sizeof(rec_driver));memset(&ge_hook,0,sizeof(ge_hook));
 memset(&startup,0,sizeof(startup));
 memset(&recognition_plan,0,sizeof(recognition_plan));memset(&runtime_abi,0,sizeof(runtime_abi));
 memset(&ge_rec_plan,0,sizeof(ge_rec_plan));
 memset(&bound_ge,0,sizeof(bound_ge));memset(&bound_display,0,sizeof(bound_display));
 memset(&bound_cb,0,sizeof(bound_cb));memset(&bound_lcdc,0,sizeof(bound_lcdc));
 if(!running||(compact_log&&vsh))return 0;
 if(!vsh&&app!=PSP_INIT_KEYCONFIG_GAME){
  boot_begin(start,app);boot_report("APP_REJECT",(uint32_t)app,model,fw);return 0;
 }
 if(fw!=0x06060010u&&fw!=0x06060110u){
  boot_begin(start,app);boot_report("FW_REJECT",model,fw,0);return 0;
 }
 tachyon=sceSysregGetTachyonVersion();
 int allow_ge=0;
 if(!vsh){
  unsigned decision=startup_prepare();
  rec_driver.input_preference_known=startup.cfg_explicit||startup.cfg.status==PTV_IO_MISSING;
  if(decision==PTV_START_STOP)return 0;
  ptv_nl_init(&nr_life,startup.first_mode);
  nr_trace_seen=startup.trace.volume!=PTV_IO_NONE;
  if(decision==PTV_START_NO_PROOF)early09();
  early_stage=startup.early09[0];early_rc=startup.early09[3];
  if(decision!=PTV_START_NATIVE&&decision!=PTV_START_GE_REQUEST){
   rec_dn_bootstrap();
   if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED){
    Row bootstrap;sample_recognized(&bootstrap);
    if(rec_legacy_poll(&bootstrap,vsh))sample_recognized(&bootstrap);
    rec_dn_authorize(&bootstrap,vsh);
    if((recognition_plan.permit.ops&PTV_A_M_PRESET)&&
       now()<=PTV_NATIVE_EARLY_US&&startup.first_mode==0xd1u)
     nr_poll(&bootstrap);
   }
  }
  if(decision==PTV_START_NATIVE&&ptv_nl_begin(&nr_life,now())){
   nr_policy_ok=1;
   PtvNativeResult result=native_recognized_run(startup.first_mode);
   ptv_nl_done(&nr_life,result,now());nr_state_pending=1;
   if(active_run()&&rec_ge_requested(vsh))allow_ge=rec_ge_scope();
  }else if(decision==PTV_START_GE_REQUEST)allow_ge=rec_ge_scope();
  /* Explicit trace-only remains in force. A transient input error may
   * recover only the exact local proof before the original P deadline. */
  rec_obs.input_due=decision==PTV_START_CFG_ERROR||decision==PTV_START_NO_PROOF||
    decision==PTV_START_DEADLINE||(decision==PTV_START_TRACE&&startup.trace.status!=PTV_IO_OK);
  rec_obs.last_input=now();
 }
 if(!active_run())return 0;
 /* First sample precedes all log open / optional resolver calls. */
 Row initial;sample_recognized(&initial);bank=initial.bank;rec_note(&initial);
 if(compact_log&&!vsh)rec_ram_poll(vsh,allow_ge,0);
 rec_service(vsh,allow_ge);
 if(active_run())rec_watch(vsh);
 if(probe_retired()&&!held){
  trace_final=1;rec_stats();rec_finish();
  if((!compact_log||!vsh)&&ram_trace_gap!=ram_saved_gap)rec_ram_poll(vsh,allow_ge,1);
 }else{
  /* Preserve the last diagnostic even if upper EDRAM cannot yet retire.
   * Closing an idle trace does not release the hardware journal. */
  rec_cleanup_observe(1);
  if(rec_cleanup_trace_safe()&&logfd>=0){drain();if(logfd>=0)sceIoClose(logfd);logfd=-1;}
  if(rec_cleanup_trace_safe()&&ram_trace_gap!=ram_saved_gap)rec_ram_poll(vsh,allow_ge,1);
 }
 return 0;
}
