/* Validate RGB565 before direct VRAM streaming. */
#ifndef HOST_TEST
#include <pspge.h>
#include <pspsdk.h>
#include <systemctrl.h>
#define CACHED(p) ((void *)(uintptr_t)PHYS(p))
#define UNC(p) ((void *)(uintptr_t)(PHYS(p)|0x40000000u))
#endif
#include "api_resolver.h"
#ifdef HOST_TEST
static uintptr_t ptv_fw_query(unsigned family,unsigned provider,uint32_t nid,
                              const char *module,const char *library);
#else
static uintptr_t ptv_fw_query(unsigned family,unsigned provider,uint32_t nid,
                              const char *module,const char *library){
 /* ARK SDK declares mutable char*. Supply bounded copies rather than
  * discarding const or giving the resolver a mutable string literal. */
 char mod[32],lib[32];
 unsigned mn=(unsigned)strlen(module),ln=(unsigned)strlen(library);
 (void)family;(void)provider;
 if(mn>=sizeof(mod)||ln>=sizeof(lib))return 0;
 memcpy(mod,module,mn+1);memcpy(lib,library,ln+1);
 return (uintptr_t)sctrlHENFindFunction(mod,lib,nid);
}
#endif
#include "abi_binding.inc"
static PtvApiResult api_find(PtvRole role,int evidence){
 return ptv_api_find(role,ptv_fw_query,evidence);
}
#ifndef HOST_TEST
#include "tv_aspect.h"
static int ge_aspect(void){return ptv_read_tv_aspect();}

#else
static int ge_aspect(void);
#endif
static unsigned top_y,out_h,left_x,out_w;
typedef struct { unsigned u,v; short x,y,z,pad; } Vtx;
static Vtx *g_vtx;
static unsigned *g_list;
static int g_list_fb_idx,g_list_tex_idx,g_finish_idx;
#include "ge_list.inc"
#define TEXOFF 0x800u
#define ALLOC (0x3e00u+64u)
#define ALIAS_OFF 0x1f0000u
#include "sharp.inc"
typedef char LayoutCheck[(sizeof(Vtx)==16 && VTXOFF+LINEAR_VERTICES*sizeof(Vtx)<=TEXOFF && TEXOFF+1024<=0x1000 && sizeof(PspGeContext)<=0x1000 && 2*OUT_BYTES<=ALIAS_OFF)?1:-1];
static unsigned (*size_ge)(void);
static int (*resize_ge)(int),(*poll_list)(int,int),(*idle_ge)(int);
static int (*enqueue_ge)(const void*,void*,int,PspGeListArgs*);
static int block=-1,job=-1,expanded;
static PspGeListArgs args_ge;
static int resolve(void){
 if(recognition_enabled&&recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED){
  size_ge=(unsigned(*)(void))driver_ge_fn(PTV_GE_SIZE);
  resize_ge=(int(*)(int))driver_ge_fn(PTV_GE_RESIZE);
  poll_list=(int(*)(int,int))driver_ge_fn(PTV_GE_LIST_SYNC);
  idle_ge=(int(*)(int))driver_ge_fn(PTV_GE_DRAW_SYNC);
  enqueue_ge=(int(*)(const void*,void*,int,PspGeListArgs*))driver_ge_fn(PTV_GE_ENQUEUE);
  return size_ge&&resize_ge&&poll_list&&idle_ge&&enqueue_ge;
 }
 if(recognition_enabled){
  memset(&bound_display,0,sizeof(bound_display));memset(&bound_cb,0,sizeof(bound_cb));
  if(!bind_runtime(PTV_F_GE,PTV_ABI_GE,&bound_ge)||
     !current_runtime(&bound_ge,PTV_ABI_GE)||
     !bind_runtime(PTV_F_DISPLAY,PTV_ABI_DISPLAY,&bound_display))return 0;
  size_ge=(unsigned(*)(void))bound_ge.slot[PTV_GE_SIZE].address;
  resize_ge=(int(*)(int))bound_ge.slot[PTV_GE_RESIZE].address;
  poll_list=(int(*)(int,int))bound_ge.slot[PTV_GE_LIST_SYNC].address;
  idle_ge=(int(*)(int))bound_ge.slot[PTV_GE_DRAW_SYNC].address;
  enqueue_ge=(int(*)(const void*,void*,int,PspGeListArgs*))bound_ge.slot[PTV_GE_ENQUEUE].address;
  return 1;
 }
 size_ge=(unsigned(*)(void))api_find(PTV_GE_SIZE,0).address;
 resize_ge=(int(*)(int))api_find(PTV_GE_RESIZE,0).address;
 poll_list=(int(*)(int,int))api_find(PTV_GE_LIST_SYNC,0).address;
 idle_ge=(int(*)(int))api_find(PTV_GE_DRAW_SYNC,0).address;
 enqueue_ge=(int(*)(const void*,void*,int,PspGeListArgs*))api_find(PTV_GE_ENQUEUE,0).address;
 return size_ge&&resize_ge&&poll_list&&idle_ge&&enqueue_ge;
}
/* Revalidate on operation boundaries, not on every streaming frame.
 * A disappeared/replaced provider is latched; never rebind a live owner. */
