#define CONFIG_PATH "ms0:/SEPLUGINS/PSPTVFullscreen.cfg"
enum { BILINEAR, HSHARP, NEAREST };
static unsigned requested, choice, cfg_bytes, cfg_rc, diagnostics;
static const char *cfg_err;
typedef struct {
 char word[40]; unsigned len,comment,bytes,step,be;
 unsigned char start[3],half;
 const char *err;
 int mode, log_seen, log_value;
} Config;

static void cfg_end(Config *s){
 s->comment=0;
 if(!s->len||s->err)return;
 char *w=s->word;
 w[s->len]=0;
 if(!strncmp(w,"log=",4)){
  if(s->log_seen||s->len!=5||(w[4]!='0'&&w[4]!='1')){s->err="INVALID_LOG";return;}
  s->log_seen=1;s->log_value=w[4]-'0';s->len=0;return;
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
static void read_filter(void){
 unsigned char buf[256];
 Config s={.mode=-1};
#ifdef HOST_TEST_LOG_DEFAULT
 s.log_value=1;
#endif
 int fd=sceIoOpen(CONFIG_PATH,PSP_O_RDONLY,0),rc=0;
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
 diagnostics=!s.err&&s.log_value;
 choice=s.err?0:(unsigned)s.mode;
 requested=choice==3?BILINEAR:choice;
 cfg_err=s.err;cfg_bytes=s.bytes;cfg_rc=(unsigned)rc;
}
static void report_filter(void){
 uint32_t v[]={requested,!cfg_err,cfg_bytes,cfg_rc};
 line("CONFIG filter valid",v,2);
 uint32_t selected=choice;line("CFG choice",&selected,1);
 line("CFG bytes ioRC",v+2,2);
 out("CFG_RESULT ");out(cfg_err?cfg_err:"OK");out("\n");
}
