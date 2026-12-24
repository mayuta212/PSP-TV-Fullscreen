/* PSPTVFullscreen RC1: 03g/04g unified test. */
#include <pspinit.h>
#include <pspkernel.h>
#include <pspsysmem_kernel.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <pspsysreg.h>
#include <stdint.h>
#include <string.h>
PSP_MODULE_INFO("PSPTVFullscreen", 0x1000, 1, 39);
#define ROOT "ms0:/PSPTVFullscreen_LOG"
#define N(x) (sizeof(x)/sizeof((x)[0]))
#define SAMPLE_US 100000u
#define WATCH_US 122000000u
#define MAX_ROWS 256u
static const uint32_t basic[]={0,4,8,0x10,0x14,0x18,0x1c,0x20,0x24,0x28,0x2c,0x40,0x44,0x48,0x4c,0x50};
static const uint32_t ext[]={0x180,0x184,0x188,0x18c,0x190,0x194,0x198,0x1a0,0x1b0};
static const uint32_t sysreg[]={0xBC100058u,0xBC100060u};
static const uint32_t dmac[]={0xBC800100u,0xBC800104u,0xBC800108u,0xBC80010Cu};
#ifdef HOST_TEST
extern uint32_t mock_mmio(uint32_t a);
#define MM(a) mock_mmio(a)
#else
#define MM(a) (*(volatile const uint32_t *)(uintptr_t)(a))
#endif
typedef struct {uint32_t pending,pstride,pfmt,pr,legacy,t,v0,v1,mr,mode,w,h,fr,fb,stride,fmt,bank,mask; uint32_t reg[N(basic)],scaler[N(ext)],sys[N(sysreg)],dma[N(dmac)];} Row;
static volatile int running=1;
static SceUID th=-1;
static uint32_t start,model,tachyon,fw;
static unsigned bank,io_errors,rows;
static int logfd=-1;
static char dir[96];
static uint32_t now(void){return sceKernelGetSystemTimeLow()-start;}
static unsigned select_bank(uint32_t m,uint32_t t){if(m==2 && t==0x00600000u)return 1;if(m==3 && t==0x00810000u)return 2;return 0;}
static int write_all(int fd,const void *p,unsigned n){const char *s=p;if(fd<0)return -1;while(n){int z=sceIoWrite(fd,s,n);if(z<=0||(unsigned)z>n)return -1;s+=z;n-=(unsigned)z;}return 0;}
static char buffer[8192];
static unsigned used,trace_bytes,trace_final;
#define TRACE_CAP (128u*1024u)
/* 64/32 mean without a kernel libgcc division dependency. */
static uint32_t mean_us(uint64_t total,unsigned n){
 if(!n)return 0;
 uint32_t result=0;
 for(int i=31;i>=0;--i){
  uint64_t unit=(uint64_t)n<<i;
  if(total>=unit){total-=unit;result|=1u<<i;}
 }
 return result;
}
static void drain(void){
 if(logfd>=0 && used && write_all(logfd,buffer,used)<0){
  io_errors++;sceIoClose(logfd);logfd=-1;
 }
 used=0;
}
static void out(const char *s){
 while(*s && logfd>=0){
  if(trace_bytes>=(trace_final?TRACE_CAP:TRACE_CAP-16384u))return;
  trace_bytes++;buffer[used++]=*s++;
  if(used==sizeof(buffer))drain();
 }
}
static void hex(uint32_t x){static const char h[]="0123456789ABCDEF";char a[10];unsigned i;a[0]=' ';for(i=0;i<8;i++)a[i+1]=h[(x>>(28-4*i))&15];a[9]=0;out(a);}
static void line(const char *s,const uint32_t *v,unsigned n){if(logfd<0)return;unsigned i;out(s);for(i=0;i<n;i++)hex(v[i]);out("\n");}
static void hex8(char *p,uint32_t x){static const char h[]="0123456789ABCDEF";unsigned i;for(i=0;i<8;i++)p[i]=h[(x>>(28-4*i))&15];p[8]=0;}
static int join(char *p,unsigned cap,const char *a,const char *b){unsigned x=(unsigned)strlen(a),y=(unsigned)strlen(b);if(x+y+2>cap)return 0;memcpy(p,a,x);p[x]='/';memcpy(p+x+1,b,y+1);return 1;}
/* New session folder instead of overwriting stale evidence. No IDStorage,
 * network identifiers, flash contents, user/game RAM or framebuffer pixels. */
