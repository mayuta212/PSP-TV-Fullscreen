TARGET = PSPTVFullscreen
OBJS = main.o lcdc_imports.o sysreg_imports.o reg_imports.o
CFLAGS = -O2 -G0 -Wall -Wextra -std=c99 -fno-pic -fno-builtin
ASFLAGS = -G0 -O2
LIBS = -lpspsystemctrl_kernel
BUILD_PRX = 1
PRX_EXPORTS = exports.exp
USE_KERNEL_LIBS = 1
USE_KERNEL_LIBC = 1
PSP_FW_VERSION = 661
LDFLAGS = -nostartfiles
PSPSDK = $(shell psp-config --pspsdk-path)
include $(PSPSDK)/lib/build.mak
main.o: driver_native.h driver_ge.h scaler_evidence.h abi_role_contract.h abi_inventory.h capability_profile.h autonomy.h ge_lifetime.h worker_recognized.inc observer.inc runtime_caps.h runtime_caps.inc startup_io.h startup.inc ge_recovery.h ge_session.inc ge_route.h ge_recognized.inc native_route.h native_lifetime.h native_recognized.inc local_replay.h abi_binding.h abi_binding.inc recognition.h recognition.inc access_policy.h native_policy.h tv_aspect.h signal_profile.h capabilities.inc api_resolver.h diag/boot_io.h storage.h guard.h external.inc cadence.inc live.inc present.inc probe.inc ge_list.inc sharp.inc progress.inc config.inc

