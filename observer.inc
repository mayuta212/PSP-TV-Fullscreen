/* FIX16 step02: read-only lifetime observation, not a permission issuer.
 * Fixed RAM ring and bounded disk recovery. No writes while GE is owned.
 * Synchronous kernel I/O may itself block; this does not implement a timeout. */
#define REC_RING 16u
#define REC_LOG_RETRY_US 5000000u
#define REC_INPUT_RETRY_US 5000000u
#define REC_EARLY_OBSERVE_US 180000000u
#define REC_HEARTBEAT_LATE_US 5000000u
typedef struct {
 Row ring[REC_RING];
 uint32_t seq[REC_RING],head,count,seq_next,lost,polls,events,last_row;
 uint32_t started,last_open,last_check,last_input,last_service,last_cleanup_sample,last_cleanup_save,last_ram_poll;
 uint32_t base_samples,source_fmt_mask,pending_fmt_mask,format_changes,source_only_events;
 unsigned cleanup_samples,cleanup_saved,ram_polls,ram_context_epoch;
 unsigned open_rounds,opened,exhausted,have_row,abi_saved,header_saved,boot_snaps;
 unsigned input_pending,input_checks,input_due;
 PtvIoResult trace,cfg,claim;
 unsigned cfg_valid,filter;
 Row last,first;
} RecObserver;
static RecObserver rec_obs;
static uint32_t rec_auto_diag[10];
static void rec_ring_put(const Row *r){
 RecObserver *o=&rec_obs;
 unsigned pos=(o->head+o->count)%REC_RING;
 if(o->count==REC_RING){pos=o->head;o->head=(o->head+1)%REC_RING;o->lost++;}
 else o->count++;
 o->ring[pos]=*r;o->seq[pos]=++o->seq_next;
}
static void rec_note(const Row *r){
 RecObserver *o=&rec_obs;o->polls++;
 unsigned hb=(uint32_t)(r->t-o->started)<REC_EARLY_OBSERVE_US?1000000u:REC_HEARTBEAT_LATE_US;
 if(!o->have_row)o->first=*r;
 /* Valid buffer/format flips are not a different display geometry.
  * Aggregate them instead of letting them evict actual transition/error
  * rows from the small diagnostic ring when the filesystem is slow. */
 PtvGeView cur=ge_view(r);
 int material=!o->have_row||changed(&o->last,r);
 if(ptv_ge_base(&cur)){
  o->base_samples++;
  o->source_fmt_mask|=1u<<cur.fmt;o->pending_fmt_mask|=1u<<cur.pfmt;
  if(o->have_row){
   PtvGeView prev=ge_view(&o->last);
   if(ptv_ge_base(&prev)&&ptv_ge_same_profile(&prev,&cur)&&prev.window==cur.window&&
      prev.mask==cur.mask&&!memcmp(o->last.sys,r->sys,sizeof(r->sys))){
    if(prev.fmt!=cur.fmt||prev.pfmt!=cur.pfmt)o->format_changes++;
    if(material){material=0;o->source_only_events++;}
   }
  }
 }
 unsigned event=material||
   o->last.rec_reason!=r->rec_reason||o->last.rec_observed!=r->rec_observed||
   o->last.rec_coherent!=r->rec_coherent||o->last.rec_candidate!=r->rec_candidate||
   o->last.rec_ext_words!=r->rec_ext_words||o->last.rec_dma_words!=r->rec_dma_words||
   o->last.rec_basic_words!=r->rec_basic_words||o->last.rec_bus!=r->rec_bus;
 if(event){
  o->events++;
  if(!o->have_row||r->mode!=o->last.mode||r->rec_reason!=o->last.rec_reason||
     r->bank!=o->last.bank||r->rec_dma_agrees!=o->last.rec_dma_agrees)
   route_event(1,r->mode,r->bank,r->rec_reason,r->rec_observed,r->rec_dma_agrees);
 }
 if(event||r->t-o->last_row>=hb){
  rec_ring_put(r);o->last_row=r->t;
 }
 o->last=*r;o->have_row=1;
}
static void rec_source_stats(void){
 RecObserver *o=&rec_obs;
 uint32_t src[]={o->base_samples,o->source_fmt_mask,o->pending_fmt_mask,o->format_changes,o->source_only_events};
 line("OBS_SOURCE_STATS valid_samples current_mask pending_mask format_changes coalesced",src,N(src));
}
static void rec_stats(void){
 RecObserver *o=&rec_obs;
 uint32_t a[]={o->polls,o->events,o->seq_next,o->lost,o->count,o->open_rounds,o->opened,o->exhausted,io_errors,rec_session_dirs};
 line("OBS_STATS polls events seq overwritten queued open_rounds sessions exhausted io_errors dirs",a,N(a));
 rec_source_stats();
 if(ge_phase_time[GE_TIME_SAMPLE].n||ge_phase_time[GE_TIME_WIDEN].n)ge_time_report();
 line("GE_AUTONOMY request grant signal_ready signal_epoch cap_epoch attempts cleanup action reason cooldown_us",rec_auto_diag,N(rec_auto_diag));
}
static void rec_log_failed(void){
 /* Keep ring records until a subsequent complete checkpoint succeeds.
  * A partially written old trace is valid partial evidence, not overwritten. */
 if(logfd>=0){if(sceIoClose(logfd)<0)io_errors++;logfd=-1;}
 ram_trace_gap+=used;used=0;rec_obs.last_open=now();rec_obs.header_saved=0;rec_obs.abi_saved=0;
 if(rec_driver.scans)rec_driver.pending=rec_driver.profile_pending=1;
 nr_reported=0;nr_state_pending=1;
}
static int rec_log_room(void){
 if(logfd<0||!probe_retired()||!running)return 0;
 if(trace_prepare(1))return 1;
 if(trace_part+1>=TRACE_PARTS&&trace_limit_reported){
  rec_obs.exhausted=1;rec_stats();drain();
 }
 rec_log_failed();return 0;
}
/* While retirement is pending, continue collecting evidence. Do not run
 * discovery, grant new access, re-open a new trace or issue a new render.
 * Persist the compact state + queued rows at a bounded cadence when no
 * display/GE work or log writer is active. The ring keeps other samples. */
