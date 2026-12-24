#ifndef EXP21_GUARD_H
#define EXP21_GUARD_H
/* 03g 6.61, measured on the 480i component run. X units are not pixels. */
static inline int pre_ge(int mode,int w,int h,unsigned ctrl,unsigned x,unsigned y){
    return ((mode==0xd1 && h==503)||(mode==0xd2 && h==480)) && w==720 && (ctrl&3)==3 && x==2160 && y==(unsigned)h;
}
/* Only AFTER Sony preset 5 or 1. Never use unscaled 2040 as the output target. */
static inline int post_ge(int mode,int w,int h,unsigned ctrl,unsigned x,unsigned y){
    return (mode==0x6d1 || mode==0x2d2) && w==480 && h==272 && (ctrl&3)==3 && x==2160 && y==480;
}
static inline int paired(int pre,int post){
    return (pre==0xd1 && post==0x6d1)||(pre==0xd2 && post==0x2d2);
}
static inline int source_dma(unsigned fb,unsigned bw,unsigned base,unsigned width,unsigned stride,unsigned window){
    return width==480 && stride==bw && (fb&0x1fffffff)==(base&0x1fffffff) && window<=1;
}
#endif
