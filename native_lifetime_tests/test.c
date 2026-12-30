#include <assert.h>
#include <stdio.h>
#include "../native_lifetime.h"
static unsigned count;
#define CHECK(x) do{assert(x);count++;}while(0)
static PtvNativeView base(void){
 PtvNativeView v={0};v.bank=PTV_BANK_MODERN;v.mask=PTV_READ_BASIC|PTV_READ_EXT|PTV_READ_DMA;
 v.coherent=v.dma_match=1;v.vcount=10;v.g.mode=0x2d2;v.g.w=480;v.g.h=272;
 v.g.xres=720;v.g.yres=480;v.g.syncdiff=1;v.g.shiftx=120;v.g.shifty=104;
 v.g.realx=480;v.g.realy=272;v.g.inx=480;v.g.iny=272;v.clock_flags=1;
 v.fb=v.pending=0x04000000;v.stride=v.pstride=512;v.dma_width=480;
 v.fmt=v.pfmt=0;v.raw=v.dma_raw=ptv_native_hw_format(0);return v;
}
int main(void){
 PtvNativeLife s;PtvNativeView v=base();CHECK(ptv_nr_shape(&v)==PTV_NR_BASE_P);
 ptv_nl_init(&s,0xd2);CHECK(ptv_nl_begin(&s,1000));CHECK(!ptv_nl_begin(&s,2000));
 ptv_nl_done(&s,PTV_NATIVE_NO_CALL,1000000);
 CHECK(!s.latch&&s.attempts==1);
 CHECK(ptv_nl_observe(&s,&v,1250000,1)==PTV_NL_WAIT);
 CHECK(ptv_nl_observe(&s,&v,2000000,1)==PTV_NL_WAIT);
 v.vcount++;CHECK(ptv_nl_observe(&s,&v,2001000,1)==PTV_NL_READY);
 CHECK(ptv_nl_begin(&s,2001000));ptv_nl_done(&s,PTV_NATIVE_CONFIRMED,3000000);
 CHECK(s.latch&&ptv_nl_observe(&s,&v,4000000,1)==PTV_NL_LATCHED);
 CHECK(!ptv_nl_begin(&s,4000000));
 ptv_nl_init(&s,0xd2);CHECK(ptv_nl_begin(&s,1000));ptv_nl_done(&s,PTV_NATIVE_UNCONFIRMED,10000);
 CHECK(ptv_nl_observe(&s,&v,2000000,1)==PTV_NL_LATCHED&&!ptv_nl_begin(&s,2000000));
 ptv_nl_init(&s,0xd1);CHECK(ptv_nl_begin(&s,1000));ptv_nl_done(&s,PTV_NATIVE_NO_CALL,2000);
 CHECK(ptv_nl_observe(&s,&v,3000000,1)==PTV_NL_DENIED);
 ptv_nl_init(&s,0xd2);CHECK(ptv_nl_observe(&s,&v,1000000,0)==PTV_NL_DENIED);
 CHECK(ptv_nl_observe(&s,&v,PTV_NATIVE_STARTUP_US-PTV_NR_RETRY_ROOM,1)==PTV_NL_EXPIRED);
 ptv_nl_age(&s,PTV_NATIVE_STARTUP_US);CHECK(s.expired&&!ptv_nl_begin(&s,10)); /* wrap */
 ptv_nl_init(&s,0xd2);v=base();CHECK(ptv_nl_observe(&s,&v,1000000,1)==PTV_NL_WAIT);
 v.fmt=v.pfmt=1;v.raw=v.dma_raw=ptv_native_hw_format(1);v.vcount++;
 CHECK(ptv_nl_observe(&s,&v,1600000,1)==PTV_NL_WAIT);
 v.vcount++;CHECK(ptv_nl_observe(&s,&v,2200000,1)==PTV_NL_READY);
 v.coherent=0;CHECK(ptv_nl_observe(&s,&v,2300000,1)==PTV_NL_WAIT&&!s.stable);
 ptv_nl_init(&s,0xd2);v=base();v.g.enabled=1;v.g.realx=698;v.g.realy=480;v.g.shiftx=11;v.g.shifty=0;
 CHECK(ptv_nr_shape(&v)==PTV_NR_SCALED_P);
 CHECK(ptv_nl_observe(&s,&v,1000000,1)==PTV_NL_LATCHED);
 v=base();CHECK(ptv_nl_observe(&s,&v,2000000,1)==PTV_NL_LATCHED);
 ptv_nl_init(&s,0xd2);CHECK(ptv_nl_begin(&s,1000));ptv_nl_done(&s,PTV_NATIVE_NO_CALL,2000);
 CHECK(ptv_nl_begin(&s,2000000));ptv_nl_done(&s,PTV_NATIVE_NO_CALL,3000000);
 CHECK(!ptv_nl_begin(&s,5000000)&&ptv_nl_observe(&s,&v,5000000,1)==PTV_NL_DENIED);
 ptv_nl_init(&s,0xd2);
 CHECK(!ptv_nl_ge_request(&s,1000000,1,0,0,1));
 CHECK(!ptv_nl_ge_request(&s,8999999,1,0,0,1));
 CHECK(ptv_nl_ge_request(&s,9000000,1,0,0,1)==2);
 CHECK(ptv_nl_ge_request(&s,100,1,3,0,1)==1);
 CHECK(!ptv_nl_ge_request(&s,9000000,0,0,0,1));
 CHECK(!ptv_nl_ge_request(&s,9000000,1,0,1,1));
 CHECK(!ptv_nl_ge_request(&s,9000000,1,0,0,0));
 CHECK(ptv_nl_begin(&s,1000));
 CHECK(!ptv_nl_ge_request(&s,10000000,1,0,0,1));
 ptv_nl_done(&s,PTV_NATIVE_NO_CALL,2000);
 CHECK(!ptv_nl_ge_request(&s,3000000,1,0,0,1));
 CHECK(ptv_nl_begin(&s,3000000));
 ptv_nl_done(&s,PTV_NATIVE_NO_CALL,3001000);
 CHECK(ptv_nl_ge_request(&s,3001000,1,0,0,1)==2);
 for(unsigned r=PTV_NATIVE_ALREADY_SCALED;r<=PTV_NATIVE_CONFIRMED;r++){
  ptv_nl_init(&s,0xd2);CHECK(ptv_nl_begin(&s,1000));ptv_nl_done(&s,(PtvNativeResult)r,2000);
  CHECK(!ptv_nl_ge_request(&s,10000000,1,0,0,1));
  CHECK(!ptv_nl_ge_request(&s,10000000,1,3,0,1));
  CHECK(!ptv_nl_handoff(&s,10000000,0));
  CHECK(!ptv_nl_handoff(&s,1001999,1));
  CHECK(ptv_nl_handoff(&s,1002000,1)&&s.latch&&s.ge_handoff);
  CHECK(ptv_nl_ge_request(&s,1002000,1,0,0,1)==2);
  CHECK(!ptv_nl_begin(&s,1002000));
  CHECK(!ptv_nl_ge_request(&s,1002000,1,0,1,1));
 }
 ptv_nl_init(&s,0xd1);
 CHECK(!ptv_nl_ge_request(&s,600000,1,0,0,1));
 CHECK(ptv_nl_ge_request(&s,600001,1,0,0,1)==2);
 ptv_nl_init(&s,0);
 CHECK(ptv_nl_ge_request(&s,9000000,1,0,0,1)==2);
 printf("PASS %u Native lifetime / no-call retry checks\n",count);return 0;
}
