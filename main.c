/* EXP21_FIX27: proof-gated recognition; model ID is diagnostic only. */
#include <pspinit.h>
#include <pspkernel.h>
#include <pspsysmem_kernel.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <pspsysreg.h>
#include <stdint.h>
#include <string.h>
PSP_MODULE_INFO("PSPTVFullscreen", 0x1000, 2, 0);
#include "storage.h"
#define PTV_BOOT_MS BOOT_MS
#define PTV_BOOT_EF BOOT_EF
#include "diag/boot_io.h"
static PtvBoot main_boot;
static unsigned boot_active,storage_tried_ef,storage_tried_ms;
static unsigned storage_ef; /* actual successfully opened session volume */
static int storage_rc_ef,storage_rc_ms,storage_flat_rc_ef,storage_flat_rc_ms;
static unsigned storage_flat_tried_ef,storage_flat_tried_ms,trace_flat;
#define N(x) (sizeof(x)/sizeof((x)[0]))
#define SAMPLE_US 100000u
#define WATCH_US 122000000u
#define MAX_ROWS 256u
#define GE09_INITIAL_ATTEMPTS 3u
#define GE09_INITIAL_WINDOW_US 180000000u
#define AUTO_GE_INITIAL_WINDOW_US 30000000u
#define GE_REARM_QUICK_US 100000u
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
typedef struct {uint32_t pending,pstride,pfmt,pr,legacy,t,v0,v1,mr,mode,w,h,fr,fb,stride,fmt,bank,mask; uint32_t reg[N(basic)],scaler[N(ext)],sys[N(sysreg)],dma[N(dmac)];
 uint32_t rec_reason,rec_candidate,rec_read_bank,rec_observed,rec_regions,rec_ctrl_l,rec_ctrl_m,
 rec_coherent,rec_clock,rec_dma_agrees,rec_basic_words,rec_ext_words,rec_dma_words,rec_bus;} Row;
static volatile int running=1;
#ifdef HOST_TEST
static int recognition_enabled;
#else
/* Production cannot opt out of recognition or enter the model route. */
#define recognition_enabled 1
#endif
static SceUID th=-1;
static uint32_t start,model,tachyon,fw;
static unsigned bank,io_errors,rows,outer_quick_rearms,ge_first_visible;
static unsigned auto_ge,auto_ge_start,ge_rec_start;
static int logfd=-1;
static char dir[96];
static uint32_t now(void){return sceKernelGetSystemTimeLow()-start;}
#ifdef HOST_TEST
static unsigned select_bank(uint32_t m,uint32_t t){if(m==2 && t==0x00600000u)return 1;if(m==3 && t==0x00810000u)return 2;return 0;}
#endif
static int write_all(int fd,const void *p,unsigned n){const char *s=p;if(fd<0)return -1;while(n){int z=sceIoWrite(fd,s,n);if(z<=0||(unsigned)z>n)return -1;s+=z;n-=(unsigned)z;}return 0;}
static char buffer[8192];
static unsigned used,trace_bytes,trace_final,trace_part,trace_limit_reported;
/* Bound new run-directory creation, not temporary absence of a volume. */
#define REC_SESSION_DIR_LIMIT 8u
static unsigned rec_session_dirs;
#define TRACE_CAP (128u*1024u)
#define TRACE_PARTS 4u
#define TRACE_SOFT (TRACE_CAP-16384u)
#define TRACE_STAGE_ROOM 4096u
/* One producer (worker), one snapshot writer (retired worker OR the
 * low-priority progress thread). Always retain a bounded text tail of
 * the diagnostic stream independently of disk success. */
/* Production uses bounded snapshots. Historical full trace can be
 * enabled for the old filesystem fault harness. */
static unsigned compact_log=1, log_enabled;
static uint32_t ge_path,ge_generic_only,ge_sync_returns,ge_edge_misses,early_stage,early_rc;
#define RAM_TRACE_CAP 32768u
static char ram_trace[RAM_TRACE_CAP],ram_copy[RAM_TRACE_CAP];
static volatile uint32_t ram_trace_seq,ram_trace_gap;
static unsigned ram_trace_head,ram_trace_count,ram_saved_gap,ram_saved,ram_save_errors;
/* Separate from the rolling trace. Only the worker prepares this
 * prefix before a GE writer exists. Never use logfd for compact mode. */
static unsigned prefix_len,prefix_capture;
static uint32_t route_history[24][8];
static volatile unsigned route_seq;
static void route_event(unsigned kind,unsigned mode,unsigned a,unsigned b,unsigned c,unsigned d){
 if(!compact_log)return;
 unsigned seq=route_seq;
 uint32_t row[]={seq+1,now(),kind,mode,a,b,c,d};
 unsigned k=sceKernelCpuSuspendIntr();
 memcpy(route_history[seq%24],row,sizeof(row));route_seq=seq+1;
 sceKernelCpuResumeIntr(k);
}
static void ram_trace_reset(void){
 prefix_len=prefix_capture=route_seq=0;
 ram_trace_seq=ram_trace_gap=0;ram_trace_head=ram_trace_count=ram_saved_gap=ram_saved=ram_save_errors=0;
}
static void ram_trace_append(const char *s,unsigned len){
 if(!len)return;
 unsigned n=len;
 if(n>RAM_TRACE_CAP){s+=n-RAM_TRACE_CAP;n=RAM_TRACE_CAP;}
 unsigned first=RAM_TRACE_CAP-ram_trace_head;if(first>n)first=n;
 memcpy(ram_trace+ram_trace_head,s,first);
 if(n>first)memcpy(ram_trace,s+first,n-first);
 ram_trace_head=(ram_trace_head+n)%RAM_TRACE_CAP;
 ram_trace_count=ram_trace_count+n>RAM_TRACE_CAP?RAM_TRACE_CAP:ram_trace_count+n;
 __asm__ volatile("" ::: "memory");
 ram_trace_seq+=len;
}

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
  if(recognition_enabled)ram_trace_gap+=used;
  io_errors++;sceIoClose(logfd);logfd=-1;
 }
 used=0;
}
static void out(const char *s){
 if(compact_log&&!log_enabled)return;
 if(prefix_capture){
  unsigned len=strlen(s);
  if(len<=sizeof(buffer)-prefix_len){memcpy(buffer+prefix_len,s,len);prefix_len+=len;}
  return;
 }
 if(recognition_enabled)ram_trace_append(s,(unsigned)strlen(s));
 while(*s && logfd>=0){
  if(trace_bytes>=(trace_final?TRACE_CAP:TRACE_SOFT))break;
  trace_bytes++;buffer[used++]=*s++;
  if(used==sizeof(buffer))drain();
 }
 if(recognition_enabled&&*s)ram_trace_gap+=(unsigned)strlen(s);
}
static void hex(uint32_t x){static const char h[]="0123456789ABCDEF";char a[10];unsigned i;a[0]=' ';for(i=0;i<8;i++)a[i+1]=h[(x>>(28-4*i))&15];a[9]=0;out(a);}
static void line(const char *s,const uint32_t *v,unsigned n){unsigned i;out(s);for(i=0;i<n;i++)hex(v[i]);out("\n");}
static void hex8(char *p,uint32_t x){static const char h[]="0123456789ABCDEF";unsigned i;for(i=0;i<8;i++)p[i]=h[(x>>(28-4*i))&15];p[8]=0;}
static int join(char *p,unsigned cap,const char *a,const char *b){unsigned x=(unsigned)strlen(a),y=(unsigned)strlen(b);if(x+y+2>cap)return 0;memcpy(p,a,x);p[x]='/';memcpy(p+x+1,b,y+1);return 1;}
/* Preserve the most recent two emergency snapshots without growing new
 * directory trees. Never use the live trace handle for this I/O. A short
 * optimistic copy avoids masking interrupts for a 32 KiB memcpy. */
