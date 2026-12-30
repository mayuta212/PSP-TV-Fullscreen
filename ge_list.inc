#define CMD(c, a) ((unsigned int)(((unsigned)(c) << 24) | ((a) & 0xFFFFFFu)))
#define VT_TEX  ((1u << 23) | (2u << 7) | 3u) /* through, float UV and signed 16-bit XYZ */
static unsigned int vaddr_cmds(unsigned int *l, unsigned int n, const void *p) {
    unsigned long va = (unsigned long)CACHED(p);
    l[n++] = CMD(0x10, (unsigned int)((va >> 8) & 0x0F0000u));
    l[n++] = CMD(0x01, (unsigned int)(va & 0xFFFFFFu));
    return n;
}
/* 512-square texture with only 480x272 valid. Clamp the first/last
 * destination pixel centers explicitly. Interior edges are affine;
 * reading pitch padding or the next framebuffer would add a seam.
 * 1/256 texel bias resolves nearest half-way ties consistently. */
#define VTXOFF 0x180u
#define LINEAR_VERTICES 102u
static const unsigned linear_u[]={
 0x3f000000u, 0x3f2aaaabu, 0x42000000u, 0x42800000u, 0x42c00000u, 0x43000000u, 0x43200000u, 0x43400000u, 0x43600000u, 0x43800000u, 0x43900000u, 0x43a00000u, 0x43b00000u, 0x43c00000u, 0x43d00000u, 0x43e00000u, 0x43efaaabu, 0x43efc000u
};
static const unsigned nearest_u[]={
 0x3b800000u, 0x42000400u, 0x42800200u, 0x42c00200u, 0x43000100u, 0x43200100u, 0x43400100u, 0x43600100u, 0x43800080u, 0x43900080u, 0x43a00080u, 0x43b00080u, 0x43c00080u, 0x43d00080u, 0x43e00080u, 0x43f00080u
};
static const unsigned linear_v480[]={
 0x3f000000u, 0x3f111111u, 0x4387b777u, 0x4387c000u
};
static const unsigned linear_v360[]={
 0x3f000000u, 0x3f416c17u, 0x43879f4au, 0x4387c000u
};
static const unsigned nearest_v[]={
 0x3b800000u, 0x43880080u
};
static unsigned linear_x(unsigned i){
 return i==0?0:i==1?1:i==16?719:i==17?720:(i-1)*48;
}
static void build_list(int test){
 unsigned n=0,sprites=0;
 int nn=!test&&requested==NEAREST;
 if(test){
  g_vtx[0]=(Vtx){0x3f000000u,0x3f000000u,0,(short)top_y,0,0};
  g_vtx[1]=(Vtx){0x41780000u,0x41780000u,32,(short)(top_y+32),0,0};
  sprites=1;
 }else{
  const unsigned *u=nn?nearest_u:linear_u;
  const unsigned *v=nn?nearest_v:(out_h==480?linear_v480:linear_v360);
  unsigned y[]={top_y,top_y+1,top_y+out_h-1,top_y+out_h};
  for(unsigned j=0;j<(nn?1u:3u);j++){
   for(unsigned i=0;i<(nn?15u:17u);i++){
    unsigned x0=nn?48*i:linear_x(i),x1=nn?48*(i+1):linear_x(i+1);
    g_vtx[2*sprites]=(Vtx){!nn&&i==16?u[17]:u[i],!nn&&j==2?v[3]:v[j],(short)x0,(short)y[j],0,0};
    g_vtx[2*sprites+1]=(Vtx){!nn&&!i?u[0]:u[i+1],!nn&&!j?v[0]:v[j+1],(short)x1,(short)y[nn?3:j+1],0,0};
    sprites++;
   }
  }
 }
    g_list[n++] = CMD(0xD3, 0);                 /* sin modo clear */
    g_list[n++] = CMD(0x17, 0);                 /* sin iluminacion */
    g_list[n++] = CMD(0x1C, 0);                 /* sin clip */
    g_list[n++] = CMD(0x1D, 0);                 /* sin culling */
    g_list[n++] = CMD(0x1F, 0);                 /* sin niebla */
    g_list[n++] = CMD(0x20, 0);                 /* sin dither */
    g_list[n++] = CMD(0x21, 0);                 /* sin mezcla alfa */
    g_list[n++] = CMD(0x22, 0);                 /* sin test alfa */
    g_list[n++] = CMD(0x23, 0);                 /* sin test Z */
    g_list[n++] = CMD(0x24, 0);                 /* sin stencil */
    g_list[n++] = CMD(0x25, 0);                 /* sin antialias */
    g_list[n++] = CMD(0x27, 0);                 /* sin test de color */
    g_list[n++] = CMD(0x28, 0);                 /* sin logic op */
    g_list[n++] = CMD(0xE7, 1);                 /* no escribir Z */
    g_list[n++] = CMD(0xE8, 0);                 /* escribir todos los bits de color */
    g_list[n++] = CMD(0xE9, 0);
    g_list[n++] = CMD(0x50, 0);                 /* sombreado plano */
    g_list_fb_idx = (int)n;
    g_list[n++] = CMD(0x9C, 0);                 /* FBP (se rellena) */
    g_list[n++] = CMD(0x9D, 0);                 /* FBW (se rellena) */
    g_list[n++] = CMD(0xD2, 0);                 /* salida RGB565 */
    g_list[n++] = CMD(0x15, 0);                 /* region 0,0 */
    g_list[n++] = CMD(0x16, (TV_W - 1) | ((TV_H - 1) << 10));
    g_list[n++] = CMD(0xD4, 0);                 /* tijera */
    g_list[n++] = CMD(0xD5, (TV_W - 1) | ((TV_H - 1) << 10));
    /* 2) imagen escalada */
    g_list[n++] = CMD(0x1E, 1);                 /* textura ON */
    g_list_tex_idx = (int)n;
    g_list[n++] = CMD(0xA0, 0);                 /* TBP0 (se rellena) */
    g_list[n++] = CMD(0xA8, 0);                 /* TBW0 (se rellena) */
    g_list[n++] = CMD(0xC3, 0);                 /* TPSM (se rellena) */
    g_list[n++] = CMD(0xB8, test?0x404:0x909);      /* 16x16 test or 512x512 */
    g_list[n++] = CMD(0xC2, 0);                 /* sin swizzle ni mipmaps */
    g_list[n++] = CMD(0xC0, 0);                 /* mapeo UV */
    g_list[n++] = CMD(0xC6, nn?0:0x101);
    g_list[n++] = CMD(0xC7, 0x101);             /* clamp */
    g_list[n++] = CMD(0xC9, 3);                 /* REPLACE, RGB */
    g_list[n++] = CMD(0xCB, 0);                 /* vaciar cache de texturas */
    g_list[n++] = CMD(0x12, VT_TEX);
    n = vaddr_cmds(g_list, n, g_vtx);
    g_list[n++] = CMD(0x04, (6u << 16) | (2u*sprites)); 
    g_list[n++] = CMD(0x1E, 0);
    g_finish_idx=(int)n;
    g_list[n++] = CMD(0x0F, 0);                 /* FINISH */
    g_list[n++] = CMD(0x0C, 0);                 /* END */
}

static void patch_target(unsigned *list, unsigned int tex, int bw, int fmt, unsigned int out) {
    unsigned int off = out - 0x04000000u;
    int i = g_list_fb_idx, t = g_list_tex_idx;
    list[i]     = CMD(0x9C, off & 0xFFFFFFu);
    list[i + 1] = CMD(0x9D, ((off & 0xFF000000u) >> 8) | TV_STRIDE);
    list[t]     = CMD(0xA0, tex & 0xFFFFFFu);
    list[t + 1] = CMD(0xA8, ((tex >> 8) & 0x0F0000u) | (unsigned int)bw);
    list[t + 2] = CMD(0xC3, (unsigned int)fmt);
}


static void patch_list(unsigned tex,int bw,int fmt,unsigned out){
 patch_target(g_list,tex,bw,fmt,out);
}
