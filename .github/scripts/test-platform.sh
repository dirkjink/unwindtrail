#!/bin/sh
# SPDX-FileCopyrightText: 2026 unwindtrail contributors
#
# SPDX-License-Identifier: MIT

# Builds and tests the workspace natively with GCC or Clang, without vcpkg and
# presets, for the platforms on which the presets are not used (Linux on
# arm64, macOS, the BSDs, MinGW in a shell of MSYS2, Linux with icx): Debug and Release, static and shared, each with the
# functional tests against the installation, once without the optional queries of
# the unwinder, and once without the lookup of functions only, as in a cross
# build. POSIX sh: the BSDs have no bash.
#
# Usage: .github/scripts/test-platform.sh

set -eu

root=build/platform
# CMake for Windows does not know the paths of the shell of MSYS2.
if command -v cygpath >/dev/null; then base=$(cygpath -m "$PWD"); else base=$PWD; fi
flags='-Wall -Wextra -Wpedantic -Wconversion -Wdate-time -Wvla'

run() {
  tree=$1
  shift
  echo "== $tree: $*"
  cmake -S . -B "$tree" -G Ninja -DCMAKE_COMPILE_WARNING_AS_ERROR=ON \
    "-DCMAKE_C_FLAGS=$flags" "-DCMAKE_CXX_FLAGS=$flags" "$@"
  cmake --build "$tree"
  ctest --test-dir "$tree" --output-on-failure --no-tests=error -j4
}

for config in Debug Release; do
  for shared in OFF ON; do
    tree=$root/$config-$shared
    run "$tree" "-DCMAKE_BUILD_TYPE=$config" "-DBUILD_SHARED_LIBS=$shared"
    cmake --install "$tree" --prefix "$tree-install"
    cmake -S libunwindtrail/tests -B "$tree-tests" -G Ninja \
      "-DCMAKE_BUILD_TYPE=$config" "-DCMAKE_PREFIX_PATH=$base/$tree-install"
    cmake --build "$tree-tests"
    ctest --test-dir "$tree-tests" --output-on-failure --no-tests=error -j4
  done
done
run "$root/no-optional" -DCMAKE_BUILD_TYPE=Debug -DLIBUNWINDTRAIL_ITANIUM_DISABLE_OPTIONAL=ON
run "$root/no-lookup" -DCMAKE_BUILD_TYPE=Release -DLIBUNWINDTRAIL_FIND_PC_MODE=DISABLED
echo "platform: ok"
