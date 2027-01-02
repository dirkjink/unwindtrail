# SPDX-FileCopyrightText: 2026 unwindtrail contributors
#
# SPDX-License-Identifier: MIT

# Compiles libunwindtrail/details/platform_config.test.c for every target the
# platform configuration header knows, and for some it rejects, with Clang's
# --target, syntax only (rule PLAT-6). The macros a compiler predefines for a
# target are then Clang's own for that target, not a list written here; the
# test source includes nothing but the header, so no SDK or system header of
# the target is needed. With LIBUNWINDTRAIL_TEST_SYNTAX_ONLY, the test source checks
# the flags with a static_assert.
#
#   cmake -DCOMPILER=<clang> -DINCLUDE_DIR=<dir> -DSOURCE=<file>
#         -P libunwindtrail-check-targets.cmake
#
# One line per target: <name>|<triple>|<options>|<expected>, where
# <expected> is "<os flag> <compiler flag> [<abi flag>]" or "error: <regular expression>".
# A line whose options remove __clang__ simulates another compiler on that
# target, from the macros Clang leaves: MSVC (_MSC_VER) and GCC (__GNUC__).
cmake_minimum_required(VERSION 3.28...4.4)

set(targets
  "linux|x86_64-linux-gnu||OS_LINUX COMPILER_CLANG"
  "linux-i386-gcc (simulated)|i386-linux-gnu|-U__clang__|OS_LINUX COMPILER_GCC"
  "linux-arm64|aarch64-linux-gnu||OS_LINUX COMPILER_CLANG"
  "linux-armhf|arm-linux-gnueabihf||OS_LINUX COMPILER_CLANG"
  "linux-riscv64|riscv64-linux-gnu||OS_LINUX COMPILER_CLANG"
  "linux-ppc64le|powerpc64le-linux-gnu||OS_LINUX COMPILER_CLANG"
  "linux-gcc (simulated)|x86_64-linux-gnu|-U__clang__|OS_LINUX COMPILER_GCC"
  "macos|arm64-apple-macos13||OS_MACOS COMPILER_CLANG"
  "macos-intel|x86_64-apple-macos13||OS_MACOS COMPILER_CLANG"
  "freebsd|x86_64-unknown-freebsd14||OS_FREEBSD COMPILER_CLANG"
  "freebsd-arm64|aarch64-unknown-freebsd14||OS_FREEBSD COMPILER_CLANG"
  "freebsd-i386|i386-unknown-freebsd14||OS_FREEBSD COMPILER_CLANG"
  "openbsd|x86_64-unknown-openbsd||OS_OPENBSD COMPILER_CLANG"
  "openbsd-arm64|aarch64-unknown-openbsd||OS_OPENBSD COMPILER_CLANG"
  "openbsd-i386|i386-unknown-openbsd||OS_OPENBSD COMPILER_CLANG"
  "netbsd|x86_64-unknown-netbsd||OS_NETBSD COMPILER_CLANG"
  "netbsd-arm64|aarch64-unknown-netbsd||OS_NETBSD COMPILER_CLANG"
  "netbsd-i386|i386-unknown-netbsd||OS_NETBSD COMPILER_CLANG"
  "dragonfly|x86_64-unknown-dragonfly||OS_DRAGONFLY COMPILER_CLANG"
  "android|aarch64-linux-android24||OS_ANDROID COMPILER_CLANG"
  "android-x86_64|x86_64-linux-android24||OS_ANDROID COMPILER_CLANG"
  "windows-clang-cl|x86_64-pc-windows-msvc||OS_WINDOWS COMPILER_CLANG ABI_MSVC"
  "windows-msvc (simulated)|x86_64-pc-windows-msvc|-U__clang__|OS_WINDOWS COMPILER_MSVC ABI_MSVC"
  "windows-mingw-clang|x86_64-w64-mingw32||OS_WINDOWS COMPILER_CLANG ABI_MINGW"
  "windows-mingw-gcc (simulated)|x86_64-w64-mingw32|-U__clang__|OS_WINDOWS COMPILER_GCC ABI_MINGW"
  "windows-mingw-arm64|aarch64-w64-mingw32||OS_WINDOWS COMPILER_CLANG ABI_MINGW"
  "windows-mingw-arm64ec|arm64ec-w64-mingw32||error: unsupported processor"
  "windows-unknown-abi (simulated)|x86_64-w64-mingw32|-U__MINGW32__|error: unsupported compiler for Windows"
  "windows-arm64|aarch64-pc-windows-msvc||error: unsupported processor"
  "windows-arm64ec|arm64ec-pc-windows-msvc||error: unsupported processor"
  "linux-i386-clang|i386-linux-gnu||error: unsupported processor"
  "android-riscv64|riscv64-linux-android35||error: unsupported processor"
  "freebsd-riscv64|riscv64-unknown-freebsd14||error: unsupported processor"
  "freebsd-ppc64le|powerpc64le-unknown-freebsd14||error: unsupported processor"
  "openbsd-riscv64|riscv64-unknown-openbsd||error: unsupported processor"
  "dragonfly-arm64 (simulated)|aarch64-linux-gnu|-U__linux__ -D__DragonFly__|error: unsupported processor"
  "linux-x32|x86_64-linux-gnux32||error: unsupported processor"
  "linux-riscv32|riscv32-linux-gnu||error: unsupported processor"
  "linux-ppc64|powerpc64-linux-gnu||error: unsupported processor"
  "android-x86|i686-linux-android24||error: unsupported processor"
  "windows-x86|i686-pc-windows-msvc||error: unsupported processor"
  "windows-mingw-x86|i686-w64-mingw32||error: unsupported processor"
  "linux-armel|arm-linux-gnueabi||error: unsupported processor"
  "linux-arm64-big-endian|aarch64_be-linux-gnu||error: unsupported processor"
  "linux-armeb|armeb-linux-gnueabihf||error: unsupported processor"
  "android-arm|armv7a-linux-androideabi24||error: unsupported processor"
  "haiku|x86_64-unknown-haiku||error: unsupported operating system"
  "ios|arm64-apple-ios17||error: unsupported operating system")