static int ram_trace_save(const char *extra,unsigned extra_n){
 if(compact_log&&!log_enabled)return 0;
 if(compact_log&&ram_save_errors>=3)return 0;
 uint32_t seq=0,gap=0;unsigned count=0,ok=0;
 for(unsigned retry=0;retry<3;retry++){
  seq=ram_trace_seq;gap=ram_trace_gap;
  __asm__ volatile("" ::: "memory");
  unsigned head=ram_trace_head;count=ram_trace_count;
  unsigned pos=(head+RAM_TRACE_CAP-count)%RAM_TRACE_CAP;
  unsigned first=RAM_TRACE_CAP-pos;if(first>count)first=count;
  memcpy(ram_copy,ram_trace+pos,first);
  if(count>first)memcpy(ram_copy+first,ram_trace,count-first);
  __asm__ volatile("" ::: "memory");
  if(seq==ram_trace_seq){ok=1;break;}
 }
 if(!ok)return 0;
 char header[384],path[128];const char *h="RAM_TRACE_TAIL HEX run model tachyon fw seq bytes omitted_bytes_or_events generation\n";
 unsigned n=strlen(h);memcpy(header,h,n);
 uint32_t v[]={start,model,tachyon,fw,seq,count,gap,ram_saved+1u};
 for(unsigned k=0;k<N(v);k++){hex8(header+n,v[k]);n+=8;header[n++]=' ';}
 header[n-1]='\n';
 if(compact_log){
  const char *tag="GE27 HEX path fallback sync_returns edge_misses N09stage N09rc ";
  unsigned l=strlen(tag);memcpy(header+n,tag,l);n+=l;
  uint32_t meta[]={ge_path,ge_generic_only,ge_sync_returns,ge_edge_misses,early_stage,early_rc};
  for(unsigned i=0;i<N(meta);i++){hex8(header+n,meta[i]);n+=9;header[n-1]=' ';}
  header[n-1]='\n';
 }
 for(unsigned vol=0;vol<2;vol++){
  const char *root=(vol?REC_ROOT_EF:REC_ROOT_MS);
  const char *leaf=(ram_saved&1u)?"_ram1.txt":"_ram0.txt";
  unsigned a=strlen(root),b=strlen(leaf);
  if(a+b+1>sizeof(path))return 0;
  memcpy(path,root,a);memcpy(path+a,leaf,b+1);
  int fd=sceIoOpen(path,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0666);
  if(fd<0)continue;
  int rc=write_all(fd,header,n);
  if(!rc&&compact_log&&prefix_len)rc=write_all(fd,buffer,prefix_len);
  if(!rc&&compact_log){
   static char history[2048];
   const char *legend="EVENTS HEX seq us kind mode a b c d (1=signal 2=GE 3=restore 4=exit)\n";
   unsigned len=strlen(legend),end=route_seq;memcpy(history,legend,len);
   for(unsigned i=end>24?end-24:0;i<end;i++){
    uint32_t ev[8];unsigned key=sceKernelCpuSuspendIntr();
    memcpy(ev,route_history[i%24],sizeof(ev));sceKernelCpuResumeIntr(key);
    if(ev[0]!=i+1)continue;
    for(unsigned j=0;j<8;j++){hex8(history+len,ev[j]);len+=9;history[len-1]=' ';}
    history[len-1]='\n';
   }
   memcpy(history+len,"TAIL_BEGIN\n",11);len+=11;
   rc=write_all(fd,history,len);
  }
  if(!rc&&count)rc=write_all(fd,ram_copy,count);
  if(!rc&&extra_n)rc=write_all(fd,extra,extra_n);
  static const char end[]="\nRAM_TRACE_END\n";
  if(!rc)rc=write_all(fd,end,sizeof(end)-1);
  int closed=sceIoClose(fd);
  if(!rc&&closed>=0){ram_saved++;ram_saved_gap=gap;return 1;}
 }
 ram_save_errors++;return 0;
}
/* Parts stay in the same unique run directory and on the same volume. */
static int trace_path(char *p,unsigned cap,unsigned part){
 char leaf[]="trace00.txt";
 if(part>=TRACE_PARTS)return 0;
 if(part)leaf[6]=(char)('0'+part);
 const char *name=part?leaf:"trace.txt";
 if(!trace_flat)return join(p,cap,dir,name);
 /* Flat recovery files keep the same session/part names but do not
  * depend on mkdir or a usable subdirectory. */
 unsigned x=(unsigned)strlen(dir),y=(unsigned)strlen(name);
 if(x+y+2>cap)return 0;
 memcpy(p,dir,x);p[x]='_';memcpy(p+x+1,name,y+1);return 1;
}
/* New session folder instead of overwriting stale evidence. No IDStorage,
 * network identifiers, flash contents, user/game RAM or framebuffer pixels. */
static int dir_exists_rc(int rc){return rc==-17 || (uint32_t)rc==0x80010011u;}
static int open_log_on(const char *root,int vsh){
 unsigned i;char name[24],path[128];
 if(recognition_enabled&&rec_session_dirs>=REC_SESSION_DIR_LIMIT)return -28;
 int rc=sceIoMkdir(root,0777);
 if(rc<0&&!dir_exists_rc(rc))return rc;
 for(i=0;i<32;i++){
  memcpy(name,vsh?"xmb_":"run_",4);hex8(name+4,start+i);
  if(!join(dir,sizeof(dir),root,name))return -1;
  rc=sceIoMkdir(dir,0777);
  if(rc<0){if(dir_exists_rc(rc))continue;return rc;}
  if(recognition_enabled)rec_session_dirs++;
  if(!trace_path(path,sizeof(path),0))return -1;
  logfd=sceIoOpen(path,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0666);
  return logfd<0?logfd:0;
 }
 return -17;
}
/* New route: a successful open is not proof of a working log. Require
 * the first write, close, and append reopen before selecting the volume.
 * The attempt is still pre-session, so a failed route may fall back. */
static int open_flat_log_on(const char *root,int vsh){
 char path[128],name[24];unsigned len=(unsigned)strlen(root);
 if(len+14u>=sizeof(dir))return -1;
 if(rec_session_dirs>=REC_SESSION_DIR_LIMIT)return -28;
 memcpy(dir,root,len);
 dir[len++]='_';
 memcpy(name,vsh?"xmb_":"run_",4);
 for(unsigned i=0;i<32;i++){
  hex8(name+4,start+i);memcpy(dir+len,name,13);
  if(!trace_path(path,sizeof(path),0))return -1;
  logfd=sceIoOpen(path,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_EXCL,0666);
  if(logfd>=0){rec_session_dirs++;return 0;}
  if(!dir_exists_rc(logfd))return logfd;
 }
 return -17;
}
static int open_rec_log_on(const char *root,int vsh,int flat){
 static const char header[]="EXP21_FIX27 RECOGNIZED LOG_OPEN\n";
 char path[128];trace_flat=flat;
 int rc=flat?open_flat_log_on(root,vsh):open_log_on(root,vsh);
 if(rc<0)return rc;
 rc=write_all(logfd,header,sizeof(header)-1);
 int close_rc=sceIoClose(logfd);logfd=-1;
 if(rc<0||close_rc<0)return rc<0?rc:close_rc;
 if(!trace_path(path,sizeof(path),0))return -1;
 logfd=sceIoOpen(path,PSP_O_WRONLY|PSP_O_APPEND,0666);
 if(logfd<0)return logfd;
 trace_bytes=sizeof(header)-1;used=trace_part=trace_final=trace_limit_reported=0;
 return 0;
}
static int open_log(int vsh){
 storage_ef=0;storage_tried_ef=storage_tried_ms=0;
 storage_rc_ef=storage_rc_ms=storage_flat_rc_ef=storage_flat_rc_ms=0;
 storage_flat_tried_ms=storage_flat_tried_ef=trace_flat=0;
 if(recognition_enabled){
  storage_tried_ms=1;storage_rc_ms=open_rec_log_on(REC_ROOT_MS,vsh,0);
  if(!storage_rc_ms)return 1;
  if(running){
   storage_tried_ef=1;storage_rc_ef=open_rec_log_on(REC_ROOT_EF,vsh,0);
   if(!storage_rc_ef){storage_ef=1;return 1;}
  }
  if(running){
   storage_flat_tried_ms=1;storage_flat_rc_ms=open_rec_log_on(REC_ROOT_MS,vsh,1);
   if(!storage_flat_rc_ms)return 1;
  }
  if(running){
   storage_flat_tried_ef=1;storage_flat_rc_ef=open_rec_log_on(REC_ROOT_EF,vsh,1);
   if(!storage_flat_rc_ef){storage_ef=1;return 1;}
  }
  dir[0]=0;logfd=-1;trace_flat=0;return 0;
 }
 /* Keep the measured 05g preference in this step. Other diagnostic
  * routes try ms0 first; ef0 is a fallback. A live trace never switches. */
 if(model==4){
  storage_tried_ef=1;storage_rc_ef=open_log_on(ROOT_EF,vsh);
  if(!storage_rc_ef){storage_ef=1;return 1;}
 }
 storage_tried_ms=1;storage_rc_ms=open_log_on(ROOT_MS,vsh);
 if(!storage_rc_ms)return 1;
 if(boot_active&&!storage_tried_ef){
  storage_tried_ef=1;storage_rc_ef=open_log_on(ROOT_EF,vsh);
  if(!storage_rc_ef){storage_ef=1;return 1;}
 }
 dir[0]=0;logfd=-1;return 0;
}
/* Bounded retry, before hardware access. A hung syscall itself cannot be
 * timed out. Leave known working trace behavior unchanged. */
