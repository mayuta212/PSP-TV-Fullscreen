/* Unsupported hardware: API observations only. Never enter the TV patch path. */
#define DIAG_ROWS 720u
#define DIAG_PERIOD 250000u
#define DIAG_DURATION 180000000u
static const char *unknown_root(void){
 const char *roots[]={"ms0:","ef0:"};
 char path[96];
 for(unsigned i=0;i<N(roots);i++){
  if(!join(path,sizeof(path),roots[i],"PSPTVFullscreen_DIAG.txt"))continue;
  int fd=sceIoOpen(path,PSP_O_RDONLY,0);
  if(fd>=0){if(sceIoClose(fd)>=0)return roots[i];return 0;}
 }
 return 0;
}
static void unknown_diagnostic(int vsh){
 const char *root=unknown_root();
 if(!root||!running)return;
 char folder[96],path[128],name[24],session[128];
 if(!join(folder,sizeof(folder),root,"PSPTVFullscreen_DIAG"))return;
 sceIoMkdir(folder,0777);
 int fd=-1;
 for(unsigned i=0;i<32&&running;i++){
  memcpy(name,vsh?"xmb_":"run_",4);hex8(name+4,start+i);
  if(!join(session,sizeof(session),folder,name))return;
  if(sceIoMkdir(session,0777)<0)continue;
  if(!join(path,sizeof(path),session,"trace.txt"))return;
  fd=sceIoOpen(path,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0666);break;
 }
 if(fd<0)return;
 logfd=fd;used=trace_bytes=trace_final=0;
 out("FIX11 API_ONLY READ_ONLY ALL_HEX\n");
 uint32_t id[]={model,tachyon,fw,(unsigned)vsh};
 line("ID model tachyon devkit vsh",id,N(id));
 out("ROW us v0 v1 mode_rc mode w h fb_rc fb stride fmt next_rc next stride fmt\n");
 drain();
 for(unsigned i=0;i<DIAG_ROWS&&running&&logfd>=0&&now()<DIAG_DURATION;i++){
  Row r;sample(&r); /* bank is zero: no MMIO access */
  uint32_t a[]={r.t,r.v0,r.v1,r.mr,r.mode,r.w,r.h,r.fr,r.fb,r.stride,r.fmt,r.pr,r.pending,r.pstride,r.pfmt};
  line("ROW",a,N(a));drain();
  if(logfd<0||!running||i+1==DIAG_ROWS)break;
  sceKernelDelayThread(DIAG_PERIOD);
 }
 if(logfd>=0){out("FINISHED\n");drain();}
 if(logfd>=0){sceIoClose(logfd);logfd=-1;}
}