set(failures "")
foreach(line IN LISTS targets)
  string(REPLACE "|" ";" fields "${line}")
  list(GET fields 0 name)
  list(GET fields 1 triple)
  list(GET fields 2 options)
  list(GET fields 3 expected)
  separate_arguments(options UNIX_COMMAND "${options}")
  if(expected MATCHES "^error: (.*)$")
    set(error "${CMAKE_MATCH_1}")
    set(flags "")
  else()
    set(error "")
    separate_arguments(flags UNIX_COMMAND "${expected}")
    list(GET flags 0 os)
    list(GET flags 1 compiler)
    set(abi ABI_NONE) # not Windows
    list(LENGTH flags count)
    if(count EQUAL 3)
      list(GET flags 2 abi)
    endif()
    set(flags "-DLIBUNWINDTRAIL_TEST_EXPECTED_OS=${os}" "-DLIBUNWINDTRAIL_TEST_EXPECTED_COMPILER=${compiler}"
        "-DLIBUNWINDTRAIL_TEST_EXPECTED_ABI=${abi}")
  endif()
  execute_process(
    COMMAND "${COMPILER}" "--target=${triple}" -std=c2x -fsyntax-only "-I${INCLUDE_DIR}"
            -DLIBUNWINDTRAIL_TEST_SYNTAX_ONLY ${flags} ${options} "${SOURCE}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE output)
  if(error STREQUAL "")
    if(result STREQUAL "0")
      message(STATUS "${name} (${triple}): ${expected}, as expected")
    else()
      list(APPEND failures "${name}")
      message("${name} (${triple}): expected ${expected}, but:\n${output}")
    endif()
  elseif(NOT result STREQUAL "0" AND output MATCHES "${error}")
    message(STATUS "${name} (${triple}): rejected, as expected")
  else()
    list(APPEND failures "${name}")
    message("${name} (${triple}): expected the error '${error}', but:\n${output}")
  endif()
endforeach()
if(failures)
  list(JOIN failures ", " failures)
  message(FATAL_ERROR "targets that the header does not report as expected: ${failures}")
endif()
