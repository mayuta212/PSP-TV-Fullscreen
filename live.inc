/* Single owner of GE jobs. The syscall path only publishes the newest
 * request. No allocations, file logging, or display flips in the hot loop. */
typedef struct {
 unsigned requests,submitted,complete,skipped,late,reused,overlap,busy,queued;
 uint64_t sum,lagSum;
 unsigned timed,max,hist[6],cross,blankStart,blankEnd,unknown;
 unsigned lagMax,maxGap,lastStatus,waitErrors,polls,wakes;
} Metrics;
static Metrics stats;
static unsigned lost,streak,peak_streak,first_lost,last_lost,burst;
#define GRACE_US 120000u
/* A verified output can safely retain its last completed frame while a
 * transient queue stall resolves. Never submit over a pending GE job. */
static unsigned grace_us(void){
 return recognition_enabled&&recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED?240000u:GRACE_US;
}
static unsigned holds,bridged,expired;
static uint32_t late_flip_verified;
/* No trace formatting or synchronous I/O in the experimental stream. */
static void note_late_flip(void){
 if(ge_audit_required())late_flip_verified++;
 else out("LATE_FLIP_VERIFIED\n");
}
static int uncertain,prime_unknown,enqueue_failed,stream_defer;
/* Incomplete observations are not evidence of foreign ownership. In the
 * short retry window retain the already displayed frame; never enqueue,
 * flip or modify geometry on the incomplete observation itself. */
#define LIVE_OBS_WAIT_US 50000u
static uint32_t live_obs_samples,live_obs_resumed,live_obs_timeout,live_obs_draw;
static uint32_t live_obs_last[19];
static int live_obs_timed_out;
static int live_obs_transient(const Row *r){
 return recognition_enabled&&recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&
  (r->mr||(r->mode==initial_row.mode&&r->w==initial_row.w&&r->h==initial_row.h))&&
  (r->rec_reason==PTV_REC_API||r->rec_reason==PTV_REC_SPLIT);
}
static void live_obs_note(const Row *r,unsigned phase){
 live_obs_samples++;
 uint32_t fields[]={now(),phase,r->rec_reason,r->v0,r->v1,r->mode,r->fr,r->pr,
  r->fb,r->pending,r->dma[0],r->rec_dma_words,r->fmt,r->pfmt,r->stride,r->pstride,
  r->dma[2],r->reg[1],r->mask};
 memcpy(live_obs_last,fields,sizeof(fields));
}

