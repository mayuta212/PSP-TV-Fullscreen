/* Canonical NID; CFW resolver maps it for the running firmware. */
    .set noreorder
#include "pspimport.s"
    IMPORT_START "sceSysreg_driver",0x00090000
    IMPORT_FUNC "sceSysreg_driver",0xE2A5D1EE,sceSysregGetTachyonVersion