static int ge_rec_abi(void){
 if(!recognition_enabled)return 1;
 if(ge_j.abi_lost)return 0;
 if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED){
  if(driver_ge_abi_current())return 1;
  if(ge_j.active)ge_j.abi_lost=1;
  return 0;
 }
 if(!current_runtime(&bound_ge,PTV_ABI_GE)||!current_runtime(&bound_display,PTV_ABI_DISPLAY)||
    (bound_cb.roles&&!current_runtime(&bound_cb,PTV_ABI_CALLBACK))){
  if(ge_j.active)ge_j.abi_lost=1;
  return 0;
 }
 return 1;
}
/* State 4 can mean paused. Never free or reuse list memory on 4. */
static unsigned state4_queries,state4_jobs,state4_recovered,state4_pending,state4_last,state4_first;
static int terminal(int status){
 if(status==4){state4_queries++;return 0;}
 return status==PSP_GE_LIST_DONE ||
 (status==(int)0x80000100 && idle_ge(1)==PSP_GE_LIST_DONE);
}
static int settle_job(void){
 if(job<0)return 1;
 if(recognition_enabled&&!ge_rec_abi())return 0;
 if(!terminal(poll_list(job,1)))return 0;
 job=-1;return 1;
}
/* One in-flight list. The interrupt only acknowledges its FINISH token.
 * FINISH may precede context restoration. Never recycle on this alone. */
static volatile unsigned ack;
static unsigned tag,wraps,serial,matches,salvaged,missing;
static int cbid=-1;
static int (*unset_cb)(int);
static void finish_ack(int value,void *arg){
 (void)arg;ack=(unsigned)value&65535u;
}
static PspGeCallbackData cbdata={0,0,finish_ack,0};
static void start_cb(void){
 int (*set)(PspGeCallbackData*)=0;
 unset_cb=0;
 if(recognition_enabled&&recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED){
  set=(int(*)(PspGeCallbackData*))driver_ge_fn(PTV_GE_CALLBACK_SET);
  unset_cb=(int(*)(int))driver_ge_fn(PTV_GE_CALLBACK_UNSET);
 }else if(recognition_enabled){
  if(bind_runtime(PTV_F_GE,PTV_ABI_CALLBACK,&bound_cb)&&
     ptv_abi_module_same(&bound_cb.slot[PTV_GE_CALLBACK_SET].module,&bound_ge.slot[PTV_GE_SIZE].module)&&
     current_runtime(&bound_cb,PTV_ABI_CALLBACK)){
   set=(int(*)(PspGeCallbackData*))bound_cb.slot[PTV_GE_CALLBACK_SET].address;
   unset_cb=(int(*)(int))bound_cb.slot[PTV_GE_CALLBACK_UNSET].address;
  }
 }else{
  set=(int(*)(PspGeCallbackData*))api_find(PTV_GE_CALLBACK_SET,0).address;
  unset_cb=(int(*)(int))api_find(PTV_GE_CALLBACK_UNSET,0).address;
 }
 int rc=-1;
 if(set&&unset_cb){
  unsigned k=pspSdkSetK1(0);
  rc=set(&cbdata);
  pspSdkSetK1(k);
  if(rc>=0)cbid=rc;
 }
 if(recognition_enabled&&cbid<0)memset(&bound_cb,0,sizeof(bound_cb));
 uint32_t info[]={!!set,!!unset_cb,rc};line("CALLBACK set unset result",info,3);
}
static int stop_cb(void){
 if(cbid<0)return 1;
 if(recognition_enabled&&!ge_rec_abi())return 0;
 unsigned k=pspSdkSetK1(0);
 int rc=unset_cb(cbid);
 pspSdkSetK1(k);
 if(rc<0)return 0;
 cbid=-1;if(recognition_enabled)memset(&bound_cb,0,sizeof(bound_cb));return 1;
}
#include "present.inc"
/* Experimental boards: retain every resource until its owner is retired.
 * Diagnostic I/O failure must never prevent cleanup. Rate-limit by stage. */