static unsigned recovery_since;
static int recovery_active;
static int recovery_expired(void){return recovery_active&&now()-recovery_since>=grace_us();}
static unsigned ge_rejected,ge_pending,ge_invalid,ge_other;
typedef struct {unsigned count,max,visible;uint64_t total;} Filter;
static Filter filters[2];
static unsigned drop_reused,slow_count,slow_run,over_reuse,over_slow;
static uint64_t queued_us;
static int draw_direct(unsigned src,unsigned seq,unsigned stamp,int prime,unsigned fmt,unsigned dest){
 uncertain=0;prime_unknown=0;enqueue_failed=0;stream_defer=0;
 int fresh_prime=prime&&recognition_enabled&&recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED;
 int patched=0,prime_busy=0;uint32_t source_vcount=0;
 if((recognition_enabled&&ge_j.abi_lost)||!running||leave||job>=0||
    (!fresh_prime&&!(prime?game_addr(src,fmt):stream_addr(src,fmt)))||size_ge()!=HIGH){ge_invalid++;return 0;}
 if(recognition_enabled){
  /* Offscreen rearm proofs are separated by native frames and audit I/O.
   * Revalidate current ABI and installed hooks before every such draw. */
  if(prime&&(!ge_rec_abi()||!ge_hook_owns_pair()))return 0;
  if(ge_j.abi_lost||!ge_j.resize_confirmed||!ge_j.alias_proven||ge_j.buffers!=3||
     !ptv_ge_destination(dest)||(prime&&!fresh_prime&&!ptv_ge_game_source(src,512,fmt))||
     (!prime&&!ptv_ge_stream_source(src,512,fmt))){ge_invalid++;return 0;}
  int ok=0;
  for(unsigned i=0;i<(fresh_prime?3u:1u);i++){
   Row r;sample_recognized(&r);PtvGeView v=ge_view(&r);
   if(prime?(ptv_ge_base(&v)&&ptv_ge_same_profile(&v,&ge_j.base)&&!held):
     (held&&ptv_gr_owned(&ge_j,&v)&&ptv_ge_phys(v.dma)!=dest)){
    if(!fresh_prime){ok=1;break;}
    src=r.fb;fmt=r.fmt;source_vcount=r.v1;
    if(sharp)patch_sharp(PHYS(src),fmt,dest);
    else patch_list(PHYS(src),512,fmt,dest);
    prime_busy=idle_ge(1);
    if(!leave&&ge_rec_source_fence(&r)){patched=ok=1;break;}
   }
   if(!prime&&live_obs_transient(&r)){stream_defer=1;live_obs_draw++;live_obs_note(&r,2);}
   if(fresh_prime&&running&&!leave&&i<2u)sceKernelDelayThread(2000);
   else break;
  }
  if(!ok){ge_invalid++;if(fresh_prime)prime_unknown=1;return 0;}
 }
 unsigned *list=sharp?sl:g_list;
 if(!patched){
  if(sharp)patch_sharp(PHYS(src),fmt,dest);
  else patch_list(PHYS(src),512,fmt,dest);
 }
 unsigned token=0;
 /* Only one job at a time, previous token retired before reuse. */
 if(cbid>=0){
  if(tag==65535u){tag=0;wraps++;}
  token=++tag;serial++;
 }
 ack=0;
 list[sharp?finish_at:(unsigned)g_finish_idx]=CMD(0x0F,token);
#ifndef HOST_TEST
 __asm__ volatile("sync" ::: "memory");
#endif
 unsigned v=sceDisplayGetVcount();
 int vb=sceDisplayIsVblank(),busy=fresh_prime?prime_busy:idle_ge(1);
 unsigned key=pspSdkSetK1(0);
 unsigned t=now();
 job=enqueue_ge(CACHED(list),0,token?cbid:-1,&args_ge);
 pspSdkSetK1(key);
 if(job<0){stats.lastStatus=job;ge_rejected++;enqueue_failed=1;return 0;}
 if(!prime){stats.submitted++;stats.busy+=busy!=0;stats.blankStart+=vb==1;}
 int status,queued=0,saw4=0;
 unsigned last=t;
 do{
  status=poll_list(job,1);if(!prime)stats.polls++;
  unsigned tick=now();
  if(!prime&&tick-last>stats.maxGap)stats.maxGap=tick-last;
  last=tick;
  if(status==4&&!saw4){
   saw4=1;if(!state4_jobs)state4_first=tick;
   state4_jobs++;state4_last=tick;
  }
  if(terminal(status)){job=-1;break;}
  if(status==1)queued=1;
  if(tick-t>=100000u||(!prime&&(leave||!running||gap_open||recovery_expired())))break;
  sceKernelDelayThread(400);
 }while(1);
 if(saw4){if(job<0)state4_recovered++;else state4_pending++;}
 stats.lastStatus=status;
 /* job < 0 on invalid ID means terminal() observed a globally idle GE. */
 int matched=token&&ack==token;
 if(matched)matches++;else if(token)missing++;
 if(matched&&job<0&&status==(int)0x80000100&&running&&!leave&&!reuse_flag){
  salvaged++;status=PSP_GE_LIST_DONE;
 }
 if(prime&&job<0&&status==(int)0x80000100&&running&&!leave){
  prime_unknown=1;return 0;
 }
 if(!prime&&job<0&&status==(int)0x80000100&&running&&!leave){
  uncertain=1;if(!lost||last-last_lost>1000000u)burst=0;
  lost++;burst++;last_lost=last;if(lost==1)first_lost=last;
  if(++streak>peak_streak)peak_streak=streak;
  return 0;
 }
 if(job>=0){ge_pending++;return 0;}
 if(status!=PSP_GE_LIST_DONE){ge_other++;return 0;}
 if(!prime)streak=0;
 unsigned dt=last-t;
 if(prime){
  uint32_t a[]={src,dt,status};line("PRIME src us status",a,3);
  if(fresh_prime){uint32_t source[]={src,fmt,source_vcount};line("PRIME_SOURCE fb fmt vcount",source,N(source));}
  return running&&!leave;
 }
 Filter *f=&filters[sharp];
 f->count++;f->total+=dt;if(dt>f->max)f->max=dt;
 if(dt>=32000u){slow_count++;slow_run++;}else slow_run=0;
 stats.complete++;
 stats.queued+=queued;
 if(queued)queued_us+=dt;
 stats.cross+=v!=(unsigned)sceDisplayGetVcount();
 stats.blankEnd+=sceDisplayIsVblank()==1;
 if(flips!=seq)stats.overlap++;
 if(reuse_flag)stats.reused++;
 if(status==0){
  stats.timed++;stats.sum+=dt;if(dt>stats.max)stats.max=dt;
  stats.hist[dt<4000?0:dt<8000?1:dt<12000?2:dt<16684?3:dt<33367?4:5]++;
  unsigned lag=last-stamp;
  stats.lagSum+=lag;if(lag>stats.lagMax)stats.lagMax=lag;
 }else stats.unknown++;
 return running&&!leave;
}
/* Fixed RAM only. Preserve the first samples and the last observation. */
typedef struct {uint32_t v[18];} Geo;
static Geo geo[32];
static unsigned ngeo,overflow;
static void observe(const Row *r,unsigned event){
 Geo g={{r->t,event,r->mode,r->reg[1],r->reg[2],r->reg[6],r->reg[10],
 r->reg[12],r->reg[11],r->reg[13],r->reg[14],r->dma[1],r->dma[2],r->dma[3],
 latest_fmt,top_y,out_h,hits}};
 if(!event&&ngeo){
  Geo *prev=&geo[ngeo-1];unsigned i;
  for(i=2;i<17&&prev->v[i]==g.v[i];i++){}
  if(i==17&&r->t-prev->v[0]<5000000u)return;
 }
 if(ngeo<N(geo))geo[ngeo++]=g;
 else {geo[N(geo)-1]=g;overflow++;}
}
static void report_stream(void){
 if(recognition_enabled){
  uint32_t d[]={blank_anchor_fail,blank_edge_fail,blank_snapshot_fail,blank_policy_fail};
  line("GE_BLANK_MISSES anchor edge sample policy",d,N(d));
  line("GE_FENCE_MISSES sample vcount blank calls power reg scope",fence_miss,N(fence_miss));
  uint32_t last[]={blank_last_gate,fence_last_reason,fence_last_addr};
  line("GE_FENCE_LAST gate reason addr",last,N(last));
  ge_time_report();
  uint32_t c[]={claim_miss[0],claim_miss[1],claim_miss[2],claim_miss[3],claim_retries,claim_recovered,claim_last_reason};
  line("GE_CLAIM phase journal freshness final retries recovered lastReason",c,N(c));
 }
 if(ge_audit_required())line("LATE_FLIP_VERIFIED_COUNT",&late_flip_verified,1);
 uint32_t faults[]={ge_rejected,ge_pending,ge_invalid,ge_other};
 line("GE_FAULT enqueue pending precondition other",faults,N(faults));
 if(recognition_enabled){
  uint32_t obs[]={live_obs_samples,live_obs_resumed,live_obs_timeout,live_obs_draw};
  line("GE_LIVE_OBS samples resumed timeouts deferredDraws",obs,N(obs));
  uint32_t restore[]={restore_attempts,restore_retried,restore_pair_waits,restore_retry_exhausted};
  line("GE_RESTORE_RETRY attempts retries ownedPairWaits exhausted",restore,N(restore));
  if(live_obs_samples)line("GE_LIVE_OBS_LAST us phase reason v0 v1 mode fr pr fb pending dma dmaWords fmt pfmt stride pstride width window mask",live_obs_last,N(live_obs_last));
 }
 uint32_t four[]={state4_jobs,state4_queries,state4_recovered,state4_pending,state4_first,state4_last,wraps};
 line("STATE4 jobs polls settled deferred firstUs lastUs tagWraps",four,N(four));
 for(unsigned i=0;i<2;i++){
  Filter *f=&filters[i];
  uint32_t data[]={f->count,f->visible,mean_us(f->total,f->count),f->max};
  line(i?"HSHARP done confirmed meanUs maxUs":requested==NEAREST?"NEAREST done confirmed meanUs maxUs":"LINEAR done confirmed meanUs maxUs",data,4);
 }
 uint32_t mode_info[]={0,0,0,drop_reused,slow_count,fast_loads,home_waits,home_returns};
 line("FILTER switches timeUs reason reusedDrops slow fastLoads externalWaits returns",mode_info,8);
 uint32_t cb[]={serial,matches,missing,salvaged,holds,bridged,expired,overflow};
 line("FINISH tagged match missing recovered holds bridged expired geoOverflow",cb,N(cb));
 out("GEO us event mode window raw2 xres yres shiftX shiftY realX realY dmaFmt width stride sourceFmt top height hits (see VIEW)\n");
 for(unsigned i=0;i<ngeo;i++)line("G",geo[i].v,18);
 uint32_t lost_info[]={lost,peak_streak,first_lost,last_lost,burst};
 line("UNCONFIRMED dropped maxRun firstUs lastUs sessionDrops",lost_info,N(lost_info));
 uint32_t a[]={stats.requests,stats.submitted,stats.complete,stats.skipped,stats.late,
   stats.overlap,stats.reused,stats.busy,stats.queued};
 line("LIVE requests submitted done replaced stale overlap reuseRisk busy queued",a,N(a));
 unsigned n=stats.timed;
 uint32_t b[]={n,mean_us(stats.sum,n),stats.max,mean_us(stats.lagSum,n),stats.lagMax,
   stats.maxGap,stats.unknown,stats.lastStatus};
 line("TIMING n mean max requestMean requestMax maxPollGap untimed lastStatus",b,N(b));
 uint32_t c[]={stats.hist[0],stats.hist[1],stats.hist[2],stats.hist[3],stats.hist[4],stats.hist[5]};
 line("HIST_US lt4000 lt8000 lt12000 lt16684 lt33367 rest",c,N(c));
 uint32_t e[]={stats.polls,stats.wakes};line("CPU geQueries semaWaits",e,2);
 uint32_t d[]={stats.cross,stats.blankStart,stats.blankEnd,stats.waitErrors};
 line("VBLANK crossed startedInBlank endedInBlank waitErrors",d,N(d));
}
static uint64_t elapsed_sum;
static unsigned prev_show,show_n,show38,show55,show_max;
static uint64_t show_sum;
static unsigned shown[2],raw565=~0u,elapsed_max,confirms,missed,submitted_count;
static unsigned anomalies,entries;
static void snapshot(const char *msg,const Row *r){
 if(anomalies++<6){
  uint32_t data[]={now(),r->mode,r->fb,r->pending,r->fmt,r->pfmt,r->dma[0],r->dma[1],r->dma[2],r->dma[3],r->reg[1]};
  line(msg,data,N(data));
 }
}
/* Display submission is not display completion. At most one reservation.
 * Count distinct vertical intervals, not polling iterations. */