static int open_log(int vsh){unsigned i;char name[24],path[128];sceIoMkdir(ROOT,0777);for(i=0;i<32;i++){memcpy(name,vsh?"xmb_":"run_",4);hex8(name+4,start+i);if(!join(dir,sizeof(dir),ROOT,name))return 0;if(sceIoMkdir(dir,0777)>=0){if(!join(path,sizeof(path),dir,"trace.txt"))return 0;logfd=sceIoOpen(path,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0666);return logfd>=0;}}return 0;}
static int checkpoint(void){char p[128];drain();if(logfd<0)return 0;if(sceIoClose(logfd)<0)io_errors++;logfd=-1;if(!join(p,sizeof(p),dir,"trace.txt"))return 0;logfd=sceIoOpen(p,PSP_O_WRONLY|PSP_O_APPEND,0666);if(logfd<0)io_errors++;return logfd>=0;}
#include "guard.h"
static unsigned pre_mode,game_window=1;
static int old_aspect=-1;
static int complete_sample(const Row *r){
 unsigned need=r->bank==1?9u:11u;
 return (r->mask&need)==need;
}
static int basic_allowed(unsigned b,int m,int w,int h){
 if(!b) return 0;
 if((m==0xD1||m==0x1D1)&&w==720&&h==503) return 1;
 if((m==0xD2||m==0x1D2)&&w==720&&h==480) return 1;
 return (m==0x2D2||m==0x6D1)&&w==480&&h==272;
}
static void sample(Row *r){int m=-1,w=0,h=0,s=0,f=-1;void *fb=0;unsigned i;memset(r,0,sizeof(*r));r->t=now();r->v0=sceDisplayGetVcount();r->mr=sceDisplayGetMode(&m,&w,&h);r->mode=m;r->w=w;r->h=h;r->fr=sceDisplayGetFrameBuf(&fb,&s,&f,0);r->fb=(uint32_t)(uintptr_t)fb;r->stride=s;r->fmt=f;r->bank=bank;
 /* Restrict MMIO to active TV modes seen on both machines. No unknown
  * register reads on LCD, unknown hardware or invalid mode. */
 if(r->mr==0&&basic_allowed(bank,m,w,h)){
  uint32_t base=0xBE140000u+(bank==2?0x100u:0u);
  for(i=0;i<N(basic);i++)r->reg[i]=MM(base+basic[i]);
  r->mask|=1;
  if(bank==2){for(i=0;i<N(ext);i++)r->scaler[i]=MM(0xBE140000u+ext[i]);r->mask|=2;}
  r->legacy=MM(bank==1?0xBE140100u:0xBE140000u); /* opposite bank */
  if((r->reg[0]&3)==3 && (r->legacy&3)!=3){
   for(i=0;i<N(dmac);i++)r->dma[i]=MM(dmac[i]);
   r->mask|=8;
   if(bank==2 && m==0x2D2){
    for(i=0;i<N(sysreg);i++)r->sys[i]=MM(sysreg[i]);
    r->mask|=4;
   }
  }
 }
 fb=0;s=0;f=-1;
 r->pr=sceDisplayGetFrameBuf(&fb,&s,&f,1);
 r->pending=(uint32_t)(uintptr_t)fb;r->pstride=s;r->pfmt=f;
 r->v1=sceDisplayGetVcount();
}
static void log_row(const Row *r){uint32_t a[]={r->t,r->v0,r->v1,r->mr,r->mode,r->w,r->h,r->fr,r->fb,r->stride,r->fmt,r->bank,r->mask};line("ROW",a,N(a));uint32_t q[]={r->pr,r->pending,r->pstride,r->pfmt,r->legacy};line(" NEXT",q,N(q));if(r->mask&1)line(" BASIC",r->reg,N(basic));if(r->mask&2)line(" EXT",r->scaler,N(ext));if(r->mask&4)line(" SYS",r->sys,N(sysreg));if(r->mask&8)line(" DMAC",r->dma,N(dmac));rows++;}
static int changed(const Row *a,const Row *b){return a->legacy!=b->legacy||a->pr!=b->pr||a->pstride!=b->pstride||a->pfmt!=b->pfmt||a->mr!=b->mr||a->mode!=b->mode||a->w!=b->w||a->h!=b->h||a->fr!=b->fr||(!a->fb)!=(!b->fb)||a->stride!=b->stride||a->fmt!=b->fmt||a->mask!=b->mask||memcmp(a->reg,b->reg,sizeof(a->reg))||memcmp(a->scaler,b->scaler,sizeof(a->scaler))||memcmp(a->sys,b->sys,sizeof(a->sys))||memcmp(a->dma+1,b->dma+1,3*sizeof(uint32_t));}
#define LOW 0x200000u
#define HIGH 0x400000u
#define OUT0 0x04200000u
#define TV_W 720
#define TV_H 480
#define TV_STRIDE 768
#define OUT_BYTES (TV_STRIDE*TV_H*2u)
#define OUT1 (OUT0+OUT_BYTES)
#define PHYS(x) ((uint32_t)(uintptr_t)(x)&0x1fffffffu)
static int upper(uint32_t p){p=PHYS(p);return p>=OUT0&&p<OUT0+LOW;}
static int screen_clear(const Row *r){
 return r->v0==r->v1 && complete_sample(r) && !r->fr && !r->pr &&
 !upper(r->fb)&&!upper(r->pending)&&!upper(r->dma[0]);
}
static int source_ok(uint32_t p,unsigned stride,unsigned fmt){
 p=PHYS(p);
 if(stride!=512 || fmt>3 || (p&15))return 0;
 unsigned size=stride*272u*(fmt==3?4:2);
 return (p>=0x04000000u && p<=OUT0-size)||(p>=0x08800000u && p<=0x0c000000u-size);
}
/* Flags indicate observations, never permission to reprogram the TV. */
static unsigned facts(const Row *r){
 unsigned f=0;
 if(r->mr || r->v0!=r->v1 || !complete_sample(r))return 0;
 if(r->mode==0x2d2 || r->mode==0x6d1)f|=1;
 if(r->bank==1){
  if(paired(pre_mode,r->mode)&&post_ge(r->mode,r->w,r->h,r->reg[0],r->reg[6],r->reg[10]))f|=2;
  if(!r->legacy)f|=4;
  /* Measured 03g EXP08: 1440x272 belongs to startup. After preset 5
   * both D1 and D2 use the 698x480 window with horizontal shift 219.
   * Preset 1 is a bounded 4:3 hypothesis, not yet hardware verified. */
  if(r->reg[1]<=1 && r->reg[13]==698 && r->reg[12]==219 &&
    ((old_aspect==0&&r->reg[14]==480&&r->reg[11]==0)||
     (old_aspect==1&&r->reg[14]==360&&r->reg[11]==60)))f|=8;
 }else{
 if(r->reg[6]==720 && (r->reg[10]==480 || (r->mode==0x6d1&&r->reg[10]==479)))f|=2;
 if(!r->scaler[0])f|=4;
 if(r->reg[1]==1 && r->reg[13]==480 && r->reg[14]==272 &&
    r->reg[12]==120 && (r->reg[11]==104 || (r->mode==0x6d1&&r->reg[11]==103)))f|=8;
 }
 if(!r->fr && r->fb && PHYS(r->fb)==PHYS(r->dma[0]) && r->stride==r->dma[3])f|=16;
 if(r->dma[2]==480)f|=32;
 if(r->dma[2]==720 && r->stride==768 && !r->reg[1])f|=64;
 if(screen_clear(r))f|=128;
 return f;
}
static int game_addr(unsigned a,unsigned fmt){
 unsigned phys=PHYS(a);
 return (a==phys||a==(phys|0x40000000u)) && !(phys&15u) &&
        phys>=0x04000000u && fmt<4 && phys<=OUT0-512u*272u*(fmt==3?4u:2u);
}
/* Extra sources only while the game submits frames to an already owned
 * session. Do not infer a source from DMA, or accept system/upper EDRAM. */
