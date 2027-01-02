#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 unwindtrail contributors
#
# SPDX-License-Identifier: MIT

# Builds the package for a target that GitHub has no runner for, and runs its
# tests in an emulator: static and shared, in the build tree only.
#
# - armhf, i386, riscv64, ppc64le: Linux, with GCC's cross compiler and QEMU's user mode
#   (Ubuntu: g++-arm-linux-gnueabihf, g++-i686-linux-gnu, g++-riscv64-linux-gnu or
#   g++-powerpc64le-linux-gnu, and qemu-user);
# - ppc64le-clang: the same with Clang, which uses the libraries of the cross
#   compiler. Clang leaves padding unset that GCC clears;
# - android: the NDK in ANDROID_NDK_ROOT and the device or emulator that adb
#   is connected to. The ABI is x86_64, unless ANDROID_ABI names another.
#
# CMake runs the tests, and the programs with which it examines the unwinder,
# through CMAKE_CROSSCOMPILING_EMULATOR.
#
# Usage: .github/scripts/test-cross.sh armhf|i386|riscv64|ppc64le|ppc64le-clang|android

set -euo pipefail

linux() { # <processor> <triple> <qemu>
  target=(-DCMAKE_SYSTEM_NAME=Linux "-DCMAKE_SYSTEM_PROCESSOR=$1"
    "-DCMAKE_C_COMPILER=$2-gcc" "-DCMAKE_CXX_COMPILER=$2-g++"
    "-DCMAKE_CROSSCOMPILING_EMULATOR=$3;-L;/usr/$2")
}

case "${1:-}" in
  armhf) linux armv7l arm-linux-gnueabihf qemu-arm ;;
  i386) linux i686 i686-linux-gnu qemu-i386 ;;
  riscv64) linux riscv64 riscv64-linux-gnu qemu-riscv64 ;;
  ppc64le) linux ppc64le powerpc64le-linux-gnu qemu-ppc64le ;;
  ppc64le-clang)
    linux ppc64le powerpc64le-linux-gnu qemu-ppc64le
    target+=(-DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
      -DCMAKE_C_COMPILER_TARGET=powerpc64le-linux-gnu
      -DCMAKE_CXX_COMPILER_TARGET=powerpc64le-linux-gnu)
    ;;
  android)
    : "${ANDROID_NDK_ROOT:?ANDROID_NDK_ROOT is not set}"
    target=("-DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK_ROOT/build/cmake/android.toolchain.cmake"
      "-DANDROID_ABI=${ANDROID_ABI:-x86_64}" -DANDROID_PLATFORM=android-24
      "-DCMAKE_CROSSCOMPILING_EMULATOR=$PWD/.github/scripts/android-run.sh")
    ;;
  *)
    echo "usage: $0 armhf|i386|riscv64|ppc64le|ppc64le-clang|android" >&2
    exit 2
    ;;
esac

flags='-Wall -Wextra -Wpedantic -Wconversion -Wdate-time -Wvla'
for build in Debug:OFF Release:ON; do
  tree=build/cross/$1-${build%:*}
  echo "== $tree"
  cmake -S libunwindtrail -B "$tree" -G Ninja "${target[@]}" \
    "-DCMAKE_BUILD_TYPE=${build%:*}" "-DBUILD_SHARED_LIBS=${build#*:}" \
    -DCMAKE_COMPILE_WARNING_AS_ERROR=ON "-DCMAKE_C_FLAGS=$flags" "-DCMAKE_CXX_FLAGS=$flags"
  cmake --build "$tree"
  ctest --test-dir "$tree" --output-on-failure --no-tests=error -j4
done
echo "cross: ok ($1)"
