#!/bin/sh
# SPDX-License-Identifier: MIT
# Run the native regressions and installed-package consumers for one
# configuration, using the current OS/compiler. Requires CMake >= 3.28.
set -eu
root=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
config=${1:-Debug}
shared=${2:-OFF}
case "$config" in Debug|Release) ;; *) echo "Use Debug or Release" >&2; exit 2;; esac
case "$shared" in ON|OFF) ;; *) echo "Use ON or OFF for shared libraries" >&2; exit 2;; esac
build="$root/out/native-$config-$shared"
prefix="$build/install"
shift_count=$#
if [ "$shift_count" -ge 2 ]; then shift 2; else set --; fi
cmake -S "$root" -B "$build" -G Ninja \
    -DCMAKE_BUILD_TYPE="$config" -DBUILD_SHARED_LIBS="$shared" -DBUILD_TESTING=ON "$@"
cmake --build "$build"
ctest --test-dir "$build" --output-on-failure --no-tests=error
cmake --install "$build" --prefix "$prefix"
cmake -S "$root/tests/consumer" -B "$build/consumer" -G Ninja \
    -DCMAKE_BUILD_TYPE="$config" -DCMAKE_PREFIX_PATH="$prefix"
cmake --build "$build/consumer"
ctest --test-dir "$build/consumer" --output-on-failure --no-tests=error
cmake -S "$root/tests/stacktrail/discovery" -B "$build/discovery" -G Ninja \
    -DCMAKE_BUILD_TYPE="$config" -DCMAKE_PREFIX_PATH="$prefix"