static unsigned cleanup_stage;
static int cleanup_pending(unsigned stage){
 if(ge_audit_required()&&stage!=cleanup_stage){
  cleanup_stage=stage;
  if(!held){uint32_t a[]={stage,now(),(unsigned)job,(unsigned)block,expanded,hooked,calls};
   line("GE_CLEANUP_WAIT stage us job block expanded hooked calls",a,N(a));}
 }
 return 0;
}
/* No display was ever claimed in this preparation. A pair of fresh
 * lower-memory observations, rather than a VBlank geometry commit, is
 * sufficient for returning the acquired GE capacity. */
static int ge_unclaimed_view(const PtvGeView *v){
 return ptv_gr_detached(&ge_j,v)||ptv_gr_unclaimed_detached(&ge_j,v);
}
static int ge_unclaimed_shrink(void){
 if(!ge_rec_abi()||idle_ge(1)!=PSP_GE_LIST_DONE)return cleanup_pending(7);
 Row r;sample_recognized(&r);PtvGeView v=ge_view(&r);
 if(!ge_unclaimed_view(&v))return cleanup_pending(7);
 unsigned frame=r.v1;
 sceKernelDelayThread(18000);
 if(!ge_rec_abi()||idle_ge(1)!=PSP_GE_LIST_DONE)return cleanup_pending(7);
 unsigned sz=size_ge();
 sample_recognized(&r);v=ge_view(&r);
 if(frame==r.v1||!ge_unclaimed_view(&v)||!ge_rec_dma_fence(&r,1))return cleanup_pending(7);
 if(sz!=LOW){
  if(sz!=HIGH||!ptv_ge_contract(&recognition_plan.permit,&ge_rec_plan,fw,&ge_j.base))return cleanup_pending(8);
  int rc=resize_ge(LOW);
  if(!ge_rec_abi()||rc<0||size_ge()!=LOW)return cleanup_pending(8);
 }
 uint32_t a[]={r.fb,r.pending,r.dma[0],r.stride,r.pstride,r.dma[3],r.rec_dma_agrees};
 line("GE_UNCLAIMED_RETIRED fb pending dma stride pstride dmaStride agree",a,N(a));
 return 1;
}
/* Retain live resources on an uncertain display, queue, ABI or unpatch.
 * On a verified different TV mode only retire; never write old geometry. */
