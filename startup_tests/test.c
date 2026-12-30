#include <assert.h>
#include <stdio.h>
#include "../startup_io.h"
static unsigned checks;
#define CHECK(x) do{assert(x);checks++;}while(0)
typedef struct {
 int rc[2],read_error,close_error,running,oversize;
 unsigned opened,closed,reads,vol,off,chunk,stop_on_open;
 uint32_t t,open_us,read_us,close_us;
 const char *data;
} Mock;
static int op(void *ctx,const char *p){
 Mock *m=ctx;unsigned v=*p=='e';m->opened|=1u<<v;m->vol=v;m->off=0;m->t+=m->open_us;
 if(m->stop_on_open)m->running=0;
 return m->rc[v];
}
static int rd(void *ctx,int fd,void *p,unsigned n){
 Mock *m=ctx;(void)fd;m->reads++;m->t+=m->read_us;
 if(m->read_error)return m->read_error;
 if(m->oversize)return (int)n+1;
 unsigned left=(unsigned)strlen(m->data)-m->off;
 if(n>left)n=left;
 if(n>m->chunk)n=m->chunk;
 memcpy(p,m->data+m->off,n);m->off+=n;return n;
}
static int cl(void *ctx,int fd){Mock *m=ctx;(void)fd;m->closed++;m->t+=m->close_us;return m->close_error;}
static uint32_t tick(void *ctx){return ((Mock*)ctx)->t;}
static int run(void *ctx){return ((Mock*)ctx)->running;}
static Mock sample(void){Mock m={.rc={4,5},.running=1,.chunk=2,.data="123456"};return m;}
int main(void){
 Mock m=sample();PtvStartupIo io={&m,op,rd,cl,tick,run};
 unsigned char buf[6];PtvIoResult r;
 #define READ() ptv_io_read(&io,"ms","ef",PTV_IO_MS,buf,sizeof(buf),500000,0)
 r=READ();CHECK(r.status==PTV_IO_OK);CHECK(r.bytes==6&&!memcmp(buf,"123456",6));
 CHECK(m.reads==4&&m.closed==1&&r.volume==0&&r.attempted==1);
 m=sample();m.rc[0]=-2;r=READ();CHECK(r.status==PTV_IO_OK&&r.volume==1&&r.attempted==3&&r.first_rc==-2);
 m=sample();m.rc[0]=(int)0x80010002u;r=READ();CHECK(r.status==PTV_IO_OK&&r.volume==1);
 m=sample();m.rc[0]=-5;r=READ();CHECK(r.status==PTV_IO_OPEN&&r.attempted==1&&m.closed==0&&r.first_rc==-5);
 m=sample();m.rc[0]=m.rc[1]=-2;r=READ();CHECK(r.status==PTV_IO_MISSING&&r.attempted==3&&r.volume==PTV_IO_NONE);
 /* FIX14 physical log: absent ms0 file + unavailable ef0 is not a
  * trace marker. The remaining open/read/close errors still deny. */
 m=sample();m.rc[0]=(int)0x80010002u;m.rc[1]=(int)0x80020321u;
 r=ptv_io_read(&io,"ms","ef",PTV_IO_MS,0,0,500000,1);
 CHECK(r.status==PTV_IO_MISSING&&r.attempted==3&&r.first_rc==(int)0x80010002u&&r.open_rc==(int)0x80020321u);
 m=sample();m.rc[0]=(int)0x80020321u;r=READ();CHECK(r.status==PTV_IO_OK&&r.volume==1&&r.attempted==3);
 m=sample();m.rc[0]=(int)0x80020321u;m.rc[1]=-2;r=READ();CHECK(r.status==PTV_IO_MISSING&&r.attempted==3);
 m=sample();m.rc[0]=(int)0x80020321u;m.rc[1]=(int)0x80020321u;r=READ();CHECK(r.status==PTV_IO_MISSING&&r.volume==PTV_IO_NONE);
 m=sample();m.rc[0]=-2;m.rc[1]=(int)0x80020327u;r=READ();CHECK(r.status==PTV_IO_OPEN&&r.attempted==3);
 m=sample();m.rc[0]=-2;m.rc[1]=-13;r=READ();CHECK(r.status==PTV_IO_OPEN&&r.attempted==3);
 m=sample();m.read_error=(int)0x80020321u;r=READ();CHECK(r.status==PTV_IO_READ&&r.attempted==1&&m.closed==1);
 m=sample();m.close_error=(int)0x80020321u;r=READ();CHECK(r.status==PTV_IO_CLOSE&&r.attempted==1);
 m=sample();m.rc[0]=-2;m.rc[1]=(int)0x80020321u;m.open_us=250000;r=READ();CHECK(r.status==PTV_IO_DEADLINE&&r.attempted==3);
 m=sample();m.read_error=-7;r=READ();CHECK(r.status==PTV_IO_READ&&r.read_rc==-7&&m.closed==1&&r.attempted==1);
 m=sample();m.close_error=-9;r=READ();CHECK(r.status==PTV_IO_CLOSE&&r.close_rc==-9&&m.closed==1);
 m=sample();m.oversize=1;r=READ();CHECK(r.status==PTV_IO_READ&&m.closed==1);
 m=sample();m.data="1234567";r=READ();CHECK(r.status==PTV_IO_TOO_LARGE&&m.closed==1&&r.bytes==6);
 m=sample();m.data="";r=READ();CHECK(r.status==PTV_IO_OK&&r.bytes==0&&m.reads==1);
 m=sample();m.t=500000;r=READ();CHECK(r.status==PTV_IO_DEADLINE&&!m.opened&&!m.closed);
 m=sample();m.open_us=500000;r=READ();CHECK(r.status==PTV_IO_DEADLINE&&m.opened==1&&m.closed==1&&!m.reads);
 m=sample();m.rc[0]=-2;m.open_us=500000;r=READ();CHECK(r.status==PTV_IO_DEADLINE&&m.opened==1&&!m.closed);
 m=sample();m.read_us=200000;r=READ();CHECK(r.status==PTV_IO_DEADLINE&&m.reads==3&&m.closed==1);
 m=sample();m.close_us=500000;r=READ();CHECK(r.status==PTV_IO_DEADLINE&&m.closed==1);
 m=sample();m.running=0;r=READ();CHECK(r.status==PTV_IO_STOP&&!m.opened);
 m=sample();m.stop_on_open=1;r=READ();CHECK(r.status==PTV_IO_STOP&&m.closed==1&&!m.reads);
 m=sample();r=ptv_io_read(&io,"ms","ef",PTV_IO_EF,buf,sizeof(buf),500000,0);
 CHECK(r.status==PTV_IO_OK&&r.volume==1&&r.attempted==2);
 m=sample();r=ptv_io_read(&io,"ms","ef",PTV_IO_MS,0,0,500000,1);
 CHECK(r.status==PTV_IO_OK&&!m.reads&&m.closed==1);
 m=sample();r=ptv_io_read(&io,"ms","ef",PTV_IO_MS,0,0,500000,0);CHECK(r.status==PTV_IO_BAD_ARG&&!m.opened);
 PtvIoResult trace={.status=PTV_IO_MISSING},cfg={.status=PTV_IO_OK},claim={.status=PTV_IO_OK};
 #define DEC(v,f,p) ptv_start_decide(&trace,&cfg,&claim,v,f,p,1,100,500000)
 CHECK(DEC(1,0,1)==PTV_START_NATIVE);
 for(unsigned i=1;i<=3;i++)CHECK(DEC(1,i,1)==PTV_START_GE_REQUEST);
 CHECK(DEC(0,0,1)==PTV_START_CFG_ERROR);CHECK(DEC(1,4,1)==PTV_START_CFG_ERROR);
 CHECK(DEC(1,0,0)==PTV_START_NO_PROOF);
 cfg.status=PTV_IO_MISSING;CHECK(DEC(0,0,1)==PTV_START_NATIVE);CHECK(DEC(0,3,1)==PTV_START_NATIVE);
 cfg.status=PTV_IO_READ;CHECK(DEC(1,0,1)==PTV_START_CFG_ERROR);
 cfg.status=PTV_IO_OK;claim.status=PTV_IO_MISSING;CHECK(DEC(1,0,1)==PTV_START_NO_PROOF);
 claim.status=PTV_IO_OK;trace.status=PTV_IO_OK;CHECK(DEC(1,0,1)==PTV_START_TRACE);
 trace.status=PTV_IO_OPEN;CHECK(DEC(1,0,1)==PTV_START_TRACE);
 trace.status=PTV_IO_MISSING;cfg.status=PTV_IO_DEADLINE;CHECK(DEC(1,0,1)==PTV_START_DEADLINE);
 cfg.status=PTV_IO_OK;CHECK(ptv_start_decide(&trace,&cfg,&claim,1,0,1,1,500000,500000)==PTV_START_DEADLINE);
 CHECK(ptv_start_decide(&trace,&cfg,&claim,1,0,1,0,100,500000)==PTV_START_STOP);
 printf("PASS %u startup bounded I/O and decision checks\n",checks);
}
