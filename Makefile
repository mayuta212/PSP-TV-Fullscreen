TARGET = PSPTVFullscreen
OBJS = main.o native.o lcdc_imports.o sysreg_imports.o reg_imports.o systemctrl_imports.o
CFLAGS = -O2 -G0 -Wall -Wextra -std=c99 -fno-pic -fno-builtin
ASFLAGS = -G0 -O2
BUILD_PRX = 1
PRX_EXPORTS = exports.exp
USE_KERNEL_LIBS = 1
USE_KERNEL_LIBC = 1
PSP_FW_VERSION = 661
LDFLAGS = -nostartfiles
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
main.o: guard.h external.inc cadence.inc live.inc present.inc probe.inc ge_list.inc sharp.inc progress.inc config.inc unknown_diag.inc systemctrl_compat.h
