/* Stage08 runtime operation/retirement adapter. Never obtain a new grant
 * here. All direct register access follows the current recognized sample
 * and explicit read/write scope. The legacy session is kept separate. */
/* Acquire current evidence rather than count a transient busy/sample as
 * a failed expansion. Retry only before a phase mutates anything. The
 * operation's scope, resources and identity are never inferred from time. */
static int ge_rec_phase(unsigned phase,uint32_t dest,Row *result){
 if(!recognition_enabled)return 1;
 uint32_t start=now();unsigned count=0,why=PTV_GE_BAD_RESOURCE;
 do{
  if(!running||!ge_j.active||!ge_rec_abi())return 0;
  if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&
     (phase==PTV_GPH_RESIZE||phase==PTV_GPH_ALIAS)&&
     !driver_ge_resources_current(phase==PTV_GPH_RESIZE?PTV_GE_LOW:PTV_GE_HIGH))return 0;
  PtvGeState s={0};
  s.abi_current=1;s.running=running;s.job_none=job<0;s.active_bytes=size_ge();
  s.expanded_ours=expanded&&ge_j.resize_confirmed;s.alias_proven=ge_j.alias_proven;
  s.verified_buffers=ge_j.buffers;s.hooks_ours=ge_hook_owns_pair();s.held=held;
  Row r;sample_recognized(&r);
  s.idle=idle_ge(1)==PSP_GE_LIST_DONE;s.vblank=sceDisplayIsVblank()==1;
  PtvGeView v=ge_view(&r);
  why=ptv_ge_gate(&recognition_plan.permit,&ge_rec_plan,fw,&v,&ge_j.base,&s,phase,dest);
  unsigned changed=(uint32_t)sceDisplayGetVcount()!=r.v1;
  if(why==PTV_GE_OK&&running&&!calls&&!changed){
   if(count){uint32_t d[]={phase,count,now()-start};line("GE_PHASE_READY after_retries elapsed_us",d,N(d));}
   if(result)*result=r;
   return 1;
  }
  /* No retries across ownership, ABI or capacity contradictions. Busy GE
   * and incomplete observations are transient, not an alias verdict. */
  if(phase>PTV_GPH_HOOK||!running||!s.job_none||s.held||
     why==PTV_GE_BAD_ABI||why==PTV_GE_BAD_SCOPE||why==PTV_GE_BAD_RESOURCE||why==PTV_GE_BAD_OWNER||
     (s.active_bytes!=(phase==PTV_GPH_RESIZE?PTV_GE_LOW:PTV_GE_HIGH))||
     !(changed||why==PTV_GE_BAD_SAMPLE||why==PTV_GE_BAD_SOURCE||
       why==PTV_GE_BAD_PROFILE||(why==PTV_GE_BAD_PHASE&&!s.idle)||
       (why==PTV_GE_OK&&calls)))break;
  count++;sceKernelDelayThread(2000);
 }while(count<32&&now()-start<250000u);
 uint32_t d[]={phase,why,calls,count};line("GE_RECOGNIZED_PHASE_DENIED",d,N(d));
 return 0;
}
static int gr_reg_equal(uint32_t a,uint32_t expected){
 return ptv_access_can_read(&recognition_plan.permit,a)&&MM(a)==expected;
}
/* Final fence inside the existing interrupt/VBlank region. Do not query
 * module metadata, delay, write logs or discover an unapproved address
 * inside it. Recheck the already approved controls, timing, clock, DMA
 * and exact two mutable fields. Interrupt masking is not a hardware lock. */
