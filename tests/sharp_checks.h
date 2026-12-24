static unsigned test_bits(float v){unsigned a;memcpy(&a,&v,4);return a;}
static void verify_sharp_commands(void){
 static int checked;
 assert(finish_at<255&&sl[finish_at+1]==CMD(12,0));
 unsigned count=0,flush=0,filter=7,fb=0,tex=0,pitch=0;
 for(unsigned i=0;i<finish_at;i++){
  unsigned w=sl[i],v=w&0xffffff;
  switch(w>>24){
   case 0x9c:fb=v+0x4000000;break;
   case 0xa0:tex=v;break;
   case 0xa8:tex|=(v&0xf0000)<<8;pitch=v&0xffff;break;
   case 0xc6:filter=v;break;
   case 0xcb:flush++;break;
   case 4:
    assert(v==((6<<16)|480)&&flush==1&&output(fb)&&pitch==512&&filter==0x101);
    assert(stream_addr(tex,sl[g_list_tex_idx+2]&255));count++;break;
  }
 }
 assert(count==1&&sl[g_list_tex_idx+12]==CMD(1,(uintptr_t)sv));
 if(checked++)return;
 assert((top_y==0&&out_h==480)||(top_y==60&&out_h==360));
 for(unsigned k=0;k<240;k++){
  Vtx a=sv[k*2],b=sv[k*2+1];
  assert(a.x==(int)(k*3)&&b.x==a.x+3&&a.y==(int)top_y&&b.y==(int)(480-top_y));
  assert(a.v==test_bits(.5f)&&b.v==test_bits(271.5f));
  float left,right;
  memcpy(&left,&a.u,4);memcpy(&right,&b.u,4);
  for(unsigned j=0;j<3;j++){
   float u=left+(right-left)*(2*j+1)/6.0f;
   assert(u==2*k+.5f+.5f*j&&u>=.5f&&u<=479.5f);
   /* Compare with 2x nearest then 960 -> 720 linear, in texel indices. */
   unsigned x=3*k+j;
   unsigned sixths=(2*x+1)*4-3;
   unsigned i=sixths/6,r=sixths%6;
   assert((u-.5f)*6==((6-r)*(i/2)+r*((i+1)/2)));
  }
  assert(a.u==test_bits(2*k+.25f)&&b.u==test_bits(2*k+1.75f));
 }
}
