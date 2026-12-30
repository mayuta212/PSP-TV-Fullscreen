/* Normalized, lossless-for-eligibility grouping of the 176 0x6D1/0x27
 * rows recorded by the FIX12 09g GE trace. Time/VCount absolute values
 * are intentionally omitted; every row has the same VCount before/after.
 * All other relevant fields are retained; six observed tuples. */
typedef struct {
 unsigned count,fb,stride,fmt,pending,pstride,pfmt,raw,dma,dma_stride,flags;
} Replay09;
static const Replay09 replay09[]={
 {2,0,0,3,0,0,3,0,0x080959c0u,0,0xaf},
 {1,0,512,1,0x04044000u,512,1,0,0x080959c0u,0,0xaf},
 {67,0x04044000u,512,1,0x04044000u,512,1,2,0x04044000u,512,0xbf},
 {60,0x04000000u,512,1,0x04000000u,512,1,2,0x04000000u,512,0xbf},
 {29,0x04044000u,512,1,0x04044000u,512,1,2,0x0bbbc000u,512,0xaf},
 {17,0x04000000u,512,1,0x04000000u,512,1,2,0x0bbbc000u,512,0xaf}
};
static Row replay09_row(const Replay09 *v){
 Row r={0};
 uint32_t b[]={3,1,v->raw,61,61,16,720,6,30,10,479,103,120,480,272,0};
 r.mode=0x6d1;r.w=480;r.h=272;r.bank=2;r.mask=11;r.v0=r.v1=10;
 r.fb=v->fb;r.stride=v->stride;r.fmt=v->fmt;r.pending=v->pending;r.pstride=v->pstride;r.pfmt=v->pfmt;
 memcpy(r.reg,b,sizeof(b));r.scaler[7]=0x27;r.scaler[8]=3;
 r.dma[0]=v->dma;r.dma[1]=v->raw;r.dma[2]=480;r.dma[3]=v->dma_stride;
 return r;
}