/* Count the first failed check without I/O or additional MMIO reads. */
static uint32_t fence_miss[7],fence_last_reason,fence_last_addr;
static int ge_fence_fail(unsigned why,uint32_t addr){
 fence_miss[why-1]++;fence_last_reason=why;fence_last_addr=addr;return 0;
}
static int ge_fence_reg(uint32_t a,uint32_t expected){
 if(!ptv_access_can_read(&recognition_plan.permit,a))return ge_fence_fail(7,a);
 return MM(a)==expected?1:ge_fence_fail(6,a);
}
enum {GE_FENCE_READ_ONLY,GE_FENCE_BLANK,GE_FENCE_COMMIT};
static int ge_rec_fence_impl(const Row *r,unsigned width,unsigned window,int need_blank){
 if(!r->rec_coherent||r->v0!=r->v1)return ge_fence_fail(1,0);
 if((uint32_t)sceDisplayGetVcount()!=r->v1)return ge_fence_fail(2,0);
 /* An immediately preceding blank sample permits deferring this early
  * time check, never the final time gate before MMIO writes. */
 if(need_blank==GE_FENCE_BLANK&&sceDisplayIsVblank()!=1)return ge_fence_fail(3,0);
 if(calls)return ge_fence_fail(4,0);
 if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED){
  if(!ptv_access_can_read(&recognition_plan.permit,0xbc100050u))return ge_fence_fail(7,0xbc100050u);
  if(!(MM(0xbc100050u)&16u))return ge_fence_fail(5,0xbc100050u);
 }
 if(r->rec_clock&&(!ge_fence_reg(0xbc100058u,r->sys[0])||
    ((r->mask&PTV_READ_SYS)&&!ge_fence_reg(0xbc100060u,r->sys[1]))))return 0;
 if(!ge_fence_reg(0xbe140000u,r->rec_ctrl_l)||!ge_fence_reg(0xbe140100u,r->rec_ctrl_m))return 0;
 uint32_t base=0xbe140000u+(r->bank==PTV_BANK_MODERN?0x100u:0);
 for(unsigned i=1;i<N(basic);i++)
  if(!ge_fence_reg(base+basic[i],i==1?window:r->reg[i]))return 0;
 if(r->bank==PTV_BANK_MODERN)
  for(unsigned i=0;i<N(ext);i++)
   if(!ge_fence_reg(0xbe140000u+ext[i],r->scaler[i]))return 0;
 for(unsigned i=0;i<N(dmac);i++)
  if(!ge_fence_reg(dmac[i],i==2?width:r->dma[i]))return 0;
 /* Finish register reads BEFORE the final blank check. No MMIO read
  * after the time gate; the caller can commit immediately. */
 if(!ge_fence_reg(0xbe140000u,r->rec_ctrl_l)||!ge_fence_reg(0xbe140100u,r->rec_ctrl_m))return 0;
 if((uint32_t)sceDisplayGetVcount()!=r->v1)return ge_fence_fail(2,0);
 if(need_blank&&sceDisplayIsVblank()!=1)return ge_fence_fail(3,0);
 return 1;
}
static int ge_rec_fence(const Row *r,unsigned width,unsigned window){
 return ge_rec_fence_impl(r,width,window,1);
}
/* Alias testing and buffer submission have a current profile already.
 * At the memory access boundary, recheck only what makes that access safe:
 * powered blocks, active scanout, and the same source DMA and frame.
 * Unlike register geometry writes, no VBlank or repeated full timing
 * comparison is required for an immediately restored padding word. */
static int ge_rec_dma_fence(const Row *r,int retire){
 if((!retire&&!running)||!r->rec_coherent||(!retire&&!r->rec_dma_agrees)||r->v0!=r->v1||
    (uint32_t)sceDisplayGetVcount()!=r->v1||calls||job>=0||
    !ptv_access_can_read(&recognition_plan.permit,0xbc100050u)||
    !ptv_access_can_read(&recognition_plan.permit,0xbc100058u)||
    !(MM(0xbc100050u)&16u)||!(MM(0xbc100058u)&0x40000u))return 0;
 if(!gr_reg_equal(0xbe140000u,r->rec_ctrl_l)||!gr_reg_equal(0xbe140100u,r->rec_ctrl_m))return 0;
 for(unsigned i=0;i<N(dmac);i++)if(!gr_reg_equal(dmac[i],r->dma[i]))return 0;
 return (uint32_t)sceDisplayGetVcount()==r->v1&&!calls&&
    !!(MM(0xbc100050u)&16u)&&!!(MM(0xbc100058u)&0x40000u);
}
static int ge_rec_source_fence(const Row *r){return ge_rec_dma_fence(r,0);}
/* Prepare the ABI and hook identity OUTSIDE the timing-critical region.
 * The short anchor is local to this operation, never a cached grant for
 * the renderer. The fresh snapshot checks current clocks, signal, DMA,
 * API and VCount using only the already approved reads. */
static unsigned blank_anchor_fail,blank_edge_fail,blank_snapshot_fail,blank_policy_fail;
static unsigned blank_last_gate;
static uint32_t claim_miss[4],claim_retries,claim_recovered,claim_last_reason;
/* Fixed-size lifetime telemetry; only geometry transitions, not streaming
 * frames. No extra register reads or log formatting in a VBlank commit.
 * Durations are wall time, including preemption and the observed API. */
