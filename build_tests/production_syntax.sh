#!/bin/sh
# SIMULATED declarations only; catches production-only C syntax and pointer
# mismatches, including newlib-style uint32_t = unsigned long on 32-bit.
# This is NOT PSPSDK compilation, PSP link, API ABI or actual runtime validation.
set -eu
cd "$(dirname "$0")/.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT HUP INT TERM
cp tests/shims/*.h "$d/"
cat > "$d/stdint.h" <<'HDR'
#ifndef TEST_STDINT_H
#define TEST_STDINT_H
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned long uint32_t;
typedef unsigned long long uint64_t;
typedef signed int int32_t;
typedef unsigned long uintptr_t;
#define UINT32_MAX 0xffffffffUL
#endif
HDR
cat > "$d/stddef.h" <<'HDR'
#ifndef TEST_STDDEF_H
#define TEST_STDDEF_H
typedef unsigned int size_t;
#define NULL ((void*)0)
#endif
HDR
cat > "$d/string.h" <<'HDR'
#include <stddef.h>
void *memcpy(void *,const void *,size_t);
void *memset(void *,int,size_t);
int memcmp(const void *,const void *,size_t);
void *memchr(const void *,int,size_t);
int strcmp(const char *,const char *);
int strncmp(const char *,const char *,size_t);
size_t strlen(const char *);
HDR
cat >> "$d/pspkernel.h" <<'HDR'
unsigned sceKernelCpuSuspendIntr(void);
void sceKernelCpuResumeIntr(unsigned);
void sceKernelDcacheWritebackAll(void);
void sceKernelIcacheInvalidateAll(void);
void sceKernelDcacheWritebackInvalidateRange(void *,unsigned);
int sceKernelAllocPartitionMemory(int,const char *,int,unsigned,void *);
int sceKernelFreePartitionMemory(int);
void *sceKernelGetBlockHeadAddr(int);
int sceKernelCreateSema(const char *,int,int,int,void *);
int sceKernelWaitSema(int,int,unsigned *);
int sceKernelSignalSema(int,int);
int sceKernelDeleteSema(int);
#define PSP_SMEM_High 1
HDR
cat >> "$d/pspdisplay.h" <<'HDR'
int sceDisplayIsVblank(void);
HDR
cat > "$d/pspge.h" <<'HDR'
typedef struct {unsigned data[512];} PspGeContext;
typedef struct {unsigned size;PspGeContext *context;unsigned numStacks;void *stacks;} PspGeListArgs;
typedef struct {void (*signal_func)(int,void*);void *signal_arg;void (*finish_func)(int,void*);void *finish_arg;} PspGeCallbackData;
#define PSP_GE_LIST_DONE 0
#define PSP_GE_LIST_CANCEL_DONE 4
HDR
cat > "$d/pspsdk.h" <<'HDR'
unsigned pspSdkSetK1(unsigned);
HDR
cat > "$d/systemctrl.h" <<'HDR'
unsigned int sctrlHENFindFunction(char *,char *,unsigned int);
void sctrlHENPatchSyscall(void *,void *);
HDR
cat > "$d/pspmodulemgr.h" <<'HDR'
#include "pspkernel.h"
typedef struct {unsigned size;char name[32];void *text_addr;unsigned text_size;} SceKernelModuleInfo;
HDR
for src in main.c diag/boot.c; do
  cc -m32 -nostdinc -I"$d" -ffreestanding -std=c99 -Wall -Wextra \
    -Werror=implicit-function-declaration -Werror=incompatible-pointer-types \
    -Werror=discarded-qualifiers -fsyntax-only "$src"
done
echo 'PASS production syntax with synthetic 32-bit PSP declarations (not SDK build)'