static int stream_addr(unsigned a,unsigned fmt){
 unsigned b=PHYS(a);
 if(game_addr(a,fmt))return 1;
 return fmt<4 && (a==b||a==(b|0x40000000u)) && !(b&15u) &&
        b>=0x08800000u && b<=0x0a000000u-512u*272u*(fmt==3?4u:2u);
}
static int eligible(const Row *r){
 int i=r->mode==0x6d1;
 return (facts(r)&0xbf)==0xbf && r->reg[0]==3 && !r->legacy &&
 (r->bank==1 ? (r->reg[1]==game_window) : (r->reg[10]==(i?479u:480u) && r->reg[11]==(i?103u:104u) &&
 r->scaler[7]==(i?7u:0u) && r->scaler[8]==(i?3u:1u))) &&
 r->fmt<=3 && r->pfmt==r->fmt && r->dma[1]<=3 && r->pstride==512 &&
 r->stride==512 && game_addr(r->fb,r->fmt) && game_addr(r->pending,r->pfmt);
}
static void record(const Row *r){
 if(logfd<0)return;
 log_row(r);
 uint32_t a[]={facts(r),eligible(r)};
 line(" FLAGS observed eligible",a,N(a));
 if((a[0]&0x54)==0x54)out(" WIDE_REFERENCE\n");
 if(a[1])out(" UNSCALED_GAME_MATCH\n");
 else if(r->mode==0x6d1 || r->mode==0x2d2){
  unsigned f=a[0];
  out(bank==1?" CHECK 03G_LAYOUT":" CHECK 04G_LAYOUT");
  if(!f)out(" SAMPLE_OR_BANK");
  else{
   if(!(f&2))out(" TIMING");
   if(!(f&4))out(" SCALER_ACTIVE");
   if(!(f&8))out(" WINDOW_GEOMETRY");
   if(!(f&16))out(" FB_DMA");
   if(!(f&32))out(" DMA_WIDTH");
   if(!(f&128))out(" QUEUE_OR_UPPER");
   if(!source_ok(r->fb,r->stride,r->fmt))out(" SOURCE_LAYOUT");
   if(r->pending&&!source_ok(r->pending,r->pstride,r->pfmt))out(" NEXT_LAYOUT");
  }
  out("\n");
 }
}
#include "config.inc"
#include "probe.inc"
extern int native_run(volatile int *,unsigned,unsigned,unsigned);
extern int sceLcdc_driver_451FE1A1(int);
static int early03(const Row *r){
 return complete_sample(r)&&!r->legacy&&!r->mr&&!r->fr&&r->fb&&r->fmt<=3&&
  r->stride==768&&r->v0==r->v1&&PHYS(r->dma[0])==PHYS(r->fb)&&
  r->dma[2]==720&&r->dma[3]==768&&
  pre_ge(r->mode,r->w,r->h,r->reg[0],r->reg[6],r->reg[10]);
}
#include "unknown_diag.inc"
static int worker(SceSize args,void *argp){
 (void)args;(void)argp;
 int app=sceKernelInitKeyConfig(),vsh=app==PSP_INIT_KEYCONFIG_VSH;
 if(!vsh && app!=PSP_INIT_KEYCONFIG_GAME)return 0;
 model=sceKernelGetModel();fw=sceKernelDevkitVersion();
 if(fw!=0x06060010u&&fw!=0x06060110u)return 0;
 tachyon=sceSysregGetTachyonVersion();bank=select_bank(model,tachyon);
 if(!running)return 0;
 start=sceKernelGetSystemTimeLow();
 if(!bank){unknown_diagnostic(vsh);return 0;}
 Row r,prev,stable;
 sample(&prev);
 if(vsh){
  while(running && now()<180000000u){
   sceKernelDelayThread(250000);sample(&r);
   if(r.w==720 && r.fb && !r.fr && (r.mask&8) && !changed(&prev,&r))break;
   prev=r;
  }
  if(!running||now()>=180000000u)return 0;
 }
 int trace=0,preset=0,rc=-1;
 Row first=prev;
 if(!vsh){
  int marker=sceIoOpen("ms0:/PSPTVFullscreen_TRACE_ONLY.txt",PSP_O_RDONLY,0);
  trace=marker>=0 || (marker!=-2 && (uint32_t)marker!=0x80010002u);
  if(marker>=0)sceIoClose(marker);
  if(!trace){
   read_filter();
   if(!running)return 0;
   if(bank==2&&!choice){
    if(first.mask&1)native_run(&running,start,first.mode,diagnostics);
    return 0;
   }
   if(bank==1&&early03(&first)){
    old_aspect=ge_aspect();
    sample(&prev);
    if(running&&early03(&prev)&&prev.mode==first.mode&&now()<2000000u&&
       (old_aspect==0||old_aspect==1)){
     preset=old_aspect?1:5;
     rc=sceLcdc_driver_451FE1A1(preset);
     if(!rc)pre_mode=first.mode;
    }
   }
  }
 }
 if((vsh||trace||diagnostics)&&!open_log(vsh)&&(vsh||trace))return 0;
 out(vsh?"PSPTVFullscreen RC1 XMB READ_ONLY\n":"PSPTVFullscreen RC1 GAME LIVE_RGB565_DB\n");
 uint32_t id[]={model,tachyon,fw,bank};
 line("ID model tachyon devkit bank",id,N(id));
 out("BASIC xres=1C yres=2C shifty=40 shiftx=44 realx=48 realy=4C; EXT scaler=180 input=184,188\nALL_HEX time_us\nROW t v0 v1 mode_ret mode w h fb_ret fb stride fmt bank mask\nNEXT ret fb stride fmt opposite_ctrl\n");
 line(bank==1?"BASIC_0xBE140000":"BASIC_0xBE140100",basic,N(basic));if(bank==2)line("EXT_0xBE140000",ext,N(ext));
 line("SYS_ADDR",sysreg,N(sysreg));line("DMAC_BASE_RAWFMT_WIDTH_STRIDE",dmac,N(dmac));
 record(&prev);
 if(vsh){record(&r);out("XMB_COMPLETE\n");goto finish;}
 checkpoint();
 if(trace&&io_errors)goto finish;
 if(trace)out("TRACE_ONLY_OR_MARKER_IO_ERROR\n");
 else {report_filter();out("ROUTE GE\n");}
 if(bank==1){
  uint32_t data[]={first.mode,old_aspect,preset,rc,pre_mode};
  line("03G initial aspect preset rc accepted",data,N(data));
  if(!pre_mode){trace=1;out("03G_NO_PRESET_TRACE_ONLY\n");}
 }
 unsigned last=prev.t,count=0,attempt=0,matched=0,limit=0,wide=0,scaled=0;
 unsigned retry_at=0,retry_delay=0,retry_wait=0,cleanup_report=0;
 stable=prev;
 while(active_run() && (!trace || now()<WATCH_US)){
  sceKernelDelayThread(count?8000u:50000u);
  if(!running)break;
  sample(&r);
  if(recovering||expanded||block>=0||job>=0||wake_id>=0||cbid>=0||hooked||writer_id>=0){
   if(!stop_writer()||!release_probe()){
    if(!cleanup_report||now()-cleanup_report>=2000000u){
     uint32_t pending[]={now(),recovering,expanded,(unsigned)block,(unsigned)job,held,hooked,calls};
     line("CLEANUP_WAIT us recovering expanded block job held hooked calls",pending,N(pending));
     cleanup_report=now();
    }
    count=0;continue;
   }
   cleanup_report=0;
   out("LATE_CLEANUP_OK\n");sample(&r);count=0;
   retry_at=now();retry_wait=1;
  }
  if(retry_wait){
   if(now()-retry_at<retry_delay){count=0;continue;}
   retry_wait=0;
  }
  if(bank==1&&!count&&r.reg[1]<=1)game_window=r.reg[1];
  unsigned flags=facts(&r);
  if((flags&0x54)==0x54)wide++;
  if((flags&1)&&r.scaler[0])scaled++;
  if(eligible(&r)){
   matched++;
   if(!count || changed(&stable,&r))count=1;
   else if(r.v0!=stable.v0)count++;
   stable=r;
  }else count=0;
  if(rows<MAX_ROWS && (changed(&prev,&r)||r.t-last>=1000000u||(count==16&&r.v0!=prev.v0))){
   record(&r);last=r.t;drain();
  }else if(rows>=MAX_ROWS&&!limit){out("ROW_LIMIT\n");limit=1;}
  prev=r;
  if(!trace&&count>=16&&(attempt||r.t>=1000000u)){
   attempt++;line("START_STABLE us",&r.t,1);out("PRE_PROBE\n");record(&r);
   checkpoint();if(!running)break;
   /* Previous ownership must be fully retired before resetting transient state. */
   leave=request_off=load_hint=reuse_flag=gap_open=break_kind=0;
   held=waiting=reading=shadow=modified=measuring=0;
   hits=passive=menu_seen=slow_run=streak=burst=0;
   current=(Frame){0,0};scheduled=(Frame){0,0};due=0;
   latest=latest_fmt=published=prev_stamp=0;
   backoff=0;sharp=0;
   unsigned began=now();
   probe(&r);
   sample(&prev);out("POST_PROBE\n");record(&prev);checkpoint();
   if(now()-began>=10000000u)retry_delay=250000u;
   else if(!retry_delay)retry_delay=250000u;
   else if(retry_delay<4000000u)retry_delay*=2;
   retry_at=now();retry_wait=1;count=0;
  }
 }
 if(!attempt&&!trace)out("GE_SKIPPED_NO_STABLE_WINDOW\n");
 uint32_t info[]={wide,matched,scaled,attempt};
 line("SUMMARY wide_samples unscaled_matches scaled_samples attempted",info,N(info));
finish:
 {uint32_t a[]={rows,io_errors,running};line("FINISHED rows io_errors running",a,N(a));}
 drain();if(logfd>=0){sceIoClose(logfd);logfd=-1;}return 0;
}
int module_start(SceSize args,void *argp){
 (void)args;(void)argp;
 running=1;th=sceKernelCreateThread("PSPTVFullscreenWorker",worker,0x1a,0x6000,0,0);
 if(th<0)return 1;
 if(sceKernelStartThread(th,0,0)<0){sceKernelDeleteThread(th);th=-1;return 1;}
 return 0;
}
int module_stop(SceSize args,void *argp){
 (void)args;(void)argp;running=0;
 if(th>=0){
  unsigned timeout=1500000;
  if(sceKernelWaitThreadEnd(th,&timeout)<0||sceKernelDeleteThread(th)<0)return 1;
  th=-1;
 }
 if(!bank)return 0;
 if(!stop_writer())return 1;
 return release_probe()?0:1;
}
