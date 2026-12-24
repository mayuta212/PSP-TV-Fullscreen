#ifndef MOCK_PSP_H
#define MOCK_PSP_H
#include <stdint.h>
#include <stddef.h>
typedef int SceUID;typedef unsigned SceSize;
#define PSP_MODULE_INFO(a,b,c,d)
unsigned sceKernelGetSystemTimeLow(void);int sceKernelGetModel(void);int sceSysregGetTachyonVersion(void);unsigned sceKernelDevkitVersion(void);
int sceKernelDelayThread(unsigned);int sceKernelCreateThread(const char*,int(*)(SceSize,void*),int,unsigned,unsigned,void*);int sceKernelStartThread(int,unsigned,void*);int sceKernelDeleteThread(int);int sceKernelWaitThreadEnd(int,void*);
#endif
