/* Stage09: pre-operation inputs. Called from the new worker in stage10.
 * Capture mode and time before blocking storage. No log open, boot emit,
 * MMIO, hardware writes, dynamic firmware lookup or GE grant here. */
#include "startup_io.h"
#include "local_replay.h"
#define TRACE_ONLY_MS "ms0:/EXP21_FIX11_TRACE_ONLY.txt"
#define TRACE_ONLY_EF "ef0:/EXP21_FIX11_TRACE_ONLY.txt"
typedef struct {
 PtvIoResult trace,cfg,claim;
 uint32_t first_mode,first_w,first_h,deadline,elapsed;
 uint32_t early09[6];
 unsigned prepared,decision,proof,cfg_explicit;
} PtvStartup;
static PtvStartup startup;
static unsigned char startup_cfg[PTV_CFG_MAX]; /* bounded, not on worker stack */
static int startup_open(void *ctx,const char *path){(void)ctx;return sceIoOpen(path,PSP_O_RDONLY,0);}
static int startup_read(void *ctx,int fd,void *buf,unsigned n){(void)ctx;return sceIoRead(fd,buf,n);}
static int startup_close(void *ctx,int fd){(void)ctx;return sceIoClose(fd);}
static uint32_t startup_elapsed(void *ctx){(void)ctx;return now();}
static int startup_running(void *ctx){(void)ctx;return running;}
static unsigned startup_prepare(void){
 int m=-1,w=0,h=0;
 const PtvStartupIo io={0,startup_open,startup_read,startup_close,startup_elapsed,startup_running};
 memset(&startup,0,sizeof(startup));startup.prepared=1;
 startup.trace.status=startup.cfg.status=startup.claim.status=PTV_IO_BAD_ARG;
 startup.trace.volume=startup.cfg.volume=startup.claim.volume=PTV_IO_NONE;
 memset(&recognition_plan,0,sizeof(recognition_plan));memset(&runtime_abi,0,sizeof(runtime_abi));
 memset(&ge_rec_plan,0,sizeof(ge_rec_plan)); /* no GE evidence is issued here */
#ifdef HOST_TEST
 recognition_enabled=1;
#endif
 if(sceDisplayGetMode(&m,&w,&h)<0){m=-1;w=h=0;}
 startup.first_mode=m;startup.first_w=w;startup.first_h=h;
 startup.deadline=(m==0xd1||m==0x1d1||m==0x6d1)?PTV_STARTUP_EARLY_IO_US:PTV_NATIVE_STARTUP_US;
 startup.trace=ptv_io_read(&io,TRACE_ONLY_MS,TRACE_ONLY_EF,PTV_IO_MS,0,0,startup.deadline,1);
 /* Even when trace-only, collect bounded CFG evidence, but do not read a
  * proof that could grant operation. Never read inputs after deadline. */
 startup.cfg=ptv_io_read(&io,CONFIG_MS,CONFIG_EF,PTV_IO_MS,startup_cfg,sizeof(startup_cfg),startup.deadline,0);
 Config c={.mode=-1};
 if(startup.cfg.status==PTV_IO_OK){
  for(unsigned i=0;i<startup.cfg.bytes&&!c.err;i++)cfg_byte(&c,startup_cfg[i]);
  cfg_finish(&c);
 }else c.err=startup.cfg.status==PTV_IO_MISSING?"MISSING":
     startup.cfg.status==PTV_IO_DEADLINE?"DEADLINE":"INPUT_IO";
 choice=c.err?0:(unsigned)c.mode;requested=choice==3?BILINEAR:choice;
 cfg_path=startup.cfg.volume==PTV_IO_EF?CONFIG_EF:CONFIG_MS;
 cfg_first_rc=startup.cfg.first_rc;cfg_err=c.err;cfg_bytes=startup.cfg.bytes;
 cfg_rc=(unsigned)(startup.cfg.close_rc<0?startup.cfg.close_rc:startup.cfg.read_rc<0?
    startup.cfg.read_rc:startup.cfg.open_rc);
 startup.cfg_explicit=!c.err&&startup.cfg.status==PTV_IO_OK;
 log_enabled=startup.cfg_explicit&&c.logging==2;
 if(startup.trace.status==PTV_IO_MISSING&&
    (startup.cfg_explicit||startup.cfg.status==PTV_IO_MISSING)){
  unsigned char claim[sizeof(PTV_LOCAL_REPLAY_TEXT)-1];
  startup.claim=ptv_io_read(&io,PTV_LOCAL_REPLAY_MS,PTV_LOCAL_REPLAY_EF,PTV_IO_MS,
                           claim,sizeof(claim),startup.deadline,0);
  if(startup.claim.status==PTV_IO_OK)
   startup.proof=ptv_local_replay(claim,startup.claim.bytes,fw,tachyon,&recognition_plan,&runtime_abi);
  memset(claim,0,sizeof(claim));
 }
 startup.elapsed=now();
 startup.decision=ptv_start_decide(&startup.trace,&startup.cfg,&startup.claim,
    startup.cfg_explicit,choice,startup.proof,running,startup.elapsed,startup.deadline);
 if(startup.decision!=PTV_START_NATIVE&&startup.decision!=PTV_START_GE_REQUEST){
  memset(&recognition_plan,0,sizeof(recognition_plan));memset(&runtime_abi,0,sizeof(runtime_abi));
 }
 return startup.decision;
}
static void report_start_input(const char *name,const PtvIoResult *r){
 uint32_t a[]={r->status,r->volume,r->attempted,r->bytes,(uint32_t)r->first_rc,
   (uint32_t)r->open_rc,(uint32_t)r->read_rc,(uint32_t)r->close_rc,r->elapsed};
 line(name,a,N(a));
}
static void report_startup(void){
 if(!startup.prepared)return;
 static const char *const decision_names[]={"TRACE_ONLY","CONFIG_ERROR","NO_PROOF","DEADLINE","STOP","NATIVE","GE_REQUEST"};
 uint32_t id[]={model,tachyon,fw,bank};line("ID model tachyon devkit bank",id,N(id));
 if(startup.early09[0])line("N09 stage us preset rc width height",startup.early09,6);
 out("START_DECISION ");out(startup.decision<N(decision_names)?decision_names[startup.decision]:"UNKNOWN");out("\n");
 uint32_t a[]={startup.first_mode,startup.first_w,startup.first_h,startup.deadline,startup.elapsed,
   startup.decision,startup.proof,startup.cfg_explicit};
 line("STARTUP first_mode w h deadline_us elapsed_us decision proof cfg_explicit",a,N(a));
 report_start_input("START_TRACE status volume attempts bytes firstRC openRC readRC closeRC elapsed",&startup.trace);
 report_start_input("START_CFG status volume attempts bytes firstRC openRC readRC closeRC elapsed",&startup.cfg);
 report_start_input("START_CLAIM status volume attempts bytes firstRC openRC readRC closeRC elapsed",&startup.claim);
 uint32_t b[]={recognition_plan.permit.proof,recognition_plan.permit.reads,recognition_plan.permit.ops,
   recognition_plan.read_modes,runtime_abi.static_lcdc_scope,ge_rec_plan.scope};
 line("START_SCOPE proof reads ops modes static_lcdc ge",b,N(b));
 report_filter();
}
