/* Independent FIX27 bootstrap: no GE, LCDC, Sysreg, Display, registry or
 * SystemControl imports. Neither MMIO nor framebuffers are touched. */
#include <pspkernel.h>
#include <pspinit.h>
#include <pspsysmem_kernel.h>
#include <stdint.h>
#include "boot_io.h"

PSP_MODULE_INFO("PSPTVBoot20",0x1000,1,0);
static volatile int active;
static SceUID worker_id=-1;

static int boot_worker(SceSize args,void *argp) {
    PtvBoot log;
    int app,model;
    uint32_t fw;
    unsigned i;
    static const unsigned waits[]={250000u,750000u,2000000u,4000000u};
    (void)args;(void)argp;
    ptv_boot_init(&log,sceKernelGetSystemTimeLow());
    ptv_boot_emit(&log,"WORKER_ENTRY",sceKernelGetSystemTimeLow(),0,0,0);
    if(!active)return 0;
    app=sceKernelInitKeyConfig();
    ptv_boot_emit(&log,"APP",sceKernelGetSystemTimeLow(),(uint32_t)app,0,0);
    if(!active)return 0;
    model=sceKernelGetModel();
    ptv_boot_emit(&log,"MODEL",sceKernelGetSystemTimeLow(),(uint32_t)model,0,0);
    if(!active)return 0;
    fw=sceKernelDevkitVersion();
    ptv_boot_emit(&log,"FW",sceKernelGetSystemTimeLow(),fw,0,0);
    /* Re-attempt late mounts on a bounded schedule (7s total nominal delay).
     * A hung kernel I/O call itself has no deadline here. */
    for(i=0;i<sizeof(waits)/sizeof(waits[0])&&active;i++){
        unsigned rem=waits[i];
        while(rem&&active){
            unsigned delay=rem>50000u?50000u:rem;
            sceKernelDelayThread(delay);rem-=delay;
        }
        if(!active)break;
        ptv_boot_emit(&log,"HEARTBEAT",sceKernelGetSystemTimeLow(),
                      (uint32_t)app,(uint32_t)model,fw);
    }
    if(active)ptv_boot_emit(&log,"DONE",sceKernelGetSystemTimeLow(),
                            (uint32_t)app,(uint32_t)model,fw);
    return 0;
}

int module_start(SceSize args,void *argp) {
    (void)args;(void)argp;
    active=1;
    worker_id=sceKernelCreateThread("PTVBoot16",boot_worker,0x1a,0x3000,0,0);
    if(worker_id<0){active=0;return 1;}
    if(sceKernelStartThread(worker_id,0,0)<0){
        sceKernelDeleteThread(worker_id);worker_id=-1;active=0;return 1;
    }
    return 0;
}

int module_stop(SceSize args,void *argp) {
    unsigned timeout=1500000u;
    (void)args;(void)argp;
    active=0;
    if(worker_id<0)return 0;
    /* Do not terminate or reclaim a worker blocked in the I/O subsystem. */
    if(sceKernelWaitThreadEnd(worker_id,&timeout)<0)return 1;
    if(sceKernelDeleteThread(worker_id)<0)return 1;
    worker_id=-1;
    return 0;
}