/* First-switch diagnostics remain in RAM until after handoff. Each bit
 * refers to the corresponding index in the logged register address list. */
typedef struct {Row row;unsigned why,flags,reg,ext,sys;} Check;
static Check checks[5];
static unsigned ncheck;
static unsigned diffbits(const uint32_t *a,const uint32_t *b,unsigned n){
 unsigned mask=0;
 for(unsigned i=0;i<n;i++)if(a[i]!=b[i])mask|=1u<<i;
 return mask;
}
static void note_check(const Row *r,unsigned why){
 if(ncheck>=N(checks))return;
 Check *q=&checks[ncheck++];q->row=*r;q->why=why;
 q->flags=(r->v0!=r->v1)|((r->mask!=initial_row.mask)<<1)|((r->mode!=initial_row.mode)<<2)|
 ((r->mr!=0)<<3)|((r->legacy!=0)<<4)|((r->reg[0]!=3)<<5);
 q->reg=diffbits(r->reg,initial_row.reg,N(basic));
 q->ext=diffbits(r->scaler,initial_row.scaler,N(ext));
 q->sys=diffbits(r->sys,initial_row.sys,N(sysreg));
}
static void dump_checks(void){
 if(!ncheck)return;
 out("BEFORE_SWITCH\n");log_row(&initial_row);
 for(unsigned i=0;i<ncheck;i++){
  Check *q=&checks[i];uint32_t v[]={i,q->why,q->flags,q->reg,q->ext,q->sys};
  line("CHECK index reason flags basicDiff extDiff sysDiff",v,N(v));
  log_row(&q->row);
 }
 ncheck=0;
}
static int retry_first(const Row *r,unsigned dest){
 return !r->mr&&r->mask==initial_row.mask&&r->mode==initial_row.mode&&
 r->w==480&&r->h==272&&!r->legacy&&r->reg[0]==3&&r->reg[1]==game_window&&
 !r->scaler[0]&&!r->fr&&!r->pr&&PHYS(r->fb)==dest&&PHYS(r->pending)==dest&&
 r->stride==768&&r->pstride==768&&!r->fmt&&!r->pfmt&&
 PHYS(r->dma[0])==dest&&r->dma[1]==1&&r->dma[2]==480&&r->dma[3]==768&&size_ge()==HIGH;
}
static int confirm(Row *r,unsigned dest,unsigned stamp,int first){
 unsigned ticks=0,prev=sceDisplayGetVcount(),begin=now(),obs_wait=0;
 while(running&&!leave&&(first||(!gap_open&&!recovery_expired()))&&now()-begin<110000u&&ticks<5){
  if(first&&!edge()){
   sample(r);note_check(r,1);ge_edge_misses++;
   if(native_pass_min()==1u&&now()-begin<110000u)continue;
   break;
  }
  else if((unsigned)sceDisplayGetVcount()==prev){sceKernelDelayThread(350);continue;}
  sample(r);
  if(live_obs_transient(r)){
   live_obs_note(r,3);obs_wait=1;
   if(!first)sceKernelDelayThread(350);
   continue;
  }
  if(r->v0!=r->v1){if(first)note_check(r,2);continue;}
  if(r->v1==prev)continue;
  ticks++;prev=r->v1;
  if(!output_timing(r,dest)){
   if(!first){foreign++;break;}
   note_check(r,3);
   if(ticks<3&&retry_first(r,dest)){missed++;continue;}
   break;
  }
  if(!owned(r,dest)){if(first)note_check(r,4);if(!first&&!output(r->dma[0])){foreign++;break;}missed++;continue;}
  if(first){
   snapshot("RGB565_CANDIDATE t mode fb next fmt pfmt base raw width stride window",r);
   if(r->dma[1]>3 || (raw565!=~0u&&r->dma[1]!=raw565)){note_check(r,5);break;}
   if(!geometry(1,dest,r)){
    note_check(r,6);
    /* Verified driver already retried the same owned buffer in geometry(). */
    if(native_pass_min()!=1u&&!modified&&ticks<3&&retry_first(r,dest))continue;
    break;
   }
   if(ncheck||r->reg[2]!=initial_row.reg[2])note_check(r,0);
   raw565=r->dma[1];
  }else{
   if(r->dma[1]!=raw565||r->dma[2]!=720||r->reg[1])break;
   unsigned tick=now(),us=tick-stamp;
   if(prev_show){
    unsigned dt=tick-prev_show;
    show_sum+=dt;show_n++;show38+=dt>=38000;show55+=dt>=55000;
    if(dt>show_max)show_max=dt;
   }
   prev_show=tick;
   elapsed_sum+=us;if(us>elapsed_max)elapsed_max=us;confirms++;
  }
  if(obs_wait)live_obs_resumed++;
  shown[dest==OUT1]++;return 1;
 }
 return 0;
}
static int trusted(Row *r,unsigned front){
 sample(r);if(r->v0!=r->v1)sample(r);
 return r->v0==r->v1&&owned(r,front)&&r->dma[1]==raw565&&r->dma[2]==720&&!r->reg[1]&&size_ge()==HIGH;
}
static int trusted_retry(Row *r,unsigned front){
 live_obs_timed_out=0;
 if(!recognition_enabled||recognition_plan.permit.proof!=PTV_PROOF_DRIVER_VERIFIED)
  return trusted(r,front)||trusted(r,front);
 unsigned t=now(),deferred=0,miss=0;
 do{
  if(trusted(r,front)){if(deferred)live_obs_resumed++;return 1;}
  if(!live_obs_transient(r)){if(!miss++){continue;}return 0;}
  live_obs_note(r,1);deferred=1;
  if(now()-t>=LIVE_OBS_WAIT_US||recovery_expired()){live_obs_timeout++;live_obs_timed_out=1;return 0;}
  if(!running||leave||gap_open)return 0;
  sceKernelDelayThread(2000);
 }while(active_run());
 return 0;
}
static const char *stream(Row *r,unsigned consumed){
 unsigned since=0,repeats=0;int holding=0;
 recovery_active=0;
 slow_run=0;prev_show=0;
 unsigned front=OUT0,lastV=r->v1,edgeTime=now(),abi_checked=now();
 while(active_run()&&!leave){
  if(recognition_enabled&&now()-abi_checked>=500000u){
   if(!ge_rec_abi())return "GE_ABI_LOST";
   if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&!ge_hook_owns_pair())return "GE_HOOK_LOST";
   abi_checked=now();
  }
  if(!trusted_retry(r,front)){
   if(leave||!running)return "HANDOFF";
   if(live_obs_timed_out)return "OBSERVATION_TIMEOUT";
   foreign++;return "DISPLAY_CHANGE";
  }
  observe(r,0);
  if(holding&&now()-since>=grace_us()){expired++;return "GE_UNCONFIRMED_LIMIT";}
  if(lastV!=r->v1){lastV=r->v1;edgeTime=now();}
  if(now()-edgeTime>100000)return "VCOUNT_STALLED";
  unsigned key=sceKernelCpuSuspendIntr();
  unsigned seq=flips,src=latest,fmt=latest_fmt,stamp=published;
  if(gap_open&&now()-gap_start>=50000u){
   gap_open=0;leave=1;sceKernelCpuResumeIntr(key);return "HANDOFF";
  }
  if(job>=0){
   sceKernelCpuResumeIntr(key);
   if(!settle_job()){sceKernelDelayThread(400);continue;}
   reading=0;continue;
  }
  if(seq==consumed||gap_open){
   waiting=1;sceKernelCpuResumeIntr(key);
   unsigned timeout=16667;stats.wakes++;
   if(holding){
    unsigned age=now()-since;
    if(age>=grace_us()){waiting=0;expired++;return "GE_UNCONFIRMED_LIMIT";}
    if(timeout>grace_us()-age)timeout=grace_us()-age;
   }
   int ret=sceKernelWaitSema(wake_id,1,&timeout);
   waiting=0;
   if(ret<0&&(unsigned)ret!=0x800201a8u&&++stats.waitErrors>3)return "WAKE_ERROR";
   continue;
  }
  stats.skipped+=seq-consumed-1;consumed=seq;
  reuse_flag=0;reading=PHYS(src);
  sceKernelCpuResumeIntr(key);
  if(now()-stamp>17000){stats.late++;reading=0;continue;}
  unsigned dest=front==OUT0?OUT1:OUT0;
  unsigned draw_start=now();
  int done=draw_direct(src,seq,stamp,0,fmt,dest);
  if(job<0)reading=0;
  if(leave)return "HANDOFF";
  if(!done&&(uncertain||enqueue_failed||job>=0||gap_open||stream_defer)){
   stats.skipped++;
   if(!holding){since=draw_start;recovery_since=since;recovery_active=1;holding=1;holds++;observe(r,2);}
   if(uncertain&&burst>=12)return "GE_UNCONFIRMED_LIMIT";

   continue;
  }
  if(!done)return "GE_FAILED";
  if(gap_open){stats.skipped++;continue;}
  /* Never display an image read across a source reuse. Only retire
   * a confirmed completion here. Keep at most one outstanding job. */
  if(reuse_flag){
   drop_reused++;stats.skipped++;repeats++;
   if(!holding){since=draw_start;recovery_since=since;recovery_active=1;holding=1;holds++;observe(r,2);}
   if(repeats>=2){over_reuse++;return "OVERLOAD";}
   continue;
  }
  repeats=0;
  unsigned resumed_before=live_obs_resumed;
  if(!trusted_retry(r,front)){
   if(leave||!running)return "HANDOFF";
   if(live_obs_timed_out)return "OBSERVATION_TIMEOUT";
   foreign++;return "DISPLAY_CHANGE";
  }
  if(leave||!running)return "HANDOFF";
  if(live_obs_resumed!=resumed_before&&seq!=flips){stats.skipped++;continue;}
  if(holding&&now()-since>=grace_us()){expired++;return "GE_UNCONFIRMED_LIMIT";}
  if(gap_open){stats.skipped++;continue;}
  if(show(dest,768,0)<0)return "FLIP_REJECTED";
  submitted_count++;
  if(!confirm(r,dest,stamp,0)){
   /* Only accept a fully committed destination, never an ambiguous slot. */
   if(leave||!running)return "HANDOFF";
   if(gap_open||recovery_expired())return "FLIP_UNCONFIRMED";
   if(!trusted_retry(r,dest))return live_obs_timed_out?"OBSERVATION_TIMEOUT":"FLIP_UNCONFIRMED";
   if(leave||!running||gap_open)return "HANDOFF";
   prev_show=0;shown[dest==OUT1]++;confirms++;
   note_late_flip();
  }
  if(holding){holding=0;recovery_active=0;bridged++;observe(r,3);}
  filters[sharp].visible++;
  seen_formats|=1u<<fmt;
  if(PHYS(src)>=0x08800000u)ram_shown++;
  if(slow_run>=3){over_slow++;return "OVERLOAD";}
  front=dest;
 }
 return leave?"HANDOFF":"MODULE_STOP";
}
