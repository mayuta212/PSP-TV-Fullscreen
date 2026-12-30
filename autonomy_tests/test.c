#include <assert.h>
#include <stdio.h>
#include "../autonomy.h"
static unsigned checks;
#define CHECK(x) do{assert(x);checks++;}while(0)
static PtvAutoInput normal(void){
 PtvAutoInput i={0};
 i.running=i.observer_ok=i.discover_ok=i.game_context=i.inputs_valid=i.coherent=i.epoch_valid=i.retired=i.log_available=1;
 i.signal_epoch=i.capability_epoch=1;i.native_grant=i.native_ready=1;
 i.ge_grant=i.ge_ready=1;
 return i;
}
int main(void){
 PtvAutonomy s;PtvAutoInput i;PtvAutoDecision d;
 #define INIT() do{ptv_auto_init(&s);i=normal();}while(0)
 #define NEXT() ptv_auto_next(&s,&i)
 #define ACTION(a) CHECK(NEXT().action==(a))
 INIT();ACTION(PTV_AUTO_NATIVE_TRY);
 CHECK(s.native_latch&&s.inflight==PTV_AF_NATIVE);
 ACTION(PTV_AUTO_WAIT);
 CHECK(ptv_auto_native_done(&s,PTV_NATIVE_NO_CALL,i.now));
 CHECK(!s.native_latch&&s.native_no_call);
 ACTION(PTV_AUTO_GE_TRY);
 CHECK(s.ge_cleanup&&s.inflight==PTV_AF_GE);
 CHECK(ptv_auto_ge_done(&s,0,0,i.now));
 ACTION(PTV_AUTO_RETIRE);
 i.signal_epoch++;i.capability_epoch++;i.log_available=0;ACTION(PTV_AUTO_RETIRE);
 CHECK(!ptv_auto_retired(&s,0,i.now));
 CHECK(ptv_auto_retired(&s,1,i.now));
 i.now=PTV_AUTO_NATIVE_RETRY_US;ACTION(PTV_AUTO_NATIVE_TRY);
 INIT();ACTION(PTV_AUTO_NATIVE_TRY);CHECK(ptv_auto_native_done(&s,PTV_NATIVE_UNCONFIRMED,i.now));
 i.now=10000000u;i.signal_epoch++;i.capability_epoch++;ACTION(PTV_AUTO_MONITOR);
 CHECK(!ptv_auto_baseline_verified(&s,1,0));
 CHECK(!ptv_auto_baseline_verified(&s,0,1));
 ACTION(PTV_AUTO_MONITOR);CHECK(ptv_auto_baseline_verified(&s,1,1));ACTION(PTV_AUTO_NATIVE_TRY);
 INIT();ACTION(PTV_AUTO_NATIVE_TRY);CHECK(ptv_auto_native_done(&s,PTV_NATIVE_CONFIRMED,0));i.scaled=0;ACTION(PTV_AUTO_MONITOR);
 INIT();ACTION(PTV_AUTO_NATIVE_TRY);CHECK(ptv_auto_native_done(&s,PTV_NATIVE_ALREADY_SCALED,0));i.signal_epoch++;ACTION(PTV_AUTO_MONITOR);
 INIT();i.scaled=1;ACTION(PTV_AUTO_MONITOR);i.scaled=0;i.now=100000000u;i.signal_epoch++;ACTION(PTV_AUTO_MONITOR);
 INIT();i.native_grant=i.ge_grant=0;ACTION(PTV_AUTO_DISCOVER);
 ACTION(PTV_AUTO_OBSERVE);i.now=PTV_AUTO_DISCOVERY_US;ACTION(PTV_AUTO_DISCOVER);
 i.native_grant=1;i.capability_epoch++;ACTION(PTV_AUTO_NATIVE_TRY);
 INIT();i.inputs_valid=0;ACTION(PTV_AUTO_RECHECK_INPUTS);ACTION(PTV_AUTO_OBSERVE);
 i.now=PTV_AUTO_INPUT_RETRY_US;ACTION(PTV_AUTO_RECHECK_INPUTS);
 i.inputs_valid=1;ACTION(PTV_AUTO_NATIVE_TRY);
 INIT();i.trace_only=1;ACTION(PTV_AUTO_OBSERVE);CHECK(!s.native_attempts&&!s.ge_attempts);
 i.trace_only=0;ACTION(PTV_AUTO_NATIVE_TRY);
 INIT();i.policy=PTV_GE_ONLY;i.ge_grant=0;ACTION(PTV_AUTO_DISCOVER);
 i.ge_grant=1;i.log_available=0;ACTION(PTV_AUTO_GE_TRY);
 INIT();i.policy=PTV_NATIVE_ONLY;i.native_ready=0;ACTION(PTV_AUTO_OBSERVE);
 i.native_ready=1;ACTION(PTV_AUTO_NATIVE_TRY);
 INIT();i.coherent=0;ACTION(PTV_AUTO_OBSERVE);CHECK(!s.epoch_known);
 i.coherent=1;i.epoch_valid=0;ACTION(PTV_AUTO_OBSERVE);
 i.epoch_valid=1;ACTION(PTV_AUTO_NATIVE_TRY);
 INIT();i.log_available=0;i.native_grant=i.ge_grant=0;d=NEXT();
 CHECK(d.action==PTV_AUTO_DISCOVER&&d.log_retry);
 d=NEXT();CHECK(d.action==PTV_AUTO_OBSERVE&&!d.log_retry);
 i.now=PTV_AUTO_LOG_RETRY_US;d=NEXT();CHECK(d.log_retry&&d.action==PTV_AUTO_DISCOVER);
 INIT();i.log_available=0;d=NEXT();CHECK(d.action==PTV_AUTO_NATIVE_TRY&&!d.log_retry);
 CHECK(ptv_auto_native_done(&s,PTV_NATIVE_NO_CALL,0));i.ge_grant=0;
 d=NEXT();CHECK(d.action==PTV_AUTO_DISCOVER&&d.log_retry);
 INIT();i.retired=0;i.live_owner=i.owner_valid=1;ACTION(PTV_AUTO_MONITOR);
 i.log_available=0;d=NEXT();CHECK(d.action==PTV_AUTO_MONITOR&&!d.log_retry);
 i.owner_valid=0;ACTION(PTV_AUTO_RETIRE);i.running=0;ACTION(PTV_AUTO_RETIRE);
 i.retired=1;i.live_owner=0;ACTION(PTV_AUTO_RETIRE);CHECK(ptv_auto_retired(&s,1,i.now));ACTION(PTV_AUTO_STOP);
 INIT();i.game_context=0;ACTION(PTV_AUTO_OBSERVE);
 i.observer_ok=0;ACTION(PTV_AUTO_WAIT);i.running=0;ACTION(PTV_AUTO_STOP);
 INIT();i.policy=PTV_NATIVE_ONLY;ACTION(PTV_AUTO_NATIVE_TRY);
 CHECK(ptv_auto_native_done(&s,PTV_NATIVE_NO_CALL,0));ACTION(PTV_AUTO_OBSERVE);
 i.now=PTV_AUTO_NATIVE_RETRY_US;ACTION(PTV_AUTO_NATIVE_TRY);
 CHECK(ptv_auto_native_done(&s,PTV_NATIVE_NO_CALL,i.now));i.now+=10000000u;
 ACTION(PTV_AUTO_OBSERVE);i.signal_epoch++;ACTION(PTV_AUTO_NATIVE_TRY);
 INIT();i.policy=PTV_GE_ONLY;ACTION(PTV_AUTO_GE_TRY);
 CHECK(ptv_auto_ge_done(&s,1,0,0));ACTION(PTV_AUTO_OBSERVE);
 i.now=250000u;ACTION(PTV_AUTO_GE_TRY);CHECK(ptv_auto_ge_done(&s,1,0,i.now));
 i.now+=500000u;ACTION(PTV_AUTO_GE_TRY);CHECK(ptv_auto_ge_done(&s,1,0,i.now));
 i.now+=999999u;ACTION(PTV_AUTO_OBSERVE);
 i.now++;ACTION(PTV_AUTO_GE_TRY);CHECK(s.ge_attempts==4);
 CHECK(ptv_auto_ge_done(&s,1,0,i.now));
 for(unsigned j=0;j<6;j++){
  uint32_t wait=s.ge_wait;CHECK(wait<=PTV_AUTO_GE_MAX_WAIT_US);
  i.now+=wait-1;ACTION(PTV_AUTO_OBSERVE);i.now++;ACTION(PTV_AUTO_GE_TRY);
  CHECK(ptv_auto_ge_done(&s,1,0,i.now));
 }
 CHECK(s.ge_wait==PTV_AUTO_GE_MAX_WAIT_US);
 i.now+=1000000u;ACTION(PTV_AUTO_OBSERVE);
 i.signal_epoch++;ACTION(PTV_AUTO_GE_TRY);CHECK(ptv_auto_ge_done(&s,1,1,i.now));
 i.now+=99999u;ACTION(PTV_AUTO_OBSERVE);i.now++;ACTION(PTV_AUTO_GE_TRY);
 /* Alias is a physical negative result, not a time-based failure. */
 INIT();i.policy=PTV_GE_ONLY;ACTION(PTV_AUTO_GE_TRY);
 ptv_auto_ge_block(&s,PTV_GE_BLOCK_ALIAS,i.capability_epoch);
 CHECK(ptv_auto_ge_done(&s,1,0,i.now));i.now+=100000000u;
 CHECK(NEXT().reason==PTV_AD_GE_EVIDENCE);
 i.signal_epoch++;ACTION(PTV_AUTO_OBSERVE);CHECK(s.ge_block==PTV_GE_BLOCK_ALIAS);
 i.capability_epoch++;ACTION(PTV_AUTO_GE_TRY);
 ptv_auto_ge_block(&s,PTV_GE_BLOCK_RESTORE,i.capability_epoch);
 CHECK(ptv_auto_ge_done(&s,1,0,i.now));
 i.now+=100000000u;i.signal_epoch++;i.capability_epoch++;
 ACTION(PTV_AUTO_OBSERVE);CHECK(s.ge_block==PTV_GE_BLOCK_RESTORE);
 INIT();i.policy=PTV_NATIVE_ONLY;i.now=0xfffffff0u;ACTION(PTV_AUTO_NATIVE_TRY);
 CHECK(ptv_auto_native_done(&s,PTV_NATIVE_NO_CALL,i.now));i.now+=999999u;ACTION(PTV_AUTO_OBSERVE);
 i.now++;ACTION(PTV_AUTO_NATIVE_TRY);
 INIT();i.policy=PTV_GE_ONLY;ACTION(PTV_AUTO_GE_TRY);CHECK(ptv_auto_ge_done(&s,0,1,0));
 ACTION(PTV_AUTO_RETIRE);CHECK(!ptv_auto_baseline_verified(&s,1,1));
 INIT();i.policy=999;i.inputs_valid=1;ACTION(PTV_AUTO_RECHECK_INPUTS);
 INIT();i.retired=0;i.live_owner=i.owner_valid=1;i.trace_only=1;ACTION(PTV_AUTO_RETIRE);
 INIT();i.retired=0;i.live_owner=i.owner_valid=1;i.ge_grant=0;ACTION(PTV_AUTO_RETIRE);
 INIT();i.retired=0;i.live_owner=i.owner_valid=1;i.policy=PTV_NATIVE_ONLY;ACTION(PTV_AUTO_RETIRE);
 INIT();i.retired=1;i.live_owner=1;i.owner_valid=1;ACTION(PTV_AUTO_RETIRE);
 INIT();i.native_grant=i.ge_grant=0;i.discover_ok=0;ACTION(PTV_AUTO_OBSERVE);
 i.discover_ok=1;i.coherent=0;ACTION(PTV_AUTO_DISCOVER);ACTION(PTV_AUTO_OBSERVE);
 INIT();i.coherent=0;i.scaled=1;ACTION(PTV_AUTO_OBSERVE);CHECK(!s.native_latch);
 INIT();i.log_available=0;i.coherent=0;d=NEXT();CHECK(d.log_retry);
 i.coherent=1;ACTION(PTV_AUTO_NATIVE_TRY);CHECK(ptv_auto_native_done(&s,PTV_NATIVE_NO_CALL,i.now));
 i.ge_grant=0;d=NEXT();CHECK(!d.log_retry);
 INIT();i.policy=PTV_GE_ONLY;i.native_grant=0;i.ge_grant=1;i.log_available=0;
 ACTION(PTV_AUTO_GE_TRY);
 printf("PASS %u autonomy scheduler checks (pure host only; no new hardware grants)\n",checks);
}