enum {GE_TIME_SAMPLE,GE_TIME_REANCHOR,GE_TIME_WIDEN,GE_TIME_RESTORE,GE_TIME_VERIFY,GE_TIME_COUNT};
typedef struct {uint32_t n,failed,last,max;} GePhaseTime;
static GePhaseTime ge_phase_time[GE_TIME_COUNT];
static uint32_t ge_phase_last[5]; /* direction, stage, result, VCount, mode */
static void ge_time_note(unsigned phase,uint32_t elapsed,int ok){
 GePhaseTime *m=&ge_phase_time[phase];
 m->n++;if(!ok)m->failed++;
 m->last=elapsed;if(elapsed>m->max)m->max=elapsed;
}
static void ge_time_report(void){
 static const char *const label[]={"GE_TIME_SAMPLE n failed last_us max_us",
  "GE_TIME_REANCHOR n failed last_us max_us","GE_TIME_WIDEN n failed last_us max_us",
  "GE_TIME_RESTORE n failed last_us max_us","GE_TIME_VERIFY n failed last_us max_us"};
 for(unsigned i=0;i<GE_TIME_COUNT;i++){
  const GePhaseTime *m=&ge_phase_time[i];
  uint32_t v[]={m->n,m->failed,m->last,m->max};line(label[i],v,N(v));
 }
 line("GE_TIME_LAST direction stage ok vcount mode",ge_phase_last,N(ge_phase_last));
}
static int ge_rec_blank_sample_impl(Row *r,unsigned needs_hook,int keep_late){
 if(!ge_j.active||!ge_rec_abi()||(needs_hook&&!ge_hook_owns_pair())){blank_anchor_fail++;return 0;}
 unsigned anchor=now();
 if(!edge()||now()-anchor>60000u){blank_edge_fail++;return 0;}
 sample_recognized_impl(r,recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED);
 uint32_t sampled=now();int result=0;
 if(r->rec_coherent&&r->v0==r->v1&&sampled-anchor<=60000u&&
    (uint32_t)sceDisplayGetVcount()==r->v1){
  if(sceDisplayIsVblank()==1)result=1;
  else if(keep_late)result=2; /* observation only */
 }
 ge_time_note(GE_TIME_SAMPLE,sampled-r->t,result==1);
 if(result!=1)blank_snapshot_fail++;
 return result;
}
static int ge_rec_blank_sample(Row *r,unsigned needs_hook){
 return ge_rec_blank_sample_impl(r,needs_hook,0);
}
/* The confirmation caller has just obtained a complete owned Row.
 * Reuse it only as an expected tuple, not as a fresh access grant.
 * The new edge's API and the commit's full MMIO fence must match it.
 * On a mismatch the next attempt obtains an ordinary fresh Row. */
static int ge_rec_reanchor_candidate(const Row *candidate,Row *r,unsigned needs_hook){
 if(!candidate||!candidate->rec_coherent||candidate->v0!=candidate->v1||
    now()-candidate->t>60000u||!ge_j.active||!ge_rec_abi()||(needs_hook&&!ge_hook_owns_pair()))return 0;
 if(!edge())return 0;
 uint32_t at=now();if(at-candidate->t>60000u)return 0;
 PtvRecApi a={0};read_api_observation(0,&a);
 int ok=ptv_rec_api_ok(&a)&&a.mode==candidate->mode&&a.w==candidate->w&&a.h==candidate->h&&
    a.fb==candidate->fb&&a.stride==candidate->stride&&a.fmt==candidate->fmt&&
    a.pending==candidate->pending&&a.pstride==candidate->pstride&&a.pfmt==candidate->pfmt&&
    (uint32_t)sceDisplayGetVcount()==a.v1&&sceDisplayIsVblank()==1;
 ge_time_note(GE_TIME_REANCHOR,now()-at,ok);
 if(!ok)return 0;
 *r=*candidate;r->v0=r->v1=a.v1;
 return 1;
}
static int ge_rec_hook_slots_current(void){
 if(recognition_plan.permit.proof!=PTV_PROOF_DRIVER_VERIFIED)return hooked;
 return hooked&&ge_hook.prepared&&ge_hook_slot_state(0)==2&&ge_hook_slot_state(1)==2;
}
/* One acquisition for each actual display transition. A missed VBlank
 * does not invalidate the already verified buffers or count as a write. */
