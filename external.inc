/* Firmware takes precedence. An API getter alone cannot indicate exit.
 * Repair only a return to the exact stale plugin output on native geometry.
 * No DMA writes, no GE submission, no wall-clock-only exit decision. */
static int stale_output(const Row *r){
 unsigned a=PHYS(r->dma[0]);
 return model==3&&bank==2&&shadow&&running&&!held&&recovering&&!modified&&job<0&&
  size_ge()==HIGH&&r->mode==initial_row.mode&&r->w==480&&r->h==272&&
  !r->legacy&&same_timing(r)&&r->reg[0]==3&&r->reg[1]==game_window&&!r->scaler[0]&&
  !r->fr&&!r->pr&&output(a)&&PHYS(r->fb)==a&&PHYS(r->pending)==a&&
  r->stride==768&&r->pstride==768&&!r->fmt&&!r->pfmt&&
  r->dma[3]==768&&r->dma[1]==raw565&&r->dma[2]==480&&narrow();
}
static void ext_snapshot(const char *label,const Row *r){
 ext_log();
 uint32_t v[]={now(),r->v1,r->fb,r->pending,r->dma[0],r->dma[1],r->dma[2],
               r->dma[3],r->reg[1],r->fmt,r->pfmt,r->stride,r->pstride};
 line(label,v,N(v));
 if(logfd>=0)checkpoint();
}
static int external_wait(Row *r){
 unsigned start_wait=now(),old=passes,report=0,stable=0,last=0,base=0;
 unsigned attempted=0,repair_at=0,repair_seq=0,restored=0,first=0,changes=0,last_dma=PHYS(r->dma[0]);
 unsigned saw_external=menu_seen||(r->v0==r->v1&&(r->mask&8)&&r->dma[3]==512&&last_dma&&!upper(last_dma));
 handoff_log("EXTERNAL_BEGIN",r);
 while(active_run()){
  unsigned elapsed=now()-start_wait;
  sceKernelDelayThread(stable||elapsed<2000000u?16000u:50000u);
  sample(r);
  if(!running||r->mr||r->mode!=initial_row.mode||r->w!=480||r->h!=272||size_ge()!=HIGH)break;
  if(r->v0==r->v1&&(r->mask&8)&&last_dma!=PHYS(r->dma[0])&&changes<3&&!screen_clear(r)){
   last_dma=PHYS(r->dma[0]);changes++;stable=0;
   ext_snapshot("EXTERNAL_DMA_CHANGE",r);continue;
  }
  if(report<4&&elapsed>=(report==0?250000u:report==1?1500000u:report==2?5000000u:15000000u)){
   report++;
   if(report==4)external_timeouts++;
   ext_snapshot(report==4?"EXTERNAL_STILL_WAITING":"EXTERNAL_SAMPLE",r);
   continue;
  }
  if(screen_clear(r)&&narrow()){
   if(restore_display()){
    restored=1;home_returns++;
    if(passes==old)without_submit++;
    if(attempted&&eligible(r)&&same_tv(r))repair_verified++;
    break;
   }
   stable=0;continue;
  }
  if(r->v0==r->v1&&(r->mask&8)&&r->dma[3]==512&&r->dma[0]&&!upper(r->dma[0])&&narrow())
   saw_external=1;
  if(!saw_external||(attempted&&(now()-repair_at<500000u||ext_count==repair_seq))||!stale_output(r)){stable=0;continue;}
  if(!stable||base!=PHYS(r->dma[0])){
   base=PHYS(r->dma[0]);last=r->v1;stable=1;first=now();
   ext_snapshot("STALE_BEGIN",r);continue;
  }
  if(last==r->v1)continue;
  last=r->v1;
  if(++stable<8||now()-first<110000u||!ext_count||now()-ext_stamp>=120000u||
     ext_bw!=512||ext_sync>1||!game_addr(ext_p,ext_fmt)||!edge())continue;
  sample(r);
  if(!stale_output(r)||PHYS(r->dma[0])!=base){stable=0;continue;}
  unsigned key=sceKernelCpuSuspendIntr();
  unsigned a=ext_p,f=ext_fmt,seq=ext_count;
  int ok=!calls&&passes!=old&&now()-ext_stamp<120000u&&ext_bw==512&&
         ext_sync<=1&&game_addr(a,f)&&!request_off&&running;
  sceKernelCpuResumeIntr(key);
  if(!ok||seq!=ext_count||calls||!running||!narrow()||PHYS(MM(dmac[0]))!=base||
     MM(dmac[3])!=768||sceDisplayIsVblank()!=1)continue;
  attempted=1;repair_at=now();repair_seq=seq;unsigned samples=stable;stable=0;repair_calls++;
  int rc=show(a,512,f);
  uint32_t v[]={now(),a,f,seq,samples,(unsigned)rc};
  line("NATIVE_REPAIR us addr fmt seq samples rc",v,N(v));
  ext_snapshot("REPAIR_BEFORE_SCAN",r);
 }
 uint32_t data[]={start_wait,now(),passes-old,restored};
 ext_log();line("EXTERNAL start stop native restored",data,4);
 handoff_log(restored?"EXTERNAL_RELEASED":"EXTERNAL_DEFERRED",r);
 return restored;
}
