static double decode_uv(unsigned u){float f;memcpy(&f,&u,4);return f;}
static void verify_grid(void){
 int nn=requested==NEAREST;
 unsigned k=0;
 for(int row=0;row<(nn?1:3);row++){
  int last=0;
  for(int col=0;col<(nn?15:17);col++,k+=2){
   Vtx a=g_vtx[k],b=g_vtx[k+1];
   assert(a.x==last&&b.x>a.x&&b.x<=720);last=b.x;
   assert(a.y==(int)top_y+(row==0?0:row==1?1:(int)out_h-1));
   assert(b.y==(int)top_y+(nn||row==2?(int)out_h:row==0?1:(int)out_h-1));
   for(int axis=0;axis<2;axis++){
    int m=axis?(int)out_h:720,src=axis?272:480;
    int begin=axis?a.y-(int)top_y:a.x,end=axis?b.y-(int)top_y:b.x;
    double u=decode_uv(axis?a.v:a.u),v=decode_uv(axis?b.v:b.u);
    for(int x=begin;x<end;x++){
     double val=u+(v-u)*(x+.5-begin)/(end-begin),ideal=(x+.5)*src/m;
     if(nn){assert((int)val==(int)ideal&&val>=0&&val<src);}
     else{
      if(ideal<.5)ideal=.5;
      if(ideal>src-.5)ideal=src-.5;
      if(!(val>=.5&&val<=src-.5&&val-ideal<.00004&&ideal-val<.00004))fprintf(stderr,"row%d col%d x%d m%d val%f ideal%f u%f v%f\n",row,col,x,m,val,ideal,u,v);
      assert(val>=.5&&val<=src-.5&&val-ideal<.00004&&ideal-val<.00004);
     }
    }
   }
  }
  assert(last==720);
 }
 assert(k==(nn?30:102));
}
