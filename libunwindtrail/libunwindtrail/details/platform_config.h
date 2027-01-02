// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#pragma once

/// \file
/// \brief Compiles only if the library supports the target.
///
/// A build that has another solution for other targets can include this header
/// in a compile check. That, and the path of the header, are part of the API.
/// The macros in it are not: they are internal, and installed because
/// `itanium.h` needs them.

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

// Operating system: exactly one flag is 1. It says nothing about the
// compiler; the ABI below does.
// - macOS: __APPLE__ also holds for iOS, tvOS and watchOS; the macro of the
//   deployment target is set for macOS only.
// - Android defines __linux__ as well, but has another C library and another
//   unwinder: it is not OS_LINUX.
#if defined(_WIN32)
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
#if defined(__linux__) && defined(__ANDROID__)
#  define LIBUNWINDTRAIL_FLAG_OS_ANDROID() 1
#else
#  define LIBUNWINDTRAIL_FLAG_OS_ANDROID() 0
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
#if defined(__NetBSD__)
#  define LIBUNWINDTRAIL_FLAG_OS_NETBSD() 1
#else
#  define LIBUNWINDTRAIL_FLAG_OS_NETBSD() 0
#endif
#if defined(__DragonFly__)
#  define LIBUNWINDTRAIL_FLAG_OS_DRAGONFLY() 1
#else
#  define LIBUNWINDTRAIL_FLAG_OS_DRAGONFLY() 0
#endif
#if LIBUNWINDTRAIL_IS(OS_WINDOWS) + LIBUNWINDTRAIL_IS(OS_MACOS) +         \
        LIBUNWINDTRAIL_IS(OS_LINUX) + LIBUNWINDTRAIL_IS(OS_ANDROID) +     \
        LIBUNWINDTRAIL_IS(OS_FREEBSD) + LIBUNWINDTRAIL_IS(OS_OPENBSD) +   \
        LIBUNWINDTRAIL_IS(OS_NETBSD) + LIBUNWINDTRAIL_IS(OS_DRAGONFLY) != \
    1
#  error \
      "libunwindtrail: unsupported operating system (Linux, Android, macOS, FreeBSD, OpenBSD, NetBSD, DragonFly BSD, Windows)"
#endif

// ABI on Windows: exactly one flag is 1 there, none elsewhere. The operating
// system alone does not decide which code fits, and neither does the
// compiler, since Clang comes with either ABI:
// - MSVC and clang-cl have __try, but no <unwind.h>;
// - MinGW (GCC, Clang) has an <unwind.h> like the Unix systems, but its GCC
//   has no __try.
#if LIBUNWINDTRAIL_IS(OS_WINDOWS) && defined(_MSC_VER)
#  define LIBUNWINDTRAIL_FLAG_ABI_MSVC() 1
#else
#  define LIBUNWINDTRAIL_FLAG_ABI_MSVC() 0
#endif
#if LIBUNWINDTRAIL_IS(OS_WINDOWS) && defined(__MINGW32__)
#  define LIBUNWINDTRAIL_FLAG_ABI_MINGW() 1
#else
#  define LIBUNWINDTRAIL_FLAG_ABI_MINGW() 0
#endif
#if LIBUNWINDTRAIL_IS(OS_WINDOWS) != \
    LIBUNWINDTRAIL_IS(ABI_MSVC) + LIBUNWINDTRAIL_IS(ABI_MINGW)
#  error \
      "libunwindtrail: unsupported compiler for Windows (MSVC, clang-cl, MinGW with GCC or Clang)"
#endif

