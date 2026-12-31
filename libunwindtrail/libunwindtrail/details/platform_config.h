// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#pragma once

/// \file
/// \brief Internal: what the compiler and the platform are. Installed because
/// `itanium.h` needs it; no part of the API.

// The one file of libunwindtrail that tests the macros the compiler and the
// platform predefine (_WIN32, __linux__, _MSC_VER, __x86_64__, ...), rule
// PLAT-4. Everything else reads its flags through LIBUNWINDTRAIL_IS() (rule
// PLAT-5):
//
//   #if LIBUNWINDTRAIL_IS(OS_WINDOWS)
//
// A flag name that does not exist, or a file that uses LIBUNWINDTRAIL_IS()
// without including this header, does not compile. An #ifdef would compile
// and silently take the wrong branch.

/// \cond INTERNAL
#define LIBUNWINDTRAIL_CAT_IMPL(a, b) a##b
#define LIBUNWINDTRAIL_CAT(a, b) LIBUNWINDTRAIL_CAT_IMPL(a, b)
#define LIBUNWINDTRAIL_IS(flag) \
  (LIBUNWINDTRAIL_CAT(LIBUNWINDTRAIL_FLAG_, flag)())

// Compiler: exactly one flag is 1. Clang defines __GNUC__ as well, and as
// clang-cl _MSC_VER, so it is tested first.
#if defined(__clang__)
#  define LIBUNWINDTRAIL_FLAG_COMPILER_CLANG() 1
#  define LIBUNWINDTRAIL_FLAG_COMPILER_GCC() 0
#  define LIBUNWINDTRAIL_FLAG_COMPILER_MSVC() 0
#elif defined(_MSC_VER)
#  define LIBUNWINDTRAIL_FLAG_COMPILER_CLANG() 0
#  define LIBUNWINDTRAIL_FLAG_COMPILER_GCC() 0
#  define LIBUNWINDTRAIL_FLAG_COMPILER_MSVC() 1
#elif defined(__GNUC__)
#  define LIBUNWINDTRAIL_FLAG_COMPILER_CLANG() 0
#  define LIBUNWINDTRAIL_FLAG_COMPILER_GCC() 1
#  define LIBUNWINDTRAIL_FLAG_COMPILER_MSVC() 0
#else
#  error "libunwindtrail: unsupported compiler (GCC, Clang, MSVC)"
#endif

// Operating system: exactly one flag is 1.
// - Windows: only with the ABI of MSVC. MinGW has an unwind.h of its own.
// - macOS: __APPLE__ also holds for iOS, tvOS and watchOS; the macro of the
//   deployment target is set for macOS only.
// - Linux: Android defines __linux__ as well and was never tested.
#if defined(_WIN32) && defined(_MSC_VER)
#  define LIBUNWINDTRAIL_FLAG_OS_WINDOWS() 1
#else
#  define LIBUNWINDTRAIL_FLAG_OS_WINDOWS() 0
#endif
#if defined(__APPLE__) && defined(__ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__)
#  define LIBUNWINDTRAIL_FLAG_OS_MACOS() 1
#else
#  define LIBUNWINDTRAIL_FLAG_OS_MACOS() 0
#endif
#if defined(__linux__) && !defined(__ANDROID__)
#  define LIBUNWINDTRAIL_FLAG_OS_LINUX() 1
#else
#  define LIBUNWINDTRAIL_FLAG_OS_LINUX() 0
#endif
#if defined(__FreeBSD__)
#  define LIBUNWINDTRAIL_FLAG_OS_FREEBSD() 1
#else
#  define LIBUNWINDTRAIL_FLAG_OS_FREEBSD() 0
#endif
#if defined(__OpenBSD__)
#  define LIBUNWINDTRAIL_FLAG_OS_OPENBSD() 1
#else
#  define LIBUNWINDTRAIL_FLAG_OS_OPENBSD() 0
#endif
#if LIBUNWINDTRAIL_IS(OS_WINDOWS) + LIBUNWINDTRAIL_IS(OS_MACOS) +     \
        LIBUNWINDTRAIL_IS(OS_LINUX) + LIBUNWINDTRAIL_IS(OS_FREEBSD) + \
        LIBUNWINDTRAIL_IS(OS_OPENBSD) !=                              \
    1
#  error \
      "libunwindtrail: unsupported operating system (Linux, macOS, FreeBSD, OpenBSD, Windows with MSVC)"
#endif

// Processor: exactly one flag is 1. ARM64EC defines _M_X64 but unwinds
// differently; on Windows only x64 is supported. The x32 ABI has 32-bit
// pointers.
#if (defined(__x86_64__) || defined(_M_X64)) && !defined(__ILP32__) && \
    !defined(_M_ARM64EC)
#  define LIBUNWINDTRAIL_FLAG_CPU_X86_64() 1
#  define LIBUNWINDTRAIL_FLAG_CPU_ARM64() 0
#elif defined(__aarch64__) && !defined(__ILP32__) && !defined(_WIN32)
#  define LIBUNWINDTRAIL_FLAG_CPU_X86_64() 0
#  define LIBUNWINDTRAIL_FLAG_CPU_ARM64() 1
#else
#  error \
      "libunwindtrail: unsupported processor (x86-64; arm64 except on Windows)"
#endif
/// \endcond