static int ge_rec_release(void){
 if(!ge_j.active){
  if(expanded||hooked||recovering||job>=0||cbid>=0||wake_id>=0||calls)return 0;
  if(block>=0){if(sceKernelFreePartitionMemory(block)<0)return 0;block=-1;}
  return 1;
 }
 if(!stop_writer())return cleanup_pending(1);
 if((ge_j.resize_attempted||job>=0||hooked||cbid>=0)&&!ge_rec_abi()){
  held=0;return cleanup_pending(10);
 }
 if(!settle_job())return cleanup_pending(3);
 if(!restore_display())return cleanup_pending(2);
 if(calls)return cleanup_pending(4);
 if(hooked){detach();if(hooked)return cleanup_pending(4);}
 if(!stop_cb())return cleanup_pending(5);
 if(wake_id>=0){
  if(sceKernelDeleteSema(wake_id)<0)return cleanup_pending(6);
  wake_id=-1;
 }
 if(ge_j.resize_attempted){
  if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED&&!ge_j.submitted&&
     !ge_j.width_attempted&&!ge_j.window_attempted&&!ge_j.restore_sent&&!held&&!recovering&&!hooked&&!calls&&job<0){
   if(!ge_unclaimed_shrink())return 0;
  }else{
   /* Fresh pair after hook/queue/callback retirement, not the two samples
    * from the preceding restore. A mode without DMA evidence stays pinned. */
   ge_j.detached_count=0;
   Row r;PtvGeView v;
   for(unsigned i=0;i<2;i++){
    if(!edge())return cleanup_pending(7);
    sample_recognized(&r);v=ge_view(&r);
    if(!ptv_gr_detached(&ge_j,&v))return cleanup_pending(7);
    ptv_gr_detach_sample(&ge_j,&v,1);
   }
   if(ge_j.detached_count<2||!ge_rec_abi()||idle_ge(1)!=PSP_GE_LIST_DONE)return cleanup_pending(7);
   unsigned sz=size_ge();sample_recognized(&r);v=ge_view(&r);
   if(!ptv_gr_detached(&ge_j,&v)||(uint32_t)sceDisplayGetVcount()!=r.v1)return cleanup_pending(7);
   if(sz!=LOW){
    if(sz!=HIGH||!ptv_ge_contract(&recognition_plan.permit,&ge_rec_plan,fw,&ge_j.base))return cleanup_pending(8);
    int rc=resize_ge(LOW);
    if(!ge_rec_abi()||rc<0||size_ge()!=LOW)return cleanup_pending(8);
   }
  }
  expanded=0;ge_j.resize_attempted=ge_j.resize_confirmed=0;
 }
 if(block>=0){
  if(sceKernelFreePartitionMemory(block)<0)return cleanup_pending(9);
  block=-1;
 }
 memset(&ge_j,0,sizeof(ge_j));cleanup_stage=0;
 out("GE_RECOGNIZED_RETIRED\n");return 1;
}
static int release_probe(void){
 if(recognition_enabled)return ge_rec_release();
 int strict=ge_audit_required();
 if(strict&&!stop_writer())return cleanup_pending(1);
 if(!restore_display())return cleanup_pending(2);
 if(hooked)detach();
 if(!settle_job())return cleanup_pending(3);
 if(calls)return cleanup_pending(4);
 if(!stop_cb())return cleanup_pending(5);
 if(wake_id>=0){
  if(sceKernelDeleteSema(wake_id)<0)return cleanup_pending(6);
  wake_id=-1;
 }
 if(expanded){
  Row r;sample(&r);
  if(!screen_clear(&r)||idle_ge(1)!=PSP_GE_LIST_DONE)return cleanup_pending(7);
  unsigned s=size_ge();
  if(strict&&s==HIGH){
   /* Recheck after GE queries: the scanout may have changed meanwhile. */
   sample(&r);
   if(!screen_clear(&r))return cleanup_pending(7);
  }
  if(s!=LOW && (s!=HIGH || resize_ge(LOW)<0 || size_ge()!=LOW))return cleanup_pending(8);
  expanded=0;
 }
 if(block>=0){
  if(sceKernelFreePartitionMemory(block)<0)return cleanup_pending(9);
  block=-1;
 }
 if(strict&&cleanup_stage){cleanup_stage=0;out("GE_CLEANUP_RECOVERED\n");}
 return 1;
}
/* Do not infer retirement merely from a returned probe(). */
static int probe_retired(void){
 return (!recognition_enabled||!ge_j.active)&&!held&&!recovering&&!expanded&&!hooked&&!calls&&!shadow&&block<0&&job<0&&
        wake_id<0&&cbid<0&&writer_id<0;
}
static int current_ok(const Row *before){
 Row r;sample(&r);
 if(recognition_enabled&&recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED){
  PtvGeView a=ge_view(&r),b=ge_view(before);
  return running&&ge_rec_candidate(&r)&&ptv_ge_same_profile(&a,&b);
 }
 return running && (recognition_enabled||model!=4||r.mode==0x2d2) && eligible(&r) && !changed(before,&r);
}
enum {GE_ALIAS_VERDICT_NONE,GE_ALIAS_VERDICT_MIRROR=3,GE_ALIAS_VERDICT_RESTORE=4};
static unsigned ge_alias_verdict;
static int distinct_upper(void){
 if(recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED){
  unsigned start=now(),count=0,last=1;
  uint32_t lo_addr=0,hi_addr=0;
  /* No edge wait here: full module/API sampling can outlast VBlank.
   * The tested lower word is in source pitch padding, not visible pixels.
   * No scanout register or ownership change occurs in this phase. */
  while(running&&count<32&&now()-start<250000u){
   Row r;count++;
   if(!ge_rec_phase(PTV_GPH_ALIAS,0,&r)){last=1;break;}
   PtvGeView v=ge_view(&r);
   if(!ptv_dg_alias_pair(&v,&lo_addr,&hi_addr)){last=2;break;}
   unsigned k=sceKernelCpuSuspendIntr();int separate=0,measured=0,restored=1;
   if(ge_rec_source_fence(&r)){
    volatile const unsigned *lo=UNC(lo_addr);volatile unsigned *hi=UNC(hi_addr);
    unsigned lower=*lo,save=*hi;measured=1;
    /* Prefer a read-only proof. If equal, only the upper pad partner is
     * marked; it is immediately restored and both words rechecked. */
    if(lower!=save)separate=1;
    else{
     unsigned mark=lower^0x5a39ca17u;*hi=mark;
#ifndef HOST_TEST
     __asm__ volatile("sync" ::: "memory");
#endif
     separate=*hi==mark&&*lo==lower;*hi=save;
#ifndef HOST_TEST
     __asm__ volatile("sync" ::: "memory");
#endif
     restored=*hi==save&&*lo==lower;
    }
   }
   sceKernelCpuResumeIntr(k);
   if(measured){
    uint32_t d[]={lo_addr,hi_addr,(uint32_t)(separate&&restored)};
    line("GE_ALIAS_PADDING lower upper distinct",d,N(d));
    ge_alias_verdict=restored?(separate?GE_ALIAS_VERDICT_NONE:GE_ALIAS_VERDICT_MIRROR):GE_ALIAS_VERDICT_RESTORE;
    uint32_t q[]={count,ge_alias_verdict,now()-start};
    line("GE_ALIAS_RESULT attempts result elapsed_us",q,N(q));
    return separate&&restored;
   }
   last=5; /* fence raced: no VRAM access occurred; try fresh sample */
   sceKernelDelayThread(2000);
  }
  uint32_t q[]={count,last,now()-start};line("GE_ALIAS_RESULT attempts result elapsed_us",q,N(q));
  return 0;
 }


 volatile unsigned *hi=UNC(OUT0+ALIAS_OFF);
 volatile const unsigned *lo=UNC(0x04000000u+ALIAS_OFF);
 unsigned lower=*lo,save=*hi,mark=lower^0x5a39ca17u;
 *hi=mark;
 int separate=*hi==mark && *lo==lower;
 *hi=save;
 int restored=*hi==save&&*lo==lower;
 if(recognition_enabled)ge_alias_verdict=restored?(separate?GE_ALIAS_VERDICT_NONE:GE_ALIAS_VERDICT_MIRROR):GE_ALIAS_VERDICT_RESTORE;
 return separate&&restored;
}
static int verify_output(unsigned addr){
 volatile const uint16_t *dst=UNC(addr);
 unsigned mixed=0,bad=0;
 for(unsigned y=top_y;y<top_y+32;y++){
  for(unsigned x=0;x<32;x++){
   unsigned v=dst[y*TV_STRIDE+left_x+x]&0xffffu;
   if(x<10&&v)bad++;
   if(x>=22&&v!=0xffffu)bad++;
   if(x>=10&&x<22&&v&&v!=0xffffu)mixed++;
  }
 }
 uint32_t a[]={mixed,bad};line("LINEAR mixed bad",a,2);
 out(mixed>=32&&!bad?"GE_LINEAR_PATTERN_OK\n":"GE_PATTERN_MISMATCH\n");
 return mixed>=32&&!bad;
}
static int clear_bars(unsigned addr){

 volatile uint16_t *dst=UNC(addr);
 for(unsigned j=0;j<top_y*TV_STRIDE;j++){
  dst[j]=0;dst[(top_y+out_h)*TV_STRIDE+j]=0;
 }
 /* Guard the pitch padding outside the visible 720 columns.
  * Full height has no black top/bottom bars to check. */
 for(unsigned y=top_y;y<top_y+out_h;y++){
  dst[y*TV_STRIDE+TV_W]=0;
  dst[(y+1)*TV_STRIDE-1]=0;
 }
 return !dst[TV_W]&&!dst[TV_H*TV_STRIDE-1];
}
/* Bracket the job completion using timestamps outside each nonblocking
 * query. No callbacks, no GE-wide waits and no file I/O inside this span. */

