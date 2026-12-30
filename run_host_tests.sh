#!/bin/sh
set -eu
cd "$(dirname "$0")"
for d in access_tests recognition_tests abi_tests native_route_tests native_lifetime_tests ge_route_tests ge_recovery_tests startup_tests runtime_caps_tests capability_profile_tests abi_inventory_tests scaler_tests driver_native_tests driver_ge_tests tests; do
  echo "=== $d ==="
  sh "$d/run.sh"
done
echo '=== native_tests (historic FIX13) ==='
sh native_tests/run_host_tests.sh
echo '=== diag_tests ==='
sh diag_tests/run.sh
echo '=== production syntax (synthetic, not SDK) ==='
sh build_tests/production_syntax.sh
echo '=== distribution plumbing (temporary fixtures only) ==='
sh build_tests/package_test.sh
echo '=== autonomy scheduler (pure) ==='
sh autonomy_tests/run.sh

echo "=== GE lifetime (signal epochs and dispatch) ==="
sh ge_lifetime_tests/run.sh
