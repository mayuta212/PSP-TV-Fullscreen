/* Runtime bridge for the opt-in recognition path. No additional hard
 * imports are required by this module. Missing metadata => no binding. */
#include "abi_binding.h"
static PtvAbiPlan runtime_abi;
static PtvBoundGroup bound_ge,bound_display,bound_cb,bound_lcdc;
#ifdef HOST_TEST
/* The PSP address/UID/range checks are exercised with synthetic kernel
 * addresses in abi_tests. Host pointers must never be passed as firmware
 * addresses. */
static int ptv_fw_module_range(uintptr_t address,PtvModuleRange *m){
 (void)address;(void)m;return 0;
}
#else
#include <pspmodulemgr.h>
static int ptv_fw_module_range(uintptr_t address,PtvModuleRange *m){
 /* Documented SDK ABI + canonical NIDs, resolved through the existing CFW.
  * This is the bootstrap for metadata, not a self-authenticating proof.
  * No guessed structure layout or firmware text scan. */
 int (*uid_of)(const void *);
 int (*describe)(SceUID,SceKernelModuleInfo *);
 char module[]="sceModuleManager",library[]="ModuleMgrForKernel";
 uintptr_t a=(uintptr_t)sctrlHENFindFunction(module,library,0xD8B73127u);
 uintptr_t b=(uintptr_t)sctrlHENFindFunction(module,library,0x748CBED9u);
 if(!ptv_abi_kernel_address(a)||!ptv_abi_kernel_address(b)||a==b||
    !ptv_abi_kernel_address(address))return 0;
 uid_of=(int(*)(const void *))a;describe=(int(*)(SceUID,SceKernelModuleInfo *))b;
 int uid=uid_of((const void *)address);
 if(uid<0)return 0;
 SceKernelModuleInfo info;memset(&info,0,sizeof(info));info.size=sizeof(info);
 if(describe((SceUID)uid,&info)<0||!memchr(info.name,0,sizeof(info.name))||
    sizeof(info.name)>sizeof(m->name))return 0;
 memset(m,0,sizeof(*m));m->uid=uid;
 m->text_base=(uint32_t)(uintptr_t)info.text_addr;m->text_size=info.text_size;
 memcpy(m->name,info.name,sizeof(info.name));
 return 1;
}
#endif
static int bind_runtime(unsigned family,unsigned roles,PtvBoundGroup *g){
 return ptv_bind_group(&runtime_abi,fw,recognition_plan.permit.proof,family,roles,
                      ptv_fw_query,ptv_fw_module_range,g);
}
static int current_runtime(const PtvBoundGroup *g,unsigned roles){
 return ptv_group_current(&runtime_abi,fw,recognition_plan.permit.proof,g,roles,
                          ptv_fw_query,ptv_fw_module_range);
}
static uintptr_t runtime_display(PtvRole role){
 if(!bound_display.roles&&!bind_runtime(PTV_F_DISPLAY,PTV_ABI_DISPLAY,&bound_display))return 0;
 return current_runtime(&bound_display,PTV_ABI_DISPLAY)?bound_display.slot[role].address:0;
}

/* Stage06 Native dispatch must still enforce current signal, exact
 * operation permission and timing before calling these addresses. */
static inline uintptr_t runtime_lcdc(PtvRole role){
 if(role!=PTV_LCDC_SELECT&&role!=PTV_LCDC_REFRESH)return 0;
 if(!bound_lcdc.roles&&!bind_runtime(PTV_F_LCDC,PTV_ABI_LCDC,&bound_lcdc))return 0;
 return current_runtime(&bound_lcdc,PTV_ABI_LCDC)?bound_lcdc.slot[role].address:0;
}
static void report_abi_observations(void){
 /* Candidate discovery only: no dereference, no invocation, no granting.
  * Collect all known setter/getter/GE/LCDC candidate roles even without
  * an MMIO proof, so a remote tester can supply comparable evidence. */
 for(unsigned i=0;i<PTV_API_COUNT;i++){
  PtvApiResult r=ptv_api_find((PtvRole)i,ptv_fw_query,1);
  uint32_t a[]={r.nid,r.provider,r.mask,!!r.address,r.alias_mask};
  out("ROLE_CANDIDATE ");line(ptv_api_desc[i].name,a,N(a));
 }
 for(unsigned i=0;i<N(ptv_abi_observations);i++){
  const PtvAbiObservation *o=&ptv_abi_observations[i];uintptr_t address=0;
#ifndef HOST_TEST
  char module[32],library[32];
  if(strlen(o->module)<sizeof(module)&&strlen(o->library)<sizeof(library)){
   memcpy(module,o->module,strlen(o->module)+1);
   memcpy(library,o->library,strlen(o->library)+1);
   address=(uintptr_t)sctrlHENFindFunction(module,library,o->nid);
  }
#endif
  uint32_t a[]={o->nid,!!address};out("GETTER_CANDIDATE ");line(o->name,a,N(a));
 }
}