static int submit(const Row *before,unsigned trial,uintptr_t base){
 unsigned dest=trial<=2?OUT0:OUT1,pattern=trial&1u;
 int driver=recognition_enabled&&recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED;
 int busy=-1;
 Row fresh;
 if(driver){
  /* Build the invariant geometry first. Bind the texture to the actual
   * current source at dispatch, not the format of the admission row. */
  build_list(pattern);
  unsigned ok=0;
  for(unsigned retry=0;retry<3&&running;retry++){
   if(!ge_rec_phase(PTV_GPH_BUFFER,dest,&fresh))break;
   patch_list(pattern?PHYS(base+TEXOFF):PHYS(fresh.fb),pattern?16:512,pattern?3:fresh.fmt,dest);
   busy=idle_ge(1);
   if(busy==PSP_GE_LIST_DONE&&ge_rec_source_fence(&fresh)){ok=1;break;}
   sceKernelDelayThread(2000);
  }
  if(!ok){out("GE_BUFFER_SOURCE_NOT_READY\n");return 0;}
 }else{
  if(pattern){build_list(1);patch_list(PHYS(base+TEXOFF),16,3,dest);}
  else{
   Row r;sample(&r);
   if(!eligible(&r)||changed(before,&r)||job>=0)return 0;
   build_list(0);patch_list(PHYS(r.fb),512,r.fmt,dest);
  }
  if((recognition_enabled&&!ge_rec_phase(PTV_GPH_BUFFER,dest,0))||
     !current_ok(before)||size_ge()!=HIGH){out("GE_STATE_CHANGED\n");return 0;}
  busy=idle_ge(1);
 }
 unsigned k=pspSdkSetK1(0);
 uint32_t t=now();
 job=enqueue_ge(CACHED(g_list),0,-1,&args_ge);
 uint32_t queued=now()-t;
 pspSdkSetK1(k);
 int id=job,status=-1,first=-1;
 unsigned polls=0,gap=0,prev=0,maxgap=0,lo=0,hi=0;
 unsigned last_q=~0u,first_other=~0u;
 while(job>=0){
  if(recognition_enabled&&ge_j.abi_lost)break;
  unsigned a=now()-t;
  status=poll_list(job,1);
  hi=now()-t;
  if(!polls)first=status;
  polls++;gap=a-prev;if(gap>maxgap)maxgap=gap;prev=a;
  if(status==1)last_q=a;
  else if(status>=0&&first_other==~0u)first_other=hi;
  if(terminal(status)){job=-1;break;}
  if(status>0&&status<4)lo=a;
  if(hi>=250000u)break;
  sceKernelDelayThread(50);
 }
 uint32_t a[]={trial,busy,id,queued,first,status,polls};
 uint32_t b[]={trial,last_q,first_other,lo,hi,hi-lo,maxgap};
 if(driver){uint32_t src[]={trial,fresh.fb,fresh.fmt,fresh.v1};line("GE_PREBUFFER_SOURCE trial fb fmt vcount",src,N(src));}
 line("GE_SUBMIT trial pre id enqueue_us first final polls",a,N(a));
 line("GE_TIME trial lastQ firstNonQ lower upper span maxGap",b,N(b));
 if(id<0){out("GE_QUEUE_FAILED\n");return 0;}
 if(job>=0)out("GE_PENDING\n");
 else if(status==4)out("GE_PAUSED\n");
 else if(driver?(ge_rec_abi()&&size_ge()==HIGH):(size_ge()==HIGH&&current_ok(before))){

  out(status==0?"GE_DONE\n":"GE_IDLE_FALLBACK_NO_TIMING\n");
  return 1;
 }else out("SKIP_VERIFY_STATE_CHANGED\n");
 return 0;
}
/* 09g opt-in only: record prerequisites before any EDRAM mutation.
 * A successful query is evidence, not proof of register compatibility. */
