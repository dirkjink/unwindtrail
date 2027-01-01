#!/bin/sh
# SPDX-FileCopyrightText: 2026 unwindtrail contributors
#
# SPDX-License-Identifier: MIT

# Runs a program on the Android device that adb is connected to, as
# CMAKE_CROSSCOMPILING_EMULATOR (.github/scripts/test-cross.sh): copies it there
# with the shared libraries of its build tree and the files and directories
# among its arguments, and returns its exit code.
#
# Usage: .github/scripts/android-run.sh <program> [argument...]

set -eu

program=$1
shift
# A directory for each program: ctest runs several at once.
remote=/data/local/tmp/unwindtrail/$(printf '%s' "$program" | cksum | cut -d ' ' -f 1)
adb shell "mkdir -p $remote/data" </dev/null

name=$(basename "$program")
adb push "$program" "$remote/" </dev/null >/dev/null
# The fixture is next to the program, the library one directory above.
for library in "$(dirname "$program")"/*.so "$(dirname "$program")"/../*.so; do
  if [ -e "$library" ]; then adb push "$library" "$remote/" </dev/null >/dev/null; fi
done

command="cd $remote && chmod 755 '$name' && LD_LIBRARY_PATH=$remote './$name'"
for argument; do
  if [ -e "$argument" ]; then
    # A directory of its own: a fuzz target and its corpus have one name.
    adb push "$argument" "$remote/data/" </dev/null >/dev/null
    argument=data/$(basename "$argument")
  fi
  command="$command '$argument'"
done
exec adb shell "$command" </dev/null
