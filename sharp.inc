/* 3:2 horizontal sharp interpolation in one GE draw. Reuse the linear
 * command layout, replacing only the vertex address and primitive count.
 * Each 3-pixel sprite has U edges at 2k + .25 and 2k + 1.75, giving
 * samples at 2k + {.5,1,1.5}. V follows the normal linear path. */
#define SH_LIST 0xc00u
#define SH_VERT 0x2000u
#define SH_N 480u
typedef char SharpLayout[(TEXOFF+1024<=SH_LIST&&SH_LIST+1024<=0x1000&&
 SH_VERT>=0x1000+sizeof(PspGeContext)&&SH_VERT+SH_N*sizeof(Vtx)<=ALLOC-64)?1:-1];
static unsigned *sl,finish_at,sharp;
static Vtx *sv;
/* Exact positive quarter texels encoded as float bits without kernel FPU. */
static unsigned quarter(unsigned q){
 unsigned e=0;
 for(unsigned t=q;t>1;t>>=1)e++;
 return ((125u+e)<<23)|((q<<(23-e))&0x7fffffu);
}
static int build_sharp(uintptr_t base){
 sl=UNC(base+SH_LIST);sv=UNC(base+SH_VERT);
 if(g_list_tex_idx<0||g_finish_idx!=g_list_tex_idx+15||g_finish_idx>254)return 0;
 finish_at=(unsigned)g_finish_idx;
 for(unsigned n=0;n<finish_at+2;n++)sl[n]=g_list[n];
 for(unsigned k=0;k<240;k++){
  sv[2*k]=(Vtx){quarter(8*k+1),0x3f000000u,(short)(3*k),(short)top_y,0,0};
  sv[2*k+1]=(Vtx){quarter(8*k+7),0x4387c000u,(short)(3*k+3),(short)(top_y+out_h),0,0};
 }
 unsigned prim=vaddr_cmds(sl,g_list_tex_idx+11,sv);
 sl[prim]=CMD(4,(6u<<16)|SH_N);
 return prim+2==finish_at;
}
static void patch_sharp(unsigned tex,unsigned fmt,unsigned dest){
 patch_target(sl,tex,512,fmt,dest);
}
