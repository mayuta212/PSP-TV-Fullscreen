#include <stdio.h>
#include <assert.h>
#include "../access_policy.h"
static unsigned tests;
#define CHECK(x) do{assert(x);++tests;}while(0)
int main(void){
 PtvAccessEvidence e={0x06060110,0x00810000,0x06060110,0x00810000,
  PTV_PROOF_NONE,0,PTV_R_MODERN,PTV_A_M_PRESET|PTV_A_M_REFRESH|PTV_A_M_GE|PTV_A_M_RESTORE};
 PtvAccess a=ptv_access_issue(&e);
 CHECK(!a.reads&&!a.ops);
 e.proof=PTV_PROOF_LOCAL_REPLAY;
 a=ptv_access_issue(&e);CHECK(!a.reads&&!a.ops); /* same silicon != device binding */
 e.device_binding_verified=1;e.proven_chip=0x00720000;
 a=ptv_access_issue(&e);CHECK(!a.reads&&!a.ops);
 e.proven_chip=e.current_chip;e.proven_fw=0x06060010;
 a=ptv_access_issue(&e);CHECK(!a.reads&&!a.ops);
 e.proven_fw=e.current_fw;a=ptv_access_issue(&e);
 CHECK(a.reads==PTV_R_MODERN&&a.ops==e.operation_scope);
 CHECK(ptv_access_can_sample_bank(&a,PTV_BANK_MODERN));
 CHECK(!ptv_access_can_sample_bank(&a,PTV_BANK_LEGACY));
 CHECK(!ptv_access_can_sample_bank(&a,PTV_BANK_UNKNOWN));
 CHECK(ptv_access_can_read(&a,0xbe140000));
 CHECK(ptv_access_can_read(&a,0xbe140100));
 CHECK(!ptv_access_can_read(&a,0xbe14001c)); /* opposite ctrl != opposite body */
 CHECK(ptv_access_can_read(&a,0xbe14011c));
 CHECK(ptv_access_can_read(&a,0xbe140180));
 CHECK(ptv_access_can_read(&a,0xbc800108));
 CHECK(!ptv_access_can_read(&a,0xbc100058));
 CHECK(!ptv_access_can_read(&a,0xbc100060));
 PtvAccessState s={PTV_BANK_MODERN,1,PTV_SIG_P_GAME,0x2d2,1,1,1,1,0};
 CHECK(ptv_access_can_operate(&a,PTV_A_M_PRESET,&s));
 CHECK(ptv_access_can_operate(&a,PTV_A_M_REFRESH,&s));
 CHECK(ptv_access_can_operate(&a,PTV_A_M_GE,&s));
 CHECK(ptv_access_can_operate(&a,PTV_A_M_RESTORE,&s));
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_HOME_REPAIR,&s));
 CHECK(!ptv_access_can_operate(&a,PTV_A_L_GE,&s));
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_GE|PTV_A_M_REFRESH,&s));
 s.coherent=0;
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_GE,&s));
 s.coherent=1;s.profile_confirmed=0;
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_PRESET,&s));
 s.profile_confirmed=1;s.abi_confirmed=0;
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_REFRESH,&s));
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_GE,&s));
 CHECK(ptv_access_can_operate(&a,PTV_A_M_RESTORE,&s));
 s.abi_confirmed=1;s.owned_target=0;s.cleanup_target_confirmed=0;
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_GE,&s));
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_RESTORE,&s));
 s.owned_target=1;s.cleanup_target_confirmed=1;s.active_bank=PTV_BANK_UNKNOWN;
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_GE,&s));
 s.active_bank=PTV_BANK_MODERN;s.signal=PTV_SIG_I_GAME;s.mode=0x6d1;
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_REFRESH,&s));
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_PRESET,&s));
 CHECK(ptv_access_can_operate(&a,PTV_A_M_GE,&s));
 s.signal=PTV_SIG_I_MENU;s.mode=0xd1;
 CHECK(ptv_access_can_operate(&a,PTV_A_M_PRESET,&s));
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_GE,&s));
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_HOME_REPAIR,&s));
 e.operation_scope|=PTV_A_M_HOME_REPAIR;
 a=ptv_access_issue(&e);
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_HOME_REPAIR,&s)); /* HOME retains GAME mode in measured path */
 s.signal=PTV_SIG_I_GAME;s.mode=0x6d1;
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_HOME_REPAIR,&s));
 s.repair_target_confirmed=1;
 CHECK(ptv_access_can_operate(&a,PTV_A_M_HOME_REPAIR,&s));
 s.mode=0x2d2;CHECK(!ptv_access_can_operate(&a,PTV_A_M_GE,&s));
 s.mode=0x6d1;s.abi_confirmed=0;
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_HOME_REPAIR,&s));
 s.abi_confirmed=1;
 s.owned_target=0;CHECK(!ptv_access_can_operate(&a,PTV_A_M_HOME_REPAIR,&s));
 e.operation_scope&=~PTV_A_M_RESTORE;
 a=ptv_access_issue(&e);
 CHECK(!(a.ops&(PTV_A_M_GE|PTV_A_M_HOME_REPAIR)));
 e.read_scope=PTV_R_CONTROLS;
 a=ptv_access_issue(&e);CHECK(!a.ops);
 CHECK(!ptv_access_can_sample_bank(&a,PTV_BANK_MODERN));
 CHECK(ptv_access_can_read(&a,0xbe140100));
 CHECK(!ptv_access_can_read(&a,0xbe140104));
 e.read_scope=PTV_R_LEGACY;e.operation_scope=PTV_A_L_PRESET|PTV_A_L_GE|PTV_A_L_RESTORE;
 a=ptv_access_issue(&e);
 CHECK(ptv_access_can_sample_bank(&a,PTV_BANK_LEGACY));
 CHECK(!ptv_access_can_sample_bank(&a,PTV_BANK_MODERN));
 s.active_bank=PTV_BANK_LEGACY;s.signal=PTV_SIG_I_MENU;s.mode=0xd1;s.owned_target=1;
 CHECK(ptv_access_can_operate(&a,PTV_A_L_PRESET,&s));
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_PRESET,&s));
 s.signal=PTV_SIG_I_GAME;s.mode=0x6d1;
 CHECK(ptv_access_can_operate(&a,PTV_A_L_GE,&s));
 CHECK(!ptv_access_can_operate(&a,PTV_A_M_GE,&s));
 e.read_scope=PTV_R_ALL;e.operation_scope=0;a=ptv_access_issue(&e);
 CHECK(!a.ops);
 CHECK(ptv_access_can_read(&a,0xbc100058));
 CHECK(ptv_access_can_read(&a,0xbc100060));
 CHECK(!ptv_access_can_read(&a,0xbe140002));
 CHECK(!ptv_access_can_read(&a,0xbe140174));
 CHECK(!ptv_access_can_read(&a,0xbe140200));
 CHECK(!ptv_access_can_read(&a,0xbc800110));
 CHECK(!ptv_access_can_read(&a,0xbd000000));
 e.read_scope|=0x200;a=ptv_access_issue(&e);CHECK(!a.reads&&!a.ops);
 e.read_scope=PTV_R_ALL;e.current_chip=e.proven_chip=0;
 a=ptv_access_issue(&e);CHECK(!a.reads&&!a.ops);
 printf("PASS %u access-policy checks (pure host tests)\n",tests);
 return 0;
}
