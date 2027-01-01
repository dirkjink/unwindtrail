// SPDX-FileCopyrightText: 2026 unwindtrail contributors
//
// SPDX-License-Identifier: MIT

#pragma once

#include <libunwindtrail/details/platform_config.h>

/* Isolated test of the unmodified upstream translation units, not an
 * MSVC port of Stacktrail. These two files use just one GNU attribute,
 * ((noinline)); preserve its meaning on MSVC. No general attribute shim.
 * clang-cl knows the attribute itself. */
#if LIBUNWINDTRAIL_IS(COMPILER_MSVC)
#  define __attribute__(args) __declspec args
#endif

/* As stacktrail's build sets it for the <unwind.h> of this library. */
#define HAVE_UNWINDTRAIL 1

#if defined(TEST_GETIPINFO)
#  define HAVE_GETIPINFO 1
#endif
