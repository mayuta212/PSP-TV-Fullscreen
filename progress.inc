/* Lower priority I/O, no accesses to GE storage, 20 rotating slots.
 * Keep the previous record available even if a write is interrupted. */
static volatile int writer_on;
static int writer_id=-1;
static unsigned writer_errors;
static int progress_save(unsigned generation,unsigned epoch){
 char path[128],text[1408];
 unsigned slot=(generation-1u)%20u;
 char name[]="status00.txt";
 name[6]=(char)('0'+slot/10);name[7]=(char)('0'+slot%10);
 if(!join(path,sizeof(path),dir,name))return 0;
 unsigned key=sceKernelCpuSuspendIntr();
 uint32_t v[]={generation,epoch,now(),held,sharp,entries,restores,confirms,filters[1].visible,
 requested==NEAREST?0:filters[0].visible,0,drop_reused,serial,wraps,matches,missing,salvaged,
 state4_jobs,state4_queries,state4_recovered,state4_pending,stats.lastStatus,
 lost,home_waits,home_returns,fast_loads,writer_errors,flips,stats.skipped,stats.late,stats.timed,
 (unsigned)(stats.sum>>32),(unsigned)stats.sum,stats.max,stats.hist[4]+stats.hist[5],
 stats.hist[5],stats.queued,stats.overlap,
 requested,requested==NEAREST?filters[0].visible:0,
 gap_n,(unsigned)(gap_sum>>32),(unsigned)gap_sum,gap_max,gaps[4]+gaps[5],gaps[5],
 show_n,(unsigned)(show_sum>>32),(unsigned)show_sum,show_max,show38,show55,
 (unsigned)(elapsed_sum>>32),(unsigned)elapsed_sum,elapsed_max,missed,fast_ok,fast_early,proof_us,rearm_us,over_reuse,over_slow,(unsigned)(queued_us>>32),(unsigned)queued_us,first_request,without_submit,external_timeouts,passive,load_resets,hard_errors,seen_formats,ram_shown,shadow_reads,ext_count,gap_bridges,repair_calls,repair_verified,ext_bad_shape,ext_failed};
 sceKernelCpuResumeIntr(key);
 const char *header="EXP21_FIX6 HEX seq epoch us held sharp entries restores confirms hSharpFrames linearFrames fallback reused tags wraps matched missing recovered pauseJobs pausePolls settled pending lastStatus lost home returns loads errors requests skipped late timed geSumHi geSumLo geMax geOver16 geOver33 queued overlap cfg nearestFrames reqN reqHi reqLo reqMax req38 req55 showN showHi showLo showMax show38 show55 delayHi delayLo delayMax missed fastOk early proofUs rearmUs overReuse overSlow queueSumHi queueSumLo firstRequestUs releaseNoSubmit externalTimeouts passive loadResets hardErrors fmtMask ramShown shadowReads externalCalls bridges repairs verifiedRepairs unsupported failedRC\n";
 unsigned n=strlen(header);
 if(n+9*N(v)+1>sizeof(text))return 0;
 memcpy(text,header,n);
 for(unsigned i=0;i<N(v);i++){hex8(text+n,v[i]);n+=8;text[n++]=' ';}
 text[n-1]='\n';
 int fd=sceIoOpen(path,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0666);
 if(fd<0)return 0;
 int ret=write_all(fd,text,n);
 return sceIoClose(fd)>=0&&ret==0;
}
static int progress_thread(SceSize args,void *argp){
 (void)args;(void)argp;
 unsigned seq=0,epoch=0,last=now(),saved=last;
 while(writer_on&&running){
  sceKernelDelayThread(200000);
  unsigned tick=now();
  if(tick<last)epoch++;
  last=tick;
  if(writer_on&&running&&tick-saved>=(seq?30000000u:5000000u)){
   saved=tick;
   if(!progress_save(++seq,epoch)&&++writer_errors>=3)break;
  }
 }
 return 0;
}
static void start_writer(void){
 if(logfd<0||writer_id>=0)return;
 writer_id=sceKernelCreateThread("TV21Log",progress_thread,0x38,0x2000,0,0);
 if(writer_id<0){writer_errors++;return;}
 writer_on=1;
 if(sceKernelStartThread(writer_id,0,0)<0){
  writer_on=0;writer_errors++;sceKernelDeleteThread(writer_id);writer_id=-1;
 }
}
static int stop_writer(void){
 writer_on=0;
 if(writer_id<0)return 1;
 unsigned timeout=500000;
 if(sceKernelWaitThreadEnd(writer_id,&timeout)<0||sceKernelDeleteThread(writer_id)<0)return 0;
 writer_id=-1;return 1;
}