static PtvGeState ge_rec_state(int need_blank){
 return (PtvGeState){1,running,0,job<0,size_ge(),expanded&&ge_j.resize_confirmed,
   ge_j.alias_proven,ge_j.buffers,ge_rec_hook_slots_current(),held,need_blank&&sceDisplayIsVblank()==1};
}
static int ge_rec_acquire_phase(unsigned phase,unsigned dest,Row *r,PtvGeState *s){
 int need_blank=phase!=PTV_GPH_CLAIM||recognition_plan.permit.proof!=PTV_PROOF_DRIVER_VERIFIED;
 for(unsigned i=0;i<3&&running&&!leave&&!ge_j.abi_lost;i++){
  if(need_blank){
   if(!ge_rec_blank_sample(r,1))continue;
  }else{
   /* Obtain the same complete coherent observation without consuming the
    * blank reserved for hardware geometry. No new permission is issued. */
   if(!ge_j.active||!ge_rec_abi()||!ge_hook_owns_pair()){blank_anchor_fail++;return 0;}
   sample_recognized_impl(r,1);
  }
  *s=ge_rec_state(need_blank);
  PtvGeView v=ge_view(r);
  unsigned why=ptv_ge_gate(&recognition_plan.permit,&ge_rec_plan,fw,&v,&ge_j.base,s,phase,dest);
  if(why==PTV_GE_OK&&running&&!leave&&!calls&&(uint32_t)sceDisplayGetVcount()==r->v1&&
     (!need_blank||sceDisplayIsVblank()==1))return 1;
  blank_policy_fail++;blank_last_gate=why;
  if(why==PTV_GE_BAD_ABI||why==PTV_GE_BAD_SCOPE||why==PTV_GE_BAD_RESOURCE||!s->hooks_ours)return 0;
  if(!need_blank)sceKernelDelayThread(150);
 }
 return 0;
}
static PtvGeRecoveryState ge_rec_recovery_state(unsigned abi_current){
 PtvGeRecoveryState s={0};
 s.abi_current=abi_current;s.job_none=job<0;s.calls_none=!calls;s.held=held;
 s.running=running;s.shadow=shadow;s.vblank=sceDisplayIsVblank()==1;
 if(s.abi_current){s.size=size_ge();s.idle=idle_ge(1)==PSP_GE_LIST_DONE;}
 unsigned k=sceKernelCpuSuspendIntr();
 if(held){
  s.request=latest;s.fmt=latest_fmt;s.blank=request_off;
  s.request_valid=latest&&ptv_ge_stream_source(latest,512,latest_fmt);
 }else{
  s.request=ext_p;s.fmt=ext_fmt;s.seq=ext_count;s.stamp=ext_stamp;
  s.request_valid=ext_count&&ext_rc==0&&ext_bw==512&&ext_sync<=1&&
    ptv_ge_game_source(ext_p,512,ext_fmt);
  s.blank=request_off;
 }
 s.now=now();
 sceKernelCpuResumeIntr(k);
 return s;
}
/* Commit the already authorized write pair. No repeated module discovery
 * or waiting in VBlank. A failed pre-fence has no side effect; a partial
 * write remains journaled for the normal recovery path. */
