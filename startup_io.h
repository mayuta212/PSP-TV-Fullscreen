#ifndef PSPTV_STARTUP_IO_H
#define PSPTV_STARTUP_IO_H
#include <stdint.h>
#include <string.h>
/* Logical volume names are not physical device IDs (CFW redirection).
 * This helper does not imply hardware permission or make a syscall timeout
 * possible. It checks the total elapsed time BETWEEN blocking calls. */
enum { PTV_IO_OK,PTV_IO_MISSING,PTV_IO_OPEN,PTV_IO_READ,PTV_IO_CLOSE,
 PTV_IO_TOO_LARGE,PTV_IO_DEADLINE,PTV_IO_STOP,PTV_IO_BAD_ARG };
typedef struct {
 void *ctx;
 int (*open)(void *,const char *);
 int (*read)(void *,int,void *,unsigned);
 int (*close)(void *,int);
 uint32_t (*elapsed)(void *);
 int (*running)(void *);
} PtvStartupIo;
typedef struct {
 unsigned status,volume,attempted,bytes;
 int open_rc,first_rc,read_rc,close_rc;
 uint32_t elapsed;
} PtvIoResult;
#define PTV_IO_MS 0u
#define PTV_IO_EF 1u
#define PTV_IO_NONE 2u
#define PTV_CFG_MAX 4096u
#define PTV_STARTUP_EARLY_IO_US 500000u
/* Kernel NODEV (0x80020321) is an unavailable logical device, not a
 * present trace marker or a failed read. Treat it as absence ONLY from
 * the file-open result. The actual FIX14 ms0 ENOENT / ef0 NODEV trace
 * motivated this; keep all other open/read/close errors fail-closed. */
static inline int ptv_io_missing(int rc){
 return rc==-2||(uint32_t)rc==0x80010002u||(uint32_t)rc==0x80020321u;
}
static inline unsigned ptv_io_time(const PtvStartupIo *io,uint32_t deadline){
 if(!io->running(io->ctx))return PTV_IO_STOP;
 if(io->elapsed(io->ctx)>=deadline)return PTV_IO_DEADLINE;
 return PTV_IO_OK;
}
/* Read bounded data from one authoritative logical volume. Only ENOENT
 * or exact kernel NODEV at open permits checking the other logical path.
 * Permission/format/short-read/close errors do not.
 * presence=1 is a trace-only marker: existence is sufficient, no read. */
static inline PtvIoResult ptv_io_read(const PtvStartupIo *io,const char *ms,const char *ef,
 unsigned preferred,unsigned char *dst,unsigned cap,uint32_t deadline,int presence){
 PtvIoResult r={.status=PTV_IO_BAD_ARG,.volume=PTV_IO_NONE};
 if(!io||!io->open||!io->close||!io->elapsed||!io->running||
    (!presence&&(!io->read||!dst||!cap))||!ms||!ef||preferred>1)return r;
 if(dst&&cap)memset(dst,0,cap);
 const char *path[2]={ms,ef};
 int fd=-1;
 for(unsigned i=0;i<2;i++){
  r.status=ptv_io_time(io,deadline);if(r.status!=PTV_IO_OK)break;
  unsigned vol=preferred^i;r.attempted|=1u<<vol;
  fd=io->open(io->ctx,path[vol]);r.open_rc=fd<0?fd:0;
  if(!i)r.first_rc=r.open_rc;
  if(fd>=0){r.volume=vol;break;}
  r.status=ptv_io_time(io,deadline);
  if(r.status!=PTV_IO_OK)break;
  r.status=ptv_io_missing(fd)?PTV_IO_MISSING:PTV_IO_OPEN;
  if(r.status!=PTV_IO_MISSING)break;
 }
 if(fd>=0){
  r.status=ptv_io_time(io,deadline);
  while(!presence&&r.status==PTV_IO_OK){
   unsigned char extra;
   unsigned n=cap-r.bytes;
   if(n>256)n=256;
   unsigned probe=!n;if(probe)n=1;
   int rc=io->read(io->ctx,fd,probe?&extra:dst+r.bytes,n);
   if(rc<0||(unsigned)rc>n){r.read_rc=rc;r.status=PTV_IO_READ;break;}
   if(probe&&rc){r.status=PTV_IO_TOO_LARGE;break;}
   r.bytes+=(unsigned)rc;
   r.status=ptv_io_time(io,deadline);
   if(!rc)break;
  }
  /* Even an expired/stopped input is closed. Do not silently retry another
   * volume when a file has been opened. */
  r.close_rc=io->close(io->ctx,fd);
  if(r.status==PTV_IO_OK&&r.close_rc<0)r.status=PTV_IO_CLOSE;
  if(r.status==PTV_IO_OK)r.status=ptv_io_time(io,deadline);
 }
 r.elapsed=io->elapsed(io->ctx);
 return r;
}
enum { PTV_START_TRACE,PTV_START_CFG_ERROR,PTV_START_NO_PROOF,
 PTV_START_DEADLINE,PTV_START_STOP,PTV_START_NATIVE,PTV_START_GE_REQUEST };
/* Startup classification is not route permission. Missing CFG is Auto;
 * the lifetime arbiter decides whether an independent GE path may follow. */
static inline unsigned ptv_start_decide(const PtvIoResult *trace,const PtvIoResult *cfg,
 const PtvIoResult *claim,int cfg_valid,unsigned filter,int proof,int running,uint32_t elapsed,uint32_t deadline){
 if(!running||trace->status==PTV_IO_STOP||cfg->status==PTV_IO_STOP||claim->status==PTV_IO_STOP)return PTV_START_STOP;
 if(elapsed>=deadline||trace->status==PTV_IO_DEADLINE||cfg->status==PTV_IO_DEADLINE||claim->status==PTV_IO_DEADLINE)return PTV_START_DEADLINE;
 if(trace->status!=PTV_IO_MISSING)return PTV_START_TRACE;
 if((cfg->status!=PTV_IO_OK&&cfg->status!=PTV_IO_MISSING)||
    (cfg->status==PTV_IO_OK&&(!cfg_valid||filter>3)))return PTV_START_CFG_ERROR;
 if(claim->status!=PTV_IO_OK||!proof)return PTV_START_NO_PROOF;
 return cfg->status==PTV_IO_OK&&filter?PTV_START_GE_REQUEST:PTV_START_NATIVE;
}
#endif