static int rec_cleanup_trace_safe(void){
 return !held&&!calls&&job<0&&writer_id<0;
}
static void rec_cleanup_observe(int final){
 RecObserver *o=&rec_obs;
 if(!final&&o->cleanup_samples&&now()-o->last_cleanup_sample<250000u)return;
 Row r;sample_recognized(&r);rec_note(&r);
 o->last_cleanup_sample=now();o->cleanup_samples++;
 if(!rec_cleanup_trace_safe())return;
 int offline=logfd<0||trace_limit_reported||trace_bytes>=TRACE_SOFT-TRACE_STAGE_ROOM;
 unsigned period=offline?REC_LOG_RETRY_US:(o->cleanup_saved<5?1000000u:5000000u);
 if(!final&&(o->cleanup_saved||o->last_cleanup_save)&&now()-o->last_cleanup_save<period)return;
 o->last_cleanup_save=now();
 if(final)trace_final=1;
 uint32_t a[]={cleanup_stage,now(),o->cleanup_samples,(unsigned)job,expanded,hooked,
   recovering,ge_j.submitted,ge_j.abi_lost,final};
 line("GE_CLEANUP_OBS stage us samples job expanded hooked recovering submitted abi_lost final",a,N(a));
 uint32_t rs[]={ge_j.restore_sent,ge_j.restore_tries,ge_j.restore_failed,ge_j.restore_last_v,
  restore_attempts,restore_retried,restore_pair_waits,restore_retry_exhausted};
 line("GE_CLEANUP_RESTORE sent tries failed vcount attempts retries pairWaits exhausted",rs,N(rs));
 ge_time_report();
 rec_source_stats();
 /* Acknowledge saved sequence IDs only after a successful write. */
 unsigned n=0,limit=(final?TRACE_CAP:TRACE_SOFT)-TRACE_STAGE_ROOM;
 while(n<o->count&&(offline||(logfd>=0&&trace_bytes<limit))){
  unsigned pos=(o->head+n)%REC_RING;
  line("OBS_SEQ",&o->seq[pos],1);rec_record(&o->ring[pos]);n++;
 }
 if(!n&&(offline||trace_bytes<limit))rec_record(&r);
 int ok;
 if(offline){if(logfd>=0)drain();ok=ram_trace_save(0,0);}
 else if(final){drain();ok=logfd>=0;}
 else ok=checkpoint();
 if(ok){o->cleanup_saved++;o->head=(o->head+n)%REC_RING;o->count-=n;}
 else if(!offline&&!final)rec_log_failed();
}
static uint32_t rec_input_elapsed(void *ctx){return now()-*(const uint32_t *)ctx;}
/* Re-read transient startup inputs. Preserve original startup record and
 * boot age. Exact local replay may recover within the P startup window. */