static int ge09_stage(const char *tag){
 if(!ge_audit_required())return 1;
 if(!ge_trace_room(!held&&!recovering&&job<0&&!calls))return 0;
 out(tag);return ge_trace_flush()&&running;
}
static int ge09_preflight(const Row *before){
 uint32_t display[]={!!find_setter(),!!find_getter()};
 line("GE09_DISPLAY set get",display,N(display));
 uint32_t dma[]={before->mode,before->fb,before->pending,before->dma[0],before->dma[1],before->dma[2],before->dma[3]};
 line("GE09_DMA mode fb next addr fmt width stride",dma,N(dma));
 if(!display[0]||!display[1]){out("GE09_SKIP_DISPLAY_EXPORT\n");return 0;}
 if(!ge09_stage("GE09_PRE_QUERY_SIZE_IDLE\n")||!current_ok(before))return 0;
 uint32_t sizes[]={size_ge(),(uint32_t)idle_ge(1)};
 line("GE09_QUERY bytes idle_status",sizes,N(sizes));
 if(!ge09_stage("GE09_QUERY_COMPLETE\n"))return 0;
 if(sizes[0]!=LOW){out("GE09_SKIP_EDRAM_SIZE\n");return 0;}
 if(sizes[1]!=PSP_GE_LIST_DONE){
  if(recognition_plan.permit.proof!=PTV_PROOF_DRIVER_VERIFIED){out("GE09_SKIP_GE_BUSY\n");return 0;}
  out("GE_PREP_WAIT_IDLE\n"); /* acquire fresh idle evidence before resize */
 }
 return current_ok(before);
}
static void probe(const Row *before){
 if(recognition_enabled){
  if(!ge_rec_admit(before)||block>=0||job>=0||expanded||hooked||recovering||calls)return;
  bank=before->bank;game_window=before->reg[1];
 }
 if(!current_ok(before)){out("SKIP_EARLY_RECHECK\n");return;}
 if(ge_audit_required()&&before->bank==PTV_BANK_MODERN){
  uint32_t v[]={modern_ge_profile(before),before->scaler[7],before->scaler[8],ge_profile_optin};
  line("GE_PROFILE trial flags clock optin",v,N(v));
 }
 int aspect=ge_aspect();
 if((bank==1&&(recognition_enabled?aspect!=(before->reg[14]==360):aspect!=old_aspect))||(aspect!=0&&aspect!=1)){out("SKIP_ASPECT_UNKNOWN\n");return;}
 out_w=720;
 out_h=aspect?360:(requested==NEAREST?476:480);
 left_x=(TV_W-out_w)/2;top_y=(TV_H-out_h)/2;
 uint32_t rect[]={requested,left_x,top_y,out_w,out_h};
 line("VIEW filter x y width height",rect,N(rect));
 uint32_t frame[]={aspect,top_y,out_h,ALLOC};line("TV aspect top height alloc",frame,4);

 if(!resolve()){out("GE_EXPORT_MISSING\n");return;}
 if(recognition_enabled&&!ge_rec_abi())return;
 if(ge_audit_required()&&!ge09_preflight(before))return;
 uint32_t initial=size_ge();line("EDRAM_ORIGINAL",&initial,1);
 if(initial!=LOW){out("SKIP_EDRAM_ALREADY_IN_USE_OR_UNKNOWN\n");return;}
 block=sceKernelAllocPartitionMemory(2,"PSPTV16",PSP_SMEM_High,ALLOC,0);
 if(block<0){out("SKIP_ALLOCATION\n");return;}
 if(recognition_enabled){PtvGeView v=ge_view(before);if(!ptv_gr_begin(&ge_j,&v))goto done;}
 uintptr_t base=(uintptr_t)sceKernelGetBlockHeadAddr(block);
 if(!base){out("SKIP_NULL_BLOCK\n");goto done;}
 base=(base+63u)&~(uintptr_t)63;
 sceKernelDcacheWritebackInvalidateRange(CACHED(base),ALLOC-64u);
 g_list=UNC(base);g_vtx=UNC(base+VTXOFF);
 volatile unsigned *tex=UNC(base+TEXOFF);
 for(unsigned j=0;j<256;j++)tex[j]=(j%16<8)?0:0xffffffffu;

 memset(&args_ge,0,sizeof(args_ge));args_ge.size=sizeof(args_ge);
 args_ge.context=CACHED(base+0x1000);
 out("GE_PREPARED RGB565 480x272 output_stride768\n");
 if(!ge_trace_flush()&&ge_audit_required())goto done;
 if(recognition_plan.permit.proof!=PTV_PROOF_DRIVER_VERIFIED){
  uint32_t wait=now();
  while(running && idle_ge(1)!=PSP_GE_LIST_DONE && now()-wait<250000u)sceKernelDelayThread(500);
  if(!current_ok(before)||size_ge()!=LOW||idle_ge(1)!=PSP_GE_LIST_DONE){
   out("SKIP_CHANGED_OR_GE_BUSY\n");goto done;
  }
 }
 if(!ge09_stage("GE09_PRE_RESIZE\n"))goto done;
 /* The current recognized phase acquires fresh signal and idle evidence
  * after I/O. Do not terminate on an extra one-shot duplicate. */
 if(recognition_plan.permit.proof!=PTV_PROOF_DRIVER_VERIFIED&&ge_audit_required()&&
    (!current_ok(before)||size_ge()!=LOW||idle_ge(1)!=PSP_GE_LIST_DONE))goto done;
 if(recognition_enabled&&!ge_rec_phase(PTV_GPH_RESIZE,0,0))goto done;
 if(recognition_enabled){ge_j.resize_attempted=1;expanded=1;}
 int ret=resize_ge(HIGH);
 if(recognition_enabled&&!ge_rec_abi())goto done;
 unsigned actual=size_ge();
 if(recognition_enabled){ge_j.resize_confirmed=ret>=0&&actual==HIGH;expanded=1;}
 else expanded=actual!=LOW;
 uint32_t sizes[]={ret,actual};line("RESIZE ret bytes",sizes,2);
 if(ret<0 || actual!=HIGH){out("RESIZE_FAILED\n");goto done;}
 if(!ge09_stage("GE09_PRE_ALIAS_TEST\n"))goto done;
 if((recognition_plan.permit.proof!=PTV_PROOF_DRIVER_VERIFIED&&
     ((!current_ok(before)||idle_ge(1)!=PSP_GE_LIST_DONE)||
      (recognition_enabled&&!ge_rec_phase(PTV_GPH_ALIAS,0,0))))||
    !distinct_upper()){
  out("SKIP_ALIAS_OR_CHANGED\n");goto done;
 }
 if(recognition_enabled)ge_j.alias_proven=1;
 out("UPPER_DISTINCT\n");
 int driver=recognition_enabled&&recognition_plan.permit.proof==PTV_PROOF_DRIVER_VERIFIED;
 if(!driver&&(!current_ok(before)||size_ge()!=HIGH||idle_ge(1)!=PSP_GE_LIST_DONE)){
  out("SKIP_FINAL_RECHECK\n");goto done;
 }
 for(unsigned k=0;k<2;k++){
  unsigned addr=k?OUT1:OUT0;
  if(!ge09_stage(k?"GE09_PRE_BUFFER1\n":"GE09_PRE_BUFFER0\n"))goto done;
  if((recognition_enabled&&!ge_rec_phase(PTV_GPH_BUFFER,addr,0))||
     (!driver&&(!current_ok(before)||size_ge()!=HIGH))||!clear_bars(addr)){out("BARS_FAILED\n");goto done;}
  volatile uint16_t *dst=UNC(addr);
  for(unsigned y=top_y;y<top_y+32;y++)dst[y*TV_STRIDE+left_x]=0xf81f;
  if(!submit(before,2*k+1,base)||!verify_output(addr))goto done;
  if(!submit(before,2*k+2,base))goto done;
  unsigned bad=0;
  if(top_y)for(unsigned x=0;x<TV_W;x++){
   bad+=dst[(top_y-1)*TV_STRIDE+x]!=0;
   bad+=dst[(top_y+out_h)*TV_STRIDE+x]!=0;
  }
  for(unsigned y=top_y;y<top_y+out_h;y++){
   bad+=dst[y*TV_STRIDE+TV_W]!=0;
   bad+=dst[(y+1)*TV_STRIDE-1]!=0;
  }
  uint32_t test[]={addr,bad};line("BUFFER_CHECK addr edgeErrors",test,2);
  if(bad)goto done;
  if(recognition_enabled)ge_j.buffers|=1u<<k;
 }
 if(!driver&&(!current_ok(before)||size_ge()!=HIGH))goto done;
 if(!ge_trace_flush()&&ge_audit_required())goto done;
 if(!ge09_stage("GE09_PRE_PRESENT\n"))goto done;
 if(!driver&&ge_audit_required()&&(!current_ok(before)||size_ge()!=HIGH))goto done;
 wake_id=sceKernelCreateSema("TV16Wake",0,0,1,0);
 if(wake_id<0){out("SEMA_FAILED\n");goto done;}
 if(requested==HSHARP&&!build_sharp(base)){out("SHARP_LAYOUT_ERROR\n");goto done;}
 sharp=requested==HSHARP;
 uint32_t layout[]={0,1,sharp?finish_at+2:(unsigned)g_finish_idx+2,sharp?480u:requested==NEAREST?30u:LINEAR_VERTICES};
 line(sharp?"HSHARP scratchBytes passes words vertices":requested==NEAREST?"NEAREST scratchBytes passes words vertices":"BILINEAR scratchBytes passes words vertices",layout,4);
 if(recognition_enabled&&!ge_rec_phase(PTV_GPH_HOOK,0,0))goto done;
 start_cb();
 present(before);
 trace_final=1;
done:
 for(unsigned i=0;i<100;i++){
  if(release_probe()){out("CLEANUP_OK\n");break;}
  if(recovering)break;
  sceKernelDelayThread(1000);
 }
 if(expanded||block>=0||job>=0||wake_id>=0||cbid>=0||writer_id>=0||hooked||recovering||calls)out("CLEANUP_DEFERRED\n");
 if(!recognition_enabled||ge_rec_abi()){uint32_t final=size_ge();line("EDRAM_AFTER",&final,1);}
}
