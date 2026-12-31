/* SPDX-License-Identifier: MIT */
#pragma once

/* Isolated test of the unmodified upstream translation units, not an
 * MSVC port of Stacktrail. These two files use just one GNU attribute,
 * ((noinline)); preserve its meaning on MSVC. No general attribute shim. */
#if defined(_MSC_VER) && !defined(__clang__)
# define __attribute__(args) __declspec args
#endif

#if defined(UT_TEST_GETIPINFO)
# define HAVE_GETIPINFO 1
#endif
