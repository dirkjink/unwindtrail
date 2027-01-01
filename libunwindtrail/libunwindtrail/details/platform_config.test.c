// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#include <libunwindtrail/details/platform_config.h>

// The flags expected, LIBUNWINDTRAIL_TEST_EXPECTED_OS, _COMPILER and _ABI,
// come from CMake's own view of the toolchain; ABI_NONE, which only this test
// knows, stands for a system other than Windows.
// cmake/libunwindtrail-check-targets.cmake compiles this file for other targets
// as well, syntax only, with LIBUNWINDTRAIL_TEST_SYNTAX_ONLY: then the checks
// are a static_assert, since nothing runs. The file includes nothing else, so
// it compiles for a target without its system headers.
#if LIBUNWINDTRAIL_IS(LIBUNWINDTRAIL_TEST_EXPECTED_OS)
enum { EXPECTED_OS_IS_SET = 1 };
#else
enum { EXPECTED_OS_IS_SET = 0 };
#endif

#if LIBUNWINDTRAIL_IS(LIBUNWINDTRAIL_TEST_EXPECTED_COMPILER)
enum { EXPECTED_COMPILER_IS_SET = 1 };
#else
enum { EXPECTED_COMPILER_IS_SET = 0 };
#endif

#if LIBUNWINDTRAIL_IS(ABI_MSVC) || LIBUNWINDTRAIL_IS(ABI_MINGW)
#  define LIBUNWINDTRAIL_FLAG_ABI_NONE() 0
#else
#  define LIBUNWINDTRAIL_FLAG_ABI_NONE() 1
#endif
#if LIBUNWINDTRAIL_IS(LIBUNWINDTRAIL_TEST_EXPECTED_ABI)
enum { EXPECTED_ABI_IS_SET = 1 };
#else
enum { EXPECTED_ABI_IS_SET = 0 };
#endif

#if LIBUNWINDTRAIL_IS(COMPILER_CLANG) + LIBUNWINDTRAIL_IS(COMPILER_GCC) +      \
            LIBUNWINDTRAIL_IS(COMPILER_MSVC) ==                                \
        1 &&                                                                   \
    LIBUNWINDTRAIL_IS(CPU_X86_64) + LIBUNWINDTRAIL_IS(CPU_X86) +               \
            LIBUNWINDTRAIL_IS(CPU_ARM64) + LIBUNWINDTRAIL_IS(CPU_ARM) +        \
            LIBUNWINDTRAIL_IS(CPU_RISCV64) + LIBUNWINDTRAIL_IS(CPU_PPC64LE) == \
        1
enum { ONE_OF_EACH_GROUP = 1 };
#else
enum { ONE_OF_EACH_GROUP = 0 };
#endif

#if defined(LIBUNWINDTRAIL_TEST_SYNTAX_ONLY)
static_assert(EXPECTED_OS_IS_SET && EXPECTED_COMPILER_IS_SET &&
                  EXPECTED_ABI_IS_SET && ONE_OF_EACH_GROUP,
              "the flags do not name the expected target");
#endif

int main(void) {
  // What is tested: the platform configuration header reports the operating
  //   system, the compiler and the ABI that CMake found for this build.
  // Success criteria: the flags of CMake's operating system, compiler and ABI
  //   are 1 in #if, and exactly one compiler and one processor flag is.
  // Why it matters: Clang defines __GNUC__ and, on Windows, _MSC_VER as
  //   well. A header that tested them first would report the wrong compiler,
  //   and code behind the flag would compile there without a message.
  return EXPECTED_OS_IS_SET && EXPECTED_COMPILER_IS_SET &&
                 EXPECTED_ABI_IS_SET && ONE_OF_EACH_GROUP
             ? 0
             : 1;
}
