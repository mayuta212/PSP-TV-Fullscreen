/* Validate RGB565 before direct VRAM streaming. */
#ifndef HOST_TEST
#include <pspge.h>
#include <pspsdk.h>
#include "systemctrl_compat.h"
#define CACHED(p) ((void *)(uintptr_t)PHYS(p))
#define UNC(p) ((void *)(uintptr_t)(PHYS(p)|0x40000000u))
static uintptr_t lookup(unsigned nid){
 uintptr_t f=sctrlHENFindFunction("sceGE_Manager","sceGe_driver",nid);
 return f?f:sctrlHENFindFunction("sceGE_Manager","sceGe_user",nid);
}
#endif
#ifndef HOST_TEST
#include <pspreg.h>
static int ge_aspect(void) {
    static const char root[] = "/system";
    struct RegParam p = {0};
    REGHANDLE reg = 0, cat = 0;
    unsigned int aspect = 0xFFFFFFFFu, i;
    int ret;
    p.regtype = 1; p.namelen = sizeof(root) - 1u; p.unk2 = 1; p.unk3 = 1;
    for (i = 0; i < sizeof(root); i++) p.name[i] = root[i];
    if (sceRegOpenRegistry(&p, 1, &reg) < 0) return -1;
    if (sceRegOpenCategory(reg, "/CONFIG/DISPLAY", 1, &cat) < 0) { sceRegCloseRegistry(reg); return -1; }
    ret = sceRegGetKeyValueByName(cat, "aspect_ratio", &aspect, 4u);
    sceRegCloseCategory(cat); sceRegCloseRegistry(reg);
    if (ret < 0 || aspect > 1u) return -1;
    return (int)aspect;
}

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
 size_ge=(unsigned(*)(void))lookup(0x1F6752ADu);
 resize_ge=(int(*)(int))lookup(0x5BAA5439u);
 poll_list=(int(*)(int,int))lookup(0x03444EB4u);
 idle_ge=(int(*)(int))lookup(0xB287BD61u);
 enqueue_ge=(int(*)(const void*,void*,int,PspGeListArgs*))lookup(0xAB49E76Au);
 return size_ge&&resize_ge&&poll_list&&idle_ge&&enqueue_ge;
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
 int (*set)(PspGeCallbackData*)=(int(*)(PspGeCallbackData*))lookup(0xA4FC06A4u);
 unset_cb=(int(*)(int))lookup(0x05DB22CEu);
 int rc=-1;
 if(set&&unset_cb){
  unsigned k=pspSdkSetK1(0);
  rc=set(&cbdata);
  pspSdkSetK1(k);
  if(rc>=0)cbid=rc;
 }
 uint32_t info[]={!!set,!!unset_cb,rc};line("CALLBACK set unset result",info,3);
}
static int stop_cb(void){
 if(cbid<0)return 1;
 unsigned k=pspSdkSetK1(0);
 int rc=unset_cb(cbid);
 pspSdkSetK1(k);
 if(rc<0)return 0;
 cbid=-1;return 1;
}
#include "present.inc"
static int release_probe(void){
 if(!restore_display())return 0;
 if(hooked)detach();
 if(!settle_job()||calls||!stop_cb())return 0;
 if(wake_id>=0){
  if(sceKernelDeleteSema(wake_id)<0)return 0;
  wake_id=-1;
 }
 if(expanded){
  Row r;sample(&r);
  if(!screen_clear(&r)||idle_ge(1)!=PSP_GE_LIST_DONE)return 0;
  unsigned s=size_ge();
  if(s!=LOW && (s!=HIGH || resize_ge(LOW)<0 || size_ge()!=LOW))return 0;
  expanded=0;
 }
 if(block>=0){
  if(sceKernelFreePartitionMemory(block)<0)return 0;
  block=-1;
 }
 return 1;
}
static int current_ok(const Row *before){
 Row r;sample(&r);
 return running && eligible(&r) && !changed(before,&r);
}
static int distinct_upper(void){
 volatile unsigned *hi=UNC(OUT0+ALIAS_OFF);
 volatile const unsigned *lo=UNC(0x04000000u+ALIAS_OFF);
 unsigned lower=*lo,save=*hi,mark=lower^0x5a39ca17u;
 *hi=mark;
 int separate=*hi==mark && *lo==lower;
 *hi=save;
 return separate && *hi==save && *lo==lower;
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

static int submit(const Row *before,unsigned trial){
 if(!current_ok(before)||size_ge()!=HIGH){out("GE_STATE_CHANGED\n");return 0;}

 int busy=idle_ge(1);
 unsigned k=pspSdkSetK1(0);
 uint32_t t=now();
 job=enqueue_ge(CACHED(g_list),0,-1,&args_ge);
 uint32_t queued=now()-t;
 pspSdkSetK1(k);
 int id=job,status=-1,first=-1;
 unsigned polls=0,gap=0,prev=0,maxgap=0,lo=0,hi=0;
 unsigned last_q=~0u,first_other=~0u;
 while(job>=0){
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
 line("GE_SUBMIT trial pre id enqueue_us first final polls",a,N(a));
 line("GE_TIME trial lastQ firstNonQ lower upper span maxGap",b,N(b));
 if(id<0){out("GE_QUEUE_FAILED\n");return 0;}
 if(job>=0)out("GE_PENDING\n");
 else if(status==4)out("GE_PAUSED\n");
 else if(size_ge()==HIGH && current_ok(before)){

  out(status==0?"GE_DONE\n":"GE_IDLE_FALLBACK_NO_TIMING\n");
  return 1;
 }else out("SKIP_VERIFY_STATE_CHANGED\n");
 return 0;
}
static void probe(const Row *before){
 if(!current_ok(before)){out("SKIP_EARLY_RECHECK\n");return;}
 int aspect=ge_aspect();
 if((bank==1&&aspect!=old_aspect)||(aspect!=0&&aspect!=1)){out("SKIP_ASPECT_UNKNOWN\n");return;}
 out_w=720;
 out_h=aspect?360:(requested==NEAREST?476:480);
 left_x=(TV_W-out_w)/2;top_y=(TV_H-out_h)/2;
 uint32_t rect[]={requested,left_x,top_y,out_w,out_h};
 line("VIEW filter x y width height",rect,N(rect));
 uint32_t frame[]={aspect,top_y,out_h,ALLOC};line("TV aspect top height alloc",frame,4);

 if(!resolve()){out("GE_EXPORT_MISSING\n");return;}
 uint32_t initial=size_ge();line("EDRAM_ORIGINAL",&initial,1);
 if(initial!=LOW){out("SKIP_EDRAM_ALREADY_IN_USE_OR_UNKNOWN\n");return;}
 block=sceKernelAllocPartitionMemory(2,"PSPTV16",PSP_SMEM_High,ALLOC,0);
 if(block<0){out("SKIP_ALLOCATION\n");return;}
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
 checkpoint();
 uint32_t wait=now();
 while(running && idle_ge(1)!=PSP_GE_LIST_DONE && now()-wait<250000u)sceKernelDelayThread(500);
 if(!current_ok(before)||size_ge()!=LOW||idle_ge(1)!=PSP_GE_LIST_DONE){
  out("SKIP_CHANGED_OR_GE_BUSY\n");goto done;
 }
 int ret=resize_ge(HIGH);
 unsigned actual=size_ge();expanded=actual!=LOW;
 uint32_t sizes[]={ret,actual};line("RESIZE ret bytes",sizes,2);
 if(ret<0 || actual!=HIGH){out("RESIZE_FAILED\n");goto done;}
 if(!current_ok(before)||idle_ge(1)!=PSP_GE_LIST_DONE||!distinct_upper()){
  out("SKIP_ALIAS_OR_CHANGED\n");goto done;
 }
 out("UPPER_DISTINCT\n");
 if(!current_ok(before)||size_ge()!=HIGH||idle_ge(1)!=PSP_GE_LIST_DONE){
  out("SKIP_FINAL_RECHECK\n");goto done;
 }
 for(unsigned k=0;k<2;k++){
  unsigned addr=k?OUT1:OUT0;
  if(!current_ok(before)||size_ge()!=HIGH||!clear_bars(addr)){out("BARS_FAILED\n");goto done;}
  volatile uint16_t *dst=UNC(addr);
  for(unsigned y=top_y;y<top_y+32;y++)dst[y*TV_STRIDE+left_x]=0xf81f;
  build_list(1);patch_list(PHYS(base+TEXOFF),16,3,addr);
  if(!submit(before,2*k+1)||!verify_output(addr))goto done;
  Row r;sample(&r);
  if(!eligible(&r)||changed(before,&r)||job>=0)goto done;
  build_list(0);patch_list(PHYS(r.fb),512,r.fmt,addr);
  if(!submit(before,2*k+2))goto done;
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
 }
 if(!current_ok(before)||size_ge()!=HIGH)goto done;
 checkpoint();
 wake_id=sceKernelCreateSema("TV16Wake",0,0,1,0);
 if(wake_id<0){out("SEMA_FAILED\n");goto done;}
 if(requested==HSHARP&&!build_sharp(base)){out("SHARP_LAYOUT_ERROR\n");goto done;}
 sharp=requested==HSHARP;
 uint32_t layout[]={0,1,sharp?finish_at+2:(unsigned)g_finish_idx+2,sharp?480u:requested==NEAREST?30u:LINEAR_VERTICES};
 line(sharp?"HSHARP scratchBytes passes words vertices":requested==NEAREST?"NEAREST scratchBytes passes words vertices":"BILINEAR scratchBytes passes words vertices",layout,4);
 start_cb();
 present(before);
 trace_final=1;
done:
 for(unsigned i=0;i<100;i++){
  if(release_probe()){out("CLEANUP_OK\n");break;}
  if(recovering)break;
  sceKernelDelayThread(1000);
 }
 if(expanded||block>=0||job>=0||wake_id>=0)out("CLEANUP_DEFERRED\n");
 uint32_t final=size_ge();line("EDRAM_AFTER",&final,1);
}