// Processor: exactly one flag is 1. The ABIs of 64-bit processors with 32-bit
// pointers (x32, ILP32) are not supported.
// Only the combinations in the table of README.md: programs rely on this header
// to tell whether the library supports a target.
// cmake/libunwindtrail-check-targets.cmake lists them as well.
// - x86 (32 bits): only on Linux with GCC, and on FreeBSD, OpenBSD and NetBSD.
//   Windows has no function tables there.
// - ARM (32 bits): only on Linux, little-endian and with the hard-float ABI
//   (armhf). Its unwind tables are those of the ARM EHABI, and its <unwind.h>
//   differs: see itanium/backtrace.c.
// - arm64: only little-endian, and not on DragonFly BSD, which exists only for
//   x86-64. On Windows only with MinGW, whose <unwind.h> does the work; the
//   code in windows/ knows only the registers of x64. ARM64EC defines the
//   macros of x86-64, but unwinds differently.
// - RISC-V (64 bits): only on Linux.
// - POWER: only on Linux, little-endian. The big-endian ABI has function
//   pointers that are no code addresses.
#if (defined(__x86_64__) || defined(_M_X64)) && !defined(__ILP32__) && \
    !defined(_M_ARM64EC) && !defined(__arm64ec__)
#  define LIBUNWINDTRAIL_FLAG_CPU_X86_64() 1
#else
#  define LIBUNWINDTRAIL_FLAG_CPU_X86_64() 0
#endif
#if defined(__i386__) &&                                                 \
    ((LIBUNWINDTRAIL_IS(OS_LINUX) && LIBUNWINDTRAIL_IS(COMPILER_GCC)) || \
     LIBUNWINDTRAIL_IS(OS_FREEBSD) || LIBUNWINDTRAIL_IS(OS_OPENBSD) ||   \
     LIBUNWINDTRAIL_IS(OS_NETBSD))
#  define LIBUNWINDTRAIL_FLAG_CPU_X86() 1
#else
#  define LIBUNWINDTRAIL_FLAG_CPU_X86() 0
#endif
#if defined(__aarch64__) && !defined(__AARCH64EB__) && !defined(__ILP32__) && \
    !LIBUNWINDTRAIL_IS(ABI_MSVC) && !LIBUNWINDTRAIL_IS(OS_DRAGONFLY)
#  define LIBUNWINDTRAIL_FLAG_CPU_ARM64() 1
#else
#  define LIBUNWINDTRAIL_FLAG_CPU_ARM64() 0
#endif
#if defined(__arm__) && defined(__ARM_EABI__) && !defined(__ARMEB__) && \
    defined(__ARM_PCS_VFP) && LIBUNWINDTRAIL_IS(OS_LINUX)
#  define LIBUNWINDTRAIL_FLAG_CPU_ARM() 1
#else
#  define LIBUNWINDTRAIL_FLAG_CPU_ARM() 0
#endif
#if defined(__riscv) && defined(__LP64__) && LIBUNWINDTRAIL_IS(OS_LINUX)
#  define LIBUNWINDTRAIL_FLAG_CPU_RISCV64() 1
#else
#  define LIBUNWINDTRAIL_FLAG_CPU_RISCV64() 0
#endif
#if defined(__powerpc64__) && defined(__LP64__) && \
    defined(__LITTLE_ENDIAN__) && LIBUNWINDTRAIL_IS(OS_LINUX)
#  define LIBUNWINDTRAIL_FLAG_CPU_PPC64LE() 1
#else
#  define LIBUNWINDTRAIL_FLAG_CPU_PPC64LE() 0
#endif
#if LIBUNWINDTRAIL_IS(CPU_X86_64) + LIBUNWINDTRAIL_IS(CPU_X86) +           \
        LIBUNWINDTRAIL_IS(CPU_ARM64) + LIBUNWINDTRAIL_IS(CPU_ARM) +        \
        LIBUNWINDTRAIL_IS(CPU_RISCV64) + LIBUNWINDTRAIL_IS(CPU_PPC64LE) != \
    1
#  error \
      "libunwindtrail: unsupported processor (x86-64, and arm64 except on DragonFly BSD; on FreeBSD, OpenBSD, NetBSD and with GCC on Linux also x86; on Linux also 32-bit ARM, riscv64 and ppc64le; on Windows x64, and arm64 with MinGW)"
#endif
/// \endcond
