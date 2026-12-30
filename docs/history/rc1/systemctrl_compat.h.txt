#ifndef PSPTV_SYSTEMCTRL_COMPAT_H
#define PSPTV_SYSTEMCTRL_COMPAT_H
/* Minimal SystemCtrlForKernel ABI declarations, verified against ARK-4. */
unsigned int sctrlHENFindFunction(char *modname, char *libname, unsigned int nid);
void sctrlHENPatchSyscall(void *addr, void *newaddr);
#endif
