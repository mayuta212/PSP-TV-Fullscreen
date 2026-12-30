# PSPTVFullscreen v2.0.0

Built with PSPDEV v20261203 Debian x86_64, GCC 15.2.0. The SDK must include systemctrl.h and libpspsystemctrl_kernel.a.
Set PSPDEV to the toolchain root. Run these commands from the extracted source directory.

```sh
sh run_host_tests.sh
sh build_psp.sh
sh package_release.sh
```

The ZIP appears in the parent directory. Only the main PRX is distributed.
The build also checks the standalone diagnostic tool inherited from FIX27. Leave it disabled.
FIX27 identifiers in test fixtures, build receipts and diagnostic field names preserve compatibility.
Physical traces are sampled observations. Host tests simulate timing and hardware access.
