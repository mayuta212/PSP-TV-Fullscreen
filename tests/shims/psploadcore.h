#include <stdint.h>
#include "pspkernel.h"
typedef struct {char modname[27];uint16_t attribute;uint32_t text_addr,text_size,data_size,bss_size,gp_value,entry_addr,nsegment,segmentaddr[4],segmentsize[4];void *ent_top,*stub_top;uint32_t ent_size,stub_size;} SceModule;
SceModule *sceKernelFindModuleByName(const char*);
SceModule *sceKernelFindModuleByUID(SceUID);