static void rec_input_check(void){
 RecObserver *o=&rec_obs;
 uint32_t t=now();
 const PtvStartupIo io={&t,startup_open,startup_read,startup_close,rec_input_elapsed,startup_running};
 unsigned char claim[sizeof(PTV_LOCAL_REPLAY_TEXT)-1];
 o->trace=ptv_io_read(&io,TRACE_ONLY_MS,TRACE_ONLY_EF,PTV_IO_MS,0,0,500000u,1);
 o->cfg=ptv_io_read(&io,CONFIG_MS,CONFIG_EF,PTV_IO_MS,startup_cfg,sizeof(startup_cfg),500000u,0);
 Config c={.mode=-1};
 if(o->cfg.status==PTV_IO_OK){
  for(unsigned i=0;i<o->cfg.bytes&&!c.err;i++)cfg_byte(&c,startup_cfg[i]);
  cfg_finish(&c);
 }else c.err="INPUT_IO";
 o->cfg_valid=!c.err;o->filter=o->cfg_valid?(unsigned)c.mode:0;
 /* A valid missing CFG is Auto. A malformed/unreadable CFG is not.
  * Freeze the first known preference for this game session; a transient
  * startup error may recover either preference before any operation. */
 unsigned known=o->cfg_valid||o->cfg.status==PTV_IO_MISSING;
 if(!rec_driver.input_preference_known&&known&&
    o->trace.status==PTV_IO_MISSING&&!nr_trace_seen&&!nr_life.attempts&&!nr_life.latch){
  log_enabled=o->cfg_valid&&c.logging==2;
  choice=o->filter;requested=choice==3?BILINEAR:choice;
  rec_driver.input_preference_known=1;
 }
 rec_driver.dn_input_seen=1;
 rec_driver.dn_input_ok=rec_driver.input_preference_known&&known&&
    o->trace.status==PTV_IO_MISSING&&choice==o->filter;
 memset(&o->claim,0,sizeof(o->claim));o->claim.status=PTV_IO_BAD_ARG;o->claim.volume=PTV_IO_NONE;
 if(o->trace.status==PTV_IO_MISSING&&(o->cfg_valid||o->cfg.status==PTV_IO_MISSING))
  o->claim=ptv_io_read(&io,PTV_LOCAL_REPLAY_MS,PTV_LOCAL_REPLAY_EF,PTV_IO_MS,claim,sizeof(claim),500000u,0);
 /* A user-supplied exact same-device declaration can recover a transient
  * startup I/O failure before the ORIGINAL progressive startup deadline.
  * Never auto-mint a proof or change the initial trace-only policy. */
 ptv_nl_age(&nr_life,now());
 if(o->trace.volume!=PTV_IO_NONE){nr_trace_seen=1;nr_policy_ok=0;nr_state_pending=1;}
 if(rec_driver.dn_input_ok&&!choice&&!nr_trace_seen&&!nr_policy_ok&&!nr_life.expired&&!nr_life.latch&&!nr_life.attempts&&
    ptv_nr_family(nr_life.first_mode)==2&&now()<PTV_NATIVE_STARTUP_US-PTV_NR_RETRY_ROOM&&
    startup.trace.status!=PTV_IO_OK&&o->trace.status==PTV_IO_MISSING&&
    (o->cfg_valid||o->cfg.status==PTV_IO_MISSING)&&!o->filter&&o->claim.status==PTV_IO_OK&&
    !recognition_plan.permit.ops&&!recognition_plan.permit.reads&&active_run()&&probe_retired()){
  PtvRecPlan p;PtvAbiPlan abi;
  if(ptv_local_replay(claim,o->claim.bytes,fw,tachyon,&p,&abi)){
   recognition_plan=p;runtime_abi=abi;nr_policy_ok=nr_policy_recovered=1;
   choice=0;requested=0;nr_state_pending=1;
  }
 }
 memset(claim,0,sizeof(claim));
 o->last_input=now();o->input_checks++;o->input_pending=1;
}
static void rec_input_report(void){
 RecObserver *o=&rec_obs;
 uint32_t a[]={o->input_checks,o->last_input,o->cfg_valid,o->filter};
 line("INPUT_RECHECK observation_only count us cfg_valid filter",a,N(a));
 report_start_input("RECHECK_TRACE status volume attempts bytes firstRC openRC readRC closeRC elapsed",&o->trace);
 report_start_input("RECHECK_CFG status volume attempts bytes firstRC openRC readRC closeRC elapsed",&o->cfg);
 report_start_input("RECHECK_CLAIM status volume attempts bytes firstRC openRC readRC closeRC elapsed",&o->claim);
 uint32_t scope[]={nr_policy_recovered,nr_trace_seen,recognition_plan.permit.proof,recognition_plan.permit.reads,recognition_plan.permit.ops};
 line("RECHECK_SCOPE recovered trace_seen proof reads ops",scope,N(scope));
}
static void rec_header(int vsh,int allow_ge){
 report_storage();
 if(vsh){
  uint32_t id[]={model,tachyon,fw,0};line("ID model tachyon devkit bank",id,N(id));
  out("XMB_RECOGNIZED_API_ONLY\n");
 }else report_startup();
 if(nr_pending)native_recognized_report();
 if(rec_obs.have_row){out("OBS_FIRST cold_sample\n");rec_record(&rec_obs.first);}
 if(allow_ge)out("ROUTE GE_RECOGNIZED\n");
 else if(!vsh&&startup.decision==PTV_START_GE_REQUEST)out("GE_DENIED_NO_VERIFIED_SCOPE\n");
 else if(!nr_pending)out("ROUTE READ_ONLY\n");
}
/* Ordinary trace may be unavailable or exhausted. Keep current
 * observations and capability evidence in the RAM stream, and retry the
 * small rotating snapshots independently of full trace directory creation.
 * Do not call this while a display session or progress writer is owned. */