static unsigned geometry_stage;
static int ge_rec_commit_geometry(int wide,const Row *r,const PtvGeWrites *w){
 uint32_t began=now(),verify_at=0;int verifying=0;
 unsigned k=sceKernelCpuSuspendIntr();
 unsigned width=r->dma[2],window=r->reg[1];
 int ok=0;
 int driver=recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED;
 geometry_stage=1; /* pre-write fence */
 if((!wide||(running&&held&&!leave))&&ge_rec_fence_impl(r,width,window,driver?GE_FENCE_COMMIT:GE_FENCE_BLANK)){
  modified=1;
  if(w->width_addr){
   geometry_stage=2; /* width readback */
   ge_j.width_attempted=1;put_reg(w->width_addr,w->width_value);width=w->width_value;
   if((!driver||w->window_addr)&&!gr_reg_equal(w->width_addr,width))goto done;
  }
  if(w->window_addr){
   /* A window-only continuation or restore already has its pre-fence.
    * Repeat the inter-write check only when width was actually written. */
   if(w->width_addr){
    geometry_stage=3;
    if(!ge_rec_fence(r,width,window))goto done;
   }
   geometry_stage=4; /* window readback */
   ge_j.window_attempted=1;put_reg(w->window_addr,w->window_value);window=w->window_value;
   if(!driver&&!gr_reg_equal(w->window_addr,window))goto done;
  }
  geometry_stage=5; /* final fence */
  verify_at=now();verifying=1; /* no further register writes */
  /* The last write is complete. Verification is read-only and need not
   * finish inside blank. Keep the same VCount, ownership and full
   * register comparison; a stale observation is not a success. */
  ok=ge_rec_fence_impl(r,width,window,!driver);
  if(ok)geometry_stage=0;
  if(!wide&&ok)modified=0;
 }
done:
 sceKernelCpuResumeIntr(k);
 uint32_t ended=now();
 ge_time_note(wide?GE_TIME_WIDEN:GE_TIME_RESTORE,ended-began,ok);
 if(verifying)ge_time_note(GE_TIME_VERIFY,ended-verify_at,ok);
 ge_phase_last[0]=wide;ge_phase_last[1]=geometry_stage;ge_phase_last[2]=ok;
 ge_phase_last[3]=r->v1;ge_phase_last[4]=r->mode;
 return ok;
}
static int ge_rec_geometry(int wide,unsigned dest,const Row *candidate){
 if(!wide)return 0; /* recognized recovery commits from its fresh sample */
 Row r;PtvGeState s;PtvGeWrites w={0};
 if(recognition_plan.permit.proof!=PTV_PROOF_DRIVER_VERIFIED){
  if(!ge_rec_acquire_phase(PTV_GPH_WIDEN,dest,&r,&s))return 0;
  PtvGeView v=ge_view(&r);
  if(!ptv_gr_owned(&ge_j,&v)||!ptv_ge_writes(&recognition_plan.permit,&ge_rec_plan,fw,&v,&ge_j.base,&s,dest,&w))return 0;
  return ge_rec_commit_geometry(1,&r,&w);
 }
 /* A missed blank/fence does not invalidate the acquired, owned buffer.
  * Retry fresh observations of that same destination, not the whole GE
  * session. Complete a journaled partial pair on the next fresh blank. */
 unsigned start=now(),tries=0,why=PTV_GE_OK,stage=0,ok=0,last_failure=0;
 unsigned width=0,window=0;
 Row prior;const Row *expected=candidate;
 while(tries<6&&now()-start<200000u&&running&&!leave&&!ge_j.abi_lost){
  tries++;
  /* The known layouts can use the just-confirmed scanout on this
   * edge. Commit still checks all registers and VBlank. */
  int immediate=ge_path&&tries==1&&expected&&expected->rec_coherent&&
    expected->v0==expected->v1&&ge_rec_abi()&&ge_hook_owns_pair()&&
    (uint32_t)sceDisplayGetVcount()==expected->v1&&sceDisplayIsVblank()==1;
  if(immediate)r=*expected;
  int reused=immediate||(expected&&ge_rec_reanchor_candidate(expected,&r,1));
  expected=NULL;
  if(!reused){
   int got=ge_rec_blank_sample_impl(&r,1,1);
   if(got!=1){
    if(got==2){prior=r;expected=&prior;}
    stage=6;last_failure=stage;continue;
   }
  }
  s=ge_rec_state(0);s.vblank=1; /* blank at the fresh sample; actual write gate below */
  PtvGeView v=ge_view(&r);
  width=v.dma_width;window=v.window;
  if(!ptv_gr_owned(&ge_j,&v)||ptv_ge_phys(v.dma)!=dest){
   stage=7;last_failure=stage;break;
  }
  /* If both writes read back but the final VBlank fence expired, accept
   * only a NEW coherent observation of the complete journaled pair. */
  if(width==720&&!window&&ge_j.width_attempted&&ge_j.window_attempted&&
     s.running&&s.held&&s.job_none&&s.active_bytes==HIGH&&s.expanded_ours&&
     s.alias_proven&&s.verified_buffers==3&&s.hooks_ours&&
     ptv_ge_contract(&recognition_plan.permit,&ge_rec_plan,fw,&v)){
   unsigned k=sceKernelCpuSuspendIntr();
   ok=running&&!leave&&held&&ge_rec_fence_impl(&r,width,window,0);
   sceKernelCpuResumeIntr(k);
   if(ok){stage=0;why=PTV_GE_OK;break;}
   stage=5;last_failure=stage;continue;
  }
  if(ptv_gr_resume_window(&recognition_plan.permit,&ge_rec_plan,fw,&ge_j,&v,&s,dest,&w)){
   ok=ge_rec_commit_geometry(1,&r,&w);
   stage=geometry_stage;
   uint32_t resumed[]={ok,tries,stage};
   line("GE_WIDEN_RESUME_WINDOW ok tries stage",resumed,N(resumed));
   if(ok){why=PTV_GE_OK;break;}
   last_failure=stage;if(!reused&&stage==1){prior=r;expected=&prior;}continue;
  }
  why=ptv_ge_prepare_writes(&recognition_plan.permit,&ge_rec_plan,fw,&v,&ge_j.base,&s,dest,&w);
  if(why!=PTV_GE_OK){
   stage=8;last_failure=stage;blank_policy_fail++;
   if(why==PTV_GE_BAD_ABI||why==PTV_GE_BAD_SCOPE||why==PTV_GE_BAD_RESOURCE||
      !s.hooks_ours||!s.held||width!=480||window!=ge_j.base.window)break;
   continue;
  }
  ok=ge_rec_commit_geometry(1,&r,&w);
  stage=geometry_stage;
  if(ok)break;
  last_failure=stage;if(!reused&&stage==1){prior=r;expected=&prior;}
  /* A fresh owned sample determines which write is still missing. */
 }
 uint32_t ev[]={ok,tries,stage,last_failure,why,now()-start,width,window};
 line("GE_WIDEN_RESULT ok tries stage lastFailure gate us width window",ev,N(ev));
 return ok;
}
static int ge_rec_restore_display(void){
 if(!recovering)return 1;
 if(!ge_j.active||!ge_rec_abi()){held=0;return 0;}
 /* Never restore while a list still references the output. */
 if(job>=0&&!settle_job()){held=0;return 0;}
 Row prior;int retry_expected=0;
 for(unsigned i=0;i<9;i++){
  Row r;int queued_only=0;
  int reused=recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&retry_expected&&
    ge_rec_reanchor_candidate(&prior,&r,0);
  retry_expected=0;
  if(!reused){
   int got=ge_rec_blank_sample_impl(&r,0,recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED);
   if(got!=1&&held&&!leave&&!modified&&running&&!ge_j.restore_sent&&
      !ge_j.width_attempted&&!ge_j.window_attempted&&
      recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&ge_rec_abi()&&ge_hook_owns_pair()){
    sample_recognized(&r);
    PtvGeView q=ge_view(&r);
    PtvGeRecoveryState qs=ge_rec_recovery_state(1);
    if(ptv_gr_queue_return(&recognition_plan.permit,&ge_rec_plan,fw,&ge_j,&q,&qs)){
     queued_only=1;got=1;
    }else got=2;
   }
   if(got!=1){
    if(got==2){
     PtvGeView late=ge_view(&r);
     /* Read-only release evidence does not require a blank, just two
      * complete real observations on distinct frames. The actual EDRAM
      * release still checks a NEW pair after hooks and jobs retire. */
     if(!calls&&job<0&&(uint32_t)sceDisplayGetVcount()==r.v1&&
        ptv_gr_detach_sample(&ge_j,&late,1)){
      held=shadow=modified=recovering=0;restores++;
      if(ge_j.external_seen)menu_seen=1;
      return 1;
     }
     if(ptv_gr_owned(&ge_j,&late)){prior=r;retry_expected=1;}
    }
    if(ge_j.abi_lost)break;
    continue;
   }
  }
  PtvGeRecoveryState s=ge_rec_recovery_state(1);PtvGeView v=ge_view(&r);
  s.vblank=sceDisplayIsVblank()==1&&(uint32_t)sceDisplayGetVcount()==r.v1;
  unsigned action;
  if(queued_only){
   if(!ptv_gr_queue_return(&recognition_plan.permit,&ge_rec_plan,fw,&ge_j,&v,&s))continue;
   action=PTV_GR_RESTORE;
  }else if(reused){
   /* Never let a provisional row record detach or handoff evidence. */
   PtvGeJournal shadow_j=ge_j;
   action=ptv_gr_action(&recognition_plan.permit,&ge_rec_plan,fw,&shadow_j,&v,&s);
   if(action!=PTV_GR_NARROW&&action!=PTV_GR_RESTORE)continue;
  }else action=ptv_gr_action(&recognition_plan.permit,&ge_rec_plan,fw,&ge_j,&v,&s);
  if(action==PTV_GR_DETACHED){
   held=shadow=modified=recovering=0;restores++;
   if(ge_j.external_seen)menu_seen=1;
   return 1;
  }
  if(action==PTV_GR_NARROW){
   PtvGeWrites w;
   if(ptv_gr_restore_writes(&recognition_plan.permit,&ge_rec_plan,fw,&ge_j,&v,&s,&w)){
    int ok=ge_rec_commit_geometry(0,&r,&w);
    if(!ok&&!reused&&geometry_stage==1){prior=r;retry_expected=1;}
   }
   continue;
  }
  if(action==PTV_GR_RESTORE||action==PTV_GR_REPAIR){
   unsigned key=sceKernelCpuSuspendIntr();
   int same=(!queued_only||(running&&!leave&&!modified&&job<0))&&
    ge_rec_fence_impl(&r,v.dma_width,v.window,queued_only?GE_FENCE_READ_ONLY:GE_FENCE_BLANK)&&!calls&&
    (action==PTV_GR_RESTORE?(held&&latest==s.request&&latest_fmt==s.fmt&&request_off==s.blank):
     (!held&&shadow&&running&&ext_count==s.seq&&ext_p==s.request&&ext_fmt==s.fmt&&
      ext_rc==0&&ext_bw==512&&ext_sync<=1&&now()-ext_stamp<120000u&&!request_off));
   if(same){
    if(action==PTV_GR_RESTORE){
     if(ge_j.restore_sent)restore_retried++;
     ge_j.restore_sent=1;ge_j.restore_tries++;ge_j.restore_last_v=v.v1;
     restore_attempts++;
    }
    else{ge_j.repair_sent=1;ge_j.repair_seq=s.seq;ge_j.repair_stamp=now();ge_j.stale_count=0;repair_calls++;}
    ge_recovery_show_allowed=1;
   }
   sceKernelCpuResumeIntr(key);
   if(!same&&!reused&&action==PTV_GR_RESTORE&&recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED){prior=r;retry_expected=1;}
   if(same){
    if(queued_only)ge_sync_returns++;
    last_restore=s.blank?show(0,0,0):show(s.request,512,s.fmt);
    ge_recovery_show_allowed=0;
    if((int)last_restore<0)restore_errors++;
    if(action==PTV_GR_RESTORE)ge_j.restore_failed=(int)last_restore<0;
    /* A rejected native setter is not proof of detachment. Retry on a
     * new strictly owned narrow sample; keep the request ledger intact.
     * After the bounded retry, pass through future game calls normally. */
    if(action!=PTV_GR_RESTORE||!ptv_gr_retry_restore(&ge_j,&recognition_plan.permit)){
     if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&action==PTV_GR_RESTORE){
      shadow=1;
      if(ge_j.restore_failed)restore_retry_exhausted++;
     }
     held=0;
    }
   }
   continue;
  }
  /* Current external ownership or an ambiguous transition: pass through
   * rather than trapping game submissions. Retain buffers until confirmed. */
  int driver=recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED;
  if(driver&&held&&!ge_j.external_seen&&ptv_gr_owned_pair(&ge_j,&v)&&!ptv_gr_owned(&ge_j,&v)){
   restore_pair_waits++;continue;
  }
  if(!ptv_gr_owned(&ge_j,&v)||ge_j.external_seen||
     (ge_j.restore_sent&&!ptv_gr_retry_restore(&ge_j,&recognition_plan.permit))){
   if(ge_j.external_seen||(driver&&ge_j.restore_sent))shadow=1;
   held=0;
  }
 }
 if(held&&recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&ge_j.submitted)shadow=1;
 held=0;delayed++;return 0;
}
static int ge_rec_external_wait(Row *r){
 while(active_run()&&ge_j.active&&!ge_j.abi_lost&&recovering){
  if(ge_rec_restore_display()){sample_recognized(r);home_returns++;if(ge_j.repair_sent)repair_verified++;return 1;}
  sceKernelDelayThread(50000u);sample_recognized(r);
  if(!r->rec_coherent||r->mode!=initial_row.mode||r->bank!=initial_row.bank)break;
 }
 return 0;
}
