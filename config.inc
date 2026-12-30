#define CONFIG_PATH CONFIG_MS
static const char *cfg_path;
static int cfg_first_rc;
#ifdef HOST_TEST
static int cfg_missing(int rc){return rc==-2||(uint32_t)rc==0x80010002u;}
#endif
enum { BILINEAR, HSHARP, NEAREST };
static unsigned requested, choice, cfg_bytes, cfg_rc;
static const char *cfg_err;
typedef struct {
 char word[40]; unsigned len,comment,bytes,step,be;
 unsigned char start[3],half;
 const char *err;
 int mode;
 unsigned logging;
} Config;

static void cfg_end(Config *s){
 s->comment=0;
 if(!s->len||s->err)return;

 char *w=s->word;
 w[s->len]=0;
 if(s->len>=4&&!memcmp(w,"log=",4)){
  /* Invalid or duplicate log settings disable logging only. */
  s->logging=s->logging?3:!strcmp(w,"log=1")?2:1;
  s->len=0;return;
 }
 if(s->mode>=0){s->err="DUPLICATE";return;}
 if(s->len>=7&&!memcmp(w,"filter=",7))w+=7;
 if(w[0]>='0'&&w[0]<='3'&&!w[1])s->mode=w[0]-'0';
 else if(!strcmp(w,"bilinear"))s->mode=3;
 else if(!strcmp(w,"auto"))s->mode=0;
 else if(!strcmp(w,"hsharp"))s->mode=HSHARP;
 else if(!strcmp(w,"nearest"))s->mode=NEAREST;
 else s->err="INVALID";
 s->len=0;
}
static void cfg_char(Config *s,unsigned c){
 if(s->err)return;
 if(!c){s->err="ENCODING";return;}
 if(c=='\n'||c=='\r'){cfg_end(s);return;}
 if(c=='#'){s->comment=1;return;}
 if(s->comment||c==' '||c=='\t')return;
 if(c>127||s->len>=sizeof(s->word)-1){s->err="INVALID";return;}
 s->word[s->len++]=(char)(c>='A'&&c<='Z'?c+32:c);
}
/* Buffer just the BOM and the current token, even across short reads. */
static void cfg_byte(Config *s,unsigned char c){
 unsigned i=s->bytes++;
 if(i>=65536){s->err="TOO_LARGE";return;}
 if(i<3)s->start[i]=c;
 if(i==0)return;
 if(i==1){
  if((s->start[0]==255&&c==254)||(s->start[0]==254&&c==255)){
   s->step=2;s->be=c==255;
  }
  return;
 }
 if(s->step==2){
  if(!(i&1))s->half=c;
  else cfg_char(s,s->be?256u*s->half+c:256u*c+s->half);
  return;
 }
 if(i==2){
  if(s->start[0]==239&&s->start[1]==187&&c==191)return;
  cfg_char(s,s->start[0]);cfg_char(s,s->start[1]);
 }
 cfg_char(s,c);
}
static void cfg_finish(Config *s){
 if(s->err)return;
 if(s->step==2){
  if(s->bytes&1){s->err="ENCODING";return;}
 }else if(s->bytes<3){
  for(unsigned i=0;i<s->bytes;i++)cfg_char(s,s->start[i]);
 }
 cfg_end(s);
 if(!s->err&&s->mode<0)s->err="EMPTY";
}
#ifdef HOST_TEST
static void read_filter(void){
 unsigned char buf[256];
 Config s={.mode=-1};
 cfg_path=storage_ef?CONFIG_EF:CONFIG_MS;
 int fd=sceIoOpen(cfg_path,PSP_O_RDONLY,0),rc=0;
 cfg_first_rc=fd<0?fd:0;
 /* An invalid/unreadable preferred CFG must not silently enable another
  * configuration. Only a missing file permits an alternate volume. */
 if((recognition_enabled||boot_active)&&cfg_missing(fd)){
  cfg_path=storage_ef?CONFIG_MS:CONFIG_EF;
  fd=sceIoOpen(cfg_path,PSP_O_RDONLY,0);
 }
 if(fd<0){s.err="OPEN";rc=fd;}
 else{
  while(!s.err){
   int got=sceIoRead(fd,buf,sizeof(buf));
   if(got<0||(unsigned)got>sizeof(buf)){s.err="READ";rc=got;break;}
   if(!got){cfg_finish(&s);break;}
   for(int i=0;i<got&&!s.err;i++)cfg_byte(&s,buf[i]);
  }
  int close_rc=sceIoClose(fd);
  if(close_rc<0&&!s.err){s.err="CLOSE";rc=close_rc;}
 }
 choice=s.err?0:(unsigned)s.mode;
 requested=choice==3?BILINEAR:choice;
 cfg_err=s.err;cfg_bytes=s.bytes;cfg_rc=(unsigned)rc;
}
#endif
static void report_filter(void){
 uint32_t v[]={requested,!cfg_err,cfg_bytes,cfg_rc};
 line("CONFIG filter valid",v,2);
 uint32_t selected=choice;line("CFG choice",&selected,1);
 line("CFG bytes ioRC",v+2,2);
 out("CFG_PATH ");out(cfg_path?cfg_path:CONFIG_MS);out("\n");
 if(recognition_enabled||boot_active){uint32_t first=(uint32_t)cfg_first_rc;line("CFG_FIRST_RC",&first,1);}
 out("CFG_RESULT ");out(cfg_err?cfg_err:"OK");out("\n");
}
