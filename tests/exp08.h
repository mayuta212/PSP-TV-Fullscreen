/* EXP08 03g measured D1/D2 and first matching source values, deduplicated by run.
 * Only timing and framebuffer metadata, no pixel data. */
typedef struct {unsigned mr,mode,w,h,fr,fb,stride,fmt,reg[16],dma[4];} Snapshot;
static const Snapshot exp08[][2]={
{{0,210,720,480,0,68583424,768,3,{3,0,0,183,183,48,2160,6,30,9,480,0,0,1440,272,0},{68583424,0,720,768}},{0,722,480,272,0,67387392,512,0,{3,1,1,183,183,48,2160,6,30,9,480,0,219,698,480,0},{67387392,1,480,512}}},
{{0,209,720,503,0,68657152,768,3,{3,0,0,183,183,48,2160,3,14,5,503,0,0,698,480,0},{68657152,0,720,768}},{0,1745,480,272,0,67387392,512,0,{3,1,1,183,183,48,2160,6,30,9,480,0,219,698,480,0},{67387392,1,480,512}}},
{{0,209,720,503,0,68657152,768,3,{3,0,0,183,183,48,2160,3,14,5,503,0,0,698,480,0},{68657152,0,720,768}},{0,1745,480,272,0,67387392,512,0,{3,1,1,183,183,48,2160,6,30,9,480,0,219,698,480,0},{67387392,1,480,512}}},
{{0,209,720,503,0,68657152,768,3,{3,0,0,183,183,48,2160,3,14,5,503,0,0,1440,272,1},{68657152,0,720,768}},{0,1745,480,272,0,67387392,512,0,{3,1,1,183,183,48,2160,6,30,9,480,0,219,698,480,1},{67387392,1,480,512}}},
{{0,210,720,480,0,67108864,768,3,{3,0,0,183,183,48,2160,6,30,9,480,0,0,698,480,1},{67108864,0,720,768}},{0,722,480,272,0,67387392,512,0,{3,1,1,183,183,48,2160,6,30,9,480,0,219,698,480,1},{67387392,1,480,512}}}};
static Row replay_row(const Snapshot *s){
 Row r={0};
 r.bank=1;r.mask=9;r.mode=s->mode;r.mr=s->mr;r.w=s->w;r.h=s->h;r.fr=s->fr;
 r.fb=s->fb;r.stride=s->stride;r.fmt=s->fmt;
 /* Hypothesis: next frame getter agrees and the other bank is inactive. */
 r.pending=r.fb;r.pstride=r.stride;r.pfmt=r.fmt;
 memcpy(r.reg,s->reg,sizeof(r.reg));memcpy(r.dma,s->dma,sizeof(r.dma));
 return r;
}
static int replay03(void){
 bank=1;old_aspect=0;
 for(unsigned n=0;n<N(exp08);n++){
  Row a=replay_row(&exp08[n][0]),b=replay_row(&exp08[n][1]);
  assert(early03(&a));pre_mode=a.mode;game_window=b.reg[1];assert(eligible(&b));
  printf("PASS EXP08 03g sample %u mode=%x shift=%u real=%ux%u\n",n,b.mode,b.reg[12],b.reg[13],b.reg[14]);
  Row bad=b;bad.pending=OUT0;assert(!eligible(&bad));
  bad=b;bad.dma[3]=0;assert(!eligible(&bad));
  bad=b;bad.legacy=3;assert(!eligible(&bad));
  bad=b;bad.mode=b.mode==0x6d1?0x2d2:0x6d1;assert(!eligible(&bad));
 }
 return 0;
}