static void compact_prefix(void){
 if(!compact_log||logfd>=0||writer_id>=0||held||job>=0)return;
 prefix_len=0;prefix_capture=1;
 out("v2.0.0 STARTUP_AND_LATEST_ROUTE HEX\n");report_startup();
 if(rec_obs.have_row){out("FIRST_SAMPLE\n");rec_record(&rec_obs.first);}
 uint32_t n[]={nr_life.attempts,nr_life.result,nr_life.latch,nr_life.ge_handoff,
   rec_driver.legacy.called,(uint32_t)rec_driver.legacy.rc,rec_driver.legacy_pair};
 line("NATIVE attempts result latch handoff legacyCall legacyRC paired",n,N(n));
 const PtvDriverCaps *caps=&rec_driver.track.latest;
 uint32_t g[]={rec_driver.scans,caps->canonical,caps->alias,caps->valid,
   rec_driver.dn_missing,rec_driver.dg.missing,ge_rec_plan.scope};
 line("CAPS scans canonical alias valid nativeMissing geMissing scope",g,N(g));
 if(rec_driver.scans){
  for(unsigned i=0;i<PTV_API_COUNT;i++){
   const PtvExportEvidence *e=&caps->role[i];
   uint32_t a[]={e->primary,e->alias,e->located,e->conflict};
   out("ROLE ");line(ptv_api_desc[i].name,a,N(a));
  }
 }
 if(rec_obs.have_row){out("LAST_PREP_SAMPLE\n");rec_record(&rec_obs.last);}
 out("PREFIX_END\n");prefix_capture=0;
}
static void rec_ram_poll(int vsh,int allow_ge,int final){
 if(compact_log&&!log_enabled)return;
 RecObserver *o=&rec_obs;
 if(!rec_cleanup_trace_safe())return;
 if(!final&&o->ram_polls&&now()-o->last_ram_poll<(compact_log&&o->ram_polls>2?30000000u:REC_LOG_RETRY_US))return;
 if(logfd>=0&&!trace_limit_reported&&ram_trace_gap==ram_saved_gap)return;
 o->ram_polls++;o->last_ram_poll=now();compact_prefix();
 unsigned n=0;
 if(logfd<0||trace_limit_reported){
  out("RAM_OBSERVER\n");
  if(o->ram_polls==1||o->ram_context_epoch!=rec_driver.track.epoch){
   rec_header(vsh,allow_ge);
   if(rec_driver.scans){rec_cap_report();rec_cap_profile_report();}
   o->ram_context_epoch=rec_driver.track.epoch;
  }
  while(n<o->count){
   unsigned pos=(o->head+n)%REC_RING;
   line("OBS_SEQ",&o->seq[pos],1);rec_record(&o->ring[pos]);n++;
  }
  if(!n&&o->have_row)rec_record(&o->last);
  rec_stats();
 }
 if(ram_trace_gap!=ram_saved_gap&&ram_trace_save(0,0)){
  o->head=(o->head+n)%REC_RING;o->count-=n;
 }
}
/* Compact root-file evidence if both directory and flat full traces
 * cannot be opened. Never run this before the early selector or while
 * GE is owned. Bound attempts even if no filesystem is writable. */