static int open_new_log(int vsh){
 if(open_log(vsh))return 1;
 if(!running)return 0;
 sceKernelDelayThread(50000);
 return running&&open_log(vsh);
}
static void report_storage(void){
 out(storage_ef?"STORAGE ef0:\n":"STORAGE ms0:\n");
 if(recognition_enabled||boot_active){uint32_t a[]={storage_tried_ef,(uint32_t)storage_rc_ef,
   storage_tried_ms,(uint32_t)storage_rc_ms};
  line("STORAGE_ATTEMPT ef_tried ef_rc ms_tried ms_rc",a,N(a));
  if(recognition_enabled){uint32_t b[]={trace_flat,storage_flat_tried_ms,(uint32_t)storage_flat_rc_ms,
   storage_flat_tried_ef,(uint32_t)storage_flat_rc_ef};line("STORAGE_FLAT selected ms_tried ms_rc ef_tried ef_rc",b,N(b));}
 }
}
static void boot_report(const char *stage,uint32_t a,uint32_t b,uint32_t c){
 if(boot_active)ptv_boot_emit(&main_boot,stage,sceKernelGetSystemTimeLow(),a,b,c);
}
static void boot_begin(uint32_t entry,int app){
 if(boot_active)return;
 boot_active=1;ptv_boot_init(&main_boot,entry);
 boot_report("WORKER_ENTRY",(uint32_t)app,model,fw);
}
static unsigned checkpoint_count,checkpoint_total_max,checkpoint_over16;
static int checkpoint_io(void){
 char p[128];int strict=recognition_enabled||auto_ge||boot_active||model==4||model==8;
 drain();if(logfd<0)return 0;
 int rc=sceIoClose(logfd);logfd=-1;
 if(rc<0){io_errors++;if(strict)return 0;}
 if(!trace_path(p,sizeof(p),trace_part))return 0;
 logfd=sceIoOpen(p,PSP_O_WRONLY|PSP_O_APPEND,0666);
 if(logfd<0){
  io_errors++;
  /* Same file only, never truncate or switch a live session. */
  if(strict&&running){logfd=sceIoOpen(p,PSP_O_WRONLY|PSP_O_APPEND,0666);if(logfd<0)io_errors++;}
 }
 return logfd>=0;
}
/* Measure synchronous audit overhead only on experimental boards. */
static int checkpoint(void){
 if(!recognition_enabled&&!auto_ge&&!boot_active&&model!=4&&model!=8)return checkpoint_io();
 unsigned t=now();int had_log=logfd>=0,ok=checkpoint_io();unsigned elapsed=now()-t;
 if(recognition_enabled&&had_log&&!ok)ram_trace_gap++;
 checkpoint_count++;
 if(elapsed>checkpoint_total_max)checkpoint_total_max=elapsed;
 if(elapsed>=16667u)checkpoint_over16++;
 return ok;
}
/* Reserve room for a complete PRE record. Rotate only while the caller has
 * established non-owned/native scanout; never reopen a live display surface.
 * On failure the caller must stop new risky operations, not skip cleanup. */
static int trace_prepare_room(int safe_to_rotate,unsigned room){
 if(logfd<0||!running)return 0;
 if(room<TRACE_SOFT&&trace_bytes<TRACE_SOFT-room)return 1;
 if(!safe_to_rotate||trace_part+1>=TRACE_PARTS){
  if(!trace_limit_reported){
   trace_limit_reported=1;trace_final=1;
   out(recognition_enabled?"\nTRACE_LIMIT_RAM_CONTINUATION\n":"\nTRACE_LIMIT_NO_NEW_AUDITED_OPERATION\n");
  }
  return 0;
 }
 char path[128];unsigned nextpart=trace_part+1;
 if(!trace_path(path,sizeof(path),nextpart))return 0;
 trace_final=1;
 uint32_t v[]={nextpart,now()};out("\n");line("TRACE_NEXT part us",v,N(v));
 drain();if(logfd<0)return 0;
 int rc=sceIoClose(logfd);logfd=-1;
 if(rc<0){io_errors++;return 0;}
 logfd=sceIoOpen(path,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_EXCL,0666);
 if(logfd<0){io_errors++;return 0;}
 trace_part=nextpart;trace_bytes=0;trace_final=0;trace_limit_reported=0;
 uint32_t a[]={trace_part,now(),model,tachyon,fw,bank};
 out(recognition_enabled?"EXP21_FIX27 TRACE_CONTINUATION\n":"EXP21_FIX13 TRACE_CONTINUATION\n");line("TRACE_PART part us model tachyon fw bank",a,N(a));
 return checkpoint()&&running;
}
static int trace_prepare(int safe_to_rotate){return trace_prepare_room(safe_to_rotate,TRACE_STAGE_ROOM);}
/* Hardware evidence is held in the current sample/journal, not in a
 * successful filesystem write. Preserve historic host-only behavior. */
static int ge_trace_room(int safe){
 if(!recognition_enabled)return trace_prepare(safe);
 if(logfd>=0&&!trace_limit_reported&&!trace_prepare(safe))ram_trace_gap++;
 return running;
}
static int ge_trace_flush(void){
 if(!recognition_enabled)return checkpoint();
 if(logfd>=0&&!trace_limit_reported)checkpoint();
 return running;
}

static void report_checkpoint_cost(void){
 if(recognition_enabled||auto_ge||boot_active||model==4||model==8){uint32_t a[]={checkpoint_count,checkpoint_total_max,checkpoint_over16};
  line("CHECKPOINT_COST count max_us ge16667",a,N(a));}
}
#include "guard.h"
#include "native_policy.h"
static int experimental_ge_board(void){return !recognition_enabled&&(model==4||model==8);}
static int ge_audit_required(void){return recognition_enabled||auto_ge||experimental_ge_board();}
static int ge_initial_limit(unsigned attempts){
 if(ge_first_visible||!ge_audit_required())return 0;
 if(recognition_enabled)return attempts>=GE09_INITIAL_ATTEMPTS||
   now()-ge_rec_start>=(auto_ge?AUTO_GE_INITIAL_WINDOW_US:GE09_INITIAL_WINDOW_US);
 return attempts>=GE09_INITIAL_ATTEMPTS||
        (auto_ge?now()-auto_ge_start>=AUTO_GE_INITIAL_WINDOW_US:now()>=GE09_INITIAL_WINDOW_US);
}
static unsigned pre_mode,game_window=1;
static int old_aspect=-1;
static int complete_sample(const Row *r){
 unsigned need=ptv_required_mask(r->bank);
 return need&&(r->mask&need)==need;
}
static int basic_allowed(unsigned b,int m,int w,int h){
 return ptv_required_mask(b)&&ptv_tv_signal(ptv_signal((uint32_t)m,(uint32_t)w,(uint32_t)h));
}
#include "recognition.inc"
static void sample(Row *r){
 if(recognition_enabled){sample_recognized(r);return;}
 int m=-1,w=0,h=0,s=0,f=-1;void *fb=0;unsigned i;memset(r,0,sizeof(*r));r->t=now();r->v0=sceDisplayGetVcount();r->mr=sceDisplayGetMode(&m,&w,&h);r->mode=m;r->w=w;r->h=h;r->fr=sceDisplayGetFrameBuf(&fb,&s,&f,0);r->fb=(uint32_t)(uintptr_t)fb;r->stride=s;r->fmt=f;r->bank=bank;
 /* Restrict MMIO to active TV modes seen on both machines. No unknown
  * register reads on LCD, unknown hardware or invalid mode. */
 if(r->mr==0&&basic_allowed(bank,m,w,h)&&(model!=4||m==0x2d2)){
  uint32_t base=0xBE140000u+(bank==2?0x100u:0u);
  if(model==4){
   r->reg[0]=MM(base);r->legacy=MM(0xBE140000u);
   if(r->reg[0]!=3||r->legacy!=0)goto api_pending;
  }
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
api_pending:
 fb=0;s=0;f=-1;
 r->pr=sceDisplayGetFrameBuf(&fb,&s,&f,1);
 r->pending=(uint32_t)(uintptr_t)fb;r->pstride=s;r->pfmt=f;
 r->v1=sceDisplayGetVcount();
}
static void log_caps(const Row *r);
static void log_row(const Row *r){uint32_t a[]={r->t,r->v0,r->v1,r->mr,r->mode,r->w,r->h,r->fr,r->fb,r->stride,r->fmt,r->bank,r->mask};line("ROW",a,N(a));uint32_t q[]={r->pr,r->pending,r->pstride,r->pfmt,r->legacy};line(" NEXT",q,N(q));if(r->mask&1)line(" BASIC",r->reg,N(basic));if(r->mask&2)line(" EXT",r->scaler,N(ext));if(r->mask&4)line(" SYS",r->sys,N(sysreg));if(r->mask&8)line(" DMAC",r->dma,N(dmac));log_caps(r);
 if(recognition_enabled){
  uint32_t obs[]={r->rec_reason,r->rec_candidate,r->rec_read_bank,r->rec_observed,r->rec_regions,
     r->rec_ctrl_l,r->rec_ctrl_m,r->rec_coherent,r->rec_clock,r->rec_dma_agrees,r->sys[0],r->sys[1]};
  line(" RECOGNITION reason candidateBank readBank observed regions ctrlL ctrlM coherent clock dmaMatch sys0 sys1",obs,N(obs));
  uint32_t words[]={r->rec_basic_words,r->rec_ext_words,r->rec_dma_words,r->rec_bus};
  line(" READ_WORDS basic ext dma bus",words,N(words));
  if(!r->rec_coherent){
   if(r->rec_basic_words||(r->rec_observed&PTV_READ_BASIC))line(" BASIC_PARTIAL",r->reg,N(basic));
   if(r->rec_ext_words||(r->rec_observed&PTV_READ_EXT))line(" EXT_PARTIAL",r->scaler,N(ext));
   if(r->rec_dma_words||(r->rec_observed&PTV_READ_DMA))line(" DMAC_PARTIAL",r->dma,N(dmac));
  }
 }
 rows++;
}
static int changed(const Row *a,const Row *b){return a->bank!=b->bank||a->legacy!=b->legacy||a->pr!=b->pr||a->pstride!=b->pstride||a->pfmt!=b->pfmt||a->mr!=b->mr||a->mode!=b->mode||a->w!=b->w||a->h!=b->h||a->fr!=b->fr||(!a->fb)!=(!b->fb)||a->stride!=b->stride||a->fmt!=b->fmt||a->mask!=b->mask||memcmp(a->reg,b->reg,sizeof(a->reg))||memcmp(a->scaler,b->scaler,sizeof(a->scaler))||memcmp(a->sys,b->sys,sizeof(a->sys))||memcmp(a->dma+1,b->dma+1,3*sizeof(uint32_t));}
#define LOW 0x200000u
#define HIGH 0x400000u
#define OUT0 0x04200000u
#define TV_W 720
#define TV_H 480
#define TV_STRIDE 768
#define OUT_BYTES (TV_STRIDE*TV_H*2u)
#define OUT1 (OUT0+OUT_BYTES)
#define PHYS(x) ((uint32_t)(uintptr_t)(x)&0x1fffffffu)
#include "capabilities.inc"
#include "ge_recognized.inc"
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
/* Signal profiles are observations, not model IDs. The new measured
 * interlace variant remains opt-in, even when every field matches. */
enum GeProfile { GE_PROFILE_UNKNOWN=0,GE_PROFILE_P0=1,GE_PROFILE_I7=2,GE_PROFILE_I27=3 };
static unsigned ge_profile_optin;
static unsigned modern_ge_profile(const Row *r){
 if(!(r->mask&PTV_READ_EXT)||r->bank!=PTV_BANK_MODERN)return GE_PROFILE_UNKNOWN;
 if(r->mode==0x2d2u&&r->scaler[7]==0&&r->scaler[8]==1)return GE_PROFILE_P0;
 if(r->mode!=0x6d1u||r->scaler[8]!=3)return GE_PROFILE_UNKNOWN;
 if(r->scaler[7]==7)return GE_PROFILE_I7;
 /* FIX12 09g measured tuple: the extra 0x20 bit is not interpreted,
  * cleared, masked away, or extrapolated to other flag values. */
 if(r->scaler[7]==0x27u&&!(r->scaler[0]|r->scaler[1]|r->scaler[2]|
    r->scaler[3]|r->scaler[4]|r->scaler[5]|r->scaler[6]))return GE_PROFILE_I27;
 return GE_PROFILE_UNKNOWN;
}
static int profile_raw_ok(const Row *r){
 /* Hardware-format mapping is already used by the working Native path.
  * For the experimental signal profile require both raw-format observations
  * to agree with the API format, not merely be within the valid range. */
 return r->fmt<=3&&r->reg[2]==r->dma[1]&&
        r->dma[1]==(uint32_t)ptv_native_hw_format(r->fmt);
}
static int eligible(const Row *r){
 if(recognition_enabled)return ge_rec_candidate(r);
 int i=r->mode==0x6d1;
 /* Require actual game shape and an observed, unambiguous bank. The
  * existing flag-value and source/ownership guards remain unchanged. */
 if(r->mr||!ptv_game_signal(ptv_signal(r->mode,r->w,r->h)))return 0;
 if(!(r->mask&PTV_READ_BASIC))return 0;
 if(r->bank==PTV_BANK_LEGACY){
  if(ptv_active_bank(r->reg[0],r->legacy)!=PTV_BANK_LEGACY)return 0;
 }else if(r->bank==PTV_BANK_MODERN){
  if(ptv_active_bank(r->legacy,r->reg[0])!=PTV_BANK_MODERN)return 0;
  unsigned profile=modern_ge_profile(r);
  if(!profile||(profile==GE_PROFILE_I27&&(!ge_profile_optin||!profile_raw_ok(r))))return 0;
 }else return 0;
 return (facts(r)&0xbf)==0xbf && r->reg[0]==3 && !r->legacy &&
 (r->bank==1 ? (r->reg[1]==game_window) : (r->reg[10]==(i?479u:480u) && r->reg[11]==(i?103u:104u))) &&
 r->fmt<=3 && r->pfmt==r->fmt && r->dma[1]<=3 && r->pstride==512 &&
 r->stride==512 && game_addr(r->fb,r->fmt) && game_addr(r->pending,r->pfmt);
}
#ifdef HOST_TEST
static void record(const Row *r){
 log_row(r);
 uint32_t a[]={facts(r),eligible(r)};
 line(" FLAGS observed eligible",a,N(a));
 if((a[0]&0x54)==0x54)out(" WIDE_REFERENCE\n");
 if(a[1])out(" UNSCALED_GAME_MATCH\n");
 else if(r->mode==0x6d1 || r->mode==0x2d2){
  unsigned f=a[0];
  out(r->bank==PTV_BANK_LEGACY?" CHECK LEGACY_LAYOUT":" CHECK MODERN_LAYOUT");
  if(!f)out(" SAMPLE_OR_BANK");
  else{
   if(!(f&2))out(" TIMING");
   if(!(f&4))out(" SCALER_ACTIVE");
   if(!(f&8))out(" WINDOW_GEOMETRY");
   if(!(f&16))out(" FB_DMA");
   if(!(f&32))out(" DMA_WIDTH");
   if(!(f&128))out(" QUEUE_OR_UPPER");
   if(r->bank==PTV_BANK_MODERN){
    unsigned profile=modern_ge_profile(r);
    if(!profile)out(" EXT_FLAGS");
    else if(profile==GE_PROFILE_I27){
     if(!ge_profile_optin)out(" PROFILE_OPT_IN");
     if(!profile_raw_ok(r))out(" RAW_FORMAT");
    }
   }
   if(!source_ok(r->fb,r->stride,r->fmt))out(" SOURCE_LAYOUT");
   if(r->pending&&!source_ok(r->pending,r->pstride,r->pfmt))out(" NEXT_LAYOUT");
  }
  out("\n");
 }
}
#endif
#include "config.inc"
#include "probe.inc"
#ifdef HOST_TEST
extern int native_run(volatile int *,unsigned,unsigned);
#endif
extern int sceLcdc_driver_451FE1A1(int);
extern int sceLcdc_driver_E9DBD35F(int,int,int,int);
#include "startup.inc"
#include "native_recognized.inc"
#ifdef HOST_TEST
static int early03(const Row *r){
 return complete_sample(r)&&!r->legacy&&!r->mr&&!r->fr&&r->fb&&r->fmt<=3&&
  r->stride==768&&r->v0==r->v1&&PHYS(r->dma[0])==PHYS(r->fb)&&
  r->dma[2]==720&&r->dma[3]==768&&
  pre_ge(r->mode,r->w,r->h,r->reg[0],r->reg[6],r->reg[10]);
}
/* Unknown board layouts: API-only by default. 09g Modern is an explicit
 * experimental opt-in, not a verified hardware mapping. */
static int new_board(void){return (model==4&&tachyon==0x00720000u)||(model==8&&tachyon==0x00810000u);}
static int experimental09(void){
 if(model!=8||tachyon!=0x00810000u)return 0;
 int fd=sceIoOpen("ms0:/PSPTVFullscreen_09G_EXPERIMENT.txt",PSP_O_RDONLY,0);
 if(fd<0)return 0;
 return sceIoClose(fd)>=0;
}
/* Keep old evidence fields for comparing FIX12 and FIX13 logs. */
static uint32_t lcdc_export_masks[2];
static PtvApiResult lcdc_api[2];
static void report_api_route(PtvRole role,PtvApiResult r){
 uint32_t v[]={r.nid,r.provider,r.mask,!!r.address,r.alias_mask};
 out("EXPORT_BIND ");line(ptv_api_desc[role].name,v,N(v));
}
static void report_hw_exports(void){
 PtvApiResult set=api_find(PTV_DISPLAY_SET,1),get=api_find(PTV_DISPLAY_GET,1);
 uint32_t d[]={!!set.address,!!get.address};
 line("EXPORT_DISPLAY setfb getfb",d,N(d));
 report_api_route(PTV_DISPLAY_SET,set);report_api_route(PTV_DISPLAY_GET,get);
 for(unsigned i=PTV_GE_SIZE;i<=PTV_GE_CALLBACK_UNSET;i++){
  PtvApiResult r=api_find((PtvRole)i,1);
  uint32_t a[]={r.nid,!!r.address};line("EXPORT_GE nid found",a,N(a));
  report_api_route((PtvRole)i,r);
 }
 out("EXPORT_LCDC_CANDIDATES 0=sceLcdc_Driver 1=sceLcdc_Service 2=sceLcdc_driver 3=sceLCDC_Driver 4=sceLowIO_Driver\n");
 for(unsigned i=0;i<2;i++){
  PtvRole role=(PtvRole)(PTV_LCDC_SELECT+i);
  lcdc_api[i]=api_find(role,1);
  lcdc_export_masks[i]=lcdc_api[i].mask;
  uint32_t a[]={lcdc_api[i].nid,lcdc_api[i].mask};
  line("EXPORT_LCDC nid candidate_mask",a,N(a));
  report_api_route(role,lcdc_api[i]);
  uint32_t alias[]={ptv_api_desc[role].evidence_alias,lcdc_api[i].alias_mask};
  line("EXPORT_LCDC_ALIAS observation_only",alias,N(alias));
 }
 out("EXPORTS resolution_only; zero=not_resolved; not_hardware_proof\n");
 if(recognition_enabled)report_abi_observations();
}
/* The experimental Native call must use the actual pair proven by lookup,
 * never a possibly different static import. Re-resolve before each call. */
static int lcdc_pair_current(void){
 PtvApiResult a=api_find(PTV_LCDC_SELECT,0),b=api_find(PTV_LCDC_REFRESH,0);
 return ptv_lcdc_pair(a,b)&&ptv_api_same(a,lcdc_api[0])&&ptv_api_same(b,lcdc_api[1]);
}
/* API-only observations. Keep normal framebuffer cycling out of the trace,
 * but record new addresses and shape changes. Reserve periodic rows even
 * during a transition storm; no hardware access or display hooks here. */
#define API_POLL_US 50000u
#define API_HEARTBEAT_US 750000u
#define API_EVENT_LIMIT 280u
#define API_ADDRESS_LIMIT 16u
static int api_new_address(uint32_t *list,unsigned *count,uint32_t addr,unsigned *overflow){
 if(!addr)return 0;
 for(unsigned i=0;i<*count;i++)if(list[i]==addr)return 0;
 if(*count==API_ADDRESS_LIMIT){(*overflow)++;return 0;}
 list[(*count)++]=addr;return 1;
}
/* STEP07: separate opt-in, read-only 09g investigation. Bank stays zero
 * throughout API sampling. No DMA, GE, hooks, preset calls or MMIO writes. */
#define NATIVE09_MARKER "ms0:/PSPTVFullscreen_09G_NATIVE_EXPERIMENT.txt"
#define LCDC09_MARKER "ms0:/PSPTVFullscreen_09G_LCDC_PROBE.txt"
static int lcdc09_optin(void){
 if(model!=8||tachyon!=0x00810000u)return 0;
 int fd=sceIoOpen(LCDC09_MARKER,PSP_O_RDONLY,0);
 if(fd<0)return 0;
 return sceIoClose(fd)>=0;
}
static unsigned lcdc09_mode_bit(const Row *r){
 if(r->mr||r->fr||r->pr||!r->fb||!basic_allowed(2,r->mode,r->w,r->h))return 0;
 switch(r->mode){case 0xd1:return 1;case 0x1d1:return 2;case 0xd2:return 4;
 case 0x1d2:return 8;case 0x6d1:return 16;case 0x2d2:return 32;default:return 0;}
}
/* Commit a stage/address list before any risky read. Recheck API mode after
 * file I/O. Return -1 on I/O failure, 0 on changed mode, 1 on success. */
static int lcdc09_group(const Row *expected,unsigned stage,uint32_t base,
                        const uint32_t *offset,unsigned n,uint32_t *values){
 if(!trace_prepare(1))return -1;
 uint32_t a[]={stage,expected->mode,base};line("LCDC09_PRE stage mode base",a,N(a));
 line("LCDC09_OFFSETS",offset,n);
 if(!checkpoint())return -1;
 if(!running)return 0;
 Row r;sample(&r);
 if(lcdc09_mode_bit(&r)!=lcdc09_mode_bit(expected)||r.stride!=expected->stride||r.fmt!=expected->fmt){out("LCDC09_ABORT_MODE_CHANGE\n");return 0;}
 for(unsigned i=0;i<n;i++)values[i]=MM(base+offset[i]);
 line("LCDC09_VALUES",values,n);
 return checkpoint()?1:-1;
}
/* STEP10: compare measured geometry with the existing 04g Native guards.
 * Evidence only: split checkpointed snapshots are not an atomic MMIO read. */
enum Native09Evidence { N09_UNKNOWN=0,N09_P_BASE=1,N09_I_BASE=2,
 N09_P_SCALED=3,N09_I_SCALED=4,N09_I_EARLY=5,N09_I_LATE=6 };
static unsigned native09_geometry(const Row *r,const uint32_t *b,const uint32_t *e,unsigned done){
 if(ptv_native_early_shape(r->mode,r->w,r->h,b[5],b[9]))
  return done<=PTV_NATIVE_EARLY_US?N09_I_EARLY:N09_I_LATE;
 PtvGeometry g={r->mode,r->w,r->h,b[0],b[5],b[9],b[11],b[10],b[12],b[13],e[0],e[1],e[2]};
 switch(ptv_modern_geometry(&g)){
 case PTV_GEOM_P_BASE:return N09_P_BASE;
 case PTV_GEOM_I_BASE:return N09_I_BASE;
 case PTV_GEOM_P_SCALED:return N09_P_SCALED;
 case PTV_GEOM_I_SCALED:return N09_I_SCALED;
 default:return N09_UNKNOWN;
 }
}
static int native09_evidence(const Row *r,const uint32_t *b,const uint32_t *e){
 Row end;sample(&end);
 if(lcdc09_mode_bit(&end)!=lcdc09_mode_bit(r)||end.stride!=r->stride||end.fmt!=r->fmt){
  out("NATIVE09_INCOHERENT_API\n");return checkpoint()?1:-1;
 }
 log_split_caps(r,PTV_BANK_MODERN,b,e);
 int aspect=ge_aspect();
 unsigned done=now(),kind=native09_geometry(r,b,e,done);
 uint32_t a[]={r->t,done,r->mode,kind,(uint32_t)aspect,(uint32_t)ptv_native_preset(aspect),
  lcdc_export_masks[0],lcdc_export_masks[1],(uint32_t)ptv_native_hw_format(r->fmt)};
 line("NATIVE09_EVIDENCE start_us done_us mode kind aspect preset_candidate select_mask refresh_mask hw_fmt_candidate",a,N(a));
 out("NATIVE09 OBSERVATION_ONLY; NOT_CALL_PERMISSION\n");
 return checkpoint()?1:-1;
}
static int lcdc09_snapshot(const Row *r,uint32_t *b,uint32_t *e){
 static const uint32_t ctrl[]={0};uint32_t modern,legacy,m2,l2;
 int rc=lcdc09_group(r,1,0xBE140100u,ctrl,1,&modern);
 if(rc<=0)return rc;
 if(modern!=3){out("LCDC09_STOP_MODERN_CTRL\n");return 0;}
 rc=lcdc09_group(r,2,0xBE140000u,ctrl,1,&legacy);
 if(rc<=0)return rc;
 if(ptv_active_bank(legacy,modern)!=PTV_BANK_MODERN){out("LCDC09_STOP_OPPOSITE_CTRL\n");return 0;}
 rc=lcdc09_group(r,3,0xBE140100u,basic+1,N(basic)-1,b);
 if(rc<=0)return rc;
 rc=lcdc09_group(r,4,0xBE140000u,ext,N(ext),e);
 if(rc<=0)return rc;
 rc=lcdc09_group(r,5,0xBE140100u,ctrl,1,&m2);if(rc<=0)return rc;
 rc=lcdc09_group(r,6,0xBE140000u,ctrl,1,&l2);if(rc<=0)return rc;
 if(m2!=modern||l2!=legacy){out("LCDC09_BANK_CHANGED\n");return checkpoint()?0:-1;}
 out("LCDC09_SCAN_COMPLETE\n");return 1;
}
static int lcdc09_scan(const Row *r){
 uint32_t b[N(basic)-1],e[N(ext)];int rc=lcdc09_snapshot(r,b,e);
 return rc>0?native09_evidence(r,b,e):rc;
}
static int native09_optin(int vsh){
 if(vsh||model!=8||tachyon!=0x00810000u)return 0;
 int fd=sceIoOpen(NATIVE09_MARKER,PSP_O_RDONLY,0);
 if(fd<0||sceIoClose(fd)<0)return 0;
 fd=sceIoOpen("ms0:/EXP21_FIX11_TRACE_ONLY.txt",PSP_O_RDONLY,0);
 if(fd>=0){sceIoClose(fd);return 0;}
 return fd==-2||(uint32_t)fd==0x80010002u;
}
static int native09_api_ok(const Row *r){
 return lcdc09_mode_bit(r)==32 && r->stride==512 && r->pstride==512 &&
  r->fmt<=3 && r->pfmt==r->fmt && r->pending &&
  PHYS(r->fb)>=0x04000000u && PHYS(r->fb)<=0x04180000u &&
  PHYS(r->pending)>=0x04000000u && PHYS(r->pending)<=0x04180000u;
}
static int native09_check(Row *r){
 uint32_t b[N(basic)-1],e[N(ext)];Row end;
 sample(r);if(!native09_api_ok(r))return N09_UNKNOWN;
 if(lcdc09_snapshot(r,b,e)<=0)return N09_UNKNOWN;
 sample(&end);if(!native09_api_ok(&end)||end.fmt!=r->fmt)return N09_UNKNOWN;
 return native09_geometry(r,b,e,now());
}
/* Single explicit progressive trial; no late interlace preset, raw writes,
 * retries, guessed rollback, or GE fallback in this session. */
static PtvNativeResult native09_attempt(void){
 Row r,end;int kind,aspect,preset,rc;
 /* The old staged probe reads raw addresses. Do not reuse it as the
  * new recognition backend; stage06 uses the guarded Native route. */
 if(recognition_enabled){out("NATIVE_LEGACY_PROBE_DISABLED\n");return PTV_NATIVE_NO_CALL;}
 if(!ptv_lcdc_pair(lcdc_api[0],lcdc_api[1])||!lcdc_pair_current()){out("NATIVE09_SKIP_EXPORTS\n");return PTV_NATIVE_NO_CALL;}
 kind=native09_check(&r);
 if(kind!=N09_P_BASE){out(kind==N09_P_SCALED?"NATIVE09_ALREADY_SCALED\n":"NATIVE09_SKIP_GEOMETRY\n");return ptv_native_result(0,kind==N09_P_SCALED);}
 aspect=ge_aspect();if(aspect<0||aspect>1){out("NATIVE09_SKIP_ASPECT\n");return PTV_NATIVE_NO_CALL;}
 preset=ptv_native_preset(aspect);
 {uint32_t a[]={now(),(unsigned)preset,r.fmt};line("NATIVE09_PRE_SELECT us preset fmt",a,N(a));}
 if(!checkpoint()||!running||now()>=PTV_NATIVE_STARTUP_US)return PTV_NATIVE_NO_CALL;
 if(native09_check(&end)!=N09_P_BASE||end.fmt!=r.fmt||!running||now()>=PTV_NATIVE_STARTUP_US)return PTV_NATIVE_NO_CALL;
 if(!lcdc_pair_current()){out("NATIVE09_EXPORT_CHANGED\n");return PTV_NATIVE_NO_CALL;}
 sample(&end);if(!native09_api_ok(&end)||end.fmt!=r.fmt||!running||now()>=PTV_NATIVE_STARTUP_US){out("NATIVE09_API_CHANGED\n");return PTV_NATIVE_NO_CALL;}
 rc=((int(*)(int))lcdc_api[0].address)(preset);
 {uint32_t a[]={now(),(uint32_t)rc};line("NATIVE09_SELECT_RESULT us rc",a,N(a));}
 if(!checkpoint()||rc||!running)return PTV_NATIVE_UNCONFIRMED;
 sceKernelDelayThread(PTV_NATIVE_STABLE_US);
 kind=native09_check(&r);
 if(kind==N09_P_SCALED){out("NATIVE09_SCALED_AFTER_SELECT\n");checkpoint();return PTV_NATIVE_CONFIRMED;}
 if(kind!=N09_P_BASE||!running||now()>=PTV_NATIVE_STARTUP_US){out("NATIVE09_SKIP_REFRESH_STATE\n");return PTV_NATIVE_UNCONFIRMED;}
 int hw=ptv_native_hw_format(r.fmt);
 {uint32_t a[]={now(),r.fmt,(unsigned)hw};line("NATIVE09_PRE_REFRESH us fmt hw",a,N(a));}
 if(!checkpoint()||!running||now()>=PTV_NATIVE_STARTUP_US)return PTV_NATIVE_UNCONFIRMED;
 if(native09_check(&end)!=N09_P_BASE||end.fmt!=r.fmt||!running||now()>=PTV_NATIVE_STARTUP_US)return PTV_NATIVE_UNCONFIRMED;
 if(!lcdc_pair_current()){out("NATIVE09_EXPORT_CHANGED\n");return PTV_NATIVE_UNCONFIRMED;}
 sample(&end);if(!native09_api_ok(&end)||end.fmt!=r.fmt||!running||now()>=PTV_NATIVE_STARTUP_US){out("NATIVE09_API_CHANGED\n");return PTV_NATIVE_UNCONFIRMED;}
 rc=((int(*)(int,int,int,int))lcdc_api[1].address)(1,480,272,hw);
 {uint32_t a[]={now(),(uint32_t)rc};line("NATIVE09_REFRESH_RESULT us rc",a,N(a));}
 if(!checkpoint()||rc||!running)return PTV_NATIVE_UNCONFIRMED;
 sceKernelDelayThread(1000000u);
 kind=native09_check(&r);
 out(kind==N09_P_SCALED?"NATIVE09_SCALED_AFTER_REFRESH\n":"NATIVE09_SCALE_NOT_CONFIRMED\n");checkpoint();
 return ptv_native_result(1,kind==N09_P_SCALED);
}
/* STEP12: PSP Go bank is unknown. Explicit opt-in on the actual log
 * volume only; no DMA, GE, native calls or writes. Each address gets its
 * own checkpoint so the last PRE identifies a possible hanging read. */
#define LCDC05_EF "ef0:/PSPTVFullscreen_05G_LCDC_PROBE.txt"
#define LCDC05_MS "ms0:/PSPTVFullscreen_05G_LCDC_PROBE.txt"
static int lcdc05_optin(int vsh){
 if(vsh||model!=4||tachyon!=0x00720000u)return 0;
 int fd=sceIoOpen(storage_ef?LCDC05_EF:LCDC05_MS,PSP_O_RDONLY,0);
 if(fd<0)return 0;
 return sceIoClose(fd)>=0;
}
static int lcdc05_read(const Row *expected,unsigned stage,uint32_t addr,uint32_t *value){
 Row r;unsigned bit=lcdc09_mode_bit(expected);
 if(!bit||!trace_prepare(1))return -1;
 uint32_t a[]={stage,expected->mode,addr};line("LCDC05_PRE stage mode addr",a,N(a));
 if(!checkpoint())return -1;
 if(!running)return 0;
 sample(&r);
 if(lcdc09_mode_bit(&r)!=bit||r.stride!=expected->stride||r.fmt!=expected->fmt){out("LCDC05_ABORT_MODE_CHANGE\n");return 0;}
 *value=MM(addr);
 uint32_t b[]={addr,*value};line("LCDC05_VALUE addr value",b,N(b));
 return checkpoint()?1:-1;
}
static int lcdc05_scan(const Row *r){
 uint32_t modern,legacy,b[N(basic)-1],e[N(ext)],m2,l2;int rc;
 rc=lcdc05_read(r,1,0xbe140100u,&modern);if(rc<=0)return rc;
 rc=lcdc05_read(r,2,0xbe140000u,&legacy);if(rc<=0)return rc;
 unsigned candidate=ptv_active_bank(legacy,modern);
 uint32_t c[]={modern,legacy,candidate};line("LCDC05_BANK_CANDIDATE modern legacy bank",c,N(c));
 if(!candidate){out("LCDC05_STOP_UNKNOWN_BANK\n");return checkpoint()?0:-1;}
 uint32_t base=0xbe140000u+(candidate==2?0x100u:0);
 for(unsigned i=0;i<N(b);i++){rc=lcdc05_read(r,3,base+basic[i+1],&b[i]);if(rc<=0)return rc;}
 if(candidate==2){
  for(unsigned i=0;i<N(e);i++){rc=lcdc05_read(r,4,0xbe140000u+ext[i],&e[i]);if(rc<=0)return rc;}
 }
 rc=lcdc05_read(r,5,0xbe140100u,&m2);if(rc<=0)return rc;
 rc=lcdc05_read(r,6,0xbe140000u,&l2);if(rc<=0)return rc;
 if(m2!=modern||l2!=legacy){out("LCDC05_BANK_CHANGED\n");return checkpoint()?0:-1;}
 log_split_caps(r,candidate,b,candidate==PTV_BANK_MODERN?e:NULL);
 if(candidate==2){unsigned kind=native09_geometry(r,b,e,now());uint32_t a[]={r->mode,kind};line("LCDC05_MODERN_GEOMETRY_CANDIDATE mode kind",a,N(a));}
 else {uint32_t a[]={r->mode,b[5],b[9],b[10],b[11],b[12],b[13]};line("LCDC05_LEGACY_GEOMETRY mode xres yres shifty shiftx realx realy",a,N(a));}
 out("LCDC05_SCAN_COMPLETE OBSERVATION_ONLY\n");return checkpoint()?1:-1;
}
/* STEP13: optional 05g Modern GE only. Bank remains zero until each
 * required address has been read with a saved PRE record, then the full
 * existing geometry/DMA/FB guard agrees. Legacy is evidence only. */
#define GE05_EF "ef0:/PSPTVFullscreen_05G_GE_EXPERIMENT.txt"
#define GE05_MS "ms0:/PSPTVFullscreen_05G_GE_EXPERIMENT.txt"
static int ge05_optin(int vsh){
 if(vsh||model!=4||tachyon!=0x00720000u)return 0;
 int fd=sceIoOpen(storage_ef?GE05_EF:GE05_MS,PSP_O_RDONLY,0);
 if(fd<0||sceIoClose(fd)<0)return 0;
 static const char *const trace[]={"ms0:/EXP21_FIX11_TRACE_ONLY.txt","ef0:/EXP21_FIX11_TRACE_ONLY.txt"};
 for(unsigned i=0;i<N(trace);i++){
  fd=sceIoOpen(trace[i],PSP_O_RDONLY,0);
  if(fd>=0){sceIoClose(fd);return 0;}
  /* Missing or unmounted volumes are allowed only for the alternate
   * volume; an ambiguous error on the selected volume fails closed. */
  if(fd!=-2&&(uint32_t)fd!=0x80010002u&&i==storage_ef)return 0;
 }
 return 1;
}
static int ge05_prepare(void){
 Row r,prev;unsigned count=0;memset(&prev,0,sizeof(prev));
 out("GE05 OPT_IN MODERN_CANDIDATE; NO_NATIVE\n");
 if(!checkpoint())return 0;
 while(active_run()&&now()<12000000u){
  sample(&r);
  if(lcdc09_mode_bit(&r)==32&&r.stride==512&&r.pstride==512&&
     r.fmt<=3&&r.pfmt==r.fmt&&game_addr(r.fb,r.fmt)&&game_addr(r.pending,r.pfmt)){
   count=(!count||changed(&r,&prev))?1:count+1;
   if(count>=3)break;
  }else count=0;
  prev=r;sceKernelDelayThread(50000u);
 }
 if(count<3||!running){out("GE05_NO_STABLE_PROGRESSIVE\n");return 0;}
 uint32_t modern,legacy,value;
 if(lcdc05_read(&r,10,0xbe140100u,&modern)<=0||modern!=3||
    lcdc05_read(&r,11,0xbe140000u,&legacy)<=0||legacy!=0){out("GE05_BANK_NOT_MODERN\n");return 0;}
 for(unsigned i=1;i<N(basic);i++)if(lcdc05_read(&r,12,0xbe140100u+basic[i],&value)<=0)return 0;
 for(unsigned i=0;i<N(ext);i++)if(lcdc05_read(&r,13,0xbe140000u+ext[i],&value)<=0)return 0;
 for(unsigned i=0;i<N(dmac);i++)if(lcdc05_read(&r,14,dmac[i],&value)<=0)return 0;
 for(unsigned i=0;i<N(sysreg);i++)if(lcdc05_read(&r,15,sysreg[i],&value)<=0)return 0;
 out("GE05_PRE_FULL_GUARD\n");if(!checkpoint())return 0;
 bank=2;sample(&r);sceKernelDelayThread(50000u);sample(&prev);
 if(!eligible(&r)||!eligible(&prev)||changed(&r,&prev)||r.mode!=0x2d2){bank=0;out("GE05_GUARD_MISMATCH\n");return 0;}
 out("GE05_MODERN_GUARD_MATCH\n");
 if(!checkpoint()){bank=0;return 0;}
 return 1;
}
static int compatibility_log(int vsh,int lcdc_scan){
 Row r,prev;unsigned last=0,saved=0,polls=0,events=0,suppressed=0,transitions=0,unstable=0,api_errors=0,max_gap=0;
 uint32_t active[API_ADDRESS_LIMIT],pending[API_ADDRESS_LIMIT];
 unsigned na=0,np=0,overflow=0,previous_t=0,scanned=0,native_stable=0;int native_done=0;
 if(!open_new_log(vsh)){boot_report("LOG_OPEN_FAIL",(uint32_t)storage_rc_ef,(uint32_t)storage_rc_ms,0);return 0;}
 boot_report(storage_ef?"LOG_OPEN_EF":"LOG_OPEN_MS",(uint32_t)storage_rc_ef,(uint32_t)storage_rc_ms,storage_ef);
 if(lcdc05_optin(vsh))lcdc_scan=3;
 out(lcdc_scan==2?"FIX13 NATIVE09 EXPERIMENT; MMIO_UNVERIFIED\n":"FIX13 API_ONLY READ_ONLY; MMIO_UNVERIFIED\n");
 if(lcdc_scan==3)out("LCDC05 OPT_IN READ_ONLY; NO_DMA_GE_OR_WRITES\n");
 if(lcdc_scan==1)out("LCDC09 OPT_IN READ_ONLY; NO_DMA_GE_OR_WRITES\n");
 if(lcdc_scan==2)out("NATIVE09 OPT_IN PROGRESSIVE_ONLY; NO_DIRECT_MMIO_WRITES; NO_GE\n");
 report_storage();
 /* CFG evidence only; no selection here can enable hardware access. */
 boot_report("BEFORE_CFG",model,fw,0);
 read_filter();report_filter();
 uint32_t id[]={model,tachyon,fw,bank};line("ID model tachyon devkit bank",id,N(id));
 boot_report("BEFORE_EXPORTS",model,tachyon,fw);
 report_hw_exports();
 out("ALL_HEX time_us\nROW t v0 v1 mode_ret mode w h fb_ret fb stride fmt bank mask\nNEXT ret fb stride fmt opposite_ctrl\n");
 uint32_t policy[]={API_POLL_US,API_HEARTBEAT_US,API_EVENT_LIMIT,API_ADDRESS_LIMIT};
 line("API_POLICY poll_us heartbeat_us event_limit address_limit",policy,N(policy));
 if(!checkpoint()){boot_report("CHECKPOINT_FAIL",model,fw,(uint32_t)-1);return 0;}
 boot_report("API_READY",model,tachyon,fw);
 if(!lcdc_scan&&ge05_optin(vsh)){
  if(ge05_prepare())return 1;
  bank=0;out("GE05_FALLBACK_API_ONLY\n");
 }
 while(running&&logfd>=0&&now()<180000000u){
  sample(&r);
  if(polls&&r.t-previous_t>max_gap)max_gap=r.t-previous_t;
  previous_t=r.t;
  if(r.v0!=r.v1)unstable++;
  if(r.mr||r.fr||r.pr)api_errors++;
  unsigned reason=0;
  if(polls&&changed(&prev,&r)){reason|=1;transitions++;}
  if(!r.fr&&api_new_address(active,&na,r.fb,&overflow))reason|=2;
  if(!r.pr&&api_new_address(pending,&np,r.pending,&overflow))reason|=4;
  if(!polls||r.t-last>=API_HEARTBEAT_US){log_row(&r);last=r.t;drain();}
  else if(reason){
   if(events<API_EVENT_LIMIT){uint32_t a[]={r.t,reason};line("API_EVENT t flags",a,N(a));log_row(&r);events++;drain();}
   else suppressed++;
  }
  if(lcdc_scan==2&&!native_done){
   if(!native09_api_ok(&r)||!polls||changed(&prev,&r))native_stable=r.t;
   if(r.t>=PTV_NATIVE_STARTUP_US){native_done=1;out("NATIVE09_NO_EARLY_PROGRESSIVE_TRIAL\n");}
   else if(native09_api_ok(&r)&&r.t-native_stable>=PTV_NATIVE_STABLE_US){native_done=1;uint32_t result=(uint32_t)native09_attempt();line("NATIVE_RESULT",&result,1);}
  }
  if(lcdc_scan&&polls){
   unsigned bit=lcdc09_mode_bit(&r);
   if(bit&&!(scanned&bit)&&bit==lcdc09_mode_bit(&prev)&&r.stride==prev.stride&&r.fmt==prev.fmt){
    scanned|=bit; /* at most once per mode per session, even on mismatch */
    if((lcdc_scan==3?lcdc05_scan(&r):lcdc09_scan(&r))<0)break;
   }
  }
  prev=r;polls++;
  if(r.t-saved>=5000000u){saved=r.t;if(!checkpoint())break;}
  sceKernelDelayThread(API_POLL_US);
 }
 trace_final=1;out(lcdc_scan==2?"FINISHED NATIVE09_EXPERIMENT\n":"FINISHED API_ONLY\n");
 {uint32_t a[]={rows,io_errors};line("API_SUMMARY rows io_errors",a,N(a));}
 {uint32_t a[]={polls,events,suppressed,transitions,unstable,api_errors,max_gap,overflow};line("API_DETAIL polls events suppressed transitions vcount_changed api_errors max_gap_us address_overflow_hits",a,N(a));}
 line("API_ACTIVE_ADDRESSES",active,na);line("API_PENDING_ADDRESSES",pending,np);
 report_caps_cost();report_checkpoint_cost();
 drain();if(logfd>=0&&sceIoClose(logfd)<0)io_errors++;logfd=-1;
 boot_report(io_errors?"API_IO_ERROR":"API_DONE",model,rows,io_errors);
 return 0;
}
/* Retained only for the baseline replay tests. Never registered as a thread. */
static int worker_legacy(SceSize args,void *argp){
 (void)args;(void)argp;
 uint32_t entry=sceKernelGetSystemTimeLow();
 int app=sceKernelInitKeyConfig(),vsh=app==PSP_INIT_KEYCONFIG_VSH;
 model=sceKernelGetModel();fw=sceKernelDevkitVersion();tachyon=0;
 boot_active=0;used=trace_bytes=trace_final=trace_part=trace_limit_reported=0;outer_quick_rearms=0;ge_first_visible=0;auto_ge=auto_ge_start=0;have_previous_caps=0;caps_logged=caps_omitted=caps_last_t=0;ge_profile_optin=0;
 /* Record early time for every worker, but do not add synchronous I/O
  * to the validated 03g/04g startup (including the 480i early window).
  * The independent boot PRX can diagnose even failures before these queries. */
 if(model!=2&&model!=3)boot_begin(entry,app);
 if(!vsh&&app!=PSP_INIT_KEYCONFIG_GAME){
  boot_begin(entry,app);boot_report("APP_REJECT",(uint32_t)app,model,fw);return 0;
 }
 if(fw!=0x06060010u&&fw!=0x06060110u){
  boot_begin(entry,app);boot_report("FW_REJECT",model,fw,0);return 0;
 }
 tachyon=sceSysregGetTachyonVersion();bank=select_bank(model,tachyon);
 unsigned verified_bank=bank;
 if(!bank&&!boot_active)boot_begin(entry,app);
 if(!running){boot_report("STOP_BEFORE_DIAG",model,tachyon,fw);return 0;}
 if(boot_active){start=entry;boot_report(new_board()?"BOARD_OK":"BOARD_UNVERIFIED",model,tachyon,fw);}
 else start=sceKernelGetSystemTimeLow();
 if(model==4){
  if(!compatibility_log(vsh,0))return 0;
 }else if(model==8){
  int lcdc_scan=lcdc09_optin();
  if(lcdc_scan)return compatibility_log(vsh,1);
  if(native09_optin(vsh))return compatibility_log(vsh,2);
  if(vsh||!new_board()||!experimental09())return compatibility_log(vsh,0);
  bank=2;ge_profile_optin=1;
  if(!open_new_log(vsh)){boot_report("LOG_OPEN_FAIL",(uint32_t)storage_rc_ef,(uint32_t)storage_rc_ms,0);return 0;}
  boot_report(storage_ef?"LOG_OPEN_EF":"LOG_OPEN_MS",(uint32_t)storage_rc_ef,(uint32_t)storage_rc_ms,storage_ef);
  uint32_t id[]={model,tachyon,fw,bank};
  out("FIX13 EXPERIMENTAL_09G MODERN_UNVERIFIED\n");
  line("ID model tachyon devkit bank",id,N(id));
  boot_report("BEFORE_EXPORTS",model,tachyon,fw);report_hw_exports();out("PRE_MMIO\n");
  if(!checkpoint()){if(logfd>=0)sceIoClose(logfd);logfd=-1;boot_report("CHECKPOINT_FAIL",model,fw,(uint32_t)-1);return 0;}
 }else if(!bank)return compatibility_log(vsh,0);
 Row r,prev,stable;
 sample(&prev);
 if(vsh){
  while(running && now()<180000000u){
   sceKernelDelayThread(250000);sample(&r);
   if(r.w==720 && r.fb && !r.fr && (r.mask&8) && !changed(&prev,&r))break;
   prev=r;
  }
  if(!running||now()>=180000000u){if(logfd>=0){drain();sceIoClose(logfd);logfd=-1;}return 0;}
 }
 int trace=0,preset=0,rc=-1;
 Row first=prev;
 if(!vsh){
  if(model!=4){
   int marker=sceIoOpen("ms0:/EXP21_FIX11_TRACE_ONLY.txt",PSP_O_RDONLY,0);
   trace=marker>=0 || (marker!=-2 && (uint32_t)marker!=0x80010002u);
   if(marker>=0)sceIoClose(marker);
  }
  if(trace)ge_profile_optin=0;
  if(!trace){
   read_filter();
   if(!running){if(logfd>=0){drain();sceIoClose(logfd);logfd=-1;}return 0;}
   if(recognition_enabled?(!choice&&!vsh&&!trace&&(recognition_plan.permit.ops&PTV_A_M_PRESET)):
                           ptv_native_static_auto(verified_bank,bank,choice,vsh,trace)){
    PtvNativeResult result=PTV_NATIVE_NO_CALL;
    if(recognition_enabled)result=native_recognized_run(first.mode);
    else if(first.mask&PTV_READ_BASIC)result=(PtvNativeResult)native_run(&running,start,first.mode);
    if(!running||!ptv_native_can_fallback(result,!cfg_err&&!choice))return 0;
    /* Verified Modern route only. Never share a session with the dynamic
     * experimental Native trial. Reacquire a fresh GE candidate below. */
    if(!open_log(vsh))return 0;
    auto_ge=1;auto_ge_start=now();requested=BILINEAR;
    out("NATIVE_TO_GE no_call explicit_auto\n");
    uint32_t nativestatus[]={(uint32_t)result,auto_ge_start};line("NATIVE_RESULT code us",nativestatus,N(nativestatus));
    if(!checkpoint()||!running){if(logfd>=0){sceIoClose(logfd);logfd=-1;}return 0;}
    sample(&prev);first=prev;
   }
   if(bank==1&&early03(&first)){
    old_aspect=ge_aspect();
    sample(&prev);
    if(running&&early03(&prev)&&prev.mode==first.mode&&now()<2000000u&&
       (old_aspect==0||old_aspect==1)){
     preset=ptv_native_preset(old_aspect);
     rc=sceLcdc_driver_451FE1A1(preset);
     if(!rc)pre_mode=first.mode;
    }
   }
  }
 }
 if(logfd<0&&!open_log(vsh)&&(vsh||trace))return 0;
 out(vsh?"EXP21_FIX13 XMB READ_ONLY\n":"EXP21_FIX13 GAME LIVE_RGB565_DB\n");
 report_storage();
 uint32_t id[]={model,tachyon,fw,bank};
 line("ID model tachyon devkit bank",id,N(id));
 out("BASIC xres=1C yres=2C shifty=40 shiftx=44 realx=48 realy=4C; EXT scaler=180 input=184,188\nALL_HEX time_us\nROW t v0 v1 mode_ret mode w h fb_ret fb stride fmt bank mask\nNEXT ret fb stride fmt opposite_ctrl\n");
 line(bank==1?"BASIC_0xBE140000":"BASIC_0xBE140100",basic,N(basic));if(bank==2)line("EXT_0xBE140000",ext,N(ext));
 line("SYS_ADDR",sysreg,N(sysreg));line("DMAC_BASE_RAWFMT_WIDTH_STRIDE",dmac,N(dmac));
 record(&prev);
 if(vsh){record(&r);out("XMB_COMPLETE\n");goto finish;}
 checkpoint();
 if((trace||auto_ge)&&io_errors)goto finish;
 if(trace)out("TRACE_ONLY_OR_MARKER_IO_ERROR\n");
 else {report_filter();
  if(experimental_ge_board()){requested=BILINEAR;out(model==4?"GE05_FILTER_FORCED_BILINEAR\n":"GE09_FILTER_FORCED_BILINEAR\n");}
  out("ROUTE GE\n");}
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
  if((recognition_enabled&&ge_j.active)||recovering||expanded||block>=0||job>=0||wake_id>=0||cbid>=0||hooked||writer_id>=0){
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
  if(!trace&&ge_initial_limit(attempt)){
   out(auto_ge?"AUTO_GE_INITIAL_LIMIT_NO_CONFIRMED_FRAME\n":"GE09_INITIAL_LIMIT_NO_CONFIRMED_FRAME\n");checkpoint();break;
  }
  /* Never re-enter an experimental path after losing its audit log.
   * Cleanup above still runs regardless of logging availability. */
  if(ge_audit_required()&&!trace&&!trace_prepare(probe_retired()))break;
  if(retry_wait){
   if(now()-retry_at<retry_delay){count=0;continue;}
   retry_wait=0;
  }
  if(bank==1&&!count&&r.reg[1]<=1)game_window=r.reg[1];
  unsigned flags=facts(&r);
  if((flags&0x54)==0x54)wide++;
  if((flags&1)&&r.scaler[0])scaled++;
  if(eligible(&r)&&(model!=4||r.mode==0x2d2)){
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
   if(ge_audit_required()&&!trace_prepare(probe_retired()))break;
   attempt++;line("START_STABLE us",&r.t,1);out("PRE_PROBE\n");record(&r);
   if(!checkpoint()&&ge_audit_required())break;
   if(!running)break;
   /* Previous ownership must be fully retired before resetting transient state. */
   leave=request_off=load_hint=reuse_flag=gap_open=break_kind=0;
   held=waiting=reading=shadow=modified=measuring=0;
   hits=passive=menu_seen=slow_run=streak=burst=0;
   current=(Frame){0,0};scheduled=(Frame){0,0};due=0;
   latest=latest_fmt=published=prev_stamp=0;
   backoff=0;sharp=0;
   unsigned began=now(),before_confirms=confirms,before_entries=entries,before_restores=restores;
   probe(&r);
   sample(&prev);out("POST_PROBE\n");record(&prev);
   if(experimental_ge_board()){uint32_t result[]={attempt,confirms-before_confirms,confirms};line(model==4?"GE05_ATTEMPT_RESULT attempt confirmed_delta total":"GE09_ATTEMPT_RESULT attempt confirmed_delta total",result,N(result));}
   checkpoint();
   /* Only a proven successful session with every resource retired gets
    * shorter outer retry. Never reduce the 16 distinct VCount gate,
    * preflight, or three-draw in-session recovery proofs. */
   if(ge_audit_required()&&confirms>before_confirms&&
      entries>before_entries&&entries-before_entries==restores-before_restores&&
      now()-began>=2000000u&&probe_retired()){
    retry_delay=GE_REARM_QUICK_US;outer_quick_rearms++;
    uint32_t q[]={outer_quick_rearms,retry_delay,now(),confirms-before_confirms};
    line("GE_OUTER_REARM count delay_us us visible_delta",q,N(q));
   }else if(now()-began>=10000000u)retry_delay=250000u;
   else if(!retry_delay)retry_delay=250000u;
   else if(retry_delay<4000000u)retry_delay*=2;
   retry_at=now();retry_wait=1;count=0;
  }
 }
 if(!attempt&&!trace)out("GE_SKIPPED_NO_STABLE_WINDOW\n");
 uint32_t info[]={wide,matched,scaled,attempt};
 line("SUMMARY wide_samples unscaled_matches scaled_samples attempted",info,N(info));
finish:
 trace_final=1;
 report_caps_cost();report_checkpoint_cost();
 {uint32_t a[]={rows,io_errors,running};line("FINISHED rows io_errors running",a,N(a));}
 drain();if(logfd>=0){sceIoClose(logfd);logfd=-1;}return 0;
}
#endif /* HOST_TEST: legacy worker and experimental access routes */
#include "worker_recognized.inc"
int module_start(SceSize args,void *argp){
 (void)args;(void)argp;
 running=1;th=sceKernelCreateThread("PSPTVFull200",worker,0x1a,0x6000,0,0);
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
 if(!ge_audit_required()){
  if(!stop_writer())return 1;
  return release_probe()?0:1;
 }
 /* No forced cancellation/free on timeout. Keep the module resident. */
 unsigned began=now();
 do{
  if(release_probe()){
   if(recognition_enabled){if(logfd>=0){trace_final=1;drain();if(logfd>=0)sceIoClose(logfd);logfd=-1;}if(ram_trace_gap!=ram_saved_gap)ram_trace_save(0,0);}
   return 0;
  }
  if(now()-began>=500000u)break;
  sceKernelDelayThread(10000u);
 }while(now()-began<500000u);
 return 1;
}