static void rec_boot_snapshot(int vsh){
 RecObserver *o=&rec_obs;
 if(!running||!probe_retired()||o->boot_snaps>=8)return;
 o->boot_snaps++;
 if(!boot_active)boot_begin(start,vsh?PSP_INIT_KEYCONFIG_VSH:PSP_INIT_KEYCONFIG_GAME);
 boot_report("LOG_OPEN_FAIL",(uint32_t)storage_rc_ms,(uint32_t)storage_rc_ef,o->boot_snaps);
 boot_report("FLAT_OPEN_FAIL",(uint32_t)storage_flat_rc_ms,(uint32_t)storage_flat_rc_ef,0);
 if(o->have_row){
  const Row *r=&o->last;
  boot_report("SCREEN_API",r->mode,r->w,r->h);
  boot_report("SCREEN_FB",r->fb,r->stride,r->fmt);
  boot_report("SCREEN_RESULT",r->mr,r->fr,r->pr);
  boot_report("READ_STATE",r->rec_reason,r->rec_candidate,r->rec_observed);
 }
}
/* Observer services only run after retired proof and after early Native.
 * Keep each ring row below the rotate reserve; checkpoint the batch before
 * acknowledging, so retries may duplicate sequence IDs but not silently lose. */
static void rec_service(int vsh,int allow_ge){
 RecObserver *o=&rec_obs;
 if(!running||!probe_retired())return;
 if(o->last_service&&now()-o->last_service<1000000u)return;
 o->last_service=now();
 if(o->input_due&&now()-o->last_input>=(o->input_checks<3?REC_INPUT_RETRY_US:30000000u))rec_input_check();
 if(!running||compact_log)return;
 if(logfd<0){
  if(o->exhausted||rec_session_dirs>=REC_SESSION_DIR_LIMIT){o->exhausted=1;return;}
  if(o->open_rounds&&now()-o->last_open<REC_LOG_RETRY_US)return;
  o->open_rounds++;
  if(!open_new_log(vsh)){rec_boot_snapshot(vsh);o->last_open=now();return;}
  o->opened++;o->header_saved=0;o->abi_saved=0;
  o->last_check=now();
 }
 if(!rec_log_room())return;
 if(!o->header_saved){
  rec_header(vsh,allow_ge);rec_stats();
  if(!checkpoint()){rec_log_failed();return;}
  o->header_saved=1;nr_reported=nr_transactions;
 }
 /* Commit one bounded batch per service, not one synchronous reopen per
  * sampled frame. Never start a row near the soft limit. */
 if(o->count&&running){
  if(!rec_log_room())return;
  unsigned n=0;
  while(n<o->count&&running&&logfd>=0&&trace_bytes<TRACE_SOFT-TRACE_STAGE_ROOM){
   unsigned pos=(o->head+n)%REC_RING;
   line("OBS_SEQ",&o->seq[pos],1);rec_record(&o->ring[pos]);n++;
  }
  if(!checkpoint()){rec_log_failed();return;}
  o->head=(o->head+n)%REC_RING;o->count-=n;
 }
 if(nr_reported<nr_transactions&&running){
  if(!rec_log_room())return;
  /* Max two bounded startup transactions. Reserve whole retry record. */
  if(!trace_prepare_room(1,60000u)){
   if(trace_part+1>=TRACE_PARTS&&trace_limit_reported)rec_obs.exhausted=1;
   rec_log_failed();return;
  }
  native_recognized_report_from(nr_reported);
  if(!checkpoint()){rec_log_failed();return;}
  nr_reported=nr_transactions;
 }
 if(nr_state_pending&&running){
  if(!rec_log_room())return;
  nr_report_state();
  if(!checkpoint()){rec_log_failed();return;}
  nr_state_pending=0;
 }
 if((rec_driver.pending||rec_driver.profile_pending)&&running){
  if(!rec_log_room())return;
  if(rec_driver.pending)rec_cap_report();
  rec_cap_profile_report();
  if(!checkpoint()){rec_log_failed();return;}
  rec_driver.pending=rec_driver.profile_pending=0;
 }
 if(o->input_pending&&running){
  if(!rec_log_room())return;
  rec_input_report();
  if(!checkpoint()){rec_log_failed();return;}
  o->input_pending=0;
 }
 if(!o->abi_saved&&running){
  if(!rec_log_room())return;
  out("API_SCAN_BEGIN\n");
  if(!checkpoint()){rec_log_failed();return;}
  report_abi_observations();out("API_SCAN_DONE\n");
  if(!checkpoint()){rec_log_failed();return;}
  o->abi_saved=1;
 }
 if(running&&now()-o->last_check>=5000000u){
  if(!rec_log_room())return;
  rec_stats();
  if(!checkpoint()){rec_log_failed();return;}
  o->last_check=now();
 }
}
